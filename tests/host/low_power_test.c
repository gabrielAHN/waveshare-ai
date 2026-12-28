/* Low power mode (low_power.h, power_save.h): the latch, what it spends and the shared threshold.
 * ON at 10 % or less on battery; stays on through USB until a charge reaches 20 %; unknown readings change
 * nothing; a restart decides again from the first valid reading; on USB nothing is slowed down. */
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "live_state.h"
#include "battery_estimate.h"
#include "power_save.h"
#include "sleep_policy.h"

/* One reading through the same path the battery poll task uses (battery_update + battery_low_feed). */
static bool feed(low_power_state *lp, battery_estimator *e, int64_t *t, bool ok, bool present, bool vbus, bool charging, int pct) {
  pmu_sample m;
  memset(&m, 0, sizeof m);
  m.ok = ok;
  m.battery = present;
  m.vbus = vbus;
  m.charging = charging;
  m.percent = pct;
  m.vbat_mv = 3700;
  *t += 15LL * 1000 * 1000;
  battery_view v = battery_update(e, &m, *t);
  battery_low_feed(lp, &v);
  return v.low;
}
#define BATT(pct) feed(&lp, &est, &t, true, true, false, false, pct)
#define USB(pct) feed(&lp, &est, &t, true, true, true, true, pct)
#define FRESH() do { memset(&lp, 0, sizeof lp); battery_estimate_reset(&est); t = 0; } while (0)

static save_out at(bool battery, bool low, bool turn, uint32_t idle_ms) {
  save_in in = {.battery = battery, .ask_turn = turn, .idle_ms = idle_ms, .low_power = low};
  return save_decide(&in);
}

int main(void) {
  low_power_state lp;
  battery_estimator est;
  int64_t t;
  FRESH();
  /* One threshold: the Battery page's red and the mode. */
  assert(LOW_POWER_ON_PCT == 10 && LOW_POWER_OFF_PCT == 20 && BATTERY_LOW_PCT == LOW_POWER_ON_PCT);
  assert(SLEEP_OFF_LOW_PCT == 5);  /* the asleep-and-nearly-empty power off is not part of this mode */

  /* 11 % is not low power, 10 % is. */
  assert(!BATT(100) && !BATT(50) && !BATT(12) && !BATT(11));
  assert(BATT(10));
  /* Staying on battery: higher or lower, it stays on. */
  assert(BATT(9) && BATT(3) && BATT(0));
  assert(BATT(15) && BATT(19));  /* a gauge that re-learns upwards a little does not clear it */
  /* Plugged in: still on (charging icon) until 20 %. */
  assert(USB(15) && USB(19));
  assert(!USB(20));
  /* Cleared: 20 % on battery is not low power, and it stays off down to 11 %. */
  assert(!BATT(20) && !BATT(11));
  assert(BATT(10));

  /* Unplug at 12 % after a charge from 8 %: still low power. */
  FRESH();
  assert(BATT(8));
  assert(USB(9) && USB(11) && USB(12));
  assert(BATT(12));
  assert(BATT(12) && BATT(11));
  /* ... and charging on to 20 % ends it for good. */
  assert(USB(19) && !USB(20) && !BATT(19) && !BATT(15) && !BATT(11));

  /* Charged while asleep (no readings then) and unplugged before the wake: the first reading is on battery. */
  FRESH();
  assert(BATT(8));
  assert(!BATT(90) && !BATT(11));

  /* USB never turns it on: plugged in at 5 % is not low power, an unplug at 5 % is. */
  FRESH();
  assert(!USB(5) && !USB(8) && !USB(10));
  assert(BATT(10));

  /* Unknown, missing or invalid readings change nothing, in either state. */
  FRESH();
  assert(!feed(&lp, &est, &t, false, false, false, false, -1));          /* PMU error, nothing known */
  assert(!feed(&lp, &est, &t, true, false, false, false, -1));           /* no battery */
  assert(!feed(&lp, &est, &t, true, true, false, false, -1));            /* percent unknown */
  assert(!feed(&lp, &est, &t, true, true, false, false, 3000));          /* garbage percent */
  assert(BATT(10));
  assert(feed(&lp, &est, &t, false, false, false, false, -1));           /* PMU error while on: stays on */
  assert(feed(&lp, &est, &t, true, false, true, false, -1));             /* no battery, USB: stays on */
  assert(feed(&lp, &est, &t, true, true, true, true, -1));               /* percent unknown on USB: stays on */
  assert(low_power_update(&lp, true, true, 250) && low_power_update(&lp, true, true, -5));  /* out of range: stays on */
  assert(lp.on);
  {
    battery_view unk = {0};  /* before the first reading: known = false */
    unk.vbus = true;
    unk.percent = 99;
    battery_low_feed(&lp, &unk);
    assert(unk.low && lp.on);  /* not a reading: no clear */
  }
  assert(!USB(25));

  /* A reboot at 10 % or less on battery: a fresh latch turns on from the first valid reading. */
  FRESH();
  assert(!feed(&lp, &est, &t, false, false, false, false, -1));          /* the first poll may fail */
  assert(BATT(7));
  FRESH();
  assert(!BATT(11));
  FRESH();
  assert(BATT(10));

  /* ---- what it spends (power_save.h) ---- */
  /* USB: nothing is slowed down, low power or not. */
  for (uint32_t i = 0; i < 4000000; i += 50000) {
    save_out a = at(false, true, false, i), b = at(false, false, false, i);
    assert(!memcmp(&a, &b, sizeof a) && a.brightness == SAVE_BRIGHT_USB && !a.frame_ms && a.wifi_fast);
  }
  /* Battery without the mode: unchanged (power_save_test.c pins the numbers). */
  assert(at(true, false, false, 0).brightness == SAVE_BRIGHT_BATTERY && at(true, false, false, 0).frame_ms == 0);
  /* Battery with the mode: less in every step, never more as time passes. */
  save_out normal_last = at(true, false, false, 0), last = at(true, true, false, 0);
  assert(last.brightness == SAVE_BRIGHT_LOW && last.brightness < SAVE_BRIGHT_BATTERY && last.frame_ms >= 33 && !last.wifi_fast);
  for (uint32_t i = 0; i <= 300000; i += 250) {
    save_out o = at(true, true, false, i), n = at(true, false, false, i);
    assert(o.brightness < n.brightness || o.brightness <= SAVE_BRIGHT_LOW_DIM);
    assert(o.brightness <= last.brightness && o.frame_ms >= last.frame_ms && o.touch_ms >= last.touch_ms && o.live_ms >= last.live_ms);
    assert(o.frame_ms >= n.frame_ms && o.frame_ms > 0);                 /* a frame-rate cap from the first millisecond */
    assert(o.brightness > 0 && o.brightness <= SAVE_BRIGHT_LOW && o.touch_ms <= 30);  /* a tap is always seen */
    assert(o.live_ms * 3000LL < LIVE_TTL_US);                           /* three requests fit the 10 s sample lifetime */
    assert(o.live_ms >= n.live_ms);
    last = o;
  }
  (void)normal_last;
  /* The first seconds after a touch stay usable: bright enough, 30 fps, quick touch poll. */
  save_out first = at(true, true, false, 0);
  assert(first.brightness == SAVE_BRIGHT_LOW && first.frame_ms == 33 && first.touch_ms == 10 && first.still_ms == 10);
  assert(at(true, true, false, SAVE_ACTIVE_MS - 1).brightness == SAVE_BRIGHT_LOW && at(true, true, false, SAVE_ACTIVE_MS - 1).frame_ms == 33);
  assert(at(true, true, false, SAVE_LOW_DIM_MS - 1).brightness == SAVE_BRIGHT_LOW && at(true, true, false, SAVE_LOW_DIM_MS).brightness == SAVE_BRIGHT_LOW_DIM);
  assert(SAVE_LOW_DIM_MS < SAVE_DIM_MS);  /* it dims sooner than the normal 25 s */
  /* An Ask turn still works: radio awake, screen never dims, touch every 10 ms, a frame cap but not a crawl. */
  for (uint32_t i = 0; i < 600000; i += 7000) {
    save_out o = at(true, true, true, i);
    assert(o.wifi_fast && o.brightness == SAVE_BRIGHT_LOW && o.touch_ms == 10 && o.frame_ms > 0 && o.frame_ms <= 66);
  }
  assert(at(true, true, true, 0).frame_ms == 33);
  /* The mode only counts on battery: an Ask turn on USB is as before. */
  assert(at(false, true, true, 0).brightness == SAVE_BRIGHT_USB);

  /* ---- automatic sleep (power_main.c passes this to sleep_decide) ---- */
  assert(low_power_auto_sleep_min(2, true) == 1 && low_power_auto_sleep_min(2, false) == 2);
  assert(low_power_auto_sleep_min(1, true) == 1 && low_power_auto_sleep_min(0, true) == 0 && low_power_auto_sleep_min(30, true) == 1);
  assert(low_power_auto_sleep_min(120, true) == 1 && low_power_auto_sleep_min(2, false) == 2);
  {
    /* On battery in low power the board goes to sleep after a minute (it was two), not on USB, not during an Ask turn. */
    sleep_in in = {.vbus_known = true, .vbus = false, .auto_min = low_power_auto_sleep_min(2, true), .idle_ms = 59999};
    assert(!sleep_decide(&in).enter);
    in.idle_ms = 60000;
    assert(sleep_decide(&in).enter);
    in.ask_turn = true;
    assert(!sleep_decide(&in).enter);
    in.ask_turn = false;
    in.vbus = true;
    in.auto_min = low_power_auto_sleep_min(2, false);
    in.idle_ms = 3600000;
    assert(!sleep_decide(&in).enter);
    /* The protection that turns an asleep, nearly empty board off is the same as before. */
    sleep_in z = {.asleep = true, .vbus_known = true, .quiet = true, .off_min = 10, .pct = SLEEP_OFF_LOW_PCT, .asleep_ms = 1000};
    assert(sleep_decide(&z).power_off);
    z.pct = SLEEP_OFF_LOW_PCT + 1;
    assert(!sleep_decide(&z).power_off);
  }
  puts("low_power_test: latch (10 / 11 %, unplug at 12 %, clear at 20 %, unknown readings, USB, reboot), spending, auto sleep: PASS");
  return 0;
}
