#pragma once
using TickType_t = unsigned;
struct portMUX_TYPE { bool locked; };
#define portMUX_INITIALIZER_UNLOCKED {false}
#define configNUMBER_OF_CORES 2
#define configMAX_PRIORITIES 25
#define configTICK_RATE_HZ 100
constexpr int pdPASS = 1;
constexpr TickType_t pdMS_TO_TICKS(unsigned ms) { return ms / 10; }
void portENTER_CRITICAL(portMUX_TYPE *mux);
void portEXIT_CRITICAL(portMUX_TYPE *mux);
#define portENTER_CRITICAL_ISR portENTER_CRITICAL
#define portEXIT_CRITICAL_ISR portEXIT_CRITICAL
