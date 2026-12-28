#pragma once
/* Host stand-in for the ESP-IDF header of this name: only what helper_voice.c uses (voice_settings_harness.c). */
typedef void *esp_codec_dev_handle_t;
#define ESP_CODEC_DEV_OK 0
typedef struct { int bits_per_sample, channel, sample_rate; } esp_codec_dev_sample_info_t;
int esp_codec_dev_open(esp_codec_dev_handle_t d, esp_codec_dev_sample_info_t *fs);
int esp_codec_dev_close(esp_codec_dev_handle_t d);
int esp_codec_dev_read(esp_codec_dev_handle_t d, void *p, int n);
int esp_codec_dev_write(esp_codec_dev_handle_t d, void *p, int n);
int esp_codec_dev_set_in_gain(esp_codec_dev_handle_t d, float db);
int esp_codec_dev_set_out_vol(esp_codec_dev_handle_t d, int v);
