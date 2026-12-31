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
/* How large a held light or bubble is after a second and a half under the finger. */
static float held(void) {
  picture(px);
  const float x = s.input.scene.style == SP_DEEP ? sp_deep_b[0].sx : sp_sea->star[0].sx, y = s.input.scene.style == SP_DEEP ? sp_deep_b[0].sy : sp_sea->star[0].sy;
  for (int i = 0; i < 150; i++) { t += 10000; home_sample(&s, t, true, (int)x, (int)y); if (i % 3 == 0) picture(px); }
  const float swell = s.input.scene.style == SP_DEEP ? sp_deep_b[0].swell : sp_sea->star[0].swell;
  for (int i = 0; i < 30; i++) { t += 10000; home_sample(&s, t, false, 0, 0); }
  return swell;
}
static void begin(void) {
  s = (home_ui){.connected = true, .saved = true}; t = 1000000;
  s.live = (live_state){.valid = true, .count = 3}; for (int i = 0; i < 3; i++) s.live.ids[i] = 77 + (uint64_t)i;
  run(1);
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

  /* Shown all day and all night: the clock goes back once a day, by whole rounds of the Sea, so its water stays where it was. */
  begin(); s.live.count = 0; s.page = SPARKLES; run(1); s.input.scene.style = s.input.scene.style_from = SP_SEA;
  int back = 0; float worst = 0, step = 0;
  for (int day = 0; day < 3; day++) {
    while (s.input.scene.time < SP_CLOCK_DAY - 63) sparkles_advance(&s.input.scene, 1, 0, 0, 0);
    picture(px);
    for (int i = 0; i < 200; i++) {
      const float before = s.input.scene.time; sparkles_advance(&s.input.scene, 1 / 30.f, 0, 0, 0); picture(next);
      long d = 0; for (int k = 0; k < SPARKLES_PIXELS; k++) d += abs((next[k] >> 5 & 63) - (px[k] >> 5 & 63));
      const float mean = (float)d / SPARKLES_PIXELS;
      if (s.input.scene.time < before) { back++; worst = fmaxf(worst, mean); } else step = fmaxf(step, mean);
      memcpy(px, next, sizeof px);
    }
  }
  printf("shown for three days: the clock went back %d times; a picture differs %.3f a pixel there, %.3f at most elsewhere\n", back, worst, step);
  assert(back == 3 && worst > 0 && worst <= step * 1.5f);

  /* Going back does not bring an old press to life, nor end one that is still down. */
  sparkles_state p = {.time = 5000}; sparkles_advance(&p, .01f, 0, 0, 1); sparkles_advance(&p, .01f, 0, 0, 0); sparkles_advance(&p, .01f, .5f, 0, 1);
  assert(p.press_n == 2 && p.press[0].up > 0 && p.press[1].up < 0);
  sparkles_rewind(&p);
  assert(p.time < 60 && p.press[0].up >= 0 && p.press[0].born < p.time && p.press[1].up < 0 && p.time - p.press[1].born < .1f);
  puts("scene clock: as fine after two months as in the first minute, asleep or not: PASS");
  return 0;
}
