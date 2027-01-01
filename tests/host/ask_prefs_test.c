/* The Ask settings: which typed commands go to Hermes and when, how Hermes' answer is judged, the WBM1 model
 * list, the saved choice, the live steps, and when the model list is polled. Pure data: no display. */
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include "ask_prefs.h"

/* ---- the model argument ---------------------------------------------------------------------- */
static void arguments(void) {
  const char *good[] = {"model-a", "vendor/model:1.5", "m --provider acme", "a@b+c=d", "x1 --provider y.z"};
  const char *bad[] = {"", "x --global", "x --session", "x --once", "--provider p", "reset", "Reset", "x  y", " x", "x ", "a b c d e",
                       "x;y", "x\"y", "x\\y", "x\ny", "-x", "x --provider p --global", "x --provider", "x --provider --provider", "x --provider --provider p", "x --provider p --provider", "x --Global", "x $(y)", "x`y`", "x|y", "x&y"};
  for (size_t i = 0; i < sizeof good / sizeof good[0]; i++) assert(ask_arg_ok(good[i]));
  for (size_t i = 0; i < sizeof bad / sizeof bad[0]; i++) if (ask_arg_ok(bad[i])) { fprintf(stderr, "accepted [%s]\n", bad[i]); exit(1); }
  char long_arg[80];
  memset(long_arg, 'a', sizeof long_arg - 1); long_arg[ASK_ARG] = 0;
  assert(!ask_arg_ok(long_arg));
  long_arg[ASK_ARG - 1] = 0;
  assert(ask_arg_ok(long_arg));
  assert(!ask_arg_ok(NULL));
  puts("arguments: plain words only, --provider the only flag, never --global/--session/--once/reset");
}

/* ---- the commands, and when they are sent -------------------------------------------------------- */
static void check_plan(ask_plan p, int n, const char *a, const char *b) {
  if (p.n != n) { fprintf(stderr, "plan has %d commands, want %d (first [%s])\n", p.n, n, p.n ? p.c[0].text : ""); exit(1); }
  if (n > 0) assert(!strcmp(p.c[0].text, a));
  if (n > 1) assert(!strcmp(p.c[1].text, b));
  for (int i = 0; i < p.n; i++) {
    assert(!strstr(p.c[i].text, "global") && !strstr(p.c[i].text, "--once"));
    if (p.c[i].kind == ASK_CMD_MODEL) assert(strstr(p.c[i].text, " --session") && !strncmp(p.c[i].text, "/model ", 7));
  }
}
static void commands_and_order(void) {
  ask_pref p = {0};
  ask_sess s;
  ask_sess_fresh(&s);
  /* A fresh chat with everything on Default sends nothing: Hermes already runs its own defaults. */
  check_plan(ask_plan_for(&p, &s), 0, NULL, NULL);
  /* A choice: model first, then Thinking; the model always carries --session. */
  ask_pick_think(&p, &s, 3);
  assert(ask_pick_model(&p, &s, "vendor/deep-model --provider acme"));
  check_plan(ask_plan_for(&p, &s), 2, "/model vendor/deep-model --provider acme --session", "/reasoning ultra");
  /* Once Hermes answered both, nothing is sent again in this chat. */
  ask_plan pl = ask_plan_for(&p, &s);
  for (int i = 0; i < pl.n; i++) ask_sess_record(&s, &p, pl.c[i].kind, true, "");
  check_plan(ask_plan_for(&p, &s), 0, NULL, NULL);
  /* Choosing the same thing again re-sends it (the way to retry), but only that. */
  ask_pick_think(&p, &s, 3);
  check_plan(ask_plan_for(&p, &s), 1, "/reasoning ultra", NULL);
  /* A new chat starts fresh in Hermes: the choice is sent again, in the same order. */
  ask_sess_fresh(&s);
  check_plan(ask_plan_for(&p, &s), 2, "/model vendor/deep-model --provider acme --session", "/reasoning ultra");
  /* Every level has its own word. */
  const char *want[] = {"", "/reasoning medium", "/reasoning high", "/reasoning ultra", "/reasoning max"};
  for (unsigned lv = 1; lv < ASK_THINK_N; lv++) {
    ask_pref q = {0}; ask_sess t; ask_sess_fresh(&t);
    ask_pick_think(&q, &t, lv);
    check_plan(ask_plan_for(&q, &t), 1, want[lv], NULL);
  }
  assert(!strcmp(ask_think_label[0], "Default") && !strcmp(ask_think_label[1], "Medium") && !strcmp(ask_think_label[2], "High") &&
         !strcmp(ask_think_label[3], "Ultra") && !strcmp(ask_think_label[4], "Max"));
  /* Taking a choice back inside the same chat uses the documented reset forms, not a guessed level. */
  ask_pick_think(&p, &s, 0);
  ask_pick_model(&p, &s, "");
  for (int round = 0; round < 2; round++) {
    ask_sess u; ask_pref was = {.think = 4}; strcpy(was.model, "m1");
    ask_sess_fresh(&u);
    ask_plan first = ask_plan_for(&was, &u);
    for (int i = 0; i < first.n; i++) ask_sess_record(&u, &was, first.c[i].kind, true, "");
    ask_pick_think(&was, &u, 0); ask_pick_model(&was, &u, "");
    check_plan(ask_plan_for(&was, &u), 2, "/model reset", "/reasoning reset");
  }
  /* Invalid arguments never make a command. */
  char out[80];
  assert(!ask_cmd_model("x --global", out, sizeof out) && !ask_cmd_model("reset", out, sizeof out));
  assert(!ask_cmd_think(0, out, sizeof out) && !ask_cmd_think(9, out, sizeof out));
  ask_pref bad = {0}; ask_sess t; ask_sess_fresh(&t);
  assert(!ask_pick_model(&bad, &t, "x --global") && !bad.model[0]);
  puts("commands: model then thinking, --session always, never --global, again after a new chat, reset forms only to take a choice back");
}
/* The JSON frame the board sends is the stock gadget text message. */
static void json_frame(void) {
  char out[200];
  assert(ask_text_json(7, "/reasoning high", out, sizeof out));
  assert(!strcmp(out, "{\"type\":\"text\",\"id\":\"ask-7\",\"text\":\"/reasoning high\"}"));
  assert(!ask_text_json(1, "a\"b", out, sizeof out) && !ask_text_json(1, "", out, sizeof out) && !ask_text_json(1, "x", out, 10));
  puts("frame: {\"type\":\"text\",\"id\":\"ask-N\",\"text\":\"<command>\"}");
}

/* ---- Hermes' answer ---------------------------------------------------------------------------- */
static bool judge(int kind, const char *reply, bool prompt, bool error, char *note) {
  ask_ack a;
  ask_ack_begin(&a, 0);
  ask_ack_feed(&a, ASK_F_TURN_START, NULL, 10);
  if (prompt) ask_ack_feed(&a, ASK_F_PROMPT, NULL, 20);
  if (error) ask_ack_feed(&a, ASK_F_ERROR, NULL, 20);
  if (reply) ask_ack_feed(&a, ASK_F_REPLY, reply, 30);
  ask_ack_feed(&a, ASK_F_TURN_END, NULL, 40);
  return ask_ack_verdict(kind, &a, note, ASK_NOTE);
}
static void answers(void) {
  char note[ASK_NOTE];
  assert(judge(ASK_CMD_MODEL, "Model switched to model-x\nProvider: acme\n(session only - add --global to persist)", false, false, note) && !note[0]);
  assert(judge(ASK_CMD_THINK, "Reasoning effort set to 'high' (session)", false, false, note));
  assert(judge(ASK_CMD_MODEL_RESET, "Session model override cleared - now using m (the channel/global default).", false, false, note));
  assert(judge(ASK_CMD_MODEL_RESET, "No session model override is active - already using m (the channel/global default).", false, false, note));
  assert(judge(ASK_CMD_THINK_RESET, "Session reasoning override cleared; falling back to global config.", false, false, note));
  /* A refusal or an error text is shown as it is and is not a success. */
  assert(!judge(ASK_CMD_MODEL, "Error: Model 'nope' not found for provider acme", false, false, note));
  assert(!strncmp(note, "Error: Model 'nope' not found", 29));
  assert(!judge(ASK_CMD_MODEL, "Model switch to x failed (timeout); staying on y.", false, false, note) && strstr(note, "failed"));
  assert(!judge(ASK_CMD_THINK, "Unknown reasoning level 'turbo'. Valid levels: none, minimal, low, medium, high, xhigh", false, false, note) && strstr(note, "Unknown"));
  assert(!judge(ASK_CMD_MODEL, "Switch cancelled.", false, false, note));
  /* A confirmation prompt is declined by the board and said plainly; nothing answered is not a success either. */
  assert(!judge(ASK_CMD_MODEL, NULL, true, false, note) && !strcmp(note, "Needs an OK on the host"));
  assert(!judge(ASK_CMD_MODEL, NULL, false, false, note) && !strcmp(note, "Hermes did not answer"));
  assert(!judge(ASK_CMD_MODEL, NULL, false, true, note) && !strcmp(note, "Hermes refused it"));
  /* A long line is cut to the note size, ASCII only. */
  char longline[300];
  memset(longline, 'w', sizeof longline - 1); longline[sizeof longline - 1] = 0;
  assert(!judge(ASK_CMD_MODEL, longline, false, false, note) && strlen(note) < ASK_NOTE && !strcmp(note + strlen(note) - 3, "..."));
  assert(!judge(ASK_CMD_MODEL, "caf\xc3\xa9 is not a model", false, false, note));
  for (const char *c = note; *c; c++) assert((unsigned char)*c >= 32 && (unsigned char)*c < 127);
  puts("answers: success only on Hermes' own confirmation; refusals, errors, prompts and silence are shown, never ticked");
}
static void answer_timing(void) {
  ask_ack a;
  /* Reply and turn end: done at the turn end. */
  ask_ack_begin(&a, 0);
  assert(!ask_ack_done(&a, 1000));
  ask_ack_feed(&a, ASK_F_TURN_START, NULL, 100);
  ask_ack_feed(&a, ASK_F_REPLY, "Reasoning effort set to 'high'", 200);
  assert(!ask_ack_done(&a, 300));
  ask_ack_feed(&a, ASK_F_TURN_END, NULL, 400);
  assert(ask_ack_done(&a, 400) && ask_ack_clean(&a));
  /* A turn that ended before its reply: wait for it (as after session.new), then give up. */
  ask_ack_begin(&a, 0);
  ask_ack_feed(&a, ASK_F_TURN_START, NULL, 100);
  ask_ack_feed(&a, ASK_F_TURN_END, NULL, 200);
  assert(!ask_ack_done(&a, 200 + ASK_ACK_END_US - 1) && ask_ack_done(&a, 200 + ASK_ACK_END_US) && !ask_ack_clean(&a));
  /* A reply with no turn around it: done after a quiet moment. */
  ask_ack_begin(&a, 0);
  ask_ack_feed(&a, ASK_F_REPLY, "x", 100);
  assert(!ask_ack_done(&a, 100 + ASK_ACK_GRACE_US - 1) && ask_ack_done(&a, 100 + ASK_ACK_GRACE_US));
  /* Interim commentary, deltas and statuses are never the answer. */
  ask_ack_begin(&a, 0);
  ask_ack_feed(&a, ASK_F_INTERIM, "thinking about it", 10);
  ask_ack_feed(&a, ASK_F_OTHER, NULL, 20);
  assert(!a.got);
  assert(ask_frame_kind("reply", true) == ASK_F_INTERIM && ask_frame_kind("reply", false) == ASK_F_REPLY &&
         ask_frame_kind("status", false) == ASK_F_OTHER && ask_frame_kind("reply.delta", false) == ASK_F_OTHER &&
         ask_frame_kind("notice", false) == ASK_F_NOTICE && ask_frame_kind("turn.end", false) == ASK_F_TURN_END);
  /* Nothing at all: the timeout, and the connection is dropped. */
  assert(!ask_ack_done(&a, ASK_ACK_TIMEOUT_US - 1) && ask_ack_done(&a, ASK_ACK_TIMEOUT_US) && ask_ack_timed_out(&a, ASK_ACK_TIMEOUT_US));
  puts("timing: wait for the reply and the turn end, give up at 10 s, interim/status frames never answer");
}
static void sess_records(void) {
  ask_pref p = {.think = 2}; strcpy(p.model, "m");
  ask_sess s; ask_sess_fresh(&s);
  ask_pick_think(&p, &s, 2); ask_pick_model(&p, &s, "m");
  ask_sess_record(&s, &p, ASK_CMD_THINK, false, "Unknown reasoning level");
  ask_sess_record(&s, &p, ASK_CMD_MODEL, true, "");
  assert(s.think_known && !s.think_ok && !strcmp(s.think_note, "Unknown reasoning level") && s.model_ok && !s.model_note[0]);
  /* A refused choice is not re-sent with every message, only when picked again; a new chat clears the note. */
  check_plan(ask_plan_for(&p, &s), 0, NULL, NULL);
  ask_pick_think(&p, &s, 2);
  assert(s.think_ok && !s.think_note[0]);
  check_plan(ask_plan_for(&p, &s), 1, "/reasoning high", NULL);
  ask_sess_record(&s, &p, ASK_CMD_THINK, false, "refused");
  ask_sess_fresh(&s);
  assert(!s.think_note[0] && s.think_ok);
  puts("session record: a refusal is kept for the bot's page, not re-sent by itself, cleared by a new chat");
}

/* ---- WBM1 ---------------------------------------------------------------------------------------- */
static void put32(unsigned char *p, uint32_t v) { for (int i = 0; i < 4; i++) p[i] = (unsigned char)(v >> (8 * i)); }
static void make_frame(unsigned char f[ASK_MODELS_FRAME_SIZE]) {
  memset(f, 0, ASK_MODELS_FRAME_SIZE);
  memcpy(f, "WBM1", 4); f[4] = 1; f[5] = 2;
  unsigned char *p = f + 8;
  memcpy(p, "helper", 6); p[12] = 2;
  memcpy(p + 16, "Fast", 4); memcpy(p + 16 + ASK_NAME, "vendor/fast", 11);
  memcpy(p + 16 + ASK_MODELS_ENTRY, "Deep", 4); memcpy(p + 16 + ASK_MODELS_ENTRY + ASK_NAME, "deep --provider acme", 20);
  p += ASK_MODELS_BOT;
  memcpy(p, "coding", 6); p[12] = 1;
  memcpy(p + 16, "Code", 4); memcpy(p + 16 + ASK_NAME, "code-1", 6);
  put32(f + ASK_MODELS_FRAME_SIZE - 4, provision_crc(f, ASK_MODELS_FRAME_SIZE - 4));
}
static void seal(unsigned char *f) { put32(f + ASK_MODELS_FRAME_SIZE - 4, provision_crc(f, ASK_MODELS_FRAME_SIZE - 4)); }
static void wbm1(void) {
  assert(ASK_MODELS_FRAME_SIZE == 1020 && ASK_MODELS_BOT == 336 && ASK_MODELS_ENTRY == 64);
  unsigned char f[ASK_MODELS_FRAME_SIZE];
  ask_models m;
  make_frame(f);
  assert(ask_models_decode(&m, f, sizeof f) && m.valid && m.count == 2);
  const ask_bot_models *h = ask_models_for(&m, "helper");
  assert(h && h->n == 2 && !strcmp(h->m[0].name, "Fast") && !strcmp(h->m[1].arg, "deep --provider acme"));
  assert(ask_models_for(&m, "coding")->n == 1 && !ask_models_for(&m, "atlas") && !ask_models_for(&m, "") && !ask_models_for(NULL, "helper"));
  /* An empty list (the default) is a valid frame with no bots. */
  unsigned char e[ASK_MODELS_FRAME_SIZE];
  memset(e, 0, sizeof e); memcpy(e, "WBM1", 4); e[4] = 1; seal(e);
  assert(ask_models_decode(&m, e, sizeof e) && m.count == 0 && !ask_models_for(&m, "helper"));
  /* Every kind of damage is refused, and the previous list survives. */
  ask_models keep = m;
  struct { int off; unsigned char val; const char *why; } damage[] = {
    {0, 'X', "magic"}, {4, 2, "version"}, {5, 4, "count"}, {6, 1, "reserved"}, {8 + 12, 6, "model count"}, {8 + 13, 1, "reserved"},
    {8 + 16 + 1, 0, "text after NUL"}, {8 + 16 + ASK_NAME + 3, '"', "quote in argument"}, {8 + 16 + ASK_NAME, '-', "argument starts with a dash"},
    {8 + 336 * 2, 'z', "unused bot slot"}, {8 + 16 + 2 * ASK_MODELS_ENTRY, 'x', "unused model slot"}, {8, 'H', "uppercase id"},
  };
  for (size_t i = 0; i < sizeof damage / sizeof damage[0]; i++) {
    unsigned char d[ASK_MODELS_FRAME_SIZE];
    make_frame(d); d[damage[i].off] = damage[i].val; seal(d);
    if (ask_models_decode(&m, d, sizeof d)) { fprintf(stderr, "accepted damage: %s\n", damage[i].why); exit(1); }
    assert(!memcmp(&m, &keep, sizeof m));
  }
  { unsigned char d[ASK_MODELS_FRAME_SIZE]; make_frame(d); d[500] ^= 1; assert(!ask_models_decode(&m, d, sizeof d)); }   /* CRC */
  { unsigned char d[ASK_MODELS_FRAME_SIZE]; make_frame(d); assert(!ask_models_decode(&m, d, sizeof d - 1) && !ask_models_decode(&m, d, 0) && !ask_models_decode(&m, NULL, 0)); }
  /* A flag that would change the user's defaults is not an argument, even if the bridge sent it. */
  { unsigned char d[ASK_MODELS_FRAME_SIZE]; make_frame(d); memcpy(d + 8 + 16 + ASK_NAME, "x --global", 10); d[8 + 16 + ASK_NAME + 10] = 0; seal(d); assert(!ask_models_decode(&m, d, sizeof d)); }
  /* Duplicate bot ids. */
  { unsigned char d[ASK_MODELS_FRAME_SIZE]; make_frame(d); memcpy(d + 8 + ASK_MODELS_BOT, "helper", 6); seal(d); assert(!ask_models_decode(&m, d, sizeof d)); }
  puts("WBM1: strict decode, fail-closed, empty list valid, --global refused even from the bridge");
}
static void model_polling(void) {
  ask_models_poll p = {0};
  ask_models list, got;
  memset(&list, 0, sizeof list); memset(&got, 0, sizeof got);
  int64_t now = 1000;
  assert(!ask_models_due(&p, false, false, now) && !ask_models_due(&p, true, true, now) && ask_models_due(&p, true, false, now));
  unsigned char f[ASK_MODELS_FRAME_SIZE]; make_frame(f); assert(ask_models_decode(&got, f, sizeof f));
  ask_models_result(&p, &list, &got, 200, now);
  assert(list.valid && list.count == 2 && !ask_models_due(&p, true, false, now + 1000000));
  assert(ask_models_due(&p, true, false, now + ASK_MODELS_RETRY_US));
  /* Opening a bot's page asks sooner (not at once, not in a storm). */
  p.refresh = true;
  assert(!ask_models_due(&p, true, false, now + 29 * 1000000LL) && ask_models_due(&p, true, false, now + 30 * 1000000LL));
  /* A failed poll keeps the last list and retries at the failure pace. */
  ask_models none; memset(&none, 0, sizeof none);
  ask_models_result(&p, &list, &none, 0, now + 40 * 1000000LL);
  assert(list.valid && p.fails == 1 && !ask_models_due(&p, true, false, now + 99 * 1000000LL) && ask_models_due(&p, true, false, now + 100 * 1000000LL));
  /* A bridge without the route (404): no models, no failure, slow retry; and a bad frame (200 but invalid) is a failure. */
  ask_models_result(&p, &list, &none, 404, now + 200 * 1000000LL);
  assert(!list.valid && !ask_models_for(&list, "helper") && p.fails == 0 && p.http == 404);
  assert(!ask_models_due(&p, true, false, now + 300 * 1000000LL) && ask_models_due(&p, true, false, now + 200 * 1000000LL + ASK_MODELS_RETRY_US));
  ask_models_result(&p, &list, &none, 200, now + 600 * 1000000LL);
  assert(p.fails == 1);
  puts("polling: first at once, then slowly; sooner when a bot's page opens; 404 = no models; failures keep the last list");
}

/* ---- the saved choice ----------------------------------------------------------------------------- */
static void store(void) {
  ask_pref p[BOTS_MAX] = {{0}}, q[BOTS_MAX];
  p[0].think = 3; strcpy(p[0].model, "vendor/x --provider acme"); p[2].think = 4;
  unsigned char blob[ASK_STORE_SIZE];
  ask_store_encode(p, blob);
  assert(ask_store_decode(q, blob, sizeof blob) && !memcmp(p, q, sizeof p));
  /* Absent or damaged: every bot on Default, never a half-read choice. */
  assert(!ask_store_decode(q, NULL, 0));
  for (int i = 0; i < BOTS_MAX; i++) assert(!q[i].think && !q[i].model[0]);
  unsigned char d[ASK_STORE_SIZE];
  memcpy(d, blob, sizeof d); d[1] ^= 1;
  assert(!ask_store_decode(q, d, sizeof d) && !q[0].think && !q[0].model[0]);
  memcpy(d, blob, sizeof d); d[1] = 9; put32(d + ASK_STORE_SIZE - 4, provision_crc(d, ASK_STORE_SIZE - 4));
  assert(!ask_store_decode(q, d, sizeof d));
  memcpy(d, blob, sizeof d); memcpy(d + 1 + BOTS_MAX, "x --global", 11); put32(d + ASK_STORE_SIZE - 4, provision_crc(d, ASK_STORE_SIZE - 4));
  assert(!ask_store_decode(q, d, sizeof d) && !q[0].model[0]);
  assert(!ask_store_decode(q, blob, sizeof blob - 1));
  /* Whose choice it is: every name must be one a bot can have, and no two places the same one. A wrong one costs all the choices, not one of them. */
  strcpy(p[0].bot, "helper"); strcpy(p[1].bot, "atlas");
  ask_store_encode(p, blob);
  assert(ask_store_decode(q, blob, sizeof blob) && !memcmp(p, q, sizeof p) && !strcmp(q[1].bot, "atlas") && !q[2].bot[0]);
  char full[BOTS_TEXT]; memset(full, 'a', sizeof full);   /* no end */
  const struct { int place; const char *bytes; size_t n; } bad[] = {{1, "helper", 7}, {0, "Bad Id", 7}, {0, "default", 8}, {2, full, sizeof full}};
  for (size_t k = 0; k < sizeof bad / sizeof *bad; k++) {
    memcpy(d, blob, sizeof d); memcpy(d + ASK_STORE_V1 - 4 + bad[k].place * BOTS_TEXT, bad[k].bytes, bad[k].n);
    put32(d + sizeof d - 4, provision_crc(d, sizeof d - 4)); memset(q, 7, sizeof q);
    assert(!ask_store_decode(q, d, sizeof d));
    for (int i = 0; i < BOTS_MAX; i++) assert(!q[i].think && !q[i].model[0] && !q[i].bot[0]);
  }
  /* The older blob has no names, and only its own size; neither passes for the other. */
  unsigned char v1[ASK_STORE_V1];
  memcpy(v1, blob, sizeof v1 - 4); v1[0] = 1; put32(v1 + sizeof v1 - 4, provision_crc(v1, sizeof v1 - 4));
  assert(ask_store_decode(q, v1, sizeof v1) && q[0].think == 3 && q[2].think == 4 && !strcmp(q[0].model, p[0].model) && !q[0].bot[0] && !q[1].bot[0]);
  v1[0] = 2; put32(v1 + sizeof v1 - 4, provision_crc(v1, sizeof v1 - 4));
  assert(!ask_store_decode(q, v1, sizeof v1));
  memcpy(d, blob, sizeof d); d[0] = 1; put32(d + sizeof d - 4, provision_crc(d, sizeof d - 4));
  assert(!ask_store_decode(q, d, sizeof d));
  puts("store: round trip; absent, damaged or hostile data, or a name no bot can have -> every bot on Default; the older blob has no names");
}

/* ---- live steps ---------------------------------------------------------------------------------- */
static void steps(void) {
  ask_steps t;
  ask_steps_clear(&t);
  ask_steps_push(&t, "Reading the file");
  ask_steps_push(&t, "Reading the file");     /* a repeat is not a new step */
  assert(t.n == 1 && t.live);
  ask_steps_push(&t, "Searching the web");
  ask_steps_push(&t, "Running tests");
  ask_steps_push(&t, "Writing the answer");   /* only the last three are kept */
  assert(t.n == 3 && !strcmp(t.s[0], "Searching the web") && !strcmp(t.s[2], "Writing the answer") && t.live);
  ask_steps_push(&t, "");                      /* the phrase ended: the earlier steps stay, none is current */
  assert(t.n == 3 && !t.live);
  ask_steps_push(&t, "A very long phrase from Hermes that does not fit on one line of the card at all");
  assert(strlen(t.s[2]) < ASK_STEP_LEN && !strcmp(t.s[2] + strlen(t.s[2]) - 3, "..."));
  ask_steps_push(&t, "caf\xc3\xa9");
  for (const char *c = t.s[2]; *c; c++) assert((unsigned char)*c >= 32 && (unsigned char)*c < 127);
  ask_steps_clear(&t);
  assert(!t.n && !t.live);
  puts("steps: the last three distinct phrases, newest current, cut and ASCII");
}

int main(void) {
  arguments();
  commands_and_order();
  json_frame();
  answers();
  answer_timing();
  sess_records();
  wbm1();
  model_polling();
  store();
  steps();
  puts("ask prefs: PASS");
  return 0;
}
