/* The scene clock: seconds, whatever the pace of the frames, and as fine after two months without a restart as in the first
 * minute. The device sleeps in between, on any page, and time goes on while it does. */
#include <assert.h>
#include <stdio.h>
#include "home_render.h"

static uint16_t px[SPARKLES_PIXELS], next[SPARKLES_PIXELS];
static home_ui s;
static int64_t t;
static void run(float seconds) { for (int i = 0; i < (int)(seconds * 100 + .5f); i++) { t += 10000; home_sample(&s, t, false, 0, 0); } }
static void sleeps(double days) { t += (int64_t)(days * 86400e6); }
static void picture(uint16_t *p) { s.live_now_us = t; s.live.received_us = t - 1000; assert(home_render(&s, p, SPARKLES_PIXELS)); }
/* One second on the page: how many of its 30 pictures are at a time of their own, and how long a second is. */
static int moments(float *second) {
  const float from = s.input.scene.time; float last = from; int n = 0;
  for (int f = 0; f < 30; f++) { for (int i = 0; i < 3 + (f % 3 == 0); i++) run(.01f); n += s.input.scene.time > last; last = s.input.scene.time; }
  *second = s.input.scene.time - from;
  return n;
}
/* How large a held light or bubble is after a second and a half under the finger: the first that is well in the picture (a
 * bubble's middle leaves it at the upper right). */
static float held(void) {
  picture(px);
  const bool deep = s.input.scene.style == SP_DEEP; float x = -1, y = -1; int at = -1;
  for (int i = 0; i < (int)(deep ? sp_deep_n : sp_sea_n) && at < 0; i++) { x = deep ? sp_deep_b[i].sx : sp_sea->star[i].sx; y = deep ? sp_deep_b[i].sy : sp_sea->star[i].sy; if (x > 20 && x < SPARKLES_W - 20 && y > 20 && y < SPARKLES_H - 20) at = i; }
  assert(at >= 0);
  for (int i = 0; i < 150; i++) { t += 10000; home_sample(&s, t, true, (int)x, (int)y); if (i % 3 == 0) picture(px); }
  const float swell = deep ? sp_deep_b[at].swell : sp_sea->star[at].swell;
  for (int i = 0; i < 30; i++) { t += 10000; home_sample(&s, t, false, 0, 0); }
  return swell;
}
/* Where the page has a session's light or bubble, how large, and how strongly it is drawn (0: not at all). */
typedef struct { float x, y, r, a; } mark;
static mark mark_of(int i) {
  const uint32_t key = sp_deep_key(s.live.ids[i]);
  if (s.input.scene.style == SP_DEEP) {
    for (unsigned k = 0; k < sp_deep_n; k++) if (sp_deep_b[k].key == key)
      for (int q = 0; q < sp_deep_sprite_n; q++) if (fabsf(sp_deep_sprites[q].cx - sp_deep_b[k].sx) < .01f && fabsf(sp_deep_sprites[q].cy - sp_deep_b[k].sy) < .01f)
        return (mark){sp_deep_b[k].sx, sp_deep_b[k].sy, sp_deep_b[k].sr, sp_deep_sprites[q].amp};
  } else for (int k = 0; k < sp_sea_spark_n; k++) if (sp_sea->spark[k].key == key) return (mark){sp_sea->spark[k].x, sp_sea->spark[k].y, sp_sea->spark[k].size, sp_sea->spark[k].amp};
  return (mark){0};
}
static float swell_of(int i) {
  const uint32_t key = sp_deep_key(s.live.ids[i]);
  if (s.input.scene.style == SP_DEEP) { for (unsigned k = 0; k < sp_deep_n; k++) if (sp_deep_b[k].key == key) return sp_deep_b[k].swell; }
  else for (unsigned k = 0; k < sp_sea_n; k++) if (sp_sea->star[k].key == key) return sp_sea->star[k].swell;
  return 0;
}
static void begin(void) {
  s = (home_ui){.connected = true, .saved = true}; t = 1000000;
  s.live = (live_state){.valid = true, .count = 3}; for (int i = 0; i < 3; i++) s.live.ids[i] = 77 + (uint64_t)i;
  run(1);
}

/* Shown all day and all night: the clock goes back once a day, and nothing on the page notices: not the water, not the
 * sessions' lights or bubbles, and not what a finger has made or holds (finger: 1 = it wanders over open water, 2 = it holds
 * a session's). */
static void day_and_night(int style, int sessions, int finger) {
  begin(); s.live.count = (uint16_t)sessions; s.live.idle[1] = 1; s.page = SPARKLES; run(1); s.input.scene.style = s.input.scene.style_from = style;
  int back = 0; float worst = 0, step = 0, jump = 0, far = 0;
  for (int day = 0; day < 2; day++) {
    while (s.input.scene.time < SP_CLOCK_DAY - 65) sparkles_advance(&s.input.scene, 1, 0, 0, 0);
    picture(px); mark at[3] = {{0}}; float held = 0; sp_own own[SP_OWN_MAX]; unsigned owns = 0; int x = 184, y = 224, hold = 0;
    for (int i = 0; i < 240; i++) {
      if (finger == 1) { x = (int)(184 + 120 * cosf((float)i * .05f)); y = (int)(240 + 120 * sinf((float)i * .05f)); }
      else if (finger == 2 && i == 20) { mark m; for (hold = 0; m = mark_of(hold), m.x < 20 || m.x > SPARKLES_W - 20 || m.y < 20 || m.y > SPARKLES_H - 20; hold++) assert(hold + 1 < sessions); x = (int)m.x; y = (int)m.y; }   /* one that is well in the picture */
      const float before = s.input.scene.time; t += 33333; home_sample(&s, t, finger && i >= 20 && i < 210, x, y); picture(next);
      long d = 0; for (int k = 0; k < SPARKLES_PIXELS; k++) d += abs((next[k] >> 5 & 63) - (px[k] >> 5 & 63));
      const float mean = (float)d / SPARKLES_PIXELS; const bool now = s.input.scene.time < before; back += now;
      if (now) worst = fmaxf(worst, mean); else if (i > 2) step = fmaxf(step, mean);
      for (int k = 0; k < sessions; k++) { const mark m = mark_of(k);
        if (now) assert(m.a > .6f && at[k].a > .6f);                        /* every session still has its own */
        if (i > 2 && m.a > 0 && at[k].a > 0 && m.y < at[k].y + 60) { const float l = hypotf(m.x - at[k].x, m.y - at[k].y) + fabsf(m.r - at[k].r); if (now) jump = fmaxf(jump, l); else far = fmaxf(far, l); }
        at[k] = m; }
      if (now && finger == 2) assert(held > .8f && swell_of(hold) > held - .05f);      /* and the finger keeps hold of it */
      if (now && finger == 1) { unsigned same = 0; assert(owns > 3);              /* what it left behind is still there */
        for (unsigned j = 0; j < owns; j++) for (unsigned k = 0; k < sp_own_n; k++) if (sp_owns[k].k == own[j].k) { same++; assert(hypotf(sp_owns[k].x - own[j].x, sp_owns[k].y - own[j].y) < 6 && fabsf(sp_owns[k].r - own[j].r) < 3); }
        assert(same + 1 >= owns); }
      held = sessions ? swell_of(hold) : 0; memcpy(own, sp_owns, sizeof own); owns = sp_own_n; memcpy(px, next, sizeof px);
    }
  }
  printf("%s, %d sessions, finger %d, shown day and night: back %d times; a picture differs %.3f a pixel there, %.3f at most elsewhere; a session's moves %.1f px there, %.1f elsewhere\n", style ? "Deep" : "Sea ", sessions, finger, back, worst, step, jump, far);
  assert(back == 2 && step > 0 && worst <= step * 1.5f && jump <= far * 1.5f);
}
/* Seen, closed for hours, and opened again: that sets the clock back, and every session has its light or bubble at once. */
static void opened_again(int style) {
  for (int hours = 1; hours < 20; hours += 9) {
    begin(); s.page = SPARKLES; run(1); s.input.scene.style = s.input.scene.style_from = style;
    while (s.input.scene.time < (float)hours * 3600) sparkles_advance(&s.input.scene, 1, 0, 0, 0);
    for (int i = 0; i < 90; i++) { run(.03f); picture(px); }
    for (int k = 0; k < 3; k++) assert(mark_of(k).a > .6f);
    s.page = HOME; s.tile = 1; run(.1f); picture(px);
    const float left = s.input.scene.time; while (s.input.scene.time < left + 4000) sparkles_advance(&s.input.scene, 1, 0, 0, 0);
    s.page = SPARKLES; run(.02f); s.input.scene.style = s.input.scene.style_from = style; picture(px);
    assert(s.input.scene.time < 120);
    int young = 0;                                                                       /* (one that happens to set out just then has yet to grow) */
    for (int k = 0; k < 3; k++) { const mark m = mark_of(k); const bool now = style == SP_DEEP && s.input.scene.time - sp_deep_b[k].out < .7f; young += now; assert(m.a > (now ? .1f : .6f) && m.r > (now ? 6 : 15)); }
    assert(young < 2);
  }
}
/* Deep's beams never repeat, so they count the rounds: what they change by from one update to the next, in shades over them all. */
static void beams(double days, int *least, int *most) {
  sparkles_state b = {.time = 60, .style = SP_DEEP, .style_from = SP_DEEP, .rounds = (unsigned)(days * 86400 / 48)};
  uint8_t was[SP_DEEP_BEAMS]; *least = 1 << 30; *most = 0;
  for (int i = 0; i < 80; i++) {
    b.time += .125f; assert(sparkles_render_direct(&b, px, SPARKLES_PIXELS));
    int d = 0; for (int k = 0; i && k < SP_DEEP_BEAMS; k++) d += abs(sp_deep_beam[k] - was[k]);
    if (i) { *least = d < *least ? d : *least; *most = d > *most ? d : *most; }
    memcpy(was, sp_deep_beam, sizeof was);
  }
}

int main(void) {
  sparkles_state one = {0}; sparkles_advance(&one, 1.7f, 0, 0, 0); assert(fabsf(one.time - 1.7f) < .001f);

  const double days[] = {0, 1, 13, 60, 400};
  for (int style = 0; style < SP_STYLES; style++)
    for (int open = 0; open < 2; open++)                /* the page was left open, or is opened after it */
      for (unsigned k = 0; k < sizeof days / sizeof *days; k++) {
        begin();
        if (open) { s.page = SPARKLES; run(5); s.input.scene.style = s.input.scene.style_from = style; picture(px); }
        for (int night = 0; night < 4; night++) { sleeps(days[k] / 4); run(20); }
        if (!open) { s.page = SPARKLES; run(.05f); s.input.scene.style = s.input.scene.style_from = style; run(5); picture(px); }
        float second; const int n = moments(&second); const float swell = held();
        printf("%s, %s, %5.0f days on: %d of 30 pictures a second, a second is %.2f s, a held one grows to %.2f\n", style ? "Deep" : "Sea ", open ? "left open  " : "opened then", days[k], n, second, swell);
        assert(n == 30 && fabsf(second - 1) < .02f && swell > .9f && s.input.scene.time < SP_CLOCK_DAY);
      }

  for (int style = 0; style < SP_STYLES; style++) {
    day_and_night(style, 0, 0); day_and_night(style, 3, 0); day_and_night(style, 3, 1); day_and_night(style, 3, 2);
    opened_again(style);
  }

  for (int days = 0, usual = 0; days <= 4000; days = days ? days * 20 : 10) {
    int least, most; beams(days, &least, &most); if (!days) usual = most;
    printf("Deep's beams after %d days: an update changes them by %d to %d shades\n", days, least, most);
    assert(least > 0 && most < usual * 2);
  }

  /* Going back does not bring an old press to life, nor end one that is still down. */
  sparkles_state p = {.time = 5000}; sparkles_advance(&p, .01f, 0, 0, 1); sparkles_advance(&p, .01f, 0, 0, 0); sparkles_advance(&p, .01f, .5f, 0, 1);
  assert(p.press_n == 2 && p.press[0].up > 0 && p.press[1].up < 0);
  sparkles_rewind(&p);
  assert(p.time < 60 && p.press[0].up >= 0 && p.press[0].born < p.time && p.press[1].up < 0 && p.time - p.press[1].born < .1f);
  puts("scene clock: as fine after two months as in the first minute, asleep or not: PASS");
  return 0;
}
