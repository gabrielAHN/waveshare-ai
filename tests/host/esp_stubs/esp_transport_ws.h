#pragma once
/* Host stand-in for the ESP-IDF header of this name: only what helper_voice.c uses (voice_settings_harness.c). */
#include "esp_transport.h"
typedef enum { WS_TRANSPORT_OPCODES_TEXT = 1, WS_TRANSPORT_OPCODES_BINARY = 2, WS_TRANSPORT_OPCODES_CLOSE = 8, WS_TRANSPORT_OPCODES_FIN = 0x80 } ws_transport_opcodes_t;
esp_transport_handle_t esp_transport_ws_init(esp_transport_handle_t parent);
void esp_transport_ws_set_path(esp_transport_handle_t t, const char *path);
esp_err_t esp_transport_ws_set_subprotocol(esp_transport_handle_t t, const char *p);
esp_err_t esp_transport_ws_set_headers(esp_transport_handle_t t, const char *h);
int esp_transport_ws_get_upgrade_request_status(esp_transport_handle_t t);
int esp_transport_ws_send_raw(esp_transport_handle_t t, int opcode, const char *b, int len, int timeout_ms);
ws_transport_opcodes_t esp_transport_ws_get_read_opcode(esp_transport_handle_t t);
int esp_transport_ws_get_read_payload_len(esp_transport_handle_t t);
