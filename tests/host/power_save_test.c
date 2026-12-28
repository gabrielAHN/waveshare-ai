/* What the awake board may spend (power_save.h): nothing is saved on USB; on battery the screen, frame
 * rate, touch poll and radio step down with idle time and come back with the next touch. */
#include <assert.h>
#include <stdio.h>
#include "live_state.h"
#include "power_save.h"

static save_out at(bool battery, bool turn, uint32_t idle_ms) {
  save_in in = {.battery = battery, .ask_turn = turn, .idle_ms = idle_ms};
  return save_decide(&in);
}

int main(void) {
  /* USB: full speed whatever the idle time. */
  for (uint32_t t = 0; t < 4000000; t += 100000) {
    save_out o = at(false, false, t);
    assert(o.brightness == SAVE_BRIGHT_USB && !o.frame_ms && o.touch_ms == 10 && o.still_ms == 10 && o.wifi_fast);
  }
  /* Battery: active -> calm -> dim, never spending more as idle time grows. */
  save_out active = at(true, false, 0), calm = at(true, false, SAVE_ACTIVE_MS), dim = at(true, false, SAVE_DIM_MS);
  assert(active.brightness == SAVE_BRIGHT_BATTERY && !active.frame_ms && active.touch_ms == 10 && !active.wifi_fast);
  assert(calm.brightness == SAVE_BRIGHT_BATTERY && calm.frame_ms == 66 && !calm.wifi_fast);
  assert(dim.brightness == SAVE_BRIGHT_DIM && dim.frame_ms == 125 && !dim.wifi_fast);
  save_out last = active;
  for (uint32_t t = 0; t <= 200000; t += 500) {
    save_out o = at(true, false, t);
    assert(o.brightness <= last.brightness && o.frame_ms >= last.frame_ms && o.touch_ms >= last.touch_ms && o.live_ms >= last.live_ms);
    assert(o.live_ms * 3000LL < LIVE_TTL_US);         /* one lost request never empties the water */
    assert(o.touch_ms <= 30 && o.brightness > 0); /* a tap (80 ms or more) is always seen */
    last = o;
  }
  assert(at(true, false, SAVE_ACTIVE_MS - 1).frame_ms == 0 && at(true, false, SAVE_DIM_MS - 1).brightness == SAVE_BRIGHT_BATTERY);
  /* An Ask turn on battery: radio awake, screen never dims. */
  for (uint32_t t = 0; t < 600000; t += 10000) {
    save_out o = at(true, true, t);
    assert(o.wifi_fast && o.brightness == SAVE_BRIGHT_BATTERY && o.touch_ms == 10);
  }
  puts("power_save_test ok");
  return 0;
}
