#pragma once
#include "FreeRTOS.h"
int xTaskCreatePinnedToCore(void (*task)(void *), const char *, unsigned, void *, int, void *, int);
TickType_t xTaskGetTickCount();
int xTaskDelayUntil(TickType_t *release, TickType_t interval);
void vTaskDelay(TickType_t tick);
