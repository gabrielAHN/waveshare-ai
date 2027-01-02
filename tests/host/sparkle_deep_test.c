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
/* What the bubbles changed in the last Deep frame: its green channel against the same water without them. */
static uint8_t drawn[SPARKLES_PIXELS];
static unsigned long mask_sum(void) {
  static uint16_t bare[SPARKLES_PIXELS]; unsigned long sum = 0; int n = sp_deep_sprite_n;
  sp_deep_sprite_n = 0; sp_deep_compose(bare, SPARKLES_W, 256); sp_deep_sprite_n = n; sp_deep_gather();
  for (int i = 0; i < SPARKLES_PIXELS; i++) { drawn[i] = (uint8_t)abs(((px[i] >> 5) & 63) - ((bare[i] >> 5) & 63)); sum += drawn[i]; }
  return sum;
}
static const sp_deep_bubble *bubble(uint64_t id) {
  for (unsigned i = 0; i < sp_deep_n; i++) if (sp_deep_b[i].key == sp_deep_key(id)) return &sp_deep_b[i];
  return NULL;
}
static void fresh_deep(void) { sp_deep_time = -1; sp_deep_n = 0; }
static int light(int x, int y) { uint16_t p = px[y * SPARKLES_W + x]; p = (uint16_t)(p << 8 | p >> 8); int a = (p >> 5) & 63, q = (px[y * SPARKLES_W + x] >> 5) & 63; return a > q ? a : q; }

/* ---- the finger, through the real touch sampler ---- */
static home_ui f;
static void finger(int ms, bool down, int x, int y) {   /* polled every 10 ms, drawn every 60 ms, as on the board */
  for (int k = 0; k < ms; k += 10) { direct_sample(&f.input, f.input.stamp_us + 10000, down, down ? (unsigned)x : 0, down ? (unsigned)y : 0); }
  f.live_now_us = f.live.received_us = f.input.stamp_us;
  assert(home_render(&f, px, SPARKLES_PIXELS));
}
static void fresh(void) { memset(&f, 0, sizeof f); f.page = SPARKLES; home_sparkle_entry(&f); f.input.stamp_us = 1000000; f.live.valid = true; finger(500, false, 0, 0); }
/* ---- what a finger makes on open water (sparkles_finger.h), through the page as the board draws it; the numbers in
 * sparkle_finger_test.c ---- */
static int owns(void) { return (int)sp_own_n; }
static int holds(void) { return owns() && !sp_own_way.few; }   /* 1: the newest press is on open water, not on a session's */
static int seen_at(float x, float y, float near) { int n = 0; for (unsigned i = 0; i < sp_own_n; i++) n += sp_owns[i].age > .6f && hypotf(sp_owns[i].x - x, sp_owns[i].y - y) < near + sp_owns[i].r; return n; }
static void tap(void) {
  /* A tap that starts and ends between two frames makes 3 to 6 bubbles round the fingertip. Each grows in and rises, and
   * nothing stays. */
  for (int at = 0; at < 12; at++) { fresh(); assert(mask_sum() == 0 && !owns()); const int gx = 40 + at * 26, gy = 420 - at * 25;
    finger(30, true, gx, gy); finger(90, false, 0, 0); for (int k = 0; k < 5; k++) finger(60, false, 0, 0);
    assert(owns() >= 3 && owns() <= 6); float lo = 99, hi = 0, y[6], r[6]; uint32_t k[6]; const int n = owns();
    for (int i = 0; i < n; i++) { const sp_own *o = &sp_owns[i]; k[i] = o->k; y[i] = o->y; r[i] = o->r; lo = fminf(lo, o->full); hi = fmaxf(hi, o->full);
      assert(hypotf(o->x - (float)gx, o->y - (float)gy) < o->full + 74 && o->r < o->full); }
    assert(hi >= 2.5f * lo);
    for (int q = 0; q < 10; q++) finger(60, false, 0, 0);
    for (int i = 0; i < n; i++) for (unsigned j = 0; j < sp_own_n; j++) if (sp_owns[j].k == k[i]) assert(sp_owns[j].y < y[i] - 3 && sp_owns[j].r > r[i]);   /* up, and grown */
    assert(mask_sum() > 500);
    for (int q = 0; q < 70 && owns(); q++) finger(60, false, 0, 0);
    assert(!owns() && mask_sum() == 0); }
}
static void hold(void) {
  /* A finger that stays sends a stream of them up: a new one every 0.16 to 0.33 s, none of them on the fingertip, none
   * larger than a large one now and then; moved, it sends them along its way; let go, they are gone a few seconds later. */
  fresh(); static uint32_t known[400]; int n = 0, on_tip = 0; float most = 0;
  for (int k = 1; k <= 300; k++) { finger(40, true, 184, 300); on_tip += seen_at(184, 300, 6);
    for (unsigned i = 0; i < sp_own_n; i++) { const sp_own *o = &sp_owns[i]; most = fmaxf(most, o->full); int j = 0; while (j < n && known[j] != o->k) j++; if (j == n && n < 400) known[n++] = o->k; } }
  printf("hold: %d in 12 s, the largest %.0f px\n", n, most); assert(n >= 12 / .33f && n <= 12 / .15f + 6 && most <= 34.01f && most > 26 && on_tip == 0);
  for (int k = 0; k < 40; k++) finger(20, true, 184 - 2 * k, 300 - k);
  finger(4800, false, 0, 0); for (int k = 0; k < 80; k++) finger(60, false, 0, 0); assert(!owns() && mask_sum() == 0);
  /* wherever the finger is: in the picture, and off the fingertip (how they fall is another every time, so several rounds) */
  int looked = 0, in_a_row = 0, longest = 0; on_tip = 0;
  for (int round = 0; round < 5; round++) { for (int k = 0; k < 3 * round; k++) finger(37, false, 0, 0);
    for (int gy = 6; gy < SPARKLES_H; gy += 40) for (int gx = 6; gx < SPARKLES_W; gx += 50) { fresh(); in_a_row = 0;
      for (int k = 0; k < 38; k++) { finger(90, true, gx, gy); looked++; if (seen_at((float)gx, (float)gy, -4)) { on_tip++; if (++in_a_row > longest) longest = in_a_row; } else in_a_row = 0; }   /* (passing by its side near an edge is all right) */
      assert(owns() >= (gy < 20 ? 1 : gy < 60 ? 2 : 4));                      /* (at the top they are soon over it) */
      for (unsigned i = 0; i < sp_own_n; i++) { const sp_own *o = &sp_owns[i]; assert(o->x >= o->r && o->x <= SPARKLES_W - o->r && o->y < SPARKLES_H); } } }
  printf("hold: one under the fingertip in %d of %d pictures, %d in a row at the most\n", on_tip, looked, longest); assert(on_tip * 2000 <= looked && longest <= 3);
}
static float way_x(float t) { return 184 + 130 * cosf(t); }
static float way_y(float t) { return 250 + 110 * sinf(t * 1.3f); }
static void drag(void) {
  /* A moving finger leaves a trail of mixed sizes, as many whether the page draws every 40, 60 or 100 ms; each grows in
   * and fades out without a jump. */
  static uint32_t known[4000]; static float was[4000]; int made[3] = {0}, small = 0, large = 0;
  for (int way = 0; way < 3; way++) { const int ms = (int[]){40, 60, 100}[way]; int n = 0; fresh();
    for (int k = 0; k * ms < 6000; k++) { const float t = (float)(k * ms) * .0011f, x = way_x(t), y = way_y(t); finger(ms, true, (int)x, (int)y);
      for (unsigned i = 0; i < sp_own_n; i++) { const sp_own *o = &sp_owns[i]; int j = 0; while (j < n && known[j] != o->k) j++;
        if (j == n) { known[n++] = o->k; made[way]++; small += o->full < 9; large += o->full >= 17; assert(o->r < .75f * o->full + 1); }
        else assert(fabsf(o->r - was[j]) < 2.2f * o->full * (float)ms / 1000 + .5f);
        was[j] = o->r; } } }
  printf("drag: %d, %d and %d in 6 s, drawn every 40, 60 and 100 ms (%d small, %d large)\n", made[0], made[1], made[2], small, large);
  assert(made[0] >= 40 && abs(made[0] - made[1]) * 5 <= made[0] && abs(made[0] - made[2]) * 4 <= made[0] && small * 6 > made[0] && large * 6 > made[0]);
  /* Room for each other, and for the sessions: hardly any two clearly visible ones cross rims. */
  for (int with = 0; with < 2; with++) { int pairs = 0, crossed = 0; fresh();
    if (with) { f.live.count = 6; f.live.level = 2; for (int i = 0; i < 6; i++) f.live.ids[i] = (uint64_t)(i + 1) * 0x1234567ull + 77; }
    for (int k = 0; k < 60; k++) finger(60, false, 0, 0);
    for (int k = 0; k < 240; k++) { finger(60, k % 80 < 70, (int)way_x((float)k * .11f), (int)way_y((float)k * .13f));
      for (int i = 0; i < sp_deep_sprite_n; i++) for (int j = 0; j < i; j++) { const sp_deep_sprite *a = &sp_deep_sprites[i], *b = &sp_deep_sprites[j]; if (a->amp < .5f || b->amp < .5f || (i < (int)sp_deep_n && j < (int)sp_deep_n)) continue;   /* (two sessions may join: meet()) */
        pairs++; crossed += hypotf(a->cx - b->cx, a->cy - b->cy) < (a->R + b->R) * .9f; } }
    printf("rims crossed%s: %d of %d pairs\n", with ? " with sessions" : "", crossed, pairs); assert(pairs > 3000 && crossed * 100 < pairs); }
  /* Whatever a finger does for minutes: no more of them than there is place for, all of them in the picture. */
  fresh(); uint32_t h = 7; int full = 0;
  for (int k = 0; k < 6000; k++) { h = sp_hash(h + 1); finger(30, (h & 15) != 0, (int)(h >> 4 & 0xffff) % SPARKLES_W, (int)(h >> 16) % SPARKLES_H); full = owns() > full ? owns() : full;
    for (unsigned i = 0; i < sp_own_n; i++) { const sp_own *o = &sp_owns[i]; assert(o->x > o->r && o->x < SPARKLES_W - o->r && o->y > -90 && o->y < SPARKLES_H + 20 && o->r > 0 && o->r <= 34.01f); } }
  printf("a wild finger: at most %d at once\n", full); assert(full <= SP_OWN_MAX && full > 20);
  for (int k = 0; k < 90; k++) finger(60, false, 0, 0);
  assert(!owns() && mask_sum() == 0);
  /* Small ones of the finger's own are smaller than any session's bubble. */
  for (uint32_t k = 1; k < 4000; k++) assert(sp_deep_radius(sp_hash(k), 0, 1) > 11.5f);
}
/* ---- the shapes of the clip ---- */
static bool inside(const sp_deep_shape *h, float u, float v) { const float U = (u * h->c + v * h->s) / h->wide, V = (v * h->c - u * h->s) * h->wide; return hypotf(U, V) < sp_deep_edge(h->at, h->flip, U, V); }
/* Each kind over time: wider than high, never torn or spiked, always inside its own box, and it swings between shapes. */
static void shapes(void) {
  int seen[SP_DEEP_KINDS] = {0}, hollow[SP_DEEP_KINDS] = {0}; float flat = 9, tall = 0, span = 9;
  for (uint32_t i = 1; i < 400; i++) { const uint32_t k = sp_hash(i); const int kind = sp_deep_kind(k); seen[kind]++; float least = 9, most = 0, from = 99, to = -1; bool bowed = false;
    for (int q = 0; q < 24; q++) { const sp_deep_shape h = sp_deep_shape_of(k, q * .37f, 28, 1, 0, 0, q & 1 ? 1 : 0, q * .9f, q % 3 * .3f); assert(h.kind == kind && h.at >= 0 && h.at < SP_CLIP - 1); from = fminf(from, h.at); to = fmaxf(to, h.at);
      float x0 = 9, x1 = -9, y0 = 9, y1 = -9, last = 0;
      for (int a = 0; a <= 180; a++) { const float c = cosf(a * .0349066f), d = sinf(a * .0349066f), U = c * h.c + d * h.s, V = d * h.c - c * h.s, e = sp_deep_edge(h.at, h.flip, U / h.wide, V * h.wide) / hypotf(U / h.wide, V * h.wide), u = c * e, v = d * e;
        assert(e > .48f && e < 2 && u > h.left && u < h.right && v > h.top && v < h.bottom && (!a || fabsf(e - last) < .11f)); last = e; }      /* (no spike: 2 degrees on, hardly farther out) */
      sp_deep_shape up = h; up.c = 1; up.s = 0; up.wide = 1; float mid = -9;
      for (float v = -1.7f; v < 1.7f; v += .03f) for (float u = -1.9f; u < 1.9f; u += .03f) if (inside(&up, u, v)) { x0 = fminf(x0, u); x1 = fmaxf(x1, u); y0 = fminf(y0, v); y1 = fmaxf(y1, v); if (fabsf(u) < .02f) mid = fmaxf(mid, v); }
      const float ratio = (x1 - x0) / (y1 - y0); least = fminf(least, ratio); most = fmaxf(most, ratio); bowed |= y1 - mid > .1f; }
    assert(least > 1.05f && most < 2.1f); flat = fminf(flat, least); tall = fmaxf(tall, most); span = fminf(span, to - from); hollow[kind] += bowed;
    for (float t = 0; t < 48; t += 1.7f) { const sp_deep_shape tiny = sp_deep_shape_of(k, t, 3, 0, 0, 0, 0, 0, 0); assert(tiny.at == 0); } }                     /* small ones stay the roundest */
  printf("shapes: %d %d %d %d %d %d %d of the kinds; %.2f to %.2f times as wide as high; each swings over %.1f pictures of the clip or more\n", seen[0], seen[1], seen[2], seen[3], seen[4], seen[5], seen[6], flat, tall, span);
  for (int q = 0; q < SP_DEEP_KINDS; q++) assert(seen[q] > 30);
  assert(span > .8f && hollow[SP_DEEP_BEAN] == seen[SP_DEEP_BEAN] && !hollow[SP_DEEP_DROP]);
  /* One in another's wake is rounder, as the one that follows in the clip. */
  int rounder = 0; for (uint32_t i = 1; i < 200; i++) { const uint32_t k = sp_hash(i); rounder += sp_deep_flap(k, 3, 1, 1) <= fmaxf(1, sp_deep_flap(k, 3, 1, 0)); } assert(rounder == 199);
}

/* The same picture from a plain loop: every pixel looks at every bubble. The page looks only where one is, every second or
 * fourth column deep inside, and skips what is clearly outside: no eye sees the difference. */
typedef struct { float d, inv, f; const sp_deep_sprite *s; int i; } plain_hit;
static float plain_joint(const plain_hit *all, int n, float least) {      /* of those that are at least so much there */
  plain_hit hit[SP_DEEP_SPRITES]; float w[SP_DEEP_SPRITES], D = 0, neck = 0, film = 0, v = 0; int hits = 0;
  for (int k = 0; k < n; k++) if (all[k].s->fade >= least) { float part = 1; const float own = all[k].s->neck, d = all[k].d;
    if (!hits) { D = d; neck = own; } else { const float q = fminf(neck, own); part = sp_clamp(.5f + .5f * (d - D) / q, 0, 1); film = fmaxf(film * (1 - part), 1 - fabsf(d - D) / (SP_DEEP_THIN * q));
      D += (d - D) * part + q * part * (1 - part); for (int p = 0; p < hits; p++) w[p] *= 1 - part; neck = fmaxf(neck, own); }
    w[hits] = part; hit[hits++] = all[k]; }
  for (int p = 0; p < hits; p++) { const float e2 = 1 - D * hit[p].inv; if (e2 < SP_DEEP_PAST - .001f) v += w[p] * hit[p].s->amp * (2 - .7f * hit[p].s->h.soft) * sp_deep_tone(hit[p].s->skin, fmaxf(e2, 0), hit[p].i, hit[p].f); }
  return hits && D > 0 && v > SP_DEEP_FILM ? v + (SP_DEEP_FILM - v) * film * fminf(D / 3, 1) : v;
}
static float plain_light(const int16_t *order, int n, int x, int y) {
  plain_hit hit[SP_DEEP_SPRITES]; int hits = 0;
  for (int k = 0; k < n; k++) { const sp_deep_sprite *s = &sp_deep_sprites[order[k]]; if (x < s->a0 || x > s->a1 || y < s->b0 || y > s->b1) continue;
    const float u = ((float)x + .5f - s->cx) * s->inv, v = ((float)y + .5f - s->cy) * s->inv, U = (u * s->h.c + v * s->h.s) / s->h.wide, V = (v * s->h.c - u * s->h.s) * s->h.wide, w = sp_deep_way(U, V); const int i = (int)w; const float f = w - (float)i;
    const float inv = s->skin->inv[i] + (s->skin->inv[i + 1] - s->skin->inv[i]) * f, d = .5f * s->R * s->skin->edge[i] * (1 - (U * U + V * V) * inv * inv); if (d > -13) hit[hits++] = (plain_hit){d, 2 * s->skin->inv[i] * s->inv, f, s, i}; }
  float v = plain_joint(hit, hits, 1);
  for (float above = 1, next; ; above = next) { next = -1; for (int p = 0; p < hits; p++) if (hit[p].s->fade < above && hit[p].s->fade > next) next = hit[p].s->fade; if (next < 0) return v; v += next * (plain_joint(hit, hits, next) - v); }
}
static void plain_reference(void) {
  static uint16_t got[SPARKLES_PIXELS + 2]; static int16_t order[SP_DEEP_SPRITES]; got[SPARKLES_PIXELS] = got[SPARKLES_PIXELS + 1] = 0xA5A5; long looked = 0, off = 0, far = 0, joined = 0; double sum = 0;
  for (uint32_t round = 0; round < 24; round++) { sp_deep_sprite_n = 0; const int n = round < 20 ? (int)round * 2 : SP_DEEP_SPRITES * 2;
    for (int i = 0; i < n; i++) { const uint32_t k = sp_hash(round * 1000u + (uint32_t)i + 1); const float R = 1 + 50 * sp_random(k) * sp_random(k + 1);      /* anywhere, over every edge, any size */
      const sp_deep_shape h = sp_deep_shape_of(k, round * .37f, R, sp_random(k + 2), 0, sp_random(k + 3) < .3f ? .5f : 0, sp_random(k + 7), sp_random(k + 8) * 6, .4f);
      sp_deep_put(-50 + 468 * sp_random(k + 4), -50 + 548 * sp_random(k + 5), R, .3f + sp_random(k + 6), &h); }
    assert(sp_deep_sprite_n <= SP_DEEP_SPRITES); if (n > SP_DEEP_SPRITES) { assert(sp_deep_sprite_n == SP_DEEP_SPRITES); sp_deep_compose(got, SPARKLES_W, 256); assert(got[SPARKLES_PIXELS] == 0xA5A5 && got[SPARKLES_PIXELS + 1] == 0xA5A5); continue; }   /* full, and not one more */
    sp_deep_rows(); int on = 0; static int16_t lit[SPARKLES_W];
    for (int y = 0; y < SPARKLES_H; y++) { on = sp_deep_row_on(y, on); memset(lit, 0, sizeof lit); static int16_t got_lit[SPARKLES_W]; const uint32_t touched = sp_deep_lights(sp_deep_on, on, y, got_lit); int m = 0;
      for (int i = 0; i < on; i++) { int a = m++; while (a && order[a - 1] > sp_deep_on[i]) { order[a] = order[a - 1]; a--; } order[a] = sp_deep_on[i]; }      /* in the order they were put, as the page */
      for (int x = 0; x < SPARKLES_W; x++) { const int is = touched >> (x >> 4) & 1 ? got_lit[x] : 0; assert(is >= -255 && is <= 255); int here = 0; for (int i = 0; i < m; i++) here += x >= sp_deep_sprites[order[i]].a0 && x <= sp_deep_sprites[order[i]].a1; if (!here) { assert(!is); continue; }
        if (here > SP_DEEP_MANY) continue;
        const float want = plain_light(order, m, x, y), d = fabsf(want - (float)is); looked++; joined += here > 1; sum += d; off += d > 24; far += d > 80; } }
    sp_deep_compose(got, SPARKLES_W, 256); assert(got[SPARKLES_PIXELS] == 0xA5A5 && got[SPARKLES_PIXELS + 1] == 0xA5A5); }
  printf("as a plain loop draws them: %ld pixels, %ld of them where several are: %.2f of 255 off on average, %.3f%% by more than 24, %ld by more than 80\n", looked, joined, sum / looked, off * 100. / looked, far);
  assert(looked > 400000 && joined > 60000 && sum / looked < 1.6 && off * 180 < looked && far * 5000 < looked);
  sp_deep_sprite_n = 0; const sp_deep_shape h = sp_deep_shape_of(1, 0, 9, 0, 0, 0, 0, 0, 0);
  sp_deep_put(NAN, 9, 9, 1, &h); sp_deep_put(9, NAN, 9, 1, &h); sp_deep_put(9, 9, NAN, 1, &h); sp_deep_put(9, 9, 9, NAN, &h); sp_deep_put(-99, 9, 9, 1, &h);
  assert(!sp_deep_sprite_n);
}
/* One bubble over even water (130 of 255), as in the clip: a bright band under the top edge, thick dark flanks, a dark
 * base, the inside about as bright as the water. In dark water the inside stays dark (the clip's are up to 1.8 times as
 * bright as the water there): a bubble is clear, not a lamp. */
static uint8_t glass_px[140][200];
static void on_even(const sp_deep_shape *h, float R, int water) {
  sp_deep_sprite_n = 0; sp_deep_put(100, 70, R, 1, h); sp_deep_rows(); int on = 0; static int16_t lit[SPARKLES_W];
  for (int y = 0; y < 140; y++) { on = sp_deep_row_on(y, on); const uint32_t t = on ? sp_deep_lights(sp_deep_on, on, y, lit) : 0; for (int x = 0; x < 200; x++) glass_px[y][x] = (uint8_t)(t >> (x >> 4) & 1 ? sp_deep_through(water, sp_deep_clear(water), lit[x]) : water); }
  sp_deep_sprite_n = 0;
}
/* No dark hole between two bright places of a bubble's light: a number too large for its byte would be a black dot there. */
static void no_holes(void) {
  int deepest = 0;
  for (int a = 0; a < SP_CLIP; a++) for (int j = 1; j < SP_CLIP_RIM - 1; j++) for (int w = 0; w < SP_CLIP_WAYS; w++) { int l = -128, r = -128;
    for (int k = 1; k <= 4; k++) { const int p = sp_clip_light[a][j][(w + SP_CLIP_WAYS - k) % SP_CLIP_WAYS], q = sp_clip_light[a][j][(w + k) % SP_CLIP_WAYS]; if (p > l) l = p; if (q > r) r = q; }
    const int beside = l < r ? l : r, hole = beside - sp_clip_light[a][j][w]; if (beside > 60 && hole > deepest) deepest = hole; }
  printf("light: the deepest hole between two bright places is %d of 255\n", deepest); assert(deepest < 90);
}
static void glass(void) {
  float dimmest = 255, clear = 0; 
  for (int at = 0; at < 2 * SP_CLIP - 1; at++) for (int flip = 0; flip < 2; flip++) for (float R = 16; R <= 58; R += 7) { const sp_deep_shape h = {.at = fminf(at * .5f, SP_CLIP - 1.001f), .c = 1, .wide = 1, .flip = flip, .left = -1.8f, .right = 1.8f, .top = -1.5f, .bottom = 1.5f, .id = (uint32_t)(at * 2 + 7)};
    on_even(&h, R, 130); float top = 0, left = 255, right = 255, base = 255, sum = 0; int n = 0;
    for (int y = 0; y < 140; y++) for (int x = 0; x < 200; x++) { const float u = ((float)x + .5f - 100) / R, v = ((float)y + .5f - 70) / R, e = hypotf(u, v) / sp_deep_edge(h.at, h.flip, u, v), p = glass_px[y][x];
      if (e > 1.12f) { assert(p == 130); continue; }
      if (e < .6f) { sum += p; n++; } else if (e > 1) continue;
      else if (fabsf(u) < .5f && v < 0) top = fmaxf(top, p); else if (u < 0 && fabsf(u) > 2 * fabsf(v)) left = fminf(left, p); else if (u > 0 && u > 2 * fabsf(v)) right = fminf(right, p); else if (v > 0 && fabsf(u) < .4f) base = fminf(base, p); }
    const float mean = sum / (float)n; assert(top > 205 && left < 70 && right < 70 && base < 95 && mean > 130 * .8f && mean < 130 * 1.35f); dimmest = fminf(dimmest, top);
    on_even(&h, R, 30); sum = 0; n = 0; top = 0; for (int y = 0; y < 140; y++) for (int x = 0; x < 200; x++) { const float u = ((float)x + .5f - 100) / R, v = ((float)y + .5f - 70) / R; if (hypotf(u, v) < .6f * sp_deep_edge(h.at, h.flip, u, v)) { sum += glass_px[y][x]; n++; } top = fmaxf(top, glass_px[y][x]); }
    assert(sum / (float)n < 30 * 2.2f && top > 120); clear = fmaxf(clear, sum / (float)n); }
  printf("glass: the band on top at least %.0f over water of 130, dark flanks and base; over water of 30 the inside is %.0f at most\n", dimmest, clear);
}

/* In water as bright as round the sun a dark line runs along the whole edge, the top too, as in the clip; in darker water the
 * top is bright. */
static void dark_edge(void) {
  float least = 1; int top[2] = {0};
  for (int at = 0; at < SP_CLIP; at++) for (int back = 0; back < 2; back++) { const float R = 30; const sp_deep_shape h = {.at = fminf((float)at, SP_CLIP - 1.001f), .c = 1, .wide = 1, .left = -1.8f, .right = 1.8f, .top = -1.5f, .bottom = 1.5f, .id = (uint32_t)at + 900, .back = (float)back};
    on_even(&h, R, 235); int dark = 0;
    for (int k = 0; k < 72; k++) { const float c = cosf(k * .0872665f), d = sinf(k * .0872665f), e = sp_deep_edge(h.at, 0, c, d) / hypotf(c, d) * R; int low = 255; for (float q = .84f; q < 1; q += .02f) { const int v = glass_px[(int)(70 + d * e * q)][(int)(100 + c * e * q)]; low = v < low ? v : low; }
      dark += low < 235 * .62f; if (k > 48 && k < 60) top[back] += low < 235 * .62f; }
    if (back) least = fminf(least, dark / 72.f); }
  printf("in bright water: a dark line round %.0f%% of the edge or more; along the top in %d of 110 places, %d in darker water\n", least * 100, top[1], top[0]); assert(least > .9f && top[1] > 100 && top[0] < top[1] / 2);
}
/* The largest there can be, in every shape, with others at its edge; and more in one place than are looked at. */
static void limits(void) {
  int tall = 0; static int16_t row[SPARKLES_W];
  for (uint32_t i = 1; i < 200; i++) { const uint32_t k = sp_hash(i); sp_deep_sprite_n = 0; for (int q = 0; q < 3; q++) { const sp_deep_shape h = sp_deep_shape_of(k + (uint32_t)q, i * .37f, 74, 1, 0, 0, 1, i * .9f, .95f); sp_deep_put(184 + 90 * (q == 1), 224 + 110 * (q == 2), 74, 1, &h); }
    sp_deep_rows(); for (int q = 0; q < 3; q++) { const int rows = sp_deep_sprites[q].b1 - sp_deep_sprites[q].b0 + 1; tall = rows > tall ? rows : tall; } }
  sp_deep_sprite_n = 0; for (uint32_t i = 0; i < 20; i++) { const sp_deep_shape h = sp_deep_shape_of(sp_hash(i + 1), 3, 25, 1, 0, 0, 0, 0, 0); sp_deep_put(184 + (float)(i % 5), 224 + (float)(i / 5), 25, i & 1 ? 1 : .4f, &h); }
  sp_deep_rows(); int on = 0; long lit = 0; for (int y = 0; y < SPARKLES_H; y++) { on = sp_deep_row_on(y, on); const uint32_t t = on ? sp_deep_lights(sp_deep_on, on, y, row) : 0; for (int x = 0; x < SPARKLES_W; x++) if (t >> (x >> 4) & 1) { assert(row[x] >= -255 && row[x] <= 255); lit += row[x] != 0; } }
  printf("limits: the largest are %d rows high, of %d; 20 in one place are drawn as %ld px\n", tall, SP_DEEP_TALL, lit); assert(tall > 180 && tall <= SP_DEEP_TALL && lit > 1000 && lit < 9000); sp_deep_sprite_n = 0;
}
/* The water: brightest where the sun is in the clip, and no seam where the first ray meets the last. */
static void sun(void) {
  float best = 0, bx = 0, by = 0; for (int y = 8; y < SPARKLES_H; y += 8) for (int x = 8; x < SPARKLES_W; x += 8) { const float v = sp_deep_still((float)x, (float)y); if (v > best) { best = v; bx = (float)x; by = (float)y; } }
  int step = 0, seam = 0; for (int k = 0; k < 400; k++) { sp_deep_beams(k * 7.3f, (unsigned)k % 5); for (int i = 1; i < SP_DEEP_BEAMS; i++) { const int d = abs(sp_deep_beam[i] - sp_deep_beam[i - 1]); step = d > step ? d : step; } const int d = abs(sp_deep_beam[0] - sp_deep_beam[SP_DEEP_BEAMS - 1]); seam = d > seam ? d : seam; }
  printf("sun: the water is brightest at %.0f,%.0f; from one ray to the next %d of 255 at most, straight up %d\n", bx, by, step, seam); assert(hypotf(bx - 203, by - 192) < 30 && seam <= step);
}
/* Is any of its outline in the picture? How much of it: 0 = just out, in px. */
static float in_sight(const sp_deep_bubble *b, float now, float r) {
  float x, y, a; sp_deep_place(b, now, r, &x, &y, &a); sp_deep_shape h = sp_deep_shape_of(b->form, now, r, b->work, b->near, 0, b->shake, b->beat, sp_deep_lean(y) * b->work);
  return fminf(fminf(SPARKLES_W - (x + h.left * r), x + h.right * r), fminf(y + h.bottom * r, SPARKLES_H - (y + h.top * r)));
}
/* The way of the reference clip (measured from its frames): out of the cloud at the lower left, past the sun on its right
 * side, then nearly straight up and out over the top; faster toward the top. */
static void flow(void) {
  static const float clip[6] = {318, 328, 322, 312, 255, 166};      /* px: the middle of its stream in rows 0 to 63, 64 to 127 and so on */
  for (float y = 0; y < SPARKLES_H; y += 1) assert(sp_deep_path(y) > sp_deep_path(y + 1) - .02f && sp_deep_lean(y) > -.02f && sp_deep_lean(y) < .95f);
  sessions(5, 3); run(30);
  double at[6] = {0}; int looks[6] = {0}; float cut = -9; int outs = 0, steps = 0, right = 0; float dx = 0, dy = 0, slow = 0, fast = 0; int slow_n = 0, fast_n = 0, away[8] = {0}, longest = 0;
  for (int k = 0; k < 3000; k++) {
    sp_deep_bubble was[8]; unsigned n = sp_deep_n; assert(n == 8); memcpy(was, sp_deep_b, sizeof was); frame(.066f);
    for (unsigned i = 0; i < n; i++) { const sp_deep_bubble *a = &was[i], *b = &sp_deep_b[i]; assert(a->key == b->key);
      away[i] = in_sight(b, t0, sp_deep_size(b, t0, 1)) < 0 ? away[i] + 1 : 0;                              /* a session is never out of sight for long */
      longest = away[i] > longest ? away[i] : longest;
      if (b->work < .9f) { assert(b->y > sp_deep_line(b->key)); continue; }                /* idle: stays in the cloud, also with another */
      if (b->y > a->y + 100) { outs++; assert(a->y < -30 && a->x > SPARKLES_W * .7f && b->y > SPARKLES_H * .7f && b->x < SPARKLES_W * .65f); continue; }
      if (b->y > 0 && b->y < 384) { const int q = (int)(b->y / 64); at[q] += b->x; looks[q]++; cut = fmaxf(cut, (b->x - SPARKLES_W) / sp_deep_size(b, t0, 1)); }
      assert(b->y <= a->y);                                                                /* never back down */
      if (a->y > 0 && a->y < SPARKLES_H * .75f && a->x < SPARKLES_W) { steps++; right += b->x >= a->x; dx += b->x - a->x; dy += a->y - b->y; }
      float v = (a->y - b->y) / .066f;
      if (a->y > SPARKLES_H * .7f) { slow += v; slow_n++; } else if (a->y > 0 && a->y < SPARKLES_H * .2f) { fast += v; fast_n++; } }
  }
  float angle = atan2f(dx, dy) * 57.3f; slow /= slow_n; fast /= fast_n;
  printf("sessions: %d trips, %.0f degrees to the right, %.0f px/s at the bottom, %.0f at the top, %d%% of steps to the right, out of sight %.1f s at most; from the clip's way:", outs, angle, slow, fast, right * 100 / steps, longest * .066f);
  for (int q = 0; q < 6; q++) { const float off = (float)(at[q] / looks[q]) - clip[q]; printf(" %+.0f", off); assert(looks[q] > 200 && fabsf(off) < 28); }
  printf(" px\n");
  assert(outs > 20 && angle > 14 && angle < 28 && fast > slow * 1.5f && right * 100 > steps * 65);
  assert(cut < -.7f);                                                                     /* and at the right edge at most a quarter of one is cut off */
  assert(longest * .066f < 1);
}
/* The light of all noted bubbles, pixel by pixel; and how far it dips on the way from one place to another below what is brighter on both
 * sides, 255: all of the water's light. */
static int16_t lights[3][SPARKLES_H][SPARKLES_W];
static void all_lights(int into) { sp_deep_rows(); int on = 0; static int16_t row[SPARKLES_W]; for (int y = 0; y < SPARKLES_H; y++) { on = sp_deep_row_on(y, on); const uint32_t t = on ? sp_deep_lights(sp_deep_on, on, y, row) : 0; for (int x = 0; x < SPARKLES_W; x++) lights[into][y][x] = t >> (x >> 4) & 1 ? row[x] : 0; } }
static float dip(float x0, float y0, float x1, float y1) {
  const float l = hypotf(x1 - x0, y1 - y0); float m[512], best = 0; int n = 0;
  for (float t = 0; t <= l && n < 512; t += .5f) { const int x = (int)(x0 + (x1 - x0) * t / l), y = (int)(y0 + (y1 - y0) * t / l); if (x < 0 || y < 0 || x >= SPARKLES_W || y >= SPARKLES_H) return -1; m[n++] = lights[0][y][x]; }
  for (int e = 2; e < n - 2; e++) { float left = -999, right = -999; for (int g = 0; g < e; g++) left = fmaxf(left, m[g]); for (int g = e + 1; g < n; g++) right = fmaxf(right, m[g]); best = fmaxf(best, fminf(left, right) - m[e]); }
  return best;
}
/* ---- meeting ----
 * They come together, press into each other with one skin round both, go on as one and come off again; each session keeps its
 * own lobe, and no more than SP_DEEP_KIN are in one. Those that are not joined may brush each other as they sway, but each
 * stays to be seen. */
static float touching(const sp_deep_bubble *a, const sp_deep_bubble *b) { const float dx = b->x - a->x, dy = b->y - a->y; return hypotf(dx, dy) / (sp_deep_edge(a->at, a->flip, dx, dy) * a->sr + sp_deep_edge(b->at, b->flip, -dx, -dy) * b->sr); }
static bool kin(unsigned i, unsigned j) { return sp_deep_root(i) == sp_deep_root(j); }
static void meet(void) {
  static const int cases[][2] = {{2, 0}, {3, 2}, {5, 2}, {7, 3}, {14, 6}, {0, 3}, {0, 8}}; const float back = t0;
  for (unsigned c = 0; c < sizeof cases / sizeof *cases; c++) { const int n = cases[c][0] + cases[c][1]; const float crowd = sp_deep_crowd((unsigned)n); long joined = 0, all = 0, pairs = 0, on = 0; int meets = 0, parts = 0, most = 0; float deep = 9, sum = 0, last[32] = {0}; long deep_n = 0, hidden = 0; uint32_t lead[32] = {0};
    for (int ids = 0; ids < 3; ids++) { sessions(cases[c][0], cases[c][1]); for (int i = 0; i < n; i++) s.live.ids[i] += (uint64_t)ids * 0x9E3779B97F4A7C15ull * (unsigned)(i + 1); fresh_deep(); memset(lead, 0, sizeof lead); memset(last, 0, sizeof last);
      for (int k = 0; k < 4500; k++) { t0 += .066f; sp_deep_step(s.live.ids, (const uint8_t *)s.live.idle, (unsigned)n, t0, crowd); sp_deep_sprite_n = 0; sp_deep_note(NULL, t0, crowd, 0); assert(open_bubbles() == (unsigned)n);
        for (unsigned i = 0; i < sp_deep_n; i++) { const sp_deep_bubble *b = &sp_deep_b[i]; const int m = sp_deep_many[sp_deep_top[i]]; assert(sp_deep_top[i] == sp_deep_root(i)); all++; joined += m > 1; most = m > most ? m : most; if (b->lead && !lead[i]) { meets++; last[i] = t0; } if (!b->lead && lead[i]) parts++; lead[i] = b->lead;
          if (b->lead) { const int j = sp_deep_find(b->lead); assert(j >= 0 && j != (int)i && b->join >= 0 && b->join <= 1 && t0 - last[i] < SP_DEEP_STAY + 5 + 2); if (b->join > .95f && t0 < b->until) { const float d = touching(b, &sp_deep_b[j]); deep = fminf(deep, d); sum += d; deep_n++; hidden += d < .55f; } }
          for (unsigned j = 0; j < i; j++) if (!kin(i, j) && b->sr > 0 && sp_deep_b[j].sr > 0) { pairs++; on += touching(b, &sp_deep_b[j]) < .5f; } } } }
    const float minutes = 3 * 4500 * .066f / 60;
    printf("%2d working, %2d idle: %.1f meetings a minute, %.0f%% of the time joined, %d at most in one, at %.2f of touching (%.2f the deepest, %.2f%% under .55); %.2f%% of the others lie on each other\n", cases[c][0], cases[c][1], meets / minutes, joined * 100. / all, most, sum / deep_n, deep, hidden * 100. / deep_n, on * 100. / pairs);
    assert(most >= 2 && most <= SP_DEEP_KIN && abs(meets - parts) <= 3 * n && meets > minutes * (cases[c][0] ? 2 : .8f) && joined * 100 > all * 8 && joined * 100 < all * 75);
    assert(sum / deep_n > .68f && sum / deep_n < .86f && hidden * 200 < deep_n && on * 100 < pairs * 2); }
  /* One closes while another hangs on it: that one is free at once, back in its lane, and joins again later. The clock is set back while two
   * are joined: they come off in time all the same. And two in the very same place come apart. */
  for (int what = 0; what < 2; what++) { int done = 0; for (int ids = 0; ids < 8; ids++) { sessions(3, 0); for (int i = 0; i < 3; i++) s.live.ids[i] += (uint64_t)ids * 0x9E3779B97F4A7C15ull * (unsigned)(i + 1); fresh_deep(); int i = -1;
      for (int k = 0; k < 3000 && i < 0; k++) { t0 += .066f; sp_deep_step(s.live.ids, (const uint8_t *)s.live.idle, 3, t0, 1); for (int q = 0; q < 3 && i < 0; q++) { const sp_deep_bubble *b = bubble(s.live.ids[q]); if (b->lead && b->join > .95f && b->y > 200) i = q; } }
      if (i < 0) continue;
      const uint64_t id = s.live.ids[i]; done++;
      if (what) { sp_deep_back(5000); t0 -= 5000; int k = 0; for (; k < 400 && bubble(id)->lead; k++) { t0 += .066f; sp_deep_step(s.live.ids, (const uint8_t *)s.live.idle, 3, t0, 1); } assert(k * .066f < SP_DEEP_STAY + 5 + 2); t0 += 5000; continue; }
      int g = 0; while (sp_deep_key(s.live.ids[g]) != bubble(id)->lead) g++; s.live.ids[g] = 0xC105EDull + (uint64_t)ids; t0 += .066f; sp_deep_step(s.live.ids, (const uint8_t *)s.live.idle, 3, t0, 1); assert(!bubble(id)->lead && !bubble(id)->join);
      bool again = false; for (int k = 0; k < 6000 && !again; k++) { t0 += .066f; sp_deep_step(s.live.ids, (const uint8_t *)s.live.idle, 3, t0, 1); again = sp_deep_many[sp_deep_top[bubble(id) - sp_deep_b]] > 1; } assert(again); }
    printf("%s while joined: %d times\n", what ? "the clock set back" : "the leader closed", done); assert(done > 5); }
  sessions(4, 4); fresh_deep(); for (int k = 0; k < 30; k++) { t0 += .066f; sp_deep_step(s.live.ids, (const uint8_t *)s.live.idle, 8, t0, 1); }
  for (unsigned i = 0; i < 8; i++) { sp_deep_b[i].x = 150; sp_deep_b[i].y = 330; } for (int k = 0; k < 60; k++) { t0 += .066f; sp_deep_step(s.live.ids, (const uint8_t *)s.live.idle, 8, t0, 1); for (unsigned i = 0; i < 8; i++) assert(isfinite(sp_deep_b[i].x) && isfinite(sp_deep_b[i].y)); }
  float near = 9; for (unsigned i = 0; i < 8; i++) { sp_deep_b[i].sr = sp_deep_size(&sp_deep_b[i], t0, 1); for (unsigned j = 0; j < i; j++) near = fminf(near, touching(&sp_deep_b[i], &sp_deep_b[j])); } printf("eight from one place: 4 s later the closest two are %.2f of touching apart\n", near); assert(near > .4f);
  t0 = back; fresh_deep();
}
/* Every session can be counted in the picture, joined or not: between the middles of two bubbles that overlap the light dips, in
 * a dark line as in the clip. */
static void told_apart(void) {
  static const int cases[][2] = {{2, 0}, {5, 2}, {7, 3}, {14, 6}, {0, 3}}; const float back = t0;
  for (unsigned c = 0; c < sizeof cases / sizeof *cases; c++) { const int n = cases[c][0] + cases[c][1]; const float crowd = sp_deep_crowd((unsigned)n); long pairs = 0, lost = 0; double sum = 0;
    for (int ids = 0; ids < 3; ids++) { sessions(cases[c][0], cases[c][1]); for (int i = 0; i < n; i++) s.live.ids[i] += (uint64_t)ids * 0x9E3779B97F4A7C15ull * (unsigned)(i + 1); fresh_deep();
      for (int k = 0; k < 240; k++) { for (int q = 0; q < 4; q++) { t0 += .066f; sp_deep_step(s.live.ids, (const uint8_t *)s.live.idle, (unsigned)n, t0, crowd); } sp_deep_sprite_n = 0; sp_deep_note(NULL, t0, crowd, 0); all_lights(0);
        for (unsigned i = 0; i < sp_deep_n; i++) for (unsigned j = 0; j < i; j++) { const sp_deep_bubble *a = &sp_deep_b[i], *b = &sp_deep_b[j]; if (t0 - a->out < .7f || t0 - b->out < .7f || touching(a, b) > .95f) continue;
          const float d = dip(a->sx, a->sy, b->sx, b->sy); if (d < 0) continue; pairs++; sum += d; lost += d < 50; } } }
    printf("%2d working, %2d idle: %ld looks at two that overlap: the light between them dips by %.0f of 255, by less than 50 in %.2f%%\n", cases[c][0], cases[c][1], pairs, sum / pairs, lost * 100. / pairs);
    assert(pairs > 30 && sum / pairs > 110 && lost * 50 <= pairs); }
  t0 = back; fresh_deep(); sp_deep_sprite_n = 0;
}
/* One that closes beside others: step by step they come out from under it, and when it is gone nothing changes any more. */
static void fading(void) {
  int step = 0, last = 0; long many = 0;
  for (uint32_t round = 0; round < 40; round++) { const int n = 2 + (int)(round % 3), who = (int)(round % 2); sp_deep_shape h[4]; float x[4], y[4], R[4];
    for (int i = 0; i < n; i++) { const uint32_t k = sp_hash(round * 77u + (uint32_t)i + 1); R[i] = 12 + 22 * sp_random(k); x[i] = 150 + 60 * sp_random(k + 1); y[i] = 194 + 52 * sp_random(k + 2); h[i] = sp_deep_shape_of(k, round * .37f, R[i], 1, 0, 0, .3f, 1, .2f); }
    for (int a = 50; a >= -1; a--) { sp_deep_sprite_n = 0; for (int i = 0; i < n; i++) if (i != who || a >= 0) sp_deep_put(x[i], y[i], R[i], i == who ? fmaxf((float)a / 50, .0041f) : 1, &h[i]); all_lights(a & 1); if (a == 50) continue;
      const int16_t *one = lights[0][0], *two = lights[1][0]; for (int q = 0; q < SPARKLES_PIXELS; q++) { const int d = abs(one[q] - two[q]); if (a >= 0) step = d > step ? d : step; else { last = d > last ? d : last; many += d > 40; } } } }
  printf("one that fades in 50 steps: a pixel changes by %d of 255 in one at most; the last of it by %d, %ld px by more than 40\n", step, last, many); assert(step < 40 && last < 40 && many < 9); sp_deep_sprite_n = 0;
}
/* Two that come close, drawn: apart they leave the water between them alone; joined, no water is left between them, and a dark
 * line stands there, darker than the light on both sides of it. */
static void neck(void) {
  int lines = 0, open = 0; float least = 999;
  for (int kind = 0; kind < 12; kind++) for (int way = 0; way < 2; way++) { const float R = 26, r = 20; sp_deep_shape h = sp_deep_shape_of(sp_hash((uint32_t)kind + 1), 2, R, 1, 0, 0, 0, 0, 0), g = sp_deep_shape_of(sp_hash((uint32_t)kind + 50), 2, r, 1, 0, 0, 0, 0, 0);
    const float ux = way ? 1 : 0, uy = way ? 0 : 1, touch = R * sp_deep_edge(h.at, h.flip, ux * h.c + uy * h.s, uy * h.c - ux * h.s) + r * sp_deep_edge(g.at, g.flip, -ux * g.c - uy * g.s, -uy * g.c + ux * g.s);
    for (int step = 0; step < 3; step++) { const float d = touch * (1 - SP_DEEP_IN * (step == 2)) + (step ? 0 : 26); sp_deep_sprite_n = 0; sp_deep_put(120, 120, R, 1, &h); sp_deep_put(120 + ux * d, 120 + uy * d, r, 1, &g); sp_deep_rows(); static int16_t lit[SPARKLES_H][SPARKLES_W]; memset(lit, 0, sizeof lit); int on = 0;
      for (int y = 0; y < 260; y++) { on = sp_deep_row_on(y, on); static int16_t row[SPARKLES_W]; const uint32_t t = on ? sp_deep_lights(sp_deep_on, on, y, row) : 0; for (int x = 0; x < SPARKLES_W; x++) if (t >> (x >> 4) & 1) lit[y][x] = row[x]; }
      const float seam = R * sp_deep_edge(h.at, h.flip, ux * h.c + uy * h.s, uy * h.c - ux * h.s); int quiet = 0;
      for (float q = seam - 12; q < (step == 2 ? d - 2 : seam + 24); q += 1) { quiet += !lit[(int)(120 + uy * q)][(int)(120 + ux * q)]; }
      if (step == 0) assert(quiet >= 12);                                       /* water between them */
      if (step == 2) { memcpy(lights[0], lit, sizeof lit); const float v = dip(120, 120, 120 + ux * d, 120 + uy * d), x = 120 + ux * seam * .8f, y = 120 + uy * seam * .8f; least = fminf(least, v); lines += v > 60;
        int wide = 0; for (int side = -1; side < 2; side += 2) for (float q = 0; q < 60; q += 1) { const int px_ = (int)(x + side * uy * q), py_ = (int)(y + side * ux * q); if (lit[py_][px_]) wide++; else break; } open += wide > 14; } } }
  sp_deep_sprite_n = 0; printf("neck: a dark line between two that have joined in %d of 24 (the light dips by %.0f of 255 or more), the joint open in %d\n", lines, least, open); assert(lines == 24 && open == 24);
}
/* Nothing else floats in the water: whatever is not bare water belongs to a session's bubble, on the page and on the
 * Home tile. */
static bool boxed(const sp_deep_sprite *b, int n, int x, int y) { for (int i = 0; i < n; i++) if (x >= b[i].a0 && x <= b[i].a1 && y >= b[i].b0 && y <= b[i].b1) return true; return false; }
static void alone(void) {
  static const int cases[][2] = {{1, 0}, {0, 3}, {5, 3}}; long lit = 0;
  for (unsigned c = 0; c < 3; c++) { const int n = cases[c][0] + cases[c][1]; sessions(cases[c][0], cases[c][1]); run(4);
    for (int k = 0; k < 40; k++) { frame(.2f); assert(open_bubbles() == (unsigned)n && sp_deep_sprite_n <= n); mask_sum();
      for (int i = 0; i < SPARKLES_PIXELS; i++) if (drawn[i]) { lit++; assert(boxed(sp_deep_sprites, sp_deep_sprite_n, i % SPARKLES_W, i / SPARKLES_W)); } } }
  static uint16_t with[SPARKLES_PIXELS]; static sp_deep_sprite keep[SP_DEEP_SPRITES]; long tile = 0;
  s.page = HOME; s.tile = home_tile_index(SPARKLES); sessions(4, 2); run(6); memcpy(with, px, sizeof px); const int n = sp_deep_sprite_n; assert(n > 0 && n <= 6); memcpy(keep, sp_deep_sprites, (size_t)n * sizeof *keep);
  sessions(0, 0); run(1); for (int i = 0; i < SPARKLES_PIXELS; i++) if (with[i] != px[i]) { tile++; assert(boxed(keep, n, i % SPARKLES_W, i / SPARKLES_W)); }
  s.page = SPARKLES; printf("alone: %ld lit pixels on the page, %ld on the Home tile, all of them a session's\n", lit, tile); assert(lit > 100000 && tile > 300);
}

/* ---- a session's bubble at the finger ---- */
static void open_f(int working, int idle, int settle) {
  fresh(); f.live.count = (uint16_t)(working + idle); f.live.idle_count = (uint16_t)idle; f.live.level = working ? 2 : 0;
  for (int i = 0; i < working + idle; i++) { f.live.ids[i] = (uint64_t)(i + 1) * 0x1234567ull + 77; f.live.idle[i] = i >= working; }
  for (int k = 0; k < settle; k++) finger(60, false, 0, 0);
}
static int large(float over) { int n = 0; for (int i = 0; i < sp_deep_sprite_n; i++) n += sp_deep_sprites[i].R > over; return n; }
static bool whole(const sp_deep_bubble *b) { return b->sr > 0 && b->sx > b->sr && b->sx < SPARKLES_W - b->sr && b->sy > b->sr && b->sy < SPARKLES_H - b->sr; }
static void grab(void) {
  /* Tap every bubble that is in the picture, working or idle, even between two frames: that one grows, no other
   * bubble appears, and it is back to its own size and still there after a while. */
  int taps = 0; float least = 9, most = 0;
  for (int c = 0; c < 4; c++) { const int w = (int[]){1, 0, 5, 12}[c], d = (int[]){0, 1, 3, 8}[c];
    for (int i = 0; i < w + d; i++) { open_f(w, d, 40 + 3 * i); uint32_t key = sp_deep_key(f.live.ids[i]); const sp_deep_bubble *b = bubble(f.live.ids[i]); assert(b); if (!whole(b)) continue;
      int over = 0; for (unsigned j = 0; j < sp_deep_n; j++) over += &sp_deep_b[j] != b && hypotf(sp_deep_b[j].sx - b->sx, sp_deep_b[j].sy - b->sy) - sp_deep_b[j].sr < 0; if (over) continue;
      float r = b->sr, x = b->sx, y = b->sy; taps++;
      finger(40, true, (int)x, (int)y); finger(20, false, 0, 0); assert(holds() == 0);
      float big = bubble(f.live.ids[i])->sr; assert(big < r + 3.2f); for (int k = 0; k < 20; k++) { finger(60, false, 0, 0); const float now = bubble(f.live.ids[i])->sr; assert(now < big + 3.2f); big = fmaxf(big, now); assert(holds() == 0 && open_bubbles() == (unsigned)(w + d)); }   /* slowly */
      least = fminf(least, big / r); most = fmaxf(most, big); assert(big >= 36 && big < 62 && big > r * 1.4f);
      finger(60, false, 0, 0); assert(sp_deep_caught_n == 1 && sp_deep_caught[0].key == key);
      for (int k = 0; k < 80; k++) finger(60, false, 0, 0);
      b = bubble(f.live.ids[i]); assert(b && b->swell < .02f && open_bubbles() == (unsigned)(w + d)); } }
  printf("tap: %d session bubbles, each grew at least %.2f times, to %.0f px at most\n", taps, least, most); assert(taps > 20);
  /* Hold and drag: it stays large, stands clear of the fingertip and goes with it; let go, it goes on from there. */
  for (int idle = 0; idle < 2; idle++) { open_f(idle ? 2 : 3, idle ? 1 : 0, 60); int i = 2; const sp_deep_bubble *b = bubble(f.live.ids[i]);
    for (int k = 0; k < 400 && !(whole(b) && b->sy > 180 && b->sy < 420 && b->sx > 60 && b->sx < 300); k++) { finger(60, false, 0, 0); b = bubble(f.live.ids[i]); }
    int x = (int)b->sx, y = (int)b->sy; float before = b->sr;
    for (int k = 0; k < 20; k++) finger(60, true, x, y);
    b = bubble(f.live.ids[i]); assert(holds() == 0 && b->sr > before * 1.5f && b->sy + b->sr * .5f < y - 25);
    for (int k = 0; k < 40; k++) finger(20, true, x + (184 - x) * k / 39, y + (260 - y) * k / 39);
    for (int k = 0; k < 10; k++) finger(60, true, 184, 260);
    b = bubble(f.live.ids[i]); assert(fabsf(b->sx - 184) < 9 && b->sy > 260 - 95 && b->sy < 260 - 60 && holds() == 0 && open_bubbles() == 3 && large(38) == 1);
    float at = b->y; finger(60, false, 0, 0); b = bubble(f.live.ids[i]); assert(fabsf(b->y - at) < 8);                    /* no jump back */
    for (int k = 0; k < 25; k++) { finger(60, false, 0, 0); assert(bubble(f.live.ids[i])->y <= at + .5f); }                /* and up from there */
    assert(bubble(f.live.ids[i])->y < at - 12); for (int k = 0; k < 40; k++) finger(60, false, 0, 0);
    assert(bubble(f.live.ids[i])->sr < before * 1.5f || idle == 0); }
  /* Open water, with sessions elsewhere: the finger's own bubble, and no session's. */
  open_f(2, 1, 60); { int seen = 0;
    for (int k = 0; k < 200 && !seen; k++) { finger(60, false, 0, 0); bool clear = true;
      for (unsigned j = 0; j < sp_deep_n; j++) { float r = sp_deep_b[j].sr; clear &= hypotf(sp_deep_b[j].sx - 300, sp_deep_b[j].sy - 400) > r + 34 && hypotf(sp_deep_b[j].sx - 300, sp_deep_b[j].sy - 320) > r + 26; }
      if (!clear) continue;
      seen = 1; finger(60, true, 300, 400); finger(300, true, 300, 400); assert(holds() == 1 && open_bubbles() == 3); for (unsigned j = 0; j < sp_deep_n; j++) assert(sp_deep_b[j].swell == 0); }
    assert(seen); }
  /* A session that closes under the finger pops; the press does not bring another bubble. */
  open_f(0, 2, 60); { const sp_deep_bubble *b = bubble(f.live.ids[1]); int x = (int)b->sx, y = (int)b->sy; for (int k = 0; k < 30; k++) finger(60, true, x, y); assert(large(30) == 1);
    f.live.count = f.live.idle_count = 1; finger(60, true, x, y); for (int k = 0; k < 10; k++) finger(60, true, x, y); assert(open_bubbles() == 1 && sp_deep_n == 1 && holds() == 0 && large(30) == 0); }
  /* A press on open water just below a session takes that one: a bubble of its own would swell into it. */
  open_f(0, 1, 60); { const sp_deep_bubble *b = &sp_deep_b[0]; for (int k = 0; k < 3; k++) { sp_deep_b[0].x = 184; sp_deep_b[0].y = 250; finger(60, false, 0, 0); }
    finger(60, true, (int)b->sx, (int)b->sy + 78); assert(holds() == 0 && sp_deep_caught_n == 1); }
  /* A press on a bubble that is already popping gets one of its own. */
  open_f(0, 2, 60); { const sp_deep_bubble *b = bubble(f.live.ids[1]); int x = (int)b->sx, y = (int)b->sy; for (unsigned j = 0; j < sp_deep_n; j++) if (&sp_deep_b[j] != b) { sp_deep_b[j].x = sp_deep_b[j].sx = x < 184 ? 330 : 40; sp_deep_b[j].y = sp_deep_b[j].sy = 200; }
    f.live.count = f.live.idle_count = 1; finger(60, false, 0, 0); finger(60, true, x, y); assert(holds() == 1 && sp_deep_caught_n == 0); }
  /* A session that starts to work swells for a moment and goes; one that was working does not. */
  open_f(1, 1, 60); { uint64_t w = f.live.ids[0], i = f.live.ids[1]; float r = bubble(i)->sr, big = 0; f.live.idle[1] = 0; f.live.idle_count = 0;
    for (int k = 0; k < 20; k++) { finger(60, false, 0, 0); big = fmaxf(big, bubble(i)->swell); assert(bubble(w)->swell == 0); }
    assert(big > .3f && bubble(i)->sr > r * 1.2f); for (int k = 0; k < 80; k++) finger(60, false, 0, 0); assert(bubble(i)->swell == 0 && bubble(i)->work > .95f); }
  /* Opening the page with the finger still on the glass takes hold of nothing, nor does a press from before. */
  open_f(3, 0, 40); sp_deep_time = -1; finger(60, true, (int)sp_deep_b[0].sx, (int)sp_deep_b[0].sy); assert(sp_deep_caught_n == 0); finger(60, true, 184, 200); assert(sp_deep_caught_n == 0);
}
/* A finger anywhere, still or sweeping, with few or many sessions: none is pushed out of the picture, none jumps, none
 * stays under a large bubble (for a picture, when one comes out there), and they stay apart. */
static void aside(void) {
  static const int cases[][2] = {{2, 1}, {4, 2}, {7, 3}, {14, 6}};
  for (int c = 0; c < 4; c++) { int n = cases[c][0] + cases[c][1]; float jump = 0, jump_held = 0; long pairs[2] = {0}, close[2] = {0}, cut[2] = {0}, frames = 0, under = 0, near = 0;
    for (int touch = 0; touch < 2; touch++) for (int gy = 30; gy < SPARKLES_H; gy += 50) for (int gx = 20; gx < SPARKLES_W; gx += 82) {
      open_f(cases[c][0], cases[c][1], 30); float px0[32], py0[32], pr[32], po[32]; const int sweep = gy / 50 % 2;
      for (int i = 0; i < n; i++) pr[i] = 0;
      for (int k = 0; k < 45; k++) { int x = gx + (sweep ? 45 * k : 0); x %= 2 * SPARKLES_W - 2; if (x >= SPARKLES_W) x = 2 * SPARKLES_W - 2 - x;      /* to and fro, 750 px/s */
        finger(60, touch && k < 25, x, gy); assert(sp_deep_n == (unsigned)n); frames += touch; float now = f.input.scene.time; 
        for (int i = 0; i < n; i++) { const sp_deep_bubble *b = &sp_deep_b[i]; const sp_press *p = sp_deep_grip(&f.input.scene, b->key); bool down = p && p->up < 0;
          if (pr[i] > 0 && b->out == po[i]) { float d = hypotf(b->sx - px0[i], b->sy - py0[i]); if (down) jump_held = fmaxf(jump_held, d); else if (touch) jump = fmaxf(jump, d); }
          px0[i] = b->sx; py0[i] = b->sy; pr[i] = b->sr; po[i] = b->out;
          cut[touch] += now - b->out > 2 && (b->sx < b->sr * .8f || b->sy > SPARKLES_H - b->sr * .5f);                       /* off the left or the lower edge: no way of its own leads there */
          if (!sweep && k > 12 && k < 25 && !down) for (unsigned j = 0; j < sp_own_n; j++) if (sp_own_large(&sp_owns[j])) { near++; under += hypotf(b->sx - sp_owns[j].x, b->sy - sp_owns[j].y) < .8f * (b->sr + sp_owns[j].r); }
          for (int j = 0; j < i; j++) { const sp_deep_bubble *o = &sp_deep_b[j]; if (kin((unsigned)i, (unsigned)j)) continue; pairs[touch]++; close[touch] += touching(b, o) < .7f; } } } }
    printf("aside: %2d sessions: farthest move in a frame %.0f px, held %.0f px; clearly crossing %.2f%% of pairs, %.2f%% without a finger; under the finger's %ld of %ld; cut off %ld, %ld without\n", n, jump, jump_held, close[1] * 100. / pairs[1], close[0] * 100. / pairs[0], under, near, cut[1], cut[0]);
    assert(jump < 34 && jump_held < 60 && frames > 1000 && near > 300 && under * 500 <= near && cut[1] <= cut[0] + frames * n / 2000);
    assert(close[1] * 100. / pairs[1] < close[0] * 100. / pairs[0] + 1.0); }
}
/* The same finger on a grid, held, dragged and tapping, at the pace of the board and slower. Each session stays one
 * countable bubble: those that are not joined brush each other at most, unless the finger itself drags one across, and none
 * is away for longer. */
static void grid(void) {
  static const int counts[] = {3, 6, 10, 20}; float worst = 9, beside = 9, fast = 0; long dragged = 0, all = 0, lying = 0; int late = 0, hiding = 0;
  for (int c = 0; c < 4; c++) for (int ms = 60; ms <= 100; ms += 40) { const int n = counts[c]; int away0 = 0;      /* away0: how long one is away on its usual round, over a minute without a finger */
    for (int mode = -1; mode < 3; mode++) for (int gy = 30; gy < SPARKLES_H; gy += mode < 0 ? 999 : 100) for (int gx = 20; gx < SPARKLES_W; gx += mode < 0 ? 999 : 105) {
      open_f(n - n / 3, n / 3, 40); int gone[32] = {0}, over[32][32] = {{0}}; float px0[32], py0[32], po[32] = {0}; const int frames = (mode < 0 ? 60000 : 4800) / ms; float x = (float)gx, y = (float)gy, vx = .4f, vy = .25f;
      for (int k = 0; k < frames; k++) { int at = k * ms, tap = at / 200; bool down = mode == 2 ? at < 1000 && at % 200 < 80 : mode >= 0 && at < 1500;
        if (mode == 1 && down) { x += vx * (float)ms; y += vy * (float)ms; if (x < 5 || x > SPARKLES_W - 5) { vx = -vx; x += 2 * vx * (float)ms; } if (y < 5 || y > SPARKLES_H - 30) { vy = -vy; y += 2 * vy * (float)ms; } }
        finger(ms, down, (int)x + (mode == 2 ? (tap % 3 - 1) * 15 : 0), (int)y); assert(open_bubbles() == (unsigned)n); const float now = f.input.scene.time;
        for (int i = 0; i < n; i++) { const sp_deep_bubble *b = &sp_deep_b[i]; const sp_press *p = sp_deep_grip(&f.input.scene, b->key); const bool mine = p && p->up < 0;
          if (k && po[i] == b->out && b->sr > 0 && !p && mode >= 0) fast = fmaxf(fast, hypotf(b->sx - px0[i], b->sy - py0[i]) * 1000 / (float)ms);
          px0[i] = b->sx; py0[i] = b->sy; po[i] = b->out;
          const float seen = sp_smooth((now - b->out) * (1.f / .7f) + .1f), half = b->sr * .5f; const bool lost = b->sr <= 0 || seen < .3f || b->sx - half > SPARKLES_W || b->sx + half < 0 || b->sy + half < 0 || b->sy - half > SPARKLES_H;
          gone[i] = lost ? gone[i] + ms : 0; if (mode < 0) away0 = gone[i] > away0 ? gone[i] : away0; else late = gone[i] - away0 > late ? gone[i] - away0 : late;
          if (mode < 0 || lost || b->sx > SPARKLES_W || b->sy < 0 || now - b->out < 1) continue;
          for (int j = 0; j < i; j++) { const sp_deep_bubble *o = &sp_deep_b[j]; if (o->sr <= 0 || o->sx > SPARKLES_W || o->sy < 0 || now - o->out < 1) continue;
            const sp_press *q = sp_deep_grip(&f.input.scene, o->key); if (kin((unsigned)i, (unsigned)j)) continue; const float d = touching(b, o); all++; lying += d < .45f; over[i][j] = d < .45f ? over[i][j] + ms : 0; if (over[i][j] > hiding) hiding = over[i][j];
            if (mine || (q && q->up < 0)) { dragged += d < .5f; if (mode == 0 && at > 1000) beside = fminf(beside, d); } else if (d < worst) worst = d; } } } }
    assert(away0 > 300 && away0 < 1500); }
  printf("grid: closest pair that is not joined %.2f of touching, %ld under .45, for %d ms at most; beside one that is held %.2f; at most %.0f px/s; under a dragged one %ld of %ld pairs; out of sight at most %d ms longer than without a finger\n", worst, lying, hiding, beside, fast, dragged, all, late);
  assert(hiding <= 500 && lying * 20000 < all && beside > .78f && fast < 460 && dragged * 2000 < all && late <= 300);
}
/* After days awake the clock takes steps longer than a frame. A press is a press all the same. */
static void days(void) {
  for (int d = 0; d < 4; d++) for (int phase = 0; phase < 12; phase++) { open_f(0, 1, 40); f.input.scene.time = (float[]){1000, 300000, 600000, 1300000}[d]; for (int k = 0; k < 40; k++) finger(60, false, 0, 0);
    if (phase) finger(phase * 10, false, 0, 0);
    int x = (int)sp_deep_b[0].sx, y = (int)sp_deep_b[0].sy; finger(30, true, x, y); finger(30, true, x, y); assert(sp_deep_caught_n == 1 && holds() == 0 && sp_deep_grip(&f.input.scene, sp_deep_b[0].key));
    /* let go and at once again on open water, still within one step of the clock: that is another press */
    finger(20, false, 0, 0); int wx = x > 184 ? 40 : 330; finger(20, true, wx, 330); assert(sp_deep_caught_n == 1 && holds() == 1); }
  /* The frames stop for a while with the finger down: it still has its session after that. Let go in between: no more. */
  for (int up = 0; up < 2; up++) { open_f(1, 1, 60); const sp_deep_bubble *b = bubble(f.live.ids[1]); int x = (int)b->sx, y = (int)b->sy; for (int k = 0; k < 5; k++) finger(60, true, x, y);
    finger(2500, !up, x, y); for (int k = 0; k < 30; k++) finger(60, !up, x, y);
    assert((sp_deep_caught_n == 1) == !up && holds() == 0); if (!up) assert(bubble(f.live.ids[1])->swell > .9f && large(38) == 1); }
}
/* An idle session's bubble stays in the cloud whatever the finger does, unless the finger takes that very bubble: pushed
 * up it would leave with the stream as if its session worked. Idle ones drift together, so they are not always at their own
 * height. */
static void cloud(void) {
  static const int mix[][2] = {{4, 2}, {7, 3}, {14, 6}, {0, 6}, {0, 20}}; static const int at[][2] = {{30, 40}, {340, 40}, {184, 224}, {60, 330}, {30, 420}, {184, 400}, {340, 420}};
  float off = 0, far = 0; int watched = 0; float fast = 0, calm = 0;
  for (int m = 0; m < 5; m++) for (int ids = 0; ids < 2; ids++) for (int a = 0; a < 7; a++) for (int mode = 0; mode < 3; mode++) { const int w = mix[m][0], n = w + mix[m][1]; int ms = mode == 2 ? 30 : 60; bool took[32] = {0}; float out[32], px0[32], py0[32];
    open_f(w, n - w, 0); for (int i = 0; i < n; i++) f.live.ids[i] += (uint64_t)ids * 0x9E3779B97F4A7C15ull * (unsigned)(i + 1); fresh_deep(); for (int k = 0; k < 40; k++) finger(60, false, 0, 0);
    for (int i = 0; i < n; i++) out[i] = bubble(f.live.ids[i])->out;
    float x = (float)at[a][0], y = (float)at[a][1], vx = .4f, vy = .25f; const int hold_ms = mode ? 1500 : 60;
    for (int k = 0, now = 0; now < 12000; k++, now += ms) { const bool down = now < hold_ms;     /* a tap, a hold, a drag */
      if (now > hold_ms + 1500 && (m != 1 || mode != 2)) ms = 120;
      if (mode == 2 && down) { x += vx * (float)ms; y += vy * (float)ms; if (x < 5 || x > SPARKLES_W - 5) { vx = -vx; x += 2 * vx * (float)ms; } if (y < 5 || y > SPARKLES_H - 30) { vy = -vy; y += 2 * vy * (float)ms; } }
      finger(ms, down, (int)x, (int)y);
      for (int i = 0; i < n; i++) { const sp_deep_bubble *b = bubble(f.live.ids[i]); took[i] |= sp_deep_grip(&f.input.scene, b->key) != NULL;
        if (k && !took[i] && b->out == out[i] && b->sr > 0) { float v = hypotf(b->sx - px0[i], b->sy - py0[i]) * 1000 / (float)ms; if (now < hold_ms + 3000) fast = fmaxf(fast, v); else calm = fmaxf(calm, v); }
        px0[i] = b->sx; py0[i] = b->sy; if (i < w) { out[i] = b->out; continue; }
        if (took[i]) continue;
        const float home = sp_deep_depth(b->key); assert(b->out == out[i] && b->y >= sp_deep_line(b->key)); watched++;
        if (!mode && a < 2) far = fmaxf(far, fabsf(b->y - home));
        if (now > hold_ms + 10000) off = fmaxf(off, fabsf(b->y - home)); } } }
  printf("cloud: %d looks at idle ones: none leaves; a tap at the top moves them %.0f px up or down, 10 s after the finger they are at most %.0f px from their height; at most %.0f px/s, %.0f from 3 s after it\n", watched, far, off, fast, calm);
  assert(watched > 100000 && far < 58 && off < 58 && fast < 460 && calm < 160);
}
/* A press that has a session, then others on open water while it is still remembered: the session follows none of them. */
static void later(void) {
  for (int more = 1; more < 8; more++) { open_f(0, 1, 50); const sp_deep_bubble *b = &sp_deep_b[0]; const int x = (int)b->sx, y = (int)b->sy, wx = x > 184 ? 30 : 330; finger(60, true, x, y); finger(60, false, 0, 0); assert(sp_deep_grip(&f.input.scene, b->key));
    for (int i = 0; i < more; i++) { finger(60, false, 0, 0); for (int k = 0; k < 8; k++) { finger(60, true, wx, 60); const sp_press *p = sp_deep_grip(&f.input.scene, b->key); assert((!p || p->up >= 0) && holds() >= 1); } } }
}
/* No two alike: with up to seven sessions every bubble is of another kind; and any two of the same kind still differ. */
static float common(uint32_t a, uint32_t b) {   /* how much of both outlines is shared, at the same size and place */
  sp_deep_shape p = sp_deep_shape_of(a, 0, 28, 1, 0, 0, 0, 0, 0), q = sp_deep_shape_of(b, 0, 28, 1, 0, 0, 0, 0, 0); int both = 0, any = 0;
  for (float v = -1.6f; v < 1.6f; v += .04f) for (float u = -1.6f; u < 1.6f; u += .04f) { bool x = inside(&p, u, v), y = inside(&q, u, v); both += x && y; any += x || y; }
  return (float)both / (float)any;
}
static void unlike(void) {
  float mean = 0; int m = 0, alike = 0;
  for (int seed = 0; seed < 40; seed++) for (int n = 2; n <= 14; n += 3) { uint64_t ids[14]; for (int i = 0; i < n; i++) ids[i] = (uint64_t)(seed * 100 + i + 1) * 0x9E3779B97F4A7C15ull;
    sp_deep_time = -1; sp_deep_step(ids, NULL, (unsigned)n, 10, sp_deep_crowd((unsigned)n)); int used[SP_DEEP_KINDS] = {0}, top = 0; assert(sp_deep_n == (unsigned)n);
    for (int i = 0; i < n; i++) { int k = ++used[sp_deep_kind(sp_deep_b[i].form)]; top = k > top ? k : top; }
    assert(top == (n + SP_DEEP_KINDS - 1) / SP_DEEP_KINDS);
    if (n == 5 || n == 8) for (int i = 0; i < n; i++) for (int j = 0; j < i; j++) { float o = common(sp_deep_b[i].form, sp_deep_b[j].form); mean += o; m++; alike += o > .93f; }
    /* a later session takes a kind that is not there, and the others keep theirs */
    if (n < SP_DEEP_KINDS) { uint32_t was[14]; for (int i = 0; i < n; i++) was[i] = sp_deep_b[i].form; uint64_t more[15]; memcpy(more, ids, sizeof ids); more[n] = 4242u + (unsigned)seed;
      sp_deep_step(more, NULL, (unsigned)n + 1, 10.1f, 1); for (int i = 0; i < n; i++) assert(sp_deep_b[i].form == was[i]); assert(!used[sp_deep_kind(sp_deep_b[n].form)]); } }
  printf("unlike: two bubbles of a page share %.0f%% of their outline, %d of %d pairs over 93%%\n", mean * 100 / m, alike, m); assert(mean / m < .84f && alike * 50 < m);
  sp_deep_time = -1; sp_deep_n = 0;
}

/* A session that starts or stops working glides from one to the other, however long the board has been awake: its
 * bubble sways slower or faster from there on, and never trembles. */
static void steady(void) {
  const float back = t0, awake[] = {10, 600, 3600, 4 * 3600, 24 * 3600.f}; float first = 0;
  for (unsigned k = 0; k < sizeof awake / sizeof *awake; k++) {
    t0 = awake[k]; fresh_deep(); sessions(0, 1); for (int i = 0; i < 60; i++) frame(.0625f);
    float x = 0, y = 0, dx = 0, step = 0; int turns = 0;
    for (int i = 0; i < 16 * 14; i++) {
      if (i == 16 * 2) sessions(1, 0);
      if (i == 16 * 6) sessions(0, 1);
      if (i == 16 * 9) sessions(1, 0);
      frame(.0625f);
      const sp_deep_bubble *b = bubble(s.live.ids[0]); assert(b);
      if (i) { const float mx = b->sx - x, my = b->sy - y; step = fmaxf(step, hypotf(mx, my)); turns += fabsf(mx) > .8f && fabsf(dx) > .8f && mx * dx < 0; dx = mx; }
      x = b->sx; y = b->sy;
    }
    if (!k) first = step;
    printf("a session starts and stops working after %5.1f h awake: its bubble moves %.1f px a frame at most, %d jolts\n", awake[k] / 3600, step, turns);
    assert(turns == 0 && step < first + 1);
  }
  t0 = back; fresh_deep();
}
/* However many share the water, and whatever they switch to, no session is away for long. */
static void crowded(void) {
  static uint64_t ids[SP_DEEP_MAX]; static uint8_t idle[SP_DEEP_MAX]; static int away[SP_DEEP_MAX]; static float was[SP_DEEP_MAX], y0[SP_DEEP_MAX], wr[SP_DEEP_MAX];
  const int many[] = {6, 10, 20, 40, 128};
  for (int m = 0; m < 10; m++) { int n = many[m / 2]; float crowd = sp_deep_crowd((unsigned)n), now = 50; long seen = 0, all = 0; int longest = 0, back = 0, early = 0; float cut = 0;
    memset(away, 0, sizeof away); memset(idle, 0, sizeof idle); sp_deep_time = -1; for (int i = 0; i < n; i++) ids[i] = (uint64_t)(i + 1) * 0x9E3779B97F4A7C15ull;
    for (int k = 0; k < 4000; k++) { now += .066f; if (m & 1) for (int i = 0; i < n; i++) if (sp_random(sp_hash((uint32_t)(k * 131 + i))) < .002f) idle[i] ^= 1;
      sp_deep_step(ids, idle, (unsigned)n, now, crowd); assert(sp_deep_n == (unsigned)n);
      for (int i = 0; i < n; i++) { const sp_deep_bubble *b = &sp_deep_b[i]; float r = sp_deep_size(b, now, crowd), in = in_sight(b, now, r);
        if (k && b->y > y0[i] + 60) { back++; early += was[i] > wr[i] * .3f; cut = fmaxf(cut, was[i] / wr[i]); } was[i] = in; y0[i] = b->y; wr[i] = r;                      /* it went back: how much was still to be seen? */
        bool out = in < 0; away[i] = out ? away[i] + 1 : 0; seen += !out; all++; if (away[i] > longest) longest = away[i]; } }
    printf("crowd: %3d sessions%s: %.1f%% in sight, away %.1f s at most, sent back %d times, %d of them more than .3 radii in sight (%.2f at most)\n", n, m & 1 ? ", some switching" : "", seen * 100. / all, longest * .066f, back, early, cut);
    assert(longest * .066f < 1 && seen * 100 > all * 94 && early * 50 <= back); }
  sp_deep_time = -1; sp_deep_n = 0;
}

int main(void) {
  s.page = SPARKLES; sp_deep_init();
  shapes(); no_holes(); glass(); dark_edge(); limits(); sun();
  s.page = SPARKLES; home_sparkle_entry(&s); assert(s.input.scene.style == SP_DEEP);
  /* No session: water and light only, whatever the finger does. */
  sessions(0, 0); run(1); assert(open_bubbles() == 0 && mask_sum() == 0);
  assert(!sp_sea);        /* Deep does not take the memory of Sea */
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
  /* A new session comes out of the cloud, small at first; a closed one pops and is gone. */
  sessions(2, 0); run(2); sessions(3, 0); frame(.066f);
  const sp_deep_bubble *b = bubble(s.live.ids[2]); assert(b && b->y > SPARKLES_H * .7f && b->y < SPARKLES_H * .9f && b->x < SPARKLES_W * .65f);
  { float small = sp_deep_size(b, t0, 1); run(2.5f); b = bubble(s.live.ids[2]); assert(b && sp_deep_size(b, t0, 1) > small * 2); }
  sessions(2, 0); frame(.066f); b = bubble(3ull * 0x1234567ull + 77); assert(b && b->gone >= 0 && open_bubbles() == 2);
  run(SP_DEEP_POP + .2f); assert(!bubble(3ull * 0x1234567ull + 77) && sp_deep_n == 2);
  /* A working session rises (and comes round again); an idle one hovers and is smaller. */
  sessions(2, 0); for (int k = 0; k < 900 && !(bubble(s.live.ids[1])->y < 150 && bubble(s.live.ids[1])->y > 90); k++) frame(.066f);
  /* One that goes idle high up does not sink: it leaves with the stream and is in the cloud again. */
  { uint64_t id = s.live.ids[1]; float y = bubble(id)->y, x = 0, r = 99; int back = 0; assert(y < 150); sessions(1, 1);
    for (int k = 0; k < 300; k++) { frame(.066f); float y1 = bubble(id)->y; if (y1 > y + 100) { back++; assert((y < -r || x > SPARKLES_W + r) && y1 > SPARKLES_H * .5f); } else assert(y1 < y + .5f); y = y1; x = bubble(id)->x; r = sp_deep_size(bubble(id), t0, 1); }
    assert(back == 1 && fabsf(y - sp_deep_depth(sp_deep_key(id))) < 12); }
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
    assert(deep_row(a, 2, a, 2, w, SP_DEEP_PAL, 0, out, 4) == 1 && out[0] == 7);
    assert(deep_row(a, 4, a, 4, w, SP_DEEP_PAL, 0, out, 3) == 1 && out[0] == 7);
    assert(deep_row(a, 4, a, 4, w, 4, 0, out, 4) == 1 && out[0] == 7); }
  plain_reference(); alone(); flow(); meet(); told_apart(); neck(); fading();
  tap(); hold(); drag(); grab(); aside(); grid(); cloud(); days(); later(); unlike(); crowded(); steady();
  /* Crossfades to and from the other styles draw. */
  for (int k = 0; k < SP_STYLES + 1; k++) { home_sparkle_style(&s, 1); run(.8f); }
  puts("sparkle_deep: one bubble per open session, new ones enter, closed ones pop, idle ones hover, no session = empty water: PASS");
  return 0;
}
