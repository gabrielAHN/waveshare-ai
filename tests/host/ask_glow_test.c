/* The light round Kotaro while he listens (orbs.h) and the round mic (ask_mic.h), through the real touch path:
 *  - what counts is the voice over the room: a quiet and a noisy room both stay calm, a voice swells the same in both,
 *    and somebody who shouts does not pin it at the top;
 *  - on press the drifting lights gather round him, softly, and their light follows the voice; on release they drift on;
 *  - the light is round him and nowhere else; no graph, no bars;
 *  - the mic: centred, no outline, brighter with the voice; Stop with a turning ring while Hermes works; grey when off; cheap;
 *  - another bot's accent comes into the light slowly. */
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
/* The chip calls a function for each of these, 30 to 110 instructions long: what is drawn pixel by pixel must not ask for one everywhere. */
static long calls;
static inline float count_sqrtf(float v) { calls++; return sqrtf(v); }
static inline float count_floorf(float v) { calls++; return floorf(v); }
static inline float count_ceilf(float v) { calls++; return ceilf(v); }
static inline float count_fminf(float v, float w) { calls++; return fminf(v, w); }
static inline float count_fmaxf(float v, float w) { calls++; return fmaxf(v, w); }
static inline float count_atan2f(float v, float w) { calls++; return atan2f(v, w); }
#define sqrtf count_sqrtf
#define floorf count_floorf
#define ceilf count_ceilf
#define fminf count_fminf
#define fmaxf count_fmaxf
#define atan2f count_atan2f
#include "home_render.h"
static int64_t t = 1000000;
static uint16_t fr[SPARKLES_PIXELS], fr2[SPARKLES_PIXELS];
static home_ui page(int mode) {
  home_ui s = {.page = HELPER};
  s.theme_mode = (uint8_t)mode;
  s.bots.data = (bots_data){.valid = true, .count = 3, .received_us = t};
  const char *ids[3] = {"helper", "atlas", "coding"};
  for (int i = 0; i < 3; i++) { strcpy(s.bots.data.b[i].id, ids[i]); strcpy(s.bots.data.b[i].name, ids[i]); s.bots.data.b[i].available = true; s.bots.data.b[i].reset_s = BOTS_NONE32; }
  return s;
}
static void step(home_ui *s, bool down, unsigned level) { s->helper.level_milli = level; home_sample(s, t += 10000, down, down ? ASK_MIC_X : 0, down ? ASK_ROW_CY : 0); }
static float noise(void) { static uint32_t z = 77; z = z * 1664525u + 1013904223u; return (float)(z >> 8) / 16777216.f; }
/* a reading: the room (with its own flutter), and syllables of `voice` over it (about four a second, with pauses) */
static unsigned reading(int ms, int room, int voice) {
  float syl = sinf(ms * .0126f); bool pause = ms % 1900 > 1500;
  float v = room + 24 * noise() + (pause || syl < 0 ? 0 : voice * syl * (.8f + .2f * noise()));
  return (unsigned)(v > 1000 ? 1000 : v);
}
typedef struct { float mean, top, calm; } heard;
static heard hold(int room, int voice) {
  home_ui s = page(THEME_LIGHT);
  for (int i = 0; i < 45; i++) step(&s, true, 0);
  assert(s.helper.state == HV_LISTENING);
  heard h = {0};
  int n = 0;
  for (int ms = 0; ms < 6000; ms += 10) {
    step(&s, true, reading(ms, room, voice));
    float v = helper_level(&s.helper);
    assert(v >= 0 && v <= 1);
    if (ms < 600) continue;
    h.mean += v; n++;
    if (v > h.top) h.top = v;
    h.calm += v > .97f;
  }
  h.mean /= n; h.calm /= n;
  return h;
}
static void voice_over_room(void) {
  const int rooms[3] = {90, 200, 340};
  for (int k = 0; k < 3; k++) {
    heard quiet = hold(rooms[k], 0), talk = hold(rooms[k], 380), loud = hold(rooms[k], 900);
    printf("room %d: nobody %.2f (top %.2f), a voice %.2f (top %.2f), shouting %.2f (at the top %.0f%%)\n", rooms[k], (double)quiet.mean, (double)quiet.top, (double)talk.mean, (double)talk.top, (double)loud.mean, (double)loud.calm * 100);
    assert(quiet.top < .12f);
    assert(talk.mean > .18f && talk.top > .55f);
    assert(loud.top > .6f && loud.calm < .35f);
  }
}
/* the warm light on the page between two circles round him: its mean strength (0..255) */
static float light(const uint16_t *p, float r0, float r1) {
  float sum = 0; int n = 0;
  for (int y = 0; y < 340; y++)
    for (int x = 0; x < 368; x++) {
      float dx = x - HELPER_BOT_X, dy = y - HELPER_BOT_Y, d = sqrtf(dx * dx + dy * dy);
      if (d < r0 || d >= r1) continue;
      uint16_t v = p[y * 368 + x];
      sum += theme_dark() ? (float)((v >> 11) * 8 + ((v >> 5) & 63) * 4) * .5f : 255.f - (float)(v & 31) * (255.f / 31);   /* warm light takes the blue out of white paper */
      n++;
    }
  return sum / (float)n;
}
static void round_him(void) {
  static const unsigned said[3] = {100, 330, 500};   /* the room; half a voice; a full one */
  for (int mode = THEME_LIGHT; mode <= THEME_DARK; mode++) {
    home_ui s = page(mode);
    for (int i = 0; i < 100; i++) step(&s, false, 0);
    assert(home_render(&s, fr2, SPARKLES_PIXELS));   /* the page puts Light / Dark into the light, too */
    for (int i = 0; i < 45; i++) step(&s, true, 0);
    assert(s.helper.state == HV_LISTENING);
    /* it gathers softly: no jump from one frame to the next */
    float last = -1, jump = 0;
    for (int f = 0; f < 30; f++) {
      for (int i = 0; i < 5; i++) step(&s, true, said[0]);
      orbs_render(&s.helper.orbs, fr);
      float v = light(fr, 0, 200);
      if (last >= 0 && fabsf(v - last) > jump) jump = fabsf(v - last);
      last = v;
    }
    assert(s.helper.orbs.gather > .99f);
    float all[3], far[3];
    for (int k = 0; k < 3; k++) {
      for (int i = 0; i < 80; i++) step(&s, true, said[k]);
      orbs_render(&s.helper.orbs, fr);
      all[k] = light(fr, 0, 200); far[k] = light(fr, 210, 250);
    }
    printf("%s: round him %.0f / %.0f / %.0f by voice, far off %.1f / %.1f; biggest step while it gathers %.1f\n", mode == THEME_DARK ? "dark" : "light", (double)all[0], (double)all[1], (double)all[2], (double)far[0], (double)far[2], (double)jump);
    assert(all[1] > all[0] * 1.2f && all[2] > all[1] * 1.08f);
    assert(far[0] < all[0] * .18f && far[2] < all[2] * .18f);
    assert(jump < 14);
    /* no graph: apart from him, his caption and the mic the page is the light alone */
    memcpy(fr2, fr, sizeof fr);
    helper_render_overlay(&s.helper, fr2, HELPER_CHAT_CLIP, BOT_LOOK_HELPER, "");
    helper_box b = helper_bot_box(&s.helper);
    for (int y = HELPER_CHAT_CLIP; y < HELPER_BOT_TEXT_Y - 24; y++)
      for (int x = 0; x < 368; x++) if (x < b.x0 || x >= b.x1) assert(fr2[y * 368 + x] == fr[y * 368 + x]);
    /* let go: the lights drift on */
    for (int i = 0; i < 200; i++) step(&s, false, 0);
    assert(s.helper.orbs.gather < .05f);
  }
  theme_use(THEME_LIGHT, 0);
}
static float lum(uint16_t v) { return (v >> 11) * 8 * .3f + ((v >> 5) & 63) * 4 * .59f + (v & 31) * 8 * .11f; }
static double linear(double v) { return v <= .03928 ? v / 12.92 : pow((v + .055) / 1.055, 2.4); }
static double luminance(uint16_t v) { return .2126 * linear((v >> 11) / 31.) + .7152 * linear((v >> 5 & 63) / 63.) + .0722 * linear((v & 31) / 31.); }   /* WCAG */
static void mic(void) {
  static helper_view h;
  for (int mode = THEME_LIGHT; mode <= THEME_DARK; mode++) {
    theme_use(mode, 0);
    const uint16_t paper = theme_c(TC_PAPER);
#define DRAW(P) do { for (int i = 0; i < SPARKLES_PIXELS; i++) (P)[i] = paper; ask_draw_mic((P), &h); } while (0)
    /* centred, and the same left and right (up to the grain of RGB565) */
    memset(&h, 0, sizeof h);
    DRAW(fr);
    int drawn = 0; float off = 0;
    for (int y = 320; y < 448; y++)
      for (int x = 0; x < 184; x++) {
        uint16_t l = fr[y * 368 + x], r = fr[y * 368 + 367 - x];
        assert((l != paper) == (r != paper) || fabsf(lum(l) - lum(r)) < 14);
        drawn += l != paper; off += fabsf(lum(l) - lum(r));
        if (y >= ASK_BAND_Y) assert(l == paper && r == paper);
      }
    assert(drawn > 1500 && off / drawn < 4);
    /* no outline: from the middle of the disc outwards the colour runs into the page without another edge */
    for (int a = 0; a < 360; a += 10) {
      float c = cosf(a * .0174533f), n = sinf(a * .0174533f), prev = 0; int edges = 0; bool on = false;
      for (float r = ASK_MIC_R - 6; r < ASK_GLOW_R + 2; r += 1) {
        float v = lum(fr[(int)(ASK_ROW_CY + n * r) * 368 + (int)(ASK_MIC_X + c * r)]);
        bool e = r > ASK_MIC_R - 6 && fabsf(v - prev) > 24;
        if (e && !on) edges++;
        on = e; prev = v;
      }
      assert(edges <= 1);
    }
    /* the voice shows in its light too */
    float sum[2];
    for (int k = 0; k < 2; k++) {
      memset(&h, 0, sizeof h); h.state = HV_LISTENING; h.orbs.gather = 1; h.orbs.level = (float)k;
      DRAW(fr2);
      sum[k] = 0;
      for (int y = 340; y < ASK_BAND_Y; y++) for (int x = 130; x < 238; x++) {
        float dx = x + .5f - ASK_MIC_X, dy = y + .5f - ASK_ROW_CY, d = sqrtf(dx * dx + dy * dy);
        if (d > ASK_MIC_R + 3 && d < ASK_GLOW_R) sum[k] += fabsf(lum(fr2[y * 368 + x]) - lum(paper));
      }
    }
    assert(sum[1] > sum[0] * 1.25f);
    /* held, it lights up: the disc is another one at a glance, and the mic on it reads in every accent */
    for (int accent = 0; accent < THEME_ACCENTS; accent++) {
      theme_use(mode, accent);
      const int x = ASK_MIC_X - 20, y = ASK_ROW_CY + 6;   /* on the disc, beside the mic's cradle */
      memset(&h, 0, sizeof h); DRAW(fr); const float rest = lum(fr[y * 368 + x]);
      h.state = HV_LISTENING; h.orbs.gather = 1; h.orbs.level = .5f; DRAW(fr2);
      assert(lum(fr2[y * 368 + x]) > rest + 50);
      const ask_rgb rim = ask_unpack(fr2[ASK_ROW_CY * 368 + ASK_MIC_X - ASK_MIC_R - 2]), fill = ask_rgb_of(TA_FILL);   /* the accent holds its rim */
      assert(3 * (fabsf(rim.r - fill.r) + fabsf(rim.g - fill.g) + fabsf(rim.b - fill.b)) < 765 - rim.r - rim.g - rim.b);
      const double disc = luminance(fr2[y * 368 + x]), ink = luminance(fr2[(ASK_ROW_CY - 6) * 368 + ASK_MIC_X]);
      assert((disc + .05) / (ink + .05) > 3.3);
    }
    theme_use(mode, 0);
    /* Hermes works: Stop, and a ring that turns; nothing else on it moves */
    memset(&h, 0, sizeof h); h.state = HV_RUNNING; strcpy(h.id, "0123456789abcdef0123456789abcdef");
    h.orbs.time = 1; DRAW(fr); h.orbs.time = 1.5f; DRAW(fr2);
    int ring = 0;
    for (int y = 320; y < 448; y++) for (int x = 100; x < 268; x++) if (fr[y * 368 + x] != fr2[y * 368 + x]) {
      float dx = x + .5f - ASK_MIC_X, dy = y + .5f - ASK_ROW_CY; assert(sqrtf(dx * dx + dy * dy) > ASK_MIC_R - 1); ring++;
    }
    assert(ring > 60);
    memset(&h, 0, sizeof h); DRAW(fr2);
    int icon = 0;
    for (int y = ASK_ROW_CY - 16; y < ASK_ROW_CY + 17; y++) for (int x = ASK_MIC_X - 16; x < ASK_MIC_X + 16; x++) icon += fabsf(lum(fr[y * 368 + x]) - lum(fr2[y * 368 + x])) > 40;
    assert(icon > 150);   /* a square where the mic was */
    /* off: no accent anywhere on it */
    memset(&h, 0, sizeof h); h.block = BR_EXHAUSTED; DRAW(fr);
    for (int y = 340; y < ASK_BAND_Y; y++) for (int x = 130; x < 238; x++) {
      uint16_t v = fr[y * 368 + x]; if (v == paper) continue;
      int R = (v >> 11) * 8, B = (v & 31) * 8; assert(abs(R - B) < 60);
    }
  }
  theme_use(THEME_LIGHT, 0);
  puts("mic: centred, no outline, its light follows the voice, Stop with a turning ring, grey when off");
}
static void accent(void) {
  theme_use(THEME_LIGHT, 0);
  orbs_motion m = {0};
  for (int i = 0; i < 100; i++) orbs_advance(&m, .02f, ORBS_IDLE, 0);
  orbs_tint(&m, 2);
  assert(m.tint == 2 && m.fade == 1);
  m.speed = 0;
  int frames = 0; float worst = 0;
  orbs_render(&m, fr);
  while (m.fade > 0) {
    float x = m.time, ph = m.phase;
    orbs_advance(&m, .04f, ORBS_IDLE, 0); m.time = x; m.phase = ph;   /* the colour alone */
    orbs_render(&m, fr2);
    float d = 0; for (int i = 0; i < SPARKLES_PIXELS; i += 7) { float e = fabsf(lum(fr[i]) - lum(fr2[i])); if (e > d) d = e; }
    if (d > worst) worst = d;
    memcpy(fr, fr2, sizeof fr);
    assert(++frames < 40);
  }
  printf("another accent: %d frames, biggest step %.0f of 255\n", frames, (double)worst);
  assert(frames >= 10 && worst < 40);
}
/* The mic is drawn in every frame. With every part of it measured for every pixel it took a third of the page's time. */
static void cost(void) {
  static helper_view h;
  const struct { helper_state state; int block; const char *name; } looks[] = {{HV_IDLE, 0, "rest"}, {HV_LISTENING, 0, "listening"}, {HV_RUNNING, 0, "working"}, {HV_IDLE, BR_EXHAUSTED, "off"}, {HV_IDLE, BR_LOADING, "loading"}};
  for (int k = 0; k < 5; k++) {
    memset(&h, 0, sizeof h); h.state = looks[k].state; h.block = looks[k].block; h.orbs.gather = k == 1; h.orbs.level = .5f; h.orbs.time = 1;
    calls = 0; ask_draw_mic(fr, &h); const long mic = calls;
    printf("one mic, %s: %ld math calls\n", looks[k].name, mic);
    assert(mic < 5000);
  }
}
/* The icons are measured only near their parts. Were one cut short, what they cover would jump there: between two points it
 * never changes by more than the way from one to the other. */
static void icons(void) {
  const float way = .05f; float most = 0;
  for (int k = 0; k < 2; k++) for (int j = -400; j < 400; j++) for (int i = -400; i < 400; i++) {
    float (*const cover)(float, float) = k == ASK_ICON_STOP ? ask_cover_stop : ask_cover_mic;
    const float x = (float)i * way, y = (float)j * way, here = cover(x, y), right = fabsf(cover(x + way, y) - here), down = fabsf(cover(x, y + way) - here);
    if (right > most) most = right;
    if (down > most) most = down;
    if (fabsf(x) >= ASK_ICON_REACH || fabsf(y) >= ASK_ICON_REACH) assert(here == 0);   /* the button does not ask there */
  }
  assert(most > way * .9f && most < way * 1.02f);
}
/* The caption under him shows as a shape of its own on the bare page and on his light, in both themes, and has no outline. */
static void caption(void) {
  for (int mode = THEME_LIGHT; mode <= THEME_DARK; mode++) {
    theme_use(mode, 0);
    for (int i = 0; i < SPARKLES_PIXELS; i++) fr[i] = theme_c(TC_PAPER);
    ask_pill(fr, 100, 200, 168, 32, 16);
    const uint16_t in = fr[216 * 368 + 184], out = theme_c(TC_PAPER);
    const int far = abs((in >> 11) - (out >> 11)) * 8 + abs((in >> 5 & 63) - (out >> 5 & 63)) * 4 + abs((in & 31) - (out & 31)) * 8;
    assert(far >= 40);
    for (int x = 100; x < 184; x++) assert(fabsf(lum(fr[216 * 368 + x]) - lum(out)) <= fabsf(lum(in) - lum(out)) + 1);   /* no line round it */
  }
  theme_use(THEME_LIGHT, 0);
}
int main(void) {
  caption();
  voice_over_room();
  round_him();
  mic();
  cost();
  icons();
  accent();
  puts("ask_glow: the voice over the room, a soft light round him that follows it, the round mic, the accent: PASS");
  return 0;
}
