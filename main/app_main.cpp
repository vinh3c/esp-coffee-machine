#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

extern "C" void app_main()
{
    while (true) {
        ESP_LOGI("main", "ESP32-S3 Super Mini is running");
        vTaskDelay(pdMS_TO_TICKS(5000));
    }
}
