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
/* What the bubbles and the mist changed in the last Deep frame: its green channel against the same water without them. */
static uint8_t drawn[SPARKLES_PIXELS];
static unsigned long mask_sum(void) {
  static uint16_t bare[SPARKLES_PIXELS]; unsigned long sum = 0; int n = sp_deep_sprite_n, m = sp_deep_speck_n;
  sp_deep_sprite_n = sp_deep_speck_n = 0; sp_deep_compose(bare, SPARKLES_W); sp_deep_sprite_n = n; sp_deep_speck_n = m;
  for (int i = 0; i < SPARKLES_PIXELS; i++) { drawn[i] = (uint8_t)abs(((px[i] >> 5) & 63) - ((bare[i] >> 5) & 63)); sum += drawn[i]; }
  return sum;
}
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
  mask_sum(); *x0 = SPARKLES_W; *y0 = SPARKLES_H; *x1 = *y1 = -1;
  for (int y = 0; y < SPARKLES_H; y++) for (int x = 0; x < SPARKLES_W; x++) if (drawn[y * SPARKLES_W + x] > 6) {
    if (x < *x0) *x0 = x;
    if (x > *x1) *x1 = x;
    if (y < *y0) *y0 = y;
    if (y > *y1) *y1 = y; }
}
static bool same_sprites(const sp_deep_sprite *a, int n) {
  if (n != sp_deep_sprite_n) return false;
  for (int i = 0; i < n; i++) { const sp_deep_sprite *b = &sp_deep_sprites[i]; if (a[i].cx != b->cx || a[i].cy != b->cy || a[i].R != b->R || a[i].amp != b->amp) return false; }
  return true;
}
static void fizz(void) {
  /* A quick tap that starts and ends between two frames still makes bubbles: around the finger first, then rising. */
  fresh(); assert(mask_sum() == 0);
  finger(30, true, 184, 300); finger(90, false, 0, 0);
  int x0, y0, x1, y1; box(&x0, &y0, &x1, &y1); assert(x1 > x0 && y1 > y0);
  assert(x0 > 184 - 80 && x1 < 184 + 80 && y0 > 300 - 150 && y1 < 300 + 60);
  unsigned long early = mask_sum(); finger(300, false, 0, 0); unsigned long later = mask_sum(); assert(later > early);  /* they come loose one after another */
  finger(800, false, 0, 0); { int a0, b0, a1, b1; box(&a0, &b0, &a1, &b1); assert(a1 > a0 && b0 < y0 - 10); }
  finger(1600, false, 0, 0); assert(mask_sum() == 0);                                            /* and nothing stays */
  /* The same moment is the same picture, however it was reached; a hold streams more than a tap. */
  fresh(); finger(30, true, 100, 260); home_ui a = f; finger(600, false, 0, 0);
  static sp_deep_sprite keep[SP_DEEP_SPRITES]; int kept = sp_deep_sprite_n; assert(kept > 4); memcpy(keep, sp_deep_sprites, (size_t)kept * sizeof *keep);
  f = a; for (int k = 0; k < 10; k++) finger(60, false, 0, 0); assert(same_sprites(keep, kept));
  f = a; finger(1500, false, 0, 0); int tap = sp_deep_sprite_n;
  fresh(); for (int k = 0; k < 25; k++) finger(60, true, 100, 260);
  printf("after 1.5 s: tap %d, hold %d bubbles\n", tap, sp_deep_sprite_n);
  assert(sp_deep_sprite_n > tap && sp_deep_sprite_n <= 16);      /* more, but never a tangle of rims */
  /* A long drag never re-bursts its oldest point: from frame to frame at most a few bubbles come or go. */
  fresh(); int most = 0, before = 0;
  for (int k = 0; k < 90; k++) {
    int x = 184 + (int)(100 * cosf(k * .2f)), y = 240 + (int)(100 * sinf(k * .2f)); finger(20, true, x, y);
    sparkles_state *c = &f.input.scene; int n = 0; float now = c->time;
    sp_deep_sprite_n = 0; n = sp_deep_fizz(c, now); assert(n <= SP_DEEP_FIZZ_MAX);
    if (k > 45 && abs(n - before) > most) most = abs(n - before);
    before = n;
  }
  printf("drag: %d bubbles, at most %d come or go per frame\n", before, most); assert(before > 6 && before <= 30 && most <= 4);
  /* A stroke longer than the ring: the oldest point left in it is not a new touch, so it brings one bubble at most. */
  { sparkles_state c = {0}; c.trail_count = SP_TRAIL_MAX; c.trail_next = 5;
    for (int i = 0; i < SP_TRAIL_MAX; i++) c.trail[(5 + i) % SP_TRAIL_MAX] = (sp_trail_particle){100 + i, 300, i ? 99.f : 10.f};
    sp_deep_sprite_n = 0; assert(sp_deep_fizz(&c, 10.72f) <= 1);
    c.trail_count = 1; c.trail_next = 6; assert(sp_deep_fizz(&c, 10.72f) == 8); }           /* a touch with nothing before it does burst */
  /* A tap is seen at once: a quarter of a second on, a large bubble is just above the finger. */
  fresh(); finger(30, true, 184, 300); finger(230, false, 0, 0);
  { int big = 0; for (int i = 0; i < sp_deep_sprite_n; i++) { const sp_deep_sprite *b = &sp_deep_sprites[i]; big += b->R > 40 && b->amp > .95f && fabsf(b->cx - 184) < 20 && b->cy < 300 - 40 && b->cy > 300 - 90; }
    assert(big == 1 && mask_sum() > 1500); }
  /* Room for each other: hardly any two clearly visible ones cross rims, in a tap, a hold and a drag. */
  { int pairs = 0, crossed = 0;
    for (int how = 0; how < 3; how++) { fresh();
      for (int k = 0; k < 40; k++) {
        finger(60, how ? true : k == 0, how == 2 ? 184 + (int)(90 * cosf(k * .3f)) : 184, 300);
        for (int i = 0; i < sp_deep_sprite_n; i++) for (int j = 0; j < i; j++) { const sp_deep_sprite *a1 = &sp_deep_sprites[i], *b = &sp_deep_sprites[j];
          if (a1->amp < .5f || b->amp < .5f) continue;
          pairs++; crossed += hypotf(a1->cx - b->cx, a1->cy - b->cy) < (a1->R + b->R) * .95f; } } }
    printf("rims crossed: %d of %d pairs\n", crossed, pairs); assert(pairs > 500 && crossed * 50 < pairs); }
  /* And room for the sessions: a finger dragged through working ones hardly ever puts a bubble across their rims. */
  { int pairs = 0, crossed = 0; fresh();
    f.live.count = 6; f.live.level = 2; for (int i = 0; i < 6; i++) f.live.ids[i] = (uint64_t)(i + 1) * 0x1234567ull + 77;
    for (int k = 0; k < 60; k++) finger(60, false, 0, 0);
    for (int k = 0; k < 120; k++) {
      finger(60, true, 184 + (int)(130 * cosf(k * .11f)), 250 + (int)(110 * sinf(k * .17f)));
      for (int i = 0; i < sp_deep_sprite_n; i++) for (int j = 0; j < sp_deep_sprite_n; j++) { const sp_deep_sprite *big = &sp_deep_sprites[i], *b = &sp_deep_sprites[j];
        if (big->R <= SP_DEEP_FIZZ_BIG || b->R > SP_DEEP_FIZZ_BIG || big->amp < .5f || b->amp < .5f) continue;   /* a working session and anything smaller */
        float d = hypotf(big->cx - b->cx, big->cy - b->cy);
        pairs++; crossed += d < (big->R + b->R) * .95f; } }
    printf("session rims crossed: %d of %d pairs\n", crossed, pairs); assert(pairs > 500 && crossed * 1000 < pairs); }
  /* Sizes: the cloud is smaller than any session, the few large ones smaller than a working one. */
  for (uint32_t k = 1; k < 4000; k++) assert(sp_deep_radius(sp_hash(k), 0, 1) > SP_DEEP_FIZZ_R && sp_deep_radius(sp_hash(k), 1, 1) > SP_DEEP_FIZZ_BIG);
  puts("fizz: a tap, a hold and a drag stir bubbles that rise and are gone; same moment, same picture");
}
/* The outlines of the footage, each sampled over time: caps wider than high, arched on top, flat or hollow below; never
 * torn, always inside their own box and reach. */
static bool inside(const sp_deep_shape *h, const sp_deep_tone *full, float u, float v) { float dk; return sp_deep_shade(h, full, u, v, 0, -1, &dk) > 0; }
static void shapes(void) {
  int seen[SP_DEEP_KINDS] = {0}, hollow[SP_DEEP_KINDS] = {0}; static sp_deep_tone full[SP_DEEP_Q]; memset(full, 255, sizeof full); float widest = 0, flat = 9, tall = 0;
  for (uint32_t i = 1; i < 400; i++) {
    uint32_t k = sp_hash(i); int kind = sp_deep_kind(k); seen[kind]++; float least = 9, most = 0, base = 0;
    for (int q = 0; q < 12; q++) {
      sp_deep_shape h = sp_deep_shape_of(k, q * .7f, 24, 0, q & 1 ? 1 : 0, q % 3 * .3f); assert(h.kind == kind && h.ext > 1 && h.ext < 1.95f);
      assert(h.right < h.ext + .05f && h.bottom < h.ext + .05f && -h.left < h.ext + .05f && -h.top < h.ext + .05f); widest = fmaxf(widest, h.ext);
      sp_deep_shape far = h; far.ext += .3f;                         /* look past the reach, which would cut an open one off */
      for (int a = 0; a < 96; a++) { float c = cosf(a * .06545f), s1 = sinf(a * .06545f), r = 0; int pieces = 0; bool was = false;
        for (float t = 0; t <= h.ext + .25f; t += .02f) { bool in = inside(&far, full, t * c, t * s1); pieces += in && !was; was = in; if (in) r = t; }
        assert(pieces == 1 && r > .3f && r < h.ext && r * c < h.right && r * c > h.left && r * s1 < h.bottom && r * s1 > h.top); }
      /* upright and at rest: width to height, and the base under its middle against its lowest point */
      sp_deep_shape up = sp_deep_shape_of(k, q * .7f, 24, 0, 0, 0); up.c = 1; up.s = 0; up.ext = 2; float x0 = 9, x1 = -9, y0 = 9, y1 = -9, mid = 0;
      for (float v = -1.6f; v < 1.6f; v += .02f) for (float u = -1.6f; u < 1.6f; u += .02f) if (inside(&up, full, u, v)) {
        x0 = fminf(x0, u); x1 = fmaxf(x1, u); y0 = fminf(y0, v); y1 = fmaxf(y1, v); if (fabsf(u) < .011f) mid = v; }
      if (kind == SP_DEEP_PEAR || kind == SP_DEEP_OVAL) { int side[2] = {0}; for (float v = -1.6f; v < 1.6f; v += .02f) for (int e = 0; e < 2; e++) side[e] += inside(&up, full, e ? x1 * .7f : x0 * .7f, v);      /* how thick near either end */
        float thick = (float)(side[0] > side[1] ? side[0] : side[1]) / (float)(side[0] < side[1] ? side[0] : side[1]); assert(kind == SP_DEEP_PEAR ? thick > 1.35f : thick < 1.25f); }
      float ratio = (x1 - x0) / (y1 - y0); least = fminf(least, ratio); most = fmaxf(most, ratio); base += (y1 - mid) / 12;
      assert(fabsf(x0 + x1) < .3f && fabsf(y0 + y1) < .3f);          /* it is drawn round the place it was put */
    }
    assert(least > .92f && most < 2.8f && most > least * 1.05f);       /* never upright, a disc is the flattest, and it flaps */
    flat = fminf(flat, least); tall = fmaxf(tall, most); hollow[kind] += base > .06f;
    sp_deep_shape tiny = sp_deep_shape_of(k, 1, 3, 0, 0, 0); assert(tiny.bend == 0 && fabsf(sqrtf(tiny.id / tiny.ia) - 1.14f) < .2f && fabsf(sqrtf(tiny.iu / tiny.ia) - 1.09f) < .2f);   /* small ones stay round */
  }
  printf("shapes: %d caps, %d domes, %d beans, %d balls, %d ovals, %d discs, %d pears; %.2f to %.2f times as wide as high; reach %.2f\n", seen[0], seen[1], seen[2], seen[3], seen[4], seen[5], seen[6], flat, tall, widest);
  for (int q = 0; q < SP_DEEP_KINDS; q++) assert(seen[q] > 30);
  assert(hollow[SP_DEEP_BEAN] == seen[SP_DEEP_BEAN] && !hollow[SP_DEEP_BALL] && !hollow[SP_DEEP_OVAL]);
}

/* The frame is what a plain loop over every pixel and every bubble gives: blocks, rows and lists change nothing. */
static void plain_reference(void) {
  static uint16_t got[SPARKLES_PIXELS + 2], want[SPARKLES_PIXELS]; static const uint32_t bayer[4] = {0x05010400u, 0x03070206u, 0x04000501u, 0x02060307u};
  got[SPARKLES_PIXELS] = got[SPARKLES_PIXELS + 1] = 0xA5A5; int split = 0;
  for (uint32_t round = 0; round < 24; round++) {
    sp_deep_sprite_n = sp_deep_speck_n = 0; int n = round < 20 ? (int)round * 3 : SP_DEEP_SPRITES * 2;
    for (int i = 0; i < n; i++) {                                         /* anywhere, over every edge, any size */
      uint32_t k = sp_hash(round * 1000u + (uint32_t)i + 1); float R = 1 + 34 * sp_random(k) * sp_random(k + 1);
      sp_deep_shape h = sp_deep_shape_of(k, round * .37f, R, sp_random(k + 2) < .3f ? .7f : 0.f, sp_random(k + 3), sp_random(k + 7));
      sp_deep_put(-50 + 468 * sp_random(k + 4), -50 + 548 * sp_random(k + 5), R, .1f + sp_random(k + 6), &h, SP_DEEP_SUN_X, SP_DEEP_SUN_Y); }
    assert(sp_deep_sprite_n <= SP_DEEP_SPRITES);
    if (n > SP_DEEP_SPRITES) assert(sp_deep_sprite_n == SP_DEEP_SPRITES);      /* full, and not one more */
    sp_deep_compose(got, SPARKLES_W);
    static int order[SP_DEEP_SPRITES]; int m = 0;                       /* drawn from the highest top edge down, then as noted */
    for (int y = 0; y < SPARKLES_H; y++) for (int i = 0; i < sp_deep_sprite_n; i++) if (sp_deep_sprites[i].y0 == y) order[m++] = i;
    assert(m == sp_deep_sprite_n);
    for (int y = 0; y < SPARKLES_H; y++) for (int x = 0; x < SPARKLES_W; x++) {
      const uint8_t *top = sp_deep_grid + (y >> 2) * SP_DEEP_W, *below = top + ((y >> 1) & 1) * SP_DEEP_W; int c = x >> 2;
      unsigned left = (unsigned)top[c] + below[c], v = (x >> 1) & 1 ? (left + top[c + 1] + below[c + 1]) >> 2 : left >> 1;
      uint8_t p = (uint8_t)v;
      for (int i = 0; i < m; i++) { const sp_deep_sprite *b = &sp_deep_sprites[order[i]]; int xa, xb;
        if (!sp_deep_span(b, y, &xa, &xb) || x < xa || x > xb) continue;
        float u = ((float)xa + .5f - b->cx) * b->inv; for (int q = xa; q < x; q++) u += b->inv;      /* the same running sum */
        float dark, l = sp_deep_shade(&b->h, b->look, u, ((float)y + .5f - b->cy) * b->inv, b->sx, b->sy, &dark) * b->amp;
        if (l <= 0 && dark <= 0) continue;
        int t = p, a = l >= 255 ? 255 : (int)l; t -= (t * (int)(dark * b->amp)) >> 8; t += ((255 - t) * a + 128) >> 8; assert(t >= 0 && t <= 255); p = (uint8_t)t; }
      want[y * SPARKLES_W + x] = sp_deep_pal[p + ((bayer[(y >> 1) & 3] >> (((x >> 1) & 3) * 8)) & 7)];
    }
    for (int i = 0; i < SPARKLES_PIXELS; i++) if (got[i] != want[i]) { printf("round %u: pixel %d,%d is %04x, plain %04x\n", round, i % SPARKLES_W, i / SPARKLES_W, got[i], want[i]); assert(0); }
    if (round == 9) for (int y = 0; y < SPARKLES_H; y += 2) for (int x = 0; x < SPARKLES_W; x += 2) { const uint16_t *c = got + y * SPARKLES_W + x; split += c[0] != c[1] || c[0] != c[SPARKLES_W]; }
    assert(got[SPARKLES_PIXELS] == 0xA5A5 && got[SPARKLES_PIXELS + 1] == 0xA5A5);
  }
  printf("compose == plain loop; %d cells hold detail finer than 2 px\n", split); assert(split > 1000);
  sp_deep_sprite_n = 0; sp_deep_shape h = sp_deep_shape_of(1, 0, 9, 0, 0, 0);
  sp_deep_put(NAN, 9, 9, 1, &h, 0, 0); sp_deep_put(9, NAN, 9, 1, &h, 0, 0); sp_deep_put(9, 9, NAN, 1, &h, 0, 0); sp_deep_put(9, 9, 9, NAN, &h, 0, 0); sp_deep_put(-99, 9, 9, 1, &h, 0, 0);
  assert(!sp_deep_sprite_n);
}
/* An air bubble as in the footage: a thin bright line on top, a dark band inside it, broad and out to the edge on the
 * sides and along the base; the inside about as bright as the water on average, with patches brighter and darker. */
static void glass(void) {
  for (float R = 16; R <= 60; R += 4) for (uint32_t k = 1; k < 40; k++) {
    sp_deep_shape h = sp_deep_shape_of(sp_hash(k), 3, R, 0, 0, 0); const sp_deep_tone *look = sp_deep_look(R); const int water = 130;
    float top = 0, band = 255, side = 255, base = 255, sum = 0, low = 255, high = 0, rim = 0; int n = 0;
    for (float v = -1.7f; v < 1.7f; v += .02f) for (float u = -1.7f; u < 1.7f; u += .02f) {
      float U = u * h.c + v * h.s, V = v * h.c - u * h.s + h.lift, W = V - U * U * (h.bend + h.skew * U), P = U * U * h.ia, Q = W * W * (W < 0 ? h.iu : h.id) * (1 + h.taper * U) * (1 + h.taper * U), q = P + Q - (W < 0 ? 0 : h.full) * P * Q; if (P > 1.2f || Q > 1.2f || q > 1.2f) continue;
      float dark, l = fminf(sp_deep_shade(&h, look, u, v, 0, -1, &dark), 255), p = water * (1 - dark / 256); assert(l >= 0 && dark >= 0 && dark <= 240); p += (255 - p) * l / 255;
      float e = sqrtf(q);
      if (e < .55f) { sum += p; n++; low = fminf(low, p); high = fmaxf(high, p); }
      else if (fabsf(U) < .15f && W < 0) { if (e > .85f) { top = fmaxf(top, p); } if (e > .70f && e < .95f) band = fminf(band, p); }
      else if (fabsf(W) < .1f) side = fminf(side, p);
      else if (fabsf(U) < .3f && W > 0) base = fminf(base, p);
    }
    for (float e = .88f; e < 1.12f; e += .002f) {                     /* one walk across the line at the very top, in px */
      float V = -e / sqrtf(h.iu) - h.lift, dark, l = fminf(sp_deep_shade(&h, look, -V * h.s, V * h.c, 0, -1, &dark), 255), p = water * (1 - dark / 256);
      rim += p + (255 - p) * l / 255 > 180 ? .002f / sqrtf(h.iu) * R : 0; }
    float mean = sum / n; assert(top > 205 && rim > .5f && rim < fmaxf(3, R * .12f) && band < 100 && side < 60 && base < 60);   /* the line is 5 to 8 % of the height in the footage */
    assert(mean > water * .8f && mean < water * 1.45f && high > mean + 25 && low < mean - 15);
  }
  puts("glass: a bright line on top, a dark band, broad below, clouds of light inside");
}

/* Is any of its outline in the picture? How much of it: 0 = just out, in px. */
static float in_sight(const sp_deep_bubble *b, float now, float r) {
  float x, y, a; sp_deep_place(b, now, r, &x, &y, &a); sp_deep_shape h = sp_deep_shape_of(b->form, now, r, 0, 0, sp_deep_lean(y) * b->work);
  return fminf(fminf(SPARKLES_W - (x + h.left * r), x + h.right * r), fminf(y + h.bottom * r, SPARKLES_H - (y + h.top * r)));
}
/* The way of the reference footage (measured from its frames): out of the cloud at the lower left, up to the top right
 * corner, about 30 degrees to the right of straight up, faster toward the top. Sessions and mist go the same way. */
static float speck_x(const sp_deep_speck *s) { int f = s->kind >> 4 & 3; return s->x - sp_deep_stamp_from[s->kind & 15][f] + f * .25f; }
static float speck_y(const sp_deep_speck *s) { int f = s->kind >> 6; return s->y - sp_deep_stamp_from[s->kind & 15][f] + f * .25f; }
static void flow(void) {
  assert(sp_deep_path(SPARKLES_H * .95f) < SPARKLES_W * .3f && sp_deep_path(0) > SPARKLES_W * .9f);
  for (float y = 0; y < SPARKLES_H; y += 1) assert(sp_deep_path(y) > sp_deep_path(y + 1) && sp_deep_lean(y) > .1f && sp_deep_lean(y) < .95f);
  sessions(5, 3); run(30);
  int outs = 0, steps = 0, right = 0; float dx = 0, dy = 0, slow = 0, fast = 0; int slow_n = 0, fast_n = 0, away[8] = {0}, longest = 0;
  for (int k = 0; k < 3000; k++) {
    sp_deep_bubble was[8]; unsigned n = sp_deep_n; assert(n == 8); memcpy(was, sp_deep_b, sizeof was); frame(.066f);
    for (unsigned i = 0; i < n; i++) { const sp_deep_bubble *a = &was[i], *b = &sp_deep_b[i]; assert(a->key == b->key);
      away[i] = in_sight(b, t0, sp_deep_size(b, t0, 1)) < 0 ? away[i] + 1 : 0;                              /* a session is never out of sight for long */
      longest = away[i] > longest ? away[i] : longest;
      if (b->work < .9f) { assert(b->y > SPARKLES_H * .45f); continue; }                  /* idle: stays in the cloud */
      if (b->y > a->y + 100) { outs++; assert((a->y < -30 || a->x > SPARKLES_W + 30) && a->y < SPARKLES_H * .35f && a->x > SPARKLES_W * .75f && b->y > SPARKLES_H * .7f && b->x < SPARKLES_W * .65f); continue; }
      assert(b->y <= a->y);                                                                /* never back down */
      if (a->y > 0 && a->y < SPARKLES_H * .75f) { steps++; right += b->x >= a->x; dx += b->x - a->x; dy += a->y - b->y; }
      float v = (a->y - b->y) / .066f;
      if (a->y > SPARKLES_H * .7f) { slow += v; slow_n++; } else if (a->y > 0 && a->y < SPARKLES_H * .2f) { fast += v; fast_n++; } }
  }
  float angle = atan2f(dx, dy) * 57.3f; slow /= slow_n; fast /= fast_n;
  printf("sessions: %d trips, %.0f degrees to the right, %.0f px/s at the bottom, %.0f at the top, %d%% of steps to the right, out of sight %.1f s at most\n", outs, angle, slow, fast, right * 100 / steps, longest * .066f);
  assert(longest * .066f < 2);
  assert(outs > 20 && angle > 24 && angle < 40 && fast > slow * 1.5f && right * 100 > steps * 85);
  /* The mist: a cloud low on the left, the stream along the path; matched from one moment to the next it goes up and right. */
  static sp_deep_speck one[SP_DEEP_SPECKS]; const sp_deep_view page = {0, 0, 1, 1, 1, 1}; int up = 0, seen = 0, low = 0, low_left = 0, high = 0, high_right = 0;
  for (int q = 0; q < 40; q++) {
    float now = 100 + q * 7.3f; sp_deep_mist(&page, now, 1, 1, 1); int n = sp_deep_speck_n; memcpy(one, sp_deep_specks, sizeof one); sp_deep_mist(&page, now + .1f, 1, 1, 1);
    assert(n > 500 && n <= SP_DEEP_SPECKS);
    for (int i = 0; i < n; i++) { float x = speck_x(&one[i]), y = speck_y(&one[i]);
      if (y > SPARKLES_H * .55f) { low++; low_left += x < SPARKLES_W * .5f; }
      if (y > SPARKLES_H * .4f) continue;
      high++; high_right += x > SPARKLES_W * .6f;
      int near = 0, to = -1; for (int j = 0; j < sp_deep_speck_n; j++) if (fabsf(speck_x(&sp_deep_specks[j]) - x) < 5 && fabsf(speck_y(&sp_deep_specks[j]) - y) < 5) { near++; to = j; }
      if (near == 1) { seen++; up += speck_y(&sp_deep_specks[to]) < y && speck_x(&sp_deep_specks[to]) > x; } }
  }
  printf("mist: %d%% of the low ones left, %d%% of the high ones right, %d of %d go up and right\n", low_left * 100 / low, high_right * 100 / high, up, seen);
  assert(low_left * 100 > low * 65 && high_right * 100 > high * 88 && seen > 500 && up * 100 > seen * 90);
  /* Full with a working session, thin with idle ones, none without. */
  sp_deep_mist(&page, 50, 1, 1, 1); int full = sp_deep_speck_n; sp_deep_mist(&page, 50, .3f, 1, 1); int thin = sp_deep_speck_n; sp_deep_mist(&page, 50, 0, 1, 1);
  assert(thin > 50 && thin * 2 < full && sp_deep_speck_n == 0);
  sessions(0, 2); run(4); assert(sp_deep_speck_n > 50 && sp_deep_speck_n * 2 < full); sessions(0, 0); run(2); assert(sp_deep_speck_n == 0 && mask_sum() == 0);
}
/* Sessions stay countable: over five minutes their rims hardly ever cross. */
static void apart(void) {
  static const int cases[][2] = {{2, 0}, {5, 3}, {8, 6}};
  for (unsigned c = 0; c < 3; c++) { int n = cases[c][0] + cases[c][1]; long pairs = 0, crossed = 0; sessions(cases[c][0], cases[c][1]); sp_deep_time = -1;
    for (int k = 0; k < 4500; k++) { t0 += .066f; sp_deep_step(s.live.ids, (const uint8_t *)s.live.idle, (unsigned)n, t0, sp_deep_crowd((unsigned)n));
      float x[16], y[16], r[16], a;
      for (int i = 0; i < n; i++) { r[i] = sp_deep_size(&sp_deep_b[i], t0, sp_deep_crowd((unsigned)n)); sp_deep_place(&sp_deep_b[i], t0, r[i], &x[i], &y[i], &a);
        for (int j = 0; j < i; j++) { pairs++; crossed += hypotf(x[i] - x[j], y[i] - y[j]) < .85f * (r[i] + r[j]); } } }
    printf("%d working, %d idle: %ld of %ld pairs clearly cross\n", cases[c][0], cases[c][1], crossed, pairs); assert(crossed * 200 < pairs); }
}
/* Specks: the frame is what a plain loop draws, over every edge, and nothing else is touched. */
static void specks(void) {
  static uint16_t got[SPARKLES_PIXELS + 2], want[SPARKLES_PIXELS]; const uint16_t silver = sp_pack_lcd(243, 250, 255); got[SPARKLES_PIXELS] = got[SPARKLES_PIXELS + 1] = 0xA5A5;
  for (uint32_t round = 0; round < 6; round++) {
    sp_deep_sprite_n = sp_deep_speck_n = 0;
    for (uint32_t i = 0; i < SP_DEEP_SPECKS * 5 / 4 + 200; i++) { uint32_t k = sp_hash(round * 5000u + i + 1);
      sp_deep_dot(-14 + 396 * sp_random(k), -14 + 476 * sp_random(k + 1), 6 * sp_random(k + 2), sp_random(k + 3) < .1f ? (int)(2.99f * sp_random(k + 4)) : -1, sp_random(k + 5) * 1.2f); }
    assert(sp_deep_speck_n == SP_DEEP_SPECKS); int n = sp_deep_speck_n;                     /* full, and not one more */
    sp_deep_compose(got, SPARKLES_W); sp_deep_speck_n = 0; sp_deep_compose(want, SPARKLES_W); sp_deep_speck_n = n;
    for (int top = 0; top < SPARKLES_H; top++) for (int i = 0; i < n; i++) if (sp_deep_dot_top(&sp_deep_specks[i]) == top)
      for (int y = top; y < SPARKLES_H && y <= sp_deep_dot_end(&sp_deep_specks[i]); y++) sp_deep_dot_row(&sp_deep_specks[i], y, want + y * SPARKLES_W, silver, NULL, NULL);
    assert(!memcmp(got, want, sizeof want) && got[SPARKLES_PIXELS] == 0xA5A5 && got[SPARKLES_PIXELS + 1] == 0xA5A5);
  }
  sp_deep_speck_n = 0; sp_deep_dot(NAN, 9, 2, -1, 1); sp_deep_dot(9, NAN, 2, -1, 1); sp_deep_dot(9, 9, 2, -1, 0); sp_deep_dot(1e9f, 9, 2, -1, 1); sp_deep_dot(99, 99, NAN, -1, 1); sp_deep_dot(99, 99, -1, -1, 1); sp_deep_dot(99, 99, 2, -1, NAN); assert(!sp_deep_speck_n);
  sp_deep_dot(99, 99, 2, 9, 1); assert(sp_deep_speck_n == 1 && (sp_deep_specks[0].kind & 15) <= 10); sp_deep_speck_n = 0;             /* softer than the softest stamp */
  /* a point of light when tiny; larger ones are brighter at the rim than in the middle, with a dark line round them */
  const int8_t *tiny = sp_deep_stamp + sp_deep_stamp_at[0], *ring = sp_deep_stamp + sp_deep_stamp_at[7]; int w = sp_deep_stamp_w[0], v = sp_deep_stamp_w[7], best = 0, least = 0, brightest = 0;
  for (int q = 0; q < 16; q++) { int top = 0; for (int i = 0; i < w * w; i++) top = tiny[q * w * w + i] > top ? tiny[q * w * w + i] : top; assert(top > 80); brightest = top > brightest ? top : brightest; }
  for (int i = 0; i < v * v; i++) { best = ring[i] > best ? ring[i] : best; least = ring[i] < least ? ring[i] : least; }
  int middle = ring[-sp_deep_stamp_from[7][0] * (v + 1)]; assert(brightest > 115 && middle > 0 && best > middle * 3 / 2 && least < -20);
  /* wherever in a pixel it sits, it is drawn there: its light balances on the spot it was put, and no edge is cut off */
  for (int kind = 0; kind < SP_DEEP_STAMPS; kind++) for (int q = 0; q < 16; q++) {
    float px = 100 + (q & 3) * .25f, py = 80 + (q >> 2) * .25f, sum = 0, mx = 0, my = 0; sp_deep_speck_n = 0; sp_deep_dot(px, py, 1 + kind * .5f, kind > 7 ? kind - 8 : -1, 1);
    const sp_deep_speck *s1 = sp_deep_specks; int side = sp_deep_stamp_w[kind]; const int8_t *p = sp_deep_stamp + sp_deep_stamp_at[kind] + (s1->kind >> 4) * side * side;
    assert(sp_deep_speck_n == 1 && (s1->kind & 15) == kind && speck_x(s1) == px && speck_y(s1) == py);
    for (int y = 0; y < side; y++) for (int x = 0; x < side; x++) if (p[y * side + x] > 0) { float l = p[y * side + x]; sum += l; mx += l * (s1->x + x + .5f); my += l * (s1->y + y + .5f); }
    assert(fabsf(mx / sum - px) < .13f && fabsf(my / sum - py) < .13f); }
  sp_deep_speck_n = 0;
}

/* The bubble at the finger: there at once, above the fingertip, along with it, away when let go, gone in time. */
static sp_deep_held held[SP_PRESSES];
static int holds(void) { return sp_deep_hold(&f.input.scene, f.input.scene.time, held); }
static void hold(void) {
  fresh(); assert(holds() == 0);
  finger(60, true, 184, 300); assert(holds() == 1 && held[0].a > .8f && held[0].r > 15 && fabsf(held[0].x - 184) < 2 && fabsf(held[0].y - 300) < 30);
  finger(300, true, 184, 300); holds(); float r = held[0].r; assert(r > 45 && held[0].y + r * .5f < 300 - 45);                /* clear of the fingertip: it hides about 45 px above the contact */
  finger(1700, true, 184, 300); assert(holds() == 1 && held[0].r > r + 6 && held[0].r < 64 && held[0].a == 1);                 /* grows a little while held, and stays */
  finger(5000, true, 184, 300); assert(holds() == 1 && held[0].a == 1);
  for (int k = 0; k < 40; k++) finger(20, true, 184 - 2 * k, 300 - k);
  finger(300, true, 106, 261); holds(); assert(fabsf(held[0].x - 106) < 4 && fabsf(held[0].y - 181) < 4);                       /* follows */
  /* let go: up and to the right, faster than the stream, never back, and gone */
  float x = held[0].x, y = held[0].y, y0 = y; int n = 0;
  while (finger(30, false, 0, 0), holds()) { assert(held[0].y <= y + .01f && held[0].x > x - 6); x = held[0].x; y = held[0].y; n++; }
  assert(y < y0 - 150 && x > 106 + 30 && n > 60 && n < 80); finger(400, false, 0, 0); assert(mask_sum() == 0);
  /* wherever the finger is, the bubble is in the picture and mostly beside or above it */
  for (int gy = 6; gy < SPARKLES_H; gy += 40) for (int gx = 6; gx < SPARKLES_W; gx += 50) { fresh(); finger(700, true, gx, gy); assert(holds() == 1);
    assert(held[0].x > held[0].r && held[0].x < SPARKLES_W - held[0].r && held[0].y > held[0].r * .8f && held[0].y < SPARKLES_H);
    assert(hypotf(held[0].x - gx, held[0].y - gy) > 60); }
  /* three quick taps: three bubbles; a fourth takes the place of the oldest */
  fresh(); for (int k = 0; k < 3; k++) { finger(40, true, 80 + 100 * k, 380); finger(160, false, 0, 0); } assert(holds() == 3);
  finger(40, true, 184, 200); assert(holds() == 3); finger(4000, false, 0, 0); assert(holds() == 0);
}

/* ---- a session's bubble at the finger ---- */
static void fresh_deep(void) { sp_deep_time = -1; sp_deep_n = 0; }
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
      finger(40, true, (int)x, (int)y); finger(20, false, 0, 0); assert(holds() == 0); b = bubble(f.live.ids[i]); assert(b->sr > r * 1.15f);          /* at once */
      float big = 0; for (int k = 0; k < 14; k++) { finger(60, false, 0, 0); big = fmaxf(big, bubble(f.live.ids[i])->sr); assert(holds() == 0 && open_bubbles() == (unsigned)(w + d)); }
      least = fminf(least, big / r); most = fmaxf(most, big); assert(big >= 38 && big < 62 && big > r * 1.4f);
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
  open_f(0, 2, 60); { const sp_deep_bubble *b = bubble(f.live.ids[1]); int x = (int)b->sx, y = (int)b->sy; finger(400, true, x, y); finger(60, true, x, y); assert(large(30) == 1);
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
 * stays under the large bubble, and they stay apart. */
static void aside(void) {
  /* One alone, a large bubble coming at it from every side: it ends clear of it and inside, in the corners too, by the shortest way. */
  for (int from = 0; from < 24; from++) for (int spot = 0; spot < 9; spot++) { const float r = 20, reach_ = 26, a = from * .2618f; float x = (float[]){40, 184, 328}[spot % 3], y = (float[]){40, 224, 400}[spot / 3];
    const sp_deep_box box = {r * 1.36f + 3, SPARKLES_W - r * 1.36f - 3, r * .95f + 4, SPARKLES_H - r * .8f};
    sp_deep_block o = {x + 110 * cosf(a), y + 110 * sinf(a), 60};
    for (int k = 0; k < 20; k++) { if (k < 14) { o.x -= cosf(a) * 5; o.y -= sinf(a) * 5; } float x0 = x, y0 = y, near = 1e9f; sp_deep_yield(&x, &y, &o, reach_, &box, false);
      for (float v = box.top; v <= box.low; v += 4) for (float u = box.lo; u <= box.hi; u += 4) if (hypotf(u - o.x, v - o.y) >= reach_ + o.r) near = fminf(near, hypotf(u - x0, v - y0));
      assert(x >= box.lo && x <= box.hi && y >= box.top && y <= box.low && hypotf(x - o.x, y - o.y) > reach_ + o.r - .1f && hypotf(x - x0, y - y0) < near + 4); } }
  static const int cases[][2] = {{2, 1}, {4, 2}, {7, 3}, {14, 6}};
  for (int c = 0; c < 4; c++) { int n = cases[c][0] + cases[c][1]; float jump = 0, jump_held = 0; long pairs[2] = {0}, close[2] = {0}, cut[2] = {0}, frames = 0, under = 0, near = 0;
    for (int touch = 0; touch < 2; touch++) for (int gy = 30; gy < SPARKLES_H; gy += 50) for (int gx = 20; gx < SPARKLES_W; gx += 82) {
      open_f(cases[c][0], cases[c][1], 30); float px0[32], py0[32], pr[32], po[32]; const int sweep = gy / 50 % 2;
      for (int i = 0; i < n; i++) pr[i] = 0;
      for (int k = 0; k < 45; k++) { int x = gx + (sweep ? 45 * k : 0); x %= 2 * SPARKLES_W - 2; if (x >= SPARKLES_W) x = 2 * SPARKLES_W - 2 - x;      /* to and fro, 750 px/s */
        finger(60, touch && k < 25, x, gy); assert(sp_deep_n == (unsigned)n); frames += touch; float now = f.input.scene.time; const int m = holds();
        for (int i = 0; i < n; i++) { const sp_deep_bubble *b = &sp_deep_b[i]; const sp_press *p = sp_deep_grip(&f.input.scene, b->key); bool down = p && p->up < 0;
          if (pr[i] > 0 && b->out == po[i]) { float d = hypotf(b->sx - px0[i], b->sy - py0[i]); if (down) jump_held = fmaxf(jump_held, d); else if (touch) jump = fmaxf(jump, d); }
          px0[i] = b->sx; py0[i] = b->sy; pr[i] = b->sr; po[i] = b->out;
          cut[touch] += now - b->out > 2 && (b->sx < b->sr * .8f || b->sy > SPARKLES_H - b->sr * .5f);                       /* off the left or the lower edge: no way of its own leads there */
          if (!sweep && k > 12 && k < 25 && !down) for (int j = 0; j < m; j++) { near++; under += hypotf(b->sx - held[j].x, b->sy - held[j].y) < .8f * (b->sr + held[j].r); }
          for (int j = 0; j < i; j++) { const sp_deep_bubble *o = &sp_deep_b[j]; pairs[touch]++; close[touch] += hypotf(b->sx - o->sx, b->sy - o->sy) < .75f * (b->sr + o->sr); } } } }
    printf("aside: %2d sessions: farthest move in a frame %.0f px, held %.0f px; clearly crossing %.2f%% of pairs, %.2f%% without a finger; under the finger's %ld of %ld; cut off %ld, %ld without\n", n, jump, jump_held, close[1] * 100. / pairs[1], close[0] * 100. / pairs[0], under, near, cut[1], cut[0]);
    assert(jump < 34 && jump_held < 60 && frames > 1000 && near > 300 && under == 0 && cut[1] <= cut[0] + frames * n / 2000);
    assert(close[1] * 100. / pairs[1] < close[0] * 100. / pairs[0] + 1.0); }
}
/* The same finger on a grid, held, dragged and tapping, at the pace of the board and slower. Each session stays one
 * countable bubble: no two sit on each other unless the finger itself drags one across, and none is away for longer. */
static void grid(void) {
  static const int counts[] = {3, 6, 10, 20}; float worst = 9, beside = 9, fast = 0; long dragged = 0, all = 0; int late = 0;
  for (int c = 0; c < 4; c++) for (int ms = 60; ms <= 100; ms += 40) { const int n = counts[c]; int away0 = 0;      /* away0: how long one is away on its usual round, over a minute without a finger */
    for (int mode = -1; mode < 3; mode++) for (int gy = 30; gy < SPARKLES_H; gy += mode < 0 ? 999 : 100) for (int gx = 20; gx < SPARKLES_W; gx += mode < 0 ? 999 : 105) {
      open_f(n - n / 3, n / 3, 40); int gone[32] = {0}; float px0[32], py0[32], po[32] = {0}; const int frames = (mode < 0 ? 60000 : 4800) / ms; float x = (float)gx, y = (float)gy, vx = .4f, vy = .25f;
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
            const sp_press *q = sp_deep_grip(&f.input.scene, o->key); float d = hypotf(b->sx - o->sx, b->sy - o->sy) / (b->sr + o->sr); all++;
            if (mine || (q && q->up < 0)) { dragged += d < .5f; if (mode == 0 && at > 700) beside = fminf(beside, d); } else if (d < worst) worst = d; } } } }
    assert(away0 > 300 && away0 < 1500); }
  printf("grid: closest pair %.2f of touching; beside one that is held %.2f; at most %.0f px/s; under a dragged one %ld of %ld pairs; out of sight at most %d ms longer than without a finger\n", worst, beside, fast, dragged, all, late);
  assert(worst > .8f && beside > .85f && fast < 520 && dragged * 2000 < all && late <= 300);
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
    finger(2500, !up, x, y); for (int k = 0; k < 10; k++) finger(60, !up, x, y);
    assert((sp_deep_caught_n == 1) == !up && holds() == 0); if (!up) assert(bubble(f.live.ids[1])->swell > .9f && large(38) == 1); }
}
/* An idle session's bubble stays in the cloud whatever the finger does, unless the finger takes that very bubble: pushed
 * up it would leave with the stream as if its session worked. A tap at the top of the picture does not reach them. */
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
  assert(watched > 100000 && far < 25 && off < 40 && fast < 520 && calm < 260);
}
/* A press that has a session, then others on open water while it is still remembered: the session follows none of them. */
static void later(void) {
  for (int more = 1; more < 8; more++) { open_f(0, 1, 50); const sp_deep_bubble *b = &sp_deep_b[0]; const int x = (int)b->sx, y = (int)b->sy, wx = x > 184 ? 30 : 330; finger(60, true, x, y); finger(60, false, 0, 0); assert(sp_deep_grip(&f.input.scene, b->key));
    for (int i = 0; i < more; i++) { finger(60, false, 0, 0); for (int k = 0; k < 8; k++) { finger(60, true, wx, 60); const sp_press *p = sp_deep_grip(&f.input.scene, b->key); assert((!p || p->up >= 0) && holds() >= 1); } } }
}
/* No two alike: with up to seven sessions every bubble is of another kind; and any two of the same kind still differ. */
static float common(uint32_t a, uint32_t b, const sp_deep_tone *full) {   /* how much of both outlines is shared, at the same size and place */
  sp_deep_shape p = sp_deep_shape_of(a, 0, 28, 0, 0, 0), q = sp_deep_shape_of(b, 0, 28, 0, 0, 0); int both = 0, any = 0;
  for (float v = -1.6f; v < 1.6f; v += .04f) for (float u = -1.6f; u < 1.6f; u += .04f) { bool x = inside(&p, full, u, v), y = inside(&q, full, u, v); both += x && y; any += x || y; }
  return (float)both / (float)any;
}
static void unlike(void) {
  static sp_deep_tone full[SP_DEEP_Q]; memset(full, 255, sizeof full); float mean = 0; int m = 0, alike = 0;
  for (int seed = 0; seed < 40; seed++) for (int n = 2; n <= 14; n += 3) { uint64_t ids[14]; for (int i = 0; i < n; i++) ids[i] = (uint64_t)(seed * 100 + i + 1) * 0x9E3779B97F4A7C15ull;
    sp_deep_time = -1; sp_deep_step(ids, NULL, (unsigned)n, 10, sp_deep_crowd((unsigned)n)); int used[SP_DEEP_KINDS] = {0}, top = 0; assert(sp_deep_n == (unsigned)n);
    for (int i = 0; i < n; i++) { int k = ++used[sp_deep_kind(sp_deep_b[i].form)]; top = k > top ? k : top; }
    assert(top == (n + SP_DEEP_KINDS - 1) / SP_DEEP_KINDS);
    if (n == 5 || n == 8) for (int i = 0; i < n; i++) for (int j = 0; j < i; j++) { float o = common(sp_deep_b[i].form, sp_deep_b[j].form, full); mean += o; m++; alike += o > .93f; }
    /* a later session takes a kind that is not there, and the others keep theirs */
    if (n < SP_DEEP_KINDS) { uint32_t was[14]; for (int i = 0; i < n; i++) was[i] = sp_deep_b[i].form; uint64_t more[15]; memcpy(more, ids, sizeof ids); more[n] = 4242u + (unsigned)seed;
      sp_deep_step(more, NULL, (unsigned)n + 1, 10.1f, 1); for (int i = 0; i < n; i++) assert(sp_deep_b[i].form == was[i]); assert(!used[sp_deep_kind(sp_deep_b[n].form)]); } }
  printf("unlike: two bubbles of a page share %.0f%% of their outline, %d of %d pairs over 93%%\n", mean * 100 / m, alike, m); assert(mean / m < .84f && alike * 50 < m);
  sp_deep_time = -1; sp_deep_n = 0;
}

/* However many share the water, and whatever they switch to, no session is away for long. */
static void crowded(void) {
  static uint64_t ids[SP_DEEP_MAX]; static uint8_t idle[SP_DEEP_MAX]; static int away[SP_DEEP_MAX]; static float was[SP_DEEP_MAX], y0[SP_DEEP_MAX];
  const int many[] = {6, 10, 20, 40, 128};
  for (int m = 0; m < 10; m++) { int n = many[m / 2]; float crowd = sp_deep_crowd((unsigned)n), now = 50; long seen = 0, all = 0; int longest = 0, back = 0, early = 0; float cut = 0;
    memset(away, 0, sizeof away); memset(idle, 0, sizeof idle); sp_deep_time = -1; for (int i = 0; i < n; i++) ids[i] = (uint64_t)(i + 1) * 0x9E3779B97F4A7C15ull;
    for (int k = 0; k < 4000; k++) { now += .066f; if (m & 1) for (int i = 0; i < n; i++) if (sp_random(sp_hash((uint32_t)(k * 131 + i))) < .002f) idle[i] ^= 1;
      sp_deep_step(ids, idle, (unsigned)n, now, crowd); assert(sp_deep_n == (unsigned)n);
      for (int i = 0; i < n; i++) { const sp_deep_bubble *b = &sp_deep_b[i]; float r = sp_deep_size(b, now, crowd), in = in_sight(b, now, r);
        if (k && b->y > y0[i] + 60) { back++; early += was[i] > r * .6f; cut = fmaxf(cut, was[i] / r); } was[i] = in; y0[i] = b->y;                      /* it went back: how much was still to be seen? */
        bool out = in < 0; away[i] = out ? away[i] + 1 : 0; seen += !out; all++; if (away[i] > longest) longest = away[i]; } }
    printf("crowd: %3d sessions%s: %.1f%% in sight, away %.1f s at most, sent back %d times, %d of them more than .6 radii in sight (%.2f at most)\n", n, m & 1 ? ", some switching" : "", seen * 100. / all, longest * .066f, back, early, cut);
    assert(longest * .066f < 2 && seen * 100 > all * 94 && early * 50 <= back); }
  sp_deep_time = -1; sp_deep_n = 0;
}

int main(void) {
  s.page = SPARKLES; sp_deep_init();
  shapes(); glass();
  s.page = SPARKLES; home_sparkle_entry(&s); assert(s.input.scene.style == SP_DEEP);
  /* No session: water and light only, whatever the finger does. */
  sessions(0, 0); run(1); assert(open_bubbles() == 0 && mask_sum() == 0);
  assert(!sp_noise && !sp_mask);        /* Deep allocates neither the noise water nor the glint mask of Sea and Sunset */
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
  plain_reference(); specks(); flow(); apart();
  fizz(); hold(); grab(); aside(); grid(); cloud(); days(); later(); unlike(); crowded();
  /* Crossfades to and from the other styles draw. */
  for (int k = 0; k < SP_STYLES + 1; k++) { home_sparkle_style(&s, 1); run(.8f); }
  puts("sparkle_deep: one bubble per open session, new ones enter, closed ones pop, idle ones hover, no session = empty water: PASS");
  return 0;
}
