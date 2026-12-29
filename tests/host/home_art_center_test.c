/* Home tiles are their service and nothing else: for every tile but Sparkles (the page itself, edge to edge), in Light
 * and Dark, ready, loading and closed, every accent, the page is one paper that runs right up to the graphic (no frame,
 * no card, no shadow box: the outer pixels are exactly the paper), the graphic is at least 250 px on its longer side,
 * optically centred on x and between the top and the pill, and it ends above the pill, whose band holds only the pill. */
#include <assert.h>
#include <stdio.h>
#include "home_render.h"
static uint16_t p[SPARKLES_PIXELS];
enum {S_ON, S_LOADING, S_OFF, S_MODES};
static void setup(home_ui *s, int mode) {
  memset(s, 0, sizeof *s);
  s->connected = s->saved = true;
  s->pair.state = PAIR_ENROLLED_UNPAIRED; s->pair.live_http = 200; s->pair.live_ok = true;
  s->phone.st.valid = true; s->phone.st.state = mode == S_OFF ? PH_NONE : PH_AUTHORIZED; s->phone.st.flags = PHONE_FLAG_REQUIRED;
#if WAVESHARE_AI_PROVIDER_HOME_ASSISTANT
  s->phone_ha.st = s->phone.st;
#endif
  if (mode == S_LOADING) { s->connected = false; s->pair.live_http = 0; s->pair.live_ok = false; s->input.scene.time = 1.7f; }   /* joining Wi-Fi */
  s->page = HOME;
}
int main(void) {
  int checked = 0, minside = 999;
  for (int mode = 0; mode < S_MODES; mode++)
    for (int dark = 0; dark < 2; dark++)
      for (int a = 0; a < THEME_ACCENTS; a++)
        for (int tile = 0; tile < HOME_TILES; tile++) {
          if (home_tiles[tile].icon == TILE_ICON_SPARKLES) continue;
          home_ui s; setup(&s, mode); s.tile = tile; s.theme_mode = (uint8_t)dark; s.accent = (uint8_t)a;
          assert(home_render(&s, p, SPARKLES_PIXELS));
          const uint16_t paper = theme_565(theme_tile_paper(dark));
          tile_status st = home_tile_status(&s, tile);
          bool pill = st.state != TILE_ON && st.label[0];
          /* the frame: the outermost 20 px all round (but the pill's rows) are exactly the paper */
          for (int y = 0; y < 448; y++)
            for (int x = 0; x < 368; x++) {
              bool edge = x < 20 || x >= 348 || y < 20 || y >= 448 - 20;
              if (edge && !(y >= HOME_PILL_Y && y < HOME_PILL_Y + 30) && p[y * 368 + x] != paper) { printf("tile %d mode %d dark %d: (%d,%d) %04x paper %04x\n", tile, mode, dark, x, y, p[y * 368 + x], paper); assert(0); }
            }
          /* the graphic: everything not paper above the pill */
          int x0 = 368, x1 = -1, y0 = 448, y1 = -1; double m = 0, mx = 0;
          for (int y = 0; y < HI_PILL_TOP; y++)
            for (int x = 0; x < 368; x++) {
              uint16_t v = p[y * 368 + x];
              if (v == paper) continue;
              int d = abs((v >> 11) - (paper >> 11)) + abs(((v >> 5) & 63) - ((paper >> 5) & 63)) / 2 + abs((v & 31) - (paper & 31));
              if (x < x0) x0 = x;
              if (x > x1) x1 = x;
              if (y < y0) y0 = y;
              if (y > y1) y1 = y;
              m += d; mx += (double)d * x;
            }
          int w = x1 - x0 + 1, h = y1 - y0 + 1, side = w > h ? w : h;
          if (side < minside) minside = side;
          if (side < 250 || abs(x0 + x1 - 367) > 8 || fabs(mx / m - 183.5) > 10 || abs((y0 + y1) / 2 - (int)HI_GY) > 14 || y0 < 24 || y1 >= HI_PILL_TOP - 4) {
            printf("tile %d mode %d dark %d: graphic x %d..%d y %d..%d, weight at x %.1f\n", tile, mode, dark, x0, x1, y0, y1, mx / m);
            assert(0);
          }
          /* the pill's rows and below: nothing of the graphic, only paper and (when not ready) the pill */
          for (int y = HI_PILL_TOP; y < 448; y++)
            for (int x = 0; x < 368; x++)
              if (p[y * 368 + x] != paper) assert(pill && y >= HOME_PILL_Y && y < HOME_PILL_Y + 30 && x >= 24 && x < 344);
          checked++;
        }
  printf("home tiles: %d frames (Light/Dark x ready/loading/closed x accents): paper up to the graphic, graphic >= %d px, centred, clear of the pill\n", checked, minside);
  return 0;
}
