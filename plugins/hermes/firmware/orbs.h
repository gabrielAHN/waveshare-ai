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
static uint16_t orbs_lut[4][ORBS_WARM][ORBS_LEVELS];
static int orbs_lut_ready, orbs_lut_dark, orbs_lut_accent;
static orbs_tone orbs_lut_tone;
static float orbs_lut_glow;   /* how much of the gathered light's own colours is in the table */
/* The theme (theme.h), set by the renderer before orbs_render: Light = soft lights on warm white paper, 1 = Dark: the same
 * lights as embers on black paper (AMOLED pixels off), dimmer so the Ask page's light ink stays readable over them; and
 * the accent, 0 Orange .. 4 Purple. */
static int orbs_theme_dark, orbs_theme_accent;

static inline float orbs_mix(float a, float b, float t) { return a + (b - a) * t; }

/* The lights of every theme, [Light, Dark][accent]. An orb, from outside in: `near` the paper, its halo, its rim, its core,
 * and a hint of `hot` in the very middle; the pairs are the two ends of the orbs' own hues (warm 0 and 1). `glow`: the light
 * that gathers round Kotaro, from the paper to right behind him, where it is nearly white (orbs_light); its two sides slowly
 * turn. `bot`: what bots 1 and 2 add to the halo, the rim, the core and the glow, so that another bot's light is a little
 * another one. Orange is the golden light the page always had (pale lemon, golden yellow, a hint of amber; coral rose for bot
 * 2). The others are the accent's own hue, its two ends to either side of it, as light as the golden ones are to the eye
 * (OKLCH), so that what is written over them reads the same; tests/host/ask_theme_test.c holds all of it. */
#define ORBS_ACCENTS 5
#define ORBS_STOPS 7
enum { ORBS_HALO, ORBS_RIM, ORBS_CORE, ORBS_GLOW, ORBS_PARTS };
typedef struct {
  uint8_t near[3], halo[2][3], rim[2][3], core[2][3], hot[3];
  uint8_t glow[2][ORBS_STOPS][3];
  int8_t bot[2][ORBS_PARTS][3];
} orbs_palette;
static const orbs_palette orbs_palettes[2][ORBS_ACCENTS] = {
  {
    {   /* Orange */
      .near = {255, 247, 238}, .halo = {{255, 246, 196}, {255, 240, 184}}, .rim = {{255, 226, 86}, {255, 212, 70}},
      .core = {{255, 206, 40}, {252, 186, 30}}, .hot = {250, 170, 30},
      .glow = {{{255, 252, 247}, {255, 246, 226}, {255, 230, 180}, {255, 207, 112}, {255, 208, 92}, {255, 230, 154}, {255, 249, 228}},
               {{255, 252, 247}, {255, 241, 229}, {255, 217, 188}, {255, 189, 132}, {255, 194, 106}, {255, 224, 158}, {255, 249, 230}}},
      .bot = {{{0, -12, -28}, {0, -30, -20}, {0, -26, -6}, {0, -16, -10}}, {{0, -26, 18}, {0, -46, 44}, {0, -48, 52}, {0, -20, 24}}},
    },
    {   /* Blue */
      .near = {247, 251, 255}, .halo = {{224, 241, 255}, {222, 237, 255}}, .rim = {{162, 214, 255}, {164, 204, 255}},
      .core = {{111, 194, 255}, {117, 179, 255}}, .hot = {96, 174, 255},
      .glow = {{{255, 252, 247}, {239, 248, 255}, {204, 232, 255}, {151, 209, 255}, {134, 203, 255}, {192, 227, 255}, {244, 250, 255}},
               {{255, 252, 247}, {241, 247, 255}, {210, 230, 255}, {166, 205, 255}, {152, 198, 255}, {200, 224, 255}, {245, 250, 255}}},
      .bot = {{{-3, 1, 0}, {-11, 3, 0}, {-22, 4, 0}, {-13, 3, 0}}, {{3, -1, 0}, {10, -2, 0}, {16, -4, 0}, {11, -4, 0}}},
    },
    {   /* Green */
      .near = {246, 252, 248}, .halo = {{218, 248, 223}, {206, 247, 225}}, .rim = {{153, 230, 167}, {118, 227, 177}},
      .core = {{101, 214, 128}, {0, 208, 144}}, .hot = {20, 202, 122},
      .glow = {{{255, 252, 247}, {238, 251, 239}, {198, 242, 204}, {136, 228, 154}, {118, 222, 141}, {187, 238, 195}, {243, 252, 244}},
               {{255, 252, 247}, {235, 251, 242}, {188, 243, 215}, {109, 231, 176}, {82, 226, 166}, {176, 240, 207}, {241, 252, 246}}},
      .bot = {{{5, 0, -4}, {14, -2, -12}, {31, -3, -17}, {18, -3, -14}}, {{-3, 1, 5}, {-13, 1, 12}, {-62, 1, 17}, {-20, 1, 15}}},
    },
    {   /* Pink */
      .near = {255, 248, 250}, .halo = {{255, 234, 238}, {255, 228, 239}}, .rim = {{255, 191, 204}, {255, 178, 212}},
      .core = {{255, 155, 179}, {255, 133, 192}}, .hot = {255, 122, 177},
      .glow = {{{255, 252, 247}, {255, 243, 245}, {255, 219, 226}, {255, 184, 199}, {255, 172, 190}, {255, 212, 220}, {255, 247, 248}},
               {{255, 252, 247}, {255, 243, 248}, {255, 218, 233}, {255, 181, 214}, {255, 169, 208}, {255, 210, 229}, {255, 246, 250}}},
      .bot = {{{0, 0, -3}, {0, 2, -10}, {0, 3, -15}, {0, 1, -11}}, {{0, -1, 4}, {0, -2, 11}, {-1, -3, 17}, {0, -3, 13}}},
    },
    {   /* Purple */
      .near = {251, 249, 255}, .halo = {{243, 234, 255}, {236, 231, 255}}, .rim = {{221, 193, 255}, {205, 189, 255}},
      .core = {{206, 161, 255}, {183, 156, 255}}, .hot = {187, 142, 255},
      .glow = {{{255, 252, 247}, {249, 244, 255}, {236, 220, 255}, {218, 185, 255}, {213, 175, 255}, {232, 212, 255}, {251, 247, 255}},
               {{255, 252, 247}, {247, 245, 255}, {230, 223, 255}, {206, 190, 255}, {200, 181, 255}, {224, 215, 255}, {249, 248, 255}}},
      .bot = {{{4, -2, 0}, {11, -5, 0}, {15, -8, 0}, {12, -6, 0}}, {{-3, 1, 0}, {-9, 4, 0}, {-14, 7, 0}, {-11, 5, 0}}},
    },
  }, {
    {   /* Orange */
      .near = {5, 2, 0}, .halo = {{52, 25, 7}, {52, 22, 5}}, .rim = {{124, 62, 12}, {120, 54, 8}},
      .core = {{166, 92, 16}, {162, 80, 10}}, .hot = {176, 86, 12},
      .glow = {{{0, 0, 0}, {16, 7, 1}, {58, 27, 5}, {126, 67, 12}, {190, 112, 26}, {238, 168, 64}, {255, 226, 156}},
               {{0, 0, 0}, {18, 5, 3}, {66, 21, 11}, {138, 54, 24}, {198, 96, 34}, {240, 156, 70}, {255, 222, 160}}},
      .bot = {{{0, -3, -5}, {0, -10, -5}, {0, -10, -2}, {0, -16, -10}}, {{0, -7, 7}, {0, -16, 18}, {0, -18, 22}, {0, -20, 24}}},
    },
    {   /* Blue */
      .near = {1, 2, 6}, .halo = {{0, 30, 56}, {5, 25, 58}}, .rim = {{0, 76, 128}, {14, 64, 139}},
      .core = {{0, 108, 179}, {24, 90, 190}}, .hot = {15, 104, 205},
      .glow = {{{0, 0, 0}, {1, 7, 17}, {0, 35, 63}, {0, 84, 140}, {0, 132, 217}, {114, 188, 255}, {204, 230, 255}},
               {{0, 0, 0}, {2, 6, 18}, {7, 31, 69}, {29, 77, 153}, {62, 125, 224}, {137, 183, 255}, {211, 228, 255}}},
      .bot = {{{-5, 2, -4}, {-11, 5, -14}, {-20, 7, -19}, {-37, 5, -10}}, {{8, -2, 0}, {28, -4, 1}, {37, -6, 2}, {26, -5, 1}}},
    },
    {   /* Green */
      .near = {0, 3, 1}, .halo = {{0, 37, 10}, {0, 34, 20}}, .rim = {{0, 90, 36}, {0, 82, 55}},
      .core = {{0, 127, 54}, {0, 115, 78}}, .hot = {0, 129, 76},
      .glow = {{{0, 0, 0}, {1, 9, 2}, {0, 41, 12}, {0, 96, 39}, {3, 151, 66}, {118, 201, 135}, {202, 234, 206}},
               {{0, 0, 0}, {0, 9, 4}, {0, 40, 24}, {0, 94, 63}, {0, 149, 102}, {93, 204, 155}, {195, 235, 214}}},
      .bot = {{{0, 1, -8}, {0, 1, -18}, {0, 2, -24}, {1, 2, -24}}, {{0, 0, 6}, {0, -1, 11}, {0, -1, 15}, {0, -1, 14}}},
    },
    {   /* Pink */
      .near = {5, 1, 2}, .halo = {{54, 14, 26}, {50, 10, 32}}, .rim = {{131, 37, 67}, {121, 30, 80}},
      .core = {{182, 55, 96}, {167, 45, 112}}, .hot = {185, 54, 115},
      .glow = {{{0, 0, 0}, {16, 3, 5}, {62, 12, 28}, {139, 41, 72}, {206, 78, 116}, {250, 148, 172}, {255, 217, 224}},
               {{0, 0, 0}, {15, 3, 8}, {59, 13, 38}, {134, 42, 91}, {199, 80, 141}, {244, 149, 193}, {255, 216, 232}}},
      .bot = {{{1, 0, -6}, {3, -1, -12}, {4, -1, -16}, {3, -1, -14}}, {{-2, 1, 5}, {-4, 2, 12}, {-5, 3, 15}, {-5, 2, 14}}},
    },
    {   /* Purple */
      .near = {2, 1, 6}, .halo = {{33, 18, 52}, {26, 16, 54}}, .rim = {{81, 45, 124}, {66, 42, 126}},
      .core = {{115, 66, 173}, {93, 61, 173}}, .hot = {112, 69, 185},
      .glow = {{{0, 0, 0}, {8, 4, 16}, {40, 21, 64}, {95, 58, 142}, {146, 99, 209}, {196, 162, 248}, {232, 220, 255}},
               {{0, 0, 0}, {7, 5, 17}, {35, 24, 67}, {84, 62, 148}, {131, 105, 217}, {183, 166, 255}, {226, 222, 255}}},
      .bot = {{{4, -1, -2}, {9, -4, -6}, {12, -5, -8}, {11, -4, -7}}, {{-5, 2, 2}, {-10, 3, 5}, {-14, 5, 6}, {-13, 5, 6}}},
    },
  }};
static inline const orbs_palette *orbs_palette_of(int dark, int accent) { return &orbs_palettes[dark != 0][accent >= 0 && accent < ORBS_ACCENTS ? accent : 0]; }
/* One channel of what the bot adds to a part of the light; while another bot comes, of both. */
static inline float orbs_by(const orbs_palette *p, const orbs_tone *n, int part, int c) {
  const float to = n->to ? p->bot[n->to - 1][part][c] : 0, from = n->from ? p->bot[n->from - 1][part][c] : 0;
  return to + (from - to) * n->u;
}
/* An orb on its own way, from outside in: the paper, `near`, its halo, its rim, its core, the middle. warm = the orb's own hue. */
enum { ORBS_ORB = 6 };
static inline void orbs_orb(const orbs_palette *p, int dark, const orbs_tone *n, float warm, float s[ORBS_ORB][3]) {
  static const float paper[3] = {255, 252, 247};
  for (int c = 0; c < 3; c++) {
    s[0][c] = dark ? 0 : paper[c];
    s[1][c] = p->near[c];
    s[2][c] = orbs_mix(p->halo[0][c], p->halo[1][c], warm) + orbs_by(p, n, ORBS_HALO, c);
    s[3][c] = orbs_mix(p->rim[0][c], p->rim[1][c], warm) + orbs_by(p, n, ORBS_RIM, c);
    s[4][c] = orbs_mix(p->core[0][c], p->core[1][c], warm) + orbs_by(p, n, ORBS_CORE, c);
    s[5][c] = p->hot[c];
  }
}
/* ... and its colour where it is t bright (0..1). */
static inline void orbs_colour_orb(float s[ORBS_ORB][3], float t, float out[3]) {
  static const float at[5] = {0, .16f, .46f, .60f, 1}, in[4] = {.16f, .30f, .14f, .40f};
  const int k = t < at[1] ? 0 : (t < at[2] ? 1 : (t < at[3] ? 2 : 3));
  float u = (t - at[k]) / in[k];
  const float middle = k == 3 && u > .8f ? (u - .8f) / .2f * .35f : 0;
  if (k == 1) u = u * u * (3 - 2 * u);   /* the halo fades in softly */
  for (int c = 0; c < 3; c++) out[c] = orbs_clamp(orbs_mix(orbs_mix(s[k][c], s[k + 1][c], u), s[5][c], middle), 0, 255);
}
/* The gathered light: its two sides are warm 0 and 1. */
static inline void orbs_colour_glow(const orbs_palette *p, int dark, const orbs_tone *n, float warm, float t, float out[3]) {
  static const float at[ORBS_STOPS] = {0, .10f, .24f, .40f, .56f, .74f, 1};
  int k = 1;
  while (k < ORBS_STOPS - 1 && t > at[k]) k++;
  const float u = orbs_clamp((t - at[k - 1]) / (at[k] - at[k - 1]), 0, 1), strong = 4 * t * (1 - t) * (dark ? .6f : 1.f);
  for (int c = 0; c < 3; c++) {
    const float a = orbs_mix(p->glow[0][k - 1][c], p->glow[0][k][c], u), b = orbs_mix(p->glow[1][k - 1][c], p->glow[1][k][c], u);
    out[c] = orbs_clamp(orbs_mix(a, b, warm) + orbs_by(p, n, ORBS_GLOW, c) * strong, 0, 255);
  }
}
static inline void orbs_build_lut_glow(orbs_tone tone, float glow) {
  static const float bayer[4] = {-0.375f, 0.125f, 0.375f, -0.125f};
  const int dark = orbs_theme_dark != 0;
  const orbs_palette *pal = orbs_palette_of(dark, orbs_theme_accent);
  for (int w = 0; w < ORBS_WARM; w++) {
    const float warm = w / (float)(ORBS_WARM - 1);
    float orb[ORBS_ORB][3];
    orbs_orb(pal, dark, &tone, warm, orb);
    for (int i = 0; i < ORBS_LEVELS; i++) {
      float t = i / (float)(ORBS_LEVELS - 1), a[3] = {0}, b[3] = {0};
      if (glow < 1) orbs_colour_orb(orb, t, a);
      if (glow > 0) orbs_colour_glow(pal, dark, &tone, warm, t, b);
      for (int c = 0; c < 3; c++) a[c] = glow <= 0 ? a[c] : (glow >= 1 ? b[c] : orbs_mix(a[c], b[c], glow));
      for (int ph = 0; ph < 4; ph++) {
        float d = bayer[ph];
        int r = (int)(a[0] / 8 + d + 0.5f), g = (int)(a[1] / 4 + d + 0.5f), bl = (int)(a[2] / 8 + d + 0.5f);
        r = r < 0 ? 0 : (r > 31 ? 31 : r); g = g < 0 ? 0 : (g > 63 ? 63 : g); bl = bl < 0 ? 0 : (bl > 31 ? 31 : bl);
        if (dark && t < 0.02f) r = g = bl = 0;  /* true black where there is no glow: those pixels stay off */
        orbs_lut[ph][w][i] = (uint16_t)((r << 11) | (g << 5) | bl);
      }
    }
  }
  orbs_lut_ready = 1;
  orbs_lut_tone = tone;
  orbs_lut_dark = dark;
  orbs_lut_accent = orbs_theme_accent;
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
  if (!orbs_lut_ready || was->to != tone.to || was->from != tone.from || was->u != tone.u || orbs_lut_dark != (orbs_theme_dark != 0) || orbs_lut_accent != orbs_theme_accent ||
      orbs_lut_glow != near) orbs_build_lut_glow(tone, near);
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
