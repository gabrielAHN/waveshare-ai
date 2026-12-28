#pragma once
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"
#include "home_ui.h"
/* One low-priority worker owns NVS and Wi-Fi API calls. No display access. */
void home_wifi_start(home_ui *ui,SemaphoreHandle_t lock);
/* Radio always on (USB power, or an Ask turn so voice uploads are not paced by DTIM wake-ups) or dozing
 * between beacons. Safe from any task and cheap: the Wi-Fi worker applies a change. */
void home_wifi_fast(bool fast);
/* Sleep (power_main.c): true = disconnect and stop the radio, false = start it again and rejoin the
 * saved network in the background. Returns at once; the Wi-Fi worker applies it. */
void home_wifi_sleep(bool asleep);
/* The worker has stopped the radio for sleep (light sleep needs Wi-Fi stopped). */
bool home_wifi_is_asleep(void);
