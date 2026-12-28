#pragma once
/* Host stand-in for the ESP-IDF header of this name: only what helper_voice.c uses (voice_settings_harness.c). */
#include "esp_err.h"
typedef struct stub_link *esp_transport_handle_t;
int esp_transport_connect(esp_transport_handle_t t, const char *host, int port, int timeout_ms);
int esp_transport_read(esp_transport_handle_t t, char *buf, int len, int timeout_ms);
int esp_transport_close(esp_transport_handle_t t);
int esp_transport_destroy(esp_transport_handle_t t);
