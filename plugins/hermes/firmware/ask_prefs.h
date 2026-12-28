#pragma once
/* Ask page helper tools, the data side: per-bot Thinking level and model choice (kept on the board),
 * the commands that carry them to Hermes, how Hermes' answer to those commands is judged, the live
 * working steps, and the bridge's model list (WBM1). Pure C, host-tested (tests/host/ask_prefs_test.c);
 * no IDF, network, storage or drawing here.
 *
 * How a choice reaches Hermes: the stock gadget add-on hands a {"type":"text"} frame to Hermes as a
 * typed message, so "/reasoning <level>" and "/model <name> --session" change THIS conversation only
 * (Hermes' parse_model_switch_args: --session always means "do not persist", see ask_cmd_model).
 * The board never sends --global and never changes the user's defaults. A new chat starts fresh in
 * Hermes, so the choice is sent again after session.new; "Default" sends nothing on a fresh chat and
 * the documented "reset" forms when a choice made earlier in the same chat is taken back.
 *
 * WBM1 (GET /v1/models, little-endian, ASK_MODELS_FRAME_SIZE = 1020 bytes; mirrors
 * bridge/waveshare_bridge/bots.py encode_models_frame):
 *   'WBM1' u8 version(1) u8 count(0..3) u8 0 u8 0
 *   3 x { id[12] u8 n(0..5) u8[3] 0, 5 x { name[16] arg[48] } }   (NUL-terminated printable ASCII,
 *         every byte after the NUL and every slot >= n is zero)
 *   u32 crc32(all previous bytes) */
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <strings.h>
#include "bots_view.h"

#define ASK_BOTS BOTS_MAX
#define ASK_THINK_N 5
#define ASK_ARG 48            /* a model argument incl. NUL (what follows "/model ") */
#define ASK_NAME 16           /* a model's display name incl. NUL */
#define ASK_MODELS_MAX 5
#define ASK_NOTE 48           /* one line of Hermes' own words, shown as is (cut) */
#define ASK_STEPS 3
#define ASK_STEP_LEN 48
#define ASK_MODELS_ENTRY (ASK_NAME + ASK_ARG)
#define ASK_MODELS_BOT (BOTS_TEXT + 4 + ASK_MODELS_MAX * ASK_MODELS_ENTRY)
#define ASK_MODELS_FRAME_SIZE (8 + BOTS_MAX * ASK_MODELS_BOT + 4)
#define ASK_MODELS_RETRY_US (5LL * 60 * 1000 * 1000)   /* ask the bridge again after this long */
#define ASK_STORE_SIZE (1 + BOTS_MAX + BOTS_MAX * ASK_ARG + 4)
#define ASK_NVS_KEY "ask_pref"

static const char *const ask_think_label[ASK_THINK_N] = {"Default", "Medium", "High", "Ultra", "Max"};
/* The /reasoning argument of each level; Default has none (nothing is sent on a fresh chat). */
static const char *const ask_think_word[ASK_THINK_N] = {"", "medium", "high", "ultra", "max"};

/* ---- the model argument -------------------------------------------------------------------- */
static inline bool ask_tok_char(char c, bool first) {
  if ((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9')) return true;
  return !first && (c == '.' || c == '_' || c == ':' || c == '/' || c == '@' || c == '+' || c == '=' || c == '-');
}
/* A model argument is up to four words of plain characters; the only flag allowed is --provider
 * (never --global, --session, --once ...: the board adds --session itself), once and with its value: an
 * empty one would swallow the board's --session. Not "reset". */
static inline bool ask_arg_ok(const char *a) {
  size_t n = a ? strlen(a) : 0;
  if (!n || n >= ASK_ARG) return false;
  int words = 0;
  bool provider = false, value_due = false;
  size_t i = 0;
  while (i < n) {
    size_t s = i;
    while (i < n && a[i] != ' ') i++;
    size_t len = i - s;
    if (!len) return false;                         /* double or edge spaces */
    if (len == 10 && !memcmp(a + s, "--provider", 10)) {
      if (!words || provider) return false;         /* the model comes first */
      provider = value_due = true;
    } else {
      value_due = false;
      for (size_t k = 0; k < len; k++) if (!ask_tok_char(a[s + k], k == 0)) return false;
      if (!words && len == 5 && !strncasecmp(a + s, "reset", 5) && i == n) return false;
    }
    words++;
    if (words > 4) return false;
    if (i < n) { i++; if (i == n) return false; }   /* a trailing space */
  }
  return !value_due;
}
static inline bool ask_name_ok(const char *s) {
  size_t n = s ? strlen(s) : 0;
  if (!n || n >= ASK_NAME) return false;
  for (size_t i = 0; i < n; i++) if ((unsigned char)s[i] < 32 || (unsigned char)s[i] > 126) return false;
  return true;
}

/* ---- the model list from the bridge -------------------------------------------------------- */
typedef struct { char name[ASK_NAME], arg[ASK_ARG]; } ask_model;
typedef struct { char id[BOTS_TEXT]; uint8_t n; ask_model m[ASK_MODELS_MAX]; } ask_bot_models;
typedef struct { bool valid; uint8_t count; ask_bot_models b[BOTS_MAX]; } ask_models;

static inline bool ask_zero(const unsigned char *p, size_t n) {
  for (size_t i = 0; i < n; i++) if (p[i]) return false;
  return true;
}
/* Fail-closed: `out` is written only when the whole frame validates. */
static inline bool ask_models_decode(ask_models *out, const unsigned char *f, size_t n) {
  if (!out || !f || n != ASK_MODELS_FRAME_SIZE) return false;
  if (wire_u32(f + n - 4) != provision_crc(f, n - 4)) return false;
  if (memcmp(f, "WBM1", 4) || f[4] != 1 || f[5] > BOTS_MAX || f[6] || f[7]) return false;
  ask_models d;
  memset(&d, 0, sizeof d);
  d.count = f[5];
  const unsigned char *p = f + 8;
  for (int i = 0; i < BOTS_MAX; i++, p += ASK_MODELS_BOT) {
    if (i >= d.count) { if (!ask_zero(p, ASK_MODELS_BOT)) return false; continue; }
    ask_bot_models *b = &d.b[i];
    if (!wire_text(b->id, p, BOTS_TEXT) || !bots_id_ok(b->id)) return false;
    for (int k = 0; k < i; k++) if (!strcmp(d.b[k].id, b->id)) return false;
    if (p[12] > ASK_MODELS_MAX || p[13] || p[14] || p[15]) return false;
    b->n = p[12];
    const unsigned char *e = p + 16;
    for (int m = 0; m < ASK_MODELS_MAX; m++, e += ASK_MODELS_ENTRY) {
      if (m >= b->n) { if (!ask_zero(e, ASK_MODELS_ENTRY)) return false; continue; }
      if (!wire_text(b->m[m].name, e, ASK_NAME) || !ask_name_ok(b->m[m].name)) return false;
      if (!wire_text(b->m[m].arg, e + ASK_NAME, ASK_ARG) || !ask_arg_ok(b->m[m].arg)) return false;
      /* bytes after the NUL are zero (wire_text copies up to it; the encoder pads with zeros) */
      for (size_t z = strlen(b->m[m].name) + 1; z < ASK_NAME; z++) if (e[z]) return false;
      for (size_t z = strlen(b->m[m].arg) + 1; z < ASK_ARG; z++) if (e[ASK_NAME + z]) return false;
    }
  }
  d.valid = true;
  *out = d;
  return true;
}
static inline const ask_bot_models *ask_models_for(const ask_models *m, const char *bot_id) {
  if (!m || !m->valid || !bot_id || !bot_id[0]) return NULL;
  for (int i = 0; i < m->count && i < BOTS_MAX; i++)
    if (!strcmp(m->b[i].id, bot_id)) return &m->b[i];
  return NULL;
}

/* Polling the list (GET /v1/models) while the Ask page is visible: at once the first time, then every
 * ASK_MODELS_RETRY_US; sooner (30 s) when the settings sheet is opened, and after a failed poll (60 s).
 * A bridge without the route answers 404: that is "no models" (the sheet then shows Thinking only),
 * not a failure, and it is asked again only on the slow rhythm. Never while the mic records or a
 * voice command talks to the bridge (`paused`). */
typedef struct { unsigned attempts, fails; int64_t attempt_us; int http; bool refresh; } ask_models_poll;
static inline bool ask_models_due(const ask_models_poll *p, bool visible, bool paused, int64_t now) {
  if (!visible || paused) return false;
  if (!p->attempts) return true;
  int64_t since = now - p->attempt_us;
  if (p->refresh && since >= 30LL * 1000 * 1000) return true;
  if (p->fails && since >= 60LL * 1000 * 1000) return true;
  return since >= ASK_MODELS_RETRY_US;
}
/* The outcome of one poll (decoded = a valid frame). A good frame replaces the list; a failure keeps the
 * last good one; a 404 (route absent) clears it. */
static inline void ask_models_result(ask_models_poll *p, ask_models *list, const ask_models *got, int http, int64_t now) {
  p->attempts++;
  p->attempt_us = now;
  p->http = http;
  p->refresh = false;
  if (got && got->valid) { *list = *got; p->fails = 0; }
  else if (http == 404) { memset(list, 0, sizeof *list); p->fails = 0; }
  else if (p->fails < 250) p->fails++;
}

/* ---- the choice, per bot ------------------------------------------------------------------- */
typedef struct { uint8_t think; char model[ASK_ARG]; } ask_pref;   /* model "" = Default */
/* What this bot's CURRENT Hermes chat has been told (RAM only; reset by a new chat). `*_known` false
 * = the choice must be sent before the next message; `*_ok` false = Hermes did not take it (note). */
typedef struct {
  uint8_t think_sent; bool think_known, think_ok;
  char model_sent[ASK_ARG]; bool model_known, model_ok;
  char think_note[ASK_NOTE], model_note[ASK_NOTE];
} ask_sess;

static inline void ask_sess_fresh(ask_sess *s) {   /* a new Hermes chat: nothing chosen, nothing refused */
  memset(s, 0, sizeof *s);
  s->think_known = s->model_known = s->think_ok = s->model_ok = true;
}
static inline void ask_pick_think(ask_pref *p, ask_sess *s, unsigned level) {
  if (level >= ASK_THINK_N) return;
  p->think = (uint8_t)level;
  s->think_known = false;   /* picking again (even the same) sends it again: a retry after a refusal */
  s->think_note[0] = 0;
  s->think_ok = true;
}
static inline bool ask_pick_model(ask_pref *p, ask_sess *s, const char *arg) {
  if (arg[0] && !ask_arg_ok(arg)) return false;
  snprintf(p->model, sizeof p->model, "%s", arg);
  s->model_known = false;
  s->model_note[0] = 0;
  s->model_ok = true;
  return true;
}

enum { ASK_CMD_MODEL, ASK_CMD_MODEL_RESET, ASK_CMD_THINK, ASK_CMD_THINK_RESET };
typedef struct { int kind; char text[ASK_ARG + 24]; } ask_cmd;
typedef struct { int n; ask_cmd c[2]; } ask_plan;

/* The one place the typed commands are made. Never --global; /model always carries --session. */
static inline bool ask_cmd_model(const char *arg, char *out, size_t cap) {
  if (!ask_arg_ok(arg)) return false;
  int n = snprintf(out, cap, "/model %s --session", arg);
  return n > 0 && (size_t)n < cap && !strstr(out, "global");
}
static inline bool ask_cmd_think(unsigned level, char *out, size_t cap) {
  if (level < 1 || level >= ASK_THINK_N) return false;
  int n = snprintf(out, cap, "/reasoning %s", ask_think_word[level]);
  return n > 0 && (size_t)n < cap;
}
/* What to send before the next message so Hermes' chat matches the choice: the model first (it may
 * change what Thinking means), then Thinking. Nothing when they already match (and a Default on a
 * fresh chat is nothing: Hermes already runs its own default there). */
static inline ask_plan ask_plan_for(const ask_pref *p, const ask_sess *s) {
  ask_plan out;
  memset(&out, 0, sizeof out);
  if (!s->model_known || strcmp(p->model, s->model_sent)) {
    ask_cmd *c = &out.c[out.n];
    if (p->model[0]) { c->kind = ASK_CMD_MODEL; if (ask_cmd_model(p->model, c->text, sizeof c->text)) out.n++; }
    else if (s->model_known || s->model_sent[0]) { c->kind = ASK_CMD_MODEL_RESET; snprintf(c->text, sizeof c->text, "/model reset"); out.n++; }
  }
  if (!s->think_known || p->think != s->think_sent) {
    ask_cmd *c = &out.c[out.n];
    if (p->think) { c->kind = ASK_CMD_THINK; if (ask_cmd_think(p->think, c->text, sizeof c->text)) out.n++; }
    else if (s->think_known || s->think_sent) { c->kind = ASK_CMD_THINK_RESET; snprintf(c->text, sizeof c->text, "/reasoning reset"); out.n++; }
  }
  return out;
}

/* ---- Hermes' answer to one of those commands ------------------------------------------------ */
enum { ASK_F_OTHER, ASK_F_TURN_START, ASK_F_REPLY, ASK_F_INTERIM, ASK_F_TURN_END, ASK_F_PROMPT, ASK_F_NOTICE, ASK_F_ERROR };
#define ASK_ACK_TEXT 96
#define ASK_ACK_TIMEOUT_US (10LL * 1000 * 1000)
#define ASK_ACK_GRACE_US (700LL * 1000)      /* a reply with no turn around it: wait this long for more */
#define ASK_ACK_END_US (1500LL * 1000)       /* the turn ended with no reply yet: it can follow (as after session.new) */
typedef struct { bool started, ended, got, prompt, error; char text[ASK_ACK_TEXT]; int64_t start_us, last_us, end_us; } ask_ack;
static inline void ask_ack_begin(ask_ack *a, int64_t now) { memset(a, 0, sizeof *a); a->start_us = a->last_us = now; }
/* Feed one frame from the gateway (the text of a reply / notice; NULL for the others). The reply is
 * kept HERE: it is the command's acknowledgement, never a chat reply. */
static inline void ask_ack_feed(ask_ack *a, int kind, const char *text, int64_t now) {
  a->last_us = now;
  switch (kind) {
    case ASK_F_TURN_START: a->started = true; break;
    case ASK_F_TURN_END: a->ended = true; a->end_us = now; break;
    case ASK_F_PROMPT: a->prompt = true; break;
    case ASK_F_ERROR: a->error = true; break;
    case ASK_F_REPLY: case ASK_F_NOTICE:
      if (text && text[0] && !a->got) { snprintf(a->text, sizeof a->text, "%s", text); a->got = true; }
      break;
    default: break;
  }
}
/* Done when Hermes asked a question (the caller answers "no"), erred, ended its turn (and its reply is
 * here or has had ASK_ACK_END_US to follow), or went quiet after a reply; otherwise at the timeout. */
static inline bool ask_ack_done(const ask_ack *a, int64_t now) {
  if (a->prompt || a->error) return true;
  if (a->ended) return a->got || now - a->end_us >= ASK_ACK_END_US;
  if (a->got && !a->started && now - a->last_us >= ASK_ACK_GRACE_US) return true;
  return now - a->start_us >= ASK_ACK_TIMEOUT_US;
}
/* The command got no usable answer in time: the connection is dropped and the message goes out on a new one. */
static inline bool ask_ack_timed_out(const ask_ack *a, int64_t now) {
  return !a->got && !a->prompt && !a->error && now - a->start_us >= ASK_ACK_TIMEOUT_US;
}
/* The gadget frame carrying a command: {"type":"text","id":"ask-N","text":"<command>"}. Commands are built
 * from ask_arg_ok characters only, so nothing needs JSON escaping (and a stray quote is refused). */
static inline bool ask_text_json(unsigned serial, const char *text, char *out, size_t cap) {
  if (!text || !text[0] || strpbrk(text, "\"\\")) return false;
  int n = snprintf(out, cap, "{\"type\":\"text\",\"id\":\"ask-%u\",\"text\":\"%s\"}", serial, text);
  return n > 0 && (size_t)n < cap;
}
/* A gateway frame type -> what it means for a command's answer. A reply flagged interim is progress
 * commentary, not an answer; reply.delta and status are never answers. */
static inline int ask_frame_kind(const char *type, bool interim) {
  if (!strcmp(type, "turn.start")) return ASK_F_TURN_START;
  if (!strcmp(type, "turn.end")) return ASK_F_TURN_END;
  if (!strcmp(type, "reply")) return interim ? ASK_F_INTERIM : ASK_F_REPLY;
  if (!strcmp(type, "notice")) return ASK_F_NOTICE;
  if (!strcmp(type, "prompt")) return ASK_F_PROMPT;
  if (!strcmp(type, "error") || !strcmp(type, "unpaired") || !strcmp(type, "pairing")) return ASK_F_ERROR;
  return ASK_F_OTHER;
}
/* Safe to carry on with the spoken message: Hermes answered and its turn (if it opened one) is over, so
 * nothing of the command can still arrive later and be taken for the reply. */
static inline bool ask_ack_clean(const ask_ack *a) { return a->got && !a->prompt && !a->error && (!a->started || a->ended); }
/* While the spoken message runs: is this frame a late answer to a settings command? Hermes sends answers to
 * whichever connection the board has now, so one can still arrive after the reconnect. Its turn is named after
 * the command's id ("<session>:ask-N", ask_text_json); `waiting` = after a reconnect, our own turn has not started yet, so
 * a reply, a notice ("That question has expired") or a turn's end (some carry no turn) cannot be ours: the only
 * notice about a message itself is a too short one, and voice_samples_ok stops those before the send. */
static inline bool ask_stale_frame(const char *type, const char *turn, bool waiting) {
  const char *id = strrchr(turn, ':');
  if (!strncmp(id ? id + 1 : turn, "ask-", 4)) return true;
  return waiting && (!strcmp(type, "reply") || !strcmp(type, "reply.delta") || !strcmp(type, "notice") || !strcmp(type, "turn.end"));
}
/* A frame of an OLDER spoken message (one the board gave up on: its connection dropped, say) that Hermes still finished:
 * its turn is named after another request id of this board (gw_request_id: 32 hex digits). `joined` = the turn that began
 * on this connection after our message went out: Hermes puts messages that wait together into one turn, named after the
 * first of them, so that one answers ours too. Turns named otherwise ("new", "cancel", none) are never held back. */
static inline bool ask_old_frame(const char *turn, const char *rid, const char *joined) {
  const char *id = strrchr(turn, ':');
  id = id ? id + 1 : turn;
  return strlen(id) == 32 && strspn(id, "0123456789abcdef") == 32 && strcmp(id, rid) && strcmp(id, joined);
}
/* The older turn is over and ours never began (Hermes can also hand a message to the running turn: its "steer" mode):
 * after this long its answer is the only one there will be, and it is shown. */
#define ASK_OLD_GRACE_US (30LL * 1000 * 1000)
static inline bool ask_has(const char *hay, const char *needle) {
  size_t n = strlen(needle);
  for (; *hay; hay++) if (!strncasecmp(hay, needle, n)) return true;
  return false;
}
/* A line of Hermes' words for the screen: the first line, ASCII, cut to fit. */
static inline void ask_line(const char *text, char *out, size_t cap) {
  size_t o = 0;
  while (*text == ' ' || *text == '\n') text++;
  for (; *text && *text != '\n' && o + 1 < cap; text++) out[o++] = (*text >= 32 && *text < 127) ? *text : '?';
  while (o && out[o - 1] == ' ') o--;
  if (*text && *text != '\n' && o >= 4) { out[o - 1] = out[o - 2] = out[o - 3] = '.'; }
  out[o] = 0;
}
/* true = Hermes took it. Otherwise `note` is what Hermes said (or why there is nothing to show):
 * never treated as a success. A reply Hermes words differently (another language) lands here too:
 * the sheet then shows its text instead of a tick. */
static inline bool ask_ack_verdict(int kind, const ask_ack *a, char *note, size_t cap) {
  note[0] = 0;
  if (a->prompt) { snprintf(note, cap, "Needs an OK on the host"); return false; }
  if (!a->got) {
    snprintf(note, cap, a->error ? "Hermes refused it" : "Hermes did not answer");
    return false;
  }
  const char *t = a->text;
  bool ok = false;
  switch (kind) {
    case ASK_CMD_MODEL: ok = ask_has(t, "model switched to"); break;
    case ASK_CMD_MODEL_RESET: ok = ask_has(t, "override cleared") || ask_has(t, "already using"); break;
    case ASK_CMD_THINK: ok = ask_has(t, "reasoning effort set to"); break;
    case ASK_CMD_THINK_RESET: ok = ask_has(t, "override cleared"); break;
    default: break;
  }
  if (!ok) ask_line(t, note, cap);
  if (!ok && !note[0]) snprintf(note, cap, "Hermes did not accept it");
  return ok;
}
/* Record the outcome of one command in the session record (the choice counts as tried either way). */
static inline void ask_sess_record(ask_sess *s, const ask_pref *p, int kind, bool ok, const char *note) {
  if (kind == ASK_CMD_MODEL || kind == ASK_CMD_MODEL_RESET) {
    snprintf(s->model_sent, sizeof s->model_sent, "%s", p->model);
    s->model_known = true; s->model_ok = ok;
    snprintf(s->model_note, sizeof s->model_note, "%s", ok ? "" : note);
  } else {
    s->think_sent = p->think; s->think_known = true; s->think_ok = ok;
    snprintf(s->think_note, sizeof s->think_note, "%s", ok ? "" : note);
  }
}

/* ---- live working steps ------------------------------------------------------------------- */
typedef struct { char s[ASK_STEPS][ASK_STEP_LEN]; uint8_t n; bool live; } ask_steps;
static inline void ask_steps_clear(ask_steps *t) { memset(t, 0, sizeof *t); }
/* Hermes' "status" phrase: the newest is the current step (highlighted); "" ends it (the earlier
 * ones stay as done). The last ASK_STEPS distinct phrases are kept. */
static inline void ask_steps_push(ask_steps *t, const char *phrase) {
  char clean[ASK_STEP_LEN];
  ask_line(phrase ? phrase : "", clean, sizeof clean);
  if (!clean[0]) { t->live = false; return; }
  t->live = true;
  if (t->n && !strcmp(t->s[t->n - 1], clean)) return;
  if (t->n == ASK_STEPS) { memmove(t->s[0], t->s[1], sizeof t->s[0] * (ASK_STEPS - 1)); t->n--; }
  snprintf(t->s[t->n++], ASK_STEP_LEN, "%s", clean);
}

/* ---- NVS: the three choices in one checked blob --------------------------------------------- */
static inline void ask_store_encode(const ask_pref p[BOTS_MAX], unsigned char out[ASK_STORE_SIZE]) {
  memset(out, 0, ASK_STORE_SIZE);
  out[0] = 1;
  for (int i = 0; i < BOTS_MAX; i++) {
    out[1 + i] = p[i].think;
    memcpy(out + 1 + BOTS_MAX + i * ASK_ARG, p[i].model, ASK_ARG - 1);
  }
  uint32_t crc = provision_crc(out, ASK_STORE_SIZE - 4);
  for (int i = 0; i < 4; i++) out[ASK_STORE_SIZE - 4 + i] = (unsigned char)(crc >> (8 * i));
}
/* Anything wrong -> false and `out` all Default. */
static inline bool ask_store_decode(ask_pref out[BOTS_MAX], const unsigned char *f, size_t n) {
  memset(out, 0, sizeof(ask_pref) * BOTS_MAX);
  if (!f || n != ASK_STORE_SIZE || f[0] != 1 || wire_u32(f + n - 4) != provision_crc(f, n - 4)) return false;
  ask_pref d[BOTS_MAX];
  memset(d, 0, sizeof d);
  for (int i = 0; i < BOTS_MAX; i++) {
    const unsigned char *m = f + 1 + BOTS_MAX + i * ASK_ARG;
    if (f[1 + i] >= ASK_THINK_N || m[ASK_ARG - 1]) return false;
    d[i].think = f[1 + i];
    memcpy(d[i].model, m, ASK_ARG - 1);
    if (d[i].model[0] && !ask_arg_ok(d[i].model)) return false;
  }
  memcpy(out, d, sizeof d);
  return true;
}
