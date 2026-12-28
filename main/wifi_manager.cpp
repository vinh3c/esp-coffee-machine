#include "wifi_manager.h"
#include "board.h"
#include "function_tests.h"

#include "portal_dns.h"

#include <algorithm>
#include <cstdio>
#include <cstring>
#include <mutex>

#include "esp_event.h"
#include "esp_log.h"
#include "esp_mac.h"
#include "esp_netif.h"
#include "esp_random.h"
#include "esp_timer.h"
#include "esp_wifi.h"
#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"
#include "freertos/task.h"
#include "mdns.h"
#include "nvs.h"
#include "sdkconfig.h"

namespace wifi_manager {
namespace {
constexpr char tag[] = "wifi";
constexpr char ap_address[] = "10.73.42.1";
constexpr int64_t second = 1000000;
constexpr int64_t attempt_timeout = 20 * second;
constexpr int64_t recovery_delay = 5 * 60 * second;
constexpr int64_t ap_linger = 3 * 60 * second;

struct Credentials {
    char ssid[33];
    char password[65];
};

enum class Event { disconnected, got_ip, submit, forget };

struct Message {
    Event event;
    int reason;
    esp_ip4_addr_t ip;
    Credentials credentials;
};

QueueHandle_t queue;
esp_netif_t *ap_netif;
std::mutex status_mutex;
Status shared;
std::string password;  // Generated once; always the access point's password.
std::string web_secret;  // Guarded by status_mutex.
std::string ap_ssid;

// Everything below is owned by the manager task.
Credentials saved;
Credentials active;
bool have_saved;
bool trying_new;       // `active` was submitted and is not saved yet.
int tries_left;
bool associated;       // The driver is connecting or connected.
bool attempting;
bool linked;
bool connect_after_disconnect;
bool ap_on;
int64_t attempt_deadline;
int64_t next_attempt;
int64_t offline_since;
int64_t ap_close_at;
int backoff_seconds = 2;

template <typename Change>
void update_status(Change change)
{
    std::lock_guard<std::mutex> lock(status_mutex);
    change(shared);
}

void on_event(void *, esp_event_base_t base, int32_t id, void *data)
{
    Message message = {};
    if (base == WIFI_EVENT && id == WIFI_EVENT_STA_DISCONNECTED) {
        message.event = Event::disconnected;
        message.reason = static_cast<wifi_event_sta_disconnected_t *>(data)->reason;
    } else if (base == IP_EVENT && id == IP_EVENT_STA_GOT_IP) {
        message.event = Event::got_ip;
        message.ip = static_cast<ip_event_got_ip_t *>(data)->ip_info.ip;
    } else {
        return;
    }
    if (xQueueSend(queue, &message, pdMS_TO_TICKS(100)) != pdTRUE) {
        ESP_LOGE(tag, "Event queue is full");
    }
}

void load_settings()
{
    function_tests::FlashGuard flash;
    nvs_handle_t nvs;
    ESP_ERROR_CHECK(nvs_open("device", NVS_READWRITE, &nvs));
    size_t size = sizeof(saved);
    have_saved = nvs_get_blob(nvs, "wifi", &saved, &size) == ESP_OK && size == sizeof(saved);
    char stored[33];
    size = sizeof(stored);
    const esp_err_t result = nvs_get_str(nvs, "password", stored, &size);
    if (result == ESP_OK) {
        password = stored;
    } else {
        ESP_ERROR_CHECK(result == ESP_ERR_NVS_NOT_FOUND ? ESP_OK : result);
        // The radio is already running here, so esp_random() is a true RNG.
        // 32 symbols without look-alikes: 60 bits in 12 characters.
        constexpr char alphabet[] = "abcdefghjkmnpqrstuvwxyz23456789A";
        for (int i = 0; i < 12; ++i) {
            password += alphabet[esp_random() % 32];
        }
        ESP_ERROR_CHECK(nvs_set_str(nvs, "password", password.c_str()));
        ESP_ERROR_CHECK(nvs_commit(nvs));
    }
    size = sizeof(stored);
    web_secret = nvs_get_str(nvs, "web_password", stored, &size) == ESP_OK ? stored : password;
    nvs_close(nvs);
}

void store_network(const Credentials *credentials)
{
    function_tests::FlashGuard flash;
    nvs_handle_t nvs;
    esp_err_t result = nvs_open("device", NVS_READWRITE, &nvs);
    if (result == ESP_OK) {
        result = credentials ? nvs_set_blob(nvs, "wifi", credentials, sizeof(*credentials))
                             : nvs_erase_key(nvs, "wifi");
        if (result == ESP_OK) {
            result = nvs_commit(nvs);
        }
        nvs_close(nvs);
    }
    if (result != ESP_OK && result != ESP_ERR_NVS_NOT_FOUND) {
        ESP_LOGE(tag, "Saving the network failed: %s", esp_err_to_name(result));
    }
}

// Null restores the generated password.
bool store_web_password(const char *value)
{
    function_tests::FlashGuard flash;
    nvs_handle_t nvs;
    esp_err_t result = nvs_open("device", NVS_READWRITE, &nvs);
    if (result == ESP_OK) {
        result = value ? nvs_set_str(nvs, "web_password", value) : nvs_erase_key(nvs, "web_password");
        if (result == ESP_ERR_NVS_NOT_FOUND) {
            result = ESP_OK;
        }
        if (result == ESP_OK) {
            result = nvs_commit(nvs);
        }
        nvs_close(nvs);
    }
    if (result != ESP_OK) {
        ESP_LOGE(tag, "Saving the web password failed: %s", esp_err_to_name(result));
        return false;
    }
    std::lock_guard<std::mutex> lock(status_mutex);
    web_secret = value ? value : password;
    return true;
}

void open_ap()
{
    ap_close_at = 0;
    if (ap_on) {
        return;
    }
    wifi_config_t config = {};
    std::memcpy(config.ap.ssid, ap_ssid.data(), ap_ssid.size());
    config.ap.ssid_len = ap_ssid.size();
    std::memcpy(config.ap.password, password.data(), password.size());
    config.ap.authmode = WIFI_AUTH_WPA2_PSK;
    config.ap.max_connection = 4;
    ESP_ERROR_CHECK(esp_wifi_set_mode(WIFI_MODE_APSTA));
    ESP_ERROR_CHECK(esp_wifi_set_config(WIFI_IF_AP, &config));
    ap_on = true;
    update_status([](Status &s) { s.ap_active = true; });
    ESP_LOGI(tag, "Setup access point is on. QR text: WIFI:T:WPA;S:%s;P:%s;; page: http://%s/",
             ap_ssid.c_str(), password.c_str(), ap_address);
}

void close_ap()
{
    ap_close_at = 0;
    if (!ap_on) {
        return;
    }
    ESP_ERROR_CHECK(esp_wifi_set_mode(WIFI_MODE_STA));
    ap_on = false;
    update_status([](Status &s) { s.ap_active = false; });
    ESP_LOGI(tag, "Setup access point is off");
}

void connect_now()
{
    wifi_config_t config = {};
    std::memcpy(config.sta.ssid, active.ssid, strnlen(active.ssid, sizeof(config.sta.ssid)));
    std::memcpy(config.sta.password, active.password,
                strnlen(active.password, sizeof(config.sta.password)));
    config.sta.threshold.authmode = active.password[0] ? WIFI_AUTH_WPA2_PSK : WIFI_AUTH_OPEN;
    config.sta.sae_pwe_h2e = WPA3_SAE_PWE_BOTH;
    config.sta.scan_method = WIFI_ALL_CHANNEL_SCAN;
    config.sta.sort_method = WIFI_CONNECT_AP_BY_SIGNAL;
    esp_err_t result = esp_wifi_set_config(WIFI_IF_STA, &config);
    if (result == ESP_OK) {
        result = esp_wifi_connect();
    }
    // A failure (for example during a scan) is retried after the deadline.
    associated = result == ESP_OK;
    if (result != ESP_OK) {
        ESP_LOGW(tag, "Connect request failed: %s", esp_err_to_name(result));
        attempt_deadline = esp_timer_get_time() + 2 * second;
    }
}

void begin_attempt()
{
    attempting = true;
    linked = false;
    attempt_deadline = esp_timer_get_time() + attempt_timeout;
    update_status([](Status &s) {
        s.state = State::connecting;
        s.ssid = active.ssid;
        s.ip.clear();
    });
    if (associated) {
        connect_after_disconnect = true;
        esp_wifi_disconnect();
    } else {
        connect_now();
    }
}

const char *describe(int reason)
{
    switch (reason) {
    case WIFI_REASON_NO_AP_FOUND:
        return "not_found";
    case WIFI_REASON_AUTH_FAIL:
    case WIFI_REASON_4WAY_HANDSHAKE_TIMEOUT:
    case WIFI_REASON_HANDSHAKE_TIMEOUT:
    case WIFI_REASON_MIC_FAILURE:
        return "wrong_password";
    case WIFI_REASON_NO_AP_FOUND_W_COMPATIBLE_SECURITY:
    case WIFI_REASON_NO_AP_FOUND_IN_AUTHMODE_THRESHOLD:
        return "unsupported_security";
    default:
        return "failed";
    }
}

void connection_lost(int reason)
{
    const int64_t now = esp_timer_get_time();
    const bool was_linked = linked;
    attempting = false;
    linked = false;
    if (was_linked) {
        offline_since = now;
        backoff_seconds = 2;
    }
    ESP_LOGW(tag, "Not connected to \"%s\" (reason %d)", active.ssid, reason);
    if (trying_new && --tries_left <= 0) {
        trying_new = false;
        const char *error = describe(reason);
        update_status([error](Status &s) { s.error = error; });
        active = saved;
        backoff_seconds = 2;
    }
    const bool can_retry = trying_new || have_saved;
    update_status([can_retry](Status &s) {
        s.state = can_retry ? State::disconnected : State::unconfigured;
        s.ssid = can_retry ? active.ssid : "";
        s.ip.clear();
    });
    // Reconnecting hops channels and disturbs phones on the access point.
    wifi_sta_list_t clients = {};
    const bool setup_in_use = ap_on && esp_wifi_ap_get_sta_list(&clients) == ESP_OK && clients.num > 0;
    next_attempt = now + (setup_in_use && !trying_new ? 60 : backoff_seconds) * second;
    backoff_seconds = std::min(backoff_seconds * 2, 30);
}

void handle(const Message &message)
{
    switch (message.event) {
    case Event::disconnected:
        associated = false;
        if (connect_after_disconnect) {
            connect_after_disconnect = false;
            connect_now();
        } else if (attempting || linked) {
            connection_lost(message.reason);
        }
        break;
    case Event::got_ip: {
        if (!associated || connect_after_disconnect) {
            break;  // Stale address from the network being left.
        }
        attempting = false;
        linked = true;
        backoff_seconds = 2;
        if (trying_new) {
            trying_new = false;
            saved = active;
            have_saved = true;
            store_network(&saved);
        }
        char text[16];
        esp_ip4addr_ntoa(&message.ip, text, sizeof(text));
        update_status([&text](Status &s) {
            s.state = State::connected;
            s.ssid = active.ssid;
            s.ip = text;
        });
        if (ap_on) {
            ap_close_at = esp_timer_get_time() + ap_linger;
        }
        ESP_LOGI(tag, "Connected. Open http://%s.local/ or http://%s/", CONFIG_DEVICE_HOSTNAME, text);
        break;
    }
    case Event::submit:
        active = message.credentials;
        trying_new = true;
        tries_left = 2;
        if (linked) {
            offline_since = esp_timer_get_time();
        }
        open_ap();  // Keeps a way in if the new network does not work.
        begin_attempt();
        break;
    case Event::forget:
        store_network(nullptr);
        store_web_password(nullptr);
        saved = active = {};
        have_saved = trying_new = attempting = linked = connect_after_disconnect = false;
        esp_wifi_disconnect();
        update_status([](Status &s) {
            s.state = State::unconfigured;
            s.ssid.clear();
            s.ip.clear();
            s.error.clear();
        });
        open_ap();
        ESP_LOGI(tag, "Saved network erased");
        break;
    }
}

void manage(void *)
{
    offline_since = esp_timer_get_time();
    if (have_saved) {
        active = saved;
        begin_attempt();
    } else {
        open_ap();
    }
    while (true) {
        Message message;
        if (xQueueReceive(queue, &message, pdMS_TO_TICKS(250)) == pdTRUE) {
            handle(message);
        }
        const int64_t now = esp_timer_get_time();
        if (attempting && now >= attempt_deadline) {
            connect_after_disconnect = false;
            esp_wifi_disconnect();
            associated = false;
            connection_lost(0);
        }
        if (!attempting && !linked && (have_saved || trying_new) && now >= next_attempt) {
            begin_attempt();
        }
        if (!linked && have_saved && !ap_on && now - offline_since >= recovery_delay) {
            open_ap();
        }
        if (linked && ap_close_at != 0 && now >= ap_close_at) {
            close_ap();
        }
    }
}

void start_mdns()
{
    ESP_ERROR_CHECK(mdns_init());
    ESP_ERROR_CHECK(mdns_hostname_set(CONFIG_DEVICE_HOSTNAME));
    ESP_ERROR_CHECK(mdns_instance_name_set("Coffee machine"));
    ESP_ERROR_CHECK(mdns_service_add(nullptr, "_http", "_tcp", 80, nullptr, 0));
}
}

void start()
{
    ESP_ERROR_CHECK(esp_netif_init());
    ESP_ERROR_CHECK(esp_event_loop_create_default());
    esp_netif_t *station = esp_netif_create_default_wifi_sta();
    ESP_ERROR_CHECK(esp_netif_set_hostname(station, CONFIG_DEVICE_HOSTNAME));
    ap_netif = esp_netif_create_default_wifi_ap();

    esp_netif_ip_info_t address = {};
    ESP_ERROR_CHECK(esp_netif_str_to_ip4(ap_address, &address.ip));
    address.gw = address.ip;
    ESP_ERROR_CHECK(esp_netif_str_to_ip4("255.255.255.0", &address.netmask));
    ESP_ERROR_CHECK(esp_netif_dhcps_stop(ap_netif));
    ESP_ERROR_CHECK(esp_netif_set_ip_info(ap_netif, &address));
    esp_netif_dns_info_t dns = {};
    dns.ip.type = ESP_IPADDR_TYPE_V4;
    dns.ip.u_addr.ip4 = address.ip;
    uint8_t offer_dns = 1;
    ESP_ERROR_CHECK(esp_netif_dhcps_option(ap_netif, ESP_NETIF_OP_SET, ESP_NETIF_DOMAIN_NAME_SERVER,
                                           &offer_dns, sizeof(offer_dns)));
    ESP_ERROR_CHECK(esp_netif_set_dns_info(ap_netif, ESP_NETIF_DNS_MAIN, &dns));
    ESP_ERROR_CHECK(esp_netif_dhcps_start(ap_netif));

    queue = xQueueCreate(16, sizeof(Message));
    ESP_ERROR_CHECK(queue ? ESP_OK : ESP_ERR_NO_MEM);
    const wifi_init_config_t init = WIFI_INIT_CONFIG_DEFAULT();
    ESP_ERROR_CHECK(esp_wifi_init(&init));
    ESP_ERROR_CHECK(esp_wifi_set_storage(WIFI_STORAGE_RAM));
    ESP_ERROR_CHECK(esp_event_handler_register(WIFI_EVENT, ESP_EVENT_ANY_ID, on_event, nullptr));
    ESP_ERROR_CHECK(esp_event_handler_register(IP_EVENT, IP_EVENT_STA_GOT_IP, on_event, nullptr));
    start_mdns();
    ESP_ERROR_CHECK(esp_wifi_set_mode(WIFI_MODE_STA));
    ESP_ERROR_CHECK(esp_wifi_start());

    load_settings();
    uint8_t mac[6];
    ESP_ERROR_CHECK(esp_read_mac(mac, ESP_MAC_WIFI_SOFTAP));
    char name[32];
    std::snprintf(name, sizeof(name), "CoffeeMachine-%02X%02X", mac[4], mac[5]);
    ap_ssid = name;
    update_status([](Status &s) {
        s.ap_ssid = ap_ssid;
        s.state = have_saved ? State::connecting : State::unconfigured;
    });
    portal_dns::start(address.ip.addr);
    ESP_ERROR_CHECK(xTaskCreatePinnedToCore(manage, "wifi_manager", 6144, nullptr, 5, nullptr,
                                           board::wifi_core) == pdPASS ? ESP_OK : ESP_ERR_NO_MEM);
}

Status status()
{
    std::lock_guard<std::mutex> lock(status_mutex);
    return shared;
}

std::string web_password()
{
    std::lock_guard<std::mutex> lock(status_mutex);
    return web_secret;
}

bool is_valid_web_password(const std::string &value)
{
    return value.empty()
        || (value.size() >= 8 && value.size() <= 32
            && std::all_of(value.begin(), value.end(), [](char c) { return c > ' ' && c <= '~'; }));
}

bool set_web_password(const std::string &value)
{
    return is_valid_web_password(value) && store_web_password(value.c_str());
}

bool is_setup_client(uint32_t ip)
{
    esp_netif_ip_info_t info;
    return status().ap_active && esp_netif_get_ip_info(ap_netif, &info) == ESP_OK
        && (ip & info.netmask.addr) == (info.ip.addr & info.netmask.addr);
}

const char *setup_address()
{
    return ap_address;
}

bool submit(const std::string &ssid, const std::string &secret)
{
    const bool secret_ok = secret.empty() || (secret.size() >= 8 && secret.size() <= 64);
    if (ssid.empty() || ssid.size() > 32 || !secret_ok) {
        return false;
    }
    Message message = {};
    message.event = Event::submit;
    std::memcpy(message.credentials.ssid, ssid.data(), ssid.size());
    std::memcpy(message.credentials.password, secret.data(), secret.size());
    // Visible immediately, so a client polling the status never sees a stale result.
    update_status([&ssid](Status &s) {
        s.state = State::connecting;
        s.ssid = ssid;
        s.ip.clear();
        s.error.clear();
    });
    return xQueueSend(queue, &message, pdMS_TO_TICKS(500)) == pdTRUE;
}

void forget()
{
    Message message = {};
    message.event = Event::forget;
    xQueueSend(queue, &message, portMAX_DELAY);
}

bool scan(std::vector<Network> &networks)
{
    if (esp_wifi_scan_start(nullptr, true) != ESP_OK) {
        return false;
    }
    uint16_t count = 0;
    esp_wifi_scan_get_ap_num(&count);
    count = std::min<uint16_t>(count, 30);
    std::vector<wifi_ap_record_t> records(count);
    if (count == 0) {
        esp_wifi_clear_ap_list();
        return true;
    }
    if (esp_wifi_scan_get_ap_records(&count, records.data()) != ESP_OK) {
        return false;
    }
    for (uint16_t i = 0; i < count; ++i) {  // Strongest first.
        const char *ssid = reinterpret_cast<const char *>(records[i].ssid);
        const bool seen = std::any_of(networks.begin(), networks.end(),
                                      [ssid](const Network &n) { return n.ssid == ssid; });
        if (ssid[0] != '\0' && !seen) {
            networks.push_back({ssid, records[i].rssi, records[i].authmode != WIFI_AUTH_OPEN});
        }
    }
    return true;
}
}
