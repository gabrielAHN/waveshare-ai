/* Sparkles style "Sea": soft powder blue waves and one sparkle per open Hermes session (sparkles_sea.h).
 * A sparkle is a compact crystal, never a star; it turns, leans and changes size with every wave; working ones are large,
 * idle ones small. A finger moves one, or slowly makes its own. HOST SIMULATION ONLY. */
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
    assert(dark >= 90);          /* light everywhere: no dark troughs */
    assert(step <= 44);          /* soft: a crest is no hard line (one dither step is up to 21 in this sum) */
    if (!f) memcpy(first, px, sizeof px);
    if (f == 1) { long moved = 0; for (int i = 0; i < SPARKLES_PIXELS; i++) moved += px[i] != first[i]; assert(moved > SPARKLES_PIXELS / 4); }
  }
  int worst = 0; for (int i = 0; i < SPARKLES_PIXELS; i++) { int d = apart(px[i], first[i]); if (d > worst) worst = d; }
  assert(worst <= 28);           /* the same picture again after a loop, but for a dither step */
  /* The waves come toward us, one place further every SP_SEA_STEP, where each goes on as the same wave; they never cross. */
  for (float t = .01f; t < SP_SEA_LOOP - SP_SEA_STEP; t += .37f) for (int n = 0; n < SP_SEA_WAVES; n++) {
    const float left = SP_SEA_STEP - fmodf(t, SP_SEA_STEP); const sp_sea_wave a = sp_sea_wave_at(n, t), b = sp_sea_wave_at(n, t + left * .9f), d = sp_sea_wave_at(n + 1, t + SP_SEA_STEP);
    assert(b.y > a.y && b.p == a.p && d.y > b.y && d.p == a.p && d.q == a.q && d.r == a.r && d.dir == a.dir);
  }
  for (float t = 0; t < SP_SEA_LOOP; t += .4f) {
    c.time = t; assert(sparkles_render_direct(&c, px, SPARKLES_PIXELS));
    for (int n = 0; n < SP_SEA_WAVES; n++) for (int i = 0; i < SP_DEEP_W; i++) assert(sp_sea->crest[n + 1][i] < 0 || sp_sea->crest[n + 1][i] > sp_sea->crest[n][i] + 4);   /* on the panel */
  }
}

/* One sparkle per open session, each to be seen; nothing for a stale feed or with Sparkles off. */
static void one_per_session(void) {
  for (int n = 0; n <= 12; n += 3) {
    open_page(); sessions(n - n / 3, n / 3); run(3);
    assert(open_stars() == n && sp_sea_spark_n == n);
    sp_sea_spark at[16]; memcpy(at, sp_sea->spark, sizeof(sp_sea_spark) * (size_t)n);
    sparkles_state c = s.input.scene; static sp_sea_star keep[SP_SEA_MAX]; memcpy(keep, sp_sea->star, sizeof keep); const unsigned kn = sp_sea_n;
    sp_sea_n = 0; c.bubble_count = 0; assert(sparkles_render_direct(&c, bare, SPARKLES_PIXELS)); memcpy(sp_sea->star, keep, sizeof keep); sp_sea_n = kn;
    long seen = 0;
    for (int i = 0; i < n; i++) {                       /* a clear body where it is, and room between them */
      int hit = 0, all = 0;
      for (int y = -8; y <= 8; y++) for (int x = -8; x <= 8; x++) { int X = (int)at[i].x + x, Y = (int)at[i].y + y; all++; hit += apart(px[Y * SPARKLES_W + X], bare[Y * SPARKLES_W + X]) > 24; }
      assert(hit > all * 7 / 10); seen++;
      for (int j = 0; j < i; j++) assert(hypotf(at[i].x - at[j].x, at[i].y - at[j].y) > (at[i].size + at[j].size) * .8f);
    }
    assert(seen == n);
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

/* Its shape: a compact body with no arms, as wide as it should be. Drawn over dark and over light water, what covers both
 * is the crystal. Its area against that of the ellipse with the same spread: a disc 1, a square .95, a star with four
 * arms well below. */
static void not_a_star(void) {
  static uint16_t flat[2][SPARKLES_PIXELS], one[2][SPARKLES_PIXELS];
  float least = 9, most = 0, longest = 0;
  for (int b = 0; b < 2; b++) for (int y = 0; y < SPARKLES_H; y++) for (int x = 0; x < SPARKLES_W; x++) flat[b][y * SPARKLES_W + x] = sp_sea_pal[sp_sea_dither[y & 3][x & 3]][b ? 215 : 25];
  for (int k = 0; k < 160; k++) {
    memcpy(one, flat, sizeof one);
    const float a = SP_SEA_TAU * sp_random((uint32_t)k + 5);
    sp_sea_spark o = {.key = sp_hash((uint32_t)k + 1), .x = 184.3f, .y = 220.6f, .size = k & 1 ? 32.f : 19.f, .work = (float)(k & 1), .amp = 1, .w = {cosf(a), sinf(a), -a, 3}};
    for (int b = 0; b < 2; b++) sp_sea_crystal(&o, 7.f + k * 1.37f, one[b], SPARKLES_W);
    double m = 0, mx = 0, my = 0, xx = 0, yy = 0, xy = 0; float far = 0;
    for (int i = 0; i < SPARKLES_PIXELS; i++) {
      if (apart(one[0][i], one[1][i]) * 2 > apart(flat[0][i], flat[1][i])) continue;
      const int x = i % SPARKLES_W, y = i / SPARKLES_W;
      m++; mx += x; my += y; xx += (double)x * x; yy += (double)y * y; xy += (double)x * y;
      far = fmaxf(far, hypotf(x + .5f - o.x, y + .5f - o.y));
    }
    assert(m > 100); mx /= m; my /= m; xx = xx / m - mx * mx; yy = yy / m - my * my; xy = xy / m - mx * my;
    const double both = xx * yy - xy * xy, mid = (xx + yy) / 2, off = sqrt(mid * mid - both);
    least = fminf(least, (float)(m / (4 * 3.14159265 * sqrt(both)))); most = fmaxf(most, far / o.size); longest = fmaxf(longest, (float)sqrt((mid + off) / (mid - off)));
  }
  printf("its body fills at least %.2f of the ellipse of its spread; farthest pixel %.2f of its size; at most %.2f times as long as wide\n", least, most, longest);
  assert(least > .92f && most < 1.3f && longest < 2.2f);
}

/* While one wave passes, it grows and shrinks, bobs and turns; never in a jump. */
static void rides_the_wave(void) {
  open_page(); sessions(4, 3); run(3);
  float lo[7], hi[7], y0[7], y1[7], turned[7] = {0}, lean0[7], lean1[7], last[7]; sp_sea_spark was[7];
  for (int i = 0; i < 7; i++) { lo[i] = y0[i] = lean0[i] = 1e9f; hi[i] = y1[i] = lean1[i] = -1e9f; }
  for (int f = 0; f < (int)(SP_SEA_STEP * 30.3f); f++) {
    frame(false, 0, 0); assert(sp_sea_spark_n == 7);
    for (int i = 0; i < 7; i++) {
      const sp_sea_spark *o = NULL; for (int k = 0; k < 7; k++) if (sp_sea->spark[k].key == sp_deep_key(id_of(i))) o = &sp_sea->spark[k];
      assert(o); lo[i] = fminf(lo[i], o->size); hi[i] = fmaxf(hi[i], o->size); y0[i] = fminf(y0[i], o->y); y1[i] = fmaxf(y1[i], o->y);
      lean0[i] = fminf(lean0[i], o->w.slope); lean1[i] = fmaxf(lean1[i], o->w.slope);
      if (f) {
        assert(fabsf(o->size - was[i].size) < .06f * o->size && fabsf(o->y - was[i].y) < 2.2f && fabsf(o->x - was[i].x) < 2.2f);
        float d = o->w.turn - last[i]; d -= SP_SEA_TAU * roundf(d / SP_SEA_TAU); assert(fabsf(d) < .25f); turned[i] += d;
      }
      was[i] = *o; last[i] = o->w.turn;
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
      const float t = 7 + f * (SP_SEA_LOOP / 1200); sp_sea_water(t); const sp_sea_ride w = sp_sea_ride_at(x, y, t);
      float d = w.turn - before; d -= SP_SEA_TAU * roundf(d / SP_SEA_TAU); before = w.turn;
      if (f) { assert(fabsf(d) < .3f && fabsf(w.h) <= 1 && fabsf(w.slope) <= 1); sum += d; }
    }
    assert(fabsf(sum - SP_SEA_WAVES * SP_SEA_TAU) < .05f);
  }
}

/* It sparkles: its sides flash white again and again, and between that it is not white. */
static void glitters(void) {
  open_page(); sessions(1, 0); run(3);
  int flashes = 0, low = 1 << 30, high = 0, was[3] = {0};
  for (int f = 0; f < 360; f++) {
    frame(false, 0, 0); const sp_sea_spark *o = &sp_sea->spark[0]; int white = 0;
    for (int y = (int)(o->y - o->size); y < o->y + o->size; y++) for (int x = (int)(o->x - o->size); x < o->x + o->size; x++) { int c[3]; rgb(px[y * SPARKLES_W + x], c); white += c[0] > 244 && c[1] > 244 && c[2] > 244; }
    low = white < low ? white : low; high = white > high ? white : high;
    was[0] = was[1]; was[1] = was[2]; was[2] = white; flashes += f > 2 && was[1] > was[0] && was[1] >= was[2] && was[1] > 300;
  }
  printf("white pixels of one: %d..%d, %d flashes in 12 s\n", low, high, flashes);
  assert(high > low * 3 && flashes >= 6);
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

/* A finger on a sparkle: it grows and goes along, slowly; let go, it returns. */
static void finger_on_one(void) {
  open_page(); sessions(5, 3); run(3);
  for (int i = 0; i < 8; i += 7) {
    const float home_x = star(i)->x, home_y = star(i)->y, size = star(i)->sr; const int fx = (int)star(i)->sx, fy = (int)star(i)->sy;
    hold(.1f, fx, fy); assert(star(i)->grip && star(i)->sr < size * 1.25f && sp_own_n == 0);         /* nothing jumps */
    hold(1.4f, fx, fy); assert(star(i)->sr > size * 1.1f && star(i)->swell > .7f);
    const int tx = fx > 184 ? fx - 110 : fx + 110, ty = fy > 224 ? fy - 60 : fy + 60; float px0 = star(i)->sx;
    for (int k = 0; k < 75; k++) { frame(true, fx + (tx - fx) * (k < 40 ? k : 40) / 40, fy + (ty - fy) * (k < 40 ? k : 40) / 40); assert(fabsf(star(i)->sx - px0) < 14); px0 = star(i)->sx; }
    assert(fabsf(star(i)->sx - tx) < 16 && star(i)->sy < ty && open_stars() == 8);                 /* above the fingertip, where it can be seen */
    run(6); assert(!star(i)->grip || star(i)->swell < .02f); assert(fabsf(star(i)->ox) < 3 && fabsf(star(i)->oy) < 3 && star(i)->x == home_x && star(i)->y == home_y);
  }
}

/* A finger on open water makes sparkles of its own: slowly, larger the longer it stays, small ones on its way; soon after
 * the finger has gone only the sessions' are left. */
static void finger_on_water(void) {
  open_page(); sessions(2, 0); run(3);
  int fx = 0, fy = 0; float best = 0;
  for (int y = 150; y < 400; y += 10) for (int x = 60; x < 310; x += 10) { float d = fminf(hypotf(star(0)->sx - x, star(0)->sy - y), hypotf(star(1)->sx - x, star(1)->sy - y)); if (d > best) { best = d; fx = x; fy = y; } }
  frame(true, fx, fy); frame(false, 0, 0); assert(sp_own_n == 1 && open_stars() == 2);                          /* a tap */
  run(1); assert(sp_own_n == 1 && sp_owns[0].r > 6 && sp_owns[0].r < 20 && sp_sea_spark_n == 3);
  run(4); assert(sp_own_n == 0 && sp_sea_spark_n == 2);
  float last = 0; for (int k = 0; k < 90; k++) { frame(true, fx, fy); assert(sp_own_n == 1 && sp_owns[0].r >= last && sp_owns[0].r - last < (k ? 1.5f : 6)); last = sp_owns[0].r; if (k == 6) assert(last < 14); }
  assert(last > 45); run(SP_OWN_LIFE + .3f); assert(sp_own_n == 0 && open_stars() == 2);                         /* a hold */
  int most = 0; for (int k = 0; k < 60; k++) { frame(true, 40 + k * 5, 330 - k * 2); if ((int)sp_own_n > most) most = (int)sp_own_n; }
  assert(most >= 4 && most <= 14); run(SP_OWN_LIFE + 1.f); assert(sp_own_n == 0 && open_stars() == 2 && sp_sea_spark_n == 2);   /* a drag */
  for (int i = 0; i < 2; i++) assert(fabsf(star(i)->ox) < 4 && fabsf(star(i)->oy) < 4);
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

/* A pixel mixed over keeps its dither: no ink leaves it as it was, full ink is the ink, half way nothing bands. */
static void mixing(void) {
  for (int q = 0; q < 8; q++) for (int l = 0; l < 256; l++) {
    uint16_t p = sp_sea_pal[q][l]; const uint16_t before = p; sp_sea_mix(&p, q, 0x123456, 0); assert(p == before);
    sp_sea_mix(&p, q, 0xffffff, 256); assert(p == 0xffff);
  }
  for (int l = 0; l < 256; l++) {                        /* mean over the dither, against the ink mixed without it */
    double got = 0; for (int q = 0; q < 8; q++) { uint16_t p = sp_sea_pal[q][l]; sp_sea_mix(&p, q, 0x808080, 128); int c[3]; rgb(p, c); got += c[0] / 8.; }
    double was = 0; for (int q = 0; q < 8; q++) { int c[3]; rgb(sp_sea_pal[q][l], c); was += c[0] / 8.; }
    assert(fabs(got - (was + 128) / 2) < 5);
  }
}

int main(void) {
  water(); one_per_session(); working_is_larger(); not_a_star(); rides_the_wave(); glitters(); changes(); finger_on_one(); finger_on_water(); bounds(); mixing();
  assert(sizeof *sp_sea <= 36 * 1024);
  printf("Sea: %u bytes; powder blue waves, one crystal per session that turns and swells with them, finger, bounds: PASS\n", (unsigned)sizeof *sp_sea);
  return 0;
}
