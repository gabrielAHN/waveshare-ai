/* Sparkles style "Sea": light on soft, powder blue water, one sparkle per open Hermes session (sparkles_sea.h).
 * A sparkle is light and nothing drawn: a round glow that comes into focus for the moment it flashes; it turns, leans and
 * changes size with every wave; working ones are large, idle ones small. A finger moves one, or slowly makes its own.
 * HOST SIMULATION ONLY. */
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "home_render.h"

static home_ui s;
static int64_t now = 1000000;
static uint16_t px[SPARKLES_PIXELS], bare[SPARKLES_PIXELS];
static void rgb(uint16_t p, int c[3]) { c[0] = (p >> 11) * 255 / 31; c[1] = ((p >> 5) & 63) * 255 / 63; c[2] = (p & 31) * 255 / 31; }
static int apart(uint16_t a, uint16_t b) { int x[3], y[3]; rgb(a, x); rgb(b, y); return abs(x[0] - y[0]) + abs(x[1] - y[1]) + abs(x[2] - y[2]); }
static uint64_t id_of(int i) { return UINT64_C(0x9e3779b97f4a7c15) * (uint64_t)(i + 3); }
/* `working` busy sessions, then `idle` quiet ones. */
static void sessions(int working, int idle) {
  s.live = (live_state){.valid = true, .count = (uint16_t)(working + idle), .idle_count = (uint16_t)idle, .flags = working ? LIVE_FLAG_MEASURED : 0};
  for (int i = 0; i < working + idle; i++) { s.live.ids[i] = id_of(i); s.live.idle[i] = i >= working; }
}
static void frame(bool down, int x, int y) {
  for (int k = 0; k < 3; k++) home_sample(&s, now += 11000, down, x, y);
  s.live_now_us = now; s.live.received_us = now;
  assert(home_render(&s, px, SPARKLES_PIXELS));
}
static void run(float seconds) { for (int k = 0; k < (int)(seconds * 30); k++) frame(false, 0, 0); }
static void hold(float seconds, int x, int y) { for (int k = 0; k < (int)(seconds * 30); k++) frame(true, x, y); }
static const sp_sea_star *star(int i) { for (unsigned k = 0; k < sp_sea_n; k++) if (sp_sea->star[k].key == sp_deep_key(id_of(i)) && sp_sea->star[k].gone < 0) return &sp_sea->star[k]; return NULL; }
static int open_stars(void) { int n = 0; for (unsigned k = 0; k < sp_sea_n; k++) n += sp_sea->star[k].gone < 0; return n; }
static void open_page(void) {
  memset(&s, 0, sizeof s); s.page = SPARKLES; home_sparkle_entry(&s); s.input.scene.style = s.input.scene.style_from = SP_SEA;
  s.input.stamp_us = now += 5000000; frame(false, 0, 0);
}

/* The water alone: powder blue (#B0E0E6), light, soft, in motion, over the whole panel, and without a seam in time. */
static void water(void) {
  sparkles_state c = {.style = SP_SEA, .style_from = SP_SEA};
  static uint16_t first[SPARKLES_PIXELS];
  for (int f = 0; f <= 48; f++) {
    c.time = 100.5f + f * (SP_SEA_LOOP / 48);
    assert(sparkles_render_direct(&c, px, SPARKLES_PIXELS) && sp_sea_spark_n == 0);
    long sum[3] = {0}, edge[3] = {0}, in[3] = {0}, ne = 0, ni = 0; int dark = 255, step = 0;
    for (int y = 0; y < SPARKLES_H; y++) for (int x = 0; x < SPARKLES_W; x++) {
      int v[3]; rgb(px[y * SPARKLES_W + x], v);
      for (int k = 0; k < 3; k++) sum[k] += v[k];
      if (v[0] < dark) dark = v[0];
      if (x) { int d = apart(px[y * SPARKLES_W + x], px[y * SPARKLES_W + x - 1]); if (d > step) step = d; }
      if (y) { int d = apart(px[y * SPARKLES_W + x], px[(y - 1) * SPARKLES_W + x]); if (d > step) step = d; }
      if (x < 2 || x >= SPARKLES_W - 2) { for (int k = 0; k < 3; k++) edge[k] += v[k]; ne++; }
      else if (x < 12 || x >= SPARKLES_W - 12) { for (int k = 0; k < 3; k++) in[k] += v[k]; ni++; }
    }
    const int want[3] = {176, 224, 230};
    for (int k = 0; k < 3; k++) { assert(labs(sum[k] / SPARKLES_PIXELS - want[k]) <= 16); assert(labs(edge[k] / ne - in[k] / ni) <= 6); }
    assert(dark >= 90);          /* light everywhere: no dark hollows */
    assert(step <= 64);          /* soft: a crest is no hard line (the grain alone is up to 56 in this sum) */
    if (!f) memcpy(first, px, sizeof px);
    if (f == 1) { long moved = 0; for (int i = 0; i < SPARKLES_PIXELS; i++) moved += px[i] != first[i]; assert(moved > SPARKLES_PIXELS / 4); }
  }
  int worst = 0; for (int i = 0; i < SPARKLES_PIXELS; i++) { int d = apart(px[i], first[i]); if (d > worst) worst = d; }
  assert(worst <= 28);           /* the same picture again after a loop, but for one step of the panel */
  /* Without the grain it is smooth: no two places side by side on the grid differ much. */
  for (float t = 0; t < SP_SEA_LOOP; t += .7f) {
    sp_sea_water(t);
    for (int j = 0; j < SP_DEEP_H; j++) for (int i = 1; i < SP_DEEP_W; i++) assert(abs(sp_sea->grid[j * SP_DEEP_W + i] - sp_sea->grid[j * SP_DEEP_W + i - 1]) <= 12);
  }
  /* Down the panel there are always more waves between a place and the horizon, so none folds over another; they come toward
   * us, and in one loop a whole number passes every place. */
  for (float t = 0; t < SP_SEA_LOOP; t += .31f) for (int x = 0; x < SPARKLES_W; x += 23) for (int y = 4; y < SPARKLES_H; y += 4) assert(sp_sea_waves(x, y, t) > sp_sea_waves(x, y - 4, t) + .001f);
  for (int x = 10; x < SPARKLES_W; x += 60) for (int y = 10; y < SPARKLES_H; y += 60) assert(fabsf(sp_sea_waves(x, y, 0) - sp_sea_waves(x, y, SP_SEA_LOOP) - SP_SEA_LOOP / SP_SEA_STEP) < .01f);
}

/* One sparkle per open session, each to be seen; nothing for a stale feed or with Sparkles off. */
static void one_per_session(void) {
  for (int n = 0; n <= 12; n += 3) {
    open_page(); sessions(n - n / 3, n / 3); run(3);
    assert(open_stars() == n && sp_sea_spark_n == n);
    sp_sea_spark at[16]; memcpy(at, sp_sea->spark, sizeof(sp_sea_spark) * (size_t)n);
    sparkles_state c = s.input.scene; static sp_sea_star keep[SP_SEA_MAX]; memcpy(keep, sp_sea->star, sizeof keep); const unsigned kn = sp_sea_n;
    sp_sea_n = 0; c.bubble_count = 0; assert(sparkles_render_direct(&c, bare, SPARKLES_PIXELS)); memcpy(sp_sea->star, keep, sizeof keep); sp_sea_n = kn;
    for (int i = 0; i < n; i++) {                       /* clearly lighter in the middle than the water right round it, and room between them */
      float in = 0, by = 0; int ni = 0, nb = 0;
      for (int y = 0; y < SPARKLES_H; y++) for (int x = 0; x < SPARKLES_W; x++) {
        const float d = hypotf(x + .5f - at[i].x, y + .5f - at[i].y); if (d > 1.3f * at[i].size) continue;
        int c[3]; rgb(px[y * SPARKLES_W + x], c); const float l = .3f * c[0] + .59f * c[1] + .11f * c[2];
        if (d < 4) { in += l; ni++; } else if (d > at[i].size) { by += l; nb++; }
      }
      assert(ni && nb && in / ni - by / nb > 15);
      for (int j = 0; j < i; j++) assert(hypotf(at[i].x - at[j].x, at[i].y - at[j].y) > (at[i].size + at[j].size) * .8f);
    }
    if (!n) for (int i = 0; i < SPARKLES_PIXELS; i++) assert(px[i] == bare[i]);
  }
  sessions(3, 2); run(2); assert(open_stars() == 5);
  s.live.valid = false; run(1); assert(open_stars() == 0 && sp_sea_spark_n == 0);      /* no answer: only water */
  sessions(3, 2); run(1); s.session_off = true; run(1); assert(open_stars() == 0 && sp_sea_spark_n == 0); s.session_off = false;
}

/* A working one is the larger one, at any wave and with any traits. */
static void working_is_larger(void) {
  sp_sea_crowd = 1;
  for (uint32_t k = 1; k < 300; k++) {
    sp_sea_star w = {.key = sp_hash(k), .work = 1, .born = -99}, i = {.key = sp_hash(k + 7777), .work = 0, .born = -99};
    assert(sp_sea_size(&w, 0) * sp_sea_heave(-1, 1) > sp_sea_size(&i, 0) * sp_sea_heave(1, 0));    /* even in a hollow, against a crest */
    assert(sp_sea_size(&i, 0) * sp_sea_heave(-1, 0) * sp_sea_near(0) > 11);                       /* and an idle one is never a speck */
  }
}

/* Its shape. Out of focus a round glow; in focus a small round point in the middle of that glow, with four fine rays. What
 * is bright is round, and the rays are only seen in the faint light outside it: with a bright middle drawn out along them it
 * would be a diamond, a drawn star or a crystal. It only ever fades from the middle out, and it has no edge: from a pixel to
 * the next there is never a jump. */
static void only_light(void) {
  static uint16_t flat[SPARKLES_PIXELS], one[SPARKLES_PIXELS]; static float lit[SPARKLES_PIXELS];
  for (int k = 0; k < 48; k++) {
    const float sharp = (k % 3) * .5f, R = k & 1 ? 36.f : 20.f, turn = SP_SEA_TAU * sp_random((uint32_t)k + 5), lean = .3f * (sp_random((uint32_t)k + 6) * 2 - 1), cx = 184.3f, cy = 220.6f;
    memset(lit, 0, sizeof lit);
    for (int q = 0; q < 8; q++) {                                    /* over every step of the grain: what is left is the light */
      for (int i = 0; i < SPARKLES_PIXELS; i++) flat[i] = sp_sea_pal[(sp_sea_grain[i / SPARKLES_W % SP_SEA_GRAIN][i % SPARKLES_W % SP_SEA_GRAIN] + q) & 7][60];
      memcpy(one, flat, sizeof one);
      for (int y = 0; y < SP_SEA_GRAIN; y++) for (int x = 0; x < SP_SEA_GRAIN; x++) sp_sea_grain[y][x] = (sp_sea_grain[y][x] + q) & 7;
      sp_sea_light(one, SPARKLES_W, cx, cy, R, turn, lean, .5f, .45f + .55f * sharp, sharp, sp_sea_ink[1][0]);
      for (int y = 0; y < SP_SEA_GRAIN; y++) for (int x = 0; x < SP_SEA_GRAIN; x++) sp_sea_grain[y][x] = (sp_sea_grain[y][x] + 8 - q) & 7;
      for (int i = 0; i < SPARKLES_PIXELS; i++) { int a[3], b[3]; rgb(one[i], a); rgb(flat[i], b); lit[i] += (a[0] - b[0]) / 8.f; }
    }
    const float mid = lit[220 * SPARKLES_W + 184]; float shortest[2] = {99, 99}, longest[2] = {0, 0}, jump = 0;
    for (int y = 170; y < 270; y++) for (int x = 130; x < 240; x++) {
      const float v = lit[y * SPARKLES_W + x]; if (hypotf(x + .5f - cx, y + .5f - cy) > R + 1) assert(v == 0);
      jump = fmaxf(jump, fmaxf(fabsf(v - lit[y * SPARKLES_W + x - 1]), fabsf(v - lit[(y - 1) * SPARKLES_W + x])));
    }
    for (int a = 0; a < 90; a++) for (int e = 0; e < 2; e++) {       /* how far out it is still at 60 % and at 8 %; whole pixels: never lighter again by more than one step */
      const float ca = cosf(a * SP_SEA_TAU / 90), sa = sinf(a * SP_SEA_TAU / 90); float r = 0, last = mid;
      for (; r < R; r += .5f) { const float v = lit[(int)(cy + r * sa) * SPARKLES_W + (int)(cx + r * ca)]; assert(v <= last + jump); last = fminf(last, v); if (v < mid * (e ? .08f : .60f)) break; }
      shortest[e] = fminf(shortest[e], r); longest[e] = fmaxf(longest[e], r);
    }
    assert(mid > 70 && jump < (14 + 12 * sharp) * (R > 30 ? 1 : 1.6f));
    assert(shortest[0] > longest[0] * (sharp > .9f ? .50f : .55f));   /* round, in focus too */
    if (sharp == 0) assert(shortest[1] > longest[1] * .62f);
    if (sharp == 1) {                                                /* half way out: light all the way round, and four rays that are seen, faint and fine */
      float v[180], sorted[180], hi = 0; int wide = 0;
      for (int a = 0; a < 180; a++) {
        const float x = cx - .5f + .5f * R * cosf(a * SP_SEA_TAU / 180), y = cy - .5f + .5f * R * sinf(a * SP_SEA_TAU / 180), fx = x - (int)x, fy = y - (int)y; const float *q = lit + (int)y * SPARKLES_W + (int)x;
        v[a] = (q[0] * (1 - fx) + q[1] * fx) * (1 - fy) + (q[SPARKLES_W] * (1 - fx) + q[SPARKLES_W + 1] * fx) * fy; hi = fmaxf(hi, v[a]);
      }
      for (int a = 0; a < 180; a++) { int j = a; for (; j && sorted[j - 1] > v[a]; j--) sorted[j] = sorted[j - 1]; sorted[j] = v[a]; }
      const float between = sorted[90];                              /* most of the circle lies between the rays */
      for (int a = 0; a < 180; a++) wide += v[a] > (between + hi) / 2;
      assert(sorted[0] > 3 && between > mid * .15f && hi > between * 1.6f && hi < mid * .6f && wide < 180 / 6);
    }
  }
}

/* While one wave passes, it grows and shrinks, bobs and turns; never in a jump. */
static void rides_the_wave(void) {
  open_page(); sessions(4, 3); run(3);
  float lo[7], hi[7], y0[7], y1[7], turned[7] = {0}, lean0[7], lean1[7], last[7], lit[7] = {0}; sp_sea_spark was[7];
  for (int i = 0; i < 7; i++) { lo[i] = y0[i] = lean0[i] = 1e9f; hi[i] = y1[i] = lean1[i] = -1e9f; }
  for (int f = 0; f < (int)(SP_SEA_STEP * 30.3f); f++) {
    frame(false, 0, 0); assert(sp_sea_spark_n == 7);
    for (int i = 0; i < 7; i++) {
      const sp_sea_spark *o = NULL; for (int k = 0; k < 7; k++) if (sp_sea->spark[k].key == sp_deep_key(id_of(i))) o = &sp_sea->spark[k];
      assert(o); lo[i] = fminf(lo[i], o->size); hi[i] = fmaxf(hi[i], o->size); y0[i] = fminf(y0[i], o->y); y1[i] = fmaxf(y1[i], o->y);
      lean0[i] = fminf(lean0[i], o->w.slope); lean1[i] = fmaxf(lean1[i], o->w.slope);
      if (f) {
        assert(fabsf(o->size - was[i].size) < .06f * o->size && fabsf(o->y - was[i].y) < 2.2f && fabsf(o->x - was[i].x) < 2.2f && fabsf(sp_sea_flash(o, SP_SEA_TURN * fmodf(s.input.scene.time, SP_SEA_LOOP)) - lit[i]) < .34f);
        float d = o->w.turn - last[i]; d -= SP_SEA_TAU * roundf(d / SP_SEA_TAU); assert(fabsf(d) < .25f); turned[i] += d;
      }
      was[i] = *o; last[i] = o->w.turn; lit[i] = sp_sea_flash(o, SP_SEA_TURN * fmodf(s.input.scene.time, SP_SEA_LOOP));
    }
  }
  for (int i = 0; i < 7; i++) {
    assert(hi[i] > lo[i] * (i < 4 ? 1.45f : 1.30f));                       /* size */
    assert(y1[i] - y0[i] > 6 && lean0[i] < -.95f && lean1[i] > .95f);        /* up and down, over to both sides */
    assert(turned[i] > SP_SEA_TAU * .6f && turned[i] < SP_SEA_TAU * 1.4f);   /* round with the wave: no two are quite alike */
  }
  for (int at = 0; at < 4; at++) {                                         /* once for each wave: exactly, over them all */
    const float x = 60 + at * 80, y = 90 + at * 90; float sum = 0, before = 0;
    for (int f = 0; f <= 1200; f++) {
      const float t = 7 + f * (SP_SEA_LOOP / 1200); const sp_sea_ride w = sp_sea_ride_at(x, y, t);
      float d = w.turn - before; d -= SP_SEA_TAU * roundf(d / SP_SEA_TAU); before = w.turn;
      if (f) { assert(fabsf(d) < .3f && fabsf(w.h) <= 1 && fabsf(w.slope) <= 1); sum += d; }
    }
    assert(fabsf(sum - SP_SEA_LOOP / SP_SEA_STEP * SP_SEA_TAU) < .05f);
  }
}

/* It sparkles: again and again it flashes up white, and between that there is hardly any white in it. An idle one does so
 * once a wave and seldom in between. */
static void glitters(void) {
 for (int busy = 1; busy >= 0; busy--) {
  open_page(); sessions(busy, 1 - busy); run(3);
  int flashes = 0, low = 1 << 30, high = 0, turn = 0; bool up = false;
  for (int f = 0; f < 360; f++) {
    frame(false, 0, 0); const sp_sea_spark *o = &sp_sea->spark[0]; int white = 0;
    for (int y = (int)(o->y - o->size); y < o->y + o->size; y++) for (int x = (int)(o->x - o->size); x < o->x + o->size; x++) { int c[3]; rgb(px[y * SPARKLES_W + x], c); white += c[0] > 244 && c[1] > 244 && c[2] > 244; }
    low = white < low ? white : low; high = white > high ? white : high;
    if (up) { turn = white > turn ? white : turn; if (white < turn * .6f) { flashes += turn > 20; up = false; turn = white; } }   /* a flash: up by a good part, and down again */
    else { turn = white < turn ? white : turn; if (white > turn * 1.5f + 12) { up = true; turn = white; } }
  }
  printf("%s: white pixels %d..%d, %d flashes in 12 s\n", busy ? "working" : "idle", low, high, flashes);
  assert(high > low * 4); if (busy) assert(flashes >= 6); else assert(flashes >= 2 && flashes <= 5);
 }
}

/* Sessions come, go, start and stop: only the one it is about changes, and never at once. */
static void changes(void) {
  open_page(); sessions(4, 0); run(3);
  float x[4], y[4]; for (int i = 0; i < 4; i++) { x[i] = star(i)->x; y[i] = star(i)->y; }
  sessions(5, 0); frame(false, 0, 0); assert(open_stars() == 5 && star(4)->sr < 14); run(2.5f); assert(star(4)->sr > 20);      /* a new one comes up */
  for (int i = 0; i < 4; i++) assert(star(i)->x == x[i] && star(i)->y == y[i]);
  float last = star(4)->work; s.live.idle[4] = true; s.live.idle_count = 1;                                              /* it stops working */
  for (int k = 0; k < 120; k++) { frame(false, 0, 0); assert(star(4)->work <= last && last - star(4)->work < .08f); last = star(4)->work; }
  assert(last < .02f); s.live.idle[4] = false; s.live.idle_count = 0; float flash = 0;                                     /* and starts again, with a flash */
  for (int k = 0; k < 120; k++) { frame(false, 0, 0); assert(star(4)->work >= last && star(4)->work - last < .08f); last = star(4)->work;
    for (int i = 0; i < sp_sea_spark_n; i++) if (sp_sea->spark[i].key == star(4)->key) flash = fmaxf(flash, sp_sea->spark[i].flash); }
  assert(last > .98f && flash > .95f);
  sessions(4, 0); frame(false, 0, 0); assert(open_stars() == 4 && sp_sea_n == 5); run(SP_SEA_GONE + .1f); assert(sp_sea_n == 4 && sp_sea_spark_n == 4);
  for (int i = 0; i < 4; i++) assert(star(i)->x == x[i] && star(i)->y == y[i]);
  /* The page left and opened again: the same ones, in the same places, at once. */
  s.page = HOME; for (int k = 0; k < 100; k++) home_sample(&s, now += 33000, false, 0, 0);
  s.page = SPARKLES; home_sparkle_entry(&s); s.input.scene.style = s.input.scene.style_from = SP_SEA; frame(false, 0, 0);
  for (int i = 0; i < 4; i++) assert(star(i) && star(i)->x == x[i] && star(i)->sr > 20);
}

/* What the page drew for the finger's own number i. */
static const sp_sea_spark *drawn(unsigned i) { for (int k = 0; k < sp_sea_spark_n; k++) if (sp_sea->spark[k].key == sp_owns[i].k) return &sp_sea->spark[k]; return NULL; }
static float shine(const sp_sea_spark *o) { return sp_sea_flash(o, SP_SEA_TURN * fmodf(s.input.scene.time, SP_SEA_LOOP)); }
static bool small_only(unsigned most) { for (unsigned i = 0; i < sp_own_n; i++) if (sp_owns[i].full > 15.01f) return false; return sp_own_n >= 3 && sp_own_n <= most; }   /* a press on a session's: 3 to 5, none large */

/* A finger on a sparkle: it grows and goes along, slowly; let go, it returns. */
static void finger_on_one(void) {
  open_page(); sessions(5, 3); run(3);
  for (int i = 0; i < 8; i += 7) {
    const float home_x = star(i)->x, home_y = star(i)->y, size = star(i)->sr; const int fx = (int)star(i)->sx, fy = (int)star(i)->sy;
    hold(.1f, fx, fy); assert(star(i)->grip && star(i)->sr < size * 1.25f && small_only(5));         /* nothing jumps */
    hold(1.4f, fx, fy); assert(star(i)->sr > size * 1.1f && star(i)->swell > .7f);
    const int tx = fx > 184 ? fx - 110 : fx + 110, ty = fy > 224 ? fy - 60 : fy + 60; float px0 = star(i)->sx;
    for (int k = 0; k < 75; k++) { frame(true, fx + (tx - fx) * (k < 40 ? k : 40) / 40, fy + (ty - fy) * (k < 40 ? k : 40) / 40); assert(fabsf(star(i)->sx - px0) < 14); px0 = star(i)->sx; }
    assert(fabsf(star(i)->sx - tx) < 16 && star(i)->sy < ty && open_stars() == 8);                 /* above the fingertip, where it can be seen */
    for (int k = 0; k < sp_sea_spark_n; k++) if (sp_sea->spark[k].key == star(i)->key) assert(shine(&sp_sea->spark[k]) > SP_SEA_HELD * .9f);   /* and it shines there */
    run(6); assert(!star(i)->grip || star(i)->swell < .02f); assert(fabsf(star(i)->ox) < 3 && fabsf(star(i)->oy) < 3 && star(i)->x == home_x && star(i)->y == home_y);
    /* two quick taps between two pictures: both are for it, and each makes only a few small ones of the finger's own */
    const int qx = (int)star(i)->sx, qy = (int)star(i)->sy; const unsigned before = s.input.scene.press_n;
    for (int k = 0; k < 4; k++) home_sample(&s, now += 10000, k % 2 == 0, qx, qy);
    frame(false, 0, 0); run(.4f); assert(s.input.scene.press_n == before + 2 && star(i)->grip == before + 2 && small_only(12)); run(6);
  }
}

/* A finger on open water makes sparkles of its own, several at once, of all sizes (the numbers: sparkle_finger_test.c);
 * soon after the finger has gone only the sessions' are left. */
static void finger_on_water(void) {
  open_page(); sessions(2, 0); run(3);
  int fx = 0, fy = 0; float best = 0;
  for (int y = 150; y < 400; y += 10) for (int x = 60; x < 310; x += 10) { float d = fminf(hypotf(star(0)->sx - x, star(0)->sy - y), hypotf(star(1)->sx - x, star(1)->sy - y)); if (d > best) { best = d; fx = x; fy = y; } }
  frame(true, fx, fy); frame(false, 0, 0); run(.5f); assert(sp_own_n >= 3 && sp_own_n <= 6 && open_stars() == 2);   /* a tap */
  run(.5f); assert(sp_own_n >= 3 && sp_sea_spark_n == 2 + (int)sp_own_n);
  run(4); assert(sp_own_n == 0 && sp_sea_spark_n == 2);
  for (int k = 0; k < 90; k++) frame(true, fx, fy);                                                           /* a hold */
  assert(sp_own_n >= 12 && sp_own_n <= SP_OWN_MAX); run(SP_OWN_LIFE + .3f); assert(sp_own_n == 0 && open_stars() == 2);
  int most = 0; for (int k = 0; k < 60; k++) { frame(true, 40 + k * 5, 330 - k * 2); if ((int)sp_own_n > most) most = (int)sp_own_n; }
  assert(most >= 10 && most <= SP_OWN_MAX); run(SP_OWN_LIFE + 1.f); assert(sp_own_n == 0 && open_stars() == 2 && sp_sea_spark_n == 2);   /* a drag */
  for (int i = 0; i < 2; i++) assert(fabsf(star(i)->ox) < 4 && fabsf(star(i)->oy) < 4);
  /* As light as the rest: grown in, none is a speck; each glints as it comes, and let go, each goes on its way without a jump. */
  static float x[SP_OWN_MAX], y[SP_OWN_MAX]; static uint32_t key[SP_OWN_MAX]; int glints = 0; unsigned n = 0;
  for (int k = 0; k < 78; k++) {
    frame(true, fx - 60 + k, fy);
    for (unsigned i = 0; i < sp_own_n; i++) { const sp_sea_spark *o = drawn(i); if (!o) continue; if (sp_owns[i].age > .8f) assert(o->size > 12.5f); glints += sp_owns[i].age < .4f && o->flash > .3f; }
  }
  assert(glints > 20);
  for (unsigned i = 0; i < sp_own_n; i++) { const sp_sea_spark *o = drawn(i); if (o) { x[n] = o->x; y[n] = o->y; key[n++] = o->key; } }
  for (int k = 0; k < 45; k++) {
    frame(false, 0, 0);
    for (unsigned j = 0; j < n; j++) for (unsigned i = 0; i < sp_own_n; i++) if (sp_owns[i].k == key[j]) { const sp_sea_spark *o = drawn(i); if (!o) continue; assert(hypotf(o->x - x[j], o->y - y[j]) < 4); x[j] = o->x; y[j] = o->y; }
  }
}

/* Along every edge what a finger makes stays whole: no light is cut off by the side of the screen. */
static void finger_along_the_edge(void) {
  for (int side = 0; side < 3; side++) {
    open_page(); sessions(0, 0); run(1); int seen = 0;
    for (int k = 0; k < 150; k++) {
      const int along = 40 + (k < 60 ? k : 60) * 5, x = side == 0 ? along : side == 1 ? 1 : 366, y = side == 0 ? 1 : along;
      frame(k < 60, x, y);
      for (int i = 0; i < sp_sea_spark_n; i++) {
        const sp_sea_spark *o = &sp_sea->spark[i]; seen++;
        assert(o->x - o->size > -.5f && o->x + o->size < SPARKLES_W + .5f && o->y - o->size > -.5f && o->y + o->size < SPARKLES_H + .5f);
      }
    }
    assert(seen > 200);
  }
  /* The same for a session's light that is pulled there: into every corner and against every side. */
  for (int to = 0; to < 8; to++) {
    static const short at[8][2] = {{0, 0}, {184, 0}, {367, 0}, {367, 224}, {367, 447}, {184, 447}, {0, 447}, {0, 224}};
    open_page(); sessions(3, 2); run(2);
    const float fx = star(0)->sx, fy = star(0)->sy; float out = 0;
    for (int k = 0; k < 90; k++) {
      const float t = k < 30 ? k / 30.f : 1;
      frame(true, (int)(fx + (at[to][0] - fx) * t), (int)(fy + (at[to][1] - fy) * t));
      const sp_sea_star *b = star(0);
      if (b->grip) out = fmaxf(out, fmaxf(fmaxf(b->sr - b->sx, b->sx + b->sr - SPARKLES_W), fmaxf(b->sr - b->sy, b->sy + b->sr - SPARKLES_H)));
    }
    if (out > .5f) fprintf(stderr, "pulled to %d,%d: %.1f px of it off the screen\n", at[to][0], at[to][1], out);
    assert(star(0)->grip && star(0)->swell > .9f && out <= .5f);
  }
}

/* All places taken, and in the same moment one session closes and another opens: the new one has its light from the next
 * picture on, and the others stay as they are. */
static void full_and_one_changes(void) {
  open_page(); sessions(LIVE_MAX, 0); run(3); assert(open_stars() == LIVE_MAX);
  float x[LIVE_MAX]; for (int i = 0; i < LIVE_MAX; i++) x[i] = star(i)->x;
  s.live.ids[40] = id_of(LIVE_MAX + 5); frame(false, 0, 0); frame(false, 0, 0);
  assert(open_stars() == LIVE_MAX && star(LIVE_MAX + 5) && !star(40));
  for (int i = 0; i < LIVE_MAX; i++) if (i != 40) assert(star(i)->x == x[i]);
}

/* A full roster, whatever its ids look like, and presses at every edge: never a pixel outside the frame, every one told apart. */
static void bounds(void) {
  uint16_t *room = calloc(SPARKLES_PIXELS + 2 * SPARKLES_W, sizeof *room); assert(room); uint16_t *out = room + SPARKLES_W;
  for (int kind = 0; kind < 3; kind++) {
    uint64_t ids[LIVE_MAX]; uint8_t idle[LIVE_MAX];
    for (unsigned i = 0; i < LIVE_MAX; i++) { ids[i] = kind == 0 ? i + 1 : kind == 1 ? (uint64_t)(i + 1) << 32 : UINT64_MAX - i; idle[i] = i % 3 == 0; }
    sparkles_state c = {.time = 1000.f * (kind + 1), .style = SP_SEA, .style_from = SP_SEA, .bubble_ids = ids, .bubble_idle = idle, .bubble_count = LIVE_MAX};
    for (int i = 0; i < SPARKLES_W; i++) room[i] = room[SPARKLES_W + SPARKLES_PIXELS + i] = 0xbeef;
    for (int f = 0; f < 200; f++) {
      const float x[5] = {-1, 1, -1, 1, 0}, y[5] = {-1, -1, 1, 1, 0}; sparkles_advance(&c, .05f, x[f / 40], y[f / 40], f % 40 < 32);
      assert(sparkles_render_direct(&c, out, SPARKLES_PIXELS) && sp_sea_n <= SP_SEA_MAX && sp_sea_spark_n <= SP_SEA_SPARKS);
    }
    assert(open_stars() == LIVE_MAX);
    for (int i = 0; i < SPARKLES_W; i++) assert(room[i] == 0xbeef && room[SPARKLES_W + SPARKLES_PIXELS + i] == 0xbeef);
  }
  free(room);
  assert(!sparkles_render_direct(&s.input.scene, px, SPARKLES_PIXELS - 1) && !sparkles_render_direct(NULL, px, SPARKLES_PIXELS));
}

/* A pixel mixed over keeps its grain: no ink leaves it as it was, full ink is the ink, half way nothing bands. */
static void mixing(void) {
  for (int q = 0; q < 8; q++) for (int l = 0; l < 256; l++) {
    uint16_t p = sp_sea_pal[q][l]; const uint16_t before = p; sp_sea_mix(&p, q, 0x123456, 0); assert(p == before);
    sp_sea_mix(&p, q, 0xffffff, 256); assert(p == 0xffff);
  }
  for (int l = 0; l < 256; l++) {                        /* mean over the grain, against the ink mixed without it */
    double got = 0; for (int q = 0; q < 8; q++) { uint16_t p = sp_sea_pal[q][l]; sp_sea_mix(&p, q, 0x808080, 128); int c[3]; rgb(p, c); got += c[0] / 8.; }
    double was = 0; for (int q = 0; q < 8; q++) { int c[3]; rgb(sp_sea_pal[q][l], c); was += c[0] / 8.; }
    assert(fabs(got - (was + 128) / 2) < 6);            /* one step of the panel is 8 */
  }
}

int main(void) {
  water(); one_per_session(); working_is_larger(); only_light(); rides_the_wave(); glitters(); changes(); finger_on_one(); finger_on_water(); finger_along_the_edge(); full_and_one_changes(); bounds(); mixing();
  assert(sizeof *sp_sea <= 32 * 1024);
  printf("Sea: %u bytes; powder blue water, one light per session that flashes, turns and swells with the waves, finger, bounds: PASS\n", (unsigned)sizeof *sp_sea);
  return 0;
}
