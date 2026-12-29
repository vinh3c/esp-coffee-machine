#include "device_name.h"
#include "board.h"
#include "function_tests.h"
#include "name_rules.h"

#include <mutex>

#include "esp_log.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "lwip/sockets.h"
#include "mdns.h"
#include "nvs.h"
#include "sdkconfig.h"

namespace device_name {
namespace {
constexpr char tag[] = "name";
constexpr uint16_t beacon_port = 32107;
constexpr int64_t second = 1000000;
constexpr int64_t beacon_interval = 5 * second;
constexpr int64_t peer_lifetime = 20 * second;
constexpr int64_t reclaim_interval = 15 * second;
constexpr uint32_t query_timeout_ms = 1500;

esp_netif_t *station_netif;
std::mutex rename_mutex;  // One mDNS change at a time.
std::mutex state_mutex;   // Guards the three values below.
std::string configured = CONFIG_DEVICE_HOSTNAME;
std::string peer_ip;
int64_t peer_seen;

// Requires rename_mutex.
void advertise(const std::string &name)
{
    ESP_ERROR_CHECK_WITHOUT_ABORT(mdns_instance_name_set(name.c_str()));
    ESP_ERROR_CHECK_WITHOUT_ABORT(mdns_hostname_set(name.c_str()));
}

std::string actual_hostname()
{
    char name[MDNS_NAME_BUF_LEN];
    return mdns_hostname_get(name) == ESP_OK ? name : "";
}

// Finds another holder of a name. mDNS does not report this board's own current
// name here, only other devices' names.
bool held_elsewhere(const std::string &name, std::string &holder)
{
    esp_ip4_addr_t address = {};
    if (mdns_query_a(name.c_str(), query_timeout_ms, &address) != ESP_OK) {
        return false;
    }
    esp_netif_ip_info_t own = {};
    if (esp_netif_get_ip_info(station_netif, &own) == ESP_OK && own.ip.addr == address.addr) {
        return false;
    }
    char text[16];
    esp_ip4addr_ntoa(&address, text, sizeof(text));
    holder = text;
    return true;
}

bool store(const std::string &name)
{
    function_tests::FlashGuard flash;
    nvs_handle_t nvs;
    esp_err_t result = nvs_open("device", NVS_READWRITE, &nvs);
    if (result == ESP_OK) {
        result = nvs_set_str(nvs, "name", name.c_str());
        if (result == ESP_OK) {
            result = nvs_commit(nvs);
        }
        nvs_close(nvs);
    }
    if (result != ESP_OK) {
        ESP_LOGE(tag, "Saving the name failed: %s", esp_err_to_name(result));
    }
    return result == ESP_OK;
}

void load()
{
    function_tests::FlashGuard flash;
    nvs_handle_t nvs;
    if (nvs_open("device", NVS_READONLY, &nvs) != ESP_OK) {
        return;  // Nothing has been stored yet.
    }
    char stored[name_rules::max_length + 1];
    size_t size = sizeof(stored);
    if (nvs_get_str(nvs, "name", stored, &size) == ESP_OK && name_rules::is_valid(stored)) {
        configured = stored;
    }
    nvs_close(nvs);
}

void send_beacon(int socket, const esp_netif_ip_info_t &own)
{
    sockaddr_in to = {};
    to.sin_family = AF_INET;
    to.sin_port = htons(beacon_port);
    to.sin_addr.s_addr = own.ip.addr | ~own.netmask.addr;  // This subnet only.
    const std::string message = name_rules::beacon(get());
    sendto(socket, message.data(), message.size(), 0, reinterpret_cast<sockaddr *>(&to), sizeof(to));
}

void receive_beacon(int socket, const esp_netif_ip_info_t &own)
{
    char data[64];
    sockaddr_in from = {};
    socklen_t size = sizeof(from);
    const int length = recvfrom(socket, data, sizeof(data), 0,
                                reinterpret_cast<sockaddr *>(&from), &size);
    if (length <= 0 || from.sin_addr.s_addr == own.ip.addr) {
        return;
    }
    const std::string name = name_rules::parse_beacon(data, length);
    char text[16];
    inet_ntoa_r(from.sin_addr, text, sizeof(text));
    std::lock_guard<std::mutex> lock(state_mutex);
    if (name == configured) {
        peer_ip = text;
        peer_seen = esp_timer_get_time();
    } else if (peer_ip == text) {
        peer_ip.clear();  // That board has been renamed.
    }
}

// mDNS keeps a suffixed name until told otherwise. Take the configured one back
// once nothing answers to it in two checks in a row.
void reclaim(int &free_checks)
{
    std::lock_guard<std::mutex> lock(rename_mutex);
    const std::string wanted = get();
    std::string holder;
    if (actual_hostname() == wanted || !status().peer_ip.empty() || held_elsewhere(wanted, holder)) {
        free_checks = 0;
    } else if (++free_checks >= 2) {
        free_checks = 0;
        ESP_LOGI(tag, "\"%s\" looks free, taking it back", wanted.c_str());
        advertise(wanted);
    }
}

void monitor(void *)
{
    const int sock = socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
    const int enable = 1;
    const timeval wait = {1, 0};
    sockaddr_in local = {};
    local.sin_family = AF_INET;
    local.sin_port = htons(beacon_port);
    if (sock < 0 || setsockopt(sock, SOL_SOCKET, SO_BROADCAST, &enable, sizeof(enable)) != 0
        || setsockopt(sock, SOL_SOCKET, SO_RCVTIMEO, &wait, sizeof(wait)) != 0
        || bind(sock, reinterpret_cast<sockaddr *>(&local), sizeof(local)) != 0) {
        ESP_LOGE(tag, "Cannot look for boards with the same name");
        if (sock >= 0) {
            close(sock);
        }
        vTaskDelete(nullptr);
    }
    int64_t next_beacon = 0;
    int64_t next_reclaim = 0;
    int free_checks = 0;
    while (true) {
        esp_netif_ip_info_t own = {};
        if (esp_netif_get_ip_info(station_netif, &own) != ESP_OK || own.ip.addr == 0) {
            {
                std::lock_guard<std::mutex> lock(state_mutex);
                peer_ip.clear();
            }
            next_beacon = 0;
            vTaskDelay(pdMS_TO_TICKS(1000));
            continue;
        }
        const int64_t now = esp_timer_get_time();
        if (now >= next_beacon) {
            next_beacon = now + beacon_interval;
            send_beacon(sock, own);
        }
        receive_beacon(sock, own);  // Returns within a second.
        if (now >= next_reclaim) {
            next_reclaim = now + reclaim_interval;
            reclaim(free_checks);
        }
    }
}
}

void start(esp_netif_t *station)
{
    station_netif = station;
    load();
    ESP_ERROR_CHECK(esp_netif_set_hostname(station, configured.c_str()));
    ESP_ERROR_CHECK(mdns_init());
    ESP_ERROR_CHECK(mdns_hostname_set(configured.c_str()));
    ESP_ERROR_CHECK(mdns_instance_name_set(configured.c_str()));
    ESP_ERROR_CHECK(mdns_service_add(nullptr, "_http", "_tcp", 80, nullptr, 0));
    ESP_ERROR_CHECK(xTaskCreatePinnedToCore(monitor, "device_name", 4096, nullptr, 3, nullptr,
                                            board::wifi_core) == pdPASS ? ESP_OK : ESP_ERR_NO_MEM);
}

std::string get()
{
    std::lock_guard<std::mutex> lock(state_mutex);
    return configured;
}

Status status()
{
    Status result;
    result.hostname = actual_hostname();
    std::lock_guard<std::mutex> lock(state_mutex);
    result.name = configured;
    if (esp_timer_get_time() - peer_seen < peer_lifetime) {
        result.peer_ip = peer_ip;
    }
    if (result.hostname.empty()) {
        result.hostname = configured;
    }
    return result;
}

Result set(const std::string &name, std::string &holder)
{
    if (!name_rules::is_valid(name)) {
        return Result::invalid;
    }
    std::lock_guard<std::mutex> lock(rename_mutex);
    const std::string actual = actual_hostname();
    if (name == get() && name == actual) {
        return Result::ok;
    }
    if (name != actual && held_elsewhere(name, holder)) {
        return Result::taken;
    }
    if (!store(name)) {
        return Result::flash_failed;
    }
    {
        std::lock_guard<std::mutex> state(state_mutex);
        configured = name;
        peer_ip.clear();
    }
    // The router learns the DHCP name at the next lease request.
    ESP_ERROR_CHECK_WITHOUT_ABORT(esp_netif_set_hostname(station_netif, name.c_str()));
    advertise(name);
    ESP_LOGI(tag, "Renamed to %s", name.c_str());
    return Result::ok;
}
}
