#include "function_tests.h"
#include "boiler_heater.h"
#include "driver/gpio.h"
#include "pressure_relief_valve.h"
#include "esp_timer.h"
#include "freertos/semphr.h"

#include <cassert>
#include <string>

namespace {
using function_tests::Output;
int64_t now = 100;
bool on = false, locked = false, fail_timer = false;
bool heater = true, heater_configured = false;
int starts = 0;
void (*callback)(void *) = nullptr;
}

int gpio_set_level(gpio_num_t pin, unsigned level)
{
    assert(pin == GPIO_NUM_5 && level <= 1);
    assert(level == 0 || (heater_configured && locked && starts > 0 && !fail_timer));
    heater = level == 1;
    return 0;
}

int gpio_set_direction(gpio_num_t pin, gpio_mode_t mode)
{
    assert(pin == GPIO_NUM_5 && mode == GPIO_MODE_OUTPUT && !heater);
    heater_configured = true;
    return 0;
}

SemaphoreHandle_t xSemaphoreCreateMutex() { return &locked; }
int xSemaphoreTake(SemaphoreHandle_t, unsigned) { assert(!locked); locked = true; return 1; }
int xSemaphoreGive(SemaphoreHandle_t) { assert(locked); locked = false; return 1; }
int64_t esp_timer_get_time() { return now; }
int esp_timer_create(const esp_timer_create_args_t *args, esp_timer_handle_t *timer)
{
    callback = args->callback;
    *timer = &on;
    return 0;
}
int esp_timer_start_once(esp_timer_handle_t, uint64_t duration)
{
    assert(locked && duration == 2000000);
    ++starts;
    return fail_timer ? 1 : 0;
}
int esp_timer_stop(esp_timer_handle_t) { assert(locked); return 0; }
namespace pressure_relief_valve {
void turn_on() { assert(locked); on = true; }
void turn_off() { assert(locked); on = false; }
}

bool valve_active() { return function_tests::active_output() == Output::valve; }
bool start_valve() { return function_tests::start(Output::valve); }
void stop_valve() { function_tests::stop(Output::valve); }

int main(int argc, char **argv)
{
    assert(argc == 2);
    const std::string command = argv[1];
    boiler_heater::initialize();
    assert(heater_configured && !heater);
    function_tests::initialize();
    assert(!valve_active() && !on);
    fail_timer = command == "timer_failure";
    if (fail_timer) {
        assert(!function_tests::start(Output::heater));
        assert(!heater && function_tests::active_output() == Output::none);
        assert(!start_valve());
        assert(!on && !valve_active());
        fail_timer = false;
        assert(start_valve());
        return 0;
    }
    if (command == "heater") {
        assert(function_tests::start(Output::heater));
        assert(heater && function_tests::active_output() == Output::heater);
        assert(!function_tests::start(Output::valve));
        assert(!function_tests::start(Output::heater));
        function_tests::stop(Output::valve);
        assert(heater && !on && starts == 1);
        now += 1999999;
        callback(nullptr);
        assert(heater);
        ++now;
        callback(nullptr);
        assert(!heater && function_tests::active_output() == Output::none);
        assert(function_tests::start(Output::heater));
        function_tests::stop(Output::heater);
        function_tests::stop(Output::heater);
        assert(!heater && function_tests::active_output() == Output::none);
        assert(function_tests::start(Output::valve));
        assert(!function_tests::start(Output::heater));
        return 0;
    }
    assert(start_valve());
    assert(on && valve_active());
    if (command == "duplicate") {
        now += 1000000;
        assert(!start_valve());
        assert(starts == 1);
        now += 1000000;
        callback(nullptr);
        assert(!on && !valve_active());
    } else if (command == "timeout") {
        now += 1999999;
        callback(nullptr);
        assert(on && valve_active());
        ++now;
        callback(nullptr);
        assert(!on && !valve_active());
    } else {
        assert(command == "stop" || command == "stale_callback");
        stop_valve();
        stop_valve();
        assert(!on && !valve_active());
        if (command == "stale_callback") {
            now += 1000000;
            assert(start_valve());
            now += 1000000;
            callback(nullptr); // The previous pulse's queued callback.
            assert(on && valve_active());
            now += 1000000;
            callback(nullptr);
            assert(!on && !valve_active());
        }
    }
    assert(!locked);
}
