/* Back to Home: a swipe from the bottom of the screen to its middle, and a circle you can see doing it.
 *  A  where: it starts anywhere in the lowest quarter, from every page, quick or slow, on a control or beside one.
 *  B  seen: what the panel shows of a quick flick (a finger recorded on the board, the board's own frame times): the
 *     circle starts small, grows with every frame, never jumps, and is there for at least six frames.
 *  C  with the finger: as long as the finger is not quicker than that, the circle is exactly where the finger is.
 *  D  let go: past six tenths of the way, or quickly upward = Home; else the page comes back.
 *  E  the page keeps what is not that swipe: the mic (also just under it), Stop, the water, buttons, sideways.
 *  F  a finger that first rests at the very bottom edge can still swipe.
 *  G  the circle: a dot of the theme's colour at first, then a thin line of it round the real Home; at the end plain Home.
 *  H  nothing is painted for it but the page and Home, once: Kotaro on his tile holds still while a page moves.
 * `home_return_test <section>` runs one section. */
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#define BOT_NO_LOCAL_OUTFITS 1
#include "home_render.h"

#define QUARTER 336   /* the lowest quarter starts here ... */
#define EDGE 420      /* ... and the very bottom edge here */
#define MIDDLE 224
static home_ui ui, screen;
static int64_t t;
static void at(int64_t dt_us, bool down, int x, int y) { t += dt_us; home_sample(&ui, t, down, x, y); }
static void sample(bool down, int x, int y) { at(10000, down, x, y); }
static void lift(void) { sample(false, 0, 0); }   /* the panel reports no point on release */
static void idle(int ms) { for (int i = 0; i < ms / 10; i++) lift(); }
static void ready(home_page page) {
  memset(&ui, 0, sizeof ui);
  ui.connected = ui.saved = true;
  ui.pair.state = PAIR_ENROLLED_UNPAIRED; ui.pair.live_ok = true; ui.pair.live_http = 200;
  ui.phone.st.valid = true; ui.phone.st.state = PH_AUTHORIZED; ui.phone.st.flags = PHONE_FLAG_REQUIRED | PHONE_FLAG_SHARED;
#if WAVESHARE_AI_PROVIDER_HOME_ASSISTANT
  ui.phone_ha.st = ui.phone.st;
#endif
  ui.bots.data = (bots_data){.valid = true, .count = 3, .received_us = 1000000};
  const char *ids[3] = {"helper", "atlas", "coding"};
  for (int i = 0; i < 3; i++) { strcpy(ui.bots.data.b[i].id, ids[i]); strcpy(ui.bots.data.b[i].name, ids[i]); ui.bots.data.b[i].available = true; ui.bots.data.b[i].reset_s = BOTS_NONE32; }
  ui.page = page; ui.settings_tab = SETTINGS_SOUND; ui.tile = home_tile_index(page); ui.accent = 1;
  t = 1000000;
  lift();
}
static void working(void) {   /* Ask, while Hermes works on a command: Kotaro and the mic are Stop */
  ready(HELPER);
  ui.helper.chat = ui.helper.cont = true; ui.helper.state = HV_RUNNING; strcpy(ui.helper.id, "c0ffee");
  lift();
}
/* A finger from (x,y0) up to y1 in `ms`, resting `rest` ms before it goes and `hold` ms before it lets go. */
static void swipe(int x, int y0, int y1, int ms, int rest, int hold) {
  sample(true, x, y0);
  for (int i = 0; i < rest / 10; i++) sample(true, x, y0);
  for (int i = 10; i <= ms; i += 10) sample(true, x, y0 + (y1 - y0) * i / ms);
  for (int i = 0; i < hold / 10; i++) sample(true, x, y1);
}
static const home_page pages[] = {SPARKLES, HELPER, SENSORS, SETTINGS};
#define PAGES (int)(sizeof pages / sizeof pages[0])

static void where(void) {
  static const int ys[] = {QUARTER, 360, 382, 405, 419, EDGE, 447}, xs[] = {60, 110, 184, 250, 320}, ms[] = {60, 120, 300, 700};
  int n = 0;
  for (int p = 0; p < PAGES; p++) for (size_t y = 0; y < sizeof ys / sizeof *ys; y++)
    for (size_t x = 0; x < sizeof xs / sizeof *xs; x++) for (size_t m = 0; m < sizeof ms / sizeof *ms; m++) {
      ready(pages[p]); swipe(xs[x], ys[y], MIDDLE, ms[m], 20, 0);
      const bool shown = home_blob_shown(&ui) && ui.page == pages[p];
      lift();
      if (!shown || ui.page != HOME) { fprintf(stderr, "page %d from (%d,%d) in %d ms: circle %d, Home %d\n", pages[p], xs[x], ys[y], ms[m], shown, ui.page == HOME); assert(0); }
      idle(600); assert(ui.page == HOME && ui.slide_kind == HOME_MOTION_NONE);
      n++;
    }
  for (int p = 0; p < PAGES; p++) {   /* one row higher, and anywhere above: the page's */
    ready(pages[p]); swipe(184, QUARTER - 1, 120, 120, 20, 0); lift(); idle(600); assert(ui.page == pages[p]);
    ready(pages[p]); swipe(184, 250, 40, 120, 20, 0); lift(); idle(600); assert(ui.page == pages[p]);
  }
  printf("A where: %d swipes from the lowest quarter to the middle, all Home\n", n);
}

/* What the panel shows. The owner draws a page in 50 ms, the circle's first frame in 40 and the others in 22; a frame
 * takes 30 ms to send and the next one is drawn meanwhile (the board's own log). */
typedef struct { int ms, x, y; } point;
static const point flick[] = {{0,141,447},{20,147,438},{40,152,417},{50,155,381},{59,157,333},{79,157,286},{90,155,227},{110,155,227}};   /* recorded */
static const point short_flick[] = {{0,184,440},{10,184,425},{20,184,395},{30,184,350}};
static const point from_mic[] = {{0,176,392},{20,176,385},{30,175,366},{40,174,330},{50,173,286},{60,172,250},{70,172,236}};
static int watch(home_page page, const point *tr, int n, int phase, float w[64]) {
  ready(page);
  int shown = 0, k = 0; unsigned seen = 0; int64_t owner = t, panel = t; const int64_t down = t + 300000 + phase * 1000;
  for (int64_t end = down + 1200000; t < end;) {
    const int ms = (int)((t + 10000 - down) / 1000);
    while (ms >= 0 && k + 1 < n && tr[k + 1].ms <= ms) k++;
    if (ms >= 0 && ms <= tr[n - 1].ms) sample(true, tr[k].x, tr[k].y); else lift();
    if (t < owner) continue;
    screen = ui;
    const bool circle = home_blob_shown(&screen);
    const int64_t drawn = t + (circle ? (seen == screen.motion_id ? 22000 : 40000) : 50000);
    if (circle) { seen = screen.motion_id; if (shown < 64) w[shown++] = screen.blob.w; }
    panel = (drawn > panel ? drawn : panel) + 30000; owner = panel - 29000;
  }
  assert(ui.page == HOME);
  return shown;
}
static void seen(void) {
  static const struct { const char *name; const point *tr; int n; } fingers[] = {
    {"recorded flick", flick, 8}, {"short flick", short_flick, 4}, {"flick from the mic", from_mic, 7}};
  for (int f = 0; f < 3; f++) for (int p = 0; p < PAGES; p++) for (int phase = 0; phase < 60; phase += 7) {
    float w[64] = {0}; const int n = watch(pages[p], fingers[f].tr, fingers[f].n, phase, w);
    float step = w[0]; for (int i = 1; i < n; i++) step = fmaxf(step, w[i] - w[i - 1]);
    if (!phase && !p) { printf("  %s:", fingers[f].name); for (int i = 0; i < n; i++) printf(" %.0f", w[i]); puts(" px"); }
    bool grows = true; for (int i = 1; i < n; i++) if (w[i] <= w[i - 1]) grows = false;
    if (n < 6 || n > 13 || !grows || w[0] > 120 || step > 190 || w[n - 1] < 480) {
      fprintf(stderr, "%s, page %d, phase %d: %d frames with the circle:", fingers[f].name, pages[p], phase, n);
      for (int i = 0; i < n; i++) fprintf(stderr, " %.0f", w[i]);
      fputs(" px\n", stderr); assert(0);
    }
  }
  puts("B seen: a quick flick shows the circle grow over at least six frames, without a jump");
}

static void with_finger(void) {
  for (int p = 0; p < PAGES; p++) for (int y0 = QUARTER + 20; y0 <= 447; y0 += 13) {
    ready(pages[p]); sample(true, 184, y0);
    for (int y = y0 - 3; y >= MIDDLE; y -= 3) {          /* 0.3 px/ms up: exactly the finger's circle */
      sample(true, 184, y);
      if (y0 - y < 30) continue;
      const home_blob want = home_blob_pull(184, y0, (float)(y0 - y), 0);
      assert(home_blob_shown(&ui) && fabsf(ui.blob.w - want.w) < .01f && ui.blob.cx == 184.f && ui.blob.cy == 224.f && ui.blob.w == ui.blob.h);
    }
    sample(true, 184, MIDDLE); assert(ui.blob.w == HOME_REVEAL_DIAMETER);   /* at the middle it covers every corner */
    for (int y = MIDDLE; y < y0 - 40; y += 3) sample(true, 184, y);
    const home_blob back = home_blob_pull(184, y0, (float)(y0 - ui.last_y), 0);
    assert(fabsf(ui.blob.w - back.w) < .01f);              /* and back down again */
    const home_ui still = ui; sample(true, 184, ui.last_y); assert(home_visual_equal(&still, &ui));   /* a finger at rest: nothing to draw */
    lift(); idle(400); assert(ui.page == pages[p]);
  }
  /* quicker than the eye: it goes on growing while the finger already waits, and is there soon */
  ready(SETTINGS); sample(true, 184, 447); sample(true, 184, MIDDLE);
  assert(home_blob_shown(&ui) && ui.blob.w < 60);
  float was = ui.blob.w; int ms = 0;
  while (ui.blob.w < HOME_REVEAL_DIAMETER) { sample(true, 184, MIDDLE); ms += 10; assert(ui.blob.w > was && ui.blob.w - was < 60); was = ui.blob.w; assert(ms < 400); }
  assert(ms >= 200);
  puts("C with the finger: up, down and at rest; a jump is caught up with in under 0.4 s");
}

static void let_go(void) {
  for (int p = 0; p < PAGES; p++) for (int y0 = QUARTER; y0 <= 447; y0 += 37) {
    const int way = y0 - MIDDLE;
    ready(pages[p]); swipe(184, y0, y0 - (way * 62 + 99) / 100, 400, 0, 150); lift(); assert(ui.page == HOME);       /* slowly, a little short of the middle */
    ready(pages[p]); swipe(184, y0, y0 - way * 50 / 100, 400, 0, 150); lift(); assert(ui.page == pages[p]);           /* half way: back */
    assert(ui.slide_kind == HOME_MOTION_BACK); idle(400); assert(ui.page == pages[p] && home_layer_rest(&ui));
    ready(pages[p]); swipe(184, y0, MIDDLE - 20, 400, 0, 150); swipe(184, MIDDLE - 20, y0 - 20, 300, 0, 150); lift(); idle(400); assert(ui.page == pages[p]);   /* thought better of it */
  }
  /* quickly, a short way: Home, and the circle goes on from where it was, without a step */
  ready(SETTINGS); swipe(184, 440, 400, 40, 20, 0);
  const float held = ui.blob.w; lift();
  assert(ui.page == HOME && ui.slide_kind == HOME_MOTION_OUT && fabsf(ui.blob.w - held) < 30);
  float was = ui.blob.w; int ms = 0;
  while (ui.slide_kind == HOME_MOTION_OUT) { at(5000, false, 0, 0); ms += 5; if (ui.slide_kind == HOME_MOTION_OUT) { assert(ui.blob.w >= was && ui.blob.w - was < 40); was = ui.blob.w; } }
  assert(ms >= 150 && ms <= 300);
  /* above the bottom edge a quick little stroke is the page's (the water, most of all); a longer one is the swipe */
  for (int p = 0; p < PAGES; p++) for (int y0 = QUARTER + 30; y0 < EDGE; y0 += 25) {
    ready(pages[p]); swipe(184, y0, y0 - 40, 40, 0, 0); lift(); idle(400); assert(ui.page == pages[p] && home_layer_rest(&ui));
    ready(pages[p]); swipe(184, y0, y0 - 60, 60, 0, 0); lift(); assert(ui.page == HOME);
  }
  /* Up, and quickly down again: the page. However high the circle was, and even while it still ran after the finger, it
   * closes as calmly as it opens: no step, and a large one not in an instant. */
  float step_max = 0; int closings = 0;
  for (int y0 = QUARTER; y0 <= 447; y0 += 37) for (int top = MIDDLE - 90; top < y0 - 60; top += 22) for (int up_ms = 60; up_ms <= 400; up_ms += 85) for (int rest = 0; rest <= 300; rest += 100) for (int back = 24; back < y0 - top - 20; back += 24) {
    ready(SETTINGS); swipe(184, y0, top, up_ms, 0, rest);
    if (!home_blob_shown(&ui)) continue;
    swipe(184, top, top + back, back, 0, 0); lift();                                                                   /* 1 px/ms down */
    if (ui.slide_kind != HOME_MOTION_BACK) continue;
    float w = ui.blob.w; const float from = w; int took = 0; closings++;
    while (ui.slide_kind == HOME_MOTION_BACK) {
      at(10000, false, 0, 0); took += 10; const float now_w = home_blob_shown(&ui) ? ui.blob.w : 0.f;
      assert(now_w >= 0.f && now_w <= HOME_REVEAL_DIAMETER);
      if (w - now_w > step_max) step_max = w - now_w;
      if (w - now_w > 60) { fprintf(stderr, "closing: from y=%d up to %d in %d ms, %d ms rest, %d px down: the circle goes from %.0f to %.0f in 10 ms\n", y0, top, up_ms, rest, back, w, now_w); assert(0); }
      w = now_w;
    }
    assert(ui.page == SETTINGS && home_layer_rest(&ui) && took <= 230 && (from < 200 || took >= 120));
  }
  assert(closings > 500);
  printf("D let go: 62 %% of the way or quickly = Home, half way, back down or a little stroke = the page (%d closings, at most %.0f px in 10 ms)\n", closings, step_max);
}

static void kept(void) {
#if WAVESHARE_AI_PLUGIN_AI
  /* The mic answers at once, also under the thumb that is a little low: where the owner's was (173,425). */
  static const int mics[][2] = {{184,382},{171,419},{173,425},{200,440}};
  for (int i = 0; i < 4; i++) {
    const int x = mics[i][0], y = mics[i][1];
    ready(HELPER); sample(true, x, y); const int64_t t0 = t;
    assert(ui.helper.touching && ui.helper.armed);
    while (t - t0 < 390000) { sample(true, x, y); assert(ui.helper.state != HV_LISTENING); }
    sample(true, x, y); assert(ui.helper.state == HV_LISTENING && ui.helper.press_us == t0 + 400000);
    for (int k = 0; k < 80; k++) sample(true, x + k / 20, y - k / 2);   /* he talks and his thumb wanders 40 px up */
    assert(ui.page == HELPER && ui.helper.state == HV_LISTENING && !home_blob_shown(&ui));
    lift(); assert(ui.page == HELPER && ui.helper.want_send && !ui.helper.want_cancel);
    ready(HELPER); sample(true, x, y); while (ui.helper.state != HV_LISTENING) sample(true, x, y);
    for (int k = 0; k < 100; k++) sample(true, x, y);
    for (int k = 1; k <= 5; k++) sample(true, x, y - 11 * k);      /* and it flicks as it leaves */
    lift(); assert(ui.page == HELPER && ui.helper.want_send && !ui.helper.want_cancel);
    ready(HELPER); sample(true, x, y); sample(true, x, y); lift();
    assert(ui.page == HELPER && !strcmp(ui.helper.note, "Hold to talk") && !ui.helper.want_record);
  }
  /* A thumb that settles while it waits for the mic (the mic allows 12 px) loses nothing, at the very edge either. */
  for (int y = 372; y <= 447; y += 5) for (int dx = -12; dx <= 12; dx += 6) for (int dy = -12; dy <= 12; dy += 6) {
    if (y + dy > 447) continue;
    ready(HELPER); sample(true, 184, y); for (int k = 1; k <= 10; k++) sample(true, 184 + dx * k / 10, y + dy * k / 10);
    while (ui.helper.state != HV_LISTENING && t < 2000000) sample(true, 184 + dx, y + dy);
    if (ui.helper.state != HV_LISTENING) { fprintf(stderr, "a hold at y=%d that settles by %d,%d does not record\n", y, dx, dy); assert(0); }
    for (int k = 0; k < 80; k++) sample(true, 184 + dx, y + dy);
    lift(); assert(ui.page == HELPER && ui.helper.want_send && !ui.helper.want_cancel);
  }
  /* Stop: what Hermes works on goes on when the finger only swipes Home across it; a tap stops it. */
  static const int stops[][2] = {{184,382},{HELPER_CHAT_BOT_X,QUARTER + 4}};
  for (int i = 0; i < 2; i++) {
    const int x = stops[i][0], y = stops[i][1];
    working(); swipe(x, y, MIDDLE, 100, 0, 0); lift();
    assert(ui.page == HOME && !ui.helper.want_stop && ui.helper.state == HV_RUNNING);
    static const int drags[][2] = {{60,0},{-60,4},{0,50},{15,-9}};           /* sideways, or the chat scrolled: no Stop either */
    for (int k = 0; k < 4; k++) {
      working(); for (int i = 0; i <= 10; i++) sample(true, x + drags[k][0] * i / 10, y + drags[k][1] * i / 10);
      lift(); idle(600); assert(ui.page == HELPER && !ui.helper.want_stop && ui.helper.state == HV_RUNNING);
      working(); for (int i = 0; i <= 10; i++) sample(true, x + drags[k][0] * i / 10, y + drags[k][1] * i / 10);
      sample(true, x, y); lift(); assert(ui.page == HELPER && !ui.helper.want_stop);   /* not even back where it began */
    }
    static const int rolls[][2] = {{2,-1},{0,-14},{12,-6},{-12,6},{0,14}};   /* a thumb rolls up to a millimetre as it taps */
    for (int k = 0; k < 5; k++) {
      working(); sample(true, x, y); sample(true, x + rolls[k][0] / 2, y + rolls[k][1] / 2); sample(true, x + rolls[k][0], y + rolls[k][1]); lift();
      if (ui.page != HELPER || !ui.helper.want_stop) { fprintf(stderr, "Stop: a tap at (%d,%d) that rolls %d,%d is lost\n", x, y, rolls[k][0], rolls[k][1]); assert(0); }
      assert(ui.helper.state == HV_STOPPING);
    }
  }
  for (int y = EDGE; y < 448; y += 3) for (int roll = 0; roll <= 14; roll++) {   /* at the very edge, too */
    working(); sample(true, 184, y); sample(true, 184, y - roll / 2); sample(true, 184, y - roll); lift();
    if (ui.page != HELPER || !ui.helper.want_stop) { fprintf(stderr, "Stop: a tap at y=%d that rolls %d px up is lost\n", y, roll); assert(0); }
  }
  ready(HELPER); swipe(184, 382, MIDDLE, 100, 0, 0); lift();   /* across the mic: nothing was recorded, no hint */
  assert(ui.page == HOME && !ui.helper.want_record && !ui.helper.note[0]);
  ready(HELPER); for (int k = 0; k <= 8; k++) sample(true, 300 - 20 * k, 350); lift(); idle(600);
  assert(ui.page == HELPER && ui.helper.bot == 1);           /* sideways: the next bot */
  for (int back = 0; back < 2; back++) {                      /* begun sideways, then up: the swipe, and the bot stays who he is */
    ready(HELPER); for (int k = 0; k <= 6; k++) sample(true, 250 - 10 * k, 400);
    assert(ui.helper.swiping);
    for (int y = 390; y >= 240; y -= 10) sample(true, 190, y);
    assert(home_blob_shown(&ui) && !ui.helper.swiping);
    if (back) for (int y = 250; y <= 390; y += 10) sample(true, 190, y);
    lift(); idle(600);
    assert(ui.page == (back ? HELPER : HOME) && ui.helper.bot == 0 && ui.helper.move.phase == ASK_STILL && home_layer_rest(&ui));
  }
#endif
  /* The water has the finger from its first moment, and keeps one that has played with it for a while. */
  ready(SPARKLES); sample(true, 100, 360); assert(ui.input.down && ui.input.scene.press_n == 1); lift();
  ready(SPARKLES); swipe(184, 380, 180, 300, 600, 0); lift(); idle(600); assert(ui.page == SPARKLES && ui.input.scene.press_n == 1);
  ready(SPARKLES); for (int k = 0; k <= 20; k++) sample(true, 40 + 12 * k, 390); assert(ui.input.down && !ui.edge); lift(); assert(ui.page == SPARKLES);
  ready(SPARKLES); swipe(184, 400, 300, 50, 0, 0); assert(ui.edge && !ui.input.down); lift();   /* the swipe takes the finger off the water */
  /* A button under the start of the swipe is not pressed; a tap on it still is. */
  int buttons = 0;
  for (int tab = 0; tab < SETTINGS_TABS; tab++) {
    ready(SETTINGS); ui.settings_tab = (settings_page)tab; lift();
    if ((int)ui.settings_tab != tab) continue;
    const settings_buttons b = home_settings_buttons(&ui, ui.input.stamp_us);
    for (int k = 0; k < b.count; k++) {
      const int cx = b.t[k].x + b.t[k].w / 2, cy = b.t[k].y + b.t[k].h / 2;
      if (cy < QUARTER) continue;
      buttons++;
      ready(SETTINGS); ui.settings_tab = (settings_page)tab; lift();   /* a tap is a tap, rolling or not */
      home_ui still = ui; home_sample(&still, t + 10000, true, cx, cy); home_sample(&still, t + 40000, true, cx, cy); home_sample(&still, t + 70000, false, 0, 0);
      sample(true, cx, cy); at(30000, true, cx + 3, cy - 14); at(30000, false, 0, 0);
      if (ui.settings_tab != still.settings_tab || ui.sound_off != still.sound_off || ui.theme_mode != still.theme_mode || ui.accent != still.accent) {
        fprintf(stderr, "Settings page %d: a tap at (%d,%d) that rolls 14 px up is lost\n", tab, cx, cy); assert(0);
      }
      ready(SETTINGS); ui.settings_tab = (settings_page)tab; lift();
      const home_ui before = ui;
      swipe(cx, cy, MIDDLE, 120, 20, 0); lift();
      assert(ui.page == HOME && ui.settings_tab == before.settings_tab && ui.sound_off == before.sound_off && ui.theme_mode == before.theme_mode && ui.accent == before.accent);
    }
  }
  assert(buttons >= 3);
  ready(SENSORS); sample(true, 184, 350); sample(true, 186, 336); lift(); assert(ui.page == SENSORS && ui.sensors.refresh);
  ready(SENSORS); swipe(184, 350, MIDDLE, 120, 20, 0); lift(); assert(ui.page == HOME && !ui.sensors.refresh);
  /* A menu longer than the screen: a finger that goes up on a row scrolls it, also once too often at its end. The very
   * bottom edge is the way Home all the same. */
  for (int y = QUARTER; y < EDGE; y += 12) {
    ready(SETTINGS); ui.settings_tab = SETTINGS_MENU; lift();
    for (int k = 0; k < 8; k++) {
      const unsigned char top = ui.menu_top;
      swipe(184, y, y - 200, 200, 20, 0); assert(!home_blob_shown(&ui) && (ui.menu_top > top || k > 2));
      lift(); idle(600); assert(ui.page == SETTINGS && ui.settings_tab == SETTINGS_MENU);
    }
    swipe(184, 440, MIDDLE, 120, 20, 0); lift(); assert(ui.page == HOME);
  }
  for (int y = EDGE; y < 448; y += 9) { ready(SETTINGS); ui.settings_tab = SETTINGS_MENU; lift(); swipe(184, y, MIDDLE, 120, 20, 0); assert(home_blob_shown(&ui) && ui.menu_top == 0); lift(); assert(ui.page == HOME); }
  /* The page changes by itself (USB) under a finger at rest: letting go presses nothing on the new one. */
  ready(SETTINGS); sample(true, 184, 350); ui.page = HOME; sample(true, 184, 350); lift(); idle(600); assert(ui.page == HOME);
  ready(SETTINGS); sample(true, 184, 350); ui.page = SENSORS; sample(true, 184, 350); lift(); assert(ui.page == SENSORS && !ui.sensors.refresh);
  ready(SETTINGS); sample(true, 184, 350); ui.page = SENSORS; sample(true, 184, 350); swipe(184, 350, 200, 100, 0, 0); lift(); idle(600); assert(ui.page == SENSORS);
  puts("E kept: the mic and what is just under it, Stop, the water, buttons, sideways");
}

static void rest_first(void) {
  for (int p = 0; p < PAGES; p++) for (int x = 80; x <= 290; x += 52) for (int rest = 0; rest <= 1500; rest += 250) {
    ready(pages[p]); swipe(x, 447, MIDDLE, 250, rest, 0); assert(home_blob_shown(&ui)); lift();
    if (ui.page != HOME) { fprintf(stderr, "page %d x %d: %d ms of rest at the edge, then the swipe: not Home\n", pages[p], x, rest); assert(0); }
#if WAVESHARE_AI_PLUGIN_AI
    assert(!ui.helper.want_send && !ui.helper.holding);      /* what the mic heard meanwhile is dropped */
#endif
  }
  for (int p = 0; p < PAGES; p++) {                           /* it wanders along the edge first */
    ready(pages[p]); sample(true, 150, 447); for (int k = 0; k < 20; k++) sample(true, 150 + k * 2, 446);
    swipe(190, 445, MIDDLE, 200, 0, 0); lift(); assert(ui.page == HOME);
  }
  puts("F rest first: at the bottom edge a finger can wait or wander, and then swipe");
}

static uint16_t px[SPARKLES_PIXELS], page_px[SPARKLES_PIXELS], home_px[SPARKLES_PIXELS], out[SPARKLES_PIXELS], plain[SPARKLES_PIXELS];
static int away(uint16_t a, uint16_t b) { return abs((a >> 11) - (b >> 11)) * 2 + abs(((a >> 5) & 63) - ((b >> 5) & 63)) + abs((a & 31) - (b & 31)) * 2; }
static void ring(void) {
  for (int mode = 0; mode < 2; mode++) for (int accent = 0; accent < 5; accent++) {
    ready(SETTINGS); ui.theme_mode = (unsigned char)(mode ? THEME_DARK : THEME_LIGHT); ui.accent = (unsigned char)accent;
    assert(home_render(&ui, page_px, SPARKLES_PIXELS));
    home_snapshot snap = {.px = px, .home = home_px};
    sample(true, 184, 447); int checked = 0;
    for (int y = 440; y >= MIDDLE; y -= 4) {
      sample(true, 184, y); if (!home_blob_shown(&ui)) continue;
      assert(home_compose(&ui, out, SPARKLES_PIXELS, &snap, NULL, -1));
      theme_use(ui.theme_mode, ui.accent); const uint16_t blue = theme_c(TA_FILL);
      const float R = ui.blob.w * .5f; int in = 0, band = 0, tinted = 0;
      for (int Y = 0; Y < 448; Y++) for (int X = 0; X < 368; X++) {
        const float d = hypotf(X + .5f - 184, Y + .5f - 224); const uint16_t c = out[Y * 368 + X];
        if (d > R + 1.5f) assert(c == page_px[Y * 368 + X]);                                  /* outside: the page */
        else if (d < R - 14) { assert(c == home_px[Y * 368 + X]); in++; }                      /* inside: the real Home */
        else if (d < R - 1.5f && d > R - 8) { band++; if (away(c, blue) < away(home_px[Y * 368 + X], blue) || c == blue) tinted++; }
      }
      if (R > 12 && R < 180) { assert(band > 50 && tinted >= band * 95 / 100); checked++; }     /* the theme's colour goes round it */
      if (R > 60) assert(in > 1000);
      if (R > 2 && R < 7) assert(away(out[224 * 368 + 184], blue) * 2 <= away(home_px[224 * 368 + 184], blue) + 16);   /* it starts as a dot of that colour */
    }
    assert(checked >= 6 && ui.blob.w == HOME_REVEAL_DIAMETER);
    ui.page = HOME; ui.slide_kind = HOME_MOTION_NONE; assert(home_render(&ui, plain, SPARKLES_PIXELS));
    assert(!memcmp(out, plain, sizeof plain));                                                 /* full: plain Home, no seam when the circle ends */
  }
  puts("G the circle: a dot of the theme's colour, then a thin line of it round the real Home, then plain Home");
}

/* Kotaro on the Ask tile is another picture all the time, and one picture of him is a whole frame's work: the circle
 * opens on the one that is there, also when the finger is gone before the first frame of it is painted. */
static void no_painting(void) {
  int ask = -1; for (int i = 0; i < HOME_TILES; i++) if (home_tiles[i].icon == TILE_ICON_BOTS) ask = i;
  if (ask < 0) return;
  uint16_t *store = calloc(home_icons_store_px(), sizeof *store); assert(store); home_icons_set_storage(store);
  int swipes = 0;
  for (int p = 0; p < PAGES; p++) for (int wait = 0; wait < 14; wait++) for (int late = 0; late < 2; late++) {
    ready(HOME); ui.tile = ask; lift();
    for (int k = 0; k < 40 + 31 * wait; k++) { idle(100); assert(home_render(&ui, out, SPARKLES_PIXELS)); home_icons_still(&ui, page_px); }
    ui.page = pages[p]; if (pages[p] == SETTINGS) ui.settings_tab = SETTINGS_DISPLAY;
    for (int k = 0; k < 7; k++) { idle(300 + 90 * wait); home_icons_still(&ui, out); }
    assert(home_render(&ui, page_px, SPARKLES_PIXELS));
    home_snapshot snap = {.px = px, .home = home_px};
    const unsigned built = home_icon_builds;
    sample(true, 184, 447); int frames = 0;
    for (int k = 1; k <= 10; k++) { sample(true, 184, 447 - 20 * k); if (!late && k % 3 == 0 && home_blob_shown(&ui)) { assert(home_compose(&ui, out, SPARKLES_PIXELS, &snap, page_px, ui.slide_page)); frames++; } }
    lift();
    for (int k = 0; k < 40 && home_blob_shown(&ui); k++) { assert(home_compose(&ui, out, SPARKLES_PIXELS, &snap, page_px, ui.slide_page)); frames++; idle(30); }
    if (home_icon_builds != built) { fprintf(stderr, "page %d, %s: the circle waited for %u pictures of Kotaro\n", (int)pages[p], late ? "let go before its first frame" : "held", home_icon_builds - built); assert(0); }
    assert(ui.page == HOME && frames >= 4); swipes++;
  }
  for (int wait = 0; wait < 14; wait++) {                     /* ... and while he dozes, the sign-in not known yet */
    ready(HOME); ui.tile = ask; ui.phone.st.valid = false; lift();
    for (int k = 0; k < 25; k++) { idle(100); assert(home_render(&ui, out, SPARKLES_PIXELS)); home_icons_still(&ui, page_px); }
    ui.page = SETTINGS; ui.settings_tab = SETTINGS_DISPLAY; idle(2000 + 370 * wait);
    home_snapshot snap = {.px = px, .home = home_px}; const unsigned built = home_icon_builds;
    swipe(184, 447, 247, 100, 0, 0); assert(home_blob_shown(&ui) && home_compose(&ui, out, SPARKLES_PIXELS, &snap, NULL, -1)); lift();
    for (int k = 0; k < 40 && home_blob_shown(&ui); k++) { assert(home_compose(&ui, out, SPARKLES_PIXELS, &snap, NULL, -1)); idle(30); }
    if (ui.page != HOME || home_icon_builds != built) { fprintf(stderr, "the circle waited for %u pictures of the dozing Kotaro\n", home_icon_builds - built); assert(0); }
  }
  for (int wait = 0; wait < 60; wait++) {                     /* the same for the slide of a tile that opens */
    ready(HOME); ui.tile = ask; lift();
    for (int k = 0; k < 40 + wait; k++) { idle(100); assert(home_render(&ui, out, SPARKLES_PIXELS)); home_icons_still(&ui, page_px); }
    home_snapshot snap = {.px = px, .home = home_px};
    sample(true, 184, 200); sample(true, 184, 200); assert(home_render(&ui, out, SPARKLES_PIXELS)); lift();
    const unsigned built = home_icon_builds; int frames = 0;
    assert(ui.page == HELPER && !home_layer_rest(&ui));
    for (int k = 0; k < 40 && !home_layer_rest(&ui); k++) { assert(home_compose(&ui, out, SPARKLES_PIXELS, &snap, NULL, -1)); frames++; idle(30); }
    if (home_icon_builds != built) { fprintf(stderr, "the tile's slide waited for %u pictures of Kotaro\n", home_icon_builds - built); assert(0); }
    assert(frames >= 3);
  }
  home_icons_set_storage(NULL); free(store);
  printf("H quick to start: %d swipes, no picture painted while the circle opens\n", swipes);
}

int main(int argc, char **argv) {
  static const struct { const char *name; void (*run)(void); } parts[] = {{"A", where}, {"B", seen}, {"C", with_finger}, {"D", let_go}, {"E", kept}, {"F", rest_first}, {"G", ring}, {"H", no_painting}};
  int ran = 0;
  for (size_t i = 0; i < sizeof parts / sizeof *parts; i++) if (argc < 2 || !strcmp(argv[1], parts[i].name)) { parts[i].run(); ran++; }
  assert(ran);
  return 0;
}
