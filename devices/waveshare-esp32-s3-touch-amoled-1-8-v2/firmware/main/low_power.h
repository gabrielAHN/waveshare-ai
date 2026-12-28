#pragma once
/* Low power mode: a latch (pure, tests/host/low_power_test.c).
 *
 * ON   the board runs on battery (no USB power) and the charge is LOW_POWER_ON_PCT (10 %) or less.
 * STAYS ON until the board has been charged: plugging in USB keeps it on (the icon turns into the
 *      charging variant) and it clears at LOW_POWER_OFF_PCT (20 %) or more. Unplugging at 12 % after a
 *      charge from 8 % is still low power. The 20 % counts with or without USB: a board that is charged
 *      while it sleeps and is unplugged before it wakes gives its first reading on battery.
 * A reading that is missing, not valid or not from a battery never turns it on or off by itself.
 * It is saved (NVS key LOW_POWER_NVS_KEY, one write per change, direct_main.c): after a restart, or the power-off
 * of a long sleep, a board at 15 % that was not charged is still in low power.
 *
 * While it is on and the board is on battery, power_save.h spends less (dimmer screen, lower frame
 * rate, auto sleep after low_power_auto_sleep_min() minutes). On USB nothing is slowed down.
 * LOW_POWER_ON_PCT is also the threshold that colours the Battery page (BATTERY_LOW_PCT), so the page and
 * the mode agree. Not related to SLEEP_OFF_LOW_PCT (sleep_policy.h: the board turns itself off when it
 * is asleep and nearly empty), which is unchanged. */
#include <stdbool.h>

#define LOW_POWER_ON_PCT 10
#define LOW_POWER_OFF_PCT 20
#define LOW_POWER_NVS_KEY "low_power"
#define LOW_POWER_AUTO_SLEEP_MIN 1  /* automatic sleep on battery while low (the normal default is 2) */

typedef struct {
  bool on;
} low_power_state;

/* One battery reading. valid = the PMU answered, a battery is present and the percent is 0..100.
 * vbus = USB power is present. Returns the latch after the reading. */
static inline bool low_power_update(low_power_state *s, bool valid, bool vbus, int percent) {
  if (!valid || percent < 0 || percent > 100) return s->on;
  if (percent >= LOW_POWER_OFF_PCT) s->on = false;
  else if (!vbus && percent <= LOW_POWER_ON_PCT) s->on = true;
  return s->on;
}

/* Automatic sleep minutes on battery: the configured minutes, or LOW_POWER_AUTO_SLEEP_MIN when that is
 * shorter. 0 = never stays never (that is a build choice), and a power-off in sleep is not touched. */
static inline int low_power_auto_sleep_min(int configured_min, bool low_on_battery) {
  if (!low_on_battery || configured_min <= 0) return configured_min;
  return configured_min < LOW_POWER_AUTO_SLEEP_MIN ? configured_min : LOW_POWER_AUTO_SLEEP_MIN;
}
