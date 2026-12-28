#include "boiler_heater.h"

#include "driver/gpio.h"
#include "esp_attr.h"
#include "esp_err.h"

namespace boiler_heater {
namespace {
constexpr gpio_num_t control_pin = GPIO_NUM_5;
}

void initialize()
{
    ESP_ERROR_CHECK(gpio_set_level(control_pin, 0));
    ESP_ERROR_CHECK(gpio_set_direction(control_pin, GPIO_MODE_OUTPUT));
}

void turn_on()
{
    gpio_set_level(control_pin, 1);
}

void IRAM_ATTR turn_off()
{
    gpio_set_level(control_pin, 0);
}
}
