/* Sparkles style Deep (sparkles_deep.h), HOST SIMULATION ONLY: one bubble per open Hermes session, and
 * nothing else that could be counted as one: what a finger stirs up stays smaller and is gone in seconds. */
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

/* ---- the finger, through the real touch sampler ---- */
static home_ui f;
static void finger(int ms, bool down, int x, int y) {   /* polled every 10 ms, drawn every 60 ms, as on the board */
  for (int k = 0; k < ms; k += 10) { direct_sample(&f.input, f.input.stamp_us + 10000, down, down ? (unsigned)x : 0, down ? (unsigned)y : 0); }
  f.live_now_us = f.live.received_us = f.input.stamp_us;
  assert(home_render(&f, px, SPARKLES_PIXELS));
}
static void fresh(void) { memset(&f, 0, sizeof f); f.page = SPARKLES; home_sparkle_entry(&f); f.input.stamp_us = 1000000; f.live.valid = true; finger(500, false, 0, 0); }
static void box(int *x0, int *y0, int *x1, int *y1) {
  *x0 = SP_MW; *y0 = SP_MH; *x1 = *y1 = -1;
  for (int y = 0; y < SP_MH; y++) for (int x = 0; x < SP_MW; x++) if (sp_mask[y * SP_MW + x] > 24) {
    if (x < *x0) *x0 = x;
    if (x > *x1) *x1 = x;
    if (y < *y0) *y0 = y;
    if (y > *y1) *y1 = y; }
}
static void fizz(void) {
  /* A quick tap that starts and ends between two frames still makes bubbles: around the finger first, then rising. */
  fresh(); assert(mask_sum() == 0);
  finger(30, true, 184, 300); finger(90, false, 0, 0);
  int x0, y0, x1, y1; box(&x0, &y0, &x1, &y1); assert(x1 > x0 && y1 > y0);
  assert(x0 * 2 > 184 - 80 && x1 * 2 < 184 + 80 && y0 * 2 > 300 - 80 && y1 * 2 < 300 + 60);
  unsigned long early = mask_sum(); finger(300, false, 0, 0); unsigned long later = mask_sum(); assert(later > early);  /* they come loose one after another */
  finger(800, false, 0, 0); { int a0, b0, a1, b1; box(&a0, &b0, &a1, &b1); assert(a1 > a0 && b0 < y0 - 10); }
  finger(1600, false, 0, 0); assert(mask_sum() == 0);                                            /* and nothing stays */
  /* The same moment is the same picture, however it was reached; a hold streams more than a tap. */
  fresh(); finger(30, true, 100, 260); home_ui a = f; finger(600, false, 0, 0); static uint8_t keep[SP_MASK_PIXELS]; memcpy(keep, sp_mask, sizeof keep); unsigned long tap = mask_sum();
  f = a; for (int k = 0; k < 10; k++) finger(60, false, 0, 0); assert(!memcmp(keep, sp_mask, sizeof keep));
  fresh(); for (int k = 0; k < 12; k++) finger(60, true, 100, 260); assert(mask_sum() > tap);
  /* A long drag never re-bursts its oldest point: from frame to frame at most a few bubbles come or go. */
  fresh(); int most = 0, before = 0;
  for (int k = 0; k < 90; k++) {
    int x = 184 + (int)(100 * cosf(k * .2f)), y = 240 + (int)(100 * sinf(k * .2f)); finger(20, true, x, y);
    sparkles_state *c = &f.input.scene; int n = 0; float now = c->time;
    memset(sp_mask, 0, SP_MASK_PIXELS); n = sp_deep_fizz(c, now); assert(n <= SP_DEEP_FIZZ_MAX);
    if (k > 45 && abs(n - before) > most) most = abs(n - before);
    before = n;
  }
  printf("drag: %d bubbles, at most %d come or go per frame\n", before, most); assert(before > 20 && most <= 6);
  /* A stroke longer than the ring: the oldest point left in it is not a new touch, so it brings one bubble, not a burst. */
  { sparkles_state c = {0}; c.trail_count = SP_TRAIL_MAX; c.trail_next = 5;
    for (int i = 0; i < SP_TRAIL_MAX; i++) c.trail[(5 + i) % SP_TRAIL_MAX] = (sp_trail_particle){100 + i, 300, 10 + i * .016f};
    float now = 10 + SP_TRAIL_MAX * .016f; int n = sp_deep_fizz(&c, now); assert(n > 40 && n <= SP_TRAIL_MAX);
    c.trail_count = 1; assert(sp_deep_fizz(&c, c.trail[4].born + .6f) == 18); }           /* a touch with nothing before it does burst */
  /* A tap is seen at once: a quarter of a second on, large bubbles of other shapes than a circle are at the finger. */
  fresh(); finger(30, true, 184, 300); finger(230, false, 0, 0); { printf("tap light %lu\n", (unsigned long)mask_sum()); assert(mask_sum() > 12000); }
  /* Sizes: the cloud is smaller than any session, the few large ones smaller than a working one. */
  for (uint32_t k = 1; k < 4000; k++) assert(sp_deep_radius(sp_hash(k), 0, 1) > SP_DEEP_FIZZ_R && sp_deep_radius(sp_hash(k), 1, 1) > SP_DEEP_FIZZ_BIG);
  puts("fizz: a tap, a hold and a drag stir bubbles that rise and are gone; same moment, same picture");
}
/* Five kinds of outline, each sampled over time: never round-only, never torn, always inside its own reach. */
static void shapes(void) {
  int seen[SP_DEEP_KINDS] = {0}; uint8_t full[SP_DEEP_RING_STEPS]; memset(full, 255, sizeof full);
  for (uint32_t i = 1; i < 260; i++) {
    uint32_t k = sp_hash(i); int kind = sp_deep_kind(k); seen[kind]++;
    float lo = 9, hi = 0;
    for (int q = 0; q < 12; q++) {
      sp_deep_shape h = sp_deep_shape_of(k, q * .7f, 9, 0, q & 1 ? 1 : 0); assert(h.kind == kind && h.ext > 1 && h.ext < 1.95f);
      float reach_lo = 9, reach_hi = 0;
      for (int a = 0; a < 48; a++) {
        float c = cosf(a * .1309f), s1 = sinf(a * .1309f), r = 0; int outside = 0;
        for (float t = 0; t <= h.ext + .1f; t += .02f) {
          bool in = sp_deep_shade(&h, full, t * c, t * s1, 0, -1, 1e6f) > 0;
          if (in) { r = t; if (kind != SP_DEEP_PAIR) assert(!outside); } else outside = 1;   /* one piece along every ray */
        }
        assert(r > .3f && r < h.ext); reach_lo = fminf(reach_lo, r); reach_hi = fmaxf(reach_hi, r);
      }
      float ratio = reach_hi / reach_lo; lo = fminf(lo, ratio); hi = fmaxf(hi, ratio);
    }
    if (kind == SP_DEEP_OVAL) assert(lo > 1.15f);
    if (kind == SP_DEEP_CAP) {                          /* a dome: taller above its middle than below, and wide */
      sp_deep_shape h = sp_deep_shape_of(k, 3, 9, 0, 0); float up = 0, down = 0, side = 0;
      for (float t = 0; t < h.ext; t += .01f) {
        if (sp_deep_shade(&h, full, 0, -t, 0, -1, 1e6f) > 0) up = t;
        if (sp_deep_shade(&h, full, 0, t, 0, -1, 1e6f) > 0) down = t;
        if (sp_deep_shade(&h, full, t, 0, 0, -1, 1e6f) > 0) side = t; }
      assert(up > down * 1.05f && side > down * 1.15f);
    }
    if (kind == SP_DEEP_LUMP) assert(lo > 1.1f);
    if (kind == SP_DEEP_PAIR) assert(lo > 1.3f);
    assert(hi > 1.05f);                                 /* everything wobbles */
    sp_deep_shape tiny = sp_deep_shape_of(k, 1, 1.6f, 0, 0); assert(tiny.kind != SP_DEEP_PAIR && fabsf(tiny.a3x) + fabsf(tiny.a3y) < .05f);
  }
  /* The widest moment of every bubble, pushed by a finger: its soft edge still closes on all sides. */
  float widest = 0;
  for (uint32_t i = 1; i < 260; i++) {
    uint32_t k = sp_hash(i); sp_deep_shape top = {0};
    for (int q = 0; q < 400; q++) { sp_deep_shape h = sp_deep_shape_of(k, q * .11f, 9, 0, 1); if (h.ext > top.ext) top = h; }
    widest = fmaxf(widest, top.ext);
    sp_deep_shape far = top; far.ext += .05f;            /* look past the reach, which would cut an open one off */
    for (int a = 0; a < 180; a++) { float c = cosf(a * .0349f), s1 = sinf(a * .0349f);
      assert(sp_deep_shade(&far, full, top.ext * c, top.ext * s1, 0, -1, 1e6f) <= 0); }
  }
  printf("widest reach %.3f of a radius\n", widest);
  for (int q = 0; q < SP_DEEP_KINDS; q++) assert(seen[q] > 20);
  printf("shapes: %d ovals, %d domes, %d lumps, %d pairs, %d beads\n", seen[0], seen[1], seen[2], seen[3], seen[4]);
}

int main(void) {
  shapes();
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
  fizz();
  /* Crossfades to and from the other styles draw. */
  for (int k = 0; k < SP_STYLES + 1; k++) { home_sparkle_style(&s, 1); run(.8f); }
  puts("sparkle_deep: one bubble per open session, new ones enter, closed ones pop, idle ones hover, no session = empty water: PASS");
  return 0;
}
