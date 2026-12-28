#include "updater.h"

#include "board.h"
#include "function_tests.h"
#include "version.h"

#include <algorithm>
#include <atomic>
#include <cstring>
#include <memory>
#include <mutex>

#include "esp_app_desc.h"
#include "esp_app_format.h"
#include "esp_crt_bundle.h"
#include "esp_http_client.h"
#include "esp_https_ota.h"
#include "esp_log.h"
#include "esp_ota_ops.h"
#include "esp_system.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "sdkconfig.h"

namespace updater {
namespace {
constexpr char tag[] = "update";
constexpr int64_t stall_limit = 60 * 1000000LL;

std::mutex status_mutex;
Status shared;
std::atomic<bool> busy{false};
std::atomic<bool> confirmed{true};
std::string expected;      // Owned by the running job.
int http_status;

template <typename Change>
void update_status(Change change)
{
    std::lock_guard<std::mutex> lock(status_mutex);
    change(shared);
}

void fail(const char *error)
{
    ESP_LOGE(tag, "Failed: %s", error);
    update_status([error](Status &s) {
        s.state = State::failed;
        s.error = error;
    });
    function_tests::release_flash();
    busy = false;
}

std::string text(const char *field, size_t capacity)
{
    return std::string(field, strnlen(field, capacity));
}

bool same_project(const esp_app_desc_t &image)
{
    return std::strncmp(image.project_name, esp_app_get_description()->project_name,
                        sizeof(image.project_name)) == 0;
}

void restart_soon()
{
    update_status([](Status &s) {
        s.state = State::restarting;
        s.progress = 100;
    });
    const auto restart = [](void *) {
        vTaskDelay(pdMS_TO_TICKS(2000));  // Let the page read the final status.
        esp_restart();
    };
    if (xTaskCreatePinnedToCore(restart, "restart", 3072, nullptr, 5, nullptr,
                                board::wifi_core) != pdPASS) {
        esp_restart();
    }
}

esp_err_t on_http(esp_http_client_event_t *event)
{
    // The code is only known after the headers, so the last event (the
    // disconnect) is what reports a response without a body.
    const int code = esp_http_client_get_status_code(event->client);
    if (code > 0) {
        http_status = code;
    }
    return ESP_OK;
}

// Opens the released image and reads its descriptor without touching flash.
esp_https_ota_handle_t open_release(esp_app_desc_t &image)
{
    esp_http_client_config_t http = {};
    http.url = CONFIG_DEVICE_FIRMWARE_URL;
    http.crt_bundle_attach = esp_crt_bundle_attach;
    http.event_handler = on_http;
    http.timeout_ms = 15000;
    http.buffer_size = 4096;      // GitHub redirects to long signed URLs.
    http.buffer_size_tx = 4096;
    http.keep_alive_enable = true;
    esp_https_ota_config_t config = {};
    config.http_config = &http;
    http_status = 0;
    esp_https_ota_handle_t handle = nullptr;
    if (esp_https_ota_begin(&config, &handle) != ESP_OK) {
        fail(http_status == 404 ? "release_not_found" : "download_failed");
        return nullptr;
    }
    if (esp_https_ota_get_img_desc(handle, &image) != ESP_OK || !same_project(image)) {
        esp_https_ota_abort(handle);
        fail("invalid_image");
        return nullptr;
    }
    return handle;
}

void check_job(void *)
{
    esp_app_desc_t image;
    if (esp_https_ota_handle_t handle = open_release(image)) {
        esp_https_ota_abort(handle);
        const std::string latest = text(image.version, sizeof(image.version));
        const bool newer = version::is_newer(latest.c_str(), esp_app_get_description()->version);
        update_status([&](Status &s) {
            s.latest = latest;
            s.state = newer ? State::available : State::current;
        });
        function_tests::release_flash();
        busy = false;
    }
    vTaskDelete(nullptr);
}

void download(esp_https_ota_handle_t handle)
{
    const int size = esp_https_ota_get_image_size(handle);
    int last_read = 0;
    int64_t last_progress = esp_timer_get_time();
    esp_err_t result;
    while ((result = esp_https_ota_perform(handle)) == ESP_ERR_HTTPS_OTA_IN_PROGRESS) {
        const int read = esp_https_ota_get_image_len_read(handle);
        if (read != last_read) {
            last_read = read;
            last_progress = esp_timer_get_time();
            if (size > 0) {
                const int percent = static_cast<int>(100LL * read / size);
                update_status([percent](Status &s) { s.progress = percent; });
            }
        } else if (esp_timer_get_time() - last_progress > stall_limit) {
            result = ESP_ERR_TIMEOUT;
            break;
        }
    }
    if (result != ESP_OK || !esp_https_ota_is_complete_data_received(handle)) {
        esp_https_ota_abort(handle);
        fail("download_failed");
    } else if (esp_https_ota_finish(handle) != ESP_OK) {
        fail("invalid_image");
    } else {
        restart_soon();
    }
}

void install_job(void *)
{
    esp_app_desc_t image;
    if (esp_https_ota_handle_t handle = open_release(image)) {
        if (text(image.version, sizeof(image.version)) != expected) {
            esp_https_ota_abort(handle);
            fail("release_changed");
        } else {
            download(handle);
        }
    }
    vTaskDelete(nullptr);
}

bool begin_job(State state)
{
    if (busy.exchange(true)) {
        return false;
    }
    if (!function_tests::try_reserve_flash()) {
        busy = false;
        return false;
    }
    update_status([state](Status &s) {
        s.state = state;
        s.progress = 0;
        s.error.clear();
    });
    return true;
}

bool run_job(TaskFunction_t job)
{
    if (xTaskCreatePinnedToCore(job, "update", 10240, nullptr, 4, nullptr,
                                board::wifi_core) != pdPASS) {
        fail("out_of_memory");
        return false;
    }
    return true;
}
}

void initialize()
{
    esp_ota_img_states_t state;
    confirmed = esp_ota_get_state_partition(esp_ota_get_running_partition(), &state) != ESP_OK
        || state != ESP_OTA_IMG_PENDING_VERIFY;
    if (!confirmed) {
        // Hold across the trial until confirmation or rollback has written OTA data.
        function_tests::reserve_flash();
    }
    esp_app_desc_t image;
    const esp_partition_t *invalid = esp_ota_get_last_invalid_partition();
    if (invalid && esp_ota_get_partition_description(invalid, &image) == ESP_OK) {
        update_status([&image](Status &s) { s.rolled_back = text(image.version, sizeof(image.version)); });
    }
    ESP_LOGI(tag, "Running %s%s", esp_app_get_description()->version, confirmed ? "" : " (on trial)");
}

Status status()
{
    std::lock_guard<std::mutex> lock(status_mutex);
    Status copy = shared;
    copy.confirmed = confirmed;
    return copy;
}

bool check()
{
    return begin_job(State::checking) && run_job(check_job);
}

bool install(const std::string &expected_version)
{
    if (!begin_job(State::installing)) {
        return false;
    }
    expected = expected_version;
    return run_job(install_job);
}

bool install_from(Reader read, void *context, size_t size)
{
    constexpr size_t capacity = 4096;
    constexpr size_t descriptor_at = sizeof(esp_image_header_t) + sizeof(esp_image_segment_header_t);
    constexpr size_t header_size = descriptor_at + sizeof(esp_app_desc_t);
    if (!begin_job(State::installing)) {
        return false;
    }
    const esp_partition_t *partition = esp_ota_get_next_update_partition(nullptr);
    if (!partition || size < header_size || size > partition->size) {
        fail("invalid_image");
        return false;
    }
    std::unique_ptr<char[]> buffer(new char[capacity]);
    size_t filled = 0;
    while (filled < header_size) {
        const int count = read(context, buffer.get() + filled, std::min(capacity, size) - filled);
        if (count <= 0) {
            fail("upload_failed");
            return false;
        }
        filled += count;
    }
    esp_app_desc_t image;
    esp_image_header_t header;
    std::memcpy(&header, buffer.get(), sizeof(header));
    std::memcpy(&image, buffer.get() + descriptor_at, sizeof(image));
    if (header.magic != ESP_IMAGE_HEADER_MAGIC || header.chip_id != CONFIG_IDF_FIRMWARE_CHIP_ID
        || image.magic_word != ESP_APP_DESC_MAGIC_WORD || !same_project(image)) {
        fail("invalid_image");
        return false;
    }
    esp_ota_handle_t handle;
    if (esp_ota_begin(partition, OTA_WITH_SEQUENTIAL_WRITES, &handle) != ESP_OK) {
        fail("flash_failed");
        return false;
    }
    size_t written = 0;
    while (true) {
        if (esp_ota_write(handle, buffer.get(), filled) != ESP_OK) {
            esp_ota_abort(handle);
            fail("flash_failed");
            return false;
        }
        written += filled;
        if (written == size) {
            break;
        }
        const int count = read(context, buffer.get(), std::min(capacity, size - written));
        if (count <= 0) {
            esp_ota_abort(handle);
            fail("upload_failed");
            return false;
        }
        filled = count;
    }
    // esp_ota_end() verifies the checksum, hash and chip of the whole image.
    if (esp_ota_end(handle) != ESP_OK || esp_ota_set_boot_partition(partition) != ESP_OK) {
        fail("invalid_image");
        return false;
    }
    restart_soon();
    return true;
}

void confirm()
{
    if (!confirmed.exchange(true)) {
        ESP_ERROR_CHECK(esp_ota_mark_app_valid_cancel_rollback());
        function_tests::release_flash();
        ESP_LOGI(tag, "Firmware confirmed");
    }
}

void roll_back()
{
    if (confirmed.exchange(true)) {
        return;
    }
    ESP_LOGE(tag, "Firmware on trial never became reachable; returning to the previous one");
    esp_ota_mark_app_invalid_rollback_and_reboot();
    esp_restart();
}
}
