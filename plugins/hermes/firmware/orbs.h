#pragma once
/* Glowing orbs ("lava lamp") background for the Helper page.
 *
 * Six soft metaballs: field f = sum_i (r_i^2 / (d_i^2 + 1))^2 evaluated ONLY on a coarse
 * ORBS_GW x ORBS_GH grid (4 px spacing), each node reduced to an intensity (0..127) and a
 * warmth (0..7, the field-weighted hue of the orbs covering it). Pixels are bilinearly
 * interpolated from the grid with integer steps and mapped through a small dithered RGB565
 * palette LUT (deep violet -> magenta glow -> coral/amber cores), so the cost per frame is
 * GW*GH*6 field evaluations + one interpolation/LUT lookup per pixel.
 *
 * Motion is wall-clock (seconds, never per-frame): idle = slow drift, listening = they melt into
 * one soft light round the one you talk to (orbs_gather), which swells with your voice, running =
 * faster orbit and brighter, done = calm. Deliberately a different palette from Sparkles' pale
 * blue. Native LCD RGB565 (red in the high bits). */
#include <math.h>
#include <stdint.h>
#include <string.h>

#define ORBS_W 368
#define ORBS_H 448
#define ORBS_PIXELS (ORBS_W * ORBS_H)
/* Field grid: 8 px (was 4). The glow is smooth metaballs, and the bilinear spans below hide the grid.
 * 4x fewer field samples; the Ask page render was 49 of its 52 ms in this field (measured on device). */
#define ORBS_STEP 8
#define ORBS_SHIFT2 6  /* log2(ORBS_STEP^2) */
#define ORBS_GW (ORBS_W / ORBS_STEP + 1)
#define ORBS_GH (ORBS_H / ORBS_STEP + 1)
#define ORBS_MAX 7
#define ORBS_COUNT 6
#define ORBS_LEVELS 128
#define ORBS_WARM 8

typedef enum { ORBS_IDLE, ORBS_LISTEN, ORBS_RUN, ORBS_DONE } orbs_mode;
/* tint: per-bot accent (0 sunny yellow, 1 warm orange, 2 pale cream), all in the white/yellow/orange family. */
#define ORBS_HEARD 6
typedef struct {
  float time, phase, speed, energy, level, orbit; int ready, tint;
  int from; float fade;        /* orbs_tint: the bot before, and how much of its accent is still in the light (1..0) */
  float gx, gy, gr, pull;      /* orbs_gather: where, how far it reaches while it is quiet, how much is wanted (0..1) */
  float gather;                /* 0 = every orb on its own way .. 1 = one light round (gx, gy) */
  float heard[ORBS_HEARD];     /* the voice, each step a little later and softer: it runs outwards through the light */
} orbs_motion;

static unsigned orbs_field_samples, orbs_field_evals;

static inline float orbs_clamp(float v, float a, float b) { return v < a ? a : (v > b ? b : v); }

static inline void orbs_targets(orbs_mode mode, float level, float *speed, float *energy, float *orbit) {
  switch (mode) {
    case ORBS_LISTEN: *speed = 1.25f; *energy = 0.95f + 0.35f * level; *orbit = 0; break;
    case ORBS_RUN: *speed = 3.4f; *energy = 1.6f; *orbit = 1; break;
    case ORBS_DONE: *speed = 0.45f; *energy = 0.6f; *orbit = 0; break;
    default: *speed = 1.0f; *energy = 0.8f; *orbit = 0; break;
  }
}

/* The page says every tick where its character is and how much the light should come to him. */
static inline void orbs_gather(orbs_motion *m, float x, float y, float reach, float pull) { m->gx = x; m->gy = y; m->gr = reach; m->pull = pull; }

/* Another bot: his accent comes into the light slowly. (Setting m->tint itself changes it at once.) */
#define ORBS_TINT_S .55f
static inline void orbs_tint(orbs_motion *m, int tint) {
  if (tint == m->tint) return;
  m->from = m->tint; m->tint = tint; m->fade = 1;
}

/* The page's two clocks start over now and then: a float that ran for three days would no longer take steps of 10 ms, and
 * everything would stand still. What swings by `time` does so in whole tenths of a radian a second, by `phase` in whole
 * thousandths, so it goes on without a jump; a blink or a glance of Kotaro's may come at another moment. */
#define ORBS_TIME_ROUND 3141.5927f   /* 1000 pi: 52 minutes */
#define ORBS_PHASE_ROUND 6283.1853f  /* 2000 pi */

/* Exponential approach with wall-clock dt: identical for one big or many small steps within
 * a smooth segment. Level: fast attack, slower release. */
static inline void orbs_advance(orbs_motion *m, float dt, orbs_mode mode, float level) {
  if (!m || !(dt > 0)) return;
  if (dt > 5) dt = 5;
  level = orbs_clamp(level, 0, 1);
  float speed, energy, orbit;
  orbs_targets(mode, mode == ORBS_LISTEN ? level : 0, &speed, &energy, &orbit);
  if (!m->ready) { m->speed = speed; m->energy = energy; m->orbit = orbit; m->ready = 1; }
  float k = 1 - expf(-dt * 2.2f);
  float target_level = level; /* listening voice, or the reply "talking" */
  float kl = 1 - expf(-dt * (target_level > m->level ? 18.f : 5.f));
  float start_speed = m->speed;
  m->speed += (speed - m->speed) * k;
  m->energy += (energy - m->energy) * k;
  m->orbit += (orbit - m->orbit) * k;
  m->level += (target_level - m->level) * kl;
  m->gather += (m->pull - m->gather) * (1 - expf(-dt * (m->pull > m->gather ? 7.f : 3.5f)));
  if (fabsf(m->pull - m->gather) < .004f) m->gather = m->pull;
  for (int i = 0; i < ORBS_HEARD; i++) {
    float v = i ? m->heard[i - 1] : (mode == ORBS_LISTEN ? level : 0);
    m->heard[i] += (v - m->heard[i]) * (1 - expf(-dt * (v > m->heard[i] ? 24.f : 9.f)));
  }
  m->phase += dt * 0.5f * (start_speed + m->speed) * 0.35f;
  m->time += dt;
  if (m->phase >= ORBS_PHASE_ROUND) m->phase -= ORBS_PHASE_ROUND;
  if (m->time >= ORBS_TIME_ROUND) m->time -= ORBS_TIME_ROUND;
  m->fade = orbs_clamp(m->fade - dt / ORBS_TINT_S, 0, 1);
}

/* Orb centres/radii (screen pixels). Returns the orb count. */
static inline int orbs_layout(const orbs_motion *m, float *x, float *y, float *r) {
  static const float base_x[ORBS_COUNT] = {92, 276, 150, 232, 70, 300};
  static const float base_r[ORBS_COUNT] = {70, 62, 54, 76, 46, 50};
  static const float wy[ORBS_COUNT] = {0.61f, 0.47f, 0.73f, 0.39f, 0.83f, 0.55f};
  static const float wx[ORBS_COUNT] = {0.29f, 0.37f, 0.23f, 0.31f, 0.41f, 0.19f};
  float phase = m->phase, swell = 1 + 0.55f * m->level, orbit = orbs_clamp(m->orbit, 0, 1), come = m->gather * (2 - m->gather) * .94f;
  for (int i = 0; i < ORBS_COUNT; i++) {
    float p = phase + i * 1.7f;
    float lx = base_x[i] + 46 * sinf(p * wx[i] * 3.1f + i);
    float ly = 224 + 150 * sinf(p * wy[i] * 2.3f + i * 2.1f);
    float a = phase * 0.9f + i * 6.2831853f / ORBS_COUNT;
    float rr = 92 + 22 * sinf(phase * 1.3f + i);
    float ox = 184 + rr * cosf(a), oy = 214 + rr * 1.15f * sinf(a);
    x[i] = lx + (ox - lx) * orbit;
    y[i] = ly + (oy - ly) * orbit;
    x[i] += (m->gx - x[i]) * come;   /* they flow into him, and melt into his light on the way */
    y[i] += (m->gy - y[i]) * come;
    float pulse = 1 + 0.06f * sinf(m->time * (1.4f + 0.3f * i) + i);
    r[i] = base_r[i] * swell * pulse * (1 - 0.06f * orbit);
  }
  return ORBS_COUNT;
}

/* The accent in the light: bot `to`'s, with `u` (0..1) of bot `from`'s still in it. */
typedef struct { int to, from; float u; } orbs_tone;
static inline orbs_tone orbs_tone_of(int to, int from, float fade) {
  if (to < 0 || to > 2) to = 0;
  if (from < 0 || from > 2) from = 0;
  fade = orbs_clamp(fade, 0, 1);
  return (orbs_tone){to, fade > 0 ? from : to, fade * fade * (3 - 2 * fade)};
}
static inline float orbs_by(const float v[3], const orbs_tone *n) { return v[n->to] + (v[n->from] - v[n->to]) * n->u; }

static uint16_t orbs_lut[4][ORBS_WARM][ORBS_LEVELS];
static int orbs_lut_ready, orbs_lut_dark;
static orbs_tone orbs_lut_tone;
static float orbs_lut_glow;   /* how much of the gathered light's own colours is in the table */
/* Colour theme (theme.h, set by the renderer before orbs_render): 0 = the light paper below, 1 = Dark:
 * the same warm orbs glowing as embers on black paper (AMOLED pixels off), dimmer so the Ask page's
 * light ink stays readable over them. */
static int orbs_theme_dark;

static inline float orbs_mix(float a, float b, float t) { return a + (b - a) * t; }

/* Light theme: warm-white paper, orbs glow from pale lemon halos to golden-yellow cores with just a
 * hint of amber at the very centre. t = how bright (0..1), warm = each orb's hue: sunny yellow ..
 * golden; tint = the bot's accent, a shift of the core, rim and halo colours (0 = none). */
static inline void orbs_colour_light(const orbs_tone *n, float warm, float t, float out[3]) {
  static const float core_g[3] = {0, -26, -48}, core_b[3] = {0, -6, 52}, rim_g[3] = {0, -30, -46}, rim_b[3] = {0, -20, 44};
  static const float halo_g[3] = {0, -12, -26}, halo_b[3] = {0, -28, 18};  /* coding: coral rose like its bot */
  float R, G, B;
  float cr = orbs_mix(255, 252, warm), cg = orbs_mix(206, 186, warm) + orbs_by(core_g, n), cb = orbs_mix(40, 30, warm) + orbs_by(core_b, n);
  float er = orbs_mix(255, 255, warm), eg = orbs_mix(226, 212, warm) + orbs_by(rim_g, n), eb = orbs_mix(86, 70, warm) + orbs_by(rim_b, n);
  float hr = 255, hg = orbs_mix(246, 240, warm) + orbs_by(halo_g, n), hb = orbs_mix(196, 184, warm) + orbs_by(halo_b, n);  /* lemon halo */
  if (t < 0.16f) {            /* warm white paper */
    float u = t / 0.16f;
    R = 255; G = orbs_mix(252, 247, u); B = orbs_mix(247, 238, u);
  } else if (t < 0.46f) {     /* soft peach halo */
    float u = (t - 0.16f) / 0.30f; u = u * u * (3 - 2 * u);
    R = orbs_mix(255, hr, u); G = orbs_mix(247, hg, u); B = orbs_mix(238, hb, u);
  } else if (t < 0.60f) {     /* glowing orange rim */
    float u = (t - 0.46f) / 0.14f;
    R = orbs_mix(hr, er, u); G = orbs_mix(hg, eg, u); B = orbs_mix(hb, eb, u);
  } else {                    /* molten orange core with a hot golden centre */
    float u = (t - 0.60f) / 0.40f;
    R = orbs_mix(er, cr, u); G = orbs_mix(eg, cg, u); B = orbs_mix(eb, cb, u);
    if (u > 0.8f) { float h = (u - 0.8f) / 0.2f; R = orbs_mix(R, 250, h * .35f); G = orbs_mix(G, 170, h * .35f); B = orbs_mix(B, 30, h * .35f); }
  }
  out[0] = R; out[1] = G; out[2] = B;
}
/* Dark: black paper -> deep ember halo -> amber rim -> golden-orange core (the light stops and per-bot
 * accent shifts, scaled down). The brightest stays near (176,92,16): a soft glow that keeps the
 * bubbles' light ink readable and most of the panel dark. */
static inline void orbs_colour_dark(const orbs_tone *n, float warm, float t, float out[3]) {
  static const float core_g[3] = {0, -10, -18}, core_b[3] = {0, -2, 22}, rim_g[3] = {0, -10, -16}, rim_b[3] = {0, -5, 18};
  static const float halo_g[3] = {0, -3, -7}, halo_b[3] = {0, -5, 7};
  float R, G, B;
  float cr = orbs_mix(166, 162, warm), cg = orbs_mix(92, 80, warm) + orbs_by(core_g, n), cb = orbs_mix(16, 10, warm) + orbs_by(core_b, n);
  float er = orbs_mix(124, 120, warm), eg = orbs_mix(62, 54, warm) + orbs_by(rim_g, n), eb = orbs_mix(12, 8, warm) + orbs_by(rim_b, n);
  float hr = 52, hg = orbs_mix(25, 22, warm) + orbs_by(halo_g, n), hb = orbs_mix(7, 5, warm) + orbs_by(halo_b, n);
  if (t < 0.16f) {            /* black paper */
    float u = t / 0.16f;
    R = orbs_mix(0, 5, u); G = orbs_mix(0, 2, u); B = 0;
  } else if (t < 0.46f) {     /* deep ember halo */
    float u = (t - 0.16f) / 0.30f; u = u * u * (3 - 2 * u);
    R = orbs_mix(5, hr, u); G = orbs_mix(2, hg, u); B = orbs_mix(0, hb, u);
  } else if (t < 0.60f) {     /* amber rim */
    float u = (t - 0.46f) / 0.14f;
    R = orbs_mix(hr, er, u); G = orbs_mix(hg, eg, u); B = orbs_mix(hb, eb, u);
  } else {                    /* golden-orange core */
    float u = (t - 0.60f) / 0.40f;
    R = orbs_mix(er, cr, u); G = orbs_mix(eg, cg, u); B = orbs_mix(eb, cb, u);
    if (u > 0.8f) { float h = (u - 0.8f) / 0.2f; R = orbs_mix(R, 176, h * .35f); G = orbs_mix(G, 86, h * .35f); B = orbs_mix(B, 12, h * .35f); }
  }
  out[0] = R; out[1] = G; out[2] = B;
}
/* The gathered light: nearly white where it is strongest, right behind him, then golden, apricot, and
 * a breath of rose before it is gone. The two rows are its two sides (warm 0 and 1), which slowly turn. */
static inline void orbs_colour_glow(int dark, const orbs_tone *n, float warm, float t, float out[3]) {
#define ORBS_STOPS 7
  static const float at[ORBS_STOPS] = {0, .10f, .24f, .40f, .56f, .74f, 1};
  static const uint8_t ramp[2][2][ORBS_STOPS][3] = {
    {{{255, 252, 247}, {255, 246, 226}, {255, 230, 180}, {255, 207, 112}, {255, 208, 92}, {255, 230, 154}, {255, 249, 228}},
     {{255, 252, 247}, {255, 241, 229}, {255, 217, 188}, {255, 189, 132}, {255, 194, 106}, {255, 224, 158}, {255, 249, 230}}},
    {{{0, 0, 0}, {16, 7, 1}, {58, 27, 5}, {126, 67, 12}, {190, 112, 26}, {238, 168, 64}, {255, 226, 156}},
     {{0, 0, 0}, {18, 5, 3}, {66, 21, 11}, {138, 54, 24}, {198, 96, 34}, {240, 156, 70}, {255, 222, 160}}}};
  static const float shift_g[3] = {0, -16, -20}, shift_b[3] = {0, -10, 24};   /* the bot's accent */
  const float shift[3] = {0, orbs_by(shift_g, n), orbs_by(shift_b, n)};
  int k = 1;
  while (k < ORBS_STOPS - 1 && t > at[k]) k++;
  float u = orbs_clamp((t - at[k - 1]) / (at[k] - at[k - 1]), 0, 1), strong = 4 * t * (1 - t) * (dark ? .6f : 1.f);
  for (int c = 0; c < 3; c++) {
    const uint8_t (*a)[3] = ramp[dark][0], (*b)[3] = ramp[dark][1];
    out[c] = orbs_clamp(orbs_mix(orbs_mix(a[k - 1][c], a[k][c], u), orbs_mix(b[k - 1][c], b[k][c], u), warm) + shift[c] * strong, 0, 255);
  }
}
static inline void orbs_build_lut_glow(orbs_tone tone, float glow) {
  static const float bayer[4] = {-0.375f, 0.125f, 0.375f, -0.125f};
  const int dark = orbs_theme_dark != 0;
  for (int w = 0; w < ORBS_WARM; w++)
    for (int i = 0; i < ORBS_LEVELS; i++) {
      float t = i / (float)(ORBS_LEVELS - 1), warm = w / (float)(ORBS_WARM - 1), a[3] = {0}, b[3] = {0};
      if (glow < 1) (dark ? orbs_colour_dark : orbs_colour_light)(&tone, warm, t, a);
      if (glow > 0) orbs_colour_glow(dark, &tone, warm, t, b);
      for (int c = 0; c < 3; c++) a[c] = glow <= 0 ? a[c] : (glow >= 1 ? b[c] : orbs_mix(a[c], b[c], glow));
      for (int ph = 0; ph < 4; ph++) {
        float d = bayer[ph];
        int r = (int)(a[0] / 8 + d + 0.5f), g = (int)(a[1] / 4 + d + 0.5f), bl = (int)(a[2] / 8 + d + 0.5f);
        r = r < 0 ? 0 : (r > 31 ? 31 : r); g = g < 0 ? 0 : (g > 63 ? 63 : g); bl = bl < 0 ? 0 : (bl > 31 ? 31 : bl);
        if (dark && t < 0.02f) r = g = bl = 0;  /* true black where there is no glow: those pixels stay off */
        orbs_lut[ph][w][i] = (uint16_t)((r << 11) | (g << 5) | bl);
      }
    }
  orbs_lut_ready = 1;
  orbs_lut_tone = tone;
  orbs_lut_dark = dark;
  orbs_lut_glow = glow;
}
static inline void orbs_build_lut(int tint) { orbs_build_lut_glow(orbs_tone_of(tint, tint, 0), 0); }

/* The one light round (gx, gy): strongest behind him and softly gone further out. Its edge is never quite
 * a circle, and turns; it breathes, and opens with the voice, which reaches the outside a little later. */
typedef struct { float x, y, in, far2, s2, c2, s3, c3, hx, hy, on, heard[ORBS_HEARD]; } orbs_light;
static inline void orbs_light_now(orbs_light *l, const orbs_motion *m, float near) {
  const float t = m->time, R = m->gr * (.72f + .28f * near) * (1 + .03f * sinf(t * 1.9f));
  *l = (orbs_light){.x = m->gx, .y = m->gy, .in = 1 / fmaxf(R, 1), .far2 = 9 * R * R, .on = near * (2 - near)};
  l->s2 = .050f * sinf(t * .9f); l->c2 = .050f * cosf(t * .9f);
  l->s3 = .035f * sinf(t * -1.3f); l->c3 = .035f * cosf(t * -1.3f);
  l->hx = .5f * cosf(t * .5f); l->hy = .5f * sinf(t * .5f);
  for (int i = 0; i < ORBS_HEARD; i++) l->heard[i] = m->heard[i];
}
static inline float orbs_light_at(const orbs_light *l, float px, float py, float *side) {
  const float dx = px - l->x, dy = py - l->y, d2 = dx * dx + dy * dy;
  if (d2 >= l->far2) { *side = .5f; return 0; }
  const float d = sqrtf(d2) + .001f, ux = dx / d, uy = dy / d;
  float q = d * l->in * (1 + 2 * ux * uy * l->s2 + (ux * ux - uy * uy) * l->c2 + uy * (3 * ux * ux - uy * uy) * l->s3 + ux * (ux * ux - 3 * uy * uy) * l->c3);
  const float when = orbs_clamp((q - .5f) * 2.6f, 0, ORBS_HEARD - 1.001f); const int k = (int)when;
  const float v = orbs_mix(l->heard[k], l->heard[k + 1], when - k);
  q /= 1 + .44f * v;
  *side = .5f + ux * l->hx + uy * l->hy;
  const float q3 = q * q * q;
  return l->on * (.80f + .20f * v) / (1 + q3 * (1 + .5f * q3));
}

static uint8_t orbs_gi[ORBS_GH][ORBS_GW], orbs_gw[ORBS_GH][ORBS_GW];

/* One line of the light as orbs_render drew it last (the page puts it back over what sinks into it). Integer
 * bilinear: row lerp of the two grid rows (scaled x8), then 8-pixel spans (x64). */
static inline void orbs_row(int yy, uint16_t *row) {
  int ri[ORBS_GW], rw[ORBS_GW], gy = yy / ORBS_STEP, fy = yy % ORBS_STEP;
  const uint8_t *i0 = orbs_gi[gy], *i1 = orbs_gi[gy + 1], *w0 = orbs_gw[gy], *w1 = orbs_gw[gy + 1];
  for (int gx = 0; gx < ORBS_GW; gx++) {
    ri[gx] = i0[gx] * (ORBS_STEP - fy) + i1[gx] * fy;
    rw[gx] = w0[gx] * (ORBS_STEP - fy) + w1[gx] * fy;
  }
  const uint16_t (*lut0)[ORBS_LEVELS] = orbs_lut[(yy & 1) * 2], (*lut1)[ORBS_LEVELS] = orbs_lut[(yy & 1) * 2 + 1];
  for (int gx = 0; gx < ORBS_GW - 1; gx++) {
    int a = ri[gx] * ORBS_STEP, da = ri[gx + 1] - ri[gx], b = rw[gx] * ORBS_STEP + ORBS_STEP * ORBS_STEP / 2, db = rw[gx + 1] - rw[gx];
    uint16_t *out = row + gx * ORBS_STEP;
    for (int k = 0; k < ORBS_STEP; k += 2) {
      out[k] = lut0[b >> ORBS_SHIFT2][a >> ORBS_SHIFT2];
      a += da; b += db;
      out[k + 1] = lut1[b >> ORBS_SHIFT2][a >> ORBS_SHIFT2];
      a += da; b += db;
    }
  }
}

static inline void orbs_render(const orbs_motion *m, uint16_t *p) {
  static const float warmth[ORBS_COUNT] = {1.0f, 0.45f, 0.8f, 0.6f, 0.95f, 0.35f};
  if (!m || !p) return;
  const float near = orbs_clamp(m->gather, 0, 1), far = orbs_clamp((1 - near) * 1.6f, 0, 1), loose = far * far * (3 - 2 * far);
  const orbs_tone tone = orbs_tone_of(m->tint, m->from, m->fade), *was = &orbs_lut_tone;
  if (!orbs_lut_ready || was->to != tone.to || was->from != tone.from || was->u != tone.u || orbs_lut_dark != (orbs_theme_dark != 0) || orbs_lut_glow != near) orbs_build_lut_glow(tone, near);
  float x[ORBS_MAX], y[ORBS_MAX], r[ORBS_MAX], r2[ORBS_MAX];
  int n = orbs_layout(m, x, y, r);
  for (int i = 0; i < n; i++) r2[i] = r[i] * r[i];
  float gain = (0.62f + 0.48f * orbs_clamp(m->energy, 0, 2)) * 0.5f * (ORBS_LEVELS - 1) * loose;
  orbs_light light = {0};
  if (near > 0) orbs_light_now(&light, m, near);
  orbs_field_samples = orbs_field_evals = 0;
  for (int gy = 0; gy < ORBS_GH; gy++) {
    float py = (float)(gy * ORBS_STEP);
    for (int gx = 0; gx < ORBS_GW; gx++) {
      float px = (float)(gx * ORBS_STEP), f = 0, fw = 0;
      if (near < 1) {
        for (int i = 0; i < n; i++) {
          float dx = px - x[i], dy = py - y[i], v = r2[i] / (dx * dx + dy * dy + 1);
          v *= v;  /* squared kernel: tight glowing balls that still merge like wax */
          f += v; fw += v * warmth[i];
        }
        orbs_field_evals += (unsigned)n;
      }
      float level = f * gain, soft = level / (1 + level * (1.0f / (ORBS_LEVELS - 1)));  /* soft knee, no flat clip */
      float w = f > 1e-6f ? fw / f : 0;
      if (near > 0) {   /* both lights, as two lights add up */
        float side, on = orbs_light_at(&light, px, py, &side);
        soft += on * (ORBS_LEVELS - 1 - soft);
        w += (side - w) * near;
      }
      orbs_gi[gy][gx] = (uint8_t)(soft > ORBS_LEVELS - 1 ? ORBS_LEVELS - 1 : soft);
      orbs_gw[gy][gx] = (uint8_t)(w * (ORBS_WARM - 1) + 0.5f);
    }
    orbs_field_samples += ORBS_GW;
  }
  for (int yy = 0; yy < ORBS_H; yy++) orbs_row(yy, p + yy * ORBS_W);
}
