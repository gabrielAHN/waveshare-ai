#pragma once
/* Host stand-in for the ESP-IDF header of this name: only what helper_voice.c uses (voice_settings_harness.c). */
typedef void *TaskHandle_t;
void vTaskDelay(unsigned ticks);
#define uxTaskGetStackHighWaterMark(t) 0u
#define xTaskCreatePinnedToCore(...) (pdPASS)
