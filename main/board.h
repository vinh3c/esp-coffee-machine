#pragma once

#include "sdkconfig.h"
#include "freertos/FreeRTOS.h"

namespace board {
#if CONFIG_IDF_TARGET_ESP32S3
constexpr bool has_test_outputs = true;
constexpr bool has_boot_reset = true;
#else
constexpr bool has_test_outputs = false;
constexpr bool has_boot_reset = false;
#endif

#if CONFIG_ESP_WIFI_TASK_PINNED_TO_CORE_1
constexpr int wifi_core = configNUMBER_OF_CORES > 1 ? 1 : 0;
#else
constexpr int wifi_core = 0;
#endif
constexpr int control_core = configNUMBER_OF_CORES == 1 ? 0 : 1 - wifi_core;
// Leave the SDK IPC priority available. On one core also yield to Wi-Fi at 23.
constexpr int control_priority = configMAX_PRIORITIES - (configNUMBER_OF_CORES == 1 ? 3 : 2);
}
