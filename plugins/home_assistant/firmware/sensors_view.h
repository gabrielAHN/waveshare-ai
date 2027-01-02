#pragma once
/* Sensor page (Home tile "Sensor"): WHS1 frame from the bridge (GET /v1/home), which reads a sensor
 * Pi's readings from Home Assistant through the gateway with a machine credential
 * (bridge/waveshare_bridge/home_sensors.py). Pure C, host-tested (tests/host/home_sensors_test.c).
 * No IDF, network or storage.
 *
 * WHS1 (little-endian, SENSORS_FRAME_SIZE = 48):
 *   'WHS1' u8 version(1) u8 state(0 ok,1 not set up,2 unreachable,3 refused) u8 count(6) u8 0
 *   6 x { i16 value_x10 (0xFFFF unknown) u8 status(0 good,1 medium,2 bad,3 unknown) u8 0 u16 age_s }
 *   u32 crc32(all previous bytes)
 * WHS2 (SENSORS_FRAME2_SIZE = 124), which a bridge sends because this board asks for it (X-Home-Frame: 2): 'WHS2' u8 2, state
 * and count as above, u8 modes (0..6), the same 6 readings, then
 *   u8 current mode (0xFF unknown) u8 0 u16 0
 *   6 x 12 bytes: the names of the house's modes, ASCII, 0-padded (at least one)
 *   u32 crc32(all previous bytes)
 * Rows: TEMP C, HUM %, PRES hPa | PM1, PM2.5, PM10 (ug/m3). The page shows them as four plain-language
 * tiles (the sensor Pi dashboard's reading tiles): Air (PM1 + PM2.5 + PM10, worst wins),
 * Temperature, Humidity, Pressure; the word and colour follow the status the bridge sent. The modes are the stops of the
 * slider at the right (sensors_slide): the one thing this page can change in the house. */
#include <math.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include "provision.h"
#include "wire_fields.h"

#define SENSORS_COUNT 6
#define SENSORS_FRAME_SIZE (8 + SENSORS_COUNT * 6 + 4)
#define SENSORS_NONE16 0xFFFFu
#define SENSORS_MODES_MAX 6
#define SENSORS_MODE_BYTES 12
#define SENSORS_NO_MODE 0xFF
#define SENSORS_FRAME2_SIZE (SENSORS_FRAME_SIZE + 4 + SENSORS_MODES_MAX * SENSORS_MODE_BYTES)
#define SENSORS_POLL_US (10LL * 1000 * 1000)    /* the Pi publishes every 10 s */
#define SENSORS_RETRY_US (5LL * 1000 * 1000)
#define SENSORS_REOPEN_US (2LL * 1000 * 1000)
#define SENSORS_FRESH_US (45LL * 1000 * 1000)   /* older than this: shown as "--" */
typedef enum { SS_OK, SS_SETUP, SS_UNREACHABLE, SS_REFUSED } sensors_state;
typedef enum { SQ_GOOD, SQ_MEDIUM, SQ_BAD, SQ_UNKNOWN } sensors_quality;
enum { SENSORS_TEMP, SENSORS_HUM, SENSORS_PRES, SENSORS_PM1, SENSORS_PM25, SENSORS_PM10 };
typedef struct { bool known; int16_t x10; uint8_t quality; uint16_t age_s; } sensors_row;
typedef struct { uint8_t count, current; char name[SENSORS_MODES_MAX][SENSORS_MODE_BYTES]; } sensors_modes;   /* current: SENSORS_NO_MODE = not known */
typedef struct { bool valid; uint8_t state; int64_t received_us; sensors_row r[SENSORS_COUNT]; sensors_modes modes; } sensors_data;
/* The slider: its knob, and a mode chosen on it until the house has it (sensors_slide_step). Modes are counted from 1 here. */
typedef struct {
  float at, grip;         /* the knob's upper edge below the slider's; the finger below the knob's */
  int16_t x0;             /* where the stroke began: pulling away is measured from there */
  int64_t ask_us;         /* when it was chosen */
  int64_t bad_us;         /* not taken: the note says so until then (0 = no note) */
  uint8_t want, sent;     /* chosen here and not settled yet; on its way to the house (0 = none) */
  uint8_t lost;           /* the one the note is about */
  uint8_t beat;           /* while it is: the knob's light breathes */
  bool ask;               /* `want` is still to be sent */
  bool shown, held;       /* the knob has its place; the finger has the knob */
  bool mine, loose;       /* the touch began on the slider, so it is none of the page's; the knob is still coming to the finger */
} sensors_slide;
/* http: last status (0 none/TLS, 409 phone sign-in, ...); busy is shared with the other live-slot
 * requests (home_ui.bots_busy). */
typedef struct { sensors_data data; int http; unsigned attempts, fails; int64_t attempt_us; bool refresh; sensors_slide slide; } sensors_view;

static const char *const sensors_label[SENSORS_COUNT] = {"TEMP", "HUM", "PRES", "PM1", "PM2.5", "PM10"};

/* The modes of a WHS2 frame: names of 1..11 plain ASCII characters, nothing behind them, nothing in the free places. */
static inline bool sensors_modes_decode(sensors_modes *m, unsigned count, const unsigned char *f) {
  if (count > SENSORS_MODES_MAX || (f[0] >= count && f[0] != SENSORS_NO_MODE) || f[1] || f[2] || f[3]) return false;
  m->count = (uint8_t)count;
  m->current = f[0];
  for (unsigned i = 0; i < SENSORS_MODES_MAX; i++) {
    const unsigned char *t = f + 4 + i * SENSORS_MODE_BYTES;
    int n = 0;
    while (n < SENSORS_MODE_BYTES && t[n] >= 32 && t[n] < 127) n++;
    if ((n > 0) != (i < count) || n == SENSORS_MODE_BYTES) return false;
    for (unsigned j = 0; j < i && i < count; j++) if (!memcmp(t, f + 4 + j * SENSORS_MODE_BYTES, SENSORS_MODE_BYTES)) return false;   /* two stops of one name could never settle */
    for (int k = n; k < SENSORS_MODE_BYTES; k++) if (t[k]) return false;
    memcpy(m->name[i], t, SENSORS_MODE_BYTES);
  }
  return true;
}
/* Fail-closed: `out` is written only when the whole frame validates. */
static inline bool sensors_decode(sensors_data *out, const unsigned char *f, size_t n, int64_t now_us) {
  if (!out || !f || (n != SENSORS_FRAME_SIZE && n != SENSORS_FRAME2_SIZE)) return false;
  const bool two = n == SENSORS_FRAME2_SIZE;
  if (wire_u32(f + n - 4) != provision_crc(f, n - 4)) return false;
  if (memcmp(f, two ? "WHS2" : "WHS1", 4) || f[4] != (two ? 2 : 1) || f[5] > SS_REFUSED || f[6] != SENSORS_COUNT) return false;
  if (f[7] && (!two || f[5] != SS_OK)) return false;
  sensors_data d;
  memset(&d, 0, sizeof d);
  d.state = f[5];
  for (int i = 0; i < SENSORS_COUNT; i++) {
    const unsigned char *p = f + 8 + i * 6;
    unsigned raw = (unsigned)p[0] | ((unsigned)p[1] << 8), age = (unsigned)p[4] | ((unsigned)p[5] << 8);
    if (p[2] > SQ_UNKNOWN || p[3]) return false;
    sensors_row *r = &d.r[i];
    r->known = raw != SENSORS_NONE16 && p[2] != SQ_UNKNOWN;
    if (d.state != SS_OK && r->known) return false;
    r->x10 = (int16_t)(uint16_t)raw;
    r->quality = r->known ? p[2] : SQ_UNKNOWN;
    r->age_s = (uint16_t)age;
  }
  d.modes.current = SENSORS_NO_MODE;
  if (two && !sensors_modes_decode(&d.modes, f[7], f + 8 + SENSORS_COUNT * 6)) return false;
  d.valid = true;
  d.received_us = now_us;
  *out = d;
  return true;
}

/* Poll only while the page is visible: at once on open (unless one just finished), after a
 * failure every 5 s, otherwise every 10 s. */
static inline bool sensors_poll_due(const sensors_view *v, bool visible, int64_t opened_us, int64_t now_us) {
  if (!visible) return false;
  if (!v->attempts) return true;
  int64_t since = now_us - v->attempt_us;
  if ((v->refresh || v->attempt_us < opened_us) && since >= SENSORS_REOPEN_US) return true;
  if (v->fails && since >= SENSORS_RETRY_US) return true;
  return since >= SENSORS_POLL_US;
}
static inline bool sensors_fresh(const sensors_view *v, int64_t now_us) {
  /* 409 = the phone sign-in is gone: the bridge refused, so old numbers are not shown either */
  return v->http != 409 && v->data.valid && v->data.state == SS_OK && now_us - v->data.received_us <= SENSORS_FRESH_US;
}
/* Row value text ("23.4", "64", "1014", "5"), or "--" when unknown or stale. */
static inline void sensors_value_text(const sensors_view *v, int i, int64_t now_us, char *out, size_t cap) {
  if (!out || !cap) return;
  const sensors_row *r = i >= 0 && i < SENSORS_COUNT ? &v->data.r[i] : NULL;
  if (!r || !r->known || !sensors_fresh(v, now_us)) { snprintf(out, cap, "--"); return; }
  int x = r->x10, whole = (x < 0 ? -x : x) / 10, tenth = (x < 0 ? -x : x) % 10;
  if (i == 0) snprintf(out, cap, "%s%d.%d", x < 0 ? "-" : "", whole, tenth);
  else {
    /* Same as the Pi's f"{v:.0f}" (Python rounds halves to even: 74.5 -> 74, 75.5 -> 76). */
    int r = tenth > 5 || (tenth == 5 && (whole & 1)) ? whole + 1 : whole;
    snprintf(out, cap, "%s%d", x < 0 && r ? "-" : "", r);
  }
}
static inline sensors_quality sensors_row_quality(const sensors_view *v, int i, int64_t now_us) {
  if (i < 0 || i >= SENSORS_COUNT || !sensors_fresh(v, now_us) || !v->data.r[i].known) return SQ_UNKNOWN;
  return (sensors_quality)v->data.r[i].quality;
}
/* One short line above the tiles: why there are no numbers, else empty. */
static inline const char *sensors_note(const sensors_view *v, int64_t now_us) {
  if (v->http == 409) return "Sign in on Settings";
  if (!v->data.valid) return v->attempts ? "Sensors unavailable" : "Loading";
  if (v->data.state == SS_SETUP) return "Set up on the host";
  if (v->data.state == SS_REFUSED) return "Home Assistant refused";
  if (v->data.state == SS_UNREACHABLE) return "Home Assistant offline";
  if (!sensors_fresh(v, now_us)) return "No recent reading";
  return v->slide.bad_us ? "Mode not changed" : "";
}

/* ---- the slider: the house's modes ----
 * Upright at the right edge, one stop per mode. A touch that begins on it has the knob and nothing else, and no other touch
 * ever does; taken beside the knob, the knob comes to the finger. Let go, it goes to the nearest stop; taken off sideways, back
 * to where it was. A mode other than the one the house has (or is about to get) is sent once (sensors_slide_take) and stays
 * chosen until the house answers (sensors_slide_done); what it says then counts. It ends above the swipe back to Home
 * (HOME_PULL_ZONE_Y). Without a fresh reading or the sign-in there is no knob and nothing to touch. */
#define SENSORS_SLIDE_X0 286
#define SENSORS_SLIDE_X1 350
#define SENSORS_SLIDE_Y0 50
#define SENSORS_SLIDE_Y1 330
#define SENSORS_SLIDE_NEAR 6                     /* a touch this far beside it is on it; the glass's very edge, where a hand holds the board, is not */
#define SENSORS_SLIDE_AWAY 70                    /* so far to the left of where the stroke began the finger lets it go */
#define SENSORS_SLIDE_TAU .07f                   /* how fast the knob goes to its place, s */
#define SENSORS_ASK_US (12LL * 1000 * 1000)      /* a choice that could not be sent by then is dropped, not sent later */
#define SENSORS_BAD_US (4LL * 1000 * 1000)
static inline bool sensors_slide_on(const sensors_view *v) { return v->data.modes.count > 1; }
static inline float sensors_slide_cell(const sensors_view *v) { return (float)(SENSORS_SLIDE_Y1 - SENSORS_SLIDE_Y0) / (float)(v->data.modes.count ? v->data.modes.count : 1); }
/* Where the knob belongs when no finger has it; false = the mode is not known. */
static inline bool sensors_slide_home(const sensors_view *v, float *at) {
  const unsigned m = v->slide.want ? v->slide.want : (v->data.modes.current < v->data.modes.count ? v->data.modes.current + 1u : 0);
  if (m) *at = (float)(m - 1) * sensors_slide_cell(v);
  return m != 0;
}
static inline void sensors_slide_failed(sensors_slide *k, int64_t now_us) {
  k->lost = k->want; k->want = k->sent; k->ask = false; k->bad_us = now_us + SENSORS_BAD_US;
}
static inline void sensors_slide_choose(sensors_view *v, int i, int64_t now_us) {
  sensors_slide *k = &v->slide;
  const unsigned has = k->sent ? k->sent : (v->data.modes.current < v->data.modes.count ? v->data.modes.current + 1u : 0);   /* ... or is about to get */
  k->ask = i + 1 != (int)has;
  k->want = k->ask ? (uint8_t)(i + 1) : k->sent;
  k->ask_us = now_us;
  k->bad_us = 0;
}
/* Every touch sample of the board, whatever page is open. `usable`: this page shows, with a fresh reading and the sign-in.
 * `touch`: the touch is the page's (not the swipe back to Home, not broken off). On release x, y are where the finger was. */
static inline void sensors_slide_step(sensors_view *v, bool usable, int64_t now_us, int64_t since_us, bool touch, bool down_edge, bool down, int x, int y) {
  sensors_slide *k = &v->slide;
  if (k->ask && now_us - k->ask_us > SENSORS_ASK_US) sensors_slide_failed(k, now_us);
  if (k->bad_us && now_us >= k->bad_us) k->bad_us = 0;
  k->beat = k->want ? (uint8_t)(now_us / 40000 & 31) : 0;
  if (down_edge) k->mine = false;
  if (!usable || !sensors_slide_on(v)) { k->held = k->shown = false; return; }
  const float cell = sensors_slide_cell(v), end = (float)(SENSORS_SLIDE_Y1 - SENSORS_SLIDE_Y0) - cell, finger = (float)(y - SENSORS_SLIDE_Y0);
  if (down_edge && touch && x >= SENSORS_SLIDE_X0 - SENSORS_SLIDE_NEAR && x < SENSORS_SLIDE_X1 + SENSORS_SLIDE_NEAR && y >= SENSORS_SLIDE_Y0 - SENSORS_SLIDE_NEAR && y < SENSORS_SLIDE_Y1 + SENSORS_SLIDE_NEAR) {
    k->mine = k->held = true;
    k->x0 = (int16_t)x;
    k->loose = !(k->shown && finger >= k->at && finger < k->at + cell);
    k->grip = k->loose ? cell * .5f : finger - k->at;
  }
  if (k->held && (!touch || x <= k->x0 - SENSORS_SLIDE_AWAY)) k->held = false;
  float to = 0;
  if (k->held) {
    to = finger - k->grip;
    to = to < 0 ? 0 : (to > end ? end : to);
    if (!down) { k->held = false; sensors_slide_choose(v, (int)lroundf(to / cell), now_us); }
  }
  if (!k->held && !sensors_slide_home(v, &to)) { k->shown = false; return; }
  const float left = to - k->at;
  if (!k->shown || (k->held && !k->loose)) k->at = to;
  else k->at += left * (1.f - expf(-(float)since_us * 1e-6f / SENSORS_SLIDE_TAU));
  if (fabsf(to - k->at) < .3f) { k->at = to; k->loose = false; }
  k->shown = true;
}
/* The worker asks: is there a mode to send? */
static inline bool sensors_slide_waiting(const sensors_view *v, int64_t now_us) {
  const sensors_slide *k = &v->slide;
  return k->ask && k->want && k->want <= v->data.modes.count && now_us - k->ask_us <= SENSORS_ASK_US;   /* the board may have slept since */
}
/* ... and takes it, once per choice. */
static inline bool sensors_slide_take(sensors_view *v, int64_t now_us, char out[SENSORS_MODE_BYTES]) {
  sensors_slide *k = &v->slide;
  if (!sensors_slide_waiting(v, now_us)) return false;
  k->ask = false;
  k->sent = k->want;
  memcpy(out, v->data.modes.name[k->want - 1], SENSORS_MODE_BYTES);
  return true;
}
static inline unsigned sensors_mode_of(const sensors_modes *m, const char *name) {
  for (unsigned i = 0; i < m->count; i++) if (!strcmp(m->name[i], name)) return i + 1;
  return 0;
}
/* A reading arrived. While Home Assistant is away the slider keeps its place and its names; a new list of modes takes it out
 * of the finger, and what was chosen is found in it by name. */
static inline void sensors_take(sensors_view *v, const sensors_data *d) {
  const sensors_modes was = v->data.modes;
  sensors_slide *k = &v->slide;
  v->data = *d;
  sensors_modes *m = &v->data.modes;
  if (d->state != SS_OK) { *m = was; m->current = SENSORS_NO_MODE; return; }
  if (m->count == was.count && !memcmp(m->name, was.name, sizeof m->name)) {
    if (k->lost && m->current + 1u == k->lost) k->lost = 0, k->bad_us = 0;   /* only the answer had got lost */
    return;
  }
  k->lost = 0;
  k->want = k->want && k->want <= was.count ? (uint8_t)sensors_mode_of(m, was.name[k->want - 1]) : 0;
  k->sent = k->sent && k->sent <= was.count ? (uint8_t)sensors_mode_of(m, was.name[k->sent - 1]) : 0;
  k->ask = k->ask && k->want;
  k->held = k->shown = false;
}
/* ... and what came of the mode that was sent (ok: the house answered, and its answer is the reading now). */
static inline void sensors_slide_done(sensors_view *v, const char *name, bool ok, int64_t now_us) {
  sensors_slide *k = &v->slide;
  const unsigned m = sensors_mode_of(&v->data.modes, name);
  if (!m || k->sent == m) k->sent = 0;
  if (k->ask || (m && k->want != m)) return;   /* another one was chosen meanwhile: that one counts */
  k->want = k->sent;
  if (!ok || !m || v->data.modes.current + 1u != m) { k->lost = (uint8_t)m; k->bad_us = now_us + SENSORS_BAD_US; }
}

/* ---- the four reading tiles (the Pi's sensor_oled.py GAUGES / READING_WORDS / AIR_WORDS) ---- */
/* Band gauge per row, in value_x10 units: scale lo..hi and the GOOD/MEDIUM/BAD bands as ascending
 * upper edges (the last edge = hi). PM uses a square-root scale so the narrow GOOD band stays visible.
 * The edges mirror the bridge's status() thresholds. */
typedef struct { int16_t lo, hi; uint8_t n, root; int16_t edge[5]; uint8_t band[5]; } sensors_gauge_spec;
static inline const sensors_gauge_spec *sensors_gauge(int row) {
  static const sensors_gauge_spec g[SENSORS_COUNT] = {
      {100, 340, 5, 0, {150, 180, 260, 300, 340}, {SQ_BAD, SQ_MEDIUM, SQ_GOOD, SQ_MEDIUM, SQ_BAD}},
      {100, 800, 5, 0, {200, 300, 600, 700, 800}, {SQ_BAD, SQ_MEDIUM, SQ_GOOD, SQ_MEDIUM, SQ_BAD}},
      {9750, 10450, 5, 0, {9850, 10000, 10250, 10350, 10450}, {SQ_BAD, SQ_MEDIUM, SQ_GOOD, SQ_MEDIUM, SQ_BAD}},
      {0, 600, 3, 1, {90, 354, 600, 0, 0}, {SQ_GOOD, SQ_MEDIUM, SQ_BAD, 0, 0}},
      {0, 600, 3, 1, {90, 354, 600, 0, 0}, {SQ_GOOD, SQ_MEDIUM, SQ_BAD, 0, 0}},
      {0, 2000, 3, 1, {540, 1540, 2000, 0, 0}, {SQ_GOOD, SQ_MEDIUM, SQ_BAD, 0, 0}}};
  return row >= 0 && row < SENSORS_COUNT ? &g[row] : NULL;
}
/* Where x10 sits on a gauge `span` px wide: 0..span, nearest px (clamped to the scale). */
static inline int sensors_gauge_px(int row, int x10, int span) {
  const sensors_gauge_spec *g = sensors_gauge(row);
  if (!g || span <= 0) return 0;
  int v = x10 < g->lo ? g->lo : (x10 > g->hi ? g->hi : x10), num = v - g->lo, den = g->hi - g->lo;
  if (g->root) return (int)floorf(sqrtf((float)num / (float)den) * (float)span + .5f);
  return (2 * num * span + den) / (2 * den);
}
/* One word per band, so the word never disagrees with the tile's colour: (bad-low, medium-low, good,
 * medium-high, bad-high). Which side of the GOOD band's midpoint the value is on picks low or high. */
static inline const char *sensors_reading_word(int row, sensors_quality q, int x10) {
  static const char *const words[3][5] = {{"Cold", "Cool", "Comfy", "Warm", "Hot"},          /* <15 15-18 18-26 26-30 >30 C */
                                          {"Very dry", "Dry", "Comfy", "Damp", "Humid"},     /* <20 20-30 30-60 60-70 >70 % */
                                          {"Stormy", "Low", "Normal", "High", "Very high"}}; /* <985 ..1000 ..1025 ..1035 >1035 */
  if (row < SENSORS_TEMP || row > SENSORS_PRES || q > SQ_BAD) return "--";
  if (q == SQ_GOOD) return words[row][2];
  const sensors_gauge_spec *g = sensors_gauge(row);
  int start = g->lo, glo = 0, ghi = 0;
  for (int k = 0; k < g->n; k++) {
    if (g->band[k] == SQ_GOOD) { glo = start; ghi = g->edge[k]; }
    start = g->edge[k];
  }
  bool low = 2 * x10 < glo + ghi;
  if (q == SQ_MEDIUM) return words[row][low ? 1 : 3];
  return words[row][low ? 0 : 4];
}
static inline const char *sensors_air_word(sensors_quality q) {
  return q == SQ_GOOD ? "Clean" : (q == SQ_MEDIUM ? "Okay" : (q == SQ_BAD ? "Poor" : "--"));
}
/* The worst fresh PM row (PM2.5 wins ties, then PM10, then PM1), or -1 when none is known. */
static inline int sensors_air_row(const sensors_view *v, int64_t now_us) {
  static const int order[3] = {SENSORS_PM25, SENSORS_PM10, SENSORS_PM1};
  int best = -1;
  sensors_quality worst = SQ_UNKNOWN;
  for (int k = 0; k < 3; k++) {
    sensors_quality q = sensors_row_quality(v, order[k], now_us);
    if (q == SQ_UNKNOWN) continue;
    if (best < 0 || q > worst) { best = order[k]; worst = q; }
  }
  return best;
}
/* The number line's two drawn-not-typed glyphs (the 9x17 font has neither). */
#define SENSORS_DOT '\x01'     /* middle dot: "PM2.5 . 12" */
#define SENSORS_DEGREE '\x02'  /* degree ring: "23.4 deg C" */
#define SENSORS_TILES 4
typedef struct {
  const char *label;  /* "Air", "Temperature", "Humidity", "Pressure" */
  const char *word;   /* "Comfy", "Very high", ...; "--" on a neutral card */
  sensors_quality q;  /* tile colour; SQ_UNKNOWN = neutral card (no verdict, stale, signed out) */
  int row;            /* the gauge's row (Air: the worst PM row) */
  int x10;            /* marker value (only when q != SQ_UNKNOWN) */
  char detail[20];    /* the number, small: "PM2.5 " DOT " 12", "23.4" DEGREE "C", "41%", "1012 hPa"; "" when neutral */
} sensors_tile;
/* Tile i (0 Air, 1 Temperature, 2 Humidity, 3 Pressure). No number without a fresh verdict. */
static inline sensors_tile sensors_tile_at(const sensors_view *v, int i, int64_t now_us) {
  static const char *const labels[SENSORS_TILES] = {"Air", "Temperature", "Humidity", "Pressure"};
  sensors_tile t;
  memset(&t, 0, sizeof t);
  t.label = labels[i < 0 || i >= SENSORS_TILES ? 0 : i];
  t.word = "--";
  t.q = SQ_UNKNOWN;
  t.row = i <= 0 || i >= SENSORS_TILES ? SENSORS_PM25 : i - 1;
  int row = i <= 0 || i >= SENSORS_TILES ? sensors_air_row(v, now_us) : i - 1;
  sensors_quality q = row < 0 ? SQ_UNKNOWN : sensors_row_quality(v, row, now_us);
  if (q == SQ_UNKNOWN) return t;
  char value[16];
  sensors_value_text(v, row, now_us, value, sizeof value);
  t.q = q;
  t.row = row;
  t.x10 = v->data.r[row].x10;
  if (row >= SENSORS_PM1) {
    t.word = sensors_air_word(q);
    snprintf(t.detail, sizeof t.detail, "%.6s %c %.8s", sensors_label[row], SENSORS_DOT, value);
  } else {
    t.word = sensors_reading_word(row, q, t.x10);
    if (row == SENSORS_TEMP) snprintf(t.detail, sizeof t.detail, "%.8s%cC", value, SENSORS_DEGREE);
    else snprintf(t.detail, sizeof t.detail, "%.8s%s", value, row == SENSORS_HUM ? "%" : " hPa");
  }
  return t;
}
