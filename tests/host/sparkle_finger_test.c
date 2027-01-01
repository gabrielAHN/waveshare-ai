/* What a finger makes on the water (sparkles_finger.h), in both styles, HOST SIMULATION ONLY: several at once, each of its
 * own size and shape, all of them moving from the moment they come, never more of them (by area) than the page drew
 * before, and gone a few seconds after the finger. A press on a session's own still takes that one. */
#include <assert.h>
#include <stdio.h>
#include "sparkles.h"

static uint16_t px[SPARKLES_PIXELS];
static sparkles_state s;
static uint64_t ids[16];
static uint8_t idle[16];
static float clock_ = 30; static double wall;   /* the scene's time when a page opens; wall: all seconds so far, never set back (a float would lose count after an hour) */
#define OLD_WORST (54.f * 54.f + 39 * 11.5f * 11.5f)   /* one full grown at the finger and 39 small ones on its way */

/* ---- what the page has of the finger's own, by key, over time ---- */
typedef struct { uint32_t k; double born, ct, w; float full, x0, y0, fx, fy, x, y, r, a, first_r, first_a, cx, cy, sx, sy; int kind, frames; bool gone; float at[4][2], far; } seen;
static seen log_[6000];
static int logged, frames_, still, popped, jumped, dashed, clumped, pairs;
static float most_area, fast_small, fast_large; static int n_small, n_large;
static int kind_of(const sp_own *o, int style) {
  if (style == SP_DEEP) { for (int i = 0; i < sp_deep_sprite_n; i++) if (sp_deep_sprites[i].cx == o->x && sp_deep_sprites[i].cy == o->y) return sp_deep_sprites[i].h.kind; return -1; }
  return (int)((o->k & 7) % SP_OWN_FORMS);                                          /* (looks() tells them apart) */
}
static float finger_x, finger_y;
/* Where it is drawn: Deep where it is, Sea riding the waves (and none found: it is not drawn, so it does not stand). */
static float sea_x, sea_y;
static void drawn(const sp_own *o, float *x, float *y) {
  *x = o->x; *y = o->y; sea_x = sea_y = -1e4f; if (s.style != SP_SEA) return;
  for (int i = 0; i < sp_sea_spark_n; i++) if (sp_sea->spark[i].own && sp_sea->spark[i].key == o->k) { sea_x = sp_sea->spark[i].x; sea_y = sp_sea->spark[i].y; } }
/* After every frame: note new ones (where and when they came, how large they grow), and check that each one moves,
 * grows in and fades out without a jump, and that none stands on another. */
static void watch(void) {
  float area = 0;
  for (unsigned i = 0; i < sp_own_n; i++) {
    const sp_own *o = &sp_owns[i]; if (o->age <= 0) continue;
    area += o->r * o->r; if (s.style == SP_SEA) assert(o->y >= o->r - .01f);          /* Sea has glass on top as well */
    int j = 0; while (j < logged && (log_[j].k != o->k || log_[j].gone)) j++;
    const float a = sp_own_alpha(o);
    if (j == logged) { assert(logged < 6000);
      log_[logged++] = (seen){.k = o->k, .born = wall - o->age, .full = o->full, .x0 = o->x, .y0 = o->y, .fx = finger_x, .fy = finger_y, .x = o->x, .y = o->y, .r = o->r, .a = a, .first_r = o->r, .first_a = a, .kind = kind_of(o, s.style), .frames = 1, .ct = wall, .w = wall};
      drawn(o, &log_[j].cx, &log_[j].cy); log_[j].sx = sea_x; log_[j].sy = sea_y;
      for (int q = 0; q < 4; q++) log_[j].at[q][0] = -1;
      continue; }
    seen *e = &log_[j]; const float dt = 1.f / 15;
    float dx, dy; drawn(o, &dx, &dy);
    e->far = fmaxf(e->far, fmaxf(hypotf(dx - e->cx, dy - e->cy), sea_x > -1e3f ? hypotf(sea_x - e->sx, sea_y - e->sy) : 0));
    if (wall - e->ct >= (s.style == SP_SEA ? 1.8f : .6f)) {                       /* nothing stands still (what is wedged goes out); on a sea a session's own light rests for up to 1.8 s */
      still += o->fade < 1 / SP_OWN_HURRY && e->far < 1.5f; e->far = 0; e->cx = dx; e->cy = dy; e->sx = sea_x; e->sy = sea_y; e->ct = wall; }
    if (fabsf(o->r - e->r) > .15f * e->full + 1.f || fabsf(a - e->a) > .34f) jumped++;   /* nor grows or fades by a jump */
    const float sec = wall - e->w, rise = (e->y - o->y) / sec; e->w = wall;
    dashed += hypotf(o->x - e->x, o->y - e->y) > 180 * sec || (s.style == SP_DEEP && o->age > 1.f + sec && rise > 46);   /* nor darts off; and its push once spent, it rises no faster than a session's, however large and whatever pushes it */
    if (s.style == SP_DEEP && o->age > .8f && o->age < 1.8f) { const float up = (e->y - o->y) / dt;      /* Deep: large ones rise faster than small ones */
      if (e->full <= 8.f) { fast_small += up; n_small++; } else if (e->full >= 17.f) { fast_large += up; n_large++; } }
    for (int q = 0; q < 4; q++) if (e->at[q][0] < 0 && o->age >= .3f * (q + 1)) { e->at[q][0] = o->x; e->at[q][1] = o->y; }
    e->x = o->x; e->y = o->y; e->r = o->r; e->a = a; e->frames++;
  }
  for (int j = 0; j < logged; j++) if (!log_[j].gone) {                          /* what is no longer there was faded out, or away over the top */
    bool there = false; for (unsigned i = 0; i < sp_own_n && !there; i++) there = sp_owns[i].k == log_[j].k;
    if (!there) { log_[j].gone = true; if (log_[j].a > .08f && (s.style == SP_SEA || log_[j].y + sp_own_seen(log_[j].r) > 1)) popped++; } }   /* (Sea's have no way out) */
  if (s.style == SP_DEEP) for (unsigned i = 0; i < sp_own_n; i++) for (unsigned j = 0; j < i; j++) {
    const sp_own *a = &sp_owns[i], *b = &sp_owns[j]; if (sp_own_alpha(a) < .5f || sp_own_alpha(b) < .5f) continue;
    pairs++; clumped += hypotf(a->x - b->x, a->y - b->y) < .8f * (a->r + b->r); }
  else for (int i = 0; i < sp_sea_spark_n; i++) for (int j = 0; j < i; j++) {     /* where and as large as they are drawn: two thirds of a light can be seen */
    const sp_sea_spark *a = &sp_sea->spark[i], *b = &sp_sea->spark[j]; if (!a->own || !b->own || a->amp < .5f || b->amp < .5f) continue;
    pairs++; clumped += hypotf(a->x - b->x, a->y - b->y) < .8f * .66f * (a->size + b->size); }
  assert(sp_own_n <= SP_OWN_MAX && area <= SP_OWN_AREA + .5f && SP_OWN_AREA < OLD_WORST);   /* the cost: never more than three quarters of the old worst case */
  if (s.style == SP_SEA) { float cost = 0; for (int i = 0; i < sp_sea_spark_n; i++) if (sp_sea->spark[i].own) { cost += sp_sea->spark[i].size * sp_sea->spark[i].size * 1.8f; assert(sp_sea->spark[i].size > 12.99f);
      for (unsigned j = 0; j < sp_own_n; j++) if (sp_owns[j].k == sp_sea->spark[i].key) assert(hypotf(sp_sea->spark[i].x - sp_owns[j].x, sp_sea->spark[i].y - sp_owns[j].y) < 18); }
    assert(cost <= SP_SEA_OWN * 1.001f); }   /* none a speck, on a full list either; and each is drawn where it is, but for the swell: the page's edge moves none onto another */   /* a pixel of one of these costs up to 1.8 of a session's */
  most_area = fmaxf(most_area, area); frames_++;
}
static void forget(void) { logged = frames_ = still = popped = jumped = dashed = clumped = pairs = 0; }

/* The limits below hold at any start time, not only at this run's: each stands clear of what 48 of them gave. */
/* A page that has just opened, in `style`, with `n` sessions. */
static void page(int style, unsigned n) {
  memset(&s, 0, sizeof s); clock_ += 20; s.time = clock_; s.style = s.style_from = style;
  for (unsigned i = 0; i < 16; i++) { ids[i] = (uint64_t)(i + 1) * 0x9E3779B97F4A7C15ull; idle[i] = i & 1; }
  s.bubble_ids = ids; s.bubble_idle = idle; s.bubble_count = n; forget();
  assert(sparkles_render_direct(&s, px, SPARKLES_PIXELS));
  for (int k = 0; k < 45; k++) { sparkles_advance(&s, 1.f / 15, 0, 0, 0); assert(sparkles_render_direct(&s, px, SPARKLES_PIXELS)); }
  assert(sp_own_n == 0);
}
static void touch(float dt, float x, float y, bool down) {
  wall += dt; if (down) { finger_x = x; finger_y = y; }
  sparkles_advance(&s, dt, x / (SPARKLES_W - 1) * 2 - 1, y / (SPARKLES_H - 1) * 2 - 1, down);
}
static void draw(void) { assert(sparkles_render_direct(&s, px, SPARKLES_PIXELS)); watch(); }
static void frame(float dt, float x, float y, bool down) { touch(dt, x, y, down); draw(); }
static void rest(float seconds, float fps) { for (int k = 0; k < (int)(seconds * fps + .5f); k++) frame(1 / fps, 0, 0, false); }
static int born_since(double t) { int n = 0;   /* (to a thousandth: the lights' ages are floats) */
  for (int j = 0; j < logged; j++) n += log_[j].born >= t - 1e-3; return n; }
static int by_birth(const void *a, const void *b) { const float x = ((const seen *)a)->born, y = ((const seen *)b)->born; return x < y ? -1 : x > y; }

/* A touch is answered at once: 0.15 s after the finger came down the first one can be seen. */
static void soon(int style) {
  page(style, 0);
  for (int k = 0; k < 15; k++) touch(.01f, 180, 220, true);
  draw(); float seen_ = 0; for (unsigned i = 0; i < sp_own_n; i++) seen_ = fmaxf(seen_, sp_own_alpha(&sp_owns[i]));
  assert(seen_ >= .3f);
  touch(.01f, 180, 220, false); rest(SP_OWN_LIFE + 1, 15);
}
/* A tap: 3 to 6 at once, round the fingertip, within about a quarter of a second, each its own way; the largest at least
 * 2.5 times the smallest; no two taps alike; a few seconds later nothing is left. Half of them too short for a frame. */
static void tap(int style) {
  int counts[7] = {0}; float last[6] = {0}; int last_n = 0, alike = 0, near_ = 0, all_ = 0, even = 0, same = 0, two = 0;
  for (int t = 0; t < 30; t++) {
    page(style, 0); const float x = 74 + (t % 6) * 44, y = 70 + (t / 6) * 80; const double at = wall + (t & 1 ? .02f : 1.f / 15);   /* when it is pressed (off the edges: there the glass turns them) */
    if (t & 1) { touch(.02f, x, y, true); touch(.03f, x, y, false); draw(); } else { frame(1.f / 15, x, y, true); frame(1.f / 15, x, y, false); }
    rest(1.6f, 15); const int n = logged; counts[n < 7 ? n : 6]++;
    assert(n >= 3 && n <= 6);
    float lo = 99, hi = 0, size[6]; double first = 1e9, late = 0;
    for (int j = 0; j < n; j++) { const seen *e = &log_[j]; lo = fminf(lo, e->full); hi = fmaxf(hi, e->full); first = fmin(first, e->born); late = fmax(late, e->born); size[j] = e->full;
      const float off = hypotf(e->x0 - x, e->y0 - y); near_ += off < 50; all_++; assert(off < 90);   /* round the fingertip, farther out only where there is no room */
      assert(e->first_a < .4f && e->first_r < .7f * e->full + 1); }                 /* grows in, never there at full size at once */
    even += hi < 2.5f * lo; assert(hi >= 1.5f * lo && first - at < .03f && late - first > .09f && late - first < .3f);   /* (the large one comes smaller where there is no room) */
    for (int j = 0; j < n; j++) for (int i = 0; i < j; i++) {                         /* each its own way */
      const seen *a = &log_[i], *b = &log_[j]; float apart = 0;                  /* their paths 0.3, 0.6, 0.9 and 1.2 s on */
      for (int q = 0; q < 4; q++) if (a->at[q][0] >= 0 && b->at[q][0] >= 0) apart = fmaxf(apart, hypotf((a->at[q][0] - a->x0) - (b->at[q][0] - b->x0), (a->at[q][1] - a->y0) - (b->at[q][1] - b->y0)));
      two++; same += a->at[1][0] < 0 || b->at[1][0] < 0 || apart <= 4; }
    for (int j = 1; j < n; j++) for (int i = j; i > 0 && size[i - 1] > size[i]; i--) { float q = size[i]; size[i] = size[i - 1]; size[i - 1] = q; }
    if (n == last_n) { float d = 0; for (int j = 0; j < n; j++) d += fabsf(size[j] - last[j]); alike += d < 1; }
    memcpy(last, size, sizeof size); last_n = n;
    rest(SP_OWN_LIFE, 15); assert(sp_own_n == 0);
    assert(still == 0 && jumped == 0 && popped == 0 && dashed == 0);
  }
  assert(near_ * 10 >= all_ * 7);
  int kinds = 0; for (int n = 3; n <= 6; n++) kinds += counts[n] > 0;
  printf("%s tap: 3 %d times, 4 %d, 5 %d, 6 %d; %d of 30 without a clearly larger one, %d of %d pairs go the same way, %d%% come within 50 px\n", style ? "Deep" : "Sea ", counts[3], counts[4], counts[5], counts[6], even, same, two, near_ * 100 / all_);
  assert(kinds >= 3 && alike == 0 && even <= 2 && same * 50 <= two);
}

/* A hold: after the tap's, one more every 0.12 to 0.25 s (Deep, where they all go up one way: to 0.33) for as long as the finger
 * stays, each of its own size and shape and away from the fingertip at once; now and then a clearly larger one, where there is
 * room for it. They keep clear of each other. */
static int sizes[3], held_pairs, held_clumped, held_big, on_tip, looked_tip;
static void hold(int style, float x, float y, float seconds, float fps) {
  page(style, 0); const double at = wall + 1 / fps;   /* when it is pressed (off the edges: there the glass turns them) */
  for (int k = 0; k < (int)(seconds * fps + .5f); k++) { frame(1 / fps, x, y, true);
    for (unsigned i = 0; i < sp_own_n; i++) { const sp_own *o = &sp_owns[i]; if (o->age > .6f) { looked_tip++; on_tip += hypotf(o->x - x, o->y - y) < .8f * o->r; } } }   /* none under the fingertip */
  frame(1 / fps, x, y, false); const double up = wall;
  rest(.5f, fps); assert(born_since(up + .002) == 0);                               /* nothing more once the finger is gone */
  qsort(log_, (size_t)logged, sizeof *log_, by_birth);
  int burst = 0, big = 0; float gap_lo = 9, gap_hi = 0;
  for (int j = 0; j < logged; j++) { const seen *e = &log_[j];
    if (e->born < at + .3f) { burst++; continue; }
    const float gap = e->born - log_[j - 1].born; gap_lo = fminf(gap_lo, gap); gap_hi = fmaxf(gap_hi, gap);
    big += e->full > 26.f;
    if (e->at[1][0] >= 0 && e->born + .6f < up) assert(hypotf(e->at[1][0] - e->fx, e->at[1][1] - e->fy) > .9f * e->full + 6); }   /* it leaves the finger at once */
  for (int j = 2; j < logged; j++) for (int b = 1; b < 3; b++) assert(log_[j].kind < 0 || log_[j].kind != log_[j - b].kind);   /* never the shape of the two before it */
  for (int j = 0; j < logged; j++) { const float f = log_[j].full; assert(f >= 5 && f <= 34.01f); sizes[f < 9 ? 0 : f < 17 ? 1 : 2]++; }
  for (float from = 0; from + 2 <= seconds; from += .5f) { int k[100] = {0}, n = 0;   /* at least three shapes in any two seconds */
    for (int j = 0; j < logged; j++) if (log_[j].born >= at + from && log_[j].born < at + from + 2 && log_[j].kind >= 0) n += !k[log_[j].kind]++;
    assert(n >= 3); }
  assert(burst >= 3 && burst <= 6 && gap_lo > .1f && gap_hi < (style == SP_DEEP ? .34f : .27f)); held_big += big;
  rest(SP_OWN_LIFE, fps); assert(sp_own_n == 0 && still == 0 && jumped == 0 && popped == 0 && dashed == 0);
  held_pairs += pairs; held_clumped += clumped;
}
static void holds(int style) {
  memset(sizes, 0, sizeof sizes); held_pairs = held_clumped = held_big = on_tip = looked_tip = 0; int count[3];
  for (int q = 0; q < 6; q++) { hold(style, 60 + q * 50, 140 + q * 50, 3, 15); if (q < 3) count[q] = logged; }
  const int all = sizes[0] + sizes[1] + sizes[2];
  printf("%s hold 3 s: %d, %d and %d of them; small %d%%, medium %d%%, large %d%%\n", style ? "Deep" : "Sea ", count[0], count[1], count[2], sizes[0] * 100 / all, sizes[1] * 100 / all, sizes[2] * 100 / all);
  for (int q = 0; q < 3; q++) assert(count[q] >= 12 && count[q] <= 30);
  assert(sizes[0] * 5 > all && sizes[0] * 9 < all * 5 && sizes[1] * 4 > all && sizes[1] * 9 < all * 5 && sizes[2] * 10 > all && sizes[2] * 5 < all * 2);
  /* by the time that passed, not by the frame */
  int n[3]; for (int q = 0; q < 3; q++) { hold(style, 184, 260, 3, (float[]){10, 15, 30}[q]); n[q] = logged; }
  printf("%s hold 3 s at 10, 15 and 30 frames a second: %d, %d and %d\n", style ? "Deep" : "Sea ", n[0], n[1], n[2]);
  assert(abs(n[0] - n[1]) <= 5 && abs(n[1] - n[2]) <= 5);
  printf("%s held: %d of %d visible pairs stand on each other (%.3f%%)\n", style ? "Deep" : "Sea ", held_clumped, held_pairs, 100.f * held_clumped / held_pairs);
  printf("%s held: %d of %d under the fingertip (%.3f%%); %d clearly larger ones\n", style ? "Deep" : "Sea ", on_tip, looked_tip, 100.f * on_tip / looked_tip, held_big);
  assert(held_clumped * 200 <= held_pairs && on_tip * 200 <= looked_tip && held_big >= 7 && held_big <= 27);   /* (nine holds of 3 s) */
  if (style == SP_DEEP) { printf("Deep: large ones rise %.0f px/s, small ones %.0f\n", fast_large / n_large, fast_small / n_small); assert(fast_large / n_large > 1.2f * fast_small / n_small && fast_large / n_large < 1.6f * fast_small / n_small);   /* (much faster, and they would run through the small ones) */ }
}

/* A drag: a livelier trail than a hold, of mixed sizes, that does not clump. */
static float way_x(float t) { return 184 + 130 * cosf(t); }
static float way_y(float t) { return 250 + 110 * sinf(t * 1.3f); }
static void drag(int style) {
  int n[2] = {0};
  for (int q = 0; q < 2; q++) { const float fps = q ? 40 : 15; int size[3] = {0}, met = 0, seen_ = 0;
    for (int way = 0; way < 5; way++) { page(style, 0);                                  /* (how many of one drag depends on the sizes it happens to get) */
      for (int k = 0; k < (int)(3 * fps); k++) { const float t = (float)k / fps * 2.f + way; frame(1 / fps, way_x(t), way_y(t), true); }
      frame(1 / fps, 0, 0, false); rest(SP_OWN_LIFE + .2f, fps); n[q] += logged; met += clumped; seen_ += pairs;
      int of[3] = {0}; for (int j = 0; j < logged; j++) { const float f = log_[j].full; of[f < 9 ? 0 : f < 17 ? 1 : 2]++; }
      for (int j = 0; j < 3; j++) size[j] += of[j];
      assert(logged >= 20 && of[0] >= 2 && of[1] >= 2 && of[2] >= 1 && sp_own_n == 0 && still == 0 && jumped == 0 && popped == 0 && dashed == 0); }
    printf("%s five drags of 3 s at %.0f frames a second: %d (%d small, %d medium, %d large); %d of %d visible pairs stand on each other (%.3f%%)\n", style ? "Deep" : "Sea ", fps, n[q], size[0], size[1], size[2], met, seen_, 100.f * met / seen_);
    assert(met * 100 < seen_); }
  assert(n[0] >= 5 * 24 && abs(n[0] - n[1]) * 6 <= n[0]);                              /* livelier: a hold gives 14 to 30 in 3 s; and by the time, not by the frame */
}

/* Whatever a finger does, the finger's own never cost more than the old worst case, the list is never over, and when it is
 * full a new one is still not refused: the oldest go faster, and fade out, none is cut off. */
static void budget(int style) {
  page(style, 0); uint32_t h = 11;
  for (int k = 0; k < 1200; k++) { h = sp_hash(h + 1); frame(1.f / 30, (float)((h >> 4 & 0xffff) % SPARKLES_W), (float)((h >> 16) % SPARKLES_H), (h & 15) != 0); }
  for (int k = 0; k < 60; k++) frame(1.f / 15, (float)(30 + k * 5), (float)(60 + (k * 37) % 330), k % 2 == 0);     /* a tap in every other frame */
  forget(); float gap = 0; double at = -1;
  for (int k = 0; k < 60; k++) { frame(1.f / 15, 184 + 100 * cosf(k * .1f), 240 + 80 * sinf(k * .13f), true);  /* then a hold that moves a little */
    for (int j = 0; j < logged; j++) if (log_[j].born > at) { if (at >= 0 && k > 4) gap = fmaxf(gap, log_[j].born - at); at = log_[j].born; } }
  printf("%s: at most %.0f px^2 of the finger's own (the old worst %.0f), a hold on a full list waits %.2f s at most\n", style ? "Deep" : "Sea ", most_area, OLD_WORST, gap);
  assert(gap < (style == SP_DEEP ? .34f : .27f) && popped == 0 && jumped == 0);
  frame(1.f / 15, 0, 0, false); rest(SP_OWN_LIFE + .2f, 15); assert(sp_own_n == 0);
  page(style, 0); for (int i = 0; i < 9; i++) sp_owns[i] = (sp_own){.x = 30 + 38 * i, .y = 200 + 20 * (i & 1), .px = 30 + 38 * i, .py = 200, .r = 34, .full = 34, .age = 1, .k = sp_hash(i) & ~7u};
  sp_own_n = 9; frame(1.f / 15, 0, 0, false); assert(sp_own_n == 9); rest(SP_OWN_LIFE, 15);   /* nine of the largest at once: watch() has the limit */
  /* eleven taps a second for eight seconds: whatever is to come does come, so each tap still gives its three or more, and
   * hardly any goes out at once to make room: they fade, faster the fuller it is */
  static uint32_t key[3000]; static signed char came[3000]; static float lit[3000]; int n = 0, lost = 0, cut = 0; h = 5;
  for (int q = 0; q < 720; q++) { if (q % 8 == 0) h = sp_hash(h + 1); touch(1.f / 90, (float)(20 + (h & 1023) % 328), (float)(60 + (h >> 10 & 1023) % 368), q % 8 < 4); if (q % 6) continue;
    draw();
    for (unsigned i = 0; i < sp_own_n; i++) { int j = n; while (--j >= 0 && key[j] != sp_owns[i].k) {} if (j < 0) { assert(n < 3000); key[n] = sp_owns[i].k; came[j = n++] = 0; } if (sp_owns[i].age > .1f) came[j] = 1;
      lit[j] = -sp_own_alpha(&sp_owns[i]) * (style == SP_SEA || sp_owns[i].y > 0); }   /* (negative: in this picture) */
    for (int j = 0; j < n; j++) if (lit[j] < 0) lit[j] = -lit[j]; else { cut += lit[j] > .35f; lit[j] = 0; }
    for (int j = 0; j < n; j++) if (!came[j]) { bool there = false; for (unsigned i = 0; i < sp_own_n; i++) there |= sp_owns[i].k == key[j]; if (!there) { came[j] = -1; lost++; } } }
  printf("%s: 90 taps in 8 s gave %d, %d of them gone before they came, %d at once\n", style ? "Deep" : "Sea ", n, lost, cut); assert(n >= 270 && lost == 0 && cut <= 2);
  rest(SP_OWN_LIFE + .5f, 15); assert(sp_own_n == 0);
}

/* At every edge and in every corner, alone and among eight sessions: none goes out at full strength, none jumps, darts off or
 * stands, and there too they keep clear of each other. */
static void edges(int style) {
  static const float at[12][2] = {{240, 22}, {184, 4}, {6, 6}, {361, 6}, {5, 220}, {362, 220}, {6, 441}, {361, 441}, {184, 443}, {120, 40}, {40, 30}, {328, 400}};
  for (unsigned n = 0; n < 9; n += 8) { int met = 0, looked = 0, made = 0, least = 99;
    for (int i = 0; i < 12; i++) { const float fps = (float[]){15, 10, 30}[i % 3]; page(style, n);
      for (int k = 0; k < (int)(4 * fps); k++) frame(1 / fps, at[i][0], at[i][1], true);
      frame(1 / fps, 0, 0, false); rest(SP_OWN_LIFE + .2f, fps); assert(sp_own_n == 0); met += clumped; looked += pairs; made += logged; if (logged < least) least = logged;
      if (popped || jumped || dashed || still) printf("%s at %.0f,%.0f, %u sessions, %.0f a second: of %d %d vanished, %d jumped, %d darted or rose too fast, %d stood\n", style ? "Deep" : "Sea ", at[i][0], at[i][1], n, fps, logged, popped, jumped, dashed, still);
      assert(popped == 0 && jumped == 0 && dashed == 0 && still == 0); }
    printf("%s at the edges, %u sessions: a hold of 4 s gives %d, %d at least; %d of %d visible pairs stand on each other (%.3f%%)\n", style ? "Deep" : "Sea ", n, made / 12, least, met, looked, 100.f * met / looked);
    assert(met * (style == SP_DEEP && n ? 300 : 600) <= looked && least >= 10 && made >= 12 * 13); }   /* (each at its full size: .3 % and more; Deep's sessions push some together) */          /* (each comes only as large as there is room for) */
  int few = 0; for (int i = 0; i < 24; i++) { page(style, 0); const float x = 20 + 14 * i, y = 4 + (i * 7) % 56; frame(1.f / 15, x, y, true);   /* taps along the top: rising ones start low enough to be seen */
    static uint32_t key[SP_OWN_MAX]; int in[SP_OWN_MAX] = {0}, n = 0, seen_ = 0;
    for (int k = 0; k < 12; k++) { frame(1.f / 15, 0, 0, false);
      for (unsigned q = 0; q < sp_own_n; q++) { int z = 0; while (z < n && key[z] != sp_owns[q].k) z++; if (z == n) key[n++] = sp_owns[q].k; in[z] += sp_own_alpha(&sp_owns[q]) > .5f && sp_owns[q].y > 0; } }
    for (int z = 0; z < n; z++) seen_ += in[z] >= 4;                                  /* a quarter of a second, its middle in the picture */
    if (seen_ < 3) printf("%s a tap at %.0f,%.0f: %d come, %d can be seen\n", style ? "Deep" : "Sea ", x, y, n, seen_);
    few += seen_ < 3; assert(logged >= 3 && seen_ >= 2);
    rest(SP_OWN_LIFE, 15); assert(popped == 0 && jumped == 0 && dashed == 0 && sp_own_n == 0); }
  printf("%s taps along the top: %d of 24 give fewer than three that can be seen\n", style ? "Deep" : "Sea ", few); assert(few <= 1);
}
/* Two or three quick taps on one spot by an edge or in a corner, where there is least room: each of theirs comes only as large as
 * there is room for, so they keep clear of each other there too. */
static void quick(int style) {
  int met = 0, looked = 0;
  for (int i = 0; i < 60; i++) { const float fps = (float[]){15, 24, 10, 40}[i % 4], u = sp_random(i * 7 + 1), v = 30 * sp_random(i * 7 + 2), x = i % 4 < 2 ? u * 367 : i % 4 == 2 ? v : 367 - v, y = i % 4 == 0 ? v : i % 4 == 1 ? 447 - v : u * 447;
    page(style, i % 3 * 4);
    for (int k = 0; k < (2 + i % 2) * (int)(.3f * fps); k++) frame(1 / fps, x, y, k % (int)(.3f * fps) < (int)(.1f * fps + .5f));
    frame(1 / fps, 0, 0, false); rest(SP_OWN_LIFE + .2f, fps); met += clumped; looked += pairs; assert(sp_own_n == 0 && popped == 0 && jumped == 0 && dashed == 0 && still == 0); }
  printf("%s quick taps by the edges: %d of %d visible pairs stand on each other (%.3f%%)\n", style ? "Deep" : "Sea ", met, looked, 100.f * met / looked); assert(met * 600 <= looked);
}
/* Sixteen sessions, and a finger by the side: what it makes there has nowhere to go, and still none of it stands. */
static void crowded(int style) {
  for (int i = 0; i < 8; i++) { page(style, 16); const float fps = i & 1 ? 40 : 10;
    for (int k = 0; k < (int)(4 * fps); k++) frame(1 / fps, i & 2 ? 362 : 6, i & 4 ? 220 : 380, true);
    frame(1 / fps, 0, 0, false); rest(SP_OWN_LIFE + .2f, fps);
    if (popped || jumped || dashed || still) printf("%s among 16 at %d,%d, %.0f a second: of %d %d vanished, %d jumped, %d darted or rose too fast, %d stood\n", style ? "Deep" : "Sea ", i & 2 ? 362 : 6, i & 4 ? 220 : 380, fps, logged, popped, jumped, dashed, still);
    assert(popped == 0 && jumped == 0 && dashed == 0 && still == 0); }
}
/* Among eight sessions some are pushed together where there is no room for both, between a session's and the glass: none stays
 * inside another, the smaller one goes out. */
static void pressed(int style) {
  float most = 0; int mx = 0, my = 0;
  for (int i = 0; i < 112 + 80; i++) { const int more = i - 112;                       /* everywhere; then where it is tightest, at eighty moments */
    const int x = more >= 0 ? (more & 1 ? 360 : 328) : (int[]){8, 40, 100, 184, 268, 328, 360}[i % 7], y = more >= 0 ? 120 : (int[]){8, 30, 60, 120, 224, 330, 400, 440}[i / 7 % 8];
    if (more >= 0) clock_ = 30 + more * 1.37f;
    page(style, 8);
    static struct { uint32_t a, b; float time; } in[400]; int n = 0;
    for (int k = 0; k < 75; k++) { frame(1.f / 15, x, y, i < 56 || more >= 0 ? k < 1 : k < 11 && k % 5 == 0);          /* one tap, then three */
      for (unsigned p = 0; p < sp_own_n; p++) for (unsigned q = 0; q < p; q++) { const sp_own *a = &sp_owns[p], *b = &sp_owns[q];
        if (sp_own_alpha(a) < .4f || sp_own_alpha(b) < .4f || hypotf(a->x - b->x, a->y - b->y) > .6f * (sp_own_seen(a->r) + sp_own_seen(b->r))) continue;
        int z = 0; while (z < n && !(in[z].a == a->k && in[z].b == b->k)) z++; if (z == n && n < 400) { in[n].a = a->k; in[n].b = b->k; in[n++].time = 0; }
        if (z < 400 && (in[z].time += 1.f / 15) > most) { most = in[z].time; mx = x; my = y; } } }
    rest(.4f, 15); forget(); }
  printf("%s among 8: one is inside another for %.2f s at most, at %d,%d\n", style ? "Deep" : "Sea ", most, mx, my); assert(most < 1);
}
/* A swipe to the other style: for a moment both are drawn, and what the finger has made moves over without a leap. Nor does any
 * of it go out at once, wherever it was: after a hold, and after a tap in the upper part, where Deep's leave and Sea's do not. */
static void switched(int from) {
  float most = 0, rose = 0, cut = 0; int seen_ = 0;
  for (int run = 0; run < 72; run++) { const float fps = (float[]){30, 15, 40}[run % 3], y = run < 12 ? 20 + run * 34.f : 6 + (run * 29) % 100; page(from, run % 4 * 4);
    static struct { uint32_t k; float x, y, a; } was[SP_OWN_MAX]; unsigned n = 0;
    if (run < 12) for (int k = 0; k < (int)(3 * fps); k++) frame(1 / fps, 300, y, true);
    else { frame(1 / fps, 20 + (run * 53) % 328, y, true); rest(.5f + (run % 7) * .22f, fps); }
    for (int k = 0; k < (int)(.2f * fps); k++) frame(1 / fps, 300 - 1000 * k / fps, y, true);
    for (int k = 0; k < (int)(1.5f * fps); k++) { touch(1 / fps, 0, 0, false); if (k == 1) { s.style_from = s.style; s.style = 1 - s.style; s.style_at = s.time; }
      assert(sparkles_render_direct(&s, px, SPARKLES_PIXELS)); const float w = sp_style_mix(&s, s.time) / 256.f;
      for (unsigned j = 0; j < n; j++) { unsigned i = 0; while (i < sp_own_n && sp_owns[i].k != was[j].k) i++;
        if (i == sp_own_n) { cut = fmaxf(cut, was[j].a); continue; }                       /* gone: as bright as it was in the picture before */
        const sp_own *o = &sp_owns[i]; float x, y_; drawn(o, &x, &y_); if (s.style == SP_SEA) { x = sea_x; y_ = sea_y; }
        if (k > 1 && sp_own_alpha(o) > .3f) { most = fmaxf(most, hypotf(x - was[j].x, y_ - was[j].y) * fps); seen_++; if (s.style == SP_DEEP && o->age > 1 + 1 / fps) rose = fmaxf(rose, (was[j].y - y_) * fps); } }
      n = sp_own_n; for (unsigned i = 0; i < n; i++) { const sp_own *o = &sp_owns[i]; was[i].k = o->k; drawn(o, &was[i].x, &was[i].y); if (s.style == SP_SEA) { was[i].x = sea_x; was[i].y = sea_y; }
        const float deep = o->y + 1.15f * o->r > 1, a = sp_own_alpha(o), now_ = s.style == SP_DEEP ? deep : 1, before = s.style_from == SP_DEEP ? deep : 1; was[i].a = a * fmaxf(now_ * w, before * (1 - w)); } }
    forget(); rest(SP_OWN_LIFE, 15); }
  printf("%s, %d looked at: what was made moves at most %.0f px/s as the style changes, rises %.0f; the brightest that goes out at once has %.2f of its light\n", from ? "Deep to Sea" : "Sea to Deep", seen_, most, rose, cut);
  assert(seen_ > 3000 && most < 210 && rose < 46 && cut < .25f);
}

/* One that cannot get on, wedged between a session's and the glass, goes out instead of standing there. */
static void pinned(sp_own *o, float now, float dt) { (void)now; (void)dt; o->x = 100; o->y = 200; }
static void wedged(void) {
  page(SP_DEEP, 0); float now = s.time; sp_owns[0] = (sp_own){.x = 100, .y = 200, .px = 100, .py = 200, .r = 9, .full = 9, .age = .5f, .k = 8}; sp_own_n = 1; sp_own_time = now;
  float a = 1; for (int k = 0; k < 15; k++) { now += 1.f / 15; sp_own_step(&s, now, -1, NULL, pinned); const float is = sp_own_n ? sp_own_alpha(&sp_owns[0]) : 0; assert(a - is < .34f); a = is; }
  assert(sp_own_n == 0);                                                            /* in a second, not at the end of its life, and by fading */
}

/* One that rises is away only once it was out of sight in the picture: at ten pictures a second a push takes a small one over the
 * top within one of them, from half in sight. */
static void over_the_top(void) {
  for (int i = 0; i < 60; i++) { const float fps = (float[]){10, 15, 24}[i % 3], r = 5 + i / 3 % 4, y = 2.f * (i / 12) - 2;
    page(SP_DEEP, 0); sp_owns[0] = (sp_own){.x = 184, .y = y, .px = 184, .py = y, .r = r, .full = r, .age = .6f, .vy = -70, .k = 8}; sp_own_n = 1; sp_own_time = s.time;
    draw(); assert(logged == 1); rest(1, fps); assert(sp_own_n == 0 && popped == 0); }
}
/* On a full list the one least to be seen gives up its place: neither the oldest, nor one that has only just come. */
static void full_list(void) {
  page(SP_DEEP, 0); for (unsigned i = 0; i < SP_OWN_MAX; i++) sp_owns[i] = (sp_own){.x = 30 + 44 * (i % 8), .y = 60 + 80 * (i / 8), .r = 6, .full = 6, .age = 2.5f - .05f * i, .k = (i + 1) << 3};
  sp_owns[25].gone = .6f; sp_owns[35].age = .05f; sp_own_n = SP_OWN_MAX; const uint32_t out = sp_owns[25].k;
  sp_own_add(184, 224, 0, 6, 0, 0, 12345); int kept = 0;
  for (unsigned i = 0; i < sp_own_n; i++) { assert(sp_owns[i].k != out); kept += sp_owns[i].k <= SP_OWN_MAX << 3; }
  assert(sp_own_n == SP_OWN_MAX && kept == SP_OWN_MAX - 1); sp_own_n = 0;
}
/* About a third small, half medium, the rest large (the holds above are too few to tell a third from a half). */
static void shares(void) {
  int k[3] = {0}; for (uint32_t i = 0; i < 6000; i++) { const float r = sp_own_pick(sp_hash(i * 977u + 3)); assert(r >= 5 && r <= 28); k[r < 9 ? 0 : r < 17 ? 1 : 2]++; }
  printf("sizes as they are drawn by lot: small %d%%, medium %d%%, large %d%%\n", k[0] / 60, k[1] / 60, k[2] / 60); assert(k[0] > 6000 * .29f && k[0] < 6000 * .39f && k[2] > 6000 * .11f && k[2] < 6000 * .21f);
}

/* Two presses between two frames are two taps; a page that was away forgets all but a finger that is still down, and that
 * one goes on with the stream and does not start over; a clock that is set back changes nothing. */
static void moments(int style) {
  page(style, 0); frame(1.f / 15, 184, 300, true); frame(1.f / 15, 184, 300, false); rest(.4f, 15); assert(sp_own_n >= 3);
  for (int k = 0; k < 10; k++) touch(.1f, 0, 0, false);
  draw(); assert(sp_own_n == 0);                                                    /* left for a second and opened again: none of those before */
  page(style, 0); touch(.01f, 100, 200, true); touch(.01f, 100, 200, false); touch(.01f, 260, 300, true); touch(.01f, 260, 300, false); draw();
  rest(1, 15); assert(logged >= 6 && logged <= 12); rest(SP_OWN_LIFE, 15);
  for (int down = 0; down < 2; down++) {
    page(style, 0); for (int k = 0; k < 15; k++) frame(1.f / 15, 184, 300, true);
    for (int k = 0; k < 60; k++) touch(.1f, 184, 300, down);                          /* six seconds without a picture */
    draw(); assert(sp_own_n == 0 || (down && sp_own_n <= 2)); const double back = wall; rest(0, 15);
    for (int k = 0; k < 15; k++) frame(1.f / 15, 184, 300, down);
    const int more = born_since(back - .01f); assert(down ? more >= 3 && more <= 9 : more == 0);
    for (int j = 0; j < logged; j++) assert(log_[j].born >= back - 1.f / 15 - .01f || log_[j].born < back - 5.9f);   /* (the last ones came in the last picture before) */ }
  for (int k = 0; k < 30; k++) frame(1.f / 15, k & 1 ? NAN : 184, k & 2 ? NAN : 300, true);   /* a place that is no number does no harm */
  rest(SP_OWN_LIFE + .2f, 15); assert(sp_own_n == 0);
  /* the clock goes back by whole rounds in the middle of a hold */
  page(style, 0); s.time = 5000; float gap = 9, most = 0; double at = -1; int was = 0;
  for (int k = 0; k < 45; k++) {
    if (k == 20) { sparkles_rewind(&s); assert(s.time < 100); was = (int)sp_own_n; }
    frame(1.f / 15, 184, 300, true); if (k == 20) assert((int)sp_own_n >= was);
    qsort(log_, (size_t)logged, sizeof *log_, by_birth);
    for (int j = 0; j < logged; j++) if (log_[j].born > at + 1e-4f) { if (at >= 0 && k > 6) { gap = fminf(gap, log_[j].born - at); most = fmaxf(most, log_[j].born - at); } at = log_[j].born; } }
  assert(gap > .1f && most < (style == SP_DEEP ? .34f : .27f) && jumped == 0 && popped == 0 && still == 0 && dashed == 0);
}

/* A press on a session's own takes that one, as before. Still it is not that one alone: several of the finger's own come
 * out round it, at once and for as long as it is held, of clearly different sizes, all moving; each far smaller than the
 * session's in the hand, and clear of it. */
static void on_a_session(int style) {
  int held = 0, least = 99, over = 0, looked = 0; float ratio = 9;
  for (unsigned seed = 0; seed < 3; seed++) for (unsigned i = 0; i < 4; i++) {
    page(style, 4); for (unsigned k = 0; k < 30 + seed * 40; k++) frame(1.f / 15, 0, 0, false);
    float x, y, r; uint32_t key;
    if (style == SP_DEEP) { const sp_deep_bubble *b = &sp_deep_b[i]; x = b->sx; y = b->sy; r = b->sr; key = b->key; } else { const sp_sea_star *b = &sp_sea->star[i]; x = b->sx; y = b->sy; r = b->sr; key = b->key; }
    if (x < r || x > SPARKLES_W - r || y < r || y > SPARKLES_H - r) continue;
    forget(); const double at = wall; held++;
    for (int k = 0; k < 45; k++) { frame(1.f / 15, x, y, true); if (k < 20) continue;
      float bx = 0, by = 0, br = 0;                                                       /* the session's, as it is drawn in the hand */
      for (unsigned j = 0; j < (style == SP_DEEP ? sp_deep_n : sp_sea_n); j++) if (style == SP_DEEP ? sp_deep_b[j].key == key : sp_sea->star[j].key == key) { bx = style == SP_DEEP ? sp_deep_b[j].sx : sp_sea->star[j].sx; by = style == SP_DEEP ? sp_deep_b[j].sy : sp_sea->star[j].sy; br = style == SP_DEEP ? sp_deep_b[j].sr : sp_sea->star[j].sr; }
      for (unsigned j = 0; j < sp_own_n; j++) { const sp_own *o = &sp_owns[j]; if (sp_own_alpha(o) < .5f) continue; assert(o->full < .45f * br); looked++; over += hypotf(o->x - bx, o->y - by) < .75f * br; } }
    if (style == SP_DEEP) assert(sp_deep_caught_n == 1 && sp_deep_caught[0].key == key); else { bool got = false; for (unsigned j = 0; j < sp_sea_n; j++) got |= sp_sea->star[j].key == key && sp_sea->star[j].grip; assert(got); }
    int first = 0; float lo = 99, hi = 0; for (int j = 0; j < logged; j++) { assert(log_[j].full >= 5 && log_[j].full <= 15.01f); if (log_[j].born < at + .35f) { first++; lo = fminf(lo, log_[j].full); hi = fmaxf(hi, log_[j].full); } }
    assert(first >= 3 && first <= 5 && logged >= first + 6 && logged <= first + 16); least = logged - first < least ? logged - first : least; ratio = fminf(ratio, hi / lo);
    frame(1.f / 15, 0, 0, false); rest(SP_OWN_LIFE, 15); assert(sp_own_n == 0 && still == 0 && jumped == 0 && popped == 0 && dashed == 0);
  }
  printf("%s on a session's own, %d times: at least %d more while it is held, the largest at least %.1f times the smallest, %d of %d over it (%.1f%%)\n", style ? "Deep" : "Sea ", held, least, ratio, over, looked, 100.f * over / looked);
  assert(held >= 8 && ratio >= 1.8f && over * 8 < looked);
}

/* Shapes that are told apart at the size they are drawn: Deep's outlines, Sea's looks. */
static bool inside(const sp_deep_shape *h, float u, float v) { static sp_deep_tone full[SP_DEEP_Q]; if (!full[0].rim) memset(full, 255, sizeof full); float dk; return sp_deep_shade(h, full, u, v, 0, -1, &dk) > 0; }
static void outlines(void) {
  page(SP_DEEP, 0); static sp_deep_shape got[400]; static float R[400]; int n = 0;
  for (int k = 0; k < 45; k++) { frame(1.f / 15, 184, 300, true);
    for (unsigned i = 0; i < sp_own_n && n < 400; i++) for (int q = 0; q < sp_deep_sprite_n; q++)
      if (sp_deep_sprites[q].cx == sp_owns[i].x && sp_deep_sprites[q].cy == sp_owns[i].y && sp_owns[i].age > .6f) { got[n] = sp_deep_sprites[q].h; R[n++] = sp_deep_sprites[q].R; } }
  float mean = 0; int m = 0, alike = 0;
  for (int i = 0; i < n; i++) for (int j = 0; j < i; j++) { if (got[i].kind == got[j].kind) continue;
    sp_deep_shape a = got[i], b = got[j]; a.c = b.c = 1; a.s = b.s = 0; int both = 0, any = 0;    /* upright, at the same size: the outline alone */
    for (float v = -1.7f; v < 1.7f; v += .05f) for (float u = -1.7f; u < 1.7f; u += .05f) { bool x = inside(&a, u, v), y = inside(&b, u, v); both += x && y; any += x || y; }
    const float o = (float)both / (float)any; mean += o; m++; alike += o > .92f; (void)R; }
  printf("Deep: two of the finger's own of another kind share %.0f%% of their outline, %d of %d pairs over 92%%\n", mean * 100 / m, alike, m);
  assert(m > 100 && mean / m < .85f && alike * 10 < m);
  rest(SP_OWN_LIFE + .5f, 15);
}
/* Sea's seven looks as the page draws them: each put on the open water by itself, at twelve moments of the waves, its light
 * taken round its middle (less the bare water's), and laid over every other one's, turned to where they fit best. And it is
 * light: nowhere darker than the water, which is what a colour that wraps looks like. */
#define LK_R 14
#define LK_A 72
static float bright(uint16_t p) { return (float)((p >> 11) * 2 + (p >> 5 & 63) + (p & 31) * 2); }
static float alone(uint32_t f, float r, float age, float gone, float at, float out[LK_R][LK_A], float *most) {   /* returns how large it is drawn */
  static uint16_t bare[SPARKLES_PIXELS], one[SPARKLES_PIXELS];
  s.time = at; sp_own_n = 0; sp_own_time = at; assert(sparkles_render_direct(&s, bare, SPARKLES_PIXELS));
  sp_owns[0] = (sp_own){.x = 184, .y = 224, .px = 184, .py = 224, .r = r, .full = r, .age = age, .gone = gone, .fade = gone > 0 ? 1e-6f : 0, .k = (sp_hash(f * 77 + 5) & ~7u) | f};
  sp_own_n = 1; sp_own_time = at; assert(sparkles_render_direct(&s, one, SPARKLES_PIXELS)); assert(sp_own_n == 1);
  float cx = 0, cy = 0, size = 0; for (int i = 0; i < sp_sea_spark_n; i++) if (sp_sea->spark[i].own) { cx = sp_sea->spark[i].x; cy = sp_sea->spark[i].y; size = sp_sea->spark[i].size; }
  *most = 0; for (int i = 0; i < SPARKLES_PIXELS; i++) { *most = fmaxf(*most, bright(one[i]) - bright(bare[i]));
    assert((one[i] >> 11) + 2 >= (bare[i] >> 11) && (one[i] >> 5 & 63) + 4 >= (bare[i] >> 5 & 63) && (one[i] & 31) + 2 >= (bare[i] & 31)); }
  float all = 0;
  if (out) { for (int i = 0; i < LK_R; i++) for (int j = 0; j < LK_A; j++) { const float d = (i + .5f) / LK_R * .9f * size, a = j * SP_SEA_TAU / LK_A; float v = 0;
      for (int y = -1; y < 2; y++) for (int x = -1; x < 2; x++) { const int q = (int)(cy + d * sinf(a)) + y, p = (int)(cx + d * cosf(a)) + x; v += bright(one[q * SPARKLES_W + p]) - bright(bare[q * SPARKLES_W + p]); }
      out[i][j] = fmaxf(v, 0) * d; all += out[i][j]; }
    for (int i = 0; i < LK_R; i++) for (int j = 0; j < LK_A; j++) out[i][j] /= all; }
  sp_own_n = 0; return size;
}
/* The steepest step in brightness from one pixel to the next, each the mean of nine (the grain does not count). */
static float mean9(const uint16_t *a, int i) { float v = 0; for (int y = -1; y < 2; y++) for (int x = -1; x < 2; x++) v += bright(a[i + y * SPARKLES_W + x]); return v / 9; }
static float steepest(const uint16_t *a, const uint16_t *bare) {
  float most = 0;
  for (int y = 140; y < 308; y++) for (int x = 100; x < 268; x++) { const int i = y * SPARKLES_W + x; const float c = mean9(a, i) - mean9(bare, i);
    most = fmaxf(most, fmaxf(fabsf(mean9(a, i + 1) - mean9(bare, i + 1) - c), fabsf(mean9(a, i + SPARKLES_W) - mean9(bare, i + SPARKLES_W) - c))); }
  return most;
}
/* None of the looks is sharper than a session's own light by more than two fifths, at any size: soft, every one of them. */
static void softness(void) {
  static uint16_t bare[SPARKLES_PIXELS], one[SPARKLES_PIXELS]; page(SP_SEA, 0);
  for (int q = 0; q < 5; q++) { const float r = (float[]){9, 14, 20, 26, 34}[q]; float is[SP_OWN_FORMS + 1] = {0};
    for (int m = 0; m < 12; m++) { const float at = 50 + 1.37f * m;
      s.time = at; sp_own_n = 0; sp_own_time = at; assert(sparkles_render_direct(&s, bare, SPARKLES_PIXELS));
      for (uint32_t f = 0; f < SP_OWN_FORMS; f++) {
        sp_owns[0] = (sp_own){.x = 184, .y = 224, .px = 184, .py = 224, .r = r, .full = r, .age = 1.5f, .k = (sp_hash(f * 77 + 5) & ~7u) | f};
        sp_own_n = 1; sp_own_time = at; assert(sparkles_render_direct(&s, one, SPARKLES_PIXELS)); sp_own_n = 0; is[f] = fmaxf(is[f], steepest(one, bare)); }
      memcpy(one, bare, sizeof one); sp_sea_light(one, SPARKLES_W, 184, 224, 10 + 1.25f * r, .3f + m, 0, .45f, .9f, .55f + .45f * (m % 2), sp_sea_ink[1][0]);   /* a session's, as it flashes */
      is[SP_OWN_FORMS] = fmaxf(is[SP_OWN_FORMS], steepest(one, bare)); }
    float most = 0; for (int f = 0; f < SP_OWN_FORMS; f++) most = fmaxf(most, is[f]);
    printf("Sea: of r %.0f the sharpest look steps by %.1f, a session's light by %.1f\n", r, most, is[SP_OWN_FORMS]); assert(most < 1.4f * is[SP_OWN_FORMS]); }
}
/* A star is a star on the page too, and between its flashes: its four long rays show at any moment, and a glow has none. */
static void stars(void) {
  static uint16_t bare[SPARKLES_PIXELS], one[SPARKLES_PIXELS]; page(SP_SEA, 0); float star = 9, glow = 0;
  for (uint32_t f = 0; f < SP_OWN_FORMS; f++) { const int rays = sp_sea_look_of(f).rays; float lo = 9, sum = 0;
    for (int m = 0; m < 24; m++) { const float at = 50 + 1.37f * m;
      s.time = at; sp_own_n = 0; sp_own_time = at; assert(sparkles_render_direct(&s, bare, SPARKLES_PIXELS));
      sp_owns[0] = (sp_own){.x = 184, .y = 224, .px = 184, .py = 224, .r = 26, .full = 26, .age = 1.5f, .k = (sp_hash(f * 77 + 5 + 131 * m) & ~7u) | f};
      sp_own_n = 1; sp_own_time = at; assert(sparkles_render_direct(&s, one, SPARKLES_PIXELS)); sp_own_n = 0;
      float cx = 184, cy = 224, R = 42; for (int i = 0; i < sp_sea_spark_n; i++) if (sp_sea->spark[i].own) { cx = sp_sea->spark[i].x; cy = sp_sea->spark[i].y; R = sp_sea->spark[i].size; }
      float c = 0, d = 0, all = 0;
      for (int q = 0; q < 5; q++) for (int k = 0; k < 72; k++) { const float z = R * (.3f + .08f * q), a = k * .0872665f; const int i = (int)(cy + z * sinf(a)) * SPARKLES_W + (int)(cx + z * cosf(a)); const float v = mean9(one, i) - mean9(bare, i); c += v * cosf(4 * a); d += v * sinf(4 * a); all += v; }
      const float four = sqrtf(c * c + d * d) / all; lo = fminf(lo, four); sum += four / 24; }
    printf("Sea look %u on the page: four rays %.2f at least, %.2f mean\n", f, lo, sum);
    if (rays) star = fminf(star, sum); else glow = fmaxf(glow, sum);
    assert(rays ? lo > .045f && sum > .1f : sum < .07f); }
  printf("Sea: a star's rays %.2f at least, a glow's %.2f at most\n", star, glow);
}
/* A sparkle, not a crystal: most of a star's light is its round glow. Thick, bright rays put a haze with corners round it. And
 * the twinkle has short rays half way between its long ones, the other star has none. */
static void mostly_glow(void) {
  static uint16_t bare[SPARKLES_PIXELS], with[SPARKLES_PIXELS], without[SPARKLES_PIXELS]; page(SP_SEA, 0);
  for (int y = 0; y < SPARKLES_H; y++) for (int x = 0; x < SPARKLES_W; x++) { const int q = SP_SEA_STEP_OF(sp_sea_grain[y % SP_SEA_GRAIN][x % SP_SEA_GRAIN]); bare[y * SPARKLES_W + x] = sp_pack_lcd((unsigned)(100 + q), (unsigned)(162 + q), (unsigned)(208 + q)); }   /* even water, with its grain */
  int kinds = 0;
  for (uint32_t f = 0; f < SP_OWN_FORMS; f++) { const sp_sea_look l = sp_sea_look_of(f); sp_sea_look no = l; no.show = 0; if (!l.rays) continue; float share = 0, mid = 0, off = 0;
    for (int q = 0; q < 3; q++) { const float R = (float[]){22, 34, 50}[q]; float all = 0, ray = 0; memcpy(with, bare, sizeof with); memcpy(without, bare, sizeof without);
      sp_sea_light_as(with, SPARKLES_W, 184, 224, R, 0, 0, .4f, .45f, l.sharp, sp_sea_ink[0][0], &l); sp_sea_light_as(without, SPARKLES_W, 184, 224, R, 0, 0, .4f, .45f, l.sharp, sp_sea_ink[0][0], &no);   /* between two flashes */
      for (int i = 0; i < SPARKLES_PIXELS; i++) { all += bright(with[i]) - bright(bare[i]); ray += bright(with[i]) - bright(without[i]); }
      share += ray / all / 3;
      for (int z = (int)(.3f * R); z < .55f * R; z++) for (int k = 1; k < 16; k++) { const float w = k * SP_SEA_TAU / 16; const int i = (int)(224 + z * sinf(w)) * SPARKLES_W + (int)(184 + z * cosf(w)); if (k % 4) *(k % 4 == 2 ? &mid : &off) += (mean9(with, i) - mean9(bare, i)) * (k % 4 == 2 ? 2 : 1); } }
    printf("Sea look %u: %.0f%% of its light is in its rays; half way between two long ones it is %.2f times as bright as beside that\n", f, share * 100, mid / off); assert(share > .08f && share < .42f); assert(l.rays == 8 ? mid > 1.05f * off : mid < .95f * off); kinds |= l.rays; }
  assert(kinds == (4 | 8));                                                         /* one of each */
}
/* None is a long diamond (a sparkle, not a crystal): its outline at half its peak may be round, oval or a star, but not one
 * that a rhombus, longer than wide, fits better than an oval. */
static void no_kite(void) {
  static uint16_t bare[SPARKLES_PIXELS], one[SPARKLES_PIXELS]; page(SP_SEA, 0);
  for (uint32_t f = 0; f < SP_OWN_FORMS; f++) { int kites = 0, n = 0;
    for (int q = 0; q < 3; q++) for (int g = 0; g < 3; g++) for (int m = 0; m < 4; m++) { const float r = (float[]){14, 26, 34}[q], at = 50 + 2.9f * m; float cx = 184, cy = 224;
      s.time = at; sp_own_n = 0; sp_own_time = at; assert(sparkles_render_direct(&s, bare, SPARKLES_PIXELS));
      sp_owns[0] = (sp_own){.x = 184, .y = 224, .px = 184, .py = 224, .r = r, .full = r, .age = .5f + .5f * g, .k = (sp_hash(f * 77 + 5 + 131 * m) & ~7u) | f};
      sp_own_n = 1; sp_own_time = at; assert(sparkles_render_direct(&s, one, SPARKLES_PIXELS)); sp_own_n = 0;
      for (int i = 0; i < sp_sea_spark_n; i++) if (sp_sea->spark[i].own) { cx = sp_sea->spark[i].x; cy = sp_sea->spark[i].y; }
      float peak = 0, x0 = cx, y0 = cy; for (int dy = -4; dy <= 4; dy++) for (int dx = -4; dx <= 4; dx++) { const int i = (int)(cy + dy) * SPARKLES_W + (int)(cx + dx); const float v = mean9(one, i) - mean9(bare, i); if (v > peak) { peak = v; x0 = cx + dx; y0 = cy + dy; } }
      float out[72], mean = 0; int axis = 0;                                                     /* how far out it is half as bright, all round */
      for (int k = 0; k < 72; k++) { const float c = cosf(k * .0872665f), d = sinf(k * .0872665f); float z = 0; for (; z < 80; z += .25f) { const int i = (int)(y0 + z * d) * SPARKLES_W + (int)(x0 + z * c); if (mean9(one, i) - mean9(bare, i) < .5f * peak) break; } out[k] = z; mean += z / 72; }
      for (int k = 0; k < 36; k++) if (out[k] + out[k + 36] > out[axis] + out[axis + 36]) axis = k;
      const float a = .5f * (out[axis] + out[axis + 36]), b = .5f * (out[(axis + 18) % 72] + out[(axis + 54) % 72]); float oval = 0, rhomb = 0;
      for (int k = 0; k < 72; k++) { const float c = fabsf(cosf((k - axis) * .0872665f)), d = fabsf(sinf((k - axis) * .0872665f)), e = out[k] - 1 / sqrtf(c * c / (a * a) + d * d / (b * b)), h = out[k] - 1 / (c / a + d / b); oval += e * e / 72; rhomb += h * h / 72; }
      n++; kites += a > 1.5f * b && rhomb < oval && sqrtf(rhomb) < .22f * mean; }
    printf("Sea look %u: a long diamond in %d of %d\n", f, kites, n); assert(kites * 10 <= n); }
}
static void looks(void) {
  static float p[SP_OWN_FORMS][LK_R][LK_A]; page(SP_SEA, 0); const float from = 40;
  for (int q = 0; q < 3; q++) { const float r = (float[]){9, 14, 26}[q]; float worst = 0, mean = 0; int n = 0, wa = 0, wb = 0; float pair[7][7] = {{0}};
    for (int m = 0; m < 12; m++) { float most; for (uint32_t f = 0; f < SP_OWN_FORMS; f++) alone(f, r, 1.5f, 0, from + 1.37f * m, p[f], &most);
      for (int a = 0; a < SP_OWN_FORMS; a++) for (int b = 0; b < a; b++) { float best = 0;
        for (int turn = 0; turn < LK_A; turn++) { float both = 0; for (int i = 0; i < LK_R; i++) for (int j = 0; j < LK_A; j++) both += fminf(p[a][i][j], p[b][i][(j + turn) % LK_A]); best = fmaxf(best, both); }
        pair[a][b] += best / 12; } }
    for (int a = 0; a < SP_OWN_FORMS; a++) for (int b = 0; b < a; b++) { mean += pair[a][b]; n++; if (pair[a][b] > worst) { worst = pair[a][b]; wa = a; wb = b; } }
    printf("Sea: of r %.0f two looks share %.0f%% of their light, the two nearest (%d and %d) %.0f%%\n", r, mean * 100 / n, wb, wa, worst * 100);
    assert(mean / n < .78f && worst < .90f);
  }
  for (uint32_t f = 0; f < SP_OWN_FORMS; f++) { const int rays = sp_sea_look_of((sp_hash(f * 77 + 5) & ~7u) | f).rays; if (!rays) continue; float most, of[2] = {0};   /* a star has four long rays, or four short ones between them too; never six: that is a snowflake */
    for (int m = 0; m < 6; m++) { alone(f, 26, 1.5f, 0, from + 1.37f * m, p[f], &most);
      for (int q = 0; q < 2; q++) for (int i = 5; i < 11; i++) { float c = 0, d = 0; for (int j = 0; j < LK_A; j++) { const float a = (4 + 2 * q) * j * SP_SEA_TAU / LK_A; c += p[f][i][j] * cosf(a); d += p[f][i][j] * sinf(a); } of[q] += sqrtf(c * c + d * d); } }
    printf("Sea look %u: %.2f of four rays, %.2f of six\n", f, of[0], of[1]); assert((rays == 4 || rays == 8) && of[0] > 1.5f * of[1]); }
  float ring = 0, in = 0, most; for (int m = 0; m < 6; m++) { alone(3, 26, 1.5f, 0, from + 1.37f * m, p[3], &most); for (int j = 0; j < LK_A; j++) { ring += p[3][10][j] / 10.5f; in += p[3][6][j] / 6.5f; } }
  printf("Sea look 3: its ring is %.2f times as bright as what is inside it\n", ring / in); assert(ring > 1.1f * in);
  /* Its rays come and go with the rest of it: nearly out, nothing of it is bright. */
  for (uint32_t f = 0; f < SP_OWN_FORMS; f++) { float full, faint[3]; alone(f, 20, 1.5f, 0, from, NULL, &full);
    alone(f, 20, .02f, 0, from, NULL, &faint[0]); alone(f, 20, 2.5f, .78f, from, NULL, &faint[1]); alone(f, 20, 2.5f, .62f, from, NULL, &faint[2]);
    const float a[3] = {sp_own_alpha(&(sp_own){.age = .02f}), sp_own_alpha(&(sp_own){.age = 2.5f, .gone = .78f}), sp_own_alpha(&(sp_own){.age = 2.5f, .gone = .62f})};
    for (int q = 0; q < 3; q++) { if (faint[q] > full * (a[q] + .22f) + 2) printf("Sea look %u: %.0f bright at %.2f of its strength (%.0f at full)\n", f, faint[q], a[q], full); assert(faint[q] <= full * (a[q] + .22f) + 2); } }
}

int main(void) {
  for (int style = 0; style < SP_STYLES; style++) { soon(style); tap(style); holds(style); drag(style); budget(style); edges(style); quick(style); crowded(style); pressed(style); switched(style); moments(style); on_a_session(style); }
  wedged(); over_the_top(); full_list(); shares(); outlines(); looks(); softness(); stars(); mostly_glow(); no_kite();
  puts("sparkle_finger: several at once, of all sizes and shapes, moving, within the old cost, in both styles: PASS");
  return 0;
}
