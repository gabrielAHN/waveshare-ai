#pragma once
/* What the awake board may spend (pure, tests/host/power_save_test.c). On USB everything runs as fast as
 * it can. On battery the screen, the frame rate, the touch poll and the Wi-Fi radio step down with the
 * time since the last touch or button press; one touch brings all of it back at once:
 *   active  the first 3 s: full frame rate and touch rate
 *   calm    up to 25 s: 15 fps, touch every 20 ms
 *   dim     after that, until auto sleep (sleep_policy.h): low brightness, 8 fps, touch every 30 ms
 * An Ask turn never dims and keeps the radio awake (voice needs the low latency). Otherwise the radio
 * dozes between beacons on battery (WIFI_PS_MIN_MODEM). The CPU clock follows the load by itself
 * (esp_pm in power_main.c), so idle time bought here is also time at the low clock.
 *
 * Low power mode (low_power.h: battery at 10 % or less, until charged) on battery spends less again:
 *   active  the first 3 s (same as above, a touch is answered at once): 30 % brightness, 30 fps cap
 *   calm    3 s .. 10 s: 30 % brightness, 10 fps, touch every 20 ms
 *   dim     after 10 s: 8 % brightness, 5 fps, touch every 30 ms
 * and the automatic sleep comes after low_power_auto_sleep_min() = 1 minute (power_main.c). An Ask turn
 * keeps its radio and never dims (30 % brightness, 30 fps while touched, 15 fps after). The live feed keeps
 * its 3 s interval: three requests still fit the 10 s sample lifetime. On USB the mode changes nothing. */
#include <stdbool.h>
#include <stdint.h>

#define SAVE_ACTIVE_MS 3000u
#define SAVE_DIM_MS 25000u
#define SAVE_BRIGHT_USB 70
#define SAVE_BRIGHT_BATTERY 50
#define SAVE_BRIGHT_DIM 15
#define SAVE_LOW_DIM_MS 10000u   /* low power: dims after this idle time */
#define SAVE_BRIGHT_LOW 30       /* low power: active and calm */
#define SAVE_BRIGHT_LOW_DIM 8    /* low power: dim */

typedef struct {
  bool battery;      /* the PMU answered and there is no USB power (unknown counts as USB) */
  bool ask_turn;     /* an Ask turn is recording or running */
  uint32_t idle_ms;  /* since the last touch or button press */
  bool low_power;    /* the low power latch (low_power.h); only counts while on battery */
} save_in;

typedef struct {
  int brightness;  /* percent */
  int frame_ms;    /* shortest time between two frames; 0 = no limit */
  int touch_ms;    /* touch poll */
  int still_ms;    /* wait before looking again when nothing on screen changed */
  int live_ms;     /* wait between two live-feed requests; a sample is good for 10 s (LIVE_TTL_US), so three fit */
  bool wifi_fast;  /* radio always on */
} save_out;

static inline save_out save_decide(const save_in *in) {
  if (!in->battery) return (save_out){SAVE_BRIGHT_USB, 0, 10, 10, 1500, true};
  if (in->low_power) {
    if (in->ask_turn) return (save_out){SAVE_BRIGHT_LOW, in->idle_ms < SAVE_ACTIVE_MS ? 33 : 66, 10, 10, 3000, true};
    if (in->idle_ms < SAVE_ACTIVE_MS) return (save_out){SAVE_BRIGHT_LOW, 33, 10, 10, 3000, false};
    if (in->idle_ms < SAVE_LOW_DIM_MS) return (save_out){SAVE_BRIGHT_LOW, 100, 20, 20, 3000, false};
    return (save_out){SAVE_BRIGHT_LOW_DIM, 200, 30, 30, 3000, false};
  }
  if (in->ask_turn) return (save_out){SAVE_BRIGHT_BATTERY, in->idle_ms < SAVE_ACTIVE_MS ? 0 : 66, 10, 10, 3000, true};
  if (in->idle_ms < SAVE_ACTIVE_MS) return (save_out){SAVE_BRIGHT_BATTERY, 0, 10, 10, 3000, false};
  if (in->idle_ms < SAVE_DIM_MS) return (save_out){SAVE_BRIGHT_BATTERY, 66, 20, 20, 3000, false};
  return (save_out){SAVE_BRIGHT_DIM, 125, 30, 30, 3000, false};
}
