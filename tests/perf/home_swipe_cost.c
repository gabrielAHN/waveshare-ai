/* Host timing of the Home tiles: the cost of painting each tile's cached picture, and of one swipe frame with the
 * cache warm and without it (the fallback), ms. A HOST number (this machine's CPU, clang), not the board's: compare
 * runs of the same file against two trees (it builds against the glass-icon tree and the whole-page tree).
 *   cc -O2 -I<firmware/main> -I<plugins/hermes/firmware> -I<plugins/home_assistant/firmware> tests/perf/home_swipe_cost.c \
 *      <firmware/components/qrcodegen/qrcodegen.c> -lm -o home_swipe_cost && ./home_swipe_cost */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include "home_render.h"

static uint16_t frame[SPARKLES_PIXELS], spare[SPARKLES_PIXELS];
static double now_ms(void) { struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return t.tv_sec * 1e3 + t.tv_nsec * 1e-6; }
static void setup(home_ui *s) {
  memset(s, 0, sizeof *s);
  s->connected = s->saved = true;
  s->pair.state = PAIR_ENROLLED_UNPAIRED; s->pair.live_http = 200; s->pair.live_ok = true;
  s->phone.st.valid = true; s->phone.st.state = PH_AUTHORIZED; s->phone.st.flags = PHONE_FLAG_REQUIRED;
#if WAVESHARE_AI_PROVIDER_HOME_ASSISTANT
  s->phone_ha.st = s->phone.st;
#endif
  s->page = HOME;
}
#ifdef HI_PILL_TOP
#define STORE_PX home_icons_store_px()
#define LABEL "whole pages"
#else
#define STORE_PX ((size_t)HOME_TILES * HI_PX)
#define LABEL "glass icons"
#endif
static void swipe(home_ui *s, const char *what) {
  double lo = 1e9, hi = 0, sum = 0; int n = 0;
  for (int rep = 0; rep < 10; rep++)
    for (int d = -360; d <= 360; d += 24) {   /* both directions, 31 steps */
      s->drag_offset = d;
      double t0 = now_ms(); home_render(s, frame, SPARKLES_PIXELS); double dt = now_ms() - t0;
      if (dt < lo) lo = dt;
      if (dt > hi) hi = dt;
      sum += dt; n++;
    }
  s->drag_offset = 0;
  printf("%-12s %s: swipe frame, %-9s min %.3f  mean %.3f  max %.3f ms (%d frames)\n", LABEL, s->theme_mode ? "Dark " : "Light", what, lo, sum / n, hi, n);
}
int main(void) {
  uint16_t *store = malloc(STORE_PX * sizeof *store);
  printf("%-12s store %zu bytes\n", LABEL, STORE_PX * sizeof *store);
  for (int theme = 0; theme < 2; theme++) {
    home_ui s; setup(&s); s.tile = 1; s.theme_mode = (uint8_t)theme;
    double best[HOME_TILES]; for (int i = 0; i < HOME_TILES; i++) best[i] = 1e9;
    for (int rep = 0; rep < 5; rep++) {         /* every tile's picture painted from nothing, best of 5 */
      home_icons_set_storage(store); s.drag_offset = 0;
      for (int k = 0; k < HOME_TILES; k++) { double t0 = now_ms(); int i = home_icons_still(&s, spare); double dt = now_ms() - t0; if (i >= 0 && dt < best[i]) best[i] = dt; }
      if (home_icons_still(&s, spare) >= 0) { home_render(&s, frame, SPARKLES_PIXELS); while (home_icons_still(&s, spare) >= 0) {} }
    }
    for (int i = 0; i < HOME_TILES; i++) printf("%-12s %s: paint tile %d (%s)  %.3f ms\n", LABEL, theme ? "Dark " : "Light", i, home_tiles[i].name, best[i]);
    home_render(&s, frame, SPARKLES_PIXELS); while (home_icons_still(&s, spare) >= 0) {}
    swipe(&s, "cached");
    home_icons_set_storage(NULL); swipe(&s, "direct"); home_icons_set_storage(store);
  }
  free(store);
  return 0;
}
