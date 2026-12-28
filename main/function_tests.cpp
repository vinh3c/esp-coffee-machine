#include "function_tests.h"

#include "boiler_heater.h"
#include "pressure_relief_valve.h"
#include "esp_err.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"

namespace function_tests {
namespace {
constexpr int64_t pulse_duration = 2 * 1000000LL;
SemaphoreHandle_t mutex;
esp_timer_handle_t timer;
int64_t deadline = 0;
Output active = Output::none;

class Lock {
public:
    Lock() { xSemaphoreTake(mutex, portMAX_DELAY); }
    ~Lock() { xSemaphoreGive(mutex); }
};

void turn_off(Output output)
{
    if (output == Output::heater) {
        boiler_heater::turn_off();
    } else {
        pressure_relief_valve::turn_off();
    }
}

void expire(void *)
{
    Lock lock;
    // A callback queued before Stop must not cancel a newer test.
    if (active != Output::none && esp_timer_get_time() >= deadline) {
        turn_off(active);
        active = Output::none;
    }
}
}

void initialize()
{
    mutex = xSemaphoreCreateMutex();
    ESP_ERROR_CHECK(mutex ? ESP_OK : ESP_ERR_NO_MEM);
    esp_timer_create_args_t args = {};
    args.callback = expire;
    args.name = "output_test";
    ESP_ERROR_CHECK(esp_timer_create(&args, &timer));
}

Output active_output()
{
    Lock lock;
    return active;
}

bool start(Output output)
{
    Lock lock;
    if (output == Output::none || active != Output::none) {
        return false;
    }
    deadline = esp_timer_get_time() + pulse_duration;
    if (esp_timer_start_once(timer, pulse_duration) != ESP_OK) {
        return false;
    }
    active = output;
    if (output == Output::heater) {
        boiler_heater::turn_on();
    } else {
        pressure_relief_valve::turn_on();
    }
    return true;
}

void stop(Output output)
{
    Lock lock;
    if (output == Output::none) {
        return;
    }
    turn_off(output);
    if (active == output) {
        esp_timer_stop(timer);
        active = Output::none;
    }
}
}
