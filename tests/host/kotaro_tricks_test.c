/* Kotaro's tricks (bot_tricks.h, the quota app's 13) and their scheduler (helper_kotaro_tick):
 *  - drawing: every trick x every wear type (made-up rows of all five: none, tee, striped tee, hoodie,
 *    collar) x both layouts x every 0.1 s tick, mirrored too: nothing clipped at the grid edge, every pixel
 *    (the glowing point and its halo included) inside helper_bot_box, each trick begins and ends on his
 *    resting pose, no cloth on his head, ears, eyes, tail or paws, a hoodie shows its hood and a collar
 *    stays a band at his neck, stripes only on the striped tee, nothing worn when he wears nothing;
 *  - a frame depends only on its inputs: after any trick frame the resting pose draws the same cells;
 *  - scheduler: shuffled bags without repeats, the games only while Hermes works (the point shown, the
 *    swat loop between games, 2..4 s apart), his own tricks only when idle (5..12 s apart), nothing while
 *    touched / holding / swiping / listening, a trick dropped at once on a hold, listening, stopping, an
 *    error, a tap; a reply still celebrates and the point shrinks away;
 *  - the run pose (bot_pose.run, the page's bot switch) both ways, whatever the mood. */
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#define BOT_NO_LOCAL_OUTFITS 1
static const char *const test_star[3] = {".#.", "###", ".#."};
/* one made-up row of every wear type, each with its own palette and prints (any bot_outfits_local.h row) */
#define BOT_OUTFITS_LOCAL                                                                                              \
  {"t-none", BOT_WEAR_NONE, false, {{120, 120, 200}, {90, 90, 170}, {60, 60, 130}, {240, 240, 255}}, {{0}}},           \
      {"t-tee", BOT_WEAR_TEE, false, {{80, 170, 110}, {56, 140, 86}, {36, 104, 64}, {250, 250, 240}},                 \
       {{17, 26, BOT_INK_LIGHT, 3, test_star}}},                                                                       \
      {"t-stripe", BOT_WEAR_STRIPED_TEE, true, {{60, 110, 200}, {40, 80, 160}, {30, 60, 120}, {250, 250, 250}},       \
       {{17, 26, BOT_INK_EMBLEM, 3, test_star}}},                                                                      \
      {"t-hood", BOT_WEAR_HOODIE, false, {{214, 64, 52}, {178, 48, 40}, {130, 32, 30}, {252, 236, 232}},              \
       {{16, 24, BOT_INK_LIGHT, 3, bot_print_strings}, {12, 28, BOT_INK_EMBLEM, 4, bot_print_panel}}},                \
      {"t-collar", BOT_WEAR_COLLAR, false, {{150, 60, 200}, {120, 40, 170}, {90, 30, 130}, {255, 220, 90}},           \
       {{17, 25, BOT_INK_LIGHT, 3, bot_print_tag}}},
#include "home_render.h"

static uint16_t fr[SPARKLES_PIXELS];
static int fails;
#define CHECK(cond, ...)                                     \
  do {                                                       \
    if (!(cond)) {                                           \
      static int shown_;                                     \
      if (shown_++ < 3) { printf("FAIL: " __VA_ARGS__); }    \
      fails++;                                               \
    }                                                        \
  } while (0)
enum { BG = 0x0841, LOOK0 = BOT_LOOK_PLAIN + 1, WEARS = 5 };
static const char *names[BOT_RT_N] = {"", "bat", "keep-up", "chase", "circles", "pounce", "catch", "pee", "scratch", "yawn", "stretch", "tail", "roll-over", "nap"};
static bool cloth(uint8_t c) { return c >= BX_CLOTH && c <= BX_CLOTH2_SH; }
static bool body(uint8_t p) { return p == BP_TORSO || p == BP_SHIRT; }
static bool leg(uint8_t p) { return p == BP_LEGL || p == BP_LEGR; }

static bot_pose pose_of(int look, bool chat, bool mirror) {
  helper_view h;
  memset(&h, 0, sizeof h);
  h.chat = chat;
  bot_pose b;
  memset(&b, 0, sizeof b);
  helper_bot_place(&h, &b.cx, &b.cy, &b.u);
  b.look = look; b.mood = BOT_IDLE; b.t = 3.f; b.mood_t = 30.f; b.compact = chat; b.shadow = !chat;
  b.gaze = mirror ? 1.f : 0.f; b.accent = 0xEB83;
  return b;
}
static void set_trick(bot_pose *b, int rt, float s) {
  b->routine = rt; b->routine_s = s;
  b->mood = bot_trick_game(rt) ? BOT_WORK : BOT_IDLE;   /* the games play while Hermes works, the point shown */
  b->point = bot_trick_game(rt) ? 1.f : 0.f;
  b->t = 3.f + s;
}
/* the trick's cells exactly as bot_art_draw puts them on the grid */
static const bot_grid *grid_of(const bot_pose *b) {
  for (int i = 0; i < SPARKLES_PIXELS; i++) fr[i] = BG;
  bot_art_draw(fr, b);
  return bot_grid_get();
}
/* every drawn pixel inside the bot's touch box (only the band round it can hold any of him) */
static int outside(const bot_pose *b, int *ox, int *oy) {
  helper_view h;
  memset(&h, 0, sizeof h);
  h.chat = b->compact;
  helper_box bx = helper_bot_box(&h);
  int n = 0;
  for (int y = bx.y0 - 70 < 0 ? 0 : bx.y0 - 70; y < 448 && y < bx.y1 + 70; y++)
    for (int x = bx.x0 - 70 < 0 ? 0 : bx.x0 - 70; x < 368 && x < bx.x1 + 70; x++)
      if (fr[y * 368 + x] != BG && (x < bx.x0 || x >= bx.x1 || y < bx.y0 || y >= bx.y1)) { n++; *ox = x; *oy = y; }
  return n;
}
static int accent_px(void) {
  int n = 0;
  for (int i = 0; i < SPARKLES_PIXELS; i++) n += fr[i] == 0xEB83;
  return n;
}
static bool near_part(const bot_grid *g, int x, int y, int r, bool (*is)(uint8_t p, uint8_t c)) {
  for (int dy = -r; dy <= r; dy++)
    for (int dx = -r; dx <= r; dx++) {
      int X = x + dx, Y = y + dy;
      if (X >= 0 && Y >= 0 && X < BOT_GW && Y < BOT_GH && is(g->p[Y][X], g->c[Y][X])) return true;
    }
  return false;
}
static bool is_body(uint8_t p, uint8_t c) { (void)c; return body(p); }
static bool is_head(uint8_t p, uint8_t c) { (void)c; return p == BP_HEAD; }
static bool is_pad(uint8_t p, uint8_t c) { (void)p; return c == BX_PAD; }
/* the rules one frame keeps, whatever the trick and the view (m: its motion, NULL = a plain pose). The rolled
 * views use the part ids as layers (front legs BP_KICK, hind legs and the hood BP_HOOD / BP_KICK, as the app's
 * art does): there a paw is told by its pads. */
static void check_cells(const bot_grid *g, int look, const bot_motion *m, const char *what) {
  const bool rolled = m && m->fx.rolled, low = m && m->bow + m->lie >= .45f;   /* low: his head hides his neck */
  const bot_outfit *o = &bot_outfits[look];
  int wear = o->wear, n_cloth = 0, n_light = 0, hood = 0, far_collar = 0, prints = 0;
  for (int i = 0; i < 2; i++)
    for (int r = 0; o->print[i].bits && r < o->print[i].rows; r++)
      for (const char *c = o->print[i].bits[r]; *c; c++) prints += *c == '#';
  int edge = 0;
  for (int y = 0; y < BOT_GH; y++)
    for (int x = 0; x < BOT_GW; x++) {
      uint8_t p = g->p[y][x], c = g->c[y][x];
      if (p != BP_NONE && p < BP_FXN && (x < 1 || y < 1 || x > BOT_GW - 2 || y > BOT_GH - 2)) edge++;
      if (!cloth(c)) continue;
      n_cloth++;
      n_light += c == BX_CLOTH2 || c == BX_CLOTH2_SH;
      hood += rolled ? c == BX_CLOTH_DK : p == BP_HOOD;
      /* cloth never on his head, ears (his eyes are on the head) or tail */
      CHECK(p != BP_HEAD && p != BP_EARF && p != BP_EARN && p != BP_TAIL, "%s: cloth on part %d at %d,%d\n", what, p, x, y);
      if (rolled) CHECK(!near_part(g, x, y, 1, is_pad), "%s: cloth on a paw at %d,%d\n", what, x, y);
      else {   /* on his body, the hood, and the tops of his front legs (sleeves, right next to his body) */
        CHECK(body(p) || leg(p) || p == BP_HOOD, "%s: cloth on part %d at %d,%d\n", what, p, x, y);
        if (leg(p)) CHECK(near_part(g, x, y, 3, is_body), "%s: cloth on a paw at %d,%d\n", what, x, y);
      }
      if (wear == BOT_WEAR_COLLAR) far_collar += !near_part(g, x, y, 6, is_head);   /* a band at his neck, its tag */
    }
  CHECK(!g->clipped && !edge, "%s: cut off (%d clipped, %d cells at the grid edge)\n", what, g->clipped, edge);
  CHECK(wear != BOT_WEAR_NONE || !n_cloth, "%s: %d cells of cloth on a bare dog\n", what, n_cloth);
  CHECK(wear == BOT_WEAR_NONE || n_cloth >= (low && wear == BOT_WEAR_COLLAR ? 2 : 6), "%s: his %d wear is gone (%d cells)\n", what, wear, n_cloth);
  CHECK(wear == BOT_WEAR_STRIPED_TEE || wear == BOT_WEAR_HOODIE || n_light <= prints,
        "%s: %d light cloth cells (stripes?) on wear %d with %d print cells\n", what, n_light, wear, prints);
  CHECK(wear != BOT_WEAR_HOODIE || low || hood > 0, "%s: a hoodie without its hood\n", what);
  CHECK(wear != BOT_WEAR_COLLAR || (n_cloth <= 60 && !far_collar), "%s: the collar is not a band at his neck (%d cells, %d away)\n", what, n_cloth, far_collar);
}
static bool same_grid(const bot_grid *a, const bot_grid *b) { return !memcmp(a->c, b->c, sizeof a->c); }
/* cells that differ outside his head, ears and tail (and their outline and rim): the app's first and last frames of a
 * trick are his resting pose with a look on his face (eyes on the point, a smile) and the tail where it swung */
static int body_diff(const bot_grid *a, const bot_grid *b) {
  int n = 0;
  for (int y = 0; y < BOT_GH; y++)
    for (int x = 0; x < BOT_GW; x++) {
      if (a->c[y][x] == b->c[y][x]) continue;
      bool free_ = false;
      const int r = a->p[y][x] >= BP_LINE || b->p[y][x] >= BP_LINE ? 2 : 1;   /* an outline or rim reaches 2 cells */
      for (int dy = -r; dy <= r && !free_; dy++)
        for (int dx = -r; dx <= r && !free_; dx++) {
          int X = x + dx, Y = y + dy;
          if (X < 0 || Y < 0 || X >= BOT_GW || Y >= BOT_GH) continue;
          uint8_t p = a->p[Y][X], q = b->p[Y][X];
          free_ = p == BP_HEAD || p == BP_EARF || p == BP_EARN || p == BP_TAIL || q == BP_HEAD || q == BP_EARF || q == BP_EARN || q == BP_TAIL;
        }
      n += !free_;
    }
  return n;
}

/* 1. Every trick x wear x layout x tick (mirrored on odd ticks). */
static void tricks_drawn(void) {
  static bot_grid rest[2][WEARS], g0;
  long frames = 0, point_frames = 0;
  for (int chat = 0; chat < 2; chat++)
    for (int w = 0; w < WEARS; w++) {   /* his resting pose (the one every trick starts from) */
      bot_pose b = pose_of(LOOK0 + w, chat, false);
      bot_motion r;
      bot_motion_rest(&r);
      bot_draw_grid(bot_grid_get(), &b, &r, &bot_outfits[b.look]);
      rest[chat][w] = *bot_grid_get();
    }
  for (int rt = 1; rt < BOT_RT_N; rt++)
    for (int chat = 0; chat < 2; chat++)
      for (int w = 0; w < WEARS; w++) {
        const int ticks = bot_ri(bot_routine_len[rt] * 10);
        int look = LOOK0 + w;
        for (int k = 0; k <= ticks; k++) {
          bool mirror = k & 1;
          bot_pose b = pose_of(look, chat, mirror);
          set_trick(&b, rt, k < ticks ? k * .1f + .001f : bot_routine_len[rt] - .001f);
          char what[96];
          snprintf(what, sizeof what, "%s wear=%d chat=%d tick %d%s", names[rt], bot_outfits[look].wear, chat, k, mirror ? " mirrored" : "");
          const bot_grid *g = grid_of(&b);
          bot_motion m = bot_animate(&b);
          int ox = 0, oy = 0, out = outside(&b, &ox, &oy);
          CHECK(!out, "%s: %d px outside the box, e.g. %d,%d\n", what, out, ox, oy);
          check_cells(g, look, &m, what);
          if (b.point > 0 && !(m.fx.ball && m.fx.behind)) {   /* (behind him it may be hidden) */
            CHECK(accent_px() > (chat ? 8 : 30), "%s: no glowing point\n", what);
            point_frames++;
          }
          /* begins and ends on his resting pose: nothing left on (a hydrant, a raised leg, a puddle, a roll,
           * a step aside), every cell of his body and legs his resting ones */
          if ((k == 0 || k == ticks) && !mirror) {
            g0 = *g;
            if (m.hx != 0 || m.hy != 0) {   /* a game starts with his eyes on the point: his resting pose, looking */
              bot_motion r;
              bot_motion_rest(&r);
              r.hx = m.hx; r.hy = m.hy;
              bot_draw_grid(bot_grid_get(), &b, &r, &bot_outfits[look]);
              rest[chat][w] = *bot_grid_get();
            }
            bool props = !m.fx.hydrant && m.fx.leg == 0 && m.fx.stand == 0 && m.fx.puddle == 0 && m.fx.pee == 0 && m.fx.scratch == 0 &&
                         !m.fx.rolled && !m.fx.dx && bot_ri(m.jump) == 0 && cosf(m.turn) > .999f && m.bow == 0 && m.lie == 0 && m.paw_l == 0 && m.paw_r == 0;
            int d = body_diff(&g0, &rest[chat][w]);
            CHECK(props && !d, "%s: does not %s on his resting pose (%d cells of his body differ)\n", what, k ? "end" : "begin", d);
            if (rt == BOT_RT_NAP || rt == BOT_RT_SCRATCH) CHECK(same_grid(&g0, &rest[chat][w]), "%s: not exactly his resting cells\n", what);
            if (m.hx != 0 || m.hy != 0) {
              bot_motion r;
              bot_motion_rest(&r);
              bot_draw_grid(bot_grid_get(), &b, &r, &bot_outfits[look]);
              rest[chat][w] = *bot_grid_get();
            }
          }
          frames++;
        }
      }
  printf("tricks drawn: %ld frames (13 tricks x 5 wear types x 2 layouts x every tick, half mirrored), the point in %ld\n", frames, point_frames);
}
/* 2. A frame depends only on its inputs: no hydrant, raised leg or point is left over for the next pose. */
static void no_leftovers(void) {
  static bot_grid before;
  bot_pose home = pose_of(BOT_LOOK_PLAIN, false, false);
  home.t = .6f; home.mood_t = .6f;
  before = *grid_of(&home);
  for (int rt = 1; rt < BOT_RT_N; rt++)
    for (int k = 0; k < bot_ri(bot_routine_len[rt] * 10); k += 3) {
      bot_pose b = pose_of(LOOK0 + rt % WEARS, rt & 1, k & 1);
      set_trick(&b, rt, k * .1f + .001f);
      grid_of(&b);
      CHECK(same_grid(grid_of(&home), &before), "%s tick %d: the next pose drawn differs\n", names[rt], k);
    }
  puts("no leftovers: the resting pose after any trick frame draws the same cells");
}

/* ---- the scheduler ---------------------------------------------------------------------------------- */
static void bag_rounds(unsigned first, unsigned n, const char *what) {
  helper_kotaro k;
  memset(&k, 0, sizeof k);
  unsigned seq[120];
  for (int i = 0; i < 120; i++) {
    unsigned p = helper_kotaro_pick(&k, first, n, helper_kotaro_hash((uint32_t)i * 7919u + 3));
    assert(p >= first && p < first + n);
    k.last = (unsigned char)p; k.bag |= (unsigned short)(1u << p);
    seq[i] = p;
  }
  int repeats = 0, bad_rounds = 0;
  for (int i = 1; i < 120; i++) repeats += seq[i] == seq[i - 1];
  for (int r = 0; r + n <= 120; r += n) {
    unsigned seen = 0;
    for (unsigned i = 0; i < n; i++) seen |= 1u << seq[r + i];
    bad_rounds += seen != ((1u << n) - 1) << first;
  }
  CHECK(!repeats && !bad_rounds, "%s bag: %d repeats, %d rounds not every one once\n", what, repeats, bad_rounds);
}
typedef struct { helper_view h; int64_t now; } sim;
static void sim_init(sim *s, helper_state st) {
  memset(s, 0, sizeof *s);
  s->h.state = st;
  s->h.mood_state = st;
  if (st == HV_RUNNING || st == HV_TRANSCRIBING) strcpy(s->h.id, "0123456789abcdef0123456789abcdef");
  s->now = 1000000;
}
static void step(sim *s, float seconds) { s->now += (int64_t)(seconds * 1e6f); helper_tick(&s->h, s->now); }
/* run `seconds` at 50 Hz; count tricks started, of each kind, the gaps between them */
typedef struct { int started, games, own; float min_gap, max_gap; bool loop_between, point_ok; } run_stats;
static run_stats run_for(sim *s, float seconds) {
  run_stats r = {0, 0, 0, 1e9f, 0, true, true};
  int last = s->h.kot.routine;
  float since_end = -1;
  for (float t = 0; t < seconds; t += .02f) {
    step(s, .02f);
    int now_rt = s->h.kot.routine;
    if (now_rt && now_rt != last) {
      r.started++; r.games += bot_trick_game(now_rt); r.own += bot_trick_own(now_rt);
      if (since_end >= 0) { r.min_gap = fminf(r.min_gap, since_end); r.max_gap = fmaxf(r.max_gap, since_end); }
    }
    if (!now_rt && last) since_end = 0;
    else if (!now_rt && since_end >= 0) since_end += .02f;
    if (!now_rt && helper_kotaro_working(&s->h) && t > .5f) {   /* between games: the swat loop, the point waiting */
      bot_pose b = helper_bot_pose(&s->h, BOT_LOOK_HELPER);
      bot_motion m = bot_animate(&b);
      r.loop_between &= b.mood == BOT_WORK && !m.fx.whole;
      r.point_ok &= b.point >= 1.f;
    }
    last = now_rt;
  }
  return r;
}
static void scheduler(void) {
  bag_rounds(BOT_RT_BAT, BOT_GAMES, "games");
  bag_rounds(BOT_RT_PEE, BOT_OWN, "own");
  /* Hermes works: only games, 2..4 s apart, the swat loop and the point between them */
  sim s;
  sim_init(&s, HV_RUNNING);
  step(&s, .02f);
  run_stats r = run_for(&s, 120);
  CHECK(r.started >= 12 && r.games == r.started, "working: %d tricks, %d games\n", r.started, r.games);
  CHECK(r.min_gap >= BOT_GAME_GAP_MIN - .05f && r.max_gap <= BOT_GAME_GAP_MAX + .05f, "working: gaps %.2f..%.2f s\n", r.min_gap, r.max_gap);
  CHECK(r.loop_between && r.point_ok, "working: between games no swat loop (%d) or no point (%d)\n", r.loop_between, r.point_ok);
  printf("working 120 s: %d games, gaps %.1f..%.1f s, swat loop and the point between them\n", r.started, r.min_gap, r.max_gap);
  /* transcribing with an id is working too; without one it is not */
  sim_init(&s, HV_TRANSCRIBING);
  step(&s, .02f);
  r = run_for(&s, 30);
  CHECK(r.games >= 3 && r.games == r.started, "transcribing a command: %d games of %d\n", r.games, r.started);
  sim_init(&s, HV_TRANSCRIBING);
  s.h.id[0] = 0;
  step(&s, .02f);
  r = run_for(&s, 30);
  CHECK(!r.started && s.h.kot.point == 0, "transcribing (no command yet): %d tricks, point %.2f\n", r.started, s.h.kot.point);
  /* idle: only his own, 5..12 s apart */
  sim_init(&s, HV_IDLE);
  step(&s, .02f);
  r = run_for(&s, 100);
  CHECK(r.started >= 6 && r.own == r.started, "idle: %d tricks, %d his own\n", r.started, r.own);
  CHECK(r.min_gap >= BOT_ROUTINE_GAP_MIN - .05f && r.max_gap <= BOT_ROUTINE_GAP_MAX + .05f, "idle: gaps %.2f..%.2f s\n", r.min_gap, r.max_gap);
  CHECK(s.h.kot.point == 0, "idle: the point is shown\n");
  printf("idle 100 s: %d of his own tricks, gaps %.1f..%.1f s\n", r.started, r.min_gap, r.max_gap);
  /* nothing while touched / holding / swiping / armed, idle or working; nothing while listening */
  for (int w = 0; w < 2; w++)
    for (int f = 0; f < 5; f++) {
      sim_init(&s, w ? HV_RUNNING : HV_IDLE);
      if (f == 0) s.h.touching = true;
      if (f == 1) s.h.holding = true;
      if (f == 2) s.h.swiping = true;
      if (f == 3) { s.h.armed = true; s.h.touching = true; }
      if (f == 4) { s.h.state = s.h.mood_state = HV_LISTENING; s.h.holding = true; }
      step(&s, .02f);
      r = run_for(&s, f == 4 ? 12 : 40);   /* (listening stops by itself after 15 s) */
      CHECK(!r.started, "%s, finger %d: %d tricks started\n", w ? "working" : "idle", f, r.started);
    }
  /* a trick is dropped at once: a hold, listening, stopping, an error, a tap, a swipe */
  for (int f = 0; f < 7; f++) {
    sim_init(&s, f < 5 ? HV_RUNNING : HV_IDLE);
    step(&s, .02f);
    for (int i = 0; i < 4000 && !s.h.kot.routine; i++) step(&s, .02f);
    assert(s.h.kot.routine);
    if (f == 0) s.h.holding = true;
    if (f == 1) s.h.state = HV_LISTENING;
    if (f == 2) s.h.state = HV_STOPPING;
    if (f == 3) s.h.state = HV_ERROR;
    if (f == 4) helper_kotaro_tap(&s.h);
    if (f == 5) s.h.swiping = true;
    if (f == 6) helper_kotaro_tap(&s.h);
    step(&s, .01f);
    CHECK(!s.h.kot.routine, "drop %d: the trick goes on (%d at %.2f s)\n", f, s.h.kot.routine, s.h.kot.routine_s);
  }
  /* a reply: he celebrates, the game ends, the point shrinks away within BOT_POINT_IN_S */
  sim_init(&s, HV_RUNNING);
  step(&s, .02f);
  for (int i = 0; i < 4000 && !s.h.kot.routine; i++) step(&s, .02f);
  s.h.state = HV_DONE;
  step(&s, .02f);
  CHECK(!s.h.kot.routine && s.h.kot.cheer_s > 0, "reply: trick %d, cheer %.2f\n", s.h.kot.routine, s.h.kot.cheer_s);
  float p0 = s.h.kot.point;
  for (int i = 0; i < 20; i++) step(&s, .02f);
  CHECK(p0 > 0 && s.h.kot.point == 0, "reply: the point %.2f -> %.2f\n", p0, s.h.kot.point);
  /* the point pops up when the work begins */
  sim_init(&s, HV_IDLE);
  step(&s, .02f);
  s.h.state = HV_RUNNING; strcpy(s.h.id, "0123456789abcdef0123456789abcdef");
  step(&s, .1f);
  float half = s.h.kot.point;
  for (int i = 0; i < 12; i++) step(&s, .02f);
  CHECK(half > 0 && half < 1 && s.h.kot.point == 1, "work begins: the point %.2f then %.2f\n", half, s.h.kot.point);
  puts("scheduler: bags, games only while working, his own only idle, nothing while touched, dropped at once, cheer, the point");
}
/* 3. The run pose: four steps, facing the way he runs (right = the mirror image, through turn frames), whatever the mood. */
static void run_pose(void) {
  static bot_grid left, right;
  static const bot_mood moods[] = {BOT_IDLE, BOT_LISTEN, BOT_THINK, BOT_WORK, BOT_HAPPY, BOT_SAD, BOT_SLEEP};
  for (int chat = 0; chat < 2; chat++)
    for (int k = 0; k < 8; k++)
      for (int w = 0; w < WEARS; w++) {
        bot_pose b = pose_of(LOOK0 + w, chat, false);
        b.run = true; b.run_s = k * .2f + .01f; b.face = 0;
        bot_motion ml = bot_animate(&b);
        left = *grid_of(&b);
        int ox, oy;
        CHECK(!outside(&b, &ox, &oy), "run left chat=%d k=%d: outside the box at %d,%d\n", chat, k, ox, oy);
        check_cells(&left, b.look, NULL, "run left");
        b.face = BOT_PI;
        bot_motion mr = bot_animate(&b);
        right = *grid_of(&b);
        CHECK(!outside(&b, &ox, &oy), "run right chat=%d k=%d: outside the box at %d,%d\n", chat, k, ox, oy);
        CHECK(same_grid(&left, &right) && bot_mirrored(&ml) != bot_mirrored(&mr), "run k=%d: right is not the mirror of left\n", k);
        CHECK(!bot_mirrored(&ml), "run left k=%d: drawn mirrored (his art faces left)\n", k);
        for (unsigned i = 0; i < sizeof moods / sizeof moods[0]; i++) {
          bot_pose q = b;
          q.mood = moods[i]; q.point = 1; q.routine = BOT_RT_BAT; q.routine_s = 1.f;
          CHECK(same_grid(grid_of(&q), &right), "run k=%d mood %d: not the running loop\n", k, moods[i]);
          CHECK(!accent_px(), "run: the point is drawn while he runs\n");
        }
      }
  puts("run pose: both ways, mirrored, in the box, whatever the mood");
}
int main(void) {
  tricks_drawn();
  no_leftovers();
  scheduler();
  run_pose();
  if (fails) { printf("kotaro_tricks: %d failures\n", fails); return 1; }
  puts("kotaro_tricks: PASS");
  return 0;
}
