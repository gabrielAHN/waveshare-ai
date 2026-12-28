#pragma once
/* Which of Hermes's frames answer the message just spoken?
 *
 * Hermes keeps working on a message the board gave up on (its connection dropped, the user held again), and sends what
 * comes of it to whichever connection the board has now. Recorded from a real gateway (tests/host/gateway_traces.h, all
 * three busy_input_modes, with and without streaming):
 *  - turns are named "<session>:<request id>", but an older turn's replies carry no name once the board reconnected,
 *    and a name can be wrong: with two messages given up, the older one's end arrives as OUR turn, "cancelled", and our
 *    own answer then carries no name;
 *  - "Interrupting current task...", "Queued for the next turn..." are ordinary replies. They come before the transcript
 *    of our message; its answer comes after it;
 *  - "queue": older messages run first, each as its own turn. "steer": ours never gets a turn, the running one answers it.
 *
 * The board knows how many messages it gave up on: `pending`, less one for every end of an older turn.
 *  - None: whatever our turn says is the answer, at once (Hermes need not send a transcript).
 *  - Some: nothing before our transcript is shown (it is kept aside, for when nothing else comes), and an end that says
 *    "cancelled" though nobody pressed Stop is an older one's.
 * Pure C, no ESP headers. */
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#define ASK_TURN_SOON_US (3LL * 1000 * 1000)     /* a turn ended with only text kept aside: that was the answer, unless more comes */
#define ASK_TURN_OLDER_US (30LL * 1000 * 1000)   /* the older turn ended and ours does not begin (it normally does at once) */
#define ASK_TURN_LAST_US (2LL * 1000 * 1000)     /* the reply came after the end, or Stop had nothing left to stop */
#define ASK_TURN_PENDING_MAX 9

typedef enum { ASK_WHO_NONE, ASK_WHO_OURS, ASK_WHO_OLDER, ASK_WHO_CANCEL, ASK_WHO_OTHER } ask_who;
/* What to do with the frame's text. HOLD: keep the reply aside. HOLD_HEARD: keep the transcript aside. HEARD: it is what
 * we said; anything shown before it was not the answer. FINISH: over, see `outcome` and `held`. */
typedef enum { ASK_SKIP, ASK_SHOW, ASK_HOLD, ASK_HEARD, ASK_HOLD_HEARD, ASK_FINISH } ask_do;
typedef struct {
  int pending;                  /* older messages Hermes may still be busy with */
  bool started, heard, shown;   /* our turn.start, our transcript, a reply on the screen */
  bool held, held_heard;        /* a reply / a transcript is kept aside */
  bool ended;                   /* our own end was seen: nothing older runs any more */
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
static inline ask_do ask_turn_end(ask_turn *t, const char *outcome, int64_t due_us) {   /* due_us 0: over now */
  snprintf(t->outcome, sizeof t->outcome, "%s", outcome);
  t->due_us = due_us;
  return due_us ? ASK_SKIP : ASK_FINISH;
}
/* Before our turn.start: all of it belongs to older turns. */
static inline ask_do ask_turn_before(ask_turn *t, const char *kind, ask_who who, const char *outcome, int64_t now_us) {
  if (!strcmp(kind, "turn.end")) {
    if (who == ASK_WHO_NONE) return ASK_SKIP;
    if (t->pending) t->pending--;
    return ask_turn_end(t, outcome, now_us + (t->held_heard ? ASK_TURN_SOON_US : ASK_TURN_OLDER_US));
  }
  if (!t->pending) t->pending = 1;   /* one the board does not know of (it restarted) */
  if (!strcmp(kind, "turn.start")) {
    t->held = t->held_heard = false;
    t->due_us = 0;
    t->other_began = true;
    return ASK_SKIP;
  }
  if (!strcmp(kind, "transcript")) {
    if (t->other_began) { t->other_began = false; return ASK_SKIP; }
    t->held_heard = true;
    return ASK_HOLD_HEARD;
  }
  t->held = true;
  return ASK_HOLD;
}
static inline ask_do ask_turn_frame(ask_turn *t, const char *kind, ask_who who, const char *outcome, int64_t now_us) {
  bool start = !strcmp(kind, "turn.start"), end = !strcmp(kind, "turn.end"), heard = !strcmp(kind, "transcript");
  bool full = !strcmp(kind, "reply"), part = !strcmp(kind, "reply.delta");
  if ((!start && !end && !heard && !full && !part) || who == ASK_WHO_OTHER) return ASK_SKIP;
  if (t->stopping) {   /* our own answer may still win the race; "Stopped. ..." is not an answer */
    if ((full || part) && who != ASK_WHO_OURS) return ASK_SKIP;
    if (end && !(who == ASK_WHO_OURS && (t->shown || t->held) && !strcmp(outcome, "success"))) {
      if (who == ASK_WHO_OURS && !t->pending) t->ended = true;
      if (who != ASK_WHO_CANCEL && t->pending) t->pending--;
      return ask_turn_end(t, "cancelled", 0);
    }
  }
  if (who == ASK_WHO_CANCEL) return ASK_SKIP;
  if (!t->started && who == ASK_WHO_OURS) {   /* ours begins: what was kept aside belongs to older turns */
    t->started = true;
    t->held = false;
    t->due_us = 0;
  }
  if (!t->started) return ask_turn_before(t, kind, who, outcome, now_us);
  if (start) return ASK_SKIP;
  if (heard) { t->heard = true; t->held = t->shown = t->ended = false; t->due_us = 0; return ASK_HEARD; }
  if (end) {
    if (t->pending && (who != ASK_WHO_OURS || !strcmp(outcome, "cancelled"))) {   /* an older one's */
      t->pending--;
      t->held = false;
      return ASK_SKIP;
    }
    if (who == ASK_WHO_OLDER) return ASK_SKIP;
    t->ended = strcmp(outcome, "cancelled") != 0;   /* nobody asked for that: perhaps an older one's after all */
    return ask_turn_end(t, outcome, t->pending && !t->shown && !strcmp(outcome, "success") ? now_us + ASK_TURN_SOON_US : 0);
  }
  if (who == ASK_WHO_OLDER) return ASK_SKIP;
  if (t->due_us) {   /* after the end: that was not all */
    t->shown = true;
    t->due_us = now_us + (full ? ASK_TURN_LAST_US : ASK_TURN_SOON_US);
    return ASK_SHOW;
  }
  if (t->pending && !t->heard) { t->held = true; return ASK_HOLD; }
  t->shown = true;
  return ASK_SHOW;
}
/* The user pressed Stop. false = nothing to stop: the answer is complete and only waits to be shown. */
static inline bool ask_turn_stop(ask_turn *t, int64_t now_us) {
  if (t->due_us && (t->started || t->held_heard) && (t->shown || t->held) && !strcmp(t->outcome, "success")) {
    t->due_us = now_us;
    return false;
  }
  t->stopping = true;
  if (t->due_us) t->due_us = now_us + ASK_TURN_LAST_US;
  return true;
}
/* Nothing more came: finish with what there is. */
static inline bool ask_turn_due(ask_turn *t, int64_t now_us) {
  if (!t->due_us || now_us < t->due_us) return false;
  if (t->stopping) snprintf(t->outcome, sizeof t->outcome, "cancelled");
  return true;
}
/* For the next message's `pending`: Hermes takes them one after the other, so our end is also the end of the older ones.
 * After Stop they may take a while to end. One too many costs nothing in a normal answer; one too few can lose it. */
static inline int ask_turn_left(const ask_turn *t, bool over) {
  if (over && (t->ended || (t->held_heard && !t->started && !t->stopping))) return 0;
  return t->pending < ASK_TURN_PENDING_MAX ? t->pending + 1 : ASK_TURN_PENDING_MAX;
}
