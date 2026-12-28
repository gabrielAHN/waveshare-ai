#pragma once
/* Host stand-in for the ESP-IDF header of this name: only what helper_voice.c uses (voice_settings_harness.c). */
typedef int *SemaphoreHandle_t;
void xSemaphoreTake(SemaphoreHandle_t s, unsigned ticks);
void xSemaphoreGive(SemaphoreHandle_t s);
