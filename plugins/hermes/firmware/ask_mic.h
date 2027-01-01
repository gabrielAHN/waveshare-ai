#pragma once
/* The Ask page's round button (its place and touch area: ask_controls.h), drawn pixel by pixel: soft edges, lit
 * from above, no outline. Included by ask_render.h; colours are theme roles, so Light, Dark and every accent come
 * out of the same code. Nothing is drawn at y >= ASK_BAND_Y.
 *   rest       the mic, in a light that breathes; under a finger it gives way a little
 *   listening  it grows and lights up from within, and its light follows the voice (the big light is round Kotaro: orbs.h)
 *   working    it is Stop, and a ring turns round it
 *   blocked    flat and grey; a ring turns while the page is still finding out */
#include <math.h>

typedef struct { float r, g, b; } ask_rgb;
static inline ask_rgb ask_rgb_of(int role) { theme_rgb c = theme_rgb_now(role); return (ask_rgb){c.r, c.g, c.b}; }
static inline ask_rgb ask_mix(ask_rgb a, ask_rgb b, float t) { return (ask_rgb){a.r + (b.r - a.r) * t, a.g + (b.g - a.g) * t, a.b + (b.b - a.b) * t}; }
static inline float ask_sat(float v) { return v < 0 ? 0 : (v > 1 ? 1 : v); }
static inline ask_rgb ask_unpack(uint16_t c) {
  return (ask_rgb){(float)(c >> 11) * (255.f / 31), (float)(c >> 5 & 63) * (255.f / 63), (float)(c & 31) * (255.f / 31)};
}
/* n = this pixel's place in a 4 x 4 pattern: the steps of RGB565 disappear in it. */
static inline uint16_t ask_pack(ask_rgb c, float n) {
  int r = (int)(c.r * (31.f / 255) + n), g = (int)(c.g * (63.f / 255) + n), b = (int)(c.b * (31.f / 255) + n);
  return (uint16_t)((r > 31 ? 31 : r) << 11 | (g > 63 ? 63 : g) << 5 | (b > 31 ? 31 : b));
}

/* ---- the icons: how much of the pixel (x, y) from the button's middle they cover, 0..1 ----------------------
 * (A root is a slow call on this chip and the mic is in every frame: each part is measured only for the pixels it can reach.) */
#define ASK_ICON_REACH 15.1f
static inline float ask_seg(float x, float y, float ax, float ay, float bx, float by) {   /* distance to the line a-b */
  float vx = bx - ax, vy = by - ay, t = ask_sat(((x - ax) * vx + (y - ay) * vy) / (vx * vx + vy * vy));
  float dx = x - ax - vx * t, dy = y - ay - vy * t;
  return sqrtf(dx * dx + dy * dy);
}
static inline float ask_cover_mic(float x, float y) {
  const float below = y + 2.2f, out = x * x + below * below;
  float d = .5f, part = .5f;                                      /* as near as the nearest part */
  x = fabsf(x);                                                   /* the same on both sides */
  if (x < 6.2f && y < 4) d = ask_seg(x, y, 0, -8.4f, 0, -2.2f) - 5.7f;                                       /* the capsule */
  if (below >= 0) { if (out > 8.3f * 8.3f && out < 12.1f * 12.1f) part = fabsf(sqrtf(out) - 10.2f) - 1.4f; }   /* the cradle: half a ring ... */
  else if (x > 8.3f && below > -1.9f) part = sqrtf((x - 10.2f) * (x - 10.2f) + below * below) - 1.4f;          /* ... with round ends */
  if (part < d) d = part;
  if (x < 1.9f && y > 6.5f) part = ask_seg(x, y, 0, 8.4f, 0, 13.2f) - 1.4f;                                    /* the stem and the foot */
  if (part < d) d = part;
  if (x < 6.7f && y > 11.3f) part = ask_seg(x, y, -4.8f, 13.2f, 4.8f, 13.2f) - 1.4f;
  if (part < d) d = part;
  return ask_sat(.5f - d);
}
static inline float ask_cover_stop(float x, float y) {            /* a square with round corners */
  const float qx = fabsf(x) - 5.f, qy = fabsf(y) - 5.f;
  return ask_sat(.5f + 3.8f - (qx > 0 && qy > 0 ? sqrtf(qx * qx + qy * qy) : qx > qy ? qx : qy));
}

/* ---- the button ------------------------------------------------------------------------------------------- */
enum { ASK_ICON_MIC, ASK_ICON_STOP };
typedef struct {
  float r;                             /* the disc */
  ask_rgb top, low, ink;               /* its colour above and below, and the icon's */
  int icon;
  float size;                          /* the icon's (1 = as above) */
  float sheen;                         /* the light on its upper half, 0..1 */
  ask_rgb core; float lit;             /* lit from within: the colour of its middle, how strong (0..1) */
  ask_rgb light; float glow, reach;    /* the light round it: how strong at the edge (0..1), how far (px) */
  ask_rgb ring; float ring_a, turn;    /* the ring that turns in the light's place: how strong, its head's angle */
} ask_button;
static inline void ask_draw_button(uint16_t *p, float cx, float cy, const ask_button *b) {
  static const uint8_t grain[4][4] = {{0, 8, 2, 10}, {12, 4, 14, 6}, {3, 11, 1, 9}, {15, 7, 13, 5}};
  const ask_rgb white = {255, 255, 255};
  const float end = b->r + b->reach + 1, ring_r = b->r + b->reach - 1.6f, r2 = 1 / (b->r * b->r), fade = 1 / b->reach;
  const float whole = (b->r - .5f) * (b->r - .5f);      /* nearer than this (squared) the disc covers all of the pixel */
  const float unit = 1 / b->size, icon = ASK_ICON_REACH * b->size;
  int x0 = (int)floorf(cx - end), x1 = (int)ceilf(cx + end), y0 = (int)floorf(cy - end), y1 = (int)ceilf(cy + end);
  if (x0 < 0) x0 = 0;
  if (x1 > 367) x1 = 367;
  if (y0 < 0) y0 = 0;
  if (y1 > ASK_BAND_Y - 1) y1 = ASK_BAND_Y - 1;
  for (int y = y0; y <= y1; y++) {
    const float fy = y + .5f - cy, high = fy + .70f * b->r, lift = 1 - high * high * 2.2f * r2;
    const ask_rgb row = ask_mix(b->top, b->low, ask_sat(.5f + .5f * fy / b->r));
    for (int x = x0; x <= x1; x++) {
      const float fx = x + .5f - cx, dd = fx * fx + fy * fy;
      if (dd >= end * end) continue;
      uint16_t *q = p + y * 368 + x;
      ask_rgb c = {0, 0, 0};
      float in = 1;
      if (dd > whole) {   /* the disc's edge, and what is round it */
        const float d = sqrtf(dd), near = ask_sat(1 - (d - b->r) * fade), a = b->glow * near * near;
        float ring = 0;
        in = ask_sat(b->r + .5f - d);
        if (b->ring_a > 0 && fabsf(d - ring_r) < 2.2f) {
          float behind = (b->turn - atan2f(fy, fx)) * .15915494f;
          behind -= floorf(behind);
          ring = b->ring_a * ask_sat(2.2f - fabsf(d - ring_r)) * (.16f + .84f * ask_sat(1 - behind * 1.35f));
        }
        if (in <= 0 && a < .012f && ring < .012f) continue;
        c = ask_mix(ask_unpack(*q), b->light, a);
        if (ring > 0) c = ask_mix(c, b->ring, ring);
      }
      if (in > 0) {
        ask_rgb f = row;
        const float sheen = lift - fx * fx * 1.1f * r2;
        if (sheen > 0 && b->sheen > 0) f = ask_mix(f, white, .30f * b->sheen * sheen * sheen);
        if (b->lit > 0) { const float u = 1 - dd * r2; f = ask_mix(f, b->core, b->lit * ask_sat(u * (2 - u))); }
        if (fabsf(fx) < icon && fabsf(fy) < icon) {
          const float ink = b->icon == ASK_ICON_STOP ? ask_cover_stop(fx * unit, fy * unit) : ask_cover_mic(fx * unit, fy * unit);
          if (ink > 0) f = ask_mix(f, b->ink, ink);
        }
        c = in < 1 ? ask_mix(c, f, in) : f;
      }
      *q = ask_pack(c, (grain[y & 3][x & 3] + .5f) * (1.f / 16));
    }
  }
}

/* ---- what the page's state makes of it --------------------------------------------------------------------- */
typedef enum { ASK_MIC_IDLE, ASK_MIC_LISTEN, ASK_MIC_WORK, ASK_MIC_OFF, ASK_MIC_LOADING } ask_mic_look;
static inline ask_mic_look ask_mic_look_of(const helper_view *h) {
  if (helper_mic_disabled(h)) return h->block == BR_LOADING ? ASK_MIC_LOADING : ASK_MIC_OFF;
  if (h->state == HV_LISTENING) return ASK_MIC_LISTEN;
  if (h->state == HV_TRANSCRIBING || h->state == HV_RUNNING || h->state == HV_STOPPING) return ASK_MIC_WORK;
  return ASK_MIC_IDLE;
}
/* Held, it is a lamp: the middle of the disc goes this far to white and runs into the accent at its rim (a disc that is pale
 * all over looks switched off on a white page), and the mic on it is this much darker than the accent. */
#define ASK_LIT_CORE .62f
#define ASK_LIT_INK .42f
#define ASK_LIT_GROW 3.5f
static inline void ask_draw_mic(uint16_t *p, const helper_view *h) {
  const ask_mic_look look = ask_mic_look_of(h);
  const float t = h->orbs.time, voice = helper_level(h), press = ask_sat(h->kot.lean), end = ASK_GLOW_R - .5f;
  const ask_rgb white = {255, 255, 255}, black = {0, 0, 0}, fill = ask_rgb_of(TA_FILL);
  ask_button b = {.r = ASK_MIC_R, .icon = ASK_ICON_MIC, .size = 1.12f, .sheen = 1, .ink = ask_rgb_of(TA_ON)};
  b.light = theme_dark() ? fill : ask_mix(fill, white, .25f);
  b.top = ask_mix(fill, white, .13f); b.low = ask_mix(fill, black, .09f);
  if (look == ASK_MIC_OFF || look == ASK_MIC_LOADING) {
    const ask_rgb ink = ask_rgb_of(TC_OFF), page = ask_rgb_of(TC_PAPER);
    b.top = b.low = ask_mix(page, ink, .30f); b.ink = ask_mix(ink, page, .10f); b.sheen = 0;
    if (look == ASK_MIC_LOADING) { b.r = ASK_MIC_R - 2; b.ring = ink; b.ring_a = 1; b.turn = t * 3.2f; }
  } else if (look == ASK_MIC_WORK) {
    b.r = ASK_MIC_R - 2; b.icon = ASK_ICON_STOP;
    b.ring = fill; b.ring_a = 1; b.turn = t * 3.2f;
  } else {
    const float live = look == ASK_MIC_LISTEN ? ask_sat(h->orbs.gather) : 0;
    b.r = ASK_MIC_R - 2.f * press * (1 - live) + ASK_LIT_GROW * live;
    b.size *= 1 - .06f * press * (1 - live) + .06f * live;
    b.glow = (.46f + .08f * sinf(t * 1.6f) + .30f * press) * (1 - live) + (.34f + .46f * voice) * live;
    b.core = ask_mix(fill, white, ASK_LIT_CORE); b.lit = live;
    b.ink = ask_mix(b.ink, ask_mix(fill, black, ASK_LIT_INK), live);
  }
  b.reach = end - b.r;
  if (b.glow > 1) b.glow = 1;
  ask_draw_button(p, ASK_MIC_X, ASK_ROW_CY, &b);
}

/* ---- the mark over a chat that is pulled down (ask_move.h): a plus on a small button of the mic's kind. It grows as
 * you pull; pulled far enough it opens, letter by letter, and says "New chat": let go now ----------------- */
#define ASK_MARK_R 17
static inline void ask_draw_mark(uint16_t *p, const ask_move *m, int top) {
  if (!m->down || m->phase == ASK_STILL) return;
  char text[] = "New chat";
  enum { N = sizeof text - 1, GLYPH = 9, PAD = 8 };
  const bool closing = m->phase == ASK_ARRIVE;
  const float open = m->ready * m->ready * (3 - 2 * m->ready), grow = closing ? ask_sat(m->ready * 1.6f) : ask_sat((m->at - 4) / 56.f);
  if (grow <= .02f) return;
  const float r = ASK_MARK_R * grow, wide = open * (N * GLYPH + PAD), cx = 184.f - wide * .5f;
  const float cy = (float)top + 3 + ASK_MARK_R + (closing ? 8 : fminf(m->at * .10f, 8)), arm = 6.5f * grow;
  const uint16_t fill = theme_c(TA_FILL), ink = theme_c(TA_ON);
  ss_rrect(p, cx - r, cy - r, cx + wide + r, cy + r, r, fill, 255, 1);
  ss_capsule(p, cx - arm, cy, cx + arm, cy, 1.5f * grow, ink, 255, 1);
  ss_capsule(p, cx, cy - arm, cx, cy + arm, 1.5f * grow, ink, 255, 1);
  const int shown = (int)((wide + 2) / GLYPH);
  text[shown > N ? N : shown] = 0;
  home_text(p, (int)(cx + ASK_MARK_R - 4), (int)cy - 8, text, 1, ink);
}
