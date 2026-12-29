#pragma once
/* How the Ask page changes what it shows. Pure C in px and seconds (tests/host/ask_move_test.c); helper_ui.h
 * drives it, home_render.h draws it.
 *
 *  - Swipe sideways = another bot. Kotaro and his chat go with your finger; let go and he runs off that way,
 *    changes out of sight, and runs in from the other side in that bot's clothes.
 *  - Swipe down from the top = a new chat with the same bot. The old one comes down with your finger, under a
 *    mark that says so; let go and it drops out of the page, and he jumps in from above.
 *
 * Only what belongs to the chat moves: the light behind it, the bot's name at the top and the mic stay (a chat that
 * comes down is gone in the light before it reaches the mic: helper_sink). The
 * change itself (another bot, an empty chat) is made in the one moment when nothing of the chat is on the page
 * (ask_move_tick returns true), so no frame ever mixes the old one with the new one. */
#include <math.h>
#include <stdbool.h>

#define ASK_LEAVE_V 520.f     /* he runs off at least this fast (px/s; a quick swipe: as fast as the finger) ... */
#define ASK_LEAVE_V_MAX 1500.f
#define ASK_LEAVE_A 2400.f    /* ... and faster and faster (px/s2) */
#define ASK_FALL_A 5200.f     /* the old chat drops */
#define ASK_IN_S .60f         /* he runs in: quick, then slower until he is at his place */
#define ASK_IN_RUN .80f       /* the part of it his legs still run; then he skids to his place */
#define ASK_DROP_S .30f       /* he comes down from above, ... */
#define ASK_HOP_S .20f        /* ... and hops once */
#define ASK_HOP_PX 14.f
#define ASK_BACK_RATE 12.f    /* let go too early: back to its place (~80 ms time constant) */
#define ASK_PULL_PX 150.f     /* down: the chat never follows further than this, ... */
#define ASK_PULL_SOFT 190.f   /* ... and more and more slowly */
#define ASK_MARK_S .15f       /* the mark opens, and closes */
#define ASK_STRIDE 230.f      /* his legs go with the ground he covers: this many px in a second of his run ... */
#define ASK_LEGS_MIN 1.5f     /* ... but never slower than this (on the spot, held back by a finger; braking) ... */
#define ASK_LEGS_MAX 2.4f     /* ... nor faster than the screen can show */
#define ASK_PI 3.14159265f
#define ASK_TURN_S .16f       /* he turns round, never flips */

enum { ASK_STILL, ASK_DRAG, ASK_BACK, ASK_LEAVE, ASK_ARRIVE };
typedef struct {
  unsigned char phase;
  bool down;            /* false = sideways (another bot), true = down (a new chat) */
  signed char dir;      /* the way it goes: sideways -1 = left, +1 = right; down +1 */
  float at;             /* how far the chat is from its place (px; + = right / down) */
  float v;              /* leaving: its speed; arriving: where it started */
  float s;              /* seconds in this phase */
  float ready;          /* down: 0..1, how open the mark is: letting go now starts the new chat */
  float legs, was;      /* the clock of his run (s), and where he was at the last step */
  float face;           /* turned this far: 0 = as he stands (facing left), pi = to the right */
} ask_move;

/* At its place. (He may still be turning back to how he stands.) */
static inline void ask_move_rest(ask_move *m) { *m = (ask_move){.legs = m->legs, .face = m->face}; }
/* The finger drags it: px = how far (rubber-banded by the caller when there is no other bot). */
static inline void ask_move_drag(ask_move *m, bool down, float px) {
  if (m->phase != ASK_DRAG || m->down != down) *m = (ask_move){.phase = ASK_DRAG, .down = down, .legs = m->legs, .face = m->face};
  m->at = !down ? px : (px <= 0 ? 0 : ASK_PULL_PX * (1 - expf(-px / ASK_PULL_SOFT)));
  m->dir = (signed char)(down || px > 0 ? 1 : (px < 0 ? -1 : m->dir));
}
static inline void ask_move_back(ask_move *m) {
  if (m->phase != ASK_STILL) { m->phase = ASK_BACK; m->s = 0; }
}
/* Off it goes, from where the finger left it (v = how fast the finger was, px/s). */
static inline void ask_move_go(ask_move *m, bool down, int dir, float v) {
  float at = m->phase == ASK_DRAG && m->down == down && m->at * dir > 0 ? m->at : 0;
  *m = (ask_move){.phase = ASK_LEAVE, .down = down, .dir = (signed char)(dir < 0 ? -1 : 1), .at = at, .was = at, .ready = down ? m->ready : 0,
                  .legs = m->legs, .face = m->face};
  m->v = v < ASK_LEAVE_V ? ASK_LEAVE_V : (v > ASK_LEAVE_V_MAX ? ASK_LEAVE_V_MAX : v);
}
/* The new one comes in: from the other side, or from above. `out` = how far away nothing of it shows. */
static inline void ask_move_come(ask_move *m, float out) {
  float from = m->down ? -out : -m->dir * out;
  *m = (ask_move){.phase = ASK_ARRIVE, .down = m->down, .dir = m->dir, .at = from, .v = from, .was = from, .ready = m->ready, .legs = m->legs,
                  .face = !m->down && m->dir > 0 ? ASK_PI : 0};
}
static inline bool ask_move_step(ask_move *m, float dt, float out) {
  m->s += dt;
  if (m->phase == ASK_BACK || m->phase == ASK_ARRIVE) m->ready = fmaxf(m->ready - dt / ASK_MARK_S, 0);   /* the mark closes */
  if (m->phase == ASK_BACK) {
    m->at *= expf(-dt * ASK_BACK_RATE);
    if (m->at > -.75f && m->at < .75f) ask_move_rest(m);
  } else if (m->phase == ASK_LEAVE) {
    m->v += (m->down ? ASK_FALL_A : ASK_LEAVE_A) * dt;
    m->at += m->dir * m->v * dt;
    return m->at * m->dir >= out;
  } else if (m->phase == ASK_ARRIVE && !m->down) {
    float left = 1 - m->s / ASK_IN_S;
    if (left <= 0) ask_move_rest(m);
    else m->at = m->v * left * left;
  } else if (m->phase == ASK_ARRIVE) {
    float q = m->s / ASK_DROP_S, hop = (m->s - ASK_DROP_S) / ASK_HOP_S;
    if (hop >= 1) ask_move_rest(m);
    else m->at = q < 1 ? m->v * (1 - q * q) : -ASK_HOP_PX * 4 * hop * (1 - hop);
  }
  return false;
}
/* Which way his legs run now: -1 left, +1 right, 0 = they do not. */
static inline int ask_move_runs(const ask_move *m) {
  if (m->down || m->phase == ASK_STILL || m->phase == ASK_BACK) return 0;
  return m->phase == ASK_ARRIVE && m->s >= ASK_IN_S * ASK_IN_RUN ? 0 : m->dir;
}
/* One step. True = the old chat is out of sight now: change it and call ask_move_come(). */
static inline bool ask_move_tick(ask_move *m, float dt, float out) {
  if (dt <= 0 || (m->phase == ASK_STILL && m->face <= 0)) return false;
  const bool gone = m->phase != ASK_STILL && ask_move_step(m, dt, out);
  const float pace = fabsf(m->at - m->was) / (dt * ASK_STRIDE), to = ask_move_runs(m) > 0 ? ASK_PI : 0, turn = dt * ASK_PI / ASK_TURN_S;
  m->legs = ask_move_runs(m) ? m->legs + dt * fminf(fmaxf(pace, ASK_LEGS_MIN), ASK_LEGS_MAX) : 0;
  m->face = m->face < to ? fminf(m->face + turn, to) : fmaxf(m->face - turn, to);
  m->was = m->at;
  return gone;
}
/* Down: the finger is far enough (the mark opens), or not any more. */
static inline void ask_move_ready(ask_move *m, bool far_enough, float dt) {
  if (m->phase != ASK_DRAG || !m->down) return;
  m->ready += far_enough ? dt / ASK_MARK_S : -dt / ASK_MARK_S;
  m->ready = m->ready < 0 ? 0 : (m->ready > 1 ? 1 : m->ready);
}
/* He is in the air (coming down from above): no shadow under him. */
static inline bool ask_move_flies(const ask_move *m) { return m->down && m->phase == ASK_ARRIVE && m->s < ASK_DROP_S; }
static inline int ask_move_x(const ask_move *m) { return m->down ? 0 : (int)lroundf(m->at); }
static inline int ask_move_y(const ask_move *m) { return m->down ? (int)lroundf(m->at) : 0; }
