/* The light on the Ask page follows Settings > Display: Light or Dark, and the accent.
 *  - Orange is the golden light the page always had, value for value;
 *  - with another accent every light is of that accent's family, drifting or gathered round Kotaro, and for every bot; the
 *    bots still differ a little in it;
 *  - the five are told apart at a glance, and a change in Settings shows in the very next picture;
 *  - on the whole page (all ten themes; at rest, listening, working, in a chat, gone wrong, not to be used) nothing but Kotaro
 *    is golden unless Orange is chosen, and the Stop badge on him is the accent too;
 *  - what is written over the lights reads as well as ever, and the mic stands out from them. */
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "home_render.h"

typedef struct { double l, c, h, a, b; } lab;   /* OKLab: how light, how much colour, which hue (degrees) */
static double lin(double v) { return v <= .04045 ? v / 12.92 : pow((v + .055) / 1.055, 2.4); }
static lab lab_of(double r, double g, double b) {
  r = lin(r); g = lin(g); b = lin(b);
  const double l = cbrt(.4122214708 * r + .5363325363 * g + .0514459929 * b), m = cbrt(.2119034982 * r + .6806995451 * g + .1073969566 * b), s = cbrt(.0883024619 * r + .2817188376 * g + .6299787005 * b);
  lab o = {.l = .2104542553 * l + .7936177850 * m - .0040720468 * s, .a = 1.9779984951 * l - 2.4285922050 * m + .4505937099 * s, .b = .0259040371 * l + .7827717662 * m - .8086757660 * s};
  o.c = hypot(o.a, o.b); o.h = atan2(o.b, o.a) * 57.29577951;
  if (o.h < 0) o.h += 360;
  return o;
}
static lab lab_565(uint16_t v) { return lab_of((v >> 11) / 31., (v >> 5 & 63) / 63., (v & 31) / 31.); }
static lab lab_rgb(theme_rgb c) { return lab_of(c.r / 255., c.g / 255., c.b / 255.); }
static double turn(double a, double b) { double d = fabs(a - b); return d > 180 ? 360 - d : d; }
static double apart(lab a, lab b) { return sqrt((a.l - b.l) * (a.l - b.l) + (a.a - b.a) * (a.a - b.a) + (a.b - b.b) * (a.b - b.b)); }
static double luminance(uint16_t v) { return .2126 * lin((v >> 11) / 31.) + .7152 * lin((v >> 5 & 63) / 63.) + .0722 * lin((v & 31) / 31.); }   /* WCAG */
static double ratio(uint16_t a, uint16_t b) { double x = luminance(a), y = luminance(b); return ((x > y ? x : y) + .05) / ((x > y ? y : x) + .05); }

static void lights(int dark, int accent, int bot, float glow) {
  orbs_theme_dark = dark; orbs_theme_accent = accent;
  orbs_build_lut_glow(orbs_tone_of(bot, bot, 0), glow);
}
/* One colour of the table as the eye sees it: the mean of its four grains. */
static lab light_at(int warm, int level) {
  double c[3] = {0};
  for (int k = 0; k < 4; k++) { const uint16_t v = orbs_lut[k][warm][level]; c[0] += (v >> 11) / 124.; c[1] += (v >> 5 & 63) / 252.; c[2] += (v & 31) / 124.; }
  return lab_of(c[0], c[1], c[2]);
}

/* As the page was before it knew any accent: [Light, Dark][bot][drifting, gathered][an orb's hue: first, last][level]. */
static const int golden_level[7] = {14, 30, 52, 70, 90, 110, 127};
static const uint16_t golden[2][3][2][2][7] = {
  {{{{0xffde, 0xffbd, 0xffb9, 0xff4f, 0xfee9, 0xfea7, 0xfe04}, {0xffde, 0xffbc, 0xff97, 0xfeed, 0xfe67, 0xfe05, 0xfda3}},
    {{0xffbb, 0xff36, 0xfe6d, 0xfe8b, 0xff12, 0xff77, 0xffdc}, {0xff7c, 0xfed7, 0xfdf0, 0xfe0d, 0xfed2, 0xff78, 0xffdc}}},
   {{{0xffde, 0xffbc, 0xff55, 0xfe8c, 0xfe07, 0xfdc5, 0xfd84}, {0xffde, 0xffbc, 0xff34, 0xfe2a, 0xfd85, 0xfd24, 0xfd23}},
    {{0xff7b, 0xfed5, 0xfe0c, 0xfe0a, 0xfeb0, 0xff57, 0xffdc}, {0xff5b, 0xfe76, 0xfd6f, 0xfd8c, 0xfe71, 0xff37, 0xffdc}}},
   {{{0xffde, 0xff9d, 0xfefb, 0xfe14, 0xfd6f, 0xfd2d, 0xfd08}, {0xffde, 0xff9d, 0xfed9, 0xfdb2, 0xfced, 0xfc8b, 0xfca8}},
    {{0xff7d, 0xfed8, 0xfdf0, 0xfdee, 0xfe94, 0xff39, 0xffdc}, {0xff3d, 0xfe59, 0xfd53, 0xfd70, 0xfe55, 0xff19, 0xffdc}}}},
  {{{{0x0000, 0x0820, 0x30a0, 0x6181, 0x8a21, 0x9a81, 0xaac1}, {0x0000, 0x0820, 0x30a0, 0x6140, 0x81e1, 0x9221, 0xa281}},
    {{0x1040, 0x38c0, 0x8221, 0xbb63, 0xe4e7, 0xf62d, 0xff13}, {0x1020, 0x40a1, 0x89c3, 0xc2e4, 0xec88, 0xfdee, 0xfef4}}},
   {{{0x0000, 0x0820, 0x30a0, 0x6140, 0x89e1, 0x9a41, 0xaa81}, {0x0000, 0x0820, 0x3080, 0x6100, 0x8180, 0x91e0, 0xa261}},
    {{0x1020, 0x38a0, 0x81e1, 0xbb22, 0xe4a6, 0xf60d, 0xff13}, {0x1000, 0x4060, 0x8962, 0xc2a3, 0xec47, 0xfdcd, 0xfef4}}},
   {{{0x0000, 0x0820, 0x3081, 0x6123, 0x89a4, 0x9a04, 0xaa63}, {0x0000, 0x0820, 0x3061, 0x60e2, 0x8163, 0x91a3, 0xa223}},
    {{0x1020, 0x3882, 0x81c3, 0xbb05, 0xe4a8, 0xf5ee, 0xff13}, {0x1001, 0x4062, 0x8964, 0xc286, 0xec49, 0xfdaf, 0xfef4}}}}};
static void orange_is_as_it_was(void) {
  int off = 0;
  for (int dark = 0; dark < 2; dark++) for (int bot = 0; bot < 3; bot++) for (int glow = 0; glow < 2; glow++) {
    lights(dark, 0, bot, (float)glow);
    for (int w = 0; w < 2; w++) for (int k = 0; k < 7; k++) {
      const uint16_t is = orbs_lut[0][w * (ORBS_WARM - 1)][golden_level[k]], was = golden[dark][bot][glow][w][k];
      const int r = abs((is >> 11) - (was >> 11)), g = abs((is >> 5 & 63) - (was >> 5 & 63)), b = abs((is & 31) - (was & 31));
      assert(r <= 1 && g <= 1 && b <= 1);   /* one step: another compiler may round a tie the other way */
      off += is != was;
    }
  }
  assert(off <= 2);
  printf("Orange: 168 colours of the golden light, %d a step off\n", off);
}

/* Every colour that is one (not nearly paper) lies near the accent's hue. */
#define FAMILY 34
static void every_light_in_the_family(void) {
  for (int dark = 0; dark < 2; dark++) for (int a = 1; a < THEME_ACCENTS; a++) {
    const lab own = lab_rgb(theme_accent_color(a));
    double widest = 0, strongest = 0;
    for (int bot = 0; bot < 3; bot++) for (int g = 0; g <= 4; g++) {
      lights(dark, a, bot, (float)g * .25f);
      for (int w = 0; w < ORBS_WARM; w++) for (int i = 0; i < ORBS_LEVELS; i++) {
        const lab c = light_at(w, i);
        if (c.c > strongest) strongest = c.c;
        if (c.c < .045) continue;
        const double d = turn(c.h, own.h);
        if (d > widest) widest = d;
        assert(d <= FAMILY);
      }
    }
    printf("%s %s: hues within %.0f degrees of the accent, colour up to %.3f\n", theme_mode_name(dark), theme_accent_name(a), widest, strongest);
    assert(strongest > .10);   /* a light, not a grey */
  }
}
static void told_apart(void) {
  for (int dark = 0; dark < 2; dark++) for (int glow = 0; glow < 2; glow++) {
    lab mid[THEME_ACCENTS];
    const int level = glow ? 66 : 112;   /* where each light has the most colour */
    for (int a = 0; a < THEME_ACCENTS; a++) { lights(dark, a, 0, (float)glow); mid[a] = light_at(ORBS_WARM / 2, level); }
    double least = 9;
    for (int a = 0; a < THEME_ACCENTS; a++) for (int b = 0; b < a; b++) if (apart(mid[a], mid[b]) < least) least = apart(mid[a], mid[b]);
    printf("%s, %s: the accents at least %.3f apart\n", theme_mode_name(dark), glow ? "gathered" : "drifting", least);
    assert(least > .08);
    for (int a = 0; a < THEME_ACCENTS; a++) {   /* the bots still differ, a little */
      lab bot[3];
      for (int b = 0; b < 3; b++) { lights(dark, a, b, (float)glow); bot[b] = light_at(ORBS_WARM / 2, level); }
      assert(apart(bot[0], bot[1]) > .008 && apart(bot[0], bot[2]) > .008 && apart(bot[1], bot[2]) > .016);
      if (a) assert(apart(bot[1], bot[2]) < least);   /* ... less than two accents do */
    }
  }
}

/* ---- the whole page ---- */
static int64_t now = 1;
static uint16_t fr[SPARKLES_PIXELS], fr2[SPARKLES_PIXELS];
static void tick(home_ui *s, float seconds) { for (int i = 0; i < (int)(seconds * 100 + .5f); i++) helper_tick(&s->helper, now += 10000); }
enum { AT_REST, LISTENING, WORKING, A_CHAT, WRONG, NOT_NOW, PAGES };
static void page(home_ui *s, int mode, int accent, int what) {
  memset(s, 0, sizeof *s);
  s->page = HELPER; s->theme_mode = (uint8_t)mode; s->accent = (uint8_t)accent;
  if (what == NOT_NOW) s->helper.block = BR_EXHAUSTED;
  tick(s, 4);
  if (what == AT_REST || what == NOT_NOW) return;
  helper_press(&s->helper, s->helper.stamp_us);
  s->helper.level_milli = 500;
  tick(s, 1.5f);
  assert(s->helper.state == HV_LISTENING && s->helper.orbs.gather > .9f);
  if (what == LISTENING) return;
  helper_release(&s->helper, s->helper.stamp_us); tick(s, .6f);
  voice_command c; memset(&c, 0, sizeof c); c.status = VOICE_RUNNING;
  strcpy(c.id, "0123456789abcdef0123456789abcdef"); strcpy(c.transcript, "What is on today?");
  helper_apply(&s->helper, &c); tick(s, 1);
  if (what == WORKING) { assert(helper_stop_visible(&s->helper)); return; }
  strcpy(c.text, what == WRONG ? "Hermes offline - try later" : "Two meetings: a review at 9:30 and a call at 11."); c.status = what == WRONG ? VOICE_ERROR : VOICE_DONE;
  helper_apply(&s->helper, &c); tick(s, 4);
}
/* How many pixels outside Kotaro are golden. In Light the page's ink is a warm brown in every theme: only what is lighter counts. */
static int golden_pixels(const home_ui *s, const uint16_t *p) {
  const helper_box b = helper_bot_box(&s->helper);
  int n = 0;
  for (int y = 0; y < SPARKLES_H; y++) for (int x = 0; x < SPARKLES_W; x++) {
    if (x >= b.x0 - 3 && x < b.x1 + 3 && y >= b.y0 - 3 && y < b.y1 + 3) continue;
    const uint16_t v = p[y * SPARKLES_W + x];
    if (s->theme_mode == THEME_LIGHT && luminance(v) < .55) continue;
    const lab c = lab_565(v);
    n += c.c > .05 && c.h > 35 && c.h < 115;
  }
  return n;
}
/* ... and on him, the Stop badge: how much of it is `c`. */
static int badge_pixels(const home_ui *s, const uint16_t *p, uint16_t c) {
  const bot_pose b = helper_bot_pose(&s->helper, 0);
  const float bx = b.cx + 50 * b.u, by = b.cy - 44 * b.u, r = 10 * b.u;
  int n = 0;
  for (int y = (int)(by - r); y <= (int)(by + r); y++) for (int x = (int)(bx - r); x <= (int)(bx + r); x++) n += hypotf(x + .5f - bx, y + .5f - by) < r && p[y * SPARKLES_W + x] == c;
  return n;
}
static void whole_page(void) {
  static const char *const names[PAGES] = {"at rest", "listening", "working", "a chat", "wrong", "not now"};
  static home_ui s;
  for (int what = 0; what < PAGES; what++) for (int mode = 0; mode < THEME_MODES; mode++) {
    printf("%-9s %-5s golden pixels:", names[what], theme_mode_name(mode));
    for (int a = 0; a < THEME_ACCENTS; a++) {
      page(&s, mode, a, what);
      assert(home_render(&s, fr, SPARKLES_PIXELS));
      const int n = golden_pixels(&s, fr);
      printf(" %s %d", theme_accent_name(a), n);
      if (a) assert(n < 40);   /* a grain here and there */
      else assert(n > 2500);
      if (what == WORKING) { const int fill = badge_pixels(&s, fr, theme_c(TA_FILL)); assert(fill > 50 && (!a || !badge_pixels(&s, fr, BOT_STOP))); }
    }
    puts("");
  }
  /* changed in Settings, it is there with the next picture, and the other way round nothing is left of it */
  page(&s, THEME_LIGHT, 1, AT_REST);
  assert(home_render(&s, fr, SPARKLES_PIXELS));
  for (int mode = 0; mode < THEME_MODES; mode++) for (int a = 0; a < THEME_ACCENTS; a++) {
    s.theme_mode = (uint8_t)mode; s.accent = (uint8_t)a;
    assert(home_render(&s, fr2, SPARKLES_PIXELS));
    int differ = 0;
    for (int i = 0; i < SPARKLES_PIXELS; i++) differ += fr[i] != fr2[i];
    if (mode == THEME_LIGHT && a == 1) assert(!differ);
    else assert(differ > 15000);
  }
  s.theme_mode = THEME_LIGHT; s.accent = 1;
  assert(home_render(&s, fr2, SPARKLES_PIXELS) && !memcmp(fr, fr2, sizeof fr));
}

/* ---- reading it ---- */
static void reads_well(void) {
  static const int inks[3] = {TC_INK, TC_MUTED, TC_ERROR};
  double orange[2][3] = {{0}};
  for (int mode = 0; mode < THEME_MODES; mode++) for (int a = 0; a < THEME_ACCENTS; a++) {
    theme_use(mode, a);
    const uint16_t t = theme_glass_tint(theme_c(TC_GLASS), mode == THEME_DARK), fill = theme_c(TA_FILL);
    double worst[3] = {99, 99, 99}, mic = 9;
    for (int bot = 0; bot < 3; bot++) for (int glow = 0; glow < 2; glow++) {
      lights(mode, a, bot, (float)glow);
      for (int w = 0; w < ORBS_WARM; w++) for (int i = 0; i < ORBS_LEVELS; i++) {
        for (int k = 0; k < 3; k++) { const double c = ratio(theme_c(inks[k]), theme_glass_px(orbs_lut[1][w][i], t, mode == THEME_DARK)); if (c < worst[k]) worst[k] = c; }
        if (!glow) { const double d = apart(light_at(w, i), lab_565(fill)); if (d < mic) mic = d; }   /* only drifting lights pass behind it */
      }
    }
    printf("%s %s: on the glass ink %.1f, quiet ink %.1f, error %.1f; the mic %.2f from any light\n", theme_mode_name(mode), theme_accent_name(a), worst[0], worst[1], worst[2], mic);
    for (int k = 0; k < 3; k++) {
      if (!a) orange[mode][k] = worst[k];
      assert(worst[k] >= 4.5 || worst[k] >= orange[mode][k] * .97);   /* never worse than it was */
    }
    assert(mic > .075);   /* the golden light comes as near as .08 */
    /* the caption's pill: of the family as well, and its words read */
    for (int i = 0; i < SPARKLES_PIXELS; i++) fr[i] = theme_c(TC_PAPER);
    ask_pill(fr, 100, 100, 160, 32, 16);
    const uint16_t pill = fr[116 * SPARKLES_W + 180];
    const lab c = lab_565(pill);
    assert(ratio(theme_c(TC_INK), pill) >= 7 && ratio(theme_c(TC_ERROR), pill) >= 4);
    if (a && mode == THEME_LIGHT) assert(c.c > .012 && turn(c.h, lab_565(fill).h) < 40);
  }
  theme_use(THEME_LIGHT, 0); orbs_theme_dark = orbs_theme_accent = 0;
}

int main(void) {
  orange_is_as_it_was();
  every_light_in_the_family();
  told_apart();
  whole_page();
  reads_well();
  puts("Ask light: Orange golden as ever, every other accent its own light in Light and Dark, drifting and gathered, for every bot; readable: PASS");
  return 0;
}
