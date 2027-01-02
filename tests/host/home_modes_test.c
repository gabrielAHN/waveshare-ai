/* The Sensor page's slider: the house's modes (WHS2), chosen on the board.
 *  - decoding fails closed; a bridge without modes (WHS1, or none in WHS2) leaves the page exactly as it was;
 *  - a touch that begins on the slider moves the knob and nothing else, any other one never does; the knob is let go on the
 *    nearest stop, and only another one than the house's is sent, once;
 *  - the swipe back to Home works under the slider as everywhere, and never changes the mode;
 *  - what was chosen stays until the house answers; not answered, not sent in time or not taken: back, with a note;
 *  - stale readings, a sign-out, another list of modes or another page: the finger has nothing any more;
 *  - the picture: in every theme and with 2 to 6 modes inside the safe area and in its column, the knob in the accent, every
 *    name readable on and off it, and a still page rests.
 * MODES_PREVIEW=<dir> also writes the pictures (PPM). */
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "home_render.h"

static uint16_t p[SPARKLES_PIXELS], q[SPARKLES_PIXELS];
#define T0 (100LL * 1000000)
static const char *const house[4] = {"Home", "Night", "Away", "Dog"};

static size_t seal(unsigned char *f, size_t n) {
  const uint32_t crc = provision_crc(f, n - 4);
  for (int i = 0; i < 4; i++) f[n - 4 + i] = (unsigned char)(crc >> (8 * i));
  return n;
}
static void rows(unsigned char *f) {
  static const int16_t x10[6] = {234, 410, 10120, 30, 120, 200};
  static const uint8_t grade[6] = {SQ_GOOD, SQ_GOOD, SQ_GOOD, SQ_GOOD, SQ_MEDIUM, SQ_GOOD};
  for (int i = 0; i < 6; i++) {
    unsigned char *r = f + 8 + i * 6;
    r[0] = (unsigned char)(x10[i] & 255); r[1] = (unsigned char)(x10[i] >> 8); r[2] = grade[i]; r[3] = 0; r[4] = r[5] = 0xFF;
  }
}
static size_t frame1(unsigned char *f) {
  memset(f, 0, SENSORS_FRAME_SIZE);
  memcpy(f, "WHS1", 4); f[4] = 1; f[6] = 6;
  rows(f);
  return seal(f, SENSORS_FRAME_SIZE);
}
static size_t frame2(unsigned char *f, const char *const *names, int n, int current) {
  memset(f, 0, SENSORS_FRAME2_SIZE);
  memcpy(f, "WHS2", 4); f[4] = 2; f[6] = 6; f[7] = (unsigned char)n;
  rows(f);
  f[44] = (unsigned char)(current < 0 ? SENSORS_NO_MODE : current);
  for (int i = 0; i < n; i++) memcpy(f + 48 + i * SENSORS_MODE_BYTES, names[i], strlen(names[i]));
  return seal(f, SENSORS_FRAME2_SIZE);
}
static sensors_data data_of(const char *const *names, int n, int current, int64_t now) {
  unsigned char f[SENSORS_FRAME2_SIZE]; sensors_data d;
  assert(sensors_decode(&d, f, frame2(f, names, n, current), now));
  return d;
}

static void decoding(void) {
  unsigned char f[SENSORS_FRAME2_SIZE + 1]; sensors_data d, kept;
  assert(SENSORS_FRAME2_SIZE == 124);
  size_t n = frame2(f, house, 4, 1);
  assert(sensors_decode(&d, f, n, T0) && d.valid && d.state == SS_OK && d.r[0].x10 == 234 && d.r[4].quality == SQ_MEDIUM);
  assert(d.modes.count == 4 && d.modes.current == 1);
  for (int i = 0; i < 4; i++) assert(!strcmp(d.modes.name[i], house[i]));
  n = frame2(f, house, 4, -1); assert(sensors_decode(&d, f, n, T0) && d.modes.current == SENSORS_NO_MODE);
  n = frame2(f, house, 0, -1); assert(sensors_decode(&d, f, n, T0) && !d.modes.count);
  n = frame1(f); assert(sensors_decode(&d, f, n, T0) && !d.modes.count && d.r[0].x10 == 234);   /* a bridge from before the modes */
  /* one wrong thing at a time: refused, and what was there stays */
  n = frame2(f, house, 4, 1); assert(sensors_decode(&kept, f, n, T0));
#define BAD(change) do { n = frame2(f, house, 4, 1); change; seal(f, n); d = kept; assert(!sensors_decode(&d, f, n, T0 + 5) && !memcmp(&d, &kept, sizeof d)); } while (0)
  BAD(f[3] = '3'); BAD(f[4] = 1); BAD(f[5] = SS_REFUSED + 1); BAD(f[5] = SS_UNREACHABLE); BAD(f[6] = 5); BAD(f[7] = 7); BAD(f[7] = 3); BAD(f[7] = 5);
  BAD(f[44] = 4); BAD(f[45] = 1); BAD(f[46] = 1); BAD(f[47] = 1);
  BAD(memset(f + 48, 'A', 12)); BAD(f[48] = 0); BAD(f[49] = 0xC3); BAD(f[49] = '\n'); BAD(f[48 + 11] = 'x'); BAD(f[48 + 5 * 12 + 3] = 'x');
  BAD(memcpy(f + 48 + 12, "Home", 5)); BAD(memcpy(f + 48 + 3 * 12, "Home", 5)); BAD(memcpy(f + 48 + 3 * 12, "Away", 5));   /* two equal names */
  n = frame2(f, house, 4, 1); f[60] ^= 1; d = kept; assert(!sensors_decode(&d, f, n, T0) && !memcmp(&d, &kept, sizeof d));   /* the CRC */
  n = frame2(f, house, 4, 1); assert(!sensors_decode(&d, f, n - 1, T0) && !sensors_decode(&d, f, n + 1, T0) && !sensors_decode(&d, f, SENSORS_FRAME_SIZE, T0));
  n = frame1(f); f[7] = 4; seal(f, n); assert(!sensors_decode(&d, f, n, T0));
}

/* ---- a board on the Sensor page, touched every 10 ms ---- */
static home_ui s;
static int64_t now;
static int within(int v, int end) { return v < 0 ? 0 : (v >= end ? end - 1 : v); }   /* the glass ends there */
static void step(bool down, int x, int y) { now += 10000; home_sample(&s, now, down, down ? within(x, 368) : 0, down ? within(y, 448) : 0); }
static void rest(int ms) { for (int t = 0; t < ms; t += 10) step(false, 0, 0); }
static void fill(const char *const *names, int n, int current) { const sensors_data d = data_of(names, n, current, now); sensors_take(&s.sensors, &d); }
static void open_page(const char *const *names, int n, int current) {
  memset(&s, 0, sizeof s);
  now = T0; s.page = SENSORS; s.connected = true;
  s.phone_ha.st = (phone_status){.valid = true, .state = PH_AUTHORIZED, .flags = PHONE_FLAG_REQUIRED, .name = "sam"};
  s.sensors.attempts = 1; s.sensors.http = 200; s.sensors.attempt_us = now;
  fill(names, n, current);
  rest(300);
  s.sensors.refresh = false;
}
static void stroke(int x0, int y0, int x1, int y1, int ms) {
  for (int t = 0; t <= ms; t += 10) step(true, x0 + (x1 - x0) * t / ms, y0 + (y1 - y0) * t / ms);
  step(false, 0, 0);
}
#define CX ((SENSORS_SLIDE_X0 + SENSORS_SLIDE_X1) / 2)
static int stop_y(int i, int n) { return SENSORS_SLIDE_Y0 + (SENSORS_SLIDE_Y1 - SENSORS_SLIDE_Y0) * (2 * i + 1) / (2 * n); }
static int knob(void) { return (int)lroundf(s.sensors.slide.at); }
static int knob_at(int i, int n) { return (int)lroundf((SENSORS_SLIDE_Y1 - SENSORS_SLIDE_Y0) * (float)i / (float)n); }
static bool asked(const char *name) {
  char got[SENSORS_MODE_BYTES];
  if (!sensors_slide_take(&s.sensors, now, got)) return !name;
  return name && !strcmp(got, name);
}

static void choosing(void) {
  open_page(house, 4, 0);
  assert(s.sensors.slide.shown && knob() == 0 && asked(NULL));
  /* a tap on a stop: the knob goes there, and that mode is asked for once */
  for (int i = 1; i < 4; i++) {
    open_page(house, 4, 0);
    stroke(CX, stop_y(i, 4), CX + 2, stop_y(i, 4) + 3, 80); rest(600);
    assert(knob() == knob_at(i, 4) && asked(house[i]) && asked(NULL) && !s.sensors.refresh && s.page == SENSORS);
  }
  /* dragged from stop to stop: it goes with the finger, and is let go on the nearest one */
  static const struct { int from, dy; const char *want; } drags[] = {{0, 70, "Night"}, {0, 210, "Dog"}, {0, 36, "Night"}, {0, 34, NULL}, {3, -210, "Home"}, {3, -75, "Away"}, {2, 300, "Dog"}, {1, -300, "Home"}, {2, 10, NULL}};
  for (unsigned k = 0; k < sizeof drags / sizeof drags[0]; k++) for (int grip = -24; grip <= 24; grip += 24) {
    open_page(house, 4, drags[k].from);
    const int y0 = stop_y(drags[k].from, 4) + grip, y1 = y0 + drags[k].dy;
    int last = knob();
    for (int t = 0; t <= 300; t += 10) {
      step(true, CX, y0 + (y1 - y0) * t / 300);
      assert(abs(knob() - last) <= 26);   /* it never jumps */
      last = knob();
    }
    for (int t = 0; t < 200; t += 10) step(true, CX, y1);
    const int finger = knob_at(drags[k].from, 4) + drags[k].dy, end = finger < 0 ? 0 : (finger > 210 ? 210 : finger);
    assert(abs(knob() - end) <= 1 && asked(NULL));   /* under the finger where it was taken, inside the track, and nothing is sent yet */
    step(false, 0, 0); rest(600);
    assert(asked(drags[k].want) && asked(NULL) && !s.sensors.refresh);
  }
  /* put back where it was, or taken off sideways: nothing is asked for, and the knob goes back */
  open_page(house, 4, 1);
  for (int y = stop_y(1, 4); y < stop_y(3, 4); y += 5) step(true, CX, y);
  for (int y = stop_y(3, 4); y > stop_y(1, 4); y -= 5) step(true, CX, y);
  step(false, 0, 0); rest(600);
  assert(asked(NULL) && knob() == knob_at(1, 4));
  for (int y = stop_y(1, 4); y < stop_y(3, 4); y += 5) step(true, CX, y);
  for (int x = CX; x > 120; x -= 10) step(true, x, stop_y(3, 4));
  for (int x = 120; x < CX; x += 10) step(true, x, stop_y(3, 4));   /* come back, it is not taken again */
  step(false, 0, 0); rest(600);
  assert(asked(NULL) && knob() == knob_at(1, 4) && !s.sensors.refresh);
  /* pulling away is measured from where the stroke began: 60 px to the left keeps it, 75 lets it go, wherever it began */
  for (int x0 = SENSORS_SLIDE_X0; x0 < SENSORS_SLIDE_X1; x0 += 21) for (int away = 60; away <= 75; away += 15) {
    open_page(house, 4, 0);
    for (int y = stop_y(0, 4); y < stop_y(3, 4); y += 5) step(true, x0, y);
    for (int x = x0; x > x0 - away; x--) step(true, x, stop_y(3, 4));
    step(true, x0 - away, stop_y(3, 4)); step(false, 0, 0); rest(600);
    assert(asked(away == 60 ? "Dog" : NULL) && knob() == (away == 60 ? knob_at(3, 4) : 0));
  }
  /* just under the slider, in the pull zone, nothing is chosen */
  for (int y = SENSORS_SLIDE_Y1 + SENSORS_SLIDE_NEAR; y < 350; y++) {
    open_page(house, 4, 0);
    stroke(CX, y, CX, y, 80); rest(300);
    assert(asked(NULL) && !s.sensors.slide.held && knob() == 0);
  }
  /* a touch that begins elsewhere is never the slider's */
  open_page(house, 4, 1);
  stroke(150, 120, CX, stop_y(3, 4), 300); stroke(150, stop_y(3, 4), 150, stop_y(3, 4), 80); rest(300);
  assert(asked(NULL) && knob() == knob_at(1, 4) && s.sensors.refresh);   /* the tap read the sensors again */
  /* the very edge of the glass is where it is held */
  open_page(house, 4, 0); stroke(364, stop_y(2, 4), 364, stop_y(2, 4), 80); rest(300); assert(asked(NULL));
}

static void swipe_home(void) {
  assert(SENSORS_SLIDE_Y1 + SENSORS_SLIDE_NEAR <= HOME_PULL_ZONE_Y);
  for (int x = SENSORS_SLIDE_X0 - 10; x < 360; x += 12) for (int y = HOME_PULL_ZONE_Y; y < 446; y += 12) for (int ms = 80; ms <= 400; ms += 160) {
    open_page(house, 4, 3);   /* the lowest stop: right above the thumb */
    stroke(x, y, x - 6, 60, ms); rest(900);
    assert(s.page == HOME && asked(NULL) && knob() == knob_at(3, 4));
  }
}

static void answers(void) {
  open_page(house, 4, 0);
  stroke(CX, stop_y(1, 4), CX, stop_y(1, 4), 80); rest(300);
  assert(asked("Night"));
  /* on its way: the knob stays, and an older reading does not take it back */
  fill(house, 4, 0); rest(1500); assert(knob() == knob_at(1, 4) && s.sensors.slide.want == 2 && !sensors_note(&s.sensors, now)[0]);
  fill(house, 4, 1); sensors_slide_done(&s.sensors, "Night", true, now); rest(500);
  assert(!s.sensors.slide.want && knob() == knob_at(1, 4) && !sensors_note(&s.sensors, now)[0]);
  /* not taken: back, and a note for a while */
  stroke(CX, stop_y(3, 4), CX, stop_y(3, 4), 80); rest(300); assert(asked("Dog"));
  sensors_slide_done(&s.sensors, "Dog", false, now); rest(500);
  assert(knob() == knob_at(1, 4) && !strcmp(sensors_note(&s.sensors, now), "Mode not changed"));
  rest(5000); fill(house, 4, 1); assert(!sensors_note(&s.sensors, now)[0]);
  /* the house answers with another one: what it says counts */
  stroke(CX, stop_y(3, 4), CX, stop_y(3, 4), 80); rest(300); assert(asked("Dog"));
  fill(house, 4, 0); sensors_slide_done(&s.sensors, "Dog", true, now); rest(600);
  assert(knob() == 0 && !strcmp(sensors_note(&s.sensors, now), "Mode not changed"));
  /* changed his mind while the first one is on its way: the second goes too, and the first answer does not move the knob */
  open_page(house, 4, 0);
  stroke(CX, stop_y(1, 4), CX, stop_y(1, 4), 80); rest(300); assert(asked("Night"));
  stroke(CX, stop_y(2, 4), CX, stop_y(2, 4), 80);
  fill(house, 4, 1); sensors_slide_done(&s.sensors, "Night", true, now); rest(400);
  assert(knob() == knob_at(2, 4) && asked("Away"));
  fill(house, 4, 2); sensors_slide_done(&s.sensors, "Away", true, now); rest(400); assert(knob() == knob_at(2, 4) && !s.sensors.slide.want);
  /* ... back to the first: that has to be sent as well */
  stroke(CX, stop_y(1, 4), CX, stop_y(1, 4), 80); rest(100); assert(asked("Night"));
  stroke(CX, stop_y(2, 4), CX, stop_y(2, 4), 80); rest(100); assert(asked("Away"));
  /* no Wi-Fi: not sent now means never, not in an hour */
  open_page(house, 4, 0);
  stroke(CX, stop_y(2, 4), CX, stop_y(2, 4), 80); rest(SENSORS_ASK_US / 1000 - 100); assert(s.sensors.slide.want == 3 && knob() == knob_at(2, 4));
  rest(900);
  assert(asked(NULL) && !s.sensors.slide.want && knob() == 0 && !strcmp(sensors_note(&s.sensors, now), "Mode not changed"));
  /* asleep in between, so that nobody looked at the clock: woken an hour later the worker does not send it, nor hurry for it */
  open_page(house, 4, 0);
  stroke(CX, stop_y(2, 4), CX, stop_y(2, 4), 80); assert(sensors_slide_waiting(&s.sensors, now));
  now += SENSORS_ASK_US + 1;
  assert(!sensors_slide_waiting(&s.sensors, now) && asked(NULL));
  rest(20); assert(!s.sensors.slide.want && asked(NULL));
  /* the answer got lost, but the house did take it: the next reading says so, and the note goes */
  open_page(house, 4, 0);
  stroke(CX, stop_y(2, 4), CX, stop_y(2, 4), 80); assert(asked("Away") && !sensors_slide_waiting(&s.sensors, now));
  sensors_slide_done(&s.sensors, "Away", false, now); assert(!strcmp(sensors_note(&s.sensors, now), "Mode not changed"));
  fill(house, 4, 0); assert(!strcmp(sensors_note(&s.sensors, now), "Mode not changed"));
  fill(house, 4, 2); rest(500); assert(!sensors_note(&s.sensors, now)[0] && knob() == knob_at(2, 4));
  /* ... and a later failure of another mode is not taken back by it */
  stroke(CX, stop_y(3, 4), CX, stop_y(3, 4), 80); assert(asked("Dog")); sensors_slide_done(&s.sensors, "Dog", false, now);
  fill(house, 4, 2); assert(!strcmp(sensors_note(&s.sensors, now), "Mode not changed"));
  /* changed on the phone: the knob goes there by itself */
  open_page(house, 4, 0); fill(house, 4, 2); rest(30); assert(knob() > 0 && knob() < knob_at(2, 4)); rest(700); assert(knob() == knob_at(2, 4) && asked(NULL));
}

static void nothing_to_hold(void) {
  /* in the middle of a drag: signed out, no reading for a while, another list of modes, another page */
  static const char *const other[3] = {"Home", "Night", "Guest"};
  for (int what = 0; what < 6; what++) {
    open_page(house, 4, 0);
    for (int y = stop_y(0, 4); y < stop_y(2, 4); y += 5) step(true, CX, y);
    assert(s.sensors.slide.held);
    if (what == 0) s.phone_ha.st.state = PH_NONE;
    if (what == 1) now += SENSORS_FRESH_US;
    if (what == 2) fill(other, 3, 0);
    if (what == 3) s.sensors.http = 409;
    if (what == 4) s.page = SETTINGS;
    if (what == 5) fill(house, 4, 0);   /* the same again: goes on */
    step(true, CX, stop_y(2, 4)); step(false, 0, 0); rest(200);
    assert(!s.sensors.slide.held && asked(what == 5 ? "Away" : NULL));
  }
  /* without a fresh reading the slider is dead, and a tap on it reads again */
  for (int what = 0; what < 2; what++) {
    open_page(house, 4, 0);
    if (!what) now += SENSORS_FRESH_US + 1; else s.phone_ha.st.state = PH_NONE;
    stroke(CX, stop_y(2, 4), CX, stop_y(2, 4), 80); rest(100);
    assert(asked(NULL) && s.sensors.refresh);
  }
  /* Home Assistant gone for a moment: the slider keeps its place and its names, but says nothing */
  open_page(house, 4, 2);
  { sensors_data d; memset(&d, 0, sizeof d); d.valid = true; d.state = SS_UNREACHABLE; d.received_us = now; sensors_take(&s.sensors, &d); }
  assert(s.sensors.data.modes.count == 4 && s.sensors.data.modes.current == SENSORS_NO_MODE && !strcmp(s.sensors.data.modes.name[2], "Away"));
  fill(house, 4, 2); assert(s.sensors.data.modes.current == 2);
  { unsigned char f[SENSORS_FRAME_SIZE]; sensors_data d; assert(sensors_decode(&d, f, frame1(f), now)); sensors_take(&s.sensors, &d); }   /* an older bridge now */
  assert(!s.sensors.data.modes.count && !sensors_slide_on(&s.sensors));
  stroke(CX, stop_y(2, 4), CX, stop_y(2, 4), 80); assert(asked(NULL));
  /* a mode that only a newer list has no more */
  open_page(house, 4, 0); stroke(CX, stop_y(3, 4), CX, stop_y(3, 4), 80); fill(other, 3, 0); rest(50); assert(asked(NULL) && !s.sensors.slide.want);
  open_page(house, 4, 0); stroke(CX, stop_y(1, 4), CX, stop_y(1, 4), 80); fill(other, 3, 0); rest(400); assert(asked("Night") && knob() == knob_at(1, 3));
}

/* ---- the picture ---- */
static int differ(int x0, int y0, int x1, int y1) { int n = 0; for (int y = y0; y < y1; y++) for (int x = x0; x < x1; x++) n += p[y * 368 + x] != q[y * 368 + x]; return n; }
static int count(int x0, int y0, int x1, int y1, uint16_t c) { int n = 0; for (int y = y0; y < y1; y++) for (int x = x0; x < x1; x++) n += p[y * 368 + x] == c; return n; }
static double lin(double v) { return v <= .04045 ? v / 12.92 : pow((v + .055) / 1.055, 2.4); }
static double lum(uint16_t v) { return .2126 * lin((v >> 11) / 31.) + .7152 * lin((v >> 5 & 63) / 63.) + .0722 * lin((v & 31) / 31.); }
static double ratio(uint16_t a, uint16_t b) { const double x = lum(a), y = lum(b); return ((x > y ? x : y) + .05) / ((x > y ? y : x) + .05); }
static void save(const char *name) {
  const char *dir = getenv("MODES_PREVIEW"); char path[512];
  if (!dir) return;
  snprintf(path, sizeof path, "%s/%s.ppm", dir, name);
  FILE *f = fopen(path, "wb"); assert(f);
  fprintf(f, "P6\n368 448\n255\n");
  for (int i = 0; i < SPARKLES_PIXELS; i++) {
    const unsigned char c[3] = {(unsigned char)((p[i] >> 11) * 255 / 31), (unsigned char)((p[i] >> 5 & 63) * 255 / 63), (unsigned char)((p[i] & 31) * 255 / 31)};
    fwrite(c, 1, 3, f);
  }
  fclose(f);
}
static void draw(void) { assert(home_render(&s, p, SPARKLES_PIXELS)); }

static void picture(void) {
  static const char *const six[6] = {"Home", "Night", "Away", "Dog", "Movie", "Vacation"};
  char name[64];
  /* no modes: the page is the one it always was (home_sensors_test.c pins that one), from an old bridge or a new one */
  open_page(house, 0, -1); draw(); memcpy(q, p, sizeof q); save("0-without");
  { unsigned char f[SENSORS_FRAME_SIZE]; sensors_data d; assert(sensors_decode(&d, f, frame1(f), now)); s.sensors.data = d; }
  draw(); assert(!differ(0, 0, 368, 448));
  double low[2] = {99, 99};
  for (int mode = 0; mode < THEME_MODES; mode++) for (int a = 0; a < THEME_ACCENTS; a++) for (int n = 2; n <= 6; n++) for (int at = 0; at < n; at++) {
    open_page(six, n, at); s.theme_mode = (uint8_t)mode; s.accent = (uint8_t)a;
    draw();
    if (n == 4 || (n == 6 && !a)) { snprintf(name, sizeof name, "1-%d-%d%d-%d", n, mode, a, at); save(name); }
    theme_use(mode, a);
    const uint16_t paper = SN_PAGE, fill_c = theme_c(TA_FILL), on = theme_c(TA_ON), card = sn_565(SN_CARD_RGB), off = SN_SLIDE_INK;
    /* inside the glass, and the gaps between the tiles and the slider are free */
    for (int y = 0; y < 448; y++) for (int x = 0; x < 368; x++) {
      const bool tile = (x >= 16 && x < 276 && y >= 50 && y < 330) || (x >= 16 && x < 352 && y >= 342 && y < 412), slide = x >= SENSORS_SLIDE_X0 && x < SENSORS_SLIDE_X1 && y >= SENSORS_SLIDE_Y0 && y < SENSORS_SLIDE_Y1;
      if (p[y * 368 + x] != paper) assert(set_safe_px(x, y) && (tile || slide));
    }
    /* the knob: in the accent, on the current stop only */
    const float cell = (float)(SENSORS_SLIDE_Y1 - SENSORS_SLIDE_Y0) / (float)n;
    for (int i = 0; i < n; i++) {
      const int y0 = SENSORS_SLIDE_Y0 + (int)lroundf(i * cell), y1 = SENSORS_SLIDE_Y0 + (int)lroundf((i + 1) * cell), area = (SENSORS_SLIDE_X1 - SENSORS_SLIDE_X0) * (y1 - y0);
      const int knob_px = count(SENSORS_SLIDE_X0, y0, SENSORS_SLIDE_X1, y1, fill_c);
      if (i == at) assert(knob_px > area / 2 && count(SENSORS_SLIDE_X0, y0, SENSORS_SLIDE_X1, y1, on) > 60);   /* its name and sign, in the colour for it */
      else assert(!knob_px && count(SENSORS_SLIDE_X0, y0, SENSORS_SLIDE_X1, y1, off) > 60 && count(SENSORS_SLIDE_X0, y0, SENSORS_SLIDE_X1, y1, card) > area / 2);
      /* clear of the knob's and the slider's edges */
      for (int x = SENSORS_SLIDE_X0; x < SENSORS_SLIDE_X1; x++) if (x < SENSORS_SLIDE_X0 + 2 || x >= SENSORS_SLIDE_X1 - 2) for (int y = y0; y < y1; y++) if (y >= SENSORS_SLIDE_Y0 + SN_TILE_R && y < SENSORS_SLIDE_Y1 - SN_TILE_R) assert(p[y * 368 + x] != off && p[y * 368 + x] != on);
    }
    if (ratio(off, card) < low[0]) low[0] = ratio(off, card);
    if (ratio(on, fill_c) < low[1]) low[1] = ratio(on, fill_c);
  }
  printf("Sensor slider: names on the track at least %.1f:1, on the knob %.1f:1\n", low[0], low[1]);
  assert(low[0] >= 7 && low[1] >= 2.9);   /* on the knob as on every accent button of Settings */
  /* half way between two stops both can be read: on the knob in its colour, beside it in the track's */
  open_page(house, 4, 0);
  for (int y = stop_y(0, 4); y <= stop_y(0, 4) + 35; y += 5) step(true, CX, y);
  for (int t = 0; t < 20; t++) step(true, CX, stop_y(0, 4) + 35);
  draw(); save("2-between");
  theme_use(0, 0);
  assert(count(SENSORS_SLIDE_X0, 50, SENSORS_SLIDE_X1, 120, theme_c(TA_ON)) > 15 && count(SENSORS_SLIDE_X0, 120, SENSORS_SLIDE_X1, 190, theme_c(TA_ON)) > 15 &&
         count(SENSORS_SLIDE_X0, 50, SENSORS_SLIDE_X1, 120, SN_SLIDE_INK) > 15);
  step(false, 0, 0); rest(300);
  /* nothing known: no knob, and no reading either */
  open_page(house, 4, 1); now += SENSORS_FRESH_US + 1; rest(50); draw(); save("3-stale"); theme_use(0, 0);
  assert(!count(SENSORS_SLIDE_X0, 50, SENSORS_SLIDE_X1, 330, theme_c(TA_FILL)) && count(0, 22, 368, 39, SN_PAGE) < 368 * 17);
  open_page(house, 4, 1); s.phone_ha.st.state = PH_NONE; draw(); assert(!count(SENSORS_SLIDE_X0, 50, SENSORS_SLIDE_X1, 330, theme_c(TA_FILL)));
  /* every word of every tile whole in its own tile, and no number lost */
  static const struct { int16_t x10[6]; uint8_t g[6]; } far[3] = {{{-125, 150, 9750, 30, 50, 100}, {2, 2, 2, 0, 0, 0}}, {{355, 990, 10490, 999, 9990, 9990}, {2, 2, 2, 2, 2, 2}}, {{165, 250, 9950, 100, 200, 600}, {1, 1, 1, 1, 1, 1}}};
  for (int k = 0; k < 3; k++) {
    open_page(house, 4, 0);
    for (int i = 0; i < 6; i++) { s.sensors.data.r[i].x10 = far[k].x10[i]; s.sensors.data.r[i].quality = far[k].g[i]; }
    draw(); snprintf(name, sizeof name, "4-far-%d", k); save(name);
    for (int i = 0; i < SENSORS_TILES; i++) {
      const sn_box *b = sensors_box(&s.sensors, i); const sensors_tile t = sensors_tile_at(&s.sensors, i, now);
      const int span = b->w - 2 * b->pad; const sensors_word_fit w = sensors_fit_word_at(t.word, span, b->scale);
      assert(w.scale == b->scale || i == 0); assert(w.scale >= 2);   /* never the small one */
      for (int l = 0; l < w.lines; l++) assert((int)strlen(w.line[l]) * 9 * w.scale + 1 <= span);
      assert((int)strlen(t.label) * 9 <= span && (int)strlen(t.detail) * 9 <= span);
      if (b->word_right) assert(((int)strlen(t.label) > (int)strlen(t.detail) ? (int)strlen(t.label) : (int)strlen(t.detail)) * 9 + 12 + (int)strlen(w.line[0]) * 9 * w.scale <= span);
      if (b->detail_right) assert(((int)strlen(t.label) + (int)strlen(t.detail)) * 9 + 12 <= span);
    }
  }
  /* still: nothing is drawn again; on its way it breathes, moving it moves */
  open_page(house, 4, 1); rest(200);
  static home_ui before; before = s; step(false, 0, 0); assert(home_visual_equal(&before, &s));
  stroke(CX, stop_y(2, 4), CX, stop_y(2, 4), 60);
  int moved = 0; for (int t = 0; t < 600; t += 50) { before = s; rest(50); moved += !home_visual_equal(&before, &s); }
  assert(moved == 12 && asked("Away"));
  draw(); save("5-on-its-way");
  fill(house, 4, 2); sensors_slide_done(&s.sensors, "Away", true, now); rest(600); before = s; rest(200); assert(home_visual_equal(&before, &s));
}

int main(void) {
  decoding();
  choosing();
  swipe_home();
  answers();
  nothing_to_hold();
  picture();
  puts("Sensor slider: fail-closed modes, tap and drag to the nearest stop, sent once, Home swipe untouched, back with a note when not taken, dead without a reading, every theme and 2-6 modes: PASS");
  return 0;
}
