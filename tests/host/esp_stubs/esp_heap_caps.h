#pragma once
/* Host stand-in for the ESP-IDF header of this name: only what helper_voice.c uses (voice_settings_harness.c). */
#include <stdlib.h>
#define MALLOC_CAP_INTERNAL 1
#define MALLOC_CAP_SPIRAM 2
#define MALLOC_CAP_8BIT 4
#define heap_caps_calloc(n, s, c) calloc(n, s)
#define heap_caps_get_free_size(c) 0u
#define heap_caps_get_minimum_free_size(c) 0u
