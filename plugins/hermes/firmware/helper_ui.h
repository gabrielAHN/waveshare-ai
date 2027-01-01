#pragma once
/* Voice page state machine (hold-to-talk -> the selected Hermes bot/profile; swipe left/right
 * between bots). Pure C, host-tested in tests/host/helper_ui_test.c and tests/host/bots_ui_test.c. The 100 Hz touch poller drives it under the owner's snapshot mutex;
 * the helper_voice worker consumes the want_* requests and feeds results back through
 * helper_apply()/helper_fail(). No audio, network or storage here. */
#include <stdbool.h>
#include <stdint.h>
#include <string.h>
#include "ask_move.h"     /* how the chat leaves and the next one comes */
#include "orbs.h"
#include "voice_wire.h"
#include "ask_controls.h"  /* the round mic, the choice grid (ask_prefs.h: the choice and its commands) */

typedef enum { HV_IDLE, HV_LISTENING, HV_TRANSCRIBING, HV_RUNNING, HV_STOPPING, HV_DONE, HV_ERROR, HV_INTERRUPTED } helper_state;

/* The bot graphic is a hold-to-talk control (so is the round mic below it, ask_controls.h): each bot is a
 * small character drawn by bot_art.h, big and centred on an empty chat, compact beside the status card in
 * the chat layout. Geometry in
 * units of the big drawing (1 unit = 1 px at scale 1), around the body centre:
 *   body BOT_BODY_W x BOT_BODY_H; ears, stop badge and the working orbit stay within +-BOT_HALF_W;
 *   his ears reach BOT_TOP above; his paws and their pale edge BOT_BOTTOM below (BOT_BOTTOM_COMPACT in the
 *   chat layout). */
#define BOT_BODY_W 124
#define BOT_BODY_H 108
#define BOT_BODY_R 42
#define BOT_HALF_W 82
#define BOT_TOP 108               /* big: room above his head for a jump (celebrate, tap bounce) */
#define BOT_TOP_COMPACT 94        /* chat layout: the status row sits right above */
#define BOT_BOTTOM 68
#define BOT_BOTTOM_COMPACT 62
#define HELPER_BOT_X 184
#define HELPER_BOT_Y 208          /* welcome layout: body centre */
#define HELPER_BOT_SCALE 1.1f
#define HELPER_BOT_TEXT_Y 306     /* welcome layout: status / hint / why-disabled text under the bot */
#define HELPER_BOT_SLOP 8         /* fingertip margin around the graphic's box */
#define HELPER_GLOW_R 86.f        /* listening: how far the light round him reaches while you are quiet (orbs.h), ... */
#define HELPER_GLOW_UP 8.f        /* ... and how far above his body centre its middle is */
#define HELPER_TRANSCRIPT_Y 86
#define HELPER_TRANSCRIPT_LINES 3
#define HELPER_REPLY_Y 330
#define HELPER_REPLY_LINES 5
#define HELPER_COLS 36
/* Chat layout (after the first command), top to bottom: bubbles, then the info zone (compact bot on the
 * left, the caption / live steps card on the right), then the control row (ask_controls.h). */
#define HELPER_CHAT_Y 346                      /* the control row's top */
#define HELPER_CHAT_BOT_X 62                   /* compact bot: body centre */
#define HELPER_CHAT_BOT_Y 307
#define HELPER_CHAT_SCALE 0.62f                /* 2 px sprite cells (the grid is 45 x 48 cells) */
#define HELPER_STATUS_Y 256                    /* chat layout: top of the info zone (the card) */
#define HELPER_CARD_X 120
#define HELPER_CARD_W 232
#define HELPER_CARD_H 80
#define HELPER_BUBBLE_TOP 20
#define HELPER_BUBBLE_BOTTOM 246
#define HELPER_LINE 18
#define HELPER_USER_COLS 30
#define HELPER_BOT_COLS 34
#define HELPER_WRAP_MAX 64
#define HELPER_REVEAL_CPS 70.f
#define HELPER_MIN_US (400LL * 1000)
/* Gesture disambiguation on the Ask page: a press on the bot that stays within HELPER_ARM_SLOP px
 * starts recording after HELPER_ARM_US. A drag never records; its first px settle what it is:
 *  - sideways: another bot (let go past HELPER_SWIPE_PX), the last one followed by the first. With only
 *    one bot on the page it just gives a little (rubber band);
 *  - down, from the top of the page or on one with nothing to scroll: a new chat (let go past
 *    HELPER_DOWN_PX);
 *  - up or down in a longer chat: reading back. What the page does then: ask_move.h. */
#define HELPER_ARM_US (400LL * 1000)
#define HELPER_ARM_SLOP 12
#define HELPER_SWIPE_PX 40
#define HELPER_NUDGE_PX 44
#define HELPER_DOWN_PX 110
#define HELPER_SINK_Y (ASK_ROW_CY - ASK_GLOW_R)   /* a chat that comes down is gone here, just above the mic, ... */
#define HELPER_SINK_H 56                          /* ... and fades over this much */
#define HELPER_BOTS 3
/* Bot pill + page dots at the top of the page; chat bubbles never paint above HELPER_CHAT_CLIP. */
#define HELPER_PILL_Y 10
#define HELPER_PILL_H 28
#define HELPER_DOTS_Y 46
#define HELPER_CHAT_CLIP 60
#define HELPER_MAX_US (15LL * 1000 * 1000)
/* Conversation: earlier turns of the current Hermes session stay on screen (scroll with a vertical drag in
 * the chat); after a new chat the next hold sends session.new. The log keeps the newest turns that fit. */
#define HELPER_LOG_MAX 4096
#define HELPER_SCROLL_SLOP 14
/* A drag that starts in the top band (the bot's name and the dots) always pulls down a new chat. */
#define HELPER_TOP_BAND 72
enum { HELPER_CMD_PRESS = 1, HELPER_CMD_RELEASE = 2, HELPER_CMD_STOP = 3 };
enum { HELPER_SWIPE_NEXT = 1, HELPER_SWIPE_PREV = 2 };

/* Kotaro's life on the Ask page (bot_art.h draws him; helper_tick advances this from real elapsed
 * time). All zero = sitting at rest (the Home tile's Kotaro has none of it):
 *  - mood easing: the page inputs his mood comes from (state, block, command id) and the ones before
 *    the last change, so the drawing eases from the old mood's pose into the new one (BOT_BLEND_S);
 *  - his tricks (the quota app's, bot_tricks.h): his own (pee, scratch, yawn, stretch, tail, roll-over)
 *    one every BOT_ROUTINE_GAP_MIN..MAX s of calm (idle, or a while after a reply); while Hermes works on
 *    the command he swats at it (the glowing point at his paws) and plays a game with it every
 *    BOT_GAME_GAP_MIN..MAX s (bat, keep-up, chase, circles, pounce, catch). Each from a shuffled bag (all
 *    once before any again, never twice in a row) picked by a PRNG seeded from the clock; none starts
 *    while you touch the page, and one that may no longer go on (a touch, listening, stopping, an error,
 *    a reply) ends at once;
 *  - nap: BOT_NAP_S with no touch and no activity on the page and he lies down; any touch or activity
 *    wakes him (a stretch, BOT_WAKE_S);
 *  - reactions: a tap on him (BOT_TAP_S: ears perk, a bounce, a heart), the hold arming (lean 0..1:
 *    he leans in), a command sent (BOT_NOD_S: a nod), a reply arriving (BOT_CHEER_S: jump + spin).
 * Event clocks count seconds since the event, 0 = none. */
#define BOT_BLEND_S .3f
#define BOT_NAP_S 120.f
#define BOT_LIE_S 2.f
#define BOT_WAKE_S 1.6f
#define BOT_TAP_S .8f
#define BOT_NOD_S .5f
#define BOT_CHEER_S 1.6f
#define BOT_CALM_S 5.f            /* after a reply: the happy wag, then his own tricks again */
#define BOT_ROUTINE_GAP_MIN 5.f   /* idle: one of his own tricks every 5 to 12 s */
#define BOT_ROUTINE_GAP_MAX 12.f
#define BOT_GAME_GAP_MIN 2.f      /* Hermes working: the next game 2 to 4 s after the last */
#define BOT_GAME_GAP_MAX 4.f
#define BOT_ROUTINE_SETTLE_S 1.5f /* a new mood settles this long before a trick */
#define BOT_POINT_IN_S .3f        /* the point pops up when the work begins, shrinks away when it ends */
/* His tricks (bot_tricks.h draws them): six games with the point while Hermes works, six of his own while
 * nothing runs, and the nap (started by the nap after BOT_NAP_S, never picked). Their lengths in seconds. */
enum { BOT_RT_NONE, BOT_RT_BAT, BOT_RT_KEEP_UP, BOT_RT_CHASE, BOT_RT_CIRCLES, BOT_RT_POUNCE, BOT_RT_CATCH, BOT_RT_PEE,
       BOT_RT_SCRATCH, BOT_RT_YAWN, BOT_RT_STRETCH, BOT_RT_TAIL, BOT_RT_ROLL_OVER, BOT_RT_NAP, BOT_RT_N };
#define BOT_GAMES 6
#define BOT_OWN 6
static inline bool bot_trick_game(int rt) { return rt >= BOT_RT_BAT && rt <= BOT_RT_CATCH; }
static inline bool bot_trick_own(int rt) { return rt >= BOT_RT_PEE && rt <= BOT_RT_ROLL_OVER; }
static const float bot_routine_len[BOT_RT_N] = {0, 4.2f, 4.6f, 5.7f, 6.f, 4.3f, 4.2f, 6.6f, 3.8f, 2.f, 2.4f, 2.4f, 4.5f, BOT_LIE_S + 13.7f};
typedef struct {
  unsigned char key_state, key_block, from_state, from_block;
  bool key_id, from_id;
  float switch_s, from_t;          /* seconds since the mood inputs changed; the old mood's clock then */
  unsigned char routine, last;     /* the running trick (BOT_RT_*), the last one */
  unsigned short bag;              /* tricks played this round (a bit each): every one once before any comes again */
  float routine_s, calm_s, gap_s;  /* its clock; calm (or working) seconds so far; how many before the next one */
  float point;                     /* the glowing point (the command while Hermes works on it): 0 none .. 1 shown */
  float idle_s, wake_s, wake_from; /* no touch / activity; waking from a nap that was wake_from deep */
  float tap_s, lean, nod_s, cheer_s;
  float breath_s;                  /* seconds of stillness (his breathing restarts from rest after any move) */
} helper_kotaro;
/* His breath, breath_s seconds after he last held still: in (body up a cell) or out. */
static inline bool helper_breath_up(float breath_s) { return breath_s > 0 && sinf(breath_s * 1.85f - .9f) > .35f; }
/* How far he is lying down after idle_s seconds of quiet (0 sitting .. 1 asleep). */
static inline float helper_nap_depth(float idle_s) {
  float v = (idle_s - BOT_NAP_S) / BOT_LIE_S;
  v = v < 0 ? 0 : (v > 1 ? 1 : v);
  return v * v * (3 - 2 * v);
}

/* What each bot keeps while another one is shown (RAM only): the last exchange + its outcome. */
/* Earlier turns: records of role byte ('U' you, 'B' bot, 'E' error) + text + NUL, oldest first. */
typedef struct { uint16_t used; char data[HELPER_LOG_MAX]; } helper_log;

typedef struct {
  helper_state state;     /* HV_IDLE / HV_DONE / HV_ERROR / HV_INTERRUPTED */
  bool chat, cont;
  char transcript[VOICE_TRANSCRIPT_MAX + 1];
  char reply[VOICE_TEXT_MAX + 1];
  char note[48];
  helper_log log;
} helper_memo;

typedef struct {
  helper_state state;
  bool holding, want_record, want_send, want_cancel, want_stop, net_busy;
  bool chat;              /* a command was sent: chat layout (sticky until a cancelled empty hold) */
  float user_in, bot_in;  /* 0..1 entrance progress of the user / reply bubbles */
  float reveal;           /* reply characters revealed so far (typewriter) */
  int64_t press_us, stamp_us;
  unsigned level_milli;
  char id[33];
  char transcript[VOICE_TRANSCRIPT_MAX + 1];
  char reply[VOICE_TEXT_MAX + 1];
  char note[48];
  float note_s;           /* > 0: the note goes away by itself in this many seconds */
  float room, loud;       /* this hold's quietest and loudest readings (helper_voice) */
  orbs_motion orbs;
  /* Bots: selected index, how many exist, why the selected bot's mic is disabled (bots_reason,
   * refreshed by the page owner; 0 = enabled), per-bot memory, and bot_save = persist selection. */
  int bot, nbots;
  unsigned char shown;   /* bit i = bot i shows on this page (Settings > Bots, bots_shown.h); 0 = every bot */
  unsigned char block;
  bool bot_save;
  helper_memo memo[HELPER_BOTS];
  /* Conversation: cont = the next command continues this bot's Hermes session (false = "new": at
   * boot and after a pull down); log = earlier turns; scroll = px scrolled back from the newest message;
   * scroll_max = how far this chat scrolls, as last painted (helper_measured); -1 = not painted yet. */
  bool cont, scrolling;
  helper_log log;
  int scroll, scroll0, scroll_max;
  /* Gesture: armed = finger on the mic, not yet recording; on_stop = a tap on Stop, which acts when it is let go;
   * swiping = dragged sideways (another bot), pulling = dragged down (a new chat). move = where the chat is on its way, to = the bot that comes. */
  bool touching, armed, on_stop, swiping, pulling;
  int tx0, ty0, tdx, tdy;
  int64_t t0;
  ask_move move;
  int to;
  /* Bot mood clock: seconds the page has shown the current state (bot_art.h: a happy face right after
   * a reply, sad X eyes right after an error, then calmer faces). */
  helper_state mood_state;
  float mood_t;
  helper_kotaro kot;  /* Kotaro's routines, nap and reactions (bot_art.h) */
  /* Ask tools (ask_prefs.h / ask_controls.h): each bot's Thinking / Model choice (made in Settings > the bot's
   * page; saved on the board: pref_save asks the NVS worker) and what its CURRENT Hermes chat has been told;
   * Hermes' live steps; the bridge's model list for every bot and how it is polled (the Ask page and the bots'
   * Settings pages poll it). */
  ask_pref pref[HELPER_BOTS];
  ask_sess sess[HELPER_BOTS];
  ask_steps steps;
  ask_models models;
  ask_models_poll mpoll;
  bool pref_save;
} helper_view;

/* Where the bot graphic sits: body centre + drawing scale (big centred, or compact in the chat). */
static inline void helper_bot_place(const helper_view *h, float *cx, float *cy, float *scale) {
  *cx = (float)(h->chat ? HELPER_CHAT_BOT_X : HELPER_BOT_X);
  *cy = (float)(h->chat ? HELPER_CHAT_BOT_Y : HELPER_BOT_Y);
  *scale = h->chat ? HELPER_CHAT_SCALE : HELPER_BOT_SCALE;
}
/* The graphic's drawn box (every bot pixel in every state lies inside it; tests/host/bot_graphic_test.c). */
typedef struct { int x0, y0, x1, y1; } helper_box;
static inline helper_box helper_bot_box(const helper_view *h) {
  float cx, cy, u;
  helper_bot_place(h, &cx, &cy, &u);
  float bottom = h->chat ? BOT_BOTTOM_COMPACT : BOT_BOTTOM, top = h->chat ? BOT_TOP_COMPACT : BOT_TOP;
  helper_box b = {(int)floorf(cx - BOT_HALF_W * u), (int)floorf(cy - top * u), (int)ceilf(cx + BOT_HALF_W * u),
                  (int)ceilf(cy + bottom * u)};
  return b;
}
/* Press-and-hold target = the graphic's box plus a small fingertip margin. */
static inline bool helper_bot_hit(const helper_view *h, int x, int y) {
  helper_box b = helper_bot_box(h);
  return x >= b.x0 - HELPER_BOT_SLOP && x < b.x1 + HELPER_BOT_SLOP && y >= b.y0 - HELPER_BOT_SLOP && y < b.y1 + HELPER_BOT_SLOP &&
         y < ASK_SIDE_Y;  /* the control row below is never the bot */
}
/* A hold starts on the bot or on the round mic; the same two are Stop while a command can be stopped. */
static inline bool helper_hold_hit(const helper_view *h, int x, int y) { return helper_bot_hit(h, x, y) || ask_hit_mic(x, y); }
static inline bool helper_can_record(const helper_view *h) {
  return h->state == HV_IDLE || h->state == HV_DONE || h->state == HV_ERROR || h->state == HV_INTERRUPTED;
}
static inline bool helper_stop_visible(const helper_view *h) {
  return h->state == HV_RUNNING || (h->state == HV_TRANSCRIBING && h->id[0]);
}
/* While a command can be stopped, a tap on the (working) bot or on the mic (a stop square then) is Stop. */
static inline bool helper_stop_hit(const helper_view *h, int x, int y) { return helper_stop_visible(h) && helper_hold_hit(h, x, y); }
/* The bot takes a hold only when idle and nothing blocks the mic (loading counts as blocked). */
static inline bool helper_can_press_mic(const helper_view *h) { return helper_can_record(h) && !h->block; }
static inline void helper_note(helper_view *h, const char *text) {
  size_t n = strlen(text);
  if (n >= sizeof h->note) n = sizeof h->note - 1;
  memcpy(h->note, text, n);
  h->note[n] = 0;
  h->note_s = 0;
}
/* A word that goes away by itself. */
#define HELPER_HINT_S 2.6f
static inline void helper_hint(helper_view *h, const char *text) { helper_note(h, text); h->note_s = HELPER_HINT_S; }
/* The voice while he listens (0..1, already smooth); the light, the mic and Kotaro all follow this one. */
static inline float helper_level(const helper_view *h) {
  float v = h->state == HV_LISTENING ? h->orbs.level : 0;
  return v < 0 ? 0 : (v > 1 ? 1 : v);
}
/* Kotaro's reactions (helper_kotaro): a quick tap on him (not when it woke him), a command sent. */
static inline void helper_kotaro_tap(helper_view *h) {
  if (!h->kot.wake_s && helper_nap_depth(h->kot.idle_s) == 0) h->kot.tap_s = 1e-4f;
}
static inline void helper_kotaro_nod(helper_view *h) { h->kot.nod_s = 1e-4f; }

static inline void helper_log_push(helper_log *l, char role, const char *text) {
  size_t n = strlen(text);  /* callers pass NUL-terminated fields (<= VOICE_TEXT_MAX) */
  if (n > HELPER_LOG_MAX - 3) n = HELPER_LOG_MAX - 3;
  if (!n) return;
  size_t need = n + 2;
  while (l->used && l->used + need > HELPER_LOG_MAX) {  /* drop the oldest records */
    size_t first = strnlen(l->data, l->used) + 1;
    if (first > l->used) first = l->used;
    memmove(l->data, l->data + first, l->used - first);
    l->used = (uint16_t)(l->used - first);
  }
  l->data[l->used] = role;
  memcpy(l->data + l->used + 1, text, n);
  l->data[l->used + 1 + n] = 0;
  l->used = (uint16_t)(l->used + need);
}
/* Move the finished exchange on screen into the log (before a new turn replaces it). */
static inline void helper_archive(helper_view *h) {
  if (h->transcript[0]) helper_log_push(&h->log, 'U', h->transcript);
  if (h->reply[0]) helper_log_push(&h->log, 'B', h->reply);
  else if (h->state == HV_ERROR && h->transcript[0]) helper_log_push(&h->log, 'E', h->note[0] ? h->note : "Something went wrong");
}
static inline bool helper_has_history(const helper_view *h) { return h->log.used > 0; }

static inline void helper_press(helper_view *h, int64_t now) {
  if (!helper_can_record(h) || h->block) return;  /* no quota / sign-in / unavailable provider: mic disabled */
  helper_archive(h);  /* the last answer stays on screen as history; this turn continues the chat */
  h->scroll = 0;
  h->scrolling = false;
  h->state = HV_LISTENING;
  h->holding = true;
  h->press_us = now;
  h->want_record = true;
  h->want_send = h->want_cancel = h->want_stop = false;
  h->level_milli = 0;
  h->room = h->loud = h->note_s = 0;
  h->id[0] = h->transcript[0] = h->reply[0] = h->note[0] = 0;
  h->user_in = h->bot_in = h->reveal = 0;
  ask_steps_clear(&h->steps);
}

static inline void helper_begin_send(helper_view *h) {
  h->holding = false;
  h->level_milli = 0;
  h->state = HV_TRANSCRIBING;
  h->want_send = true;
  h->chat = true;
  helper_kotaro_nod(h);
}

static inline void helper_release(helper_view *h, int64_t now) {
  if (h->state != HV_LISTENING) { h->holding = false; return; }
  h->holding = false;
  h->level_milli = 0;
  if (now - h->press_us < HELPER_MIN_US) {
    h->state = HV_IDLE;
    h->want_cancel = true;
    h->chat = helper_has_history(h); /* nothing new to show: big mic only when the chat is empty */
    helper_note(h, "");
    return;
  }
  helper_begin_send(h);
}

static inline void helper_stop(helper_view *h) {
  if (!helper_stop_visible(h)) return;
  h->state = HV_STOPPING;
  h->want_stop = true;
}

/* The finger is gone, or this touch is not the page's any more: what it dragged goes back. */
static inline void helper_let_go(helper_view *h) {
  h->touching = h->armed = h->on_stop = h->swiping = h->pulling = h->scrolling = false;
  if (h->move.phase == ASK_DRAG) ask_move_back(&h->move);
}
static inline void helper_settle(helper_view *h);
static inline void helper_leave(helper_view *h) {
  helper_settle(h);
  helper_let_go(h);
  h->move = (ask_move){0};
  if (h->state == HV_LISTENING) {
    h->state = HV_IDLE;
    h->want_cancel = true;
    h->level_milli = 0;
  }
  h->holding = false;
}

static inline int helper_nbots(const helper_view *h) { return h->nbots >= 1 && h->nbots <= HELPER_BOTS ? h->nbots : HELPER_BOTS; }
static inline bool helper_bot_shown(const helper_view *h, int i) { return i >= 0 && i < helper_nbots(h) && (!h->shown || (h->shown >> i & 1)); }
/* The next bot that shows from the selected one in direction dir (+1 / -1), or -1. */
static inline int helper_next_bot(const helper_view *h, int dir) {
  for (int i = h->bot + dir; i >= 0 && i < helper_nbots(h); i += dir) if (helper_bot_shown(h, i)) return i;
  return -1;
}
/* The bot a swipe brings: the next one that shows, and after the last one the first again; -1 = there is no other. */
static inline int helper_turn_bot(const helper_view *h, int dir) {
  const int n = helper_nbots(h);
  for (int k = 1; k < n; k++) { int i = ((h->bot + dir * k) % n + n) % n; if (helper_bot_shown(h, i)) return i; }
  return -1;
}
/* Switching bots only between commands: never while listening, sending, running or stopping. */
static inline bool helper_can_switch(const helper_view *h) {
  return helper_can_record(h) && !h->holding && !h->net_busy && !h->want_record && !h->want_send;
}
static inline void helper_memo_save(helper_view *h) {
  if (h->bot < 0 || h->bot >= HELPER_BOTS) return;
  helper_memo *m = &h->memo[h->bot];
  m->state = h->state;
  m->chat = h->chat;
  m->cont = h->cont;
  m->log = h->log;
  memcpy(m->transcript, h->transcript, sizeof m->transcript);
  memcpy(m->reply, h->reply, sizeof m->reply);
  memcpy(m->note, h->note, sizeof m->note);
}
static inline void helper_memo_load(helper_view *h) {
  const helper_memo *m = &h->memo[h->bot];
  h->state = m->state == HV_DONE || m->state == HV_ERROR || m->state == HV_INTERRUPTED ? m->state : HV_IDLE;
  h->chat = m->chat;
  h->cont = m->cont;
  h->log = m->log;
  h->scroll = 0;
  h->scroll_max = -1;
  h->scrolling = false;
  h->note_s = 0;
  memcpy(h->transcript, m->transcript, sizeof h->transcript);
  memcpy(h->reply, m->reply, sizeof h->reply);
  memcpy(h->note, m->note, sizeof h->note);
  h->id[0] = 0;
  h->reveal = (float)strlen(h->reply);  /* restored text is shown whole, never re-typed */
  h->user_in = h->transcript[0] ? 1.f : 0;
  h->bot_in = h->reply[0] || (h->state == HV_ERROR && h->transcript[0]) ? 1.f : 0;
  h->level_milli = 0;
}
/* A picture of `painted` is done: its chat scrolls `extent` px. It counts for that chat only: while the picture was
 * drawn, another bot's may have come. */
static inline void helper_measured(helper_view *h, const helper_view *painted, int extent) {
  if (h->bot == painted->bot && !strcmp(h->pref[h->bot].bot, painted->pref[painted->bot].bot)) h->scroll_max = extent;
}
/* Select bot `index` (clamped), at once. */
static inline bool helper_select(helper_view *h, int index) {
  int n = helper_nbots(h);
  index = index < 0 ? 0 : (index >= n ? n - 1 : index);
  if (index == h->bot || !helper_can_switch(h)) return false;
  helper_memo_save(h);
  h->bot = index;
  helper_memo_load(h);
  orbs_tint(&h->orbs, index);
  h->bot_save = true;
  return true;
}
/* The selected bot was hidden in Settings: go to the nearest one that shows (once its command has ended). What a finger was
 * doing just then was meant for the hidden one: a hold does not record for another bot. */
static inline void helper_leave_hidden(helper_view *h) {
  if (helper_bot_shown(h, h->bot)) return;
  int to = helper_next_bot(h, -1);
  if (to < 0) to = helper_next_bot(h, 1);
  if (to >= 0 && helper_select(h, to)) helper_let_go(h);
}
/* ---- the bridge's list ------------------------------------------------------------------------------
 * It can change its order or its length while the board is on. What is kept for a bot (its chat, its Thinking / Model
 * choice, what its Hermes chat was told) stands at the bot's place in the list, and goes with it: pref[i].bot says whose it
 * is. The places behind the list keep what belongs to bots that are not on it now, for when they are back. */
static inline void helper_swap(void *a, void *b, size_t n) { for (unsigned char *x = a, *y = b; n--; x++, y++) { unsigned char v = *x; *x = *y; *y = v; } }
static inline void helper_swap_places(helper_view *h, int a, int b) {
  if (a == b) return;
  helper_swap(&h->memo[a], &h->memo[b], sizeof h->memo[a]);
  helper_swap(&h->pref[a], &h->pref[b], sizeof h->pref[a]);
  helper_swap(&h->sess[a], &h->sess[b], sizeof h->sess[a]);
  if (h->bot == a || h->bot == b) h->bot = a + b - h->bot;
}
static inline int helper_place_of(const helper_view *h, const char *id) {
  for (int k = 0; k < HELPER_BOTS; k++) if (!strcmp(h->pref[k].bot, id)) return k;
  return -1;
}
static inline bool helper_listed(const bots_data *d, const char *id) {
  for (int i = 0; i < d->count; i++) if (!strcmp(d->b[i].id, id)) return true;
  return false;
}
/* The list as it is now, taken between two commands (helper_can_switch). The open bot stays open wherever it went, and a
 * finger on its page goes on with what it began; when it is not on the list any more, that ends, and the one that stands in
 * its place opens. true = something moved: save the choices. */
static inline bool helper_take_bots(helper_view *h, const bots_data *d) {
  bool same = h->bot < d->count;
  for (int i = 0; i < d->count; i++) same = same && !strcmp(h->pref[i].bot, d->b[i].id);
  if (!d->valid || !d->count || same) return false;
  helper_settle(h);                                  /* a swipe on its way arrives first: it was meant for the old list */
  helper_memo_save(h);
  const int was = h->bot;
  const bool gone = h->pref[was].bot[0] && !helper_listed(d, h->pref[was].bot);
  for (int i = 0; i < d->count; i++) {
    int k = helper_place_of(h, d->b[i].id);
    if (k < 0) {                                     /* new: a place nobody has, or that of a bot that is not on the list */
      for (int j = HELPER_BOTS - 1; j >= i; j--) if (!helper_listed(d, h->pref[j].bot) && (k < 0 || !h->pref[j].bot[0])) k = j;
      if (k < 0) return true;                        /* (never: the list has as many bots as there are places) */
      if (h->pref[k].bot[0]) {
        memset(&h->memo[k], 0, sizeof h->memo[k]);
        memset(&h->pref[k], 0, sizeof h->pref[k]);
        memset(&h->sess[k], 0, sizeof h->sess[k]);
      }
      snprintf(h->pref[k].bot, sizeof h->pref[k].bot, "%s", d->b[i].id);
    }
    helper_swap_places(h, i, k);
  }
  if (gone || h->bot >= d->count) {
    helper_leave(h);
    h->bot = was < d->count ? was : d->count - 1;
    helper_memo_load(h);
  }
  if (gone || h->bot != was) { h->bot_save = true; orbs_tint(&h->orbs, h->bot); }
  return true;
}
/* Restore at boot (NVS): no animation, nothing to persist. */
static inline void helper_restore_bot(helper_view *h, int index) {
  h->bot = index >= 0 && index < HELPER_BOTS ? index : 0;
  h->orbs.tint = h->bot;
}
/* A new chat: forget this bot's conversation; the next hold starts a new Hermes session. */
static inline bool helper_new_session(helper_view *h) {
  if (!helper_can_switch(h)) return false;
  h->state = HV_IDLE;
  h->cont = false;
  h->chat = false;
  h->log.used = 0;
  h->id[0] = h->transcript[0] = h->reply[0] = h->note[0] = 0;
  h->reveal = h->user_in = h->bot_in = 0;
  h->scroll = 0;
  if (h->bot >= 0 && h->bot < HELPER_BOTS) ask_sess_fresh(&h->sess[h->bot]);  /* Hermes starts fresh: the choice is sent again */
  ask_steps_clear(&h->steps);
  helper_hint(h, "New chat");
  return true;
}

/* ---- the way from one chat to the next (ask_move.h) --------------------------------------------- */
/* How far it must be gone until nothing of it shows; coming down from above: Kotaro alone, big. */
static inline float helper_out(const helper_view *h, bool coming) {
  if (h->move.down) return coming ? HELPER_BOT_Y + BOT_BOTTOM * HELPER_BOT_SCALE + 6 : HELPER_SINK_Y - (h->chat ? HELPER_CHAT_CLIP : HELPER_BOT_Y - BOT_TOP * HELPER_BOT_SCALE);
  return h->chat ? 372 : HELPER_BOT_X + BOT_HALF_W * HELPER_BOT_SCALE;
}
/* The one moment when nothing of the chat is on the page: now it is another one, and comes in. */
static inline void helper_change(helper_view *h) {
  if (h->move.down) helper_new_session(h);
  else helper_select(h, h->to);
  ask_move_come(&h->move, helper_out(h, true));
}
/* A change still on its way is made now: a touch, a command or another swipe is meant for what comes. */
static inline void helper_settle(helper_view *h) { if (h->move.phase == ASK_LEAVE) helper_change(h); }
/* One step left (NEXT: the chat goes left) or right (PREV). v = how fast the finger was (px/s). */
static inline bool helper_swipe(helper_view *h, unsigned dir, float v) {
  if (dir != HELPER_SWIPE_NEXT && dir != HELPER_SWIPE_PREV) return false;
  helper_settle(h);
  const int way = dir == HELPER_SWIPE_NEXT ? -1 : 1, to = helper_turn_bot(h, -way);
  if (!helper_can_switch(h)) { ask_move_back(&h->move); return false; }
  if (to < 0) {                               /* he is the only one: a little push, and back */
    if (h->move.phase != ASK_DRAG) ask_move_drag(&h->move, false, way * HELPER_NUDGE_PX * .5f);
    ask_move_back(&h->move);
    return false;
  }
  h->to = to;
  orbs_tint(&h->orbs, to);
  ask_move_go(&h->move, false, way, v);
  return true;
}
/* Where the finger's drag takes the chat: with it, or only a little when there is no other bot. */
static inline float helper_drag(const helper_view *h, int dx) {
  float d = dx > 0 ? fmaxf((float)dx - HELPER_ARM_SLOP, 0) : fminf((float)dx + HELPER_ARM_SLOP, 0), r = d / 3.f;
  if (helper_turn_bot(h, 1) >= 0) return d;
  return r > HELPER_NUDGE_PX ? HELPER_NUDGE_PX : (r < -HELPER_NUDGE_PX ? -HELPER_NUDGE_PX : r);
}
/* The bot whose name stands at the top: the one that comes, as soon as letting go would bring it. */
static inline int helper_header_bot(const helper_view *h) {
  if (h->move.down || h->move.phase == ASK_STILL) return h->bot;
  if (h->move.phase == ASK_LEAVE) return h->to;
  if (h->move.phase != ASK_DRAG || (h->tdx < HELPER_SWIPE_PX && h->tdx > -HELPER_SWIPE_PX)) return h->bot;
  int to = helper_turn_bot(h, h->tdx < 0 ? 1 : -1);
  return to < 0 ? h->bot : to;
}
/* A drag down pulls a new chat when it can mean nothing else: from the top of the page, or anywhere on a page with
 * nothing to scroll. In a longer chat it reads back, so one flick too many there never costs the chat; nor in one that
 * only just came in with a swipe and was not on the page yet. Never from the control row (from there it goes Home). */
static inline bool helper_can_pull(const helper_view *h) {
  return helper_can_switch(h) && h->ty0 < ASK_SIDE_Y && (h->ty0 < HELPER_TOP_BAND || !h->chat || h->scroll_max == 0);
}

/* The voice over the room, 0..1. A reading (voice_wire.h) is loudness in dB, so a quiet room has one too, and
 * every room another: the quietest reading of this hold is the room (it creeps up again, slowly). A voice
 * HELPER_VOICE_SPAN above it is all of the light; who speaks louder than that is measured by himself. */
#define HELPER_ROOM_MAX 350.f
#define HELPER_ROOM_CREEP 30.f
#define HELPER_VOICE_OVER 60.f
#define HELPER_VOICE_SPAN 340.f
static inline float helper_voice(helper_view *h, float dt) {
  const float now = (float)h->level_milli;
  if (now <= 0) return 0;                     /* no reading yet */
  h->room = h->room <= 0 ? fminf(now, HELPER_ROOM_MAX) : fminf(now, h->room + HELPER_ROOM_CREEP * dt);
  h->loud = fmaxf(now, h->loud - HELPER_ROOM_CREEP * dt);
  const float v = (now - h->room - HELPER_VOICE_OVER) / fmaxf(h->loud - h->room - HELPER_VOICE_OVER, HELPER_VOICE_SPAN);
  return v < 0 ? 0 : (v > 1 ? 1 : v);
}

static inline orbs_mode helper_orbs_mode(const helper_view *h) {
  switch (h->state) {
    case HV_LISTENING: return ORBS_LISTEN;
    case HV_TRANSCRIBING: case HV_RUNNING: case HV_STOPPING: return ORBS_RUN;
    case HV_DONE: case HV_ERROR: case HV_INTERRUPTED: return ORBS_DONE;
    default: return ORBS_IDLE;
  }
}

static inline bool helper_bot_visible(const helper_view *h) {
  return h->chat && (h->state == HV_RUNNING || h->state == HV_STOPPING || h->reply[0] ||
                     (h->state == HV_ERROR && h->transcript[0]));
}
static inline bool helper_revealing(const helper_view *h) { return h->reveal < (float)strlen(h->reply); }
static inline float helper_step(float v, float dt, float seconds) { v += dt / seconds; return v > 1 ? 1 : v; }

/* ---- Kotaro between commands (helper_kotaro) -------------------------------------------------- */
#define HELPER_AWAY_US (500LL * 1000)  /* no tick for this long: another page was shown */
static inline uint32_t helper_kotaro_hash(uint32_t x) {
  x ^= x >> 16; x *= 0x7feb352dU; x ^= x >> 15; x *= 0x846ca68bU; x ^= x >> 16;
  return x;
}
/* An event clock: counts up from its start, back to 0 (none) after `len` seconds. */
static inline void helper_kotaro_age(float *s, float dt, float len) {
  if (*s <= 0) return;
  *s += dt;
  if (*s >= len) *s = 0;
}
/* The next trick out of a bag (the games, BOT_RT_BAT.., or his own, BOT_RT_PEE..: n of them from `first`): a
 * shuffled round, each once before any comes again, never the same twice in a row (the app's PetTricks). */
static inline unsigned helper_kotaro_pick(helper_kotaro *k, unsigned first, unsigned n_all, uint32_t r) {
  const unsigned all = ((1u << n_all) - 1) << first;
  if ((k->bag & all) == all) k->bag &= (unsigned short)~all;
  unsigned n = 0;
  for (unsigned i = first; i < first + n_all; i++) n += !(k->bag & (1u << i)) && i != k->last;
  if (!n) { k->bag &= (unsigned short)~all; return k->last >= first && k->last + 1 < first + n_all ? k->last + 1u : first; }
  unsigned pick = r % n;
  for (unsigned i = first; i < first + n_all; i++)
    if (!(k->bag & (1u << i)) && i != k->last && !pick--) return i;
  return first;
}
static inline float helper_kotaro_gap(uint32_t r, float lo, float hi) { return lo + (hi - lo) * (float)(r % 1001) / 1000.f; }
/* Hermes is working on the command: he plays with it (the glowing point). */
static inline bool helper_kotaro_working(const helper_view *h) {
  return !h->block && (h->state == HV_RUNNING || (h->state == HV_TRANSCRIBING && h->id[0]));
}
/* Every poller sample (helper_tick): mood easing, tricks, the nap and the reaction clocks. `away` =
 * the page was not ticked for a while (another page was shown): he is awake when you come back. */
static inline void helper_kotaro_tick(helper_view *h, int64_t now, float dt, bool away) {
  helper_kotaro *k = &h->kot;
  bool id = h->id[0] != 0;
  bool touched = away || h->touching || h->holding || h->armed || h->swiping || h->scrolling || h->move.phase != ASK_STILL;
  bool active = touched || !helper_can_record(h) || helper_revealing(h);
  bool working = helper_kotaro_working(h);
  helper_kotaro_age(&k->tap_s, dt, BOT_TAP_S);
  helper_kotaro_age(&k->nod_s, dt, BOT_NOD_S);
  helper_kotaro_age(&k->cheer_s, dt, BOT_CHEER_S);
  helper_kotaro_age(&k->wake_s, dt, BOT_WAKE_S);
  k->point = working ? fminf(1.f, k->point + dt / BOT_POINT_IN_S) : fmaxf(0.f, k->point - dt / BOT_POINT_IN_S);
  if (k->routine) {
    k->routine_s += dt;
    if (k->routine_s >= bot_routine_len[k->routine % BOT_RT_N]) k->routine = 0, k->routine_s = 0;
  }
  if (k->key_state != (unsigned char)h->state || k->key_block != h->block || k->key_id != id) {
    /* a reply arriving after a command (not a restored one on a bot swipe): celebrate */
    bool cheer = h->state == HV_DONE && (k->key_state == HV_TRANSCRIBING || k->key_state == HV_RUNNING || k->key_state == HV_STOPPING);
    k->from_state = k->key_state; k->from_block = k->key_block; k->from_id = k->key_id;
    k->from_t = h->mood_t;
    k->key_state = (unsigned char)h->state; k->key_block = h->block; k->key_id = id;
    k->switch_s = 0;
    k->cheer_s = cheer ? 1e-4f : 0;
    active = true;
  } else if (k->switch_s < 600) k->switch_s += dt;
  /* the hold arming: he leans in (and eases back once listening starts or the press is gone) */
  float lean = h->armed && h->touching ? 1.f : 0.f;
  k->lean = lean > k->lean ? fminf(lean, k->lean + dt / .25f) : fmaxf(lean, k->lean - dt / .3f);
  /* the nap: any touch or activity wakes him (with a stretch when he was lying down) */
  if (active) {
    float depth = helper_nap_depth(k->idle_s);
    if (depth > 0 && !away) { k->wake_s = 1e-4f; k->wake_from = depth; }
    k->idle_s = 0;
  } else if ((k->idle_s += dt) >= 3600) k->idle_s -= ORBS_TIME_ROUND;   /* still asleep, 600 of his breaths earlier: they go on */
  /* his own tricks: only in calm moods, never while you touch the page, never into the nap */
  bool calm = !active && !h->block && k->switch_s >= BOT_ROUTINE_SETTLE_S && !k->wake_s && !k->tap_s && !k->cheer_s &&
              k->lean == 0 && (h->state == HV_IDLE || (h->state == HV_DONE && h->mood_t >= BOT_CALM_S));
  /* the games: only while Hermes works on the command, never while you touch him or the page */
  bool play = working && !touched && k->switch_s >= BOT_ROUTINE_SETTLE_S && !k->wake_s && !k->tap_s && k->lean == 0;
  /* a trick that may no longer go on ends at once (a touch, a hold, listening, stopping, an error, a reply) */
  if (k->routine && !(bot_trick_game(k->routine) ? play : calm)) k->routine = 0, k->routine_s = 0;
  /* breathing only while nothing else moves him: a new breath starts from rest, a breath in finishes */
  bool still = !active && k->switch_s >= BOT_BLEND_S && !k->routine && !k->wake_s && !k->tap_s && !k->cheer_s && !k->nod_s &&
               k->lean == 0 && (h->state != HV_DONE || h->mood_t >= BOT_CALM_S);
  k->breath_s = (still || helper_breath_up(k->breath_s)) && k->breath_s < 3600 ? k->breath_s + dt : 0;
  if (!calm && !play) { k->calm_s = 0; k->gap_s = 0; return; }
  if (k->routine) return;  /* the gap counts from the end of the last one */
  const float lo = play ? BOT_GAME_GAP_MIN : BOT_ROUTINE_GAP_MIN, hi = play ? BOT_GAME_GAP_MAX : BOT_ROUTINE_GAP_MAX;
  uint32_t r = helper_kotaro_hash((uint32_t)(now / 1000) ^ 0x9e3779b9U);
  if (k->gap_s <= 0) k->gap_s = helper_kotaro_gap(r, lo, hi);
  k->calm_s += dt;
  if (k->calm_s < k->gap_s) return;
  unsigned pick = play ? helper_kotaro_pick(k, BOT_RT_BAT, BOT_GAMES, helper_kotaro_hash(r))
                       : helper_kotaro_pick(k, BOT_RT_PEE, BOT_OWN, helper_kotaro_hash(r));
  if (!play && k->idle_s + bot_routine_len[pick] + .5f >= BOT_NAP_S) return;  /* too close to the nap */
  k->routine = (unsigned char)pick; k->routine_s = 1e-4f;
  k->last = (unsigned char)pick; k->bag |= (unsigned short)(1u << pick);
  k->calm_s = 0;
  k->gap_s = helper_kotaro_gap(helper_kotaro_hash(r ^ 0x5bd1e995U), lo, hi);
}

/* 100 Hz poller: advance motion (wall clock), chat animations and the 15 s auto-stop. */
static inline void helper_tick(helper_view *h, int64_t now) {
  bool away = h->stamp_us && now - h->stamp_us > HELPER_AWAY_US;
  float dt = h->stamp_us && now > h->stamp_us ? (now - h->stamp_us) / 1000000.f : 0;
  if (dt > 1) dt = 1;
  h->stamp_us = now;
  if (h->note_s > 0 && (h->note_s -= dt) <= 0) { h->note_s = 0; if (helper_can_record(h)) h->note[0] = 0; }
  const bool air = ask_move_flies(&h->move);
  ask_move_ready(&h->move, h->pulling && h->tdy >= HELPER_DOWN_PX, dt);
  if (ask_move_tick(&h->move, dt, helper_out(h, false))) helper_change(h);
  if (air && !ask_move_flies(&h->move)) h->kot.lean = 1;   /* he lands: a little crouch */
  helper_kotaro_tick(h, now, dt, away);
  if (h->mood_state != h->state) { h->mood_state = h->state; h->mood_t = 0; }
  else if (h->mood_t < 3600.f) h->mood_t += dt;
  size_t len = strlen(h->reply);
  if (h->reveal > (float)len) h->reveal = (float)len;
  else if (h->reveal < (float)len) {  /* typewriter; long replies type faster (done in <= ~4 s) */
    float cps = (float)len / 4.f > HELPER_REVEAL_CPS ? (float)len / 4.f : HELPER_REVEAL_CPS;
    h->reveal += dt * cps; if (h->reveal > (float)len) h->reveal = (float)len;
  }
  h->user_in = h->transcript[0] || h->state == HV_LISTENING || h->state == HV_TRANSCRIBING ? helper_step(h->user_in, dt, 0.35f) : 0;
  h->bot_in = helper_bot_visible(h) ? helper_step(h->bot_in, dt, 0.4f) : 0;
  /* The light: it starts to come together round Kotaro as soon as you press, is all round him while he
   * listens, and swells with your voice; it "talks" gently while the reply types out. */
  float cx, cy, scale;
  helper_bot_place(h, &cx, &cy, &scale);
  orbs_gather(&h->orbs, cx, cy - HELPER_GLOW_UP * scale, HELPER_GLOW_R * scale, h->state == HV_LISTENING ? 1.f : (h->armed && h->touching ? .4f : 0));
  float level = h->state == HV_LISTENING ? helper_voice(h, dt) : (helper_revealing(h) ? 0.35f : 0);
  if (dt > 0) orbs_advance(&h->orbs, dt, helper_orbs_mode(h), level);
  if (h->state == HV_LISTENING && now - h->press_us >= HELPER_MAX_US) helper_begin_send(h);
}

/* Touch on the Ask page, called for every poller sample until the finger is gone or turns out to swipe back to Home
 * (home_ui.h: helper_leave). Down on the mic or the bot arms it; staying within HELPER_ARM_SLOP px for HELPER_ARM_US starts
 * recording. While Hermes works a tap on them is Stop (when it is let go: a swipe that starts there stops nothing).
 * What a drag does: "Gesture disambiguation" above. */
static inline void helper_touch(helper_view *h, int64_t now, bool down_edge, bool down, bool up_edge, int x, int y) {
  if (down_edge) {
    helper_settle(h);
    h->touching = true;
    h->swiping = h->pulling = h->scrolling = false;
    h->tx0 = x; h->ty0 = y; h->tdx = h->tdy = 0; h->t0 = now;
    h->on_stop = helper_stop_hit(h, x, y);
    h->armed = helper_hold_hit(h, x, y) && helper_can_press_mic(h);
  }
  if (down && h->touching) {
    int dx = x - h->tx0, dy = y - h->ty0, ax = dx < 0 ? -dx : dx, ay = dy < 0 ? -dy : dy;
    h->tdx = dx; h->tdy = dy;
    if (ax > HELPER_ARM_SLOP || ay > HELPER_ARM_SLOP) h->armed = false;
    if (ax > HELPER_SCROLL_SLOP || ay > HELPER_SCROLL_SLOP) h->on_stop = false;   /* a tap may roll that far */
    if (h->armed && now - h->t0 >= HELPER_ARM_US) { h->armed = false; helper_press(h, now); }
    if (!h->holding && !h->swiping && !h->pulling && !h->scrolling) {   /* what this drag is: settled once */
      if (ax > HELPER_ARM_SLOP && ax > ay) h->swiping = helper_can_switch(h);
      else if (dy > HELPER_SCROLL_SLOP && dy > ax && helper_can_pull(h)) h->pulling = true;
      else if (h->chat && ay > HELPER_SCROLL_SLOP && ay > ax) { h->scrolling = true; h->scroll0 = h->scroll; }
    }
    if (h->swiping) ask_move_drag(&h->move, false, helper_drag(h, dx));
    if (h->pulling) ask_move_drag(&h->move, true, (float)(dy - HELPER_SCROLL_SLOP));
    if (h->scrolling) {
      int v = h->scroll0 + dy, max = h->scroll_max > 0 ? h->scroll_max : 0;
      h->scroll = v > max ? max : (v < 0 ? 0 : v);
    }
  }
  if (up_edge) {
    const float per_s = 1e6f / (float)(now - h->t0 > 1000 ? now - h->t0 : 1000);
    if (h->holding) helper_release(h, now);
    else if (h->on_stop) helper_stop(h);
    else if (h->swiping) {
      if (h->tdx <= -HELPER_SWIPE_PX || h->tdx >= HELPER_SWIPE_PX)
        helper_swipe(h, h->tdx < 0 ? HELPER_SWIPE_NEXT : HELPER_SWIPE_PREV, fabsf((float)h->tdx) * per_s);
    } else if (h->pulling) {
      if (h->tdy >= HELPER_DOWN_PX && helper_can_switch(h)) ask_move_go(&h->move, true, 1, (float)h->tdy * per_s);
    } else if (h->armed) {  /* a quick tap: nothing recorded; on the mic a hint, on Kotaro he reacts */
      if (ask_hit_mic(h->tx0, h->ty0)) helper_hint(h, "Hold to talk");
      else { helper_note(h, ""); helper_kotaro_tap(h); }
    }
    helper_let_go(h);
  }
}
/* The worker accepted the upload: later holds on this bot continue the same Hermes session. */
static inline void helper_sent(helper_view *h) { h->cont = true; }

/* USB test hook: same transitions as the button. Returns false for an unknown action. */
static inline bool helper_command(helper_view *h, int64_t now, unsigned action) {
  if (action == HELPER_CMD_PRESS) helper_press(h, now);
  else if (action == HELPER_CMD_RELEASE) helper_release(h, now);
  else if (action == HELPER_CMD_STOP) helper_stop(h);
  else return false;
  return true;
}

static inline bool helper_terminal(helper_state s) { return s == HV_DONE || s == HV_ERROR || s == HV_INTERRUPTED; }

/* Worker result for the current command. Terminal states are sticky; another id is ignored. */
static inline void helper_apply(helper_view *h, const voice_command *c) {
  if (helper_terminal(h->state) || h->state == HV_IDLE || h->state == HV_LISTENING) return;
  if (h->id[0] && strcmp(h->id, c->id)) return;
  memcpy(h->id, c->id, sizeof h->id);
  if (c->transcript[0]) memcpy(h->transcript, c->transcript, sizeof h->transcript);
  if (c->status != VOICE_ERROR && c->text[0]) memcpy(h->reply, c->text, sizeof h->reply);
  switch (c->status) {
    case VOICE_TRANSCRIBING: break;
    case VOICE_RUNNING: if (h->state != HV_STOPPING) h->state = HV_RUNNING; break;
    case VOICE_STOPPING: h->state = HV_STOPPING; break;
    case VOICE_DONE: h->state = HV_DONE; break;
    case VOICE_INTERRUPTED: h->state = HV_INTERRUPTED; break;
    default: h->state = HV_ERROR; helper_note(h, c->text[0] ? c->text : "Something went wrong"); break;
  }
}

static inline void helper_fail(helper_view *h, const char *why) {
  h->state = HV_ERROR;
  h->holding = false;
  h->level_milli = 0;
  helper_note(h, why);
}

/* Greedy word wrap into ASCII lines for the 9 px font. Non-ASCII UTF-8 sequences become '?'.
 * When text remains after max_lines, the last line ends in "...". Returns the line count. */
static inline int helper_wrap(const char *text, int cols, int max_lines, char lines[][HELPER_COLS + 1]) {
  if (cols > HELPER_COLS) cols = HELPER_COLS;
  if (max_lines > HELPER_WRAP_MAX) max_lines = HELPER_WRAP_MAX;
  static char clean[VOICE_TEXT_MAX + 1];  /* static: owner-task stack budget (renderer only) */
  size_t n = 0;
  for (const unsigned char *p = (const unsigned char *)text; *p && n < sizeof clean - 1; p++) {
    if (*p >= 0x80) { if (*p >= 0xC0) clean[n++] = '?'; continue; }
    clean[n++] = (*p == '\n' || (*p >= 32 && *p < 127)) ? (char)*p : ' ';
  }
  clean[n] = 0;
  int count = 0;
  size_t i = 0;
  while (count < max_lines) {
    while (clean[i] == ' ') i++;
    if (!clean[i]) break;
    size_t start = i, end = i, last_space = 0;
    bool has_space = false;
    while (clean[end] && clean[end] != '\n' && (int)(end - start) < cols) {
      if (clean[end] == ' ') { last_space = end; has_space = true; }
      end++;
    }
    size_t cut = end, next = end;
    if (clean[end] && clean[end] != '\n' && clean[end] != ' ' && has_space) { cut = last_space; next = last_space + 1; }
    else if (clean[end] == '\n') next = end + 1;
    while (cut > start && clean[cut - 1] == ' ') cut--;
    size_t len = cut - start;
    memcpy(lines[count], clean + start, len);
    lines[count][len] = 0;
    count++;
    i = next;
    if (count == max_lines) {
      size_t rest = i;
      while (clean[rest] == ' ' || clean[rest] == '\n') rest++;
      if (clean[rest]) {
        char *line = lines[count - 1];
        size_t l = strlen(line);
        if ((int)l > cols - 3) l = (size_t)(cols - 3);
        memcpy(line + l, "...", 4);
      }
    }
  }
  return count;
}
