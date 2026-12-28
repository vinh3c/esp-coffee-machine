#pragma once
#include <cstdint>
using esp_timer_handle_t = void *;
enum { ESP_TIMER_TASK, ESP_TIMER_ISR };
struct esp_timer_create_args_t {
    void (*callback)(void *);
    int dispatch_method;
    const char *name;
};
int64_t esp_timer_get_time();
int esp_timer_create(const esp_timer_create_args_t *, esp_timer_handle_t *);
int esp_timer_start_once(esp_timer_handle_t, uint64_t);
int esp_timer_stop(esp_timer_handle_t);
