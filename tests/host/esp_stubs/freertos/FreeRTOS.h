#pragma once
/* Host stand-in for the ESP-IDF header of this name: only what helper_voice.c uses (voice_settings_harness.c). */
#include <assert.h>
#include <stdint.h>
typedef int BaseType_t;
#define pdPASS 1
#define pdTRUE 1
#define portMAX_DELAY 0xffffffffu
#define pdMS_TO_TICKS(ms) (ms)
