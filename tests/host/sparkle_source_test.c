/* What drives the Sparkles: Hermes sessions (default) / Home Assistant / Off (sparkle_source.h, home_ui.h).
 * Default, tap order, the stored byte (unknown values), the readings -> live view conversion and its levels, the 45 s
 * hold (no flicker between two 10 s polls), no mixing of the two sources, polling rules, and that bubbles, glows
 * and sparkle density follow the chosen source on Home and on the Sparkles page in every style. Default host build
 * (both providers, every tile on). */
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "home_render.h"

#define S1 (1000LL * 1000)
static uint16_t pa[SPARKLES_PIXELS], pb[SPARKLES_PIXELS];

/* A reading set: q[i] = SQ_GOOD / SQ_MEDIUM / SQ_BAD, or -1 = unknown. Received at `at`, polled fine. */
static void readings(home_ui *s, const int q[SENSORS_COUNT], int64_t at) {
  memset(&s->sensors, 0, sizeof s->sensors);
  s->sensors.data.valid = true;
  s->sensors.data.state = SS_OK;
  s->sensors.data.received_us = at;
  s->sensors.http = 200;
  s->sensors.attempts = 1;
  s->sensors.attempt_us = at;
  for (int i = 0; i < SENSORS_COUNT; i++) {
    sensors_row *r = &s->sensors.data.r[i];
    r->known = q[i] >= 0;
    r->quality = (uint8_t)(q[i] >= 0 ? q[i] : SQ_UNKNOWN);
    r->x10 = 100;
  }
}
static home_ui board(int page, sparkle_mode m) {
  home_ui s;
  memset(&s, 0, sizeof s);
  s.page = (home_page)page;
  s.saved = s.connected = true;
  s.pair.state = PAIR_ENROLLED_UNPAIRED;
  s.live_now_us = 200 * S1;
  s.input.stamp_us = s.live_now_us;
  s.session_off = m == SPARKLE_OFF;
  s.session_src = m == SPARKLE_HA ? SPARKLE_SRC_HA : SPARKLE_SRC_HERMES;
  return s;
}

static void modes(void) {
  /* default = Hermes sessions; Off wins; Home Assistant only with its plugin */
  assert(sparkle_mode_make(false, 0, true) == SPARKLE_HERMES && sparkle_mode_make(false, 0, false) == SPARKLE_HERMES);
  assert(sparkle_mode_make(false, SPARKLE_SRC_HA, true) == SPARKLE_HA && sparkle_mode_make(false, SPARKLE_SRC_HA, false) == SPARKLE_HERMES);
  assert(sparkle_mode_make(true, SPARKLE_SRC_HA, true) == SPARKLE_OFF && sparkle_mode_make(true, 0, false) == SPARKLE_OFF);
  assert(sparkle_mode_make(false, 77, true) == SPARKLE_HERMES);   /* an unknown source = Hermes */
  home_ui z;
  memset(&z, 0, sizeof z);
  assert(home_sparkle_mode(&z) == SPARKLE_HERMES);
  /* tap order: Hermes -> Home Assistant -> Off -> Hermes; Hermes <-> Off without the plugin */
  assert(sparkle_mode_next(SPARKLE_HERMES, true) == SPARKLE_HA && sparkle_mode_next(SPARKLE_HA, true) == SPARKLE_OFF &&
         sparkle_mode_next(SPARKLE_OFF, true) == SPARKLE_HERMES);
  assert(sparkle_mode_next(SPARKLE_HERMES, false) == SPARKLE_OFF && sparkle_mode_next(SPARKLE_OFF, false) == SPARKLE_HERMES);
  assert(sparkle_mode_next(SPARKLE_HA, false) == SPARKLE_OFF);    /* never reachable, but never stuck */
  /* the stored byte: 0 off, 1 Hermes, 2 Home Assistant; absent (-2), unreadable (-1), unknown = Hermes */
  assert(sparkle_mode_encode(SPARKLE_OFF) == 0 && sparkle_mode_encode(SPARKLE_HERMES) == 1 && sparkle_mode_encode(SPARKLE_HA) == 2);
  for (int m = SPARKLE_OFF; m <= SPARKLE_HA; m++) assert(sparkle_mode_decode(sparkle_mode_encode((sparkle_mode)m), true) == (sparkle_mode)m);
  assert(sparkle_mode_decode(0, true) == SPARKLE_OFF && sparkle_mode_decode(0, false) == SPARKLE_OFF);
  assert(sparkle_mode_decode(1, true) == SPARKLE_HERMES && sparkle_mode_decode(2, true) == SPARKLE_HA);
  assert(sparkle_mode_decode(2, false) == SPARKLE_HERMES);        /* stored 2 without the plugin */
  const int odd[] = {-2, -1, 3, 4, 7, 100, 127, 128, 254, 255, 256, 1000};
  for (unsigned i = 0; i < sizeof odd / sizeof *odd; i++)
    assert(sparkle_mode_decode(odd[i], true) == SPARKLE_HERMES && sparkle_mode_decode(odd[i], false) == SPARKLE_HERMES);
  /* words: the row, the log, the menu (22 small characters at most) */
  assert(!strcmp(sparkle_mode_label(SPARKLE_HERMES), "Hermes sessions") && !strcmp(sparkle_mode_label(SPARKLE_HA), "Home Assistant") &&
         !strcmp(sparkle_mode_label(SPARKLE_OFF), "Off"));
  assert(!strcmp(sparkle_mode_name(SPARKLE_HERMES), "hermes") && !strcmp(sparkle_mode_name(SPARKLE_HA), "home_assistant") &&
         !strcmp(sparkle_mode_name(SPARKLE_OFF), "off"));
  for (int m = SPARKLE_OFF; m <= SPARKLE_HA; m++) {
    assert(strlen(sparkle_mode_summary((sparkle_mode)m)) <= 22 && strlen(sparkle_mode_label((sparkle_mode)m)) * 18 <= SET_W - 2 * SET_PAD);
    for (int n = m + 1; n <= SPARKLE_HA; n++) assert(strcmp(sparkle_mode_summary((sparkle_mode)m), sparkle_mode_summary((sparkle_mode)n)));
  }
}

/* One reading set -> (count, idle count, level), every entry id fixed and ascending, provider unknown. */
static void expect(const int q[SENSORS_COUNT], unsigned count, unsigned idle, unsigned level) {
  home_ui s = board(SPARKLES, SPARKLE_HA);
  readings(&s, q, 100 * S1);
  live_state l;
  sparkle_from_sensors(&l, &s.sensors, 100 * S1 + 1);
  assert(l.valid && l.count == count && l.idle_count == idle && l.level == level && l.received_us == 100 * S1 + 1);
  assert(l.level < LIVE_LEVELS && (live_working(&l) > 0 || l.level == 0) && live_working(&l) == count - idle);
  uint64_t prev = 0;
  for (unsigned i = 0; i < l.count; i++) {
    assert(l.ids[i] > prev && l.providers[i] == LIVE_PROVIDER_UNKNOWN);
    prev = l.ids[i];
  }
  /* the same frame as the bridge would send it: it decodes (valid ascending ids, level 0 without a working one) */
  unsigned char w[8 + LIVE_MAX * 10];
  memset(w, 0, sizeof w);
  memcpy(w, "WLS4", 4);
  w[4] = (unsigned char)count;
  w[6] = (unsigned char)l.level;
  for (unsigned i = 0; i < l.count; i++) {
    w[8 + i * 10] = (unsigned char)l.ids[i];
    w[17 + i * 10] = !l.idle[i];
  }
  live_state d;
  assert(live_decode(&d, w, 8 + count * 10, 5) && d.count == l.count && d.idle_count == l.idle_count && d.level == l.level);
}
static void conversion(void) {
  const int good[6] = {SQ_GOOD, SQ_GOOD, SQ_GOOD, SQ_GOOD, SQ_GOOD, SQ_GOOD};
  expect(good, 6, 6, 0);                                            /* all good: six idle glows, calm */
  const int none[6] = {-1, -1, -1, -1, -1, -1};
  expect(none, 0, 0, 0);                                            /* fresh but nothing known: no entries */
  const int one_med[6] = {SQ_GOOD, SQ_MEDIUM, SQ_GOOD, SQ_GOOD, SQ_GOOD, SQ_GOOD};
  expect(one_med, 6, 5, 1);                                         /* one medium: 1 */
  const int two_med[6] = {SQ_MEDIUM, SQ_GOOD, SQ_GOOD, SQ_GOOD, SQ_MEDIUM, SQ_GOOD};
  expect(two_med, 6, 4, 2);                                         /* more than one: 2 */
  const int all_med[6] = {SQ_MEDIUM, SQ_MEDIUM, SQ_MEDIUM, SQ_MEDIUM, SQ_MEDIUM, SQ_MEDIUM};
  expect(all_med, 6, 0, 2);
  const int one_bad[6] = {SQ_GOOD, SQ_GOOD, SQ_GOOD, SQ_GOOD, SQ_GOOD, SQ_BAD};
  expect(one_bad, 6, 5, 3);                                         /* one bad: 3 */
  const int bad_med[6] = {SQ_MEDIUM, SQ_GOOD, SQ_GOOD, SQ_GOOD, SQ_BAD, SQ_GOOD};
  expect(bad_med, 6, 4, 4);                                         /* a bad and another off: 4 */
  const int two_bad[6] = {SQ_GOOD, SQ_GOOD, SQ_GOOD, SQ_BAD, SQ_BAD, SQ_GOOD};
  expect(two_bad, 6, 4, 4);
  const int all_bad[6] = {SQ_BAD, SQ_BAD, SQ_BAD, SQ_BAD, SQ_BAD, SQ_BAD};
  expect(all_bad, 6, 0, 4);
  const int pm_only[6] = {-1, -1, -1, SQ_GOOD, SQ_BAD, -1};         /* unknown rows are skipped, ids stay the row's */
  expect(pm_only, 2, 1, 3);
  home_ui s = board(SPARKLES, SPARKLE_HA);
  readings(&s, pm_only, 100 * S1);
  live_state l;
  sparkle_from_sensors(&l, &s.sensors, 101 * S1);
  assert(l.ids[0] == SENSORS_PM1 + 1 && l.ids[1] == SENSORS_PM25 + 1 && l.idle[0] && !l.idle[1]);
  /* the level never goes down as readings get worse (monotone in the worst, then in how many) */
  int worse[5][6] = {{0, 0, 0, 0, 0, 0}, {1, 0, 0, 0, 0, 0}, {1, 1, 0, 0, 0, 0}, {2, 0, 0, 0, 0, 0}, {2, 1, 0, 0, 0, 0}};
  unsigned last = 0;
  for (int k = 0; k < 5; k++) {
    readings(&s, worse[k], 100 * S1);
    sparkle_from_sensors(&l, &s.sensors, 100 * S1);
    assert(l.level >= last);
    last = l.level;
  }
}

static void freshness(void) {
  const int mixed[6] = {SQ_GOOD, SQ_MEDIUM, SQ_GOOD, SQ_GOOD, SQ_BAD, SQ_GOOD};
  home_ui s = board(SPARKLES, SPARKLE_HA);
  int64_t at = 100 * S1;
  readings(&s, mixed, at);
  /* a reading holds for 45 s (sensors_fresh), not the 10 s of the Hermes feed: the owner builds the view each frame */
  for (int64_t d = 0; d <= SENSORS_FRESH_US; d += S1 / 2) {
    s.live_now_us = at + d;
    home_sparkle_view(&s, s.live_now_us);
    assert(live_fresh(&s.live, s.live_now_us) && home_live_points(&s) == 6 && home_live_density(&s) == 1 + 4);
  }
  assert(SENSORS_FRESH_US > 4 * SENSORS_POLL_US && SENSORS_FRESH_US > LIVE_TTL_US);
  s.live_now_us = at + SENSORS_FRESH_US + 1;
  home_sparkle_view(&s, s.live_now_us);
  assert(!s.live.valid && s.live.count == 0 && home_live_points(&s) == 0 && home_live_density(&s) == 0);   /* stale: calm water */
  /* a later poll that failed keeps the last good reading until it is 45 s old; a newer one replaces it */
  readings(&s, mixed, at);
  s.sensors.fails = 3;
  s.sensors.attempt_us = at + 40 * S1;
  s.live_now_us = at + 44 * S1;
  home_sparkle_view(&s, s.live_now_us);
  assert(home_live_points(&s) == 6);
  /* signed out (409), refused / unreachable / not set up, never read: nothing */
  home_ui f = s;
  f.sensors.http = 409;
  home_sparkle_view(&f, f.live_now_us);
  assert(!f.live.valid && !home_live_points(&f));
  for (int st = SS_SETUP; st <= SS_REFUSED; st++) {
    f = s;
    f.sensors.data.state = (uint8_t)st;
    home_sparkle_view(&f, f.live_now_us);
    assert(!f.live.valid && !home_live_points(&f) && home_live_density(&f) == 0);
  }
  f = s;
  memset(&f.sensors, 0, sizeof f.sensors);
  home_sparkle_view(&f, f.live_now_us);
  assert(!f.live.valid);
  f = s;
  f.phone_ha.st.valid = true;
  f.phone_ha.st.state = PH_NONE;   /* the provider says signed out: no entries at once, even with a young reading */
  home_sparkle_view(&f, f.live_now_us);
  assert(!f.live.valid && !home_live_points(&f));
  f = s;
  f.phone_ha.absent = true;        /* not set up on the bridge */
  home_sparkle_view(&f, f.live_now_us);
  assert(!f.live.valid);
  f = s;
  f.phone_ha.st.valid = true;
  f.phone_ha.st.state = PH_AUTHORIZED;
  home_sparkle_view(&f, f.live_now_us);
  assert(f.live.valid && home_live_points(&f) == 6);
}

static void no_mixing(void) {
  const int mixed[6] = {SQ_GOOD, SQ_MEDIUM, SQ_GOOD, -1, SQ_BAD, SQ_GOOD};
  unsigned char w[18] = {'W', 'L', 'S', '4', 1, 0, 5, 1, 9, 0, 0, 0, 0, 0, 0, 0, 0, 1};   /* one Hermes session, working, level 5 */
  for (int page = HOME; page <= SPARKLES; page++) {
    /* Hermes: the readings change nothing, even fresh and bad */
    home_ui h = board(page, SPARKLE_HERMES);
    assert(live_decode(&h.live, w, sizeof w, h.live_now_us - S1));
    readings(&h, mixed, h.live_now_us - S1);
    home_sparkle_view(&h, h.live_now_us);
    assert(home_live_points(&h) == 1 && h.live.ids[0] == 9 && home_live_density(&h) == 6);
    memset(&h.live, 0, sizeof h.live);
    home_sparkle_view(&h, h.live_now_us);
    assert(home_live_points(&h) == 0 && home_live_density(&h) == 0);                 /* sensors do not make sessions */
    /* Home Assistant: a Hermes roster that arrives late is never shown, with or without readings */
    home_ui a = board(page, SPARKLE_HA);
    assert(live_decode(&a.live, w, sizeof w, a.live_now_us - S1));
    home_sparkle_view(&a, a.live_now_us);
    assert(home_live_points(&a) == 0 && home_live_density(&a) == 0 && !a.live.valid);
    assert(live_decode(&a.live, w, sizeof w, a.live_now_us - S1));
    readings(&a, mixed, a.live_now_us - S1);
    home_sparkle_view(&a, a.live_now_us);
    assert(home_live_points(&a) == 5 && home_live_density(&a) == 1 + 4);
    for (unsigned i = 0; i < a.live.count; i++) assert(a.live.ids[i] != 9 && a.live.ids[i] <= SENSORS_COUNT);
    /* Off: neither */
    home_ui o = board(page, SPARKLE_OFF);
    assert(live_decode(&o.live, w, sizeof w, o.live_now_us - S1));
    readings(&o, mixed, o.live_now_us - S1);
    home_sparkle_view(&o, o.live_now_us);
    assert(home_live_points(&o) == 0 && home_live_density(&o) == 0);
    /* Switching clears at once, whichever way */
    home_ui c = board(page, SPARKLE_HERMES);
    assert(live_decode(&c.live, w, sizeof w, c.live_now_us - S1));
    assert(home_set_sparkle(&c, SPARKLE_HA) && !c.live.valid && home_live_points(&c) == 0);
    readings(&c, mixed, c.live_now_us - S1);
    home_sparkle_view(&c, c.live_now_us);
    assert(home_live_points(&c) == 5);
    assert(home_set_sparkle(&c, SPARKLE_HERMES) && !c.live.valid && home_live_points(&c) == 0);
    home_sparkle_view(&c, c.live_now_us);
    assert(home_live_points(&c) == 0);   /* the readings no longer show once the source is Hermes */
  }
}

static void polling(void) {
  /* the sensors are read for the Sparkles while Home (the tile exists) or the Sparkles page shows, only for that source */
  for (int m = SPARKLE_OFF; m <= SPARKLE_HA; m++) {
    home_ui s = board(HOME, (sparkle_mode)m);
    assert(home_sparkle_wants_sensors(&s) == (m == SPARKLE_HA));
    s.page = SPARKLES;
    assert(home_sparkle_wants_sensors(&s) == (m == SPARKLE_HA));
    for (int page = SETTINGS; page <= SENSORS; page++) {
      if (page == SPARKLES) continue;
      s.page = (home_page)page;
      assert(!home_sparkle_wants_sensors(&s));
    }
  }
  /* cadence: at once with no attempt, then every 10 s, after a failure every 5 s; never quicker, a reopen adds nothing */
  home_ui s = board(SPARKLES, SPARKLE_HA);
  assert(sparkle_sensors_due(&s.sensors, 0));
  const int good[6] = {SQ_GOOD, SQ_GOOD, SQ_GOOD, SQ_GOOD, SQ_GOOD, SQ_GOOD};
  readings(&s, good, 100 * S1);
  assert(!sparkle_sensors_due(&s.sensors, 100 * S1) && !sparkle_sensors_due(&s.sensors, 100 * S1 + SENSORS_POLL_US - 1) &&
         sparkle_sensors_due(&s.sensors, 100 * S1 + SENSORS_POLL_US));
  s.sensors.refresh = true;                                   /* a tap on the Sensor page: not a reason to poll for the Sparkles */
  assert(!sparkle_sensors_due(&s.sensors, 103 * S1));
  s.sensors.fails = 1;
  assert(!sparkle_sensors_due(&s.sensors, 100 * S1 + SENSORS_RETRY_US - 1) && sparkle_sensors_due(&s.sensors, 100 * S1 + SENSORS_RETRY_US));
  assert(SENSORS_POLL_US == 10 * S1);
  s.sensors.http = 409;                                       /* refused: no sign-in at the bridge */
  assert(!sparkle_sensors_due(&s.sensors, 100 * S1 + 59 * S1) && sparkle_sensors_due(&s.sensors, 100 * S1 + 60 * S1));
}

/* Hermes session frame with the very entries the readings make (ids, idle flags, level, unknown provider). */
static live_state same_roster(const live_state *from) {
  live_state l = *from;
  l.received_us = 0;   /* set by the caller */
  return l;
}
static unsigned diff(const uint16_t *a, const uint16_t *b) {
  unsigned n = 0;
  for (int i = 0; i < SPARKLES_PIXELS; i++) n += a[i] != b[i];
  return n;
}
/* The Deep style keeps its bubbles, clock and mist between frames: start both sides from the same place. */
static void deep_reset(void) {
  sp_deep_n = 0;
  sp_deep_time = -1;
  sp_deep_water_time = -1;
  sp_deep_level = 0;
}
static void drawing(void) {
  const int mixed[6] = {SQ_GOOD, SQ_MEDIUM, SQ_GOOD, SQ_GOOD, SQ_BAD, SQ_GOOD};
  const int calm[6] = {SQ_GOOD, SQ_GOOD, SQ_GOOD, SQ_GOOD, SQ_GOOD, SQ_GOOD};
  const int *sets[2] = {mixed, calm};
  /* Sparkles page, every style: a Home Assistant board draws EXACTLY what a Hermes board draws for the same entries
   * (glows in Sea and Sunset, bubbles in Deep, the sparkle density of the level); and differs from no data. */
  for (int style = 0; style < SP_STYLES; style++)
    for (int k = 0; k < 2; k++) {
      home_ui ha = board(SPARKLES, SPARKLE_HA), he = board(SPARKLES, SPARKLE_HERMES), none = board(SPARKLES, SPARKLE_HA);
      ha.input.scene.style = he.input.scene.style = none.input.scene.style = style;
      ha.input.scene.time = he.input.scene.time = none.input.scene.time = 40.f;
      readings(&ha, sets[k], ha.live_now_us - 5 * S1);
      home_sparkle_view(&ha, ha.live_now_us);
      assert(ha.live.valid && ha.live.count == 6);
      he.live = same_roster(&ha.live);
      he.live.received_us = he.live_now_us;
      assert(home_live_points(&ha) == 6 && home_live_points(&he) == 6 && home_live_density(&ha) == home_live_density(&he));
      assert(home_live_density(&ha) == (k ? 0 : 5));
      /* each render twice, in the same order, so a style's own state (water, bubbles) is the same on both sides */
      deep_reset();
      assert(home_render(&ha, pa, SPARKLES_PIXELS));
      unsigned ha_energy = 0;
      for (int i = 0; i < SP_MASK_PIXELS; i++) ha_energy += sp_mask[i];
      deep_reset();
      assert(home_render(&he, pb, SPARKLES_PIXELS));
      unsigned he_energy = 0;
      for (int i = 0; i < SP_MASK_PIXELS; i++) he_energy += sp_mask[i];
      assert(diff(pa, pb) == 0 && ha_energy == he_energy);
      /* and it is not the page without entries (stale readings): the entries are drawn */
      none.live_now_us = ha.live_now_us;
      readings(&none, sets[k], none.live_now_us - 60 * S1);
      home_sparkle_view(&none, none.live_now_us);
      assert(!none.live.valid);
      deep_reset();
      assert(home_render(&none, pb, SPARKLES_PIXELS));
      assert(diff(pa, pb) > 100);
      if (!k && style != SP_DEEP) {   /* working entries raise the sparkle density of the Sea / Sunset field */
        unsigned none_energy = 0;
        for (int i = 0; i < SP_MASK_PIXELS; i++) none_energy += sp_mask[i];
        assert(ha_energy > none_energy);
      }
    }
  /* Home: the Sparkles tile's bubbles follow the source (the tile shows, the strip at rest). Same frames, same pictures. */
  static uint16_t pic[3][SPARKLES_PIXELS];
  for (int k = 0; k < 2; k++) {
    home_ui ha = board(HOME, SPARKLE_HA), he = board(HOME, SPARKLE_HERMES), off = board(HOME, SPARKLE_OFF), none = board(HOME, SPARKLE_HA);
    ha.tile = he.tile = off.tile = none.tile = home_tile_index(SPARKLES);
    readings(&ha, sets[k], ha.live_now_us - S1);
    readings(&off, sets[k], off.live_now_us - S1);
    ha.phone_ha.st.valid = true;                    /* both tiles say "on": Hermes answers, Home Assistant is signed in */
    ha.phone_ha.st.state = PH_AUTHORIZED;
    he.pair.live_ok = true;
    home_sparkle_view(&ha, ha.live_now_us);
    home_sparkle_view(&off, off.live_now_us);
    he.live = same_roster(&ha.live);
    he.live.received_us = he.live_now_us;
    assert(home_live_points(&ha) == 6 && home_live_points(&he) == 6 && home_live_points(&off) == 0 && home_live_points(&none) == 0);
    home_ui *who[3] = {&ha, &he, &off};
    for (int j = 0; j < 3; j++) {
      deep_reset();
      for (int f = 0; f < 80; f++) {   /* the bubbles rise and settle */
        who[j]->input.scene.time = 30.f + .066f * (float)f;
        assert(home_render(who[j], pic[j], SPARKLES_PIXELS));
      }
    }
    assert(diff(pic[0], pic[1]) == 0);    /* Home Assistant = the same roster from Hermes, drawn alike */
    assert(diff(pic[0], pic[2]) > 100);   /* and not the tile of a board with the Sparkles Off */
    deep_reset();
    for (int f = 0; f < 80; f++) {
      none.input.scene.time = 30.f + .066f * (float)f;
      assert(home_render(&none, pic[2], SPARKLES_PIXELS));
    }
    assert(diff(pic[0], pic[2]) > 100);   /* nor the tile with no readings */
  }
}

static void repaint(void) {
  const int mixed[6] = {SQ_GOOD, SQ_MEDIUM, SQ_GOOD, SQ_GOOD, SQ_BAD, SQ_GOOD};
  const int calm[6] = {-1, -1, -1, -1, -1, -1};
  /* Settings: the choice is on the page */
  home_ui a = board(SETTINGS, SPARKLE_HERMES), b = a;
  a.settings_tab = b.settings_tab = SETTINGS_SOUND;
  assert(home_visual_equal(&a, &b));
  b.session_src = SPARKLE_SRC_HA;
  assert(!home_visual_equal(&a, &b));
  a.session_src = SPARKLE_SRC_HA;
  assert(home_visual_equal(&a, &b));
  b.session_off = true;
  assert(!home_visual_equal(&a, &b));
  /* Home with the readings and nothing to draw: still, however long (no repaint for ever); a changed reading shows */
  home_ui h = board(HOME, SPARKLE_HA), k;
  h.tile = home_tile_index(SPARKLES);
  readings(&h, calm, h.live_now_us - S1);
  h.phone_ha.st.valid = true;
  h.phone_ha.st.state = PH_AUTHORIZED;
  home_sparkle_view(&h, h.live_now_us);
  assert(h.live.valid && h.live.count == 0);
  k = h;
  k.input.scene.time += 5.f;
  k.input.stamp_us += 5 * S1;
  k.live_now_us += 5 * S1;
  home_sparkle_view(&k, k.live_now_us);
  assert(home_visual_equal(&h, &k));
  k.live_now_us = h.sensors.data.received_us + SENSORS_FRESH_US + 1;     /* the reading ages out: the tile's line changes */
  home_sparkle_view(&k, k.live_now_us);
  assert(!home_visual_equal(&h, &k));
  home_ui m = h;
  readings(&m, mixed, m.live_now_us - S1);                                 /* new readings: entries appear, bubbles rise */
  home_sparkle_view(&m, m.live_now_us);
  assert(home_live_points(&m) == 6 && !home_visual_equal(&h, &m));
  home_ui n = m;
  n.input.scene.time += .066f;
  assert(!home_visual_equal(&m, &n));                                      /* rising bubbles repaint */
  /* the Sparkles page animates anyway */
  m.page = n.page = SPARKLES;
  assert(!home_visual_equal(&m, &n));
  /* Home, Hermes source, no sessions: still (the readings never matter) */
  home_ui he = board(HOME, SPARKLE_HERMES), he2;
  he.tile = home_tile_index(SPARKLES);
  he.pair.live_ok = true;
  readings(&he, mixed, he.live_now_us - S1);
  he2 = he;
  he2.input.scene.time += 3.f;
  readings(&he2, calm, he2.live_now_us - S1);
  home_sparkle_view(&he, he.live_now_us);
  home_sparkle_view(&he2, he2.live_now_us);
  assert(home_visual_equal(&he, &he2));
}

int main(void) {
  modes();
  conversion();
  freshness();
  no_mixing();
  polling();
  drawing();
  repaint();
  puts("sparkle source: default Hermes, tap order, stored byte, readings -> live view (levels, 45 s hold), no mixing, polling, drawing and repaint follow the source: PASS");
  return 0;
}
