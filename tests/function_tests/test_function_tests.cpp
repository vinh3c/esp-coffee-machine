#include "function_tests.h"
#include "pressure_relief_valve.h"
#include "esp_timer.h"
#include "freertos/semphr.h"

#include <cassert>
#include <string>

namespace {
int64_t now = 100;
bool on = false, locked = false, fail_timer = false;
int starts = 0;
void (*callback)(void *) = nullptr;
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

int main(int argc, char **argv)
{
    assert(argc == 2);
    const std::string command = argv[1];
    function_tests::initialize();
    assert(!function_tests::valve_active() && !on);
    fail_timer = command == "timer_failure";
    if (fail_timer) {
        assert(!function_tests::start_valve());
        assert(!on && !function_tests::valve_active());
        fail_timer = false;
        assert(function_tests::start_valve());
        return 0;
    }
    assert(function_tests::start_valve());
    assert(on && function_tests::valve_active());
    if (command == "duplicate") {
        now += 1000000;
        assert(!function_tests::start_valve());
        assert(starts == 1);
        now += 1000000;
        callback(nullptr);
        assert(!on && !function_tests::valve_active());
    } else if (command == "timeout") {
        now += 1999999;
        callback(nullptr);
        assert(on && function_tests::valve_active());
        ++now;
        callback(nullptr);
        assert(!on && !function_tests::valve_active());
    } else {
        assert(command == "stop" || command == "stale_callback");
        function_tests::stop_valve();
        function_tests::stop_valve();
        assert(!on && !function_tests::valve_active());
        if (command == "stale_callback") {
            now += 1000000;
            assert(function_tests::start_valve());
            now += 1000000;
            callback(nullptr); // The previous pulse's queued callback.
            assert(on && function_tests::valve_active());
            now += 1000000;
            callback(nullptr);
            assert(!on && !function_tests::valve_active());
        }
    }
    assert(!locked);
}
