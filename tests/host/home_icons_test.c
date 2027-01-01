/* Home tiles (home_icons.h): every tile a whole page. The cached picture (rows copied) and the page painted straight
 * into the frame (no cache memory) give the same pixels for every tile, state, theme and swipe offset; a swipe frame is
 * the two resting pages side by side; the cache is rebuilt only when its key changes, a swipe builds nothing once its
 * neighbours are ready, and the missing ones are painted while the screen is still, nearest first; nothing writes
 * outside the frame; the Sparkles tile is the page it opens; and a resting Home asks for no repaint. */
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "home_render.h"

#define N SPARKLES_PIXELS
enum {S_ON, S_LOADING, S_OFF, S_MODES};
static void setup(home_ui *s, int mode) {
  memset(s, 0, sizeof *s);
  s->connected = s->saved = true;
  s->pair.state = PAIR_ENROLLED_UNPAIRED; s->pair.live_http = 200; s->pair.live_ok = true;
  if (mode != S_LOADING) {   /* no phone status yet = the sign-in tiles are LOADING */
    s->phone.st.valid = true; s->phone.st.state = mode == S_ON ? PH_AUTHORIZED : PH_NONE; s->phone.st.flags = PHONE_FLAG_REQUIRED;
#if WAVESHARE_AI_PROVIDER_HOME_ASSISTANT
    s->phone_ha.st = s->phone.st;
#endif
  }
  s->page = HOME;
}
/* Render into a frame inside guard words; `off` 0 = 4-byte aligned frame (the board), 1 = only 2-byte aligned. */
static void render(const home_ui *s, uint16_t *out, int off) {
  uint16_t *a = malloc((N + 16) * sizeof *a);
  assert(a);
  for (int i = 0; i < N + 16; i++) a[i] = 0xbeef;
  uint16_t *p = a + 8 + off;
  for (int i = 0; i < N; i++) p[i] = 0x1234;   /* what a missed pixel would show */
  assert(home_render(s, p, N));
  for (int i = 0; i < 8 + off; i++) assert(a[i] == 0xbeef);
  for (int i = 8 + off + N; i < N + 16; i++) assert(a[i] == 0xbeef);
  memcpy(out, p, N * sizeof *out);
  free(a);
}
static uint16_t *own_store;
static uint16_t spare[N];
static int still(const home_ui *s) { int n = 0; while (home_icons_still(s, spare) >= 0) n++; return n; }  /* what the owner does while the picture is still */
static void cache_on(void) { home_icons_set_storage(own_store); }
static void cache_off(void) { home_icons_set_storage(NULL); }
static uint16_t fc[N], fd[N], fe[N], fa[N], fb[N];

static void same_pixels(void) {
  static const int drags[] = {0, -37, -184, -300, 150, 367, -520, -1};
  int cases = 0, frames = 0;
  for (int mode = 0; mode < S_MODES; mode++)
    for (int dark = 0; dark < 2; dark++)
      for (int tile = 0; tile < HOME_TILES; tile++)
        for (unsigned di = 0; di < sizeof drags / sizeof *drags; di++) {
          home_ui s; setup(&s, mode);
          s.tile = tile; s.theme_mode = (uint8_t)dark; s.accent = (uint8_t)((tile + mode + di) % THEME_ACCENTS);
          s.input.scene.time = .3f;   /* every loading tile on its first doze step, so the pages agree */
          s.drag_offset = drags[di];
          int off = (int)(di & 1);
          cache_off(); render(&s, fd, off);                              /* direct */
          cache_on();  render(&s, fc, off);                              /* cold cache: built inside this frame */
          assert(!memcmp(fc, fd, sizeof fc));
          s.drag_offset = 0; render(&s, fe, 0); still(&s);               /* rest frames warm the cache ... */
          s.drag_offset = drags[di]; render(&s, fc, off);                /* ... and the swipe frame is the same picture */
          assert(!memcmp(fc, fd, sizeof fc));
          cases++; frames += 4;
        }
  printf("cached == direct, cold == warm: %d cases, %d frames (3 tile states x Light/Dark x tiles x 8 offsets, aligned and 2-byte-aligned frames)\n", cases, frames);
}

/* A swipe frame between tile k and k+1 is the two resting pages cut at the offset (pills and all), for every state and
 * theme, cached or not. */
static void side_by_side(void) {
  int frames = 0;
  for (int cached = 0; cached < 2; cached++)
    for (int mode = 0; mode < S_MODES; mode++)
      for (int dark = 0; dark < 2; dark++)
        for (int k = 0; k + 1 < HOME_TILES; k++) {
          if (cached) cache_on(); else cache_off();
          home_ui s; setup(&s, mode); s.theme_mode = (uint8_t)dark; s.input.scene.time = .3f;
          s.tile = k; render(&s, fa, 0);
          s.tile = k + 1; render(&s, fb, 0);
          s.tile = k;
          for (int drag = -5; drag > -368; drag -= 61) {
            s.drag_offset = drag; render(&s, fc, drag & 1);
            int c = 368 + drag;
            for (int y = 0; y < 448; y++) {
              assert(!memcmp(fc + y * 368, fa + y * 368 - drag, (size_t)c * sizeof *fc));
              assert(!memcmp(fc + y * 368 + c, fb + y * 368, (size_t)-drag * sizeof *fc));
            }
            frames++;
          }
        }
  cache_on();
  printf("swipe frames: %d, each the two resting pages side by side (cached and direct, every state and theme)\n", frames);
}

static void cache_rules(void) {
  home_ui s; setup(&s, S_ON); s.tile = HOME_TILES > 1 ? 1 : 0;
  cache_on();
  unsigned b0 = home_icon_builds;
  render(&s, fc, 0);
  assert(home_icon_builds == b0 + 1);                                    /* a frame paints the shown tile only */
  { home_ui m = s; m.drag_offset = -100; unsigned b = home_icon_builds; render(&m, fd, 0); assert(home_icon_builds == b + (s.tile + 1 < HOME_TILES)); }  /* a swipe: the one coming into view, if there is one */
  cache_on(); render(&s, fc, 0);
  /* idle: nearest first */
  { int order[HOME_TILES], n = 0, i; while ((i = home_icons_still(&s, spare)) >= 0) order[n++] = i;
    assert(n == HOME_TILES - 1);
    for (int j = 1; j < n; j++) assert(abs(order[j] - s.tile) >= abs(order[j - 1] - s.tile)); }
  assert(still(&s) == 0);
  unsigned warm = home_icon_builds;
  render(&s, fc, 0); assert(home_icon_builds == warm);                   /* a repeat builds nothing */
  for (int t = 0; t < HOME_TILES; t++) { s.tile = t; for (int d = -367; d <= 367; d += 61) { s.drag_offset = d; render(&s, fc, 0); } }
  s.tile = HOME_TILES > 1 ? 1 : 0;
  assert(home_icon_builds == warm);                                      /* a swipe either way, through every tile, builds nothing */
  { home_ui a = s; a.page = SPARKLES; a.drag_offset = 0; a.theme_mode = THEME_DARK; assert(still(&a) == 0); }  /* not on an animated page */
  s.drag_offset = 0; s.accent = (uint8_t)((s.accent + 1) % THEME_ACCENTS);
  render(&s, fc, 0); assert(still(&s) == 0 && home_icon_builds == warm);  /* no tile draws the accent: nothing to rebuild */
  s.theme_mode = THEME_DARK;
  render(&s, fc, 0); assert(home_icon_builds == warm + 1);               /* a new theme rebuilds the shown tile ... */
  assert(still(&s) == HOME_TILES - 1);                                   /* ... and the others while still */
  /* A loading Ask tile dozes at HI_DOZE_HZ, not at the frame rate, and never repaints in the middle of a swipe. */
  for (int t = 0; t < HOME_TILES; t++) {
    home_ui l; setup(&l, S_LOADING); l.tile = t;
    render(&l, fc, 0); still(&l);
    unsigned d0 = home_icon_builds;
    for (int k = 0; k < 120; k++) { l.input.scene.time += 1.f / 30.f; render(&l, fc, 0); still(&l); }   /* 4 s at 30 fps */
    assert(home_icon_builds - d0 <= 5);
    d0 = home_icon_builds;
    for (int k = 0; k < 120; k++) { l.input.scene.time += 1.f / 30.f; l.drag_offset = 40 + k; render(&l, fc, 0); }
    assert(home_icon_builds == d0);
  }
  /* No cache memory: nothing is built, the frame is still complete. */
  cache_off(); warm = home_icon_builds; s.drag_offset = -100;
  render(&s, fc, 0); assert(home_icon_builds == warm && still(&s) == 0);
  int paint = 0; for (int i = 0; i < N; i++) paint += fc[i] != 0x1234;
  assert(paint == N);
  cache_on();
  size_t bytes = home_icons_store_px() * sizeof(uint16_t);
  assert(bytes <= (size_t)HOME_TILES * N * sizeof(uint16_t));
  printf("cache: built once per key, nearest first while still, none in a swipe once warm, theme rebuilds, accent does not; store %zu bytes\n", bytes);
}

/* The Sparkles tile is the page it opens: at rest with no sessions the very frame the page draws at the still's moment;
 * with sessions the bubbles where the page has them (sp_deep_over lays them straight on the picture, the page mixes them
 * into its 8-bit light first: a few levels apart at their edges). */
static void sparkles_is_its_page(void) {
  int tile = home_tile_index(SPARKLES);
  if (tile < 0) return;
  home_ui s; setup(&s, S_ON); s.tile = tile;
  render(&s, fa, 0);
  home_ui pg = s; pg.page = SPARKLES; pg.input.scene.time = HI_SPARKLE_TIME; home_sparkle_entry(&pg); render(&pg, fb, 0);
  assert(!memcmp(fa, fb, sizeof fa));
  /* with five sessions, run in on Home */
  s.live.valid = true; s.live.count = 5; s.live.received_us = s.live_now_us = 100; s.live.flags = LIVE_FLAG_MEASURED; s.live.level = 2;
  for (int i = 0; i < 5; i++) { s.live.ids[i] = (uint64_t)(i + 1) * 0x9e3779b97f4a7c15ull; s.live.idle[i] = i >= 3; }
  s.input.scene.time = HI_SPARKLE_TIME - 6.f;
  for (int k = 0; k < 90; k++) { s.input.scene.time += .066f; render(&s, fa, 0); }
  s.input.scene.time = HI_SPARKLE_TIME; render(&s, fa, 0);
  pg = s; pg.page = SPARKLES; home_sparkle_entry(&pg); render(&pg, fb, 0);
  int differ = 0, worst = 0;
  for (int i = 0; i < N; i++) if (fa[i] != fb[i]) {
    differ++;
    int d = abs((fa[i] >> 11) - (fb[i] >> 11)), g = abs(((fa[i] >> 5) & 63) - ((fb[i] >> 5) & 63)) / 2, b = abs((fa[i] & 31) - (fb[i] & 31));
    d = d > g ? d : g; d = d > b ? d : b; if (d > worst) worst = d;
  }
  printf("Sparkles tile vs its page at the same moment: no sessions identical; 5 sessions %d px differ (%.2f %%), at most %d levels of 31\n", differ, 100.0 * differ / N, worst);
  assert(differ < N / 20 && worst <= 4);
  s.live.count = 0; for (int k = 0; k < 200 && sp_deep_n; k++) { s.input.scene.time += .066f; render(&s, fa, 0); }   /* the last ones pop */
  assert(!sp_deep_n);
}


/* ---- The Ask tile's Kotaro: in his t-shirt, alive, and resting between his pictures ---- */
static int ask_tile(void) { for (int i = 0; i < HOME_TILES; i++) if (home_tiles[i].icon == TILE_ICON_BOTS) return i; return -1; }
static unsigned ask_step(const home_ui *s) { int i = ask_tile(); tile_status st = home_tile_status(s, i); return home_icon_spec_of(s, i, &st).step; }
static void run_for(home_ui *s, int64_t *t, int ms) { for (int k = 0; k < ms / 10; k++) home_sample(s, *t += 10000, false, 0, 0); }
static uint16_t paper_of(int dark) { return theme_565(theme_tile_paper(dark)); }
static uint64_t picture_hash(const uint16_t *p) { uint64_t h = 1469598103934665603ull; for (int i = 0; i < HI_PILL_TOP * 368; i++) h = (h ^ p[i]) * 1099511628211ull; return h; }
typedef struct { int x0, x1, y0, y1; } box_t;
static box_t box_of(const uint16_t *p, uint16_t paper) {
  box_t b = {368, -1, 448, -1};
  for (int y = 0; y < HI_PILL_TOP; y++) for (int x = 0; x < 368; x++) if (p[y * 368 + x] != paper) {
    if (x < b.x0) b.x0 = x; if (x > b.x1) b.x1 = x; if (y < b.y0) b.y0 = y; if (y > b.y1) b.y1 = y; }
  return b;
}
static home_ui ask_home(int mode, int dark) {
  home_ui s; setup(&s, mode); s.tile = ask_tile(); s.theme_mode = (uint8_t)dark; return s;
}
static unsigned count_px(const uint16_t *p, uint16_t c) { unsigned n = 0; for (int i = 0; i < HI_PILL_TOP * 368; i++) n += p[i] == c; return n; }

/* Ready, loading and closed: he wears the Helper outfit in all three (loading and closed are exactly his bot_art.h
 * drawing in that look; ready shows the outfit's cloth). */
static void shirt_in_every_state(void) {
  if (ask_tile() < 0) return;   /* a build without the Ask tile */
  cache_off();
  for (int dark = 0; dark < 2; dark++) {
    theme_use(dark ? THEME_DARK : THEME_LIGHT, 0);
    const uint16_t paper = paper_of(dark);
    bot_pose ref = {.look = bot_look_of("helper"), .u = HI_BOT_U, .cx = HI_GX, .cy = HI_BOT_CY};
    assert(bot_wears_shirt(bot_outfit_of(ref.look)->wear));
    for (int mode = 0; mode < S_MODES; mode++) {
      home_ui s = ask_home(mode, dark);
      s.input.scene.time = 1.7f;
      render(&s, fa, 0);
      if (mode == S_ON) {
        bot_colors c = bot_colors_of(&ref);
        assert(count_px(fa, c.cloth) > 300 && count_px(fa, c.cloth2) > 100);   /* the mustard and the white of the stripes */
        continue;
      }
      ref.mood = mode == S_LOADING ? BOT_LOADING : BOT_SLEEP; ref.grey = mode == S_OFF;
      ref.t = ref.mood_t = mode == S_LOADING ? 1.f : .6f;
      for (int i = 0; i < N; i++) fb[i] = paper;
      bot_art_draw(fb, &ref);
      for (int i = 0; i < HI_PILL_TOP * 368; i++) if (fa[i] != fb[i]) { printf("mode %d dark %d: pixel %d differs from the Helper-look drawing\n", mode, dark, i); assert(0); }
    }
  }
  theme_use(THEME_LIGHT, 0);
  puts("Ask tile: the Helper outfit in every state (ready, loading, closed), Light and Dark");
}

/* A minute of a resting Home: he lives (his step changes a few times a second at most, each change a new picture) and
 * Home rests in between: home_visual_equal is true exactly while the step stays. */
static void alive_and_resting(void) {
  if (ask_tile() < 0) return;   /* a build without the Ask tile */
  cache_off();
  for (int dark = 0; dark < 2; dark++) {
    home_ui s = ask_home(S_ON, dark); int64_t t = 1000000;
    run_for(&s, &t, 300);
    unsigned changes = 0, same_pic = 0, worst_second = 0, in_second = 0; uint64_t last = 0; int sec_at = 0;
    render(&s, fa, 0); last = picture_hash(fa);
    for (int k = 0; k < 6000; k++) {
      home_ui b = s; home_sample(&s, t += 10000, false, 0, 0);
      bool eq = home_visual_equal(&b, &s);
      assert(eq == (ask_step(&b) == ask_step(&s)));              /* rests exactly while his picture does */
      if (!eq) {
        changes++; in_second++;
        render(&s, fa, 0); uint64_t h = picture_hash(fa);
        if (h == last) same_pic++;
        last = h;
      }
      if (k / 100 != sec_at) { sec_at = k / 100; if (in_second > worst_second) worst_second = in_second; in_second = 0; }
    }
    printf("alive: %u pictures in 60 s (dark %d), %u of them no different from the one before, at most %u in one second\n", changes, dark, same_pic, worst_second);
    assert(changes >= 40 && changes <= 400);       /* breathes, blinks and plays: a few pictures a second, never the frame rate */
    assert(worst_second <= 10);
    assert(same_pic * 20 <= changes);              /* a step is a new picture (a held frame of a trick is the odd one) */
  }
  puts("Ask tile: alive; repaints only when his picture changes");
}

/* While a finger is down and while the strip moves nothing is repainted: the picture that is there stays, and he goes
 * on from there afterwards. A neighbour's cached picture stays valid while another tile is shown. */
static void frozen_under_a_finger(void) {
  if (ask_tile() < 0) return;   /* a build without the Ask tile */
  cache_on();
  int ask = ask_tile(), away = ask > 0 ? ask - 1 : ask + 1;
  home_ui s = ask_home(S_ON, 0); int64_t t = 1000000;
  run_for(&s, &t, 300); render(&s, fc, 0); still(&s);
  unsigned b0 = home_icon_builds, moved = 0;
  /* a finger resting on him for 8 s: a dozen steps go by, none is painted, Home rests */
  for (int k = 0; k < 800; k++) {
    home_ui b = s; home_sample(&s, t += 10000, true, 184, 230);
    render(&s, fc, 0);
    if (k > 3) assert(home_visual_equal(&b, &s));
    moved += ask_step(&b) != ask_step(&s);
  }
  assert(home_icon_builds == b0 && moved >= 5);
  /* a slow swipe to the neighbour: the strip moves for seconds, nothing of his is painted */
  int dir = away < ask ? 1 : -1;
  for (int k = 0; k < 30; k++) { home_sample(&s, t += 10000, false, 0, 0); render(&s, fc, 0); still(&s); }   /* lifted: he goes on from the clock */
  b0 = home_icon_builds;
  { int x0 = dir > 0 ? 100 : 268;
    home_sample(&s, t += 10000, true, x0, 230);
    for (int k = 1; k <= 100; k++) { home_sample(&s, t += 20000, true, x0 + dir * (k * 19 / 10), 230); render(&s, fc, 0); } }
  assert(home_icon_builds == b0);
  for (int k = 0; k < 400 && (k < 3 || s.drag_offset || s.home_slide_from || home_motion_moving(&s)); k++) { home_sample(&s, t += 16000, false, 0, 0); render(&s, fc, 0); }   /* the lift and the settle */
  assert(s.tile == away && !s.drag_offset);
  assert(still(&s) == 0);                                   /* the neighbours (and so his tile) stayed valid */
  b0 = home_icon_builds;
  for (int k = 0; k < 3000; k++) { home_sample(&s, t += 10000, false, 0, 0); render(&s, fc, 0); still(&s); }
  assert(home_icon_builds == b0);                           /* 30 s on another tile: his picture is not touched */
  /* and back: he goes on, alive */
  { int x0 = dir > 0 ? 330 : 38;
    home_sample(&s, t += 10000, true, x0, 230);
    for (int k = 1; k <= 20; k++) home_sample(&s, t += 10000, true, x0 - dir * k * 12, 230);
    for (int k = 0; k < 400 && (k < 3 || s.drag_offset || s.home_slide_from || home_motion_moving(&s)); k++) { home_sample(&s, t += 16000, false, 0, 0); render(&s, fc, 0); still(&s); } }
  assert(s.tile == ask);
  b0 = home_icon_builds;
  for (int k = 0; k < 1500; k++) { home_sample(&s, t += 10000, false, 0, 0); render(&s, fc, 0); still(&s); }
  assert(home_icon_builds - b0 >= 10);
  puts("Ask tile: nothing is painted under a finger or in a swipe, none while he is a neighbour, he goes on when he lands");
}

/* After 2 minutes without a touch he lies down and sleeps: a picture about once a second at most, lower and smaller than
 * sitting; a touch wakes him. */
static void nap(void) {
  if (ask_tile() < 0) return;   /* a build without the Ask tile */
  cache_off();
  home_ui s = ask_home(S_ON, 0); int64_t t = 1000000;
  run_for(&s, &t, 2000); render(&s, fa, 0);
  box_t sit = box_of(fa, paper_of(0));
  run_for(&s, &t, 100000);                 /* 102 s */
  run_for(&s, &t, 24000);                  /* 126 s: he has lain down */
  unsigned changes = 0, worst = 0, in_sec = 0; int lowest = 0;
  for (int k = 0; k < 3000; k++) {         /* 30 s asleep */
    home_ui b = s; home_sample(&s, t += 10000, false, 0, 0);
    if (!home_visual_equal(&b, &s)) { changes++; in_sec++; }
    if (k % 100 == 99) { if (in_sec > worst) worst = in_sec; in_sec = 0; }
  }
  render(&s, fa, 0); box_t sleep = box_of(fa, paper_of(0)); lowest = sleep.y1;
  printf("nap: %u pictures in 30 s asleep, at most %u in one second; sitting y %d..%d, asleep y %d..%d\n", changes, worst, sit.y0, sit.y1, sleep.y0, sleep.y1);
  assert(changes >= 10 && changes <= 45 && worst <= 2);
  assert(sleep.y0 >= sit.y0 + 25 && lowest <= HI_PILL_TOP);   /* his head is down: lying, not sitting */
  /* a touch (held, so not a tap) wakes him */
  for (int k = 0; k < 60; k++) home_sample(&s, t += 10000, true, 184, 230);
  for (int k = 0; k < 3; k++) home_sample(&s, t += 10000, false, 0, 0);
  run_for(&s, &t, 300);
  render(&s, fb, 0); box_t up = box_of(fb, paper_of(0));
  assert(up.y0 <= sit.y0 + 8);
  /* and he is awake for 2 more minutes: a minute later he is still up */
  run_for(&s, &t, 60000); render(&s, fb, 0); up = box_of(fb, paper_of(0));
  assert(up.y0 <= sit.y0 + 8);
  puts("Ask tile: asleep after 2 minutes, a picture a second at most, a touch wakes him");
}

/* Every pixel of every picture of a minute awake and of the nap stays in his band, inside the page and above the pill. */
static void inside_the_band(void) {
  if (ask_tile() < 0) return;   /* a build without the Ask tile */
  cache_off();
  int y0, y1; home_icon_band(TILE_ICON_BOTS, &y0, &y1);
  assert(y1 <= HI_PILL_TOP);
  for (int dark = 0; dark < 2; dark++)
    for (int asleep = 0; asleep < 2; asleep++) {
      home_ui s = ask_home(S_ON, dark); int64_t t = 1000000;
      if (asleep) { s.input.stamp_us = t + 125000000; }
      else run_for(&s, &t, 100);
      const uint16_t paper = paper_of(dark);
      unsigned pictures = 0, out = 0; unsigned last = ask_step(&s) + 1;
      for (int k = 0; k < (asleep ? 3000 : 6500); k++) {
        if (asleep) { s.input.stamp_us += 10000; s.input.scene.time += .01f; } else home_sample(&s, t += 10000, false, 0, 0);
        if (ask_step(&s) == last) continue;
        last = ask_step(&s); pictures++;
        render(&s, fa, 0);
        for (int y = 0; y < 448; y++) for (int x = 0; x < 368; x++)
          if (fa[y * 368 + x] != paper && (y < y0 || y >= y1 || x < 20 || x >= 348)) out++;
      }
      assert(pictures > 20 && !out);
    }
  puts("Ask tile: every picture of a minute awake and of his nap is inside his band, clear of the pill, Light and Dark");
}

/* His step is a uint16: one picture for every step value, so that a wrap is no jump (the step after the last value is the
 * one the clock would give anyway); the same moment a whole step round later is the same picture. */
static void step_wrap(void) {
  if (ask_tile() < 0) return;   /* a build without the Ask tile */
  cache_off();
  const float round_s = 3276.8f;          /* what a 15-bit step counts, at his ten pictures a second */
  home_ui s = ask_home(S_ON, 0);
  unsigned differ = 0;
  for (int k = 0; k < 3400; k++) {
    float at = k * .1f + .05f;
    s.input.scene.time = at; render(&s, fa, 0);
    s.input.scene.time = at + round_s; render(&s, fb, 0);
    differ += memcmp(fa, fb, HI_PILL_TOP * 368 * sizeof *fa) != 0;
    s.input.scene.time = at + 2 * round_s; render(&s, fb, 0);
    differ += memcmp(fa, fb, HI_PILL_TOP * 368 * sizeof *fa) != 0;
  }
  assert(!differ);
  for (int k = 0; k < 40; k++) {          /* asleep: the same, a breathing round (20 s) apart */
    s.input.scene.time = 5.f; s.input.stamp_us = (int64_t)((125.5 + k) * 1e6); render(&s, fa, 0);
    s.input.stamp_us = (int64_t)((125.5 + k + 20) * 1e6); render(&s, fb, 0);
    if (k >= 5) assert(!memcmp(fa, fb, HI_PILL_TOP * 368 * sizeof *fa));
  }
  puts("Ask tile: his pictures repeat exactly when the 16-bit step wraps, awake and asleep");
}

/* Everything goes by the clock: the same moments give the same step whether Home is sampled 100, 14 or 4 times a second. */
static void by_the_clock(void) {
  if (ask_tile() < 0) return;   /* a build without the Ask tile */
  home_ui fast = ask_home(S_ON, 0), slow = fast, crawl = fast;
  int64_t tf = 995000, ts = 995000, tc = 995000;     /* the first sample is 1.005 s in: no sample ever sits on a tick's edge */
  static unsigned hist[6100];
  for (int k = 0; k < 6000; k++) { home_sample(&fast, tf += 10000, false, 0, 0); hist[k] = ask_step(&fast); }
  int bad = 0, seen = 0;
  for (int k = 0; k < 850; k++) { home_sample(&slow, ts += 70000, false, 0, 0); int at = (int)((ts - 995000) / 10000) - 1; if (at < 6000) { seen++; bad += hist[at] != ask_step(&slow); } }
  for (int k = 0; k < 240; k++) { home_sample(&crawl, tc += 250000, false, 0, 0); int at = (int)((tc - 995000) / 10000) - 1; if (at < 6000) { seen++; bad += hist[at] != ask_step(&crawl); } }
  assert(seen > 1000 && bad == 0);
  puts("Ask tile: the step follows the clock, not the sampling rate (100 / 14 / 4 samples a second agree)");
}

/* His schedule (home_icons.h hi_life_*): his gentle own things only (tail, yawn, stretch, scratch: never the pee or the
 * roll-over), four different in any minute, one 6 to 12 s after the last ended; between them breath and blinks; the step
 * is exactly the tick a picture began at. */
static void life_schedule(void) {
  const int64_t hour = 36000;
  int distinct_min = 9, seen_rt[BOT_RT_N] = {0};
  int64_t trick_ticks = 0, rest_changes = 0, trick_changes = 0;
  unsigned up = 0, down = 0, blinks = 0, last_key = 99999;
  for (int64_t n = 0; n < hour; n++) {
    int rt, since, f = hi_life_where(n, &rt, &since);
    assert(rt == BOT_RT_TAIL || rt == BOT_RT_YAWN || rt == BOT_RT_STRETCH || rt == BOT_RT_SCRATCH);
    unsigned key = hi_life_key(n);
    if (f) { seen_rt[rt]++; trick_ticks++; trick_changes += key != last_key; }
    else { rest_changes += key != last_key; up += (key & 1) != 0; down += (key & 1) == 0; blinks += (key & 2) != 0; }
    last_key = key;
    assert(f <= bot_routine_len[rt] * HI_LIFE_HZ + .5f);
    /* the step of the clock at this very tick is where its picture began: same key all the way back to it */
    uint16_t st = hi_life_step((float)n * .1f + .05f, 0);
    int64_t at = n - ((int64_t)((n & 0x7fff) - st) & 0x7fff);
    assert(at <= n && n - at < 64 && hi_life_key(at) == key && (at == 0 || hi_life_key(at - 1) != key));
  }
  assert(!seen_rt[BOT_RT_PEE] && !seen_rt[BOT_RT_ROLL_OVER] && seen_rt[BOT_RT_TAIL] && seen_rt[BOT_RT_YAWN] && seen_rt[BOT_RT_STRETCH] && seen_rt[BOT_RT_SCRATCH]);
  /* every window of 60 s holds at least four different tricks; the gap from the end of one to the start of the next is 6..12 s */
  int64_t end = -1; double gmin = 99, gmax = 0;
  for (int64_t w = 0; w + 600 < hour; w += 7) {
    int mask = 0;
    for (int64_t n = w; n < w + 600; n++) { int rt, since; if (hi_life_where(n, &rt, &since) == 1) mask |= 1 << rt; }
    int d = __builtin_popcount(mask); if (d < distinct_min) distinct_min = d;
  }
  for (int64_t n = 0; n < hour; n++) {
    int rt, since, f = hi_life_where(n, &rt, &since), nf = hi_life_where(n + 1, &rt, &since);
    if (f && !nf) end = n + 1;
    if (!f && nf == 1 && end >= 0) { double g = (double)(n + 1 - end) * .1; if (g < gmin) gmin = g; if (g > gmax) gmax = g; }
  }
  printf("life: in a minute awake %.0f pictures (%.0f at rest, %.0f in tricks), %u breath-in and %u breath-out ticks, %u blink ticks per hour; fewest different tricks in any 60 s: %d; gap between tricks %.1f..%.1f s\n",
         (rest_changes + trick_changes) / 60.0, rest_changes / 60.0, trick_changes / 60.0, up, down, blinks, distinct_min, gmin, gmax);
  assert(up > 1000 && down > 1000 && blinks > 500);
  assert(distinct_min >= 4 && gmin >= 6.0 && gmax <= 12.0);
  assert(trick_ticks * 100 / hour >= 15 && trick_ticks * 100 / hour <= 35);   /* he plays a fifth of the time */
  /* asleep: one picture a second, a loop of 20 s after lying down */
  unsigned s0 = hi_life_step(0, 120.5f), s1 = hi_life_step(0, 121.5f);
  assert((s0 & HI_LIFE_ASLEEP) && s1 != s0 && !(hi_life_step(1.f, 119.9f) & HI_LIFE_ASLEEP));
  for (int m = 4; m < 100; m++) assert(hi_life_step(0, 120.5f + m) == hi_life_step(0, 120.5f + m + 20));
  puts("life: only his gentle own tricks, four different in any minute, 6 to 12 s apart; breath and blinks between; the step is where his picture began");
}

static void rest_no_repaint(void) {
  for (int tile = 0; tile < HOME_TILES; tile++) {
    home_ui s; setup(&s, S_ON); s.tile = tile;
    int64_t t = 1000000;
    for (int k = 0; k < 20; k++) home_sample(&s, t += 10000, false, 0, 0);
    assert(!home_motion_moving(&s) && !s.drag_offset && !s.home_slide_from);
    for (int k = 0; k < 400; k++) {      /* 4 s at rest: every frame the same picture */
      home_ui b = s; home_sample(&s, t += 10000, false, 0, 0);
      assert(!home_motion_moving(&s));
      /* Kotaro lives on the Ask tile: Home rests exactly while his step does (alive_and_resting); every other tile never moves */
      assert(home_visual_equal(&b, &s) == (home_tiles[tile].icon != TILE_ICON_BOTS || ask_step(&b) == ask_step(&s)));
    }
    /* a resting finger (the old press) asks for nothing either */
    for (int k = 0; k < 30; k++) { home_ui b = s; home_sample(&s, t += 10000, true, 184, 220); if (k > 2) assert(home_visual_equal(&b, &s)); }
    home_sample(&s, t += 10000, false, 0, 0); for (int k = 0; k < 60; k++) home_sample(&s, t += 10000, false, 0, 0);
    s.page = HOME; s.tile = tile;
    /* a swipe moves, and once settled it is at rest again */
    home_sample(&s, t += 10000, true, 300, 220); home_sample(&s, t += 10000, true, 280, 220); home_sample(&s, t += 10000, true, 250, 220);
    home_ui b = s; home_sample(&s, t += 10000, true, 200, 220); assert(!home_visual_equal(&b, &s));
    for (int k = 0; k < 60; k++) home_sample(&s, t += 10000, false, 0, 0);
    b = s; home_sample(&s, t += 10000, false, 0, 0);
    assert(!s.drag_offset && !s.home_slide_from && home_visual_equal(&b, &s));
  }
  puts("rest: a resting Home asks for no repaint over 4 s (the Ask tile only when his step changes), nor under a resting finger; a swipe repaints, and rests again");
}

int main(void) {
  own_store = malloc(home_icons_store_px() * sizeof *own_store);
  assert(own_store);
  shirt_in_every_state();
  alive_and_resting();
  cache_rules();
  frozen_under_a_finger();
  nap();
  inside_the_band();
  step_wrap();
  by_the_clock();
  life_schedule();
  sparkles_is_its_page();
  rest_no_repaint();
  side_by_side();
  same_pixels();
  cache_off();
  free(own_store);
  puts("home_icons: cached == direct pixels, pages side by side, cache rules, Sparkles = its page, no repaint at rest: PASS");
  return 0;
}
