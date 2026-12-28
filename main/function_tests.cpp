#include "function_tests.h"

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

class Lock {
public:
    Lock() { xSemaphoreTake(mutex, portMAX_DELAY); }
    ~Lock() { xSemaphoreGive(mutex); }
};

void expire(void *)
{
    Lock lock;
    // A callback queued before Stop must not cancel a newer test.
    if (deadline != 0 && esp_timer_get_time() >= deadline) {
        pressure_relief_valve::turn_off();
        deadline = 0;
    }
}
}

void initialize()
{
    mutex = xSemaphoreCreateMutex();
    ESP_ERROR_CHECK(mutex ? ESP_OK : ESP_ERR_NO_MEM);
    esp_timer_create_args_t args = {};
    args.callback = expire;
    args.name = "valve_test";
    ESP_ERROR_CHECK(esp_timer_create(&args, &timer));
}

bool valve_active()
{
    Lock lock;
    return deadline != 0;
}

bool start_valve()
{
    Lock lock;
    if (deadline != 0) {
        return false;
    }
    deadline = esp_timer_get_time() + pulse_duration;
    pressure_relief_valve::turn_on();
    if (esp_timer_start_once(timer, pulse_duration) != ESP_OK) {
        pressure_relief_valve::turn_off();
        deadline = 0;
        return false;
    }
    return true;
}

void stop_valve()
{
    Lock lock;
    esp_timer_stop(timer);
    pressure_relief_valve::turn_off();
    deadline = 0;
}
}
