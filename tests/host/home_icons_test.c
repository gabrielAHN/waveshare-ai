/* Home tile icons (home_icons.h): the cached icon (one finished box per tile, row copies) and the icon painted
 * straight into the frame (no cache memory) give the same pixels for every tile, state, theme and swipe offset;
 * the cache is rebuilt only when its key changes and a swipe builds nothing once its neighbours are ready;
 * nothing writes outside the frame; the fade is exact at the centre and grows to one page away;
 * and a resting Home asks for no repaint. */
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "home_render.h"

#define N SPARKLES_PIXELS
enum {S_ON, S_LOADING, S_OFF, S_MODES};
static const uint16_t home_icon_background_test = 0xce9a;   /* some other tile's paper, mid-swipe */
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
static uint16_t fc[N], fd[N], fe[N];

static void same_pixels(void) {
  static const int drags[] = {0, -37, -184, -300, 150, 367, -520};
  static const float times[] = {0.f, 1.7f, 3.3f};
  int cases = 0, frames = 0;
  for (int mode = 0; mode < S_MODES; mode++)
    for (int dark = 0; dark < 2; dark++)
      for (int tile = 0; tile < HOME_TILES; tile++)
        for (unsigned di = 0; di < sizeof drags / sizeof *drags; di++) {
          home_ui s; setup(&s, mode);
          s.tile = tile; s.theme_mode = (uint8_t)dark; s.accent = (uint8_t)((tile + mode + di) % THEME_ACCENTS);
          s.input.scene.time = times[(tile + di) % 3];
          s.drag_offset = drags[di];
          int off = (int)(di & 1);
          cache_off(); render(&s, fd, off);                              /* direct */
          cache_on();  render(&s, fc, off);                              /* cold cache: built inside this frame */
          if (!drags[di]) assert(!memcmp(fc, fd, sizeof fc));            /* a moving icon is resampled from its box: only at rest are they the same */
          s.drag_offset = 0; render(&s, fe, 0);                          /* rest frames warm the cache ... */
          still(&s);
          s.drag_offset = drags[di]; render(&s, fd, off);                /* ... and the swipe frame is the same picture */
          assert(!memcmp(fc, fd, sizeof fc));
          cache_off(); s.drag_offset = 0; render(&s, fe, 0);             /* the rest frame itself, both ways */
          cache_on();  render(&s, fc, 0);
          assert(!memcmp(fc, fe, sizeof fc));
          cases++; frames += 6;
        }
  printf("cached == direct at rest, cold == warm in a swipe: %d cases, %d frames (3 tile states x Light/Dark x tiles x 7 offsets, aligned and 2-byte-aligned frames)\n", cases, frames);
}

static void cache_rules(void) {
  home_ui s; setup(&s, S_ON); s.tile = HOME_TILES > 1 ? 1 : 0;
  cache_on();
  unsigned b0 = home_icon_builds;
  render(&s, fc, 0);
  assert(home_icon_builds == b0 + 1);                                    /* a frame paints the shown tile only */
  assert(still(&s) == HOME_TILES - 1 && still(&s) == 0);                 /* the others while the picture is still, once */
  unsigned warm = home_icon_builds;
  render(&s, fc, 0); assert(home_icon_builds == warm);                   /* a repeat builds nothing */
  for (int d = -367; d <= 367; d += 61) { s.drag_offset = d; render(&s, fc, 0); }
  for (int t = 0; t < HOME_TILES; t++) { s.tile = t; for (int d = -367; d <= 367; d += 61) { s.drag_offset = d; render(&s, fc, 0); } }
  s.tile = HOME_TILES > 1 ? 1 : 0;
  assert(home_icon_builds == warm);                                      /* a swipe either way, through every tile, builds nothing */
  { home_ui a = s; a.page = SPARKLES; a.drag_offset = 0; a.accent = (uint8_t)((a.accent + 1) % THEME_ACCENTS); assert(still(&a) == 0); }  /* not on an animated page */
  s.drag_offset = 0; s.accent = (uint8_t)((s.accent + 1) % THEME_ACCENTS);
  render(&s, fc, 0); assert(home_icon_builds > warm);                    /* a new accent rebuilds */
  warm = home_icon_builds; s.theme_mode = THEME_DARK;
  render(&s, fc, 0); assert(home_icon_builds > warm);                    /* so does a new theme */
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
  puts("cache: built once per key, neighbours ahead of a swipe, rebuilt on theme/accent change, none without memory");
}

static void fade_curve(void) {
  assert(home_icon_fade_level(0) == 0 && home_icon_fade_level(368) == HI_FADE_MAX && home_icon_fade_level(-368) == HI_FADE_MAX);
  assert(home_icon_fade_level(600) == HI_FADE_MAX);
  unsigned last = 0;
  for (int x = 0; x <= 368; x++) { unsigned f = home_icon_fade_level(x); assert(f >= last && f <= HI_FADE_MAX); last = f; assert(home_icon_fade_level(-x) == f); }
  for (int x = -400; x <= 400; x++) { int ix = home_icon_x(x); assert(!(ix & 1)); assert(ix == home_icon_x(x) && abs(ix - x * 4 / 5) <= 1); }
  /* mixing with fade 0 / 32 is the identity / the paper */
  for (unsigned v = 0; v < 65536; v += 257) { assert(hi_mix565((uint16_t)v, hi_spread(0xf81f), 0) == v); assert(hi_mix565((uint16_t)v, hi_spread(0xf81f), 32) == 0xf81f); }
  puts("fade: 0 at the centre, monotone to the page edge, symmetric; icon x even (aligned stores)");
}

/* A moving icon: the finished box resampled. At its own size and place that is a copy; anywhere else it stays inside
 * the scaled box, and outside the glass it blends into the paper of the frame without an edge. */
static void moving_icon(void) {
  home_ui s; setup(&s, S_ON); s.tile = 0; s.theme_mode = THEME_LIGHT;
  cache_on(); render(&s, fc, 0); still(&s);
  tile_status st = home_tile_status(&s, 0); home_icon_spec sp = home_icon_spec_of(&s, 0, &st);
  const uint16_t *box = own_store;
  home_icon_pose q = home_icon_pose_at(0, 0);
  assert(q.scale == 1.f && !q.fade && q.cx == HI_X + HI_BOX / 2 && q.cy == HI_Y + HI_BOX / 2);
  home_icon_paper(fd, sp.paper); home_icon_put_scaled(fd, box, sp.paper, sp.paper, &q, false);
  home_icon_paper(fe, sp.paper); home_icon_put(fe, 0, 0, &sp, sp.paper, 0);
  assert(!memcmp(fd, fe, sizeof fd));
  home_icon_paper(fd, sp.paper); home_icon_put_scaled(fd, box, sp.paper, sp.paper, &q, true); assert(!memcmp(fd, fe, sizeof fd));
  float last = 1.f, sunk = q.cy;
  for (int x = 4; x <= 368; x += 4) {                                    /* leaving: smaller, lower, softer, the same both ways */
    home_icon_pose a = home_icon_pose_at(x, 0), b = home_icon_pose_at(-x, 0);
    assert(a.scale == b.scale && a.cy == b.cy && a.fade == b.fade && a.scale <= last && a.cy >= sunk);
    last = a.scale; sunk = a.cy;
  }
  assert(fabsf(last - HI_FAR_SCALE) < 1e-4f && fabsf(sunk - q.cy - HI_FAR_DROP) < 1e-3f);
  uint16_t bg = home_icon_background_test;
  for (int x = -340; x <= 340; x += 20) for (int pop = -1; pop <= 1; pop++) {
    q = home_icon_pose_at(x, pop * .07f);
    home_icon_paper(fd, bg); home_icon_put_scaled(fd, box, sp.paper, bg, &q, x != 0);
    int edge = 0;
    for (int y = 0; y < 448; y++) for (int c = 0; c < 368; c++) {
      float dx = fabsf(c + .5f - q.cx), dy = fabsf(y + .5f - q.cy), half = HI_BOX * .5f * q.scale;
      if (dx > half + 1 || dy > half + 1) { assert(fd[y * 368 + c] == bg); continue; }
      if (dx > half - 2 || dy > half - 2) {                              /* the rim of the box: no visible step to the paper */
        int g = abs((int)((fd[y * 368 + c] >> 5) & 63) - (int)((bg >> 5) & 63));
        if (g > edge) edge = g;
      }
    }
    assert(edge <= 3);
  }
  puts("moving icon: a copy at rest, smaller, lower and softer on its way out, no edge against any paper");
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
    /* a swipe moves, and once settled it is at rest again */
    home_sample(&s, t += 10000, true, 300, 220); home_sample(&s, t += 10000, true, 280, 220); home_sample(&s, t += 10000, true, 250, 220);
    home_ui b = s; home_sample(&s, t += 10000, true, 200, 220); assert(!home_visual_equal(&b, &s));
    for (int k = 0; k < 60; k++) home_sample(&s, t += 10000, false, 0, 0);
    b = s; home_sample(&s, t += 10000, false, 0, 0);
    assert(!s.drag_offset && !s.home_slide_from && home_visual_equal(&b, &s));
  }
  puts("rest: a resting Home (every tile) asks for no repaint over 4 s; a swipe repaints, and rests again");
}

int main(void) {
  own_store = malloc((size_t)HOME_TILES * HI_PX * sizeof *own_store);
  assert(own_store);
  fade_curve();
  cache_rules();
  moving_icon();
  rest_no_repaint();
  same_pixels();
  cache_off();
  free(own_store);
  puts("home_icons: cached == direct pixels, cache rules, fade, no repaint at rest: PASS");
  return 0;
}
