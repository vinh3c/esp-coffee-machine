#pragma once

#include <cstdint>

namespace function_tests {
enum class Output { none, valve, heater };

struct Timing {
    uint32_t period_us = 0;
    uint32_t cycles = 0;
    uint32_t last_interval_us = 0;
    uint32_t max_jitter_us = 0;
    uint32_t missed_periods = 0;
    uint32_t max_work_us = 0;
    uint32_t work_deadline_misses = 0;
    uint32_t max_cutoff_late_us = 0;
    uint32_t dropped_starts = 0;
};

struct Status {
    Output active;
    Output pending;
    Timing timing;
};

void initialize();
Status status();

// Single pending start, accepted for the next control cycle. Output state
// reports the electrical command, without physical feedback.
bool start(Output output);
void stop(Output output);

// Keep cache-disabling operations outside an admitted pulse. Pair successful
// reservations with release_flash(). Only non-control tasks may wait.
bool try_reserve_flash();
void reserve_flash();
void release_flash();

class FlashGuard {
public:
    FlashGuard() { reserve_flash(); }
    ~FlashGuard() { release_flash(); }
    FlashGuard(const FlashGuard &) = delete;
    FlashGuard &operator=(const FlashGuard &) = delete;
};
}
