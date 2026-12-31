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

static void rest_no_repaint(void) {
  for (int tile = 0; tile < HOME_TILES; tile++) {
    home_ui s; setup(&s, S_ON); s.tile = tile;
    int64_t t = 1000000;
    for (int k = 0; k < 20; k++) home_sample(&s, t += 10000, false, 0, 0);
    assert(!home_motion_moving(&s) && !s.drag_offset && !s.home_slide_from);
    for (int k = 0; k < 400; k++) {      /* 4 s at rest: every frame the same picture */
      home_ui b = s; home_sample(&s, t += 10000, false, 0, 0);
      assert(home_visual_equal(&b, &s) && !home_motion_moving(&s));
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
  puts("rest: a resting Home (every tile) asks for no repaint over 4 s, nor under a resting finger; a swipe repaints, and rests again");
}

int main(void) {
  own_store = malloc(home_icons_store_px() * sizeof *own_store);
  assert(own_store);
  cache_rules();
  sparkles_is_its_page();
  rest_no_repaint();
  side_by_side();
  same_pixels();
  cache_off();
  free(own_store);
  puts("home_icons: cached == direct pixels, pages side by side, cache rules, Sparkles = its page, no repaint at rest: PASS");
  return 0;
}
