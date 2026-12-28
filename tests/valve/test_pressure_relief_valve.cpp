#include "driver/gpio.h"
#include "pressure_relief_valve.h"

#include <cassert>
#include <string>

namespace {
int gpio4_level = -1;
bool gpio4_output_enabled = false;
}

int gpio_set_level(gpio_num_t pin, unsigned int level)
{
    assert(pin == GPIO_NUM_4);
    gpio4_level = static_cast<int>(level);
    return 0;
}

int gpio_set_direction(gpio_num_t pin, gpio_mode_t mode)
{
    assert(pin == GPIO_NUM_4);
    assert(mode == GPIO_MODE_OUTPUT);
    assert(gpio4_level == 1);  // OFF must already be latched at output enable.
    gpio4_output_enabled = true;
    return 0;
}

int main(int argc, char **argv)
{
    assert(argc == 2);
    const std::string command = argv[1];
    pressure_relief_valve::initialize();
    assert(gpio4_output_enabled);
    assert(gpio4_level == 1);
    if (command == "initialize") {
        return 0;
    }

    pressure_relief_valve::turn_on();
    assert(gpio4_level == 0);
    if (command == "turn_on") {
        return 0;
    }

    assert(command == "turn_off");
    pressure_relief_valve::turn_off();
    assert(gpio4_level == 1);
    return 0;
}
