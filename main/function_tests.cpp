#include "function_tests.h"

#include "board.h"
#include "boiler_heater.h"
#include "pressure_relief_valve.h"
#include "esp_attr.h"
#include "esp_err.h"
#include "esp_timer.h"
#include "freertos/task.h"

#if !CONFIG_ESP_TIMER_SUPPORTS_ISR_DISPATCH_METHOD || !CONFIG_GPIO_CTRL_FUNC_IN_IRAM
#error "Enable ESP Timer ISR dispatch and GPIO control in IRAM in sdkconfig."
#endif

namespace function_tests {
namespace {
constexpr int64_t pulse_us = 2000000;
constexpr TickType_t period_ticks = pdMS_TO_TICKS(10) > 0 ? pdMS_TO_TICKS(10) : 1;
constexpr uint32_t period_us = period_ticks * 1000000U / configTICK_RATE_HZ;
constexpr int64_t command_lifetime_us = 3 * period_us;

portMUX_TYPE mux = portMUX_INITIALIZER_UNLOCKED;
esp_timer_handle_t cutoff;
Output active = Output::none;
Output pending = Output::none;
bool stop_requested = false;
int64_t command_deadline;
int64_t pulse_deadline;
unsigned flash_users;
Timing timing;

class Lock {
public:
    Lock() { portENTER_CRITICAL(&mux); }
    ~Lock() { portEXIT_CRITICAL(&mux); }
};

// This path also runs in the cache-safe timer interrupt.
void IRAM_ATTR turn_off_active()
{
    if (active == Output::heater) {
        boiler_heater::turn_off();
    } else if (active == Output::valve) {
        pressure_relief_valve::turn_off();
    }
    active = Output::none;
    stop_requested = false;
}

bool IRAM_ATTR expire_if_due(int64_t now)
{
    if (active == Output::none || now < pulse_deadline) {
        return false;
    }
    turn_off_active();
    const uint32_t late = esp_timer_get_time() - pulse_deadline;
    if (late > timing.max_cutoff_late_us) {
        timing.max_cutoff_late_us = late;
    }
    return true;
}

void IRAM_ATTR cutoff_alarm(void *)
{
    portENTER_CRITICAL_ISR(&mux);
    // An old interrupt may have been queued just before a stop or rearm.
    expire_if_due(esp_timer_get_time());
    portEXIT_CRITICAL_ISR(&mux);
}

bool idle()
{
    return active == Output::none && pending == Output::none;
}

void service_outputs(int64_t now)
{
    Lock lock;
    if (expire_if_due(now)) {
        esp_timer_stop(cutoff);
    } else if (stop_requested) {
        turn_off_active();
        esp_timer_stop(cutoff);
    }
    if (pending == Output::none) {
        return;
    }
    const Output output = pending;
    pending = Output::none;
    const int64_t start_at = esp_timer_get_time();
    if (start_at >= command_deadline || esp_timer_start_once(cutoff, pulse_us) != ESP_OK) {
        ++timing.dropped_starts;
        return;
    }
    pulse_deadline = start_at + pulse_us;
    active = output;
    if (output == Output::heater) {
        boiler_heater::turn_on();
    } else {
        pressure_relief_valve::turn_on();
    }
}

void record_cycle(int64_t started, int64_t previous, uint32_t work_us)
{
    const uint32_t interval = started - previous;
    const uint32_t jitter = interval > period_us ? interval - period_us : period_us - interval;
    const uint32_t periods = (interval + period_us / 2) / period_us;
    Lock lock;
    ++timing.cycles;
    timing.last_interval_us = interval;
    if (jitter > timing.max_jitter_us) {
        timing.max_jitter_us = jitter;
    }
    if (work_us > timing.max_work_us) {
        timing.max_work_us = work_us;
    }
    if (periods > 1) {
        timing.missed_periods += periods - 1;
    }
    if (work_us >= period_us) {
        ++timing.work_deadline_misses;
    }
}

void control_task(void *)
{
    TickType_t release = xTaskGetTickCount();
    int64_t previous = esp_timer_get_time();
    while (true) {
        xTaskDelayUntil(&release, period_ticks);
        const int64_t now = esp_timer_get_time();
        if (board::has_test_outputs) {
            service_outputs(now);
        }

        // Sensor integration point. Consume the latest timestamped snapshot
        // here, or step a nonblocking acquisition with a verified time budget.
        // Independent output cutoff must remain armed during acquisition.
        const uint32_t work_us = esp_timer_get_time() - now;
        record_cycle(now, previous, work_us);
        previous = now;
        // After a stall, wait for the next tick instead of replaying old work.
        const TickType_t tick = xTaskGetTickCount();
        if (tick - release >= period_ticks) {
            release = tick;
        }
    }
}
}

void initialize()
{
    timing.period_us = period_us;
    if (board::has_test_outputs) {
        esp_timer_create_args_t args = {};
        args.callback = cutoff_alarm;
        args.dispatch_method = ESP_TIMER_ISR;
        args.name = "output_cutoff";
        ESP_ERROR_CHECK(esp_timer_create(&args, &cutoff));
    }
    ESP_ERROR_CHECK(xTaskCreatePinnedToCore(control_task, "brew_control", 3072, nullptr,
                                           board::control_priority, nullptr, board::control_core)
                    == pdPASS ? ESP_OK : ESP_ERR_NO_MEM);
}

Status status()
{
    Lock lock;
    return {active, pending, timing};
}

bool start(Output output)
{
    Lock lock;
    if (!board::has_test_outputs || (output != Output::valve && output != Output::heater)
        || !idle() || flash_users) {
        return false;
    }
    command_deadline = esp_timer_get_time() + command_lifetime_us;
    pending = output;
    return true;
}

void stop(Output output)
{
    Lock lock;
    if (output == Output::none) {
        return;
    }
    if (pending == output) {
        pending = Output::none;
    }
    if (active == output) {
        stop_requested = true;
    }
}

bool try_reserve_flash()
{
    Lock lock;
    if (!idle()) {
        return false;
    }
    ++flash_users;
    return true;
}

void reserve_flash()
{
    {
        Lock lock;
        ++flash_users;
    }
    while (true) {
        {
            Lock lock;
            if (idle()) {
                return;
            }
        }
        vTaskDelay(1);
    }
}

void release_flash()
{
    Lock lock;
    --flash_users;
}
}
