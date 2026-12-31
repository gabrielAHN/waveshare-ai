/* Soft shapes (soft_shapes.h) at and past every edge of the screen. The Ask page runs its chat and Kotaro off one side and
 * in from the other, so each shape is drawn at every place on its way: what is still on the screen looks exactly as it
 * does in the middle, and nothing of it comes back on the other side or lands outside the frame. */
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "home_render.h"

enum { BOX, BOX_SOFT, BOX_CLEAR, BOX_HOLE, DISC, DISC_SOFT, UNION, UNION_STRIPES, UNION_CLEAR, RING, UNION2, UNION2_STRIPES, CAPSULE, ARC, TRI, SPARK, KINDS };
static const char *const name[KINDS] = {"box", "soft box", "clear box", "box with a hole", "disc", "soft disc", "union", "striped union", "clear union", "ring", "outlined union",
                                        "outlined striped union", "capsule", "arc", "triangle", "spark"};
#define REACH 62   /* no shape below reaches further than this from its middle */
static void draw(uint16_t *p, int kind, float cx, float cy) {
  const uint16_t c = sp_pack_lcd(250, 120, 40), line = sp_pack_lcd(20, 30, 60);
  const ss_shape body[4] = {{cx, cy, 26, 18, 9}, {cx - 24, cy - 12, 12, 12, 12}, {cx + 26, cy + 9, 15, 7, 7}, {cx + 4, cy + 24, 9, 9, 9}};
  const ss_stripes st = {cy - 20, 6, line};
  const ss_hole hole = {cx - 14, cy - 10, cx + 20, cy + 8, 6};
  switch (kind) {
    case BOX: ss_rrect(p, cx - 40, cy - 16, cx + 40, cy + 16, 16, c, 255, 1); break;
    case BOX_SOFT: ss_rrect(p, cx - 30, cy - 22, cx + 30, cy + 22, 12, c, 200, 14); break;
    case BOX_CLEAR: ss_rrect(p, cx - 36, cy - 9, cx + 36, cy + 9, 4, c, 90, 1); break;
    case BOX_HOLE: ss_rrect_hole(p, cx - 30, cy - 24, cx + 30, cy + 24, 14, c, 255, 6, &hole); break;
    case DISC: ss_disc(p, cx, cy, 10, c, 255, 1); break;
    case DISC_SOFT: ss_disc(p, cx, cy, 30, c, 160, 24); break;
    case UNION: ss_union(p, body, 4, 2, c, 255, NULL); break;
    case UNION_STRIPES: ss_union(p, body, 4, 0, c, 255, &st); break;
    case UNION_CLEAR: ss_union(p, body, 4, 4, c, 120, NULL); break;
    case RING: ss_union_ring(p, body, 4, 5, 1, c, 255); break;
    case UNION2: ss_union2(p, body, 4, 3, line, c, NULL); break;
    case UNION2_STRIPES: ss_union2(p, body, 4, 3, line, c, &st); break;
    case CAPSULE: ss_capsule(p, cx - 26, cy - 14, cx + 22, cy + 18, 5, c, 255, 1); break;
    case ARC: ss_arc(p, cx, cy, 24, 5, .6f, -.8f, 1.9f, c, 255); break;
    case TRI: ss_tri(p, cx - 30, cy + 14, cx + 6, cy - 26, cx + 32, cy + 20, c, 255); break;
    case SPARK: ss_spark(p, cx, cy, 26, .4f, c, 255); break;
  }
}
/* The same colour, but for one step of the blend (sp_blend565 has 32): the edge of a shape may round the other way. */
static bool same(uint16_t a, uint16_t b) {
  return abs((a >> 11) - (b >> 11)) <= 1 && abs(((a >> 5) & 63) - ((b >> 5) & 63)) <= 2 && abs((a & 31) - (b & 31)) <= 1;
}

int main(void) {
  const size_t frame = (size_t)SS_W * SS_H * sizeof(uint16_t);
  uint16_t *whole = malloc(frame), *p = malloc(frame);   /* exactly a frame: a write past it is an error */
  assert(whole && p);
  const uint16_t paper = sp_pack_lcd(246, 242, 236);
  const int mx = 184, my = 224;
  long places = 0;
  for (int kind = 0; kind < KINDS; kind++) {
    for (int i = 0; i < SS_W * SS_H; i++) whole[i] = paper;
    draw(whole, kind, mx + .37f, my + .43f);
    int drawn = 0;
    for (int y = 0; y < SS_H; y++) for (int x = 0; x < SS_W; x++) if (whole[y * SS_W + x] != paper) { drawn++; assert(abs(x - mx) <= REACH && abs(y - my) <= REACH); }
    assert(drawn > 150);
    for (int way = 0; way < 2; way++) {
      const int lo = way ? -my - REACH - 90 : -mx - REACH - 90, hi = way ? SS_H - my + REACH + 90 : SS_W - mx + REACH + 90;
      for (int d = lo; d <= hi; d++) {
        const int dx = way ? 0 : d, dy = way ? d : 0;
        for (int i = 0; i < SS_W * SS_H; i++) p[i] = paper;
        draw(p, kind, mx + dx + .37f, my + dy + .43f);
        for (int y = 0; y < SS_H; y++)
          for (int x = 0; x < SS_W; x++) {
            const int wx = x - dx, wy = y - dy;
            const uint16_t want = wx >= 0 && wx < SS_W && wy >= 0 && wy < SS_H ? whole[wy * SS_W + wx] : paper;
            if (!same(p[y * SS_W + x], want)) {
              fprintf(stderr, "%s moved by %d,%d: pixel %d,%d is %04x, in the middle %04x (paper %04x)\n", name[kind], dx, dy, x, y, p[y * SS_W + x], want, paper);
              assert(!"a shape changes on its way over the edge");
            }
          }
        places++;
      }
    }
  }
  free(whole); free(p);
  printf("soft shapes: %d kinds at %ld places on their way over the four edges, each as in the middle, nothing on the other side: PASS\n", KINDS, places);
  return 0;
}
