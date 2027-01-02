#include "web_server.h"
#include "board.h"
#include "device_name.h"
#include "function_tests.h"
#include "name_rules.h"

#include "updater.h"
#include "wifi_manager.h"

#include <cstring>
#include <memory>
#include <string>
#include <vector>

#include "cJSON.h"
#include "esp_app_desc.h"
#include "esp_err.h"
#include "esp_flash.h"
#include "esp_heap_caps.h"
#include "esp_http_server.h"
#include "esp_image_format.h"
#include "esp_ota_ops.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "lwip/sockets.h"
#include "sdkconfig.h"

extern const char index_html[] asm("_binary_index_html_start");
extern const char manifest_json[] asm("_binary_manifest_webmanifest_start");
extern const char touch_icon_start[] asm("_binary_apple_touch_icon_png_start");
extern const char touch_icon_end[] asm("_binary_apple_touch_icon_png_end");
extern const char medium_icon_start[] asm("_binary_icon_192_png_start");
extern const char medium_icon_end[] asm("_binary_icon_192_png_end");
extern const char favicon_start[] asm("_binary_favicon_ico_start");
extern const char favicon_end[] asm("_binary_favicon_ico_end");
extern const char large_icon_start[] asm("_binary_icon_512_png_start");
extern const char large_icon_end[] asm("_binary_icon_512_png_end");

namespace web_server {
namespace {
using function_tests::Output;
// Browsers keep several connections open each. The server closes the oldest one for
// a new one, but only if it reaches its own limit before the board runs out of
// sockets: otherwise new connections fail and pages report a lost connection.
constexpr int max_connections = 8;
constexpr int server_sockets = 3;  // Used by esp_http_server itself.
constexpr int other_sockets = 4;   // Name beacon, setup DNS, update download, one spare.
static_assert(max_connections + server_sockets + other_sockets <= CONFIG_LWIP_MAX_SOCKETS,
              "Too few sockets. Delete the sdkconfig in the build folder to take the new default.");
constexpr char password_header[] = "X-Device-Password";

struct JsonDeleter {
    void operator()(cJSON *json) const { cJSON_Delete(json); }
};
using Json = std::unique_ptr<cJSON, JsonDeleter>;

esp_err_t send_json(httpd_req_t *request, const cJSON *json)
{
    std::unique_ptr<char, decltype(&cJSON_free)> text(cJSON_PrintUnformatted(json), cJSON_free);
    if (!text) {
        return httpd_resp_send_500(request);
    }
    httpd_resp_set_type(request, "application/json");
    httpd_resp_set_hdr(request, "Cache-Control", "no-store");
    return httpd_resp_sendstr(request, text.get());
}

esp_err_t reply(httpd_req_t *request, const char *status, const char *error = nullptr)
{
    Json json(cJSON_CreateObject());
    if (error) {
        cJSON_AddStringToObject(json.get(), "error", error);
    }
    httpd_resp_set_status(request, status);
    return send_json(request, json.get());
}

bool from_setup_network(httpd_req_t *request)
{
    sockaddr_storage peer = {};
    socklen_t size = sizeof(peer);
    if (getpeername(httpd_req_to_sockfd(request), reinterpret_cast<sockaddr *>(&peer), &size) != 0) {
        return false;
    }
    uint32_t ip = 0;
    if (peer.ss_family == AF_INET) {
        ip = reinterpret_cast<sockaddr_in *>(&peer)->sin_addr.s_addr;
    }
#if CONFIG_LWIP_IPV6
    if (peer.ss_family == AF_INET6) {
        const in6_addr &address = reinterpret_cast<sockaddr_in6 *>(&peer)->sin6_addr;
        if (!IN6_IS_ADDR_V4MAPPED(&address)) {
            return false;
        }
        ip = address.un.u32_addr[3];
    }
#endif
    return ip != 0 && wifi_manager::is_setup_client(ip);
}

// Without a password, a hostile web site could point its own domain at this
// device and act as the same origin. It cannot do that with these hosts.
bool local_host(httpd_req_t *request)
{
    char host[80];
    if (httpd_req_get_hdr_value_str(request, "Host", host, sizeof(host)) != ESP_OK) {
        return false;
    }
    std::string name = host;
    name = name.substr(0, name.find(':'));
    in_addr address;
    return inet_aton(name.c_str(), &address) != 0
        || (name.size() > 6 && name.compare(name.size() - 6, 6, ".local") == 0);
}

// The custom header must be present even for setup clients: other web sites
// cannot send it without a CORS preflight, which this server never grants.
bool authorized(httpd_req_t *request)
{
    char given[40];
    if (httpd_req_get_hdr_value_str(request, password_header, given, sizeof(given)) != ESP_OK) {
        return false;
    }
    if (from_setup_network(request)) {
        return true;
    }
    const std::string expected = wifi_manager::web_password();
    if (expected.empty()) {
        return local_host(request);
    }
    const size_t length = std::strlen(given);
    unsigned difference = length ^ expected.size();
    for (size_t i = 0; i < length; ++i) {
        difference |= static_cast<unsigned char>(given[i] ^ expected[i % expected.size()]);
    }
    return difference == 0;
}

esp_err_t deny(httpd_req_t *request)
{
    return reply(request, "401 Unauthorized", "password");
}

Json read_json(httpd_req_t *request)
{
    char body[512];
    if (request->content_len == 0 || request->content_len >= sizeof(body)) {
        return nullptr;
    }
    size_t received = 0;
    while (received < request->content_len) {
        const int count = httpd_req_recv(request, body + received, request->content_len - received);
        if (count <= 0) {
            return nullptr;
        }
        received += count;
    }
    return Json(cJSON_ParseWithLength(body, received));
}

std::string text_field(const Json &json, const char *name)
{
    const char *value = cJSON_GetStringValue(cJSON_GetObjectItemCaseSensitive(json.get(), name));
    return value ? value : "";
}

const char *name(wifi_manager::State state)
{
    switch (state) {
    case wifi_manager::State::connecting: return "connecting";
    case wifi_manager::State::connected: return "connected";
    case wifi_manager::State::disconnected: return "disconnected";
    default: return "unconfigured";
    }
}

const char *name(updater::State state)
{
    switch (state) {
    case updater::State::checking: return "checking";
    case updater::State::current: return "current";
    case updater::State::available: return "available";
    case updater::State::installing: return "installing";
    case updater::State::restarting: return "restarting";
    case updater::State::failed: return "failed";
    default: return "idle";
    }
}

esp_err_t get_page(httpd_req_t *request)
{
    // Browsers open their stored copy without waiting for this board. The page then
    // compares its build with /api/status, downloads a newer page in the background
    // and reloads. Every board shares the setup address, so nothing is stored there.
    const std::string name = device_name::get();
    const std::string build = esp_app_get_elf_sha256_str();
    const std::string tag = "\"" + build + "-" + name + "\"";
    httpd_resp_set_type(request, "text/html; charset=utf-8");
    httpd_resp_set_hdr(request, "Cache-Control",
                       from_setup_network(request) ? "no-store" : "private, max-age=31536000");
    httpd_resp_set_hdr(request, "ETag", tag.c_str());
    httpd_resp_set_hdr(request, "X-Frame-Options", "DENY");
    char known[96];
    if (httpd_req_get_hdr_value_str(request, "If-None-Match", known, sizeof(known)) == ESP_OK
        && std::strstr(known, tag.c_str())) {
        httpd_resp_set_status(request, "304 Not Modified");
        return httpd_resp_send(request, nullptr, 0);
    }
    // The name is in the page itself, so "Add to Home Screen" picks it up. Only the
    // head has markers: the rest goes out from flash, without a copy in RAM.
    const char *body = std::strstr(index_html, "<style>");
    const std::string head = name_rules::fill(std::string(index_html, body).c_str(), name,
                                              esp_app_get_description()->version, build);
    const esp_err_t result = httpd_resp_send_chunk(request, head.data(), head.size());
    if (result != ESP_OK || httpd_resp_sendstr_chunk(request, body) != ESP_OK) {
        return ESP_FAIL;  // Closes the connection, so nobody stores half a page.
    }
    return httpd_resp_send_chunk(request, nullptr, 0);
}

// Home screen assets. They are public, like the page.
esp_err_t send_asset(httpd_req_t *request, const char *type, const char *data, ssize_t length)
{
    httpd_resp_set_type(request, type);
    // The page asks for these with a version in the address, so they never change.
    // It can then show its cup while the board is off.
    httpd_resp_set_hdr(request, "Cache-Control", "public, max-age=31536000");
    return httpd_resp_send(request, data, length);
}

esp_err_t get_manifest(httpd_req_t *request)
{
    // Carries the board name, so it must not be cached.
    httpd_resp_set_type(request, "application/manifest+json");
    httpd_resp_set_hdr(request, "Cache-Control", "no-cache");
    return httpd_resp_sendstr(request, name_rules::fill(manifest_json, device_name::get()).c_str());
}

esp_err_t get_touch_icon(httpd_req_t *request)
{
    return send_asset(request, "image/png", touch_icon_start, touch_icon_end - touch_icon_start);
}

esp_err_t get_medium_icon(httpd_req_t *request)
{
    return send_asset(request, "image/png", medium_icon_start, medium_icon_end - medium_icon_start);
}

esp_err_t get_favicon(httpd_req_t *request)
{
    return send_asset(request, "image/x-icon", favicon_start, favicon_end - favicon_start);
}

esp_err_t get_large_icon(httpd_req_t *request)
{
    return send_asset(request, "image/png", large_icon_start, large_icon_end - large_icon_start);
}

struct FlashCapacity {
    uint32_t chip_bytes = 0;
    uint32_t slot_bytes = 0;
    uint32_t image_bytes = 0;
};

FlashCapacity flash;

FlashCapacity read_flash_capacity()
{
    FlashCapacity capacity;
    if (esp_flash_get_physical_size(nullptr, &capacity.chip_bytes) != ESP_OK) {
        capacity.chip_bytes = 0;
    }
    const esp_partition_t *running = esp_ota_get_running_partition();
    if (running) {
        const esp_partition_pos_t position{running->address, running->size};
        esp_image_metadata_t metadata{};
        capacity.slot_bytes = running->size;
        if (esp_image_get_metadata(&position, &metadata) == ESP_OK
            && metadata.image_len <= running->size) {
            capacity.image_bytes = metadata.image_len;
        }
    }
    return capacity;
}

void add_telemetry(cJSON *root)
{
    cJSON *telemetry = cJSON_AddObjectToObject(root, "telemetry");
    constexpr uint32_t caps = MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT;
    const size_t total = heap_caps_get_total_size(caps);
    const size_t free = heap_caps_get_free_size(caps);
    cJSON_AddNumberToObject(telemetry, "heap_used_bytes", total - free);
    cJSON_AddNumberToObject(telemetry, "heap_total_bytes", total);

    cJSON *storage = cJSON_AddObjectToObject(telemetry, "flash");
    if (flash.chip_bytes) {
        cJSON_AddNumberToObject(storage, "chip_bytes", flash.chip_bytes);
    }
    if (flash.image_bytes) {
        cJSON_AddNumberToObject(storage, "image_bytes", flash.image_bytes);
        cJSON_AddNumberToObject(storage, "slot_remaining_bytes", flash.slot_bytes - flash.image_bytes);
    }

    double load[configNUMBER_OF_CORES];
    for (double &core_load : load) {
        core_load = -1;
    }
#if configGENERATE_RUN_TIME_STATS && CONFIG_FREERTOS_RUN_TIME_STATS_USING_ESP_TIMER \
    && CONFIG_FREERTOS_RUN_TIME_COUNTER_TYPE_U64 && !CONFIG_FREERTOS_SMP
    // Only the HTTP server task calls this. Share a sampling window across clients.
    static int64_t sampled_at;
    static configRUN_TIME_COUNTER_TYPE previous_idle[configNUMBER_OF_CORES];
    static double last_load[configNUMBER_OF_CORES];
    const int64_t now = esp_timer_get_time();
    const int64_t elapsed = now - sampled_at;
    if (!sampled_at || elapsed >= 1000000) {
        for (BaseType_t core = 0; core < configNUMBER_OF_CORES; ++core) {
            const auto idle = ulTaskGetIdleRunTimeCounterForCore(core);
            const auto delta = idle - previous_idle[core];
            last_load[core] = -1;
            if (sampled_at && elapsed <= 10000000 && idle >= previous_idle[core]) {
                // Idle time is posted at context switches, so a delta can include
                // an idle slice that began just before the window.
                last_load[core] = delta >= static_cast<uint64_t>(elapsed)
                    ? 0 : 100.0 * (elapsed - delta) / elapsed;
            }
            previous_idle[core] = idle;
        }
        sampled_at = now;
    }
    for (BaseType_t core = 0; core < configNUMBER_OF_CORES; ++core) {
        load[core] = last_load[core];
    }
#endif
    const char *keys[] = {"core0_load_percent", "core1_load_percent"};
    cJSON_AddNumberToObject(telemetry, "cpu_count", configNUMBER_OF_CORES);
    for (size_t core = 0; core < configNUMBER_OF_CORES; ++core) {
        if (load[core] < 0) {
            cJSON_AddNullToObject(telemetry, keys[core]);
        } else {
            cJSON_AddNumberToObject(telemetry, keys[core], load[core]);
        }
    }
}

esp_err_t get_status(httpd_req_t *request)
{
    // Somebody can reach this firmware, so another update is possible: keep it.
    updater::confirm();
    const bool setup = from_setup_network(request);
    const wifi_manager::Status wifi = wifi_manager::status();
    const updater::Status update = updater::status();
    Json json(cJSON_CreateObject());
    cJSON *root = json.get();
    cJSON_AddStringToObject(root, "version", esp_app_get_description()->version);
    cJSON_AddStringToObject(root, "build", esp_app_get_elf_sha256_str());
    cJSON_AddStringToObject(root, "target", esp_app_get_description()->project_name);
    const device_name::Status device = device_name::status();
    cJSON_AddStringToObject(root, "name", device.name.c_str());
    cJSON_AddStringToObject(root, "hostname", device.hostname.c_str());
    cJSON_AddStringToObject(root, "name_peer", device.peer_ip.c_str());
    cJSON_AddBoolToObject(root, "setup", setup);
    if (setup) {
        cJSON_AddStringToObject(root, "password", wifi_manager::web_password().c_str());
    }
    cJSON_AddBoolToObject(root, "password_required", !wifi_manager::web_password().empty());
    cJSON *w = cJSON_AddObjectToObject(root, "wifi");
    cJSON_AddStringToObject(w, "state", name(wifi.state));
    cJSON_AddStringToObject(w, "ssid", wifi.ssid.c_str());
    cJSON_AddStringToObject(w, "ip", wifi.ip.c_str());
    cJSON_AddStringToObject(w, "error", wifi.error.c_str());
    cJSON *u = cJSON_AddObjectToObject(root, "update");
    cJSON_AddStringToObject(u, "state", name(update.state));
    cJSON_AddNumberToObject(u, "progress", update.progress);
    cJSON_AddStringToObject(u, "latest", update.latest.c_str());
    cJSON_AddStringToObject(u, "error", update.error.c_str());
    cJSON_AddStringToObject(u, "rolled_back", update.rolled_back.c_str());
    cJSON *tests = cJSON_AddObjectToObject(root, "tests");
    const auto control = function_tests::status();
    cJSON_AddBoolToObject(tests, "supported", board::has_test_outputs);
    cJSON_AddBoolToObject(tests, "valve_active", control.active == Output::valve);
    cJSON_AddBoolToObject(tests, "heater_active", control.active == Output::heater);
    cJSON_AddBoolToObject(tests, "pending", control.pending != Output::none);
    cJSON *timing = cJSON_AddObjectToObject(root, "control");
    cJSON_AddNumberToObject(timing, "core", board::control_core);
    cJSON_AddNumberToObject(timing, "priority", board::control_priority);
    cJSON_AddNumberToObject(timing, "period_us", control.timing.period_us);
    cJSON_AddNumberToObject(timing, "cycles", control.timing.cycles);
    cJSON_AddNumberToObject(timing, "last_interval_us", control.timing.last_interval_us);
    cJSON_AddNumberToObject(timing, "max_jitter_us", control.timing.max_jitter_us);
    cJSON_AddNumberToObject(timing, "missed_periods", control.timing.missed_periods);
    cJSON_AddNumberToObject(timing, "max_work_us", control.timing.max_work_us);
    cJSON_AddNumberToObject(timing, "work_deadline_misses", control.timing.work_deadline_misses);
    cJSON_AddNumberToObject(timing, "max_cutoff_late_us", control.timing.max_cutoff_late_us);
    cJSON_AddNumberToObject(timing, "dropped_starts", control.timing.dropped_starts);
    add_telemetry(root);
    return send_json(request, root);
}

esp_err_t post_output_test(httpd_req_t *request, Output output)
{
    if (!authorized(request)) {
        return deny(request);
    }
    if (!board::has_test_outputs) {
        return reply(request, "503 Service Unavailable", "outputs_unavailable");
    }
    const Json json = read_json(request);
    const std::string action = json ? text_field(json, "action") : "";
    // Stop remains available during updates and is safe to repeat.
    if (action == "stop") {
        function_tests::stop(output);
        return reply(request, "200 OK");
    }
    if (action != "start") {
        return reply(request, "400 Bad Request", "invalid");
    }
    if (!function_tests::start(output)) {
        return reply(request, "409 Conflict", "busy");
    }
    return reply(request, "202 Accepted");
}

esp_err_t post_valve_test(httpd_req_t *request)
{
    return post_output_test(request, Output::valve);
}

esp_err_t post_heater_test(httpd_req_t *request)
{
    return post_output_test(request, Output::heater);
}

esp_err_t get_networks(httpd_req_t *request)
{
    if (!authorized(request)) {
        return deny(request);
    }
    std::vector<wifi_manager::Network> networks;
    if (!wifi_manager::scan(networks)) {
        return reply(request, "503 Service Unavailable", "busy");
    }
    Json json(cJSON_CreateArray());
    for (const auto &network : networks) {
        cJSON *item = cJSON_CreateObject();
        cJSON_AddStringToObject(item, "ssid", network.ssid.c_str());
        cJSON_AddNumberToObject(item, "rssi", network.rssi);
        cJSON_AddBoolToObject(item, "secured", network.secured);
        cJSON_AddItemToArray(json.get(), item);
    }
    return send_json(request, json.get());
}

esp_err_t post_wifi(httpd_req_t *request)
{
    if (!authorized(request)) {
        return deny(request);
    }
    const Json json = read_json(request);
    if (!json || !wifi_manager::submit(text_field(json, "ssid"), text_field(json, "password"))) {
        return reply(request, "400 Bad Request", "invalid");
    }
    return reply(request, "202 Accepted");
}

esp_err_t post_password(httpd_req_t *request)
{
    if (!authorized(request)) {
        return deny(request);
    }
    const Json json = read_json(request);
    const char *value = cJSON_GetStringValue(cJSON_GetObjectItemCaseSensitive(json.get(), "password"));
    // A missing field must not be mistaken for "no password".
    if (!value || !wifi_manager::is_valid_web_password(value)) {
        return reply(request, "400 Bad Request", "invalid_password");
    }
    return wifi_manager::set_web_password(value) ? reply(request, "200 OK")
                                                 : reply(request, "500 Internal Server Error", "flash_failed");
}

esp_err_t post_name(httpd_req_t *request)
{
    if (!authorized(request)) {
        return deny(request);
    }
    const Json json = read_json(request);
    std::string holder;
    switch (device_name::set(json ? text_field(json, "name") : "", holder)) {
    case device_name::Result::ok:
        return reply(request, "200 OK");
    case device_name::Result::invalid:
        return reply(request, "400 Bad Request", "invalid_name");
    case device_name::Result::taken: {
        Json answer(cJSON_CreateObject());
        cJSON_AddStringToObject(answer.get(), "error", "name_taken");
        cJSON_AddStringToObject(answer.get(), "ip", holder.c_str());
        httpd_resp_set_status(request, "409 Conflict");
        return send_json(request, answer.get());
    }
    default:
        return reply(request, "500 Internal Server Error", "flash_failed");
    }
}

esp_err_t post_check(httpd_req_t *request)
{
    if (!httpd_req_get_hdr_value_len(request, "Content-Type")) {
        return reply(request, "400 Bad Request", "invalid");
    }
    return updater::check()
        ? reply(request, "202 Accepted") : reply(request, "409 Conflict", "busy");
}

esp_err_t post_install(httpd_req_t *request)
{
    if (!authorized(request)) {
        return deny(request);
    }
    const Json json = read_json(request);
    const std::string version = json ? text_field(json, "version") : "";
    if (version.empty()) {
        return reply(request, "400 Bad Request", "invalid");
    }
    return updater::install(version)
        ? reply(request, "202 Accepted") : reply(request, "409 Conflict", "busy");
}

int read_upload(void *context, char *buffer, size_t capacity)
{
    int result = 0;
    for (int attempt = 0; attempt < 4; ++attempt) {
        result = httpd_req_recv(static_cast<httpd_req_t *>(context), buffer, capacity);
        if (result != HTTPD_SOCK_ERR_TIMEOUT) {
            break;
        }
    }
    return result;
}

esp_err_t post_firmware(httpd_req_t *request)
{
    if (!authorized(request)) {
        return deny(request);
    }
    const auto control = function_tests::status();
    if (control.active != Output::none || control.pending != Output::none) {
        return reply(request, "409 Conflict", "busy");
    }
    if (!updater::install_from(read_upload, request, request->content_len)) {
        const std::string error = updater::status().error;
        // The server drains the rest of the image, so the client sees this reply.
        return reply(request, "400 Bad Request", error.empty() ? "busy" : error.c_str());
    }
    return reply(request, "202 Accepted");
}

esp_err_t on_missing(httpd_req_t *request, httpd_err_code_t)
{
    if (!from_setup_network(request)) {
        return httpd_resp_send_err(request, HTTPD_404_NOT_FOUND, nullptr);
    }
    // Phones probe a known URL after joining; redirecting it opens the page.
    const std::string location = std::string("http://") + wifi_manager::setup_address() + "/";
    httpd_resp_set_status(request, "302 Found");
    httpd_resp_set_hdr(request, "Location", location.c_str());
    httpd_resp_set_hdr(request, "Cache-Control", "no-store");
    return httpd_resp_sendstr(request, "Setup");
}
}

void start()
{
    flash = read_flash_capacity();
    httpd_config_t config = HTTPD_DEFAULT_CONFIG();
    config.core_id = board::wifi_core;
    config.stack_size = 8192;
    config.max_uri_handlers = 16;
    config.max_open_sockets = max_connections;
    config.lru_purge_enable = true;
    httpd_handle_t server = nullptr;
    ESP_ERROR_CHECK(httpd_start(&server, &config));
    const httpd_uri_t routes[] = {
        {"/", HTTP_GET, get_page, nullptr},
        {"/manifest.webmanifest", HTTP_GET, get_manifest, nullptr},
        {"/apple-touch-icon.png", HTTP_GET, get_touch_icon, nullptr},
        {"/icon-192.png", HTTP_GET, get_medium_icon, nullptr},
        {"/icon-512.png", HTTP_GET, get_large_icon, nullptr},
        {"/favicon.ico", HTTP_GET, get_favicon, nullptr},
        {"/api/status", HTTP_GET, get_status, nullptr},
        {"/api/networks", HTTP_GET, get_networks, nullptr},
        {"/api/wifi", HTTP_POST, post_wifi, nullptr},
        {"/api/password", HTTP_POST, post_password, nullptr},
        {"/api/name", HTTP_POST, post_name, nullptr},
        {"/api/update/check", HTTP_POST, post_check, nullptr},
        {"/api/update/install", HTTP_POST, post_install, nullptr},
        {"/api/firmware", HTTP_POST, post_firmware, nullptr},
        {"/api/tests/valve", HTTP_POST, post_valve_test, nullptr},
        {"/api/tests/heater", HTTP_POST, post_heater_test, nullptr},
    };
    for (const httpd_uri_t &route : routes) {
        ESP_ERROR_CHECK(httpd_register_uri_handler(server, &route));
    }
    ESP_ERROR_CHECK(httpd_register_err_handler(server, HTTPD_404_NOT_FOUND, on_missing));
}
}
