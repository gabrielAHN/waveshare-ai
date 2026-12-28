/* Sparkles style Deep (sparkles_deep.h), HOST SIMULATION ONLY: one bubble per open Hermes session, and
 * nothing else that could be counted as one. */
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "home_render.h"
static uint16_t px[SPARKLES_PIXELS];
static home_ui s;
static float t0 = 10;
static void frame(float dt) {
  t0 += dt;
  s.input.scene.time = t0;
  s.live_now_us = s.live.received_us = (int64_t)(t0 * 1e6f);
  assert(home_render(&s, px, SPARKLES_PIXELS));
}
static void run(float seconds) { for (float t = 0; t < seconds; t += .066f) frame(.066f); }
static void sessions(int working, int idle) {
  memset(&s.live, 0, sizeof s.live);
  s.live.valid = true; s.live.count = (uint16_t)(working + idle); s.live.idle_count = (uint16_t)idle; s.live.level = working ? 2 : 0;
  for (int i = 0; i < working + idle; i++) { s.live.ids[i] = (uint64_t)(i + 1) * 0x1234567ull + 77; s.live.idle[i] = i >= working; }
}
static unsigned open_bubbles(void) { unsigned n = 0; for (unsigned i = 0; i < sp_deep_n; i++) n += sp_deep_b[i].gone < 0; return n; }
static unsigned long mask_sum(void) { unsigned long n = 0; for (int i = 0; i < SP_MASK_PIXELS; i++) n += sp_mask[i]; return n; }
static const sp_deep_bubble *bubble(uint64_t id) {
  for (unsigned i = 0; i < sp_deep_n; i++) if (sp_deep_b[i].key == sp_deep_key(id)) return &sp_deep_b[i];
  return NULL;
}
static int light(int x, int y) { uint16_t p = px[y * SPARKLES_W + x]; p = (uint16_t)(p << 8 | p >> 8); int a = (p >> 5) & 63, q = (px[y * SPARKLES_W + x] >> 5) & 63; return a > q ? a : q; }

int main(void) {
  s.page = SPARKLES; home_sparkle_entry(&s); assert(s.input.scene.style == SP_DEEP);
  /* No session: water and light only, whatever the finger does. */
  sessions(0, 0); run(1); assert(open_bubbles() == 0 && mask_sum() == 0);
  assert(!sp_noise);                    /* Deep never allocates the noise water of Sea and Sunset */
  s.input.scene.strength = 1; run(.5f); assert(sp_deep_n == 0 && mask_sum() == 0); s.input.scene.strength = 0;
  /* The sun is at the top centre, the floor is dark. */
  assert(light(184, 56) > light(184, 430) && light(184, 56) > light(20, 430));
  /* As many bubbles as sessions, for every count the feed can carry. */
  static const int cases[][2] = {{1, 0}, {0, 1}, {3, 2}, {9, 5}, {20, 12}, {LIVE_MAX, 0}, {0, LIVE_MAX}};
  for (unsigned k = 0; k < sizeof cases / sizeof *cases; k++) {
    sessions(cases[k][0], cases[k][1]); run(1.5f);
    unsigned want = (unsigned)(cases[k][0] + cases[k][1]); if (want > SP_DEEP_MAX) want = SP_DEEP_MAX;
    assert(open_bubbles() == want && mask_sum() > 0);
  }
  /* A new session enters from below; a closed one pops and is gone. */
  sessions(2, 0); run(2); sessions(3, 0); frame(.066f);
  const sp_deep_bubble *b = bubble(s.live.ids[2]); assert(b && b->y > SPARKLES_H);
  sessions(2, 0); frame(.066f); b = bubble(3ull * 0x1234567ull + 77); assert(b && b->gone >= 0 && open_bubbles() == 2);
  run(SP_DEEP_POP + .2f); assert(!bubble(3ull * 0x1234567ull + 77) && sp_deep_n == 2);
  /* A working session rises (and comes round again); an idle one hovers and is smaller. */
  sessions(1, 1); run(6);
  { const uint64_t w = s.live.ids[0], i = s.live.ids[1]; float y0 = bubble(w)->y, i0 = bubble(i)->y; int fell = 0;
    for (int k = 0; k < 600; k++) { frame(.066f); float y1 = bubble(w)->y; fell += y1 > y0; y0 = y1; assert(fabsf(bubble(i)->y - i0) < 12); }
    assert(fell >= 1 && fell <= 6);      /* only the wraps back to the bottom go down */
    assert(bubble(w)->work > .95f && bubble(i)->work < .05f);
    for (uint32_t k = 1; k < 200; k++) assert(sp_deep_radius(sp_hash(k), 1, 1) > sp_deep_radius(sp_hash(k), 0, 1) + 8); }
  /* The feed goes quiet: every bubble leaves. The session switch off does the same. */
  sessions(4, 0); run(1); s.live.valid = false; run(1); assert(sp_deep_n == 0);
  sessions(4, 0); run(1); assert(open_bubbles() == 4); s.session_off = true; run(1); assert(sp_deep_n == 0); s.session_off = false;
  /* Kernels refuse short buffers without writing. */
  { uint8_t a[4] = {0}, o[4] = {9, 9, 9, 9}; uint16_t w[4] = {0}; uint32_t out[4] = {7, 7, 7, 7};
    assert(deep_light(w, 4, a, 3, a, 4, a, SP_DEEP_BEAMS, o, 4) == 1 && o[0] == 9);
    assert(deep_row(a, 2, a, 2, a, 4, w, SP_DEEP_PAL, 0, out, 4) == 1 && out[0] == 7);
    assert(deep_row(a, 4, a, 4, a, 3, w, SP_DEEP_PAL, 0, out, 3) == 1 && out[0] == 7); }
  /* Crossfades to and from the other styles draw. */
  for (int k = 0; k < SP_STYLES + 1; k++) { home_sparkle_style(&s, 1); run(.8f); }
  puts("sparkle_deep: one bubble per open session, new ones enter, closed ones pop, idle ones hover, no session = empty water: PASS");
  return 0;
}
