#include "function_tests.h"
#include "boiler_heater.h"
#include "driver/gpio.h"
#include "pressure_relief_valve.h"
#include "esp_timer.h"
#include "freertos/task.h"

#include <cassert>
#include <string>

namespace {
using namespace function_tests;
constexpr int64_t pulse_us = 2000000;
int64_t now = 100;
int64_t alarm_at;
int64_t next_release;
bool valve = false, heater = true, heater_configured = false;
bool fail_timer = false, ran_cycle = false;
int starts = 0;
void (*alarm)(void *) = nullptr;
void (*task)(void *) = nullptr;
struct CycleComplete {};

void fire_alarm()
{
    assert(alarm_at != 0);
    now = alarm_at;
    alarm_at = 0;
    alarm(nullptr);
}

void step(int64_t delay = 10000)
{
    ran_cycle = false;
    next_release = now + delay;
    try {
        task(nullptr);
        assert(false);
    } catch (const CycleComplete &) {
    }
}
}

int gpio_set_level(gpio_num_t pin, unsigned level)
{
    assert(pin == GPIO_NUM_5 && level <= 1);
    assert(level == 0 || (heater_configured && alarm_at > now && !valve));
    heater = level == 1;
    return 0;
}

int gpio_set_direction(gpio_num_t pin, gpio_mode_t mode)
{
    assert(pin == GPIO_NUM_5 && mode == GPIO_MODE_OUTPUT && !heater);
    heater_configured = true;
    return 0;
}

void portENTER_CRITICAL(portMUX_TYPE *mux) { assert(!mux->locked); mux->locked = true; }
void portEXIT_CRITICAL(portMUX_TYPE *mux) { assert(mux->locked); mux->locked = false; }

int xTaskCreatePinnedToCore(void (*entry)(void *), const char *, unsigned, void *, int priority,
                           void *, int core)
{
    assert(priority == 23 && core == 1);
    task = entry;
    return pdPASS;
}

TickType_t xTaskGetTickCount() { return now / 10000; }
int xTaskDelayUntil(TickType_t *release, TickType_t interval)
{
    if (ran_cycle) {
        throw CycleComplete{};
    }
    assert(interval == 1);
    *release += interval;
    ran_cycle = true;
    now = next_release;
    return pdPASS;
}

void vTaskDelay(TickType_t tick)
{
    assert(tick == 1);
    assert(!start(Output::valve));
    fire_alarm();
}

int64_t esp_timer_get_time() { return now; }
int esp_timer_create(const esp_timer_create_args_t *args, esp_timer_handle_t *timer)
{
    assert(args->dispatch_method == ESP_TIMER_ISR);
    alarm = args->callback;
    *timer = &alarm_at;
    return 0;
}

int esp_timer_start_once(esp_timer_handle_t, uint64_t duration)
{
    assert(duration == pulse_us && alarm_at == 0);
    ++starts;
    if (fail_timer) {
        return 1;
    }
    alarm_at = now + duration;
    return 0;
}

int esp_timer_stop(esp_timer_handle_t)
{
    alarm_at = 0;
    return 0;
}

namespace pressure_relief_valve {
void turn_on() { assert(alarm_at > now && !heater); valve = true; }
void turn_off() { valve = false; }
}

int main(int argc, char **argv)
{
    assert(argc == 2);
    const std::string command = argv[1];
    boiler_heater::initialize();
    initialize();
    assert(heater_configured && !heater && !valve);
    assert(status().active == Output::none && status().pending == Output::none);

    if (command == "stop") {
        assert(start(Output::valve));
        stop(Output::valve);
        step();
        assert(starts == 0);
        assert(start(Output::valve));
        step();
        stop(Output::valve);
        stop(Output::valve);
        step();
        assert(!valve && alarm_at == 0 && status().active == Output::none);
    } else if (command == "timer_failure") {
        fail_timer = true;
        assert(start(Output::heater));
        step();
        assert(!heater && status().active == Output::none && status().timing.dropped_starts == 1);
        fail_timer = false;
        assert(start(Output::valve));
        step(40000);
        assert(!valve && status().pending == Output::none);
        assert(status().timing.dropped_starts == 2 && status().timing.missed_periods == 3);
        assert(start(Output::valve));
        step();
        assert(valve);
    } else if (command == "heater") {
        assert(start(Output::heater));
        assert(!start(Output::valve) && !try_reserve_flash());
        step();
        assert(heater && !valve && !start(Output::valve));
        stop(Output::valve);
        step();
        assert(heater);
        fire_alarm();
        assert(!heater && status().active == Output::none);
    } else if (command == "flash") {
        assert(try_reserve_flash());
        assert(!start(Output::valve));
        release_flash();
        assert(start(Output::heater));
        step();
        assert(!try_reserve_flash());
        {
            FlashGuard flash;
            assert(!heater && status().active == Output::none);
            assert(!start(Output::valve));
        }
        assert(start(Output::valve));
    } else {
        assert(start(Output::valve));
        assert(!valve && status().pending == Output::valve);
        step();
        assert(valve && status().active == Output::valve);
        const int64_t first_alarm = alarm_at;
        if (command == "stale_callback") {
            stop(Output::valve);
            step();
            assert(start(Output::valve));
            step();
            now = first_alarm;
            alarm(nullptr);
            assert(valve);
        } else if (command == "duplicate") {
            assert(!start(Output::valve));
            assert(alarm_at == first_alarm && starts == 1);
        } else if (command == "fallback") {
            step(pulse_us + 5000);
            assert(!valve && alarm_at == 0 && status().timing.max_cutoff_late_us == 5000);
            return 0;
        } else {
            assert(command == "timeout");
            now = alarm_at - 1;
            alarm(nullptr);
            assert(valve);
        }
        fire_alarm();
        assert(!valve && status().active == Output::none);
    }
}
