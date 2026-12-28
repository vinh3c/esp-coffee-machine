#include "pressure_relief_valve.h"

#include "driver/gpio.h"
#include "esp_err.h"
#include "esp_log.h"

namespace pressure_relief_valve {
namespace {
constexpr gpio_num_t control_pin = GPIO_NUM_4;
constexpr int active_level = 0;
constexpr int inactive_level = 1;
}

void initialize()
{
    // Preload OFF before enabling the output on the active-low SSR input.
    ESP_ERROR_CHECK(gpio_set_level(control_pin, inactive_level));
    ESP_ERROR_CHECK(gpio_set_direction(control_pin, GPIO_MODE_OUTPUT));
    ESP_LOGI("valve", "Command OFF (GPIO4 HIGH)");
}

void turn_on()
{
    ESP_ERROR_CHECK(gpio_set_level(control_pin, active_level));
    ESP_LOGI("valve", "Command ON (GPIO4 LOW)");
}

void turn_off()
{
    ESP_ERROR_CHECK(gpio_set_level(control_pin, inactive_level));
    ESP_LOGI("valve", "Command OFF (GPIO4 HIGH)");
}
}
