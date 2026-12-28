/* Host timing of the Home carousel's drawing: one frame per swipe step, ms per frame.
 * A HOST number (this machine's CPU, clang), not the board's: compare runs of the same file against two trees.
 *   cc -O2 -I<firmware/main> -I<plugins/hermes/firmware> -I<plugins/home_assistant/firmware> tests/perf/home_swipe_cost.c \
 *      <firmware/components/qrcodegen/qrcodegen.c> -lm -o home_swipe_cost && ./home_swipe_cost
 * Builds against the tree before home_icons.h (no cache: every frame draws everything) and after it (cache on,
 * and, with -DSWIPE_COST_DIRECT, the cache off = the fallback). Prints min / mean / max over the swipe frames. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include "home_render.h"

static uint16_t frame[SPARKLES_PIXELS];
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
int main(void) {
#if defined(HI_BOX) && defined(SWIPE_COST_DIRECT)
  home_icons_set_storage(NULL);
#endif
  const char *label =
#ifdef HI_BOX
#ifdef SWIPE_COST_DIRECT
    "new, no cache (fallback)";
#else
    "new, icon cache";
#endif
#else
    "old";
#endif
  for (int theme = 0; theme < 2; theme++) {
    home_ui s; setup(&s); s.tile = 1; s.theme_mode = (uint8_t)theme;
    for (int k = 0; k < 4; k++) home_render(&s, frame, SPARKLES_PIXELS);   /* warm-up: rest frames fill the cache */
    double lo = 1e9, hi = 0, sum = 0; int n = 0;
    for (int rep = 0; rep < 20; rep++)
      for (int d = -360; d <= 360; d += 24) {   /* both directions, 31 steps */
        s.drag_offset = d;
        double t0 = now_ms(); home_render(&s, frame, SPARKLES_PIXELS); double dt = now_ms() - t0;
        if (dt < lo) lo = dt;
        if (dt > hi) hi = dt;
        sum += dt;
        n++;
      }
#ifdef HI_BOX
    {   /* the one-off cost: a rest frame after an accent change paints the shown tile's icon (and, a frame later, a neighbour's) */
      double lo2 = 1e9, hi2 = 0;
      for (int a = 1; a <= 5; a++) {
        s.drag_offset = 0; s.accent = (uint8_t)(a % THEME_ACCENTS);
        double t0 = now_ms(); home_render(&s, frame, SPARKLES_PIXELS); double dt = now_ms() - t0;
        if (a > 1 && dt < lo2) lo2 = dt;
        if (a > 1 && dt > hi2) hi2 = dt;
        home_render(&s, frame, SPARKLES_PIXELS);
        home_render(&s, frame, SPARKLES_PIXELS);
      }
      printf("%-26s %s: rest frame that rebuilds an icon  %.3f .. %.3f ms\n", label, theme ? "Dark " : "Light", lo2, hi2);
    }
#endif
    printf("%-26s %s: swipe frame draw  min %.3f  mean %.3f  max %.3f ms  (%d frames)\n", label, theme ? "Dark " : "Light", lo, sum / n, hi, n);
  }
  return 0;
}
