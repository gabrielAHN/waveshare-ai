#pragma once
/* Host stand-in for the ESP-IDF header of this name: only what helper_voice.c uses (voice_settings_harness.c). */
#include <stdint.h>
#include "esp_err.h"
#define ESP_ERR_NVS_NOT_FOUND 0x1102
#define NVS_READWRITE 1
typedef int nvs_handle_t;
esp_err_t nvs_open(const char *ns, int mode, nvs_handle_t *h);
esp_err_t nvs_get_u64(nvs_handle_t h, const char *key, uint64_t *v);
esp_err_t nvs_set_u64(nvs_handle_t h, const char *key, uint64_t v);
esp_err_t nvs_commit(nvs_handle_t h);
void nvs_close(nvs_handle_t h);
