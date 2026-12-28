#include "pressure_relief_valve.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

extern "C" void app_main()
{
    pressure_relief_valve::initialize();
    constexpr TickType_t bench_interval = pdMS_TO_TICKS(5000);
    TickType_t last_change = xTaskGetTickCount();
    while (true) {
        vTaskDelayUntil(&last_change, bench_interval);
        pressure_relief_valve::turn_on();
        vTaskDelayUntil(&last_change, bench_interval);
        pressure_relief_valve::turn_off();
    }
}
