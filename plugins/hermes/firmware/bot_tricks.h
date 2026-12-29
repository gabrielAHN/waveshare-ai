#pragma once
/* Kotaro's tricks: the thirteen of the quota menu-bar app's Kotaro (its tricks sheet), tick for tick, drawn live in
 * every bot's own clothes. bot_art.h includes this file after bot_draw_grid; include bot_art.h, not this.
 *
 * Six games with the glowing point (the command he was given): bat, keep-up, chase, circles, pounce, catch -- only
 * while Hermes works on it. Six of his own: pee, scratch, yawn, stretch, tail, roll-over -- only while nothing runs.
 * And the nap, which helper_ui.h starts by itself after BOT_NAP_S of quiet (here so it can be drawn like the rest).
 * A trick runs in the app's ticks of 0.1 s: its frame depends only on the trick and the tick (bot_trick fills a
 * motion from rest; whatever a trick adds -- a hydrant, a raised leg, the point -- is in that motion's fx).
 * The point is in art cells as on screen: x = grid column (0..BOT_GW), y = art row (grid row - BOT_GY). */
#ifndef BOT_GW
#error "include bot_art.h (it includes bot_tricks.h)"
#endif

#define BOT_POINT_R 5.5f     /* the point's radius, cells (the app: 5.5 pt, a cell of his a point wide) */
#define BOT_POINT_HALO 2.f   /* its soft glow beyond that, cells */
/* Its middle stays inside these, so all of it, glow included, stays on his grid (inside his touch box). */
#define BOT_POINT_X0 (BOT_POINT_R + BOT_POINT_HALO)
#define BOT_POINT_X1 ((float)BOT_GW - BOT_POINT_R - BOT_POINT_HALO)
#define BOT_POINT_Y0 (BOT_POINT_R + BOT_POINT_HALO - (float)BOT_GY)
#define BOT_POINT_Y1 ((float)(BOT_GH - BOT_GY) - BOT_POINT_R - BOT_POINT_HALO)
/* The tricks move the point as the app does, in its frame (he follows it with his eyes there, so every frame of
 * him is the app's): it waits in a row below him (BT_ROW) and runs along the ground in front of him. On the device
 * a caption pill sits right under his paws, so bot_point_map squeezes those lower rows (and the far sides) into his
 * own box, and moves its place in that row (under the middle of him) to the ground in front of his paws
 * (BOT_POINT_X, BOT_POINT_Y: he faces left, so that is to the left of them). */
#define BT_ROW 51.5f         /* the app: the row the points sit in */
#define BT_MID 22.f          /* the middle of him */
#define BT_GROUND 40.f       /* a point lying in front of his paws */
#define BT_HEAD_Y 10.1f      /* a point on his head while he lies low (keep-up) */
#define BT_SQUEEZE_Y 30.f    /* rows below this are squeezed (above it a point is where the app has it) */
#define BOT_POINT_X BOT_POINT_X0
#define BOT_POINT_Y BOT_POINT_Y1
static inline void bot_point_map(float *x, float *y) {
  float px = BT_MID + (*x - BT_MID) * (BT_MID - BOT_POINT_X0) / (BT_MID - 5.5f);   /* the app's widest: 5.5 .. 38.5 */
  px += (BOT_POINT_X - BT_MID) * bot_smooth((*y - BT_GROUND) / (BT_ROW - BT_GROUND));
  float py = *y > BT_SQUEEZE_Y ? BT_SQUEEZE_Y + (*y - BT_SQUEEZE_Y) * (BOT_POINT_Y1 - BT_SQUEEZE_Y) / (BT_ROW - BT_SQUEEZE_Y)
                               : *y < 12.f ? BOT_POINT_Y0 + *y * (12.f - BOT_POINT_Y0) / 12.f : *y;
  *x = fminf(fmaxf(px, BOT_POINT_X0), BOT_POINT_X1);
  *y = fminf(fmaxf(py, BOT_POINT_Y0), BOT_POINT_Y1);
}


/* ---- which way he looks ----------------------------------------------------------------------------
 * The 3/4 art has him from the left (and mirrored); in a trick he turns through whole views instead of
 * squashing: from the front, from behind and half from behind, in the same square cells. */
enum { BT_LEFT, BT_FRONT, BT_RIGHT, BT_BACK_RIGHT, BT_BACK, BT_BACK_LEFT };
static inline int bot_trick_facing(const bot_motion *m) {
  float a = m->turn * 180 / BOT_PI;
  a -= 360 * floorf(a / 360);
  return a < 60 ? BT_LEFT : a < 120 ? BT_FRONT : a < 195 ? BT_RIGHT : a < 247 ? BT_BACK_RIGHT : a < 293 ? BT_BACK : a < 345 ? BT_BACK_LEFT : BT_LEFT;
}
static inline bool bot_trick_mirrored(const bot_motion *m) {
  int f = bot_trick_facing(m);
  return f == BT_RIGHT || f == BT_BACK_RIGHT;
}

/* ---- the point's way --------------------------------------------------------------------------------
 * It flies to each stop, as high as gravity makes it for the time it takes, or it rolls there. */
typedef struct { float t, x, y; bool rolls; } bt_stop;
static inline void bt_fly(const bt_stop *way, int n, float t, bot_trick_fx *fx) {
  float x = BT_MID, y = BT_ROW, from = 0;
  fx->behind = false;
  for (int i = 0; i < n; i++) {
    if (t < way[i].t - .001f) {
      float took = way[i].t - from, u = (t - from) / took, up = way[i].rolls ? 0 : 32 * took * took;
      fx->ball_x = bot_lerp(x, way[i].x, u);
      fx->ball_y = bot_lerp(y, way[i].y, u) - 4 * up * u * (1 - u);
      return;
    }
    x = way[i].x; y = way[i].y; from = way[i].t;
  }
  fx->ball_x = x; fx->ball_y = y;
}
#define BT_FLY(way, t, m) bt_fly(way, (int)(sizeof(way) / sizeof(way[0])), t, &(m)->fx)
static inline bool bt_within(float t, float from, float to) { return t >= from - .001f && t < to - .001f; }
static inline bool bt_at(float t, float when) { return bt_within(t, when, when + .1f); }
static inline int bt_beat(float t, float per_second) { return (int)floorf(t * per_second + .01f) & 1; }
/* His head and brows follow the point. */
static inline void bt_watch(bot_motion *m) {
  int side = m->fx.ball_x < 15 ? -1 : m->fx.ball_x > 31 ? 1 : 0;
  if (bot_trick_mirrored(m)) side = -side;
  m->hx = side < 0 ? -1.f : side > 0 ? 2.f : 0.f;
  m->hy = m->fx.ball_y < 14 ? -1.f : m->fx.ball_y > 36 ? 1.f : 0.f;
  m->brows = m->fx.ball_y < 14 ? BOT_BROW_UP : BOT_BROW_DOT;
}
/* Turned to the right from one time to another. */
static inline void bt_face_right(bot_motion *m, float t, float from, float to) {
  m->turn = BOT_PI * (bot_smooth(bot_clamp01((t - from) / .5f)) - bot_smooth(bot_clamp01((t - to) / .5f)));
}
static inline void bt_smile(bot_motion *m) { m->eyes = BOT_EYE_HAPPY; m->mouth = BOT_MOUTH_SMILE; m->brows = BOT_BROW_UP; }
static inline void bt_wag(bot_motion *m, float t) { m->wag = bt_beat(t, 5) ? 1.f : -1.f; }
static inline void bt_perk(bot_motion *m, float up) { m->ear_f = m->ear_n = -up; }
/* He sees it in its row, lifts a paw, and at .3 s knocks it out. */
static inline void bt_knock(bot_motion *m, float t) {
  m->hy = 1;
  if (bt_within(t, .1f, .4f)) bt_perk(m, 1);
  if (bt_at(t, .2f)) { m->bow = .3f; m->paw_r = 3; }
  if (bt_at(t, .3f)) { m->bow = .55f; m->hy = 1; }
}

/* ---- games with the point -------------------------------------------------------------------------- */
/* Bats it up, jumps and bats it over to his other side, and there he bats it home. */
static inline float bt_bat(float t, bot_motion *m) {
  static const bt_stop way[] = {{.3f, BT_MID, BT_ROW, 1}, {.7f, 5.5f, BT_GROUND, 0}, {.9f, 5.5f, BT_GROUND, 1}, {1.7f, 6, 28, 0},
                                {2.7f, 39, BT_GROUND, 0}, {3.f, 39, BT_GROUND, 0}, {3.5f, BT_MID, BT_ROW, 0}, {3.8f, BT_MID, BT_ROW, 0}};
  BT_FLY(way, t, m);
  if (t < .4f) { bt_knock(m, t); return 4.2f; }
  bt_face_right(m, t, 2.1f, 3.5f);
  bt_watch(m);
  bt_perk(m, 1);
  m->wag = bt_beat(t, 5) ? .9f : -.9f;
  if (bt_at(t, .7f)) { m->bow = .35f; m->paw_l = 1; }
  if (bt_at(t, .8f)) { m->bow = .5f; m->paw_l = 3; bt_perk(m, 2); }
  if (bt_at(t, .9f)) { m->bow = .6f; m->dust = .3f; bt_perk(m, -1); }
  if (bt_within(t, 1.4f, 1.6f)) { m->bow = .45f; bt_perk(m, -1); }
  if (bt_within(t, 1.6f, 2.f)) {
    static const float high[4] = {4, 6.5f, 6, 3};
    int k = (int)((t - 1.6f) * 10 + .01f);
    m->jump = high[k]; m->paw_l = k == 1 ? 3 : 2; m->paw_r = 1; bt_perk(m, k < 2 ? -2 : 1);
    if (k) bt_smile(m);
  }
  if (bt_at(t, 2.f)) { m->bow = .35f; bt_perk(m, -1); }
  if (bt_within(t, 2.8f, 3.f)) { m->bow = .4f; m->paw_l = 3; bt_perk(m, 2); }
  if (bt_at(t, 3.f)) { m->bow = .6f; m->dust = .3f; bt_perk(m, -1); }
  if (t > 3.05f) { bt_smile(m); bt_perk(m, 0); }
  if (t > 3.85f) { m->hy = 0; m->wag = 0; }
  return 4.2f;
}
/* Knocks it up, gets under it, and keeps it up with his head. */
static inline float bt_keep_up(float t, bot_motion *m) {
  static const bt_stop way[] = {{.3f, BT_MID, BT_ROW, 1}, {1.2f, 18.5f, BT_HEAD_Y, 0}, {1.7f, 20.5f, BT_HEAD_Y, 0}, {2.2f, 17.5f, BT_HEAD_Y, 0},
                                {2.7f, 19.5f, BT_HEAD_Y, 0}, {3.3f, 6, BT_GROUND, 0}, {3.7f, 13, 43, 0}, {4.1f, BT_MID, BT_ROW, 0},
                                {4.3f, BT_MID, BT_ROW, 0}};
  BT_FLY(way, t, m);
  if (t < .4f) { bt_knock(m, t); return 4.6f; }
  m->lie = .85f * bot_env(t, .4f, .9f, 3.2f, 3.8f);
  bool hit = bt_at(t, 1.2f) || bt_at(t, 1.7f) || bt_at(t, 2.2f) || bt_at(t, 2.7f);
  m->brows = BOT_BROW_UP;
  bt_wag(m, t);
  if (t < 2.8f) {
    m->hy = hit ? 1.f : -1.f;
    bt_perk(m, hit ? -2.f : 1.f);
    if (hit) bt_smile(m);
  } else {
    bt_watch(m);
    if (t > 3.2f) bt_smile(m);
    if (t > 4.2f) { m->hy = 0; m->wag = 0; }
  }
  return 4.6f;
}
/* It runs away, he runs after it: to the left, back to the right and to the left again. */
static inline float bt_chase(float t, bot_motion *m) {
  static const bt_stop way[] = {{.3f, BT_MID, BT_ROW, 1}, {.7f, 12, 45, 0}, {1.f, 5.5f, 44, 0}, {1.4f, 17, 45, 0}, {1.8f, 28, 45, 0},
                                {2.2f, 38, 44, 0}, {2.4f, 38, 44, 0}, {2.8f, 27, 45, 0}, {3.2f, 16, 45, 0}, {3.5f, 8, 45, 0},
                                {3.9f, BT_MID, BT_ROW, 0}, {4.1f, BT_MID, BT_ROW, 0}};
  const float turns = 1.1f, back = 2.3f, done = 3.8f;
  BT_FLY(way, t, m);
  m->turn = BOT_PI * (bot_smooth((t - turns) / .5f) - bot_smooth((t - back) / .5f));
  if (bt_within(t, .4f, done)) {
    bool up = bt_beat(t, 5);
    m->jump = up ? 2.5f : .5f; m->bow = up ? .15f : .45f; m->by = up ? -1.f : 0.f;
    m->paw_l = 2.f * bt_beat(t, 2.5f); m->paw_r = 2.f * !bt_beat(t, 2.5f);
    m->hx = -1; bt_perk(m, up ? -2.f : 1.f); m->wag = up ? .9f : -.9f;
    m->mouth = BOT_MOUTH_SMILE; m->brows = BOT_BROW_UP;
    int f = bot_trick_facing(m);
    m->fx.dx = (int8_t)(f == BT_LEFT ? -1 : f == BT_RIGHT ? 1 : 0);
  } else if (t < done) {
    bt_knock(m, t); m->paw_r = 0; m->bow = 0;
    if (bt_at(t, .3f)) bt_perk(m, 2);
  } else {   /* it comes home; he pants */
    m->mouth = BOT_MOUTH_OPEN; m->open = 1 + bt_beat(t, 5); m->eyes = BOT_EYE_HAPPY; m->brows = BOT_BROW_UP;
    m->by = bt_beat(t, 5) ? -1.f : 0.f;
    bt_wag(m, t);
  }
  return 5.7f;
}
/* It circles him, in front and behind, and he spins after it. */
static inline float bt_circles(float t, bot_motion *m) {
  static const bt_stop out[] = {{.3f, BT_MID, BT_ROW, 1}, {.7f, 6, 39, 0}}, in[] = {{0, 6, 39, 0}, {.4f, BT_MID, BT_ROW, 0}, {.6f, BT_MID, BT_ROW, 0}};
  const float from = .7f, rounds = 2, one = 1.6f, to = from + rounds * one;
  float a = 2 * BOT_PI * bot_clamp01((t - from) / (to - from)) * rounds;
  if (t < from) BT_FLY(out, t, m);
  else if (t < to) { m->fx.ball_x = BT_MID - 16.5f * cosf(a); m->fx.ball_y = 39 + 7 * sinf(a); m->fx.behind = sinf(a) < -.05f; }
  else BT_FLY(in, t - to + .001f, m);
  if (t < .4f) { bt_knock(m, t); m->paw_r = 0; m->bow = 0; }
  else if (t < from) bt_watch(m);
  else if (t < to) {
    m->turn = a;   /* his eyes stay on the point */
    m->jump = 1.2f * fabsf(sinf(a));
    bt_wag(m, t);
    bt_perk(m, sinf(2 * a) > 0 ? 1.f : -1.f);
    m->dust = bot_frac(t * 3) + .001f;
    m->hx = -1;
    bt_smile(m);
  } else {   /* dizzy, while it comes home */
    int k = (int)((t - to) * 5 + .01f) & 3;
    m->hx = k == 0 ? -1.f : k == 2 ? 2.f : 0;
    m->hy = (float)(k & 1); bt_perk(m, k & 1 ? -1.f : 0.f);
    m->eyes = BOT_EYE_DIZZY; m->mouth = BOT_MOUTH_SMILE; m->brows = BOT_BROW_UP;
    m->fx.dizzy = t - to + .01f;
    if (t > to + 1.55f) { m->eyes = BOT_EYE_OPEN; m->hx = m->hy = m->fx.dizzy = 0; m->brows = BOT_BROW_DOT; }
  }
  return 6.f;
}
/* Down in front, a wiggle, and he jumps on it. It shoots out from under him: not under this paw -- there! */
static inline float bt_pounce(float t, bot_motion *m) {
  static const bt_stop way[] = {{.2f, BT_MID, BT_ROW, 1}, {.6f, 6, BT_GROUND, 0}, {.9f, 6, BT_GROUND, 1}, {1.1f, 6, BT_GROUND, 0},
                                {1.4f, 6, BT_GROUND, 1}, {1.6f, 6, BT_GROUND, 0}, {2.1f, 7, 41, 1}, {2.5f, 39, 42, 0}, {2.8f, 39, 42, 0},
                                {3.1f, 39, 42, 0}, {3.6f, BT_MID, BT_ROW, 0}, {3.9f, BT_MID, BT_ROW, 0}};
  BT_FLY(way, t, m);
  bt_face_right(m, t, 2.6f, 3.6f);
  bt_watch(m);
  if (bt_within(t, .5f, 1.7f)) {
    m->bow = t < .7f ? .5f : 1;
    bt_wag(m, 2 * t);
    m->bx = t > .8f && bt_beat(t, 5) ? -1.f : 0.f;
    bt_perk(m, 1); m->hx = -1; m->brows = BOT_BROW_DOT;
  } else if (bt_within(t, 1.7f, 2.1f)) {
    static const float high[4] = {5, 8, 8, 4.5f};
    int k = (int)((t - 1.7f) * 10 + .01f);
    m->jump = high[k]; m->bow = k < 2 ? .1f : .5f; m->paw_l = m->paw_r = k < 3 ? 3.f : 1.f; m->fx.dx = -1;
    bt_perk(m, k < 2 ? -2.f : 2.f); m->wag = 1;
    bt_smile(m);
  } else if (bt_within(t, 2.1f, 2.7f)) {
    m->bow = bt_at(t, 2.1f) ? .9f : .5f; m->fx.dx = (int8_t)(t < 2.3f ? -1 : 0);
    m->dust = t < 2.3f ? .3f + (t - 2.1f) * 4 : 0;
    m->hx = -1; m->hy = 1; m->brows = BOT_BROW_DOT;
    if (bt_within(t, 2.3f, 2.5f)) m->paw_l = 3;
    if (bt_within(t, 2.5f, 2.7f)) { m->paw_r = 3; m->hx = 0; }
    bt_perk(m, t < 2.3f ? -1.f : 1.f);
  } else if (t >= 2.7f) {
    bt_perk(m, t < 3.f ? 2.f : 0.f);
    if (t < 4.f) { m->mouth = BOT_MOUTH_SMILE; m->brows = BOT_BROW_UP; bt_wag(m, t); }
    else m->hy = 0;
    if (bt_within(t, 3.f, 4.f)) bt_smile(m);
    if (bt_at(t, 3.1f)) m->jump = 2;
  }
  return 4.3f;
}
/* Knocks it up, snaps it out of the air, shakes it, and lets it go. */
static inline float bt_catch(float t, bot_motion *m) {
  static const bt_stop up[] = {{.3f, BT_MID, BT_ROW, 1}, {1.2f, 16.5f, 21, 0}},
                       down[] = {{0, 16.5f, 24, 0}, {.4f, 14, 43, 0}, {.8f, BT_MID, BT_ROW, 0}, {1.f, BT_MID, BT_ROW, 0}};
  const float caught = 1.2f, lets_go = 2.9f;
  BT_FLY(up, t, m);
  if (t < .4f) { bt_knock(m, t); return 4.2f; }
  if (t < caught) {
    bt_watch(m);
    bt_perk(m, 1);
    if (bt_within(t, .9f, 1.1f)) { m->bow = .35f; m->brows = BOT_BROW_UP; }
    if (bt_at(t, 1.1f)) { m->jump = 2; m->mouth = BOT_MOUTH_OPEN; m->open = 3; m->hy = 0; m->paw_l = m->paw_r = 1; bt_perk(m, -2); }
  } else if (t < lets_go) {
    bool shakes = bt_within(t, 1.5f, 2.3f);
    int side = bt_beat(t, 10);
    m->jump = bt_at(t, caught) ? 3.f : bt_at(t, 1.3f) ? 1.5f : 0.f;
    m->hx = shakes ? (side ? 2.f : -1.f) : 0;
    m->bx = shakes && !side ? -1.f : 0.f;
    m->eyes = BOT_EYE_HAPPY; m->brows = BOT_BROW_UP;
    m->ear_f = shakes ? (side ? 2.f : -2.f) : -1.f; m->ear_n = shakes ? (side ? -2.f : 2.f) : -1.f;
    bt_wag(m, 2 * t);
    if (bt_within(t, 2.3f, lets_go)) m->heart = (t - 2.3f) / .6f + .001f;
    m->fx.ball_x = 16.5f + (float)bot_ri(m->hx + m->bx); m->fx.ball_y = 24 - m->jump; m->fx.behind = false;
  } else {
    BT_FLY(down, t - lets_go + .001f, m);
    bt_watch(m);
    m->mouth = t < 3.1f ? BOT_MOUTH_OPEN : BOT_MOUTH_SMILE; m->open = 2;
    m->brows = BOT_BROW_UP;
    if (t < 3.9f) bt_wag(m, t);
    else { m->hy = 0; m->mouth = BOT_MOUTH_SMILE; }
  }
  return 4.2f;
}

/* ---- on his own ------------------------------------------------------------------------------------ */
/* A hydrant comes up out of the ground; he stands, lifts a hind leg, shakes it off, and the hydrant sinks. */
static inline float bt_pee(float t, bot_motion *m) {
  static const int rises[] = {3, 7, 11, 13, 12};
  int k = (int)((t - .3f) * 10 + .01f), sinks = (int)((t - 6.f) * 10 + .01f);
  bot_trick_fx *fx = &m->fx;
  fx->stand = bot_env(t, 0, .4f, 5.8f, 6.3f);
  int h = t < .3f ? 0 : sinks >= 0 ? 12 - 4 * (sinks + 1) : k < 5 ? (rises[k] > 12 ? 12 : rises[k]) : 12;
  fx->hydrant = (int8_t)(h > 0 ? h : 0);
  fx->leg = bot_env(t, .9f, 1.3f, 4.8f, 5.2f);
  if (bt_within(t, 4.2f, 4.8f)) fx->leg = bt_beat(t, 10) ? .8f : 1;   /* shakes it off */
  if (bt_within(t, 1.4f, 4.f) || (bt_within(t, 4.f, 4.7f) && !bt_beat(t, 5))) fx->pee = t;
  fx->puddle = t < 1.7f ? 0 : 5.5f * bot_smooth((t - 1.7f) / 2.2f) * (1 - bot_smooth((t - 5.4f) / .7f));
  m->hx = bt_within(t, .2f, .9f) ? 1.f : 0;
  m->ear_f = m->ear_n = bt_within(t, .2f, .9f) ? -1.f : bt_within(t, 1.6f, 4.f) ? 1.f : 0;
  m->wag = .3f * sinf(t * 4);
  if (bt_within(t, .9f, 1.6f)) m->eyes = BOT_EYE_HALF;
  if (bt_within(t, 1.6f, 4.2f)) { m->eyes = BOT_EYE_HAPPY; m->brows = BOT_BROW_UP; m->hy = bt_within(t, 1.6f, 2.f) ? -1.f : 0.f; }
  if (bt_within(t, 5.f, 6.f)) { bt_smile(m); m->wag = bt_beat(t, 5) ? 1.f : -1.f; m->twinkle = (t - 5.f) + .001f; }
  return 6.6f;
}
/* bot_art.h's own routines (stretch, yawn, tail), on the app's clock. */
static inline float bt_routine(float t, bot_pose *b, bot_motion *m, int which, float length) {
  b->t = 50 + t;
  m->wag = .5f * sinf(2 * BOT_PI * t / length);
  bot_routine(b, which, t, m);
  return length;
}
/* A hind paw at the root of his ear, twice, and then he shakes his head. */
static inline float bt_scratch(float t, bot_motion *m) {
  float u = m->fx.scratch = bot_env(t, .1f, .4f, 2.5f, 2.8f);
  m->droop = u;
  if (u > .5f) {
    m->scratch_k = bt_within(t, .5f, 1.4f) || bt_within(t, 1.7f, 2.5f) ? bt_beat(t, 10) : 0;
    m->hx = 2; m->hy = 1.f + (float)m->scratch_k;
    m->ear_n = (float)m->scratch_k; m->ear_f = 1;
    bt_smile(m);
  }
  if (bt_within(t, 2.9f, 3.5f)) {
    int k = bt_beat(t, 10);
    m->hx = k ? 1.f : -1.f; m->ear_f = k ? 2.f : -1.f; m->ear_n = k ? -1.f : 2.f;
    m->eyes = BOT_EYE_BLINK; m->wag = k ? 1.f : -1.f;
  }
  return 3.8f;
}
/* Lies down, rolls onto his back, kicks his paws in the air, and rolls back. */
static inline float bt_roll_over(float t, bot_motion *m) {
  m->lie = bot_env(t, 0, .6f, 3.6f, 4.2f);
  m->fx.rolled = (int8_t)(bt_within(t, 1.2f, 3.2f) ? 2 : bt_within(t, 1.f, 3.4f) ? 1 : 0);
  m->fx.kick = (int8_t)bt_beat(t, 5);
  if (m->fx.rolled) m->hx = m->fx.rolled == 2 && bt_beat(t, 2.5f) ? 1.f : 0.f;
  else m->ear_f = m->ear_n = 2 * m->lie;
  if (m->lie > .6f) bt_smile(m);
  bt_wag(m, t);
  if (t > 4.25f) m->wag = 0;
  return 4.5f;
}
/* Only while nothing runs: a real nap. */
static inline float bt_nap(float t, bot_pose *b, bot_motion *m) {
  const float asleep = 12;
  b->t = 5 + t;
  if (t < BOT_LIE_S + asleep) b->idle_s = BOT_NAP_S + t;
  else { b->wake_s = t - BOT_LIE_S - asleep + .001f; b->wake_from = 1; }
  bot_nap(b, m);
  return BOT_LIE_S + asleep + 1.7f;
}

/* Trick rt, s seconds in: its motion from rest (m), its length in seconds. b is not read: a trick looks the same
 * whatever is going on round it. A game's point is moved into his box (bot_point_map). */
static inline float bot_trick(int rt, float s, const bot_pose *b, bot_motion *m) {
  (void)b;
  bot_pose q;   /* the trick's own clock */
  memset(&q, 0, sizeof q);
  q.look = BOT_LOOK_PLAIN; q.u = 1; q.t = 5;
  const float t = (float)(int)floorf(s * 10.f + .001f) * .1f;   /* the app's tick */
  float len = 0;
  bot_motion_rest(m);
  switch (rt) {
    case BOT_RT_BAT: len = bt_bat(t, m); break;
    case BOT_RT_KEEP_UP: len = bt_keep_up(t, m); break;
    case BOT_RT_CHASE: len = bt_chase(t, m); break;
    case BOT_RT_CIRCLES: len = bt_circles(t, m); break;
    case BOT_RT_POUNCE: len = bt_pounce(t, m); break;
    case BOT_RT_CATCH: len = bt_catch(t, m); break;
    case BOT_RT_PEE: len = bt_pee(t, m); break;
    case BOT_RT_SCRATCH: len = bt_scratch(t, m); break;
    case BOT_RT_YAWN: len = bt_routine(t, &q, m, BOT_RT_YAWN, 2.f); break;
    case BOT_RT_STRETCH: len = bt_routine(t, &q, m, BOT_RT_STRETCH, 2.4f); break;
    case BOT_RT_TAIL: len = bt_routine(t, &q, m, BOT_RT_TAIL, 2.4f); break;
    case BOT_RT_ROLL_OVER: len = bt_roll_over(t, m); break;
    case BOT_RT_NAP: len = bt_nap(t, &q, m); break;
    default: return 0;
  }
  m->fx.whole = true;
  if (bot_trick_game(rt)) { m->fx.ball = true; bot_point_map(&m->fx.ball_x, &m->fx.ball_y); }
  return len;
}

/* ---- his clothes on the other views ----------------------------------------------------------------
 * The 3/4 views dress him in bot_draw_grid; these do the same for the turned and rolled ones: a shirt (striped
 * or not, a hoodie's body included) on his torso inside a cut, sleeves on the legs that come out of it, a hood,
 * a collar. Chest prints only show where his chest faces you (3/4 and from the front). */
static inline bool bt_striped(const bot_el *cut, int x, int y, bool lies) {   /* stripes run round him */
  const bot_el turned = {cut->y, cut->x, cut->ry, cut->rx};
  return lies ? bot_stripe(&turned, y, x) : bot_stripe(cut, x, y);
}
static inline void bt_wear_shirt(bot_grid *g, bot_el cut, bool lies, uint8_t wear) {
  if (!bot_wears_shirt(wear)) return;
  for (int y = 0; y < BOT_GH; y++)
    for (int x = 0; x < BOT_GW; x++) {
      int ax = x - g->dx, ay = y - g->dy;
      if (g->p[y][x] != BP_TORSO || !bot_shirt_in(&cut, ax, ay)) continue;
      g->p[y][x] = BP_SHIRT;
      g->c[y][x] = wear == BOT_WEAR_STRIPED_TEE && bt_striped(&cut, ax, ay, lies) ? BX_CLOTH2 : BX_CLOTH;
    }
}
/* Two rows of sleeve on the legs that come out of it. */
static inline void bt_sleeves(bot_grid *g, bot_el cut, uint8_t wear) {
  if (!bot_wears_shirt(wear)) return;
  for (int y = 2; y < BOT_GH - 3; y++)
    for (int x = 0; x < BOT_GW; x++) {
      uint8_t p = g->p[y][x];
      if ((p != BP_LEGL && p != BP_LEGR) || !bot_shirt_in(&cut, x - g->dx, y - g->dy)) continue;
      if ((g->p[y - 1][x] == p && g->p[y - 2][x] == p) || g->p[y + 3][x] != p) continue;
      g->c[y][x] = wear == BOT_WEAR_STRIPED_TEE && bot_stripe(&cut, x - g->dx, y - g->dy) ? BX_CLOTH2 : BX_CLOTH;
    }
}
/* The collar: a band on his neck where it leaves his head (the head's ellipse, grid cells), on the side towards
 * his body (nx, ny), like bot_draw_grid's. */
static inline void bt_collar(bot_grid *g, float hx, float hy, float rx, float ry, float nx, float ny) {
  for (int y = 0; y < BOT_GH; y++)
    for (int x = 0; x < BOT_GW; x++) {
      if (g->p[y][x] != BP_TORSO) continue;
      float dx = (x + .5f - hx) / rx, dy = (y + .5f - hy) / ry, d = dx * dx + dy * dy;
      if (dx * nx + dy * ny > .3f && d > 1.f && d <= 1.5f) g->c[y][x] = BX_CLOTH;
    }
}
/* A hood: a soft bump of cloth with its opening (a darker fold) towards (ox, oy). */
static inline void bt_hood(bot_grid *g, float x, float y, float rx, float ry, float ox, float oy, uint8_t part) {
  bg_ell(g, x, y, rx, ry, BX_CLOTH, part, 0);
  bg_ell(g, x + ox * rx * .4f, y + oy * ry * .4f, rx * .5f, ry * .45f, BX_CLOTH_DK, 0, part);
}
/* The outfit's chest prints, the chest (or, for a collar, his chin) dx, dy cells from where it is sitting in 3/4. */
static inline void bt_prints(bot_grid *g, const bot_outfit *dress, int dx, int dy) {
  g->dx = dx; g->dy = BOT_GY + dy;
  for (int i = 0; i < 2; i++) {
    const bot_print *pr = &dress->print[i];
    if (pr->bits && pr->rows)
      bg_bits(g, pr->x, pr->y, pr->bits, pr->rows, pr->ink == BOT_INK_EMBLEM ? BX_CLOTH_DK : BX_CLOTH2, 0,
              dress->wear == BOT_WEAR_COLLAR ? BP_TORSO : BP_SHIRT);
  }
}

/* ---- rolling over -----------------------------------------------------------------------------------
 * On his side (1), his crown to the left, then on his back (2), his head towards you, belly and paws up. The face
 * is his own, drawn upright first on the same grid and kept in a little box, then turned a quarter or half round. */
#define BT_FACE_X 7
#define BT_FACE_W 26
#define BT_FACE_H 24
static inline void bot_draw_rolled(bot_grid *g, const bot_pose *b, const bot_motion *m, const bot_outfit *dress) {
  uint8_t face[BT_FACE_H][BT_FACE_W];   /* what is on his face, upright (art rows 0..23, grid columns 7..32) */
  {
    bot_motion up = *m;
    up.lie = up.bow = up.hx = up.hy = up.bx = up.by = 0;
    up.fx = (bot_trick_fx){0};
    bot_draw_grid(g, b, &up, bot_outfit_of(BOT_LOOK_PLAIN));
    for (int y = 0; y < BT_FACE_H; y++)
      for (int x = 0; x < BT_FACE_W; x++) {
        uint8_t c = g->c[BOT_GY + y][BT_FACE_X + x];
        face[y][x] = g->p[BOT_GY + y][BT_FACE_X + x] != BP_HEAD || bot_fur(c) || c == BX_LINE ? 0 : c;
      }
  }
  const uint8_t wear = dress->wear;
  const bool shirt = bot_wears_shirt(wear);
  memset(g->c, 0, sizeof g->c);
  memset(g->p, 0, sizeof g->p);
  g->clipped = 0; g->dx = 0; g->dy = BOT_GY;
  const bool back = m->fx.rolled == 2;
  const int sway = bot_ri(m->hx);
  if (back) {
    const float cx = 21.8f + sway;
    for (int k = 0; k <= 4; k++) bg_ell(g, 21.8f + m->wag * 1.1f * k, 10 - 1.5f * k, 1.9f, 1.9f, BX_FUR, BP_TAIL, 0);
    bg_ell(g, 21.8f, 18, 10.6f, 9, BX_FUR, BP_TORSO, 0);
    bt_wear_shirt(g, (bot_el){21.8f, 23, 14, 11}, false, wear);
    static const struct { float x0, y0, x1, y1, r; uint8_t part; } leg[4] = {   /* hind, front; left, right */
        {15.5f, 13, 12.2f, 8.2f, 3.3f, BP_HOOD}, {28.1f, 13, 31.4f, 8.2f, 3.3f, BP_HOOD},
        {13.4f, 20.5f, 8.6f, 17.6f, 3, BP_KICK}, {30.2f, 20.5f, 35, 17.6f, 3, BP_KICK}};
    float paw[4][2];
    for (int i = 0; i < 4; i++) {
      bool out = (i == 0 || i == 3) == (m->fx.kick != 0);
      float x = paw[i][0] = leg[i].x1 + (out ? (i & 1 ? 1.f : -1.f) : 0), y = paw[i][1] = leg[i].y1 - (out ? 1.6f : -.6f);
      for (int k = 0; k <= 5; k++)   /* his front legs come out of sleeves */
        bg_ell(g, bot_lerp(leg[i].x0, x, k / 5.f), bot_lerp(leg[i].y0, y, k / 5.f), 2.4f, 2.4f,
               i < 2 || k > 2 || !shirt ? BX_FUR : k == 1 && wear == BOT_WEAR_STRIPED_TEE ? BX_CLOTH2 : BX_CLOTH, leg[i].part, 0);
      bg_ell(g, x, y, leg[i].r, leg[i].r - .3f, BX_FUR, leg[i].part, 0);
    }
    if (wear == BOT_WEAR_HOODIE) bt_hood(g, cx, 26.4f, 8.6f, 3.2f, 0, -1, BP_KICK);   /* bunched under his neck */
    bg_ell(g, cx - 11.4f, 37, 4, 4.3f, BX_FUR, BP_EARF, 0);
    bg_ell(g, cx, 30.5f, 12.2f, 10.8f, BX_FUR, BP_HEAD, 0);
    bg_ell(g, cx + 11.4f, 37, 4, 4.3f, BX_FUR, BP_EARN, 0);
    bot_pass_shade(g);
    bg_ell(g, 21.4f, 16.2f, 7.2f, 6, BX_MUZZLE, 0, BP_TORSO);   /* his belly, where no shirt covers it */
    if (wear == BOT_WEAR_COLLAR) bt_collar(g, cx, BOT_GY + 30.5f, 12.2f, 10.8f, 0, -1);   /* over his belly, at his neck */
    for (int i = 0; i < 4; i++) {   /* his pads */
      int x = (int)floorf(paw[i][0]), y = (int)floorf(paw[i][1]);
      bg_rect(g, x - 1, y, x, y + (i < 2), BX_PAD, 0, 0);
      if (i < 2) { bg_put(g, x - 2, y - 2, BX_PAD, 0, 0); bg_put(g, x + 1, y - 2, BX_PAD, 0, 0); }
    }
  } else {
    const float cx = 15.8f, cy = 29.2f;
    for (int k = 0; k <= 4; k++) bg_ell(g, 37 + 1.f * k, 37.5f + .35f * k - (m->wag > 0 ? .6f * k : 0), 2.f - .15f * k, 2.f - .15f * k, BX_FUR, BP_TAIL, 0);
    bg_ell(g, 28.8f, 33.6f, 10.6f, 8, BX_FUR, BP_TORSO, 0);
    bt_wear_shirt(g, (bot_el){23.6f, 33, 10.4f, 13}, true, wear);
    if (wear == BOT_WEAR_COLLAR) bt_collar(g, cx, BOT_GY + cy, 10.8f, 12.2f, 1, 0);
    if (wear == BOT_WEAR_HOODIE) bt_hood(g, 24.4f, 26.6f, 4.6f, 3.4f, -1, 0, BP_HOOD);   /* on the back of his neck */
    bg_ell(g, cx + 1.5f, 38.6f, 5, 3, BX_FUR, BP_EARF, 0);
    bg_ell(g, cx, cy, 10.8f, 12.2f, BX_FUR, BP_HEAD, 0);
    bg_ell(g, cx + 1, 18.2f, 3.2f, 3, BX_FUR, BP_EARN, 0);
    bg_ell(g, cx + 5, 17.4f, 5, 3.8f, BX_FUR, BP_EARN, 0);
    for (int i = 0; i < 3; i++) bg_ell(g, 25.5f + 5.4f * i, i == 1 ? 39.2f : 38.8f, 2.5f, 2.3f, BX_FUR, i & 1 ? BP_LEGR : BP_FXF, 0);
    bot_pass_shade(g);
    for (int i = 0; i < 3; i++) bg_rect(g, (int)(25.5f + 5.4f * i) - 1, 39, (int)(25.5f + 5.4f * i), 39, BX_PAD, 0, 0);
  }
  /* what is on his face */
  for (int y = 0; y < BT_FACE_H; y++)
    for (int x = 0; x < BT_FACE_W; x++) {
      uint8_t c = face[y][x];
      if (!c) continue;
      int gx = BT_FACE_X + x;
      if (back) bg_put(g, 40 + sway - gx, 42 - y, c, 0, BP_HEAD);
      else bg_put(g, 3 + y, 48 - gx, c, 0, BP_HEAD);
    }
  bot_pass_outline(g);
}

/* ---- turning round: from the front, from behind, half from behind (looking away to the left) --------- */
static inline void bt_curve(bot_grid *g, float x0, float y0, float x1, float y1, float x2, float y2, float thick, float thin, uint8_t part) {
  for (int k = 0; k <= 8; k++) {
    float s = k / 8.f, a = (1 - s) * (1 - s), b = 2 * s * (1 - s), c = s * s, r = bot_lerp(thick, thin, s);
    bg_ell(g, a * x0 + b * x1 + c * x2, a * y0 + b * y1 + c * y2, r, r, BX_FUR, part, 0);
  }
}
static inline void bot_draw_turned(bot_grid *g, const bot_pose *b, const bot_motion *m, const bot_outfit *dress, int way) {
  (void)b;
  const float mid = BT_MID;
  const uint8_t wear = dress->wear;
  memset(g->c, 0, sizeof g->c);
  memset(g->p, 0, sizeof g->p);
  g->clipped = 0;
  bot_body B;
  bot_body_at(&B, m->bow, m->lie);
  int bx, by, hx, hy, tuck;
  bot_offsets(m, &B, &bx, &by, &hx, &hy, &tuck);
  hx = hx > 1 ? 1 : hx;
  const int left = bot_ri(m->ear_f), right = bot_ri(m->ear_n), pl = bot_ri(m->paw_l), pr = bot_ri(m->paw_r);
  const float w = m->wag, down = B.shoulders.y - bot_sit.shoulders.y, low = B.chest.y - bot_sit.chest.y;
  bot_el cut = {mid, 23 + .6f * down, 14.6f, 12.6f};
  g->dx = 0; g->dy = BOT_GY + by;
  if (way == BT_FRONT) {
    bt_curve(g, mid + 6 * w, 35, mid + 15 * w, 36, mid + 17 * w, 28, 2.4f, 1.9f, BP_TAIL);
    bg_ell(g, mid, 26.5f + down, 8.8f, 5, BX_FUR, BP_TORSO, 0);
    bg_ell(g, mid, 32.5f + low, 10.2f, 7.4f - low, BX_FUR, BP_TORSO, 0);
    bt_wear_shirt(g, cut, false, wear);
    if (wear == BOT_WEAR_HOODIE) bt_hood(g, mid, 23.4f + down, 10.4f, 3.6f, 0, 1, BP_HOOD);   /* round his neck, under his chin */
    g->dy = BOT_GY;
    for (int k = -1; k <= 1; k += 2) {
      bg_ell(g, mid + 9.2f * k, 36.6f, 4.2f, 3.8f, BX_FUR, BP_HAUNCH, 0);
      bg_ell(g, mid + 10 * k, 40.4f, 3.9f, 1.6f, BX_FUR, BP_HAUNCH, 0);
      bot_sheet_toes(g, mid - .5f + 10.5f * k, 39.9f, BP_HAUNCH);
    }
    bg_rect(g, 17, 34, 20, 39 - pl, BX_FUR, BP_LEGL, 0);
    bg_ell(g, 18.2f, 39.7f - pl, 3.4f, 2.4f, BX_FUR, BP_LEGL, 0);
    bot_sheet_toes(g, 18, 39.7f - pl, BP_LEGL);
    bg_rect(g, 22, 34, 26, 39 - pr, BX_FUR, BP_LEGR, 0);
    bg_ell(g, 25.2f, 39.7f - pr, 3.7f, 2.4f, BX_FUR, BP_LEGR, 0);
    bot_sheet_toes(g, 25, 39.7f - pr, BP_LEGR);
    bt_sleeves(g, cut, wear);
  } else if (way == BT_BACK) {
    bg_ell(g, mid, 26.5f + down, 8.8f, 5, BX_FUR, BP_TORSO, 0);
    bg_ell(g, mid, 33 + low, 10.6f, 7.4f - low, BX_FUR, BP_TORSO, 0);
    bg_ell(g, mid, 36.6f, 9.4f, 5, BX_FUR, BP_TORSO, 0);
    bt_wear_shirt(g, cut, false, wear);
    if (wear == BOT_WEAR_HOODIE) bt_hood(g, mid, 25.4f + down, 7.6f, 4.8f, 0, -1, BP_HOOD);   /* down his back */
    g->dy = BOT_GY;
    for (int k = -1; k <= 1; k += 2) {
      bg_ell(g, mid + 8.8f * k, 36.8f, 4, 3.8f, BX_FUR, BP_HAUNCH, 0);
      bg_ell(g, mid + 9.2f * k, 40.2f, 3.5f, 1.8f, BX_FUR, BP_HAUNCH, 0);
    }
    const int side = w < 0 ? -1 : 1;
    bt_curve(g, mid, 37, mid + 4 * side, 32, mid + 2.5f * side, 26 - fabsf(w), 2.5f, 1.8f, BP_KICK);
  } else {   /* half from behind, looking away to the left */
    bg_rect(g, 9, 33, 12, 39 - pl, BX_FUR, BP_TAIL, 0);
    bg_ell(g, 9.8f, 39.7f - pl, 3.4f, 2.3f, BX_FUR, BP_TAIL, 0);
    bg_ell(g, 18, 27 + down, 8.4f, 5, BX_FUR, BP_TORSO, 0);
    bg_ell(g, 20, 32.4f + low, 9.8f, 7 - low, BX_FUR, BP_TORSO, 0);
    bg_ell(g, 24, 34.6f, 9.8f, 6.6f, BX_FUR, BP_TORSO, 0);
    cut.x = 17.6f;
    bt_wear_shirt(g, cut, false, wear);
    if (wear == BOT_WEAR_HOODIE) bt_hood(g, 23.f, 25.4f + down, 6.8f, 4.4f, -.5f, -1, BP_HOOD);
    g->dy = BOT_GY;
    bg_ell(g, 26.6f, 36.4f, 5.6f, 4.2f, BX_FUR, BP_HAUNCH, 0);
    bg_ell(g, 23.6f, 40.4f, 4.4f, 1.6f, BX_FUR, BP_HAUNCH, 0);
    bot_sheet_toes(g, 21.6f, 39.9f, BP_HAUNCH);
    bt_curve(g, 30.5f, 35, 36.6f, 34.4f, 38 + w, 26.4f, 2.6f, 1.8f, BP_KICK);
  }
  for (int y = BOT_GY + BOT_GROUND + 1; y < BOT_GH; y++) memset(g->c[y], 0, sizeof g->c[0]), memset(g->p[y], 0, sizeof g->p[0]);
  g->dx = hx; g->dy = BOT_GY + hy;
  if (way == BT_BACK_LEFT) {
    bg_ell(g, 30.6f, 11.8f + right, 2.8f, 3.2f, BX_FUR, BP_EARF, 0);
    bg_ell(g, 31.4f, 16.6f + right, 3.8f, 4.8f, BX_FUR, BP_EARF, 0);
    bg_ell(g, 7, 16.6f, 3.8f, 3, BX_MUZZLE, BP_EARF, 0);   /* his muzzle, past his cheek */
    bg_ell(g, 20, 12.5f, 12.2f, 10.8f, BX_FUR, BP_HEAD, 0);
    bg_ell(g, 13.6f, 11.4f + left, 3, 3.4f, BX_FUR, BP_EARN, 0);
    bg_ell(g, 12.8f, 16.6f + left, 4.2f, 5, BX_FUR, BP_EARN, 0);
  } else {
    bg_ell(g, mid, 12.5f, 12.2f, 10.8f, BX_FUR, BP_HEAD, 0);
    bg_ell(g, mid - 11.8f, 11.4f + left, 3, 3.4f, BX_FUR, BP_EARN, 0);
    bg_ell(g, mid - 12.8f, 16.4f + left, 4.2f, 5, BX_FUR, BP_EARN, 0);
    bg_ell(g, mid + 11.8f, 11.4f + right, 3, 3.4f, BX_FUR, BP_EARN, 0);
    bg_ell(g, mid + 12.8f, 16.4f + right, 4.2f, 5, BX_FUR, BP_EARN, 0);
  }
  if (wear == BOT_WEAR_COLLAR) bt_collar(g, (way == BT_BACK_LEFT ? 20.f : mid) + hx, BOT_GY + hy + 12.5f, 12.2f, 10.8f, 0, 1);
  bot_pass_shade(g);
  if (way == BT_FRONT) {
    static const char *const nose[3] = {"####", "####", ".##."}, *const calm[2] = {"#..##..#", ".##..##."}, *const smile[3] = {"#....#", ".####.", ".#oo#."};
    bg_ell(g, mid, 17.4f, 5.8f, 3.8f, BX_MUZZLE, 0, BP_HEAD);
    bot_eye(g, 15, 10, m->eyes);
    bot_eye(g, 25, 10, m->eyes);
    const int up = m->brows == BOT_BROW_UP;
    bg_put(g, 16, 7 - up, BX_EYE, 0, BP_HEAD);
    bg_put(g, 27, 7 - up, BX_EYE, 0, BP_HEAD);
    bg_bits(g, 20, 15, nose, 3, BX_EYE, 0, BP_HEAD);
    bg_put(g, 21, 16, BX_NOSE_HI, 0, BP_HEAD);
    if (m->mouth == BOT_MOUTH_SMILE) { bg_bits(g, 19, 18, smile, 3, BX_EYE, 0, BP_HEAD); bg_rect(g, 21, 20, 22, 20, BX_MOUTH, 0, BP_HEAD); }
    else bg_bits(g, 18, 18, calm, 2, BX_EYE, 0, BP_HEAD);
    bg_rect(g, 12, 17, 13, 17, BX_BLUSH, 0, BP_HEAD);
    bg_rect(g, 30, 17, 31, 17, BX_BLUSH, 0, BP_HEAD);
    /* his chest faces you: the outfit's prints, moved to the middle of him */
    if (wear == BOT_WEAR_COLLAR) bt_prints(g, dress, hx + bot_ri(mid - 19.2f), hy);
    else bt_prints(g, dress, bot_ri(mid - bot_sit.chest.x) + 1, by);
  } else {   /* the curls on the back of his head */
    static const char *const curl[2] = {".##.", "#..#"};
    static const int8_t at[5][2] = {{16, 6}, {24, 5}, {20, 10}, {27, 11}, {21, 16}};
    for (int i = 0; i < 5; i++) bg_bits(g, at[i][0], at[i][1], curl, 2, BX_TAN, 0, BP_HEAD);
    if (way == BT_BACK_LEFT) bg_rect(g, 3, 15, 4, 16, BX_EYE, 0, BP_EARF);   /* and his nose */
  }
  g->dx = 0; g->dy = BOT_GY;
  if (m->dust > 0) bot_dust(g, m->dust);
  bot_pass_outline(g);
}
/* A frame of a trick on the grid: rolled, turned or his own 3/4 art. */
static inline void bot_trick_grid(bot_grid *g, const bot_pose *b, const bot_motion *m, const bot_outfit *dress) {
  const int way = bot_trick_facing(m);
  if (m->fx.rolled) bot_draw_rolled(g, b, m, dress);
  else if (way == BT_FRONT || way == BT_BACK) bot_draw_turned(g, b, m, dress, way);
  else if (way == BT_BACK_LEFT || way == BT_BACK_RIGHT) bot_draw_turned(g, b, m, dress, BT_BACK_LEFT);
  else bot_draw_grid(g, b, m, dress);
}

/* ---- the glowing point ------------------------------------------------------------------------------
 * A small round light: a soft halo, the accent, a near-white core. x, y = its middle (px), r = its radius (px). */
static inline uint16_t bt_mix565(uint16_t a, uint16_t b, unsigned k) {   /* k/255 of the way from a to b */
  unsigned ar = a >> 11, ag = a >> 5 & 63, ab = a & 31, br = b >> 11, bg = b >> 5 & 63, bb = b & 31;
  return (uint16_t)(((ar + (br - ar) * k / 255) << 11) | ((ag + (bg - ag) * k / 255) << 5) | (ab + (bb - ab) * k / 255));
}
static inline void bot_point_draw(uint16_t *p, float x, float y, float r, float t, uint16_t accent) {
  if (r < .5f) return;
  const float pulse = .5f + .5f * sinf(t * BOT_PI);   /* the app's glow: about a beat a second */
  const float halo = r * BOT_POINT_HALO / BOT_POINT_R * (.7f + .3f * pulse);
  ss_disc(p, x, y, r + halo, accent, 40, 1);
  ss_disc(p, x, y, r + halo * .5f, accent, 70, 1);
  ss_disc(p, x, y, r, accent, 255, 1);
  ss_disc(p, x - r * .12f, y - r * .12f, r * .62f, bt_mix565(accent, BOT_WHITE, 150), 255, 1);
  ss_disc(p, x - r * .18f, y - r * .18f, r * .32f, bt_mix565(accent, BOT_WHITE, 235), 255, 1);
}
