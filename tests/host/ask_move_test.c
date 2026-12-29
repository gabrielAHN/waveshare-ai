/* ask_move.h: the way from one chat of the Ask page to the next.
 *  - sideways: the chat goes with the finger, runs off that way, is changed exactly once, when nothing of it shows any
 *    more, and the next one comes in from the other side, slower and slower, to its exact place;
 *  - down: it follows the finger ever more slowly, drops, and the next one comes down from above and hops once;
 *  - let go too early: back to its place, nothing changed;
 *  - the path is the same at any frame rate, and all of it takes about a second at most. */
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include "ask_move.h"

typedef struct { int changes, turns; float s, low, high; } way;
/* lets it run until it stands still; `out` = how far the old one must go, `in` = where the new one starts */
static way finish(ask_move *m, float dt, float out, float in) {
  way w = {0};
  float last = m->at, step = 0;
  while (m->phase != ASK_STILL) {
    assert(w.s < 3);
    if (ask_move_tick(m, dt, out)) {
      assert(m->phase == ASK_LEAVE && fabsf(m->at) >= out);      /* nothing of the old one shows ... */
      ask_move_come(m, in);
      assert(m->phase == ASK_ARRIVE && fabsf(m->at) >= in - .01f);   /* ... and nothing of the new one yet */
      w.changes++;
      last = m->at; step = 0;
    } else {
      float d = m->at - last;
      if (d * step < 0) w.turns++;
      if (d != 0) step = d;
      last = m->at;
      if (w.changes) { if (m->at < w.low) w.low = m->at; if (m->at > w.high) w.high = m->at; }
    }
    w.s += dt;
  }
  assert(m->at == 0 && m->ready == 0);
  return w;
}
static void sideways(void) {
  for (int dir = -1; dir <= 1; dir += 2)
    for (int fast = 0; fast <= 1; fast++) {
      ask_move m = {0};
      for (int px = 0; px <= 100; px += 5) ask_move_drag(&m, false, (float)(px * dir));
      assert(m.phase == ASK_DRAG && m.at == 100.f * dir && ask_move_x(&m) == 100 * dir && ask_move_y(&m) == 0);
      ask_move_go(&m, false, dir, fast ? 2000 : 60);
      assert(m.at == 100.f * dir && ask_move_runs(&m) == dir);   /* from where the finger left it */
      ask_move n = m;
      way w = finish(&m, .01f, 300, 300);
      assert(w.changes == 1 && w.turns == 0);
      assert(dir > 0 ? w.high <= 0 && w.low < -250 : w.low >= 0 && w.high > 250);   /* in from the other side, never past its place */
      assert(w.s > .5f && w.s < 1.f);
      /* he runs that way all along, and stands still before he has arrived for good */
      int legs = 0, still = 0, seen = 0;
      float face = 0;
      for (int i = 0; i < 30; i++) ask_move_tick(&n, 1e-4f, 300);
      while (n.phase != ASK_STILL) {
        const float was = n.legs, before = n.face; const bool came = n.phase == ASK_ARRIVE;
        if (ask_move_tick(&n, .01f, 300)) { ask_move_come(&n, 300); continue; }
        if (n.phase == ASK_STILL) break;
        assert(!ask_move_flies(&n));
        if (ask_move_runs(&n)) {
          assert(ask_move_runs(&n) == dir && !still); legs++;
          assert(n.legs - was >= .0099f * ASK_LEGS_MIN && n.legs - was <= .01f * ASK_LEGS_MAX + 1e-4f);   /* his legs go with the ground he covers */
          seen |= 1 << ((int)(n.legs * 5) % 4);
          if (came) assert(n.face == (dir > 0 ? ASK_PI : 0));   /* he comes in facing the way he runs */
        } else still++;
        assert(fabsf(n.face - before) < ASK_PI * .01f / ASK_TURN_S + 1e-3f);   /* he turns, he never flips */
        if (n.face > face) face = n.face;
      }
      assert(legs > 30 && still > 5 && still < 20 && seen == 15);
      assert(dir > 0 ? face > 3.1f : face == 0);
      for (int i = 0; i < 30; i++) assert(!ask_move_tick(&n, .01f, 300));
      assert(n.phase == ASK_STILL && n.face == 0 && n.at == 0);   /* and stands as he always stands */
      printf("sideways %+d %s: %.2f s\n", dir, fast ? "fast" : "slow", (double)w.s);
    }
  /* a fast finger sends him off faster; no finger at all (USB, a command) starts from his place */
  ask_move a = {0}, b = {0};
  ask_move_go(&a, false, 1, 0); ask_move_go(&b, false, 1, 1400);
  assert(a.at == 0);
  int na = 0, nb = 0;
  while (!ask_move_tick(&a, .01f, 300)) na++;
  while (!ask_move_tick(&b, .01f, 300)) nb++;
  assert(nb < na);
}
static void down(void) {
  ask_move m = {0};
  float last = 0, gain = 1e9f;
  for (int px = 0; px <= 400; px += 10) {
    ask_move_drag(&m, true, (float)px);
    if (px) { assert(m.at > last && m.at - last < gain); gain = m.at - last; }   /* along, ever more slowly */
    last = m.at;
  }
  assert(m.at < ASK_PULL_PX && ask_move_y(&m) > 100 && ask_move_x(&m) == 0);
  /* the mark opens only when the finger is far enough, and closes again when it goes back */
  for (int i = 0; i < 30; i++) ask_move_ready(&m, false, .01f);
  assert(m.ready == 0);
  for (int i = 0; i < 30; i++) { float r = m.ready; ask_move_ready(&m, true, .01f); assert(m.ready >= r && m.ready - r < .1f); }
  assert(m.ready == 1);
  for (int i = 0; i < 30; i++) ask_move_ready(&m, false, .01f);
  assert(m.ready == 0);
  for (int i = 0; i < 30; i++) ask_move_ready(&m, true, .01f);
  ask_move_go(&m, true, 1, 800);
  assert(m.ready == 1 && !ask_move_runs(&m));
  ask_move n = m;
  way w = finish(&m, .01f, 260, 290);
  assert(w.changes == 1 && w.low < -250 && w.high <= 0 && w.s > .4f && w.s < 1.f);
  assert(w.turns == 2);                       /* the hop: up and down once */
  /* in the air until he lands, then a hop of ASK_HOP_PX at most */
  bool landed = false; float hop = 0;
  while (n.phase != ASK_STILL) {
    if (ask_move_tick(&n, .01f, 260)) ask_move_come(&n, 290);
    if (n.phase != ASK_ARRIVE) continue;
    if (ask_move_flies(&n)) assert(!landed); else { landed = true; if (-n.at > hop) hop = -n.at; }
  }
  assert(landed && hop > ASK_HOP_PX * .8f && hop <= ASK_HOP_PX + .01f);
  printf("down: %.2f s, a hop of %.0f px\n", (double)w.s, (double)hop);
}
static void back(void) {
  for (int k = 0; k < 3; k++) {
    ask_move m = {0};
    ask_move_drag(&m, k == 2, k == 0 ? -60.f : 80.f);
    if (k == 2) for (int i = 0; i < 9; i++) ask_move_ready(&m, true, .01f);
    ask_move_back(&m);
    way w = finish(&m, .01f, 300, 300);
    assert(w.changes == 0 && w.turns == 0 && w.s < .6f);
  }
  ask_move still = {0};
  ask_move_back(&still);
  assert(still.phase == ASK_STILL && !ask_move_tick(&still, .01f, 300));
}
static void frame_rate(void) {
  float s[4]; const float dt[4] = {.005f, .010f, .033f, .066f};
  for (int k = 0; k < 4; k++) {
    ask_move m = {0};
    ask_move_drag(&m, false, 90); ask_move_go(&m, false, 1, 600);
    way w = finish(&m, dt[k], 300, 300);
    assert(w.changes == 1);
    s[k] = w.s;
    assert(fabsf(s[k] - s[0]) < 2.2f * dt[k]);
  }
  printf("frame rate: %.2f s at 200/s, %.2f s at 15/s\n", (double)s[0], (double)s[3]);
}
int main(void) {
  sideways();
  down();
  back();
  frame_rate();
  puts("ask_move: with the finger, off, changed once out of sight, in from the other side / from above, back when let go early: PASS");
  return 0;
}
