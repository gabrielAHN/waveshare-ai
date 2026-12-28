#pragma once
/* Which of Hermes's frames answer the message just spoken?
 *
 * Hermes keeps working on a message the board gave up on (its connection dropped, the user held again), and sends what
 * comes of it to whichever connection the board has now. Recorded from a real gateway (tests/host/gateway_traces.h, all
 * three busy_input_modes, with and without streaming):
 *  - turns are named "<session>:<request id>", but an older turn's replies carry no name once the board reconnected,
 *    and a name can be wrong: with two messages given up, the older one's end arrives as OUR turn, "cancelled";
 *  - "Interrupting current task...", "Queued for the next turn..." are ordinary replies. They come before the transcript
 *    of our message; its answer comes after it;
 *  - "queue": older messages run first, each as its own turn. "steer": ours never gets a turn, the running one answers it.
 * So: nothing before our own turn.start and our transcript is shown (it is kept aside, for when nothing else comes), and
 * "cancelled" counts at once only when the user pressed Stop. Pure C, no ESP headers. */
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#define ASK_TURN_SOON_US (3LL * 1000 * 1000)     /* a turn ended with only text kept aside: that was the answer, unless ours still comes */
#define ASK_TURN_OLDER_US (30LL * 1000 * 1000)   /* the older turn ended and ours does not begin (it normally does at once) */
#define ASK_TURN_LATE_US (15LL * 1000 * 1000)    /* our turn ended without a reply: Hermes can send the reply after the end */
#define ASK_TURN_LOST_US (60LL * 1000 * 1000)    /* our turn was "cancelled" by nobody: an older one's end; ours goes on */
#define ASK_TURN_LAST_US (2LL * 1000 * 1000)     /* the reply came after the end: its own end may still follow */

typedef enum { ASK_WHO_NONE, ASK_WHO_OURS, ASK_WHO_OLDER, ASK_WHO_CANCEL, ASK_WHO_OTHER } ask_who;
/* What to do with the frame's text. HOLD: keep the reply aside. HOLD_HEARD: keep the transcript aside. HEARD: it is what
 * we said; anything shown before it was not the answer. FINISH: over, see `outcome` and `held`. */
typedef enum { ASK_SKIP, ASK_SHOW, ASK_HOLD, ASK_HEARD, ASK_HOLD_HEARD, ASK_FINISH } ask_do;
typedef struct {
  bool started, heard, shown;   /* our turn.start, our transcript, a reply on the screen */
  bool held, held_heard;        /* a reply / a transcript is kept aside */
  bool stopping;                /* the user pressed Stop */
  bool other_began;             /* an older turn began here: the next transcript is its */
  int64_t due_us;               /* 0, or when to finish unless something more comes */
  char outcome[16];
} ask_turn;

static inline ask_who ask_turn_who(const char *turn, const char *rid) {
  const char *id = strrchr(turn, ':');
  id = id ? id + 1 : turn;
  if (!id[0]) return ASK_WHO_NONE;
  if (!strcmp(id, rid)) return ASK_WHO_OURS;
  if (!strcmp(id, "cancel")) return ASK_WHO_CANCEL;
  return strlen(id) == 32 && strspn(id, "0123456789abcdef") == 32 ? ASK_WHO_OLDER : ASK_WHO_OTHER;  /* "new", "ask-N", events */
}
static inline ask_do ask_turn_finish(ask_turn *t, const char *outcome) {
  if (outcome != t->outcome) snprintf(t->outcome, sizeof t->outcome, "%s", outcome);
  return ASK_FINISH;
}
static inline ask_do ask_turn_frame(ask_turn *t, const char *kind, ask_who who, const char *outcome, int64_t now_us) {
  bool start = !strcmp(kind, "turn.start"), end = !strcmp(kind, "turn.end"), heard = !strcmp(kind, "transcript");
  bool full = !strcmp(kind, "reply"), part = !strcmp(kind, "reply.delta");
  if (!start && !end && !heard && !full && !part) return ASK_SKIP;
  if (t->stopping) {   /* our own answer may still win the race; "Stopped. ..." is not an answer */
    if ((full || part) && who != ASK_WHO_OURS) return ASK_SKIP;
    if (end && who != ASK_WHO_OTHER && !(who == ASK_WHO_OURS && t->shown && !strcmp(outcome, "success"))) return ask_turn_finish(t, "cancelled");
  }
  if (who == ASK_WHO_CANCEL || who == ASK_WHO_OTHER) return ASK_SKIP;
  if (!t->started && who == ASK_WHO_OURS) {   /* ours begins: what was kept aside belongs to older turns */
    t->started = true;
    t->held = false;
    t->due_us = 0;
  }
  if (!t->started) {
    if (start) { t->held = t->held_heard = false; t->due_us = 0; t->other_began = true; return ASK_SKIP; }
    if (heard) {
      if (t->other_began) { t->other_began = false; return ASK_SKIP; }
      t->held_heard = true;
      return ASK_HOLD_HEARD;
    }
    if (end) {
      if (who == ASK_WHO_NONE) return ASK_SKIP;
      ask_turn_finish(t, outcome);
      t->due_us = now_us + (t->held_heard ? ASK_TURN_SOON_US : ASK_TURN_OLDER_US);
      return ASK_SKIP;
    }
    t->held = true;
    return ASK_HOLD;
  }
  if (start || who == ASK_WHO_OLDER) return ASK_SKIP;
  if (heard) { t->heard = true; t->held = t->shown = false; t->due_us = 0; return ASK_HEARD; }
  if (part) {
    if (t->due_us) t->due_us = now_us + ASK_TURN_LOST_US;
    if (!t->heard) { t->held = true; return ASK_HOLD; }
    t->shown = true;
    return ASK_SHOW;
  }
  if (full) {
    if (!t->heard && !t->due_us) { t->held = true; return ASK_HOLD; }
    t->shown = true;
    if (t->due_us) { ask_turn_finish(t, "success"); t->due_us = now_us + ASK_TURN_LAST_US; }
    return ASK_SHOW;
  }
  ask_turn_finish(t, outcome);
  if (!strcmp(outcome, "cancelled")) { t->due_us = now_us + ASK_TURN_LOST_US; return ASK_SKIP; }
  if (!strcmp(outcome, "success") && !t->shown) { t->due_us = now_us + (t->held ? ASK_TURN_SOON_US : ASK_TURN_LATE_US); return ASK_SKIP; }
  return ASK_FINISH;
}
/* Stop was sent. A turn that is over already has nothing left to stop. */
static inline void ask_turn_stop(ask_turn *t, int64_t now_us) {
  t->stopping = true;
  if (t->due_us) t->due_us = now_us + ASK_TURN_LAST_US;
}
/* Nothing more came: finish with what there is. */
static inline bool ask_turn_due(ask_turn *t, int64_t now_us) {
  if (!t->due_us || now_us < t->due_us) return false;
  if (t->stopping) ask_turn_finish(t, "cancelled");
  return true;
}
