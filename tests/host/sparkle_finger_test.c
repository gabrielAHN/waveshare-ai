/* What a finger makes on the water (sparkles_finger.h), in both styles, HOST SIMULATION ONLY: several at once, each of its
 * own size and shape, all of them moving from the moment they come, never more of them (by area) than the page drew
 * before, and gone a few seconds after the finger. A press on a session's own still takes that one. */
#include <assert.h>
#include <stdio.h>
#include "sparkles.h"

static uint16_t px[SPARKLES_PIXELS];
static sparkles_state s;
static uint64_t ids[8];
static uint8_t idle[8];
static float clock_ = 30, wall;   /* the scene's time when a page opens; wall: seconds since then, never set back */
#define OLD_WORST (54.f * 54.f + 39 * 11.5f * 11.5f)   /* one full grown at the finger and 39 small ones on its way */

/* ---- what the page has of the finger's own, by key, over time ---- */
typedef struct { uint32_t k; float born, full, x0, y0, fx, fy, x, y, r, a, first_r, first_a, cx, cy, ct, sx, sy; int kind, frames; bool gone; float at[4][2]; } seen;
static seen log_[6000];
static int logged, frames_, still, popped, jumped, clumped, pairs;
static float most_area, fast_small, fast_large; static int n_small, n_large;
static int kind_of(const sp_own *o, int style) {
  if (style == SP_DEEP) { for (int i = 0; i < sp_deep_sprite_n; i++) if (sp_deep_sprites[i].cx == o->x && sp_deep_sprites[i].cy == o->y) return sp_deep_sprites[i].h.kind; return -1; }
  const sp_sea_look l = sp_sea_look_of(o->k); return l.rays * 10 + (l.wide < .8f) + 2 * (l.reach < .9f);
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
    area += o->r * o->r;
    int j = 0; while (j < logged && (log_[j].k != o->k || log_[j].gone)) j++;
    const float a = sp_own_alpha(o);
    if (j == logged) { assert(logged < 6000);
      log_[logged++] = (seen){.k = o->k, .born = wall - o->age, .full = o->full, .x0 = o->x, .y0 = o->y, .fx = finger_x, .fy = finger_y, .x = o->x, .y = o->y, .r = o->r, .a = a, .first_r = o->r, .first_a = a, .kind = kind_of(o, s.style), .frames = 1, .ct = wall};
      drawn(o, &log_[j].cx, &log_[j].cy); log_[j].sx = sea_x; log_[j].sy = sea_y;
      for (int q = 0; q < 4; q++) log_[j].at[q][0] = -1;
      continue; }
    seen *e = &log_[j]; const float dt = 1.f / 15;
    float dx, dy; drawn(o, &dx, &dy);
    if (wall - e->ct >= .4f) {                                                    /* nothing stands still */
      still += hypotf(dx - e->cx, dy - e->cy) < 1.5f && hypotf(sea_x - e->sx, sea_y - e->sy) < 1.5f; e->cx = dx; e->cy = dy; e->sx = sea_x; e->sy = sea_y; e->ct = wall; }
    if (fabsf(o->r - e->r) > .15f * e->full + 1.f || fabsf(a - e->a) > .34f) jumped++;   /* nor grows or fades by a jump */
    if (s.style == SP_DEEP && o->age > .8f && o->age < 1.8f) { const float up = (e->y - o->y) / dt;      /* Deep: large ones rise faster than small ones */
      if (e->full <= 8.f) { fast_small += up; n_small++; } else if (e->full >= 17.f) { fast_large += up; n_large++; } }
    for (int q = 0; q < 4; q++) if (e->at[q][0] < 0 && o->age >= .3f * (q + 1)) { e->at[q][0] = o->x; e->at[q][1] = o->y; }
    e->x = o->x; e->y = o->y; e->r = o->r; e->a = a; e->frames++;
  }
  for (int j = 0; j < logged; j++) if (!log_[j].gone) {                          /* what is no longer there was faded out, or away over the top */
    bool there = false; for (unsigned i = 0; i < sp_own_n && !there; i++) there = sp_owns[i].k == log_[j].k;
    if (!there) { log_[j].gone = true; if (log_[j].a > .08f && log_[j].y > 0) popped++; } }
  for (unsigned i = 0; i < sp_own_n; i++) for (unsigned j = 0; j < i; j++) {
    const sp_own *a = &sp_owns[i], *b = &sp_owns[j]; if (sp_own_alpha(a) < .5f || sp_own_alpha(b) < .5f) continue;
    pairs++; clumped += hypotf(a->x - b->x, a->y - b->y) < .8f * (a->r + b->r); }
  assert(sp_own_n <= SP_OWN_MAX && area <= OLD_WORST + .5f);                     /* the cost: never more than the old worst case */
  most_area = fmaxf(most_area, area); frames_++;
}
static void forget(void) { logged = frames_ = still = popped = jumped = clumped = pairs = 0; }

/* A page that has just opened, in `style`, with `n` sessions. */
static void page(int style, unsigned n) {
  memset(&s, 0, sizeof s); clock_ += 20; s.time = clock_; s.style = s.style_from = style;
  for (unsigned i = 0; i < 8; i++) { ids[i] = (uint64_t)(i + 1) * 0x9E3779B97F4A7C15ull; idle[i] = i & 1; }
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
static int born_since(float t) { int n = 0; for (int j = 0; j < logged; j++) n += log_[j].born >= t - 1e-4f; return n; }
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
  int counts[7] = {0}; float last[6] = {0}; int last_n = 0, alike = 0;
  for (int t = 0; t < 30; t++) {
    page(style, 0); const float x = 74 + (t % 6) * 44, y = 70 + (t / 6) * 80, at = wall + (t & 1 ? .02f : 1.f / 15);   /* when it is pressed (off the edges: there the glass turns them) */
    if (t & 1) { touch(.02f, x, y, true); touch(.03f, x, y, false); draw(); } else { frame(1.f / 15, x, y, true); frame(1.f / 15, x, y, false); }
    rest(1.6f, 15); const int n = logged; counts[n < 7 ? n : 6]++;
    assert(n >= 3 && n <= 6);
    float lo = 99, hi = 0, first = 1e9f, late = 0, size[6];
    for (int j = 0; j < n; j++) { const seen *e = &log_[j]; lo = fminf(lo, e->full); hi = fmaxf(hi, e->full); first = fminf(first, e->born); late = fmaxf(late, e->born); size[j] = e->full;
      assert(hypotf(e->x0 - x, e->y0 - y) < e->full + 34);                          /* round the fingertip */
      assert(e->first_a < .4f && e->first_r < .7f * e->full + 1); }                 /* grows in, never there at full size at once */
    assert(hi >= 2.5f * lo && first - at < .03f && late - first > .09f && late - first < .3f);
    for (int j = 0; j < n; j++) for (int i = 0; i < j; i++) {                         /* each its own way */
      const seen *a = &log_[i], *b = &log_[j]; float apart = 0;                  /* their paths 0.3, 0.6, 0.9 and 1.2 s on */
      for (int q = 0; q < 4; q++) if (a->at[q][0] >= 0 && b->at[q][0] >= 0) apart = fmaxf(apart, hypotf((a->at[q][0] - a->x0) - (b->at[q][0] - b->x0), (a->at[q][1] - a->y0) - (b->at[q][1] - b->y0)));
      assert(a->at[1][0] >= 0 && b->at[1][0] >= 0 && apart > 4); }
    for (int j = 1; j < n; j++) for (int i = j; i > 0 && size[i - 1] > size[i]; i--) { float q = size[i]; size[i] = size[i - 1]; size[i - 1] = q; }
    if (n == last_n) { float d = 0; for (int j = 0; j < n; j++) d += fabsf(size[j] - last[j]); alike += d < 1; }
    memcpy(last, size, sizeof size); last_n = n;
    rest(SP_OWN_LIFE, 15); assert(sp_own_n == 0);
    assert(still == 0 && jumped == 0 && popped == 0);
  }
  int kinds = 0; for (int n = 3; n <= 6; n++) kinds += counts[n] > 0;
  printf("%s tap: 3 %d times, 4 %d, 5 %d, 6 %d\n", style ? "Deep" : "Sea ", counts[3], counts[4], counts[5], counts[6]);
  assert(kinds >= 3 && alike == 0);
}

/* A hold: after the tap's, one more every 0.12 to 0.25 s for as long as the finger stays, each of its own size and shape
 * and away from the fingertip at once; now and then a clearly larger one. */
static int sizes[3];
static void hold(int style, float x, float y, float seconds, float fps) {
  page(style, 0); const float at = wall + 1 / fps;   /* when it is pressed (off the edges: there the glass turns them) */
  for (int k = 0; k < (int)(seconds * fps + .5f); k++) frame(1 / fps, x, y, true);
  frame(1 / fps, x, y, false); const float up = wall;
  rest(.5f, fps); assert(born_since(up) == 0);                                      /* nothing more once the finger is gone */
  qsort(log_, (size_t)logged, sizeof *log_, by_birth);
  int burst = 0, big = 0; float gap_lo = 9, gap_hi = 0;
  for (int j = 0; j < logged; j++) { const seen *e = &log_[j];
    if (e->born < at + .3f) { burst++; continue; }
    const float gap = e->born - log_[j - 1].born; gap_lo = fminf(gap_lo, gap); gap_hi = fmaxf(gap_hi, gap);
    big += e->full > 26.f;
    if (e->at[1][0] >= 0 && e->born + .6f < up) assert(hypotf(e->at[1][0] - e->fx, e->at[1][1] - e->fy) > .9f * e->full + 6); }   /* it leaves the finger at once */
  for (int j = 0; j < logged; j++) { const float f = log_[j].full; assert(f >= 5 && f <= 34.01f); sizes[f < 9 ? 0 : f < 17 ? 1 : 2]++; }
  for (float from = 0; from + 2 <= seconds; from += .5f) { int k[100] = {0}, n = 0;   /* at least three shapes in any two seconds */
    for (int j = 0; j < logged; j++) if (log_[j].born >= at + from && log_[j].born < at + from + 2 && log_[j].kind >= 0) n += !k[log_[j].kind]++;
    assert(n >= 3); }
  assert(burst >= 3 && burst <= 6 && gap_lo > .1f && gap_hi < .27f && (seconds < 2.5f || big >= 1));
  rest(SP_OWN_LIFE, fps); assert(sp_own_n == 0 && still == 0 && jumped == 0 && popped == 0);
}
static void holds(int style) {
  memset(sizes, 0, sizeof sizes); int count[3];
  for (int q = 0; q < 6; q++) { hold(style, 60 + q * 50, 140 + q * 50, 3, 15); if (q < 3) count[q] = logged; }
  const int all = sizes[0] + sizes[1] + sizes[2];
  printf("%s hold 3 s: %d, %d and %d of them; small %d%%, medium %d%%, large %d%%\n", style ? "Deep" : "Sea ", count[0], count[1], count[2], sizes[0] * 100 / all, sizes[1] * 100 / all, sizes[2] * 100 / all);
  for (int q = 0; q < 3; q++) assert(count[q] >= 14 && count[q] <= 30);
  assert(sizes[0] * 5 > all && sizes[0] * 2 < all && sizes[1] * 10 > all * 3 && sizes[1] * 2 < all && sizes[2] * 10 > all && sizes[2] * 5 < all * 2);
  /* by the time that passed, not by the frame */
  int n[3]; for (int q = 0; q < 3; q++) { hold(style, 184, 260, 3, (float[]){10, 15, 30}[q]); n[q] = logged; }
  printf("%s hold 3 s at 10, 15 and 30 frames a second: %d, %d and %d\n", style ? "Deep" : "Sea ", n[0], n[1], n[2]);
  assert(abs(n[0] - n[1]) <= 3 && abs(n[1] - n[2]) <= 3);
  if (style == SP_DEEP) { printf("Deep: large ones rise %.0f px/s, small ones %.0f\n", fast_large / n_large, fast_small / n_small); assert(fast_large / n_large > 1.3f * fast_small / n_small); }
}

/* A drag: a livelier trail than a hold, of mixed sizes, that does not clump. */
static float way_x(float t) { return 184 + 130 * cosf(t); }
static float way_y(float t) { return 250 + 110 * sinf(t * 1.3f); }
static void drag(int style) {
  int n[2];
  for (int q = 0; q < 2; q++) { const float fps = q ? 40 : 15; page(style, 0); int size[3] = {0};
    for (int k = 0; k < (int)(3 * fps); k++) { const float t = (float)k / fps * 2.f; frame(1 / fps, way_x(t), way_y(t), true); }
    frame(1 / fps, 0, 0, false); rest(SP_OWN_LIFE + .2f, fps); n[q] = logged;
    for (int j = 0; j < logged; j++) { const float f = log_[j].full; size[f < 9 ? 0 : f < 17 ? 1 : 2]++; }
    printf("%s drag 3 s at %.0f frames a second: %d (%d small, %d medium, %d large); %d of %d visible pairs stand on each other\n", style ? "Deep" : "Sea ", fps, logged, size[0], size[1], size[2], clumped, pairs);
    assert(size[0] >= 3 && size[1] >= 3 && size[2] >= 1 && clumped * 40 < pairs && sp_own_n == 0 && still == 0 && jumped == 0 && popped == 0); }
  assert(n[0] >= 24 && abs(n[0] - n[1]) * 4 <= n[0]);                                  /* livelier: a hold gives 14 to 30 in 3 s */
}

/* Whatever a finger does, the finger's own never cost more than the old worst case, the list is never over, and when it is
 * full a new one is still not refused: the oldest go faster, and fade out, none is cut off. */
static void budget(int style) {
  page(style, 0); uint32_t h = 11;
  for (int k = 0; k < 1200; k++) { h = sp_hash(h + 1); frame(1.f / 30, (float)((h >> 4 & 0xffff) % SPARKLES_W), (float)((h >> 16) % SPARKLES_H), (h & 15) != 0); }
  for (int k = 0; k < 60; k++) frame(1.f / 15, (float)(30 + k * 5), (float)(60 + (k * 37) % 330), k % 2 == 0);     /* a tap in every other frame */
  forget(); float gap = 0, at = -1;
  for (int k = 0; k < 60; k++) { frame(1.f / 15, 184 + 100 * cosf(k * .1f), 240 + 80 * sinf(k * .13f), true);  /* then a hold that moves a little */
    for (int j = 0; j < logged; j++) if (log_[j].born > at) { if (at >= 0 && k > 4) gap = fmaxf(gap, log_[j].born - at); at = log_[j].born; } }
  printf("%s: at most %.0f px^2 of the finger's own (the old worst %.0f), a hold on a full list waits %.2f s at most\n", style ? "Deep" : "Sea ", most_area, OLD_WORST, gap);
  assert(gap < .27f && popped == 0 && jumped == 0);
  frame(1.f / 15, 0, 0, false); rest(SP_OWN_LIFE + .2f, 15); assert(sp_own_n == 0);
}

/* Two presses between two frames are two taps; a page that was away forgets all but a finger that is still down, and that
 * one goes on with the stream and does not start over; a clock that is set back changes nothing. */
static void moments(int style) {
  page(style, 0); touch(.01f, 100, 200, true); touch(.01f, 100, 200, false); touch(.01f, 260, 300, true); touch(.01f, 260, 300, false); draw();
  rest(1, 15); assert(logged >= 6 && logged <= 12); rest(SP_OWN_LIFE, 15);
  for (int down = 0; down < 2; down++) {
    page(style, 0); for (int k = 0; k < 15; k++) frame(1.f / 15, 184, 300, true);
    for (int k = 0; k < 60; k++) touch(.1f, 184, 300, down);                          /* six seconds without a picture */
    draw(); assert(sp_own_n == 0 || (down && sp_own_n <= 2)); const float back = wall; rest(0, 15);
    for (int k = 0; k < 15; k++) frame(1.f / 15, 184, 300, down);
    const int more = born_since(back - .01f); assert(down ? more >= 3 && more <= 9 : more == 0);
    for (int j = 0; j < logged; j++) assert(log_[j].born >= back - 1.f / 15 - .01f || log_[j].born < back - 6); }
  /* the clock goes back by whole rounds in the middle of a hold */
  page(style, 0); s.time = 5000; float at = -1, gap = 9, most = 0; int was = 0;
  for (int k = 0; k < 45; k++) {
    if (k == 20) { sparkles_rewind(&s); assert(s.time < 100); was = (int)sp_own_n; }
    frame(1.f / 15, 184, 300, true); if (k == 20) assert((int)sp_own_n >= was);
    qsort(log_, (size_t)logged, sizeof *log_, by_birth);
    for (int j = 0; j < logged; j++) if (log_[j].born > at + 1e-4f) { if (at >= 0 && k > 6) { gap = fminf(gap, log_[j].born - at); most = fmaxf(most, log_[j].born - at); } at = log_[j].born; } }
  assert(gap > .1f && most < .27f && jumped == 0 && popped == 0 && still == 0);
}

/* A press on a session's own takes that one, as before, and gives only a few small ones of the finger's own. */
static void on_a_session(int style) {
  for (unsigned i = 0; i < 4; i++) {
    page(style, 4); for (int k = 0; k < 30; k++) frame(1.f / 15, 0, 0, false);
    float x, y, r;
    if (style == SP_DEEP) { const sp_deep_bubble *b = &sp_deep_b[i]; x = b->sx; y = b->sy; r = b->sr; } else { const sp_sea_star *b = &sp_sea->star[i]; x = b->sx; y = b->sy; r = b->sr; }
    if (x < r || x > SPARKLES_W - r || y < r || y > SPARKLES_H - r) continue;
    for (int k = 0; k < 30; k++) frame(1.f / 15, x, y, true);
    if (style == SP_DEEP) assert(sp_deep_caught_n == 1 && sp_deep_caught[0].key == sp_deep_b[i].key); else assert(sp_sea->star[i].grip);
    assert(logged >= 2 && logged <= 4); for (int j = 0; j < logged; j++) assert(log_[j].full <= 8.5f);
    frame(1.f / 15, 0, 0, false); rest(SP_OWN_LIFE, 15); assert(sp_own_n == 0);
  }
}

/* Shapes that are told apart at the size they are drawn: Deep's outlines, Sea's rays. */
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
static void rays(void) {
  sp_sea_init(); static uint16_t flat[SPARKLES_PIXELS], one[SPARKLES_PIXELS]; int seen_rays[9] = {0};
  for (uint32_t k = 0; k < 7; k++) {                                              /* every form the finger's own can have */
    const uint32_t key = (sp_hash(k + 99) & ~7u) | k; const sp_sea_look l = sp_sea_look_of(key); const float cx = 184.3f, cy = 220.6f, R = 40;
    for (int i = 0; i < SPARKLES_PIXELS; i++) flat[i] = sp_sea_pal[0][60];
    memcpy(one, flat, sizeof one); sp_sea_light_as(one, SPARKLES_W, cx, cy, R, .4f, 0, .5f, 1, 1, sp_sea_ink[1][0], &l);
    float v[360], lo = 999, hi = 0; int peaks = 0, jump = 0;
    for (int a = 0; a < 360; a++) { const float ang = a * SP_SEA_TAU / 360; const float f = .5f * l.wide; const int x = (int)(cx + f * R * cosf(ang)), y = (int)(cy + f * R * sinf(ang));   /* inside the short rays as well */ int c[2];
      for (int q = 0; q < 2; q++) { const uint16_t p = (q ? flat : one)[y * SPARKLES_W + x]; c[q] = (p >> 11) * 2 + (p >> 5 & 63) + (p & 31) * 2; }   /* about its brightness */ v[a] = (float)(c[0] - c[1]); lo = fminf(lo, v[a]); hi = fmaxf(hi, v[a]); }
    double H[9][2] = {{0}};                                                        /* rays: which of 4, 6 and 8 fold turns it shows most */
    for (int y = (int)(cy - R); y <= (int)(cy + R); y++) for (int x = (int)(cx - R); x <= (int)(cx + R); x++) {
      const float dx = x - cx, dy = y - cy, d = sqrtf(dx * dx + dy * dy) / R; if (d < .15f || d > .6f * l.reach) continue;
      const uint16_t p = one[y * SPARKLES_W + x], q = flat[y * SPARKLES_W + x]; const float w = (float)((p >> 11) * 2 + (p >> 5 & 63) + (p & 31) * 2 - (q >> 11) * 2 - (q >> 5 & 63) - (q & 31) * 2), th = atan2f(dy, dx);
      for (int n = 4; n <= 8; n += 2) { H[n][0] += w * cosf(n * th); H[n][1] += w * sinf(n * th); } }
    for (int n = 4; n <= 8; n += 2) if (hypot(H[n][0], H[n][1]) > hypot(H[peaks][0], H[peaks][1])) peaks = n;
    const int along = (int)lrintf(.4f / SP_SEA_TAU * 360 + 360) % 360, across = (along + 90) % 360;   /* its long axis lies along its turn */
    for (int y = 1; y < SPARKLES_H; y++) for (int x = 1; x < SPARKLES_W; x++) { const int d = abs((one[y * SPARKLES_W + x] >> 11) - (one[y * SPARKLES_W + x - 1] >> 11)); jump = d > jump ? d : jump; }
    const bool axis = l.wide < .8f;
    printf("Sea form %u: %s, %d rays (shows %d), light at half its width %.0f..%.0f (along %.0f, across %.0f), steps %d\n", k, axis ? "one long axis" : "even", l.rays, peaks, lo, hi, v[along], v[across], jump);
    if (!l.rays) assert(hi - lo <= 6);                                           /* a plain glow is round */
    else if (axis) assert(v[along] > v[across] + 6);                             /* or longer one way */
    else assert(peaks == l.rays);                                                 /* or has its rays, all alike */
    assert(jump <= 3); seen_rays[l.rays]++; }   /* a plain glow is round */
  assert(seen_rays[0] && seen_rays[4] && seen_rays[6] && seen_rays[8]);
}

int main(void) {
  for (int style = 0; style < SP_STYLES; style++) { soon(style); tap(style); holds(style); drag(style); budget(style); moments(style); on_a_session(style); }
  outlines(); rays();
  puts("sparkle_finger: several at once, of all sizes and shapes, moving, within the old cost, in both styles: PASS");
  return 0;
}
