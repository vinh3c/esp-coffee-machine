#include "pressure_relief_valve.h"
#include "boiler_heater.h"
#include "board.h"
#include "function_tests.h"
#include "updater.h"
#include "web_server.h"
#include "wifi_manager.h"

#include "driver/gpio.h"
#include "esp_err.h"
#include "esp_system.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "nvs_flash.h"

namespace {
constexpr gpio_num_t boot_button = GPIO_NUM_0;
constexpr int64_t forget_hold = 5 * 1000000LL;
constexpr int64_t trial_limit = 3 * 60 * 1000000LL;

void outputs_off()
{
    boiler_heater::turn_off();
    pressure_relief_valve::turn_off();
}

void initialize_storage()
{
    esp_err_t result = nvs_flash_init();
    if (result == ESP_ERR_NVS_NO_FREE_PAGES || result == ESP_ERR_NVS_NEW_VERSION_FOUND) {
        ESP_ERROR_CHECK(nvs_flash_erase());
        result = nvs_flash_init();
    }
    ESP_ERROR_CHECK(result);
}

bool reachable()
{
    const wifi_manager::Status wifi = wifi_manager::status();
    return wifi.state == wifi_manager::State::connected
        || (wifi.state == wifi_manager::State::unconfigured && wifi.ap_active);
}
}

extern "C" void app_main()
{
    if constexpr (board::has_test_outputs) {
        boiler_heater::initialize();
        pressure_relief_valve::initialize();
        ESP_ERROR_CHECK(esp_register_shutdown_handler(outputs_off));
    }
    if constexpr (board::has_boot_reset) {
        ESP_ERROR_CHECK(gpio_set_direction(boot_button, GPIO_MODE_INPUT));
        ESP_ERROR_CHECK(gpio_set_pull_mode(boot_button, GPIO_PULLUP_ONLY));
    }
    function_tests::initialize();
    initialize_storage();
    updater::initialize();
    wifi_manager::start();
    web_server::start();

    int64_t pressed_at = 0;
    bool handled = false;
    while (true) {
        vTaskDelay(pdMS_TO_TICKS(50));
        const int64_t now = esp_timer_get_time();
        if constexpr (board::has_boot_reset) {
            if (gpio_get_level(boot_button) != 0) {
                pressed_at = 0;
                handled = false;
            } else if (pressed_at == 0) {
                pressed_at = now;
            } else if (!handled && now - pressed_at >= forget_hold) {
                handled = true;
                wifi_manager::forget();
            }
        }

        // A new image must prove that it can still be reached for updates.
        if (!updater::status().confirmed) {
            if (reachable()) {
                updater::confirm();
            } else if (now >= trial_limit) {
                updater::roll_back();
            }
        }
    }
}
