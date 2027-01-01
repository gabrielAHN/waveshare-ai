/* The Ask page under anything that can happen to it, in any order: holds, swipes, pulls and taps that begin and end anywhere,
 * answers that come at any time, Stop, bots hidden and shown, a list of bots that changes, pages painted while all that goes
 * on, a clock that jumps. After every step: what a bot shows was said to it or by it, nothing it was told is lost unless a new
 * chat was pulled, only a hold records, every hold does, and for the bot that was pressed, and the page comes to rest.
 *   ask_page_events_test [seed] [steps]      one long run instead of the short ones */
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include "home_render.h"

#define WHO 5                                    /* bot-a .. bot-e */
#define TAGS 400
static home_ui ui, screen;
#define H ui.helper
static int64_t now;
static uint32_t rs;
static long step;
static uint32_t rnd(void) { rs ^= rs << 13; rs ^= rs >> 17; rs ^= rs << 5; return rs; }
static int rr(int n) { return (int)(rnd() % (unsigned)n); }
static struct { long records, holds, sends, answers, renders, swipes, news, lists, waits, leaves, rests; } n_;
static int who(int place) { return H.pref[place].bot[0] ? H.pref[place].bot[4] - 'a' : -1; }
static int open_one(void) { return who(H.bot); }
#define FAIL(...) do { \
  fprintf(stderr, "step %ld: ", step); fprintf(stderr, __VA_ARGS__); \
  fprintf(stderr, "\n  bot %d (%c) of %d shown %u state %d chat %d move %d at %.1f touching %d swiping %d pulling %d holding %d busy %d scroll %d\n", H.bot, 'a' + open_one(), H.nbots, H.shown, \
          (int)H.state, H.chat, (int)H.move.phase, (double)H.move.at, H.touching, H.swiping, H.pulling, H.holding, H.net_busy, H.scroll_max); \
  abort(); } while (0)

/* ---- what every bot must still show --------------------------------------------------------------- */
static char tag[WHO][TAGS][24]; static int tags[WHO];
static void note(int bot, const char *what) { assert(bot >= 0 && tags[bot] < TAGS); snprintf(tag[bot][tags[bot]++], 24, "%s", what); }
static int pulled = -1; static int64_t pulled_at;   /* a pull that was let go: this bot's chat may be a new one */
static const char *text_of(int place) {
  static char out[HELPER_LOG_MAX + 4 * VOICE_TEXT_MAX];
  const bool open = place == H.bot; const helper_memo *m = &H.memo[place]; const helper_log *l = open ? &H.log : &m->log;
  size_t n = 0;
  for (size_t k = 0; k < l->used && n + 2 < sizeof out; k++) out[n++] = l->data[k] ? l->data[k] : '|';
  snprintf(out + n, sizeof out - n, "|%s|%s|%s", open ? H.transcript : m->transcript, open ? H.reply : m->reply, open ? H.note : m->note);
  return out;
}
static void check(void) {
  bool here[WHO] = {0};
  for (int i = 0; i < HELPER_BOTS; i++) {
    const int bot = who(i); const char *text = text_of(i);
    if (bot >= 0) { assert(!here[bot]); here[bot] = true; }
    for (int j = 0; j < WHO; j++) {
      const char mark[] = {'<', (char)('a' + j), ':', 0};
      if (j != bot && strstr(text, mark)) FAIL("the chat of bot %c holds words of bot %c: %.200s", bot < 0 ? '-' : 'a' + bot, 'a' + j, text);
    }
    for (int k = 0; bot >= 0 && k < tags[bot]; k++) if (!strstr(text, tag[bot][k])) {
      if (pulled != bot) FAIL("bot %c lost %s: %.200s", 'a' + bot, tag[bot][k], text);
      tags[bot] = 0; pulled = -1; n_.news++;
    }
  }
  for (int i = 0; i < ui.bots.data.count; i++) assert(here[ui.bots.data.b[i].id[4] - 'a'] && who(i) == ui.bots.data.b[i].id[4] - 'a');
  for (int j = 0; j < WHO; j++) if (!here[j]) tags[j] = 0;   /* off the list, and its place was needed */
  if (H.bot < 0 || H.bot >= H.nbots || H.nbots != ui.bots.data.count) FAIL("the open bot is not on the list");
  if (H.move.phase > ASK_ARRIVE || !isfinite(H.move.at) || fabsf(H.move.at) > 2000) FAIL("the page is nowhere");
}

/* ---- the list of bots, and which of them show ------------------------------------------------------ */
static void sync(void) { const unsigned char block = H.block; home_bots_sync(&ui, now); H.block = block; }
static void new_list(void) {
  bots_data d; memset(&d, 0, sizeof d); d.valid = true; d.received_us = now;
  const int n = 1 + rr(BOTS_MAX);
  while (d.count < n) {
    char id[BOTS_TEXT]; snprintf(id, sizeof id, "bot-%c", 'a' + rr(WHO)); bool twice = false;
    for (int i = 0; i < d.count; i++) twice = twice || !strcmp(d.b[i].id, id);
    if (!twice) { snprintf(d.b[d.count].id, BOTS_TEXT, "%s", id); d.b[d.count++].available = true; }
  }
  const int open = open_one();
  if (home_bots_take(&ui, &d)) { n_.lists++; bool still = false; for (int i = 0; i < d.count; i++) still = still || d.b[i].id[4] - 'a' == open; if (still && open_one() != open && !H.shown) FAIL("another bot opened"); }
  else n_.waits++;
  sync();
}
static void hide_some(void) {
  memset(&ui.bots_off, 0, sizeof ui.bots_off);
  for (int i = 0; i < ui.bots.data.count; i++) if (rr(2)) bots_show(&ui.bots_off, &ui.bots, i, false);
  sync();
}

/* ---- the owner: paints a copy, and tells how far that chat scrolls when it is done -------------------- */
static bool painting; static int seen = -1, seen_extent;   /* the picture on the panel: whose chat, how far it scrolls */
static void paint_begins(void) { screen = ui; painting = true; }
static void paint_ends(void) {
  static uint16_t *px; static int turn;
  if (!painting) return;
  if (!px) px = malloc(SPARKLES_PIXELS * 2);
  theme_use(turn & 1 ? THEME_DARK : THEME_LIGHT, turn / 2 % 5); turn++;
  screen.page = HELPER; screen.live_now_us = now; helper_render(&screen.helper, px);
  helper_measured(&H, &screen.helper, helper_scroll_extent);
  const helper_view *v = &screen.helper; seen = v->pref[v->bot].bot[0] ? v->pref[v->bot].bot[4] - 'a' : -1; seen_extent = helper_scroll_extent;
  painting = false; n_.renders++;
}

/* ---- the voice task (helper_voice.c), as the page sees it ------------------------------------------- */
static struct { bool recording; enum { REST, SENT, RUNS, OVER } phase; int bot, serial, steps; char id[33]; int64_t next; } w;
static void answer(unsigned status, const char *said, const char *text) {
  voice_command c; memset(&c, 0, sizeof c); c.status = status; memcpy(c.id, w.id, sizeof c.id);
  snprintf(c.transcript, sizeof c.transcript, "%s", said); snprintf(c.text, sizeof c.text, "%s", text);
  const bool takes = !helper_terminal(H.state) && H.state != HV_IDLE && H.state != HV_LISTENING;
  if (takes && open_one() != w.bot) FAIL("an answer for bot %c comes to the page of another", 'a' + w.bot);
  helper_apply(&H, &c);
}
static void worker(void) {
  if (H.want_record) { H.want_record = H.want_cancel = false; w.recording = true; n_.records++; }
  if (w.recording) {
    if (H.state == HV_LISTENING) { H.level_milli = (unsigned)(rr(4) ? 80 + rr(900) : rr(3000)); return; }
    const bool send = H.want_send; w.recording = H.want_send = H.want_cancel = false;
    if (send) { H.net_busy = true; w.bot = open_one(); w.phase = SENT; w.serial++; w.steps = 0; snprintf(w.id, sizeof w.id, "%032x", (unsigned)w.serial); w.next = now + 1000 * (1 + rr(800)); n_.sends++; }
    return;
  }
  if (H.want_send && w.phase == REST) { H.want_send = false; if (!helper_terminal(H.state)) helper_fail(&H, "Recording too short"); return; }
  H.want_cancel = false;
  if (w.phase == REST || now < w.next) return;
  char said[24], text[40]; snprintf(said, sizeof said, "<%c:u%d>", 'a' + w.bot, w.serial); snprintf(text, sizeof text, "<%c:b%d> reply", 'a' + w.bot, w.serial);
  const bool stop = H.want_stop; H.want_stop = false;
  const bool left = helper_terminal(H.state) || H.state == HV_LISTENING;
  if (w.phase == OVER) { H.net_busy = false; w.phase = REST; }
  else if (left) w.phase = OVER;
  else if (w.phase == SENT) { memcpy(H.id, w.id, sizeof H.id); answer(VOICE_TRANSCRIBING, "", ""); helper_sent(&H); w.phase = RUNS; }
  else if (stop || H.state == HV_STOPPING) {
    answer(rr(2) ? VOICE_INTERRUPTED : VOICE_STOPPING, said, ""); if (H.state == HV_STOPPING) answer(VOICE_INTERRUPTED, said, "");
    if (strstr(H.transcript, said)) note(w.bot, said);
    w.phase = OVER;
  } else switch (rr(10)) {
    case 0: case 1: case 2: case 3: {
      static const char *const doing[] = {"", "x", "Searching the web for the answer to your question right now", "AAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAA", "\xc3\xa9t\xc3\xa9 \xe2\x9c\x93 caf\xc3\xa9"};
      const char *d = doing[rr(5)]; helper_note(&H, d); ask_steps_push(&H.steps, d); answer(VOICE_RUNNING, w.steps++ ? said : "", ""); break; }
    case 4: case 5: case 6: case 7: {
      static char much[VOICE_TEXT_MAX]; snprintf(much, sizeof much, "%s", text);
      if (rr(3) == 0) for (int i = 0; i < 30; i++) strncat(much, " and another line of it", sizeof much - strlen(much) - 1);   /* a chat that scrolls */
      answer(VOICE_DONE, said, much); if (strstr(H.reply, text)) { note(w.bot, said); text[strlen(text) - 6] = 0; note(w.bot, text); n_.answers++; } w.phase = OVER; break; }
    case 8: answer(VOICE_ERROR, said, rr(2) ? "" : "Hermes connection lost with a very long message that goes on and on"); if (strstr(H.transcript, said)) note(w.bot, said); w.phase = OVER; break;
    default: answer(VOICE_RUNNING, said, "<partial>");
  }
  w.next = now + 1000 * (1 + rr(rr(4) ? 300 : 3000));
}

/* ---- time and the finger ------------------------------------------------------------------------------ */
static void passes(void) {
  static const int us[] = {0, 1000, 60000, 1000000, 10000, 10000, 10000, 10000, 10000, 10000, 10000, 10000};
  now += rr(600) ? us[rr(12)] : 20000000;                /* now and then it jumps, */
  if (!rr(400)) now -= rr(3000) * 1000;                  /* or goes back */
  if (now < 1) now = 1;
  worker();
  if (!rr(4)) { if (painting) paint_ends(); else paint_begins(); }
}
static struct { int x, y, far, bot; int64_t since; bool on_him, held; } f;   /* held: a hold that has to record, for this bot */
static void quiet(void) { const helper_state was = H.state; helper_tick(&H, now); sync(); if (was != HV_LISTENING && H.state == HV_LISTENING) FAIL("nobody touched it, and it records"); }
static void finger(bool pressed, bool down, bool up, int x, int y) {
  quiet();
  if (pressed) { f.x = x; f.y = y; f.far = 0; f.since = now; f.on_him = helper_hold_hit(&H, x, y); }
  if (down) { const int dx = abs(x - f.x), dy = abs(y - f.y), d = dx > dy ? dx : dy; if (d > f.far) f.far = d; }
  const helper_state was = H.state; const bool pulling = H.pulling, new_chat = up && H.pulling && H.tdy >= HELPER_DOWN_PX && helper_can_switch(&H); const int bot = open_one();
  const bool may = helper_can_record(&H) && !H.block;
  helper_touch(&H, now, pressed, down, up, x, y);
  if (pressed) { f.bot = open_one(); f.held = f.on_him && H.armed; }
  if (open_one() != f.bot) f.held = false;                                                     /* (it is off the list, or hidden: another one opened) */
  if (f.held && down && f.far <= HELPER_ARM_SLOP && now - f.since >= HELPER_ARM_US && may) { if (H.state != HV_LISTENING) FAIL("held for %d ms, and it does not record", (int)((now - f.since) / 1000)); f.held = false; n_.holds++; }
  sync();
  /* From the middle of a chat a pull is for reading it, whenever the picture on the panel shows that it scrolls, or shows another one. */
  if (!pulling && H.pulling && H.ty0 >= HELPER_TOP_BAND && H.chat && (seen != open_one() || seen_extent > 0)) FAIL("a new chat is pulled out of one that scrolls (%d px, bot %c on the panel)", seen_extent, 'a' + seen);
  if (was != HV_LISTENING && H.state == HV_LISTENING) {
    if (!down || !f.on_him || f.far > HELPER_ARM_SLOP || now - f.since < HELPER_ARM_US) FAIL("it records, and that was no hold: from %d,%d moved %d", f.x, f.y, f.far);
    if (open_one() != f.bot) FAIL("it records for bot %c, and bot %c was pressed", 'a' + open_one(), 'a' + f.bot);
    if (!helper_bot_shown(&H, H.bot) && !H.net_busy) FAIL("it records for a bot that is hidden");   /* (hidden while it answers, it stays until it is done) */
  }
  if (new_chat) { pulled = bot; pulled_at = now; }
  check();
}
static void gesture(void) {
  const int hx = H.chat ? HELPER_CHAT_BOT_X : HELPER_BOT_X, hy = H.chat ? HELPER_CHAT_BOT_Y : HELPER_BOT_Y;
  int x = rr(368), y = rr(448), ex = x, ey = y, n = 2 + rr(30);
  switch (rr(8)) {
    case 0: x = hx + rr(21) - 10; y = hy + rr(21) - 10; ex = x + rr(9) - 4; ey = y + rr(9) - 4; n = 10 + rr(160); break;                 /* hold him, */
    case 1: x = ASK_MIC_X + rr(41) - 20; y = ASK_ROW_CY + rr(41) - 20; ex = x + rr(9) - 4; ey = y + rr(9) - 4; n = 2 + rr(200); break;   /* or the mic */
    case 2: ex = x + (rr(2) ? 1 : -1) * (20 + rr(250)); ey = y + rr(40) - 20; n_.swipes++; break;                                        /* sideways */
    case 3: y = rr(HELPER_TOP_BAND); ey = y + 60 + rr(300); break;                                                                      /* from the top */
    case 4: ex = x + rr(30) - 15; ey = y + (rr(2) ? 1 : -1) * (20 + rr(200));                                                            /* read, */
      if (!rr(3)) { paint_begins(); if (helper_swipe(&H, 1 + (unsigned)rr(2), 0)) { helper_settle(&H); n_.swipes++; } y = 120 + rr(150); ey = y + 40 + rr(200); n = 3 + rr(12); sync(); } break;   /* another bot's, before it is painted */
    case 5: ex = rr(368); ey = rr(448); break;
    case 6: x = hx; y = hy; ex = x; ey = y; n = 1 + rr(3); break;                                                                       /* tap him */
    default: y = 400 + rr(48); ey = y - rr(300);                                                                                       /* from below */
  }
  finger(true, true, false, x, y);
  for (int i = 1; i <= n; i++) {
    passes();
    if (!rr(300)) { helper_leave(&H); n_.leaves++; return; }                                                                            /* the page goes away under the finger */
    if (!rr(60)) new_list();
    finger(false, true, false, x + (ex - x) * i / n, y + (ey - y) * i / n);
  }
  passes(); finger(false, false, true, ex, ey);
}

static void play(uint32_t seed, long steps) {
  memset(&ui, 0, sizeof ui); memset(&w, 0, sizeof w); memset(tags, 0, sizeof tags); painting = false; seen = pulled = -1; now = 1000000; rs = seed * 2654435761u + 1;
  ui.page = HELPER; new_list();
  for (step = 0; step < steps; step++) {
    const int k = rr(100);
    if (k < 35) gesture();
    else if (k < 39) helper_command(&H, now, 1 + (unsigned)rr(3));
    else if (k < 43) { helper_swipe(&H, 1 + (unsigned)rr(2), 0); if (rr(2)) helper_settle(&H); sync(); }                                 /* over USB */
    else if (k < 45) { helper_leave(&H); helper_let_go(&H); n_.leaves++; if (H.move.phase != ASK_STILL || H.holding || H.state == HV_LISTENING) FAIL("left, and still at it"); now += rr(5000) * 1000; }
    else if (k < 48) hide_some();
    else if (k < 52) new_list();
    else if (k < 56) { static const unsigned char why[] = {0, 0, 0, BR_LOADING, BR_PHONE, BR_EXHAUSTED}; H.block = why[rr(6)]; }
    else { passes(); quiet(); }
    check();
    if (H.move.phase != ASK_STILL && !H.touching) {                                                                                     /* nobody touches it: it comes to rest */
      for (int i = 0; i < 300 && H.move.phase != ASK_STILL; i++) { now += 10000; worker(); quiet(); check(); }
      n_.rests++; if (H.move.phase != ASK_STILL || H.move.at != 0) FAIL("still on its way after 3 s");
    }
    if (pulled >= 0 && H.move.phase == ASK_STILL && now - pulled_at > 2000000) pulled = -1;
  }
}

int main(int argc, char **argv) {
  if (argc > 1) play((uint32_t)strtoul(argv[1], NULL, 10), argc > 2 ? atol(argv[2]) : 60000);
  else for (uint32_t seed = 1; seed <= 6; seed++) play(seed, 2000);
  printf("%ld recordings (%ld holds), %ld sent, %ld answered, %ld swipes, %ld new chats, %ld new lists (%ld had to wait), %ld pictures, %ld times to rest\n", n_.records, n_.holds, n_.sends, n_.answers, n_.swipes, n_.news, n_.lists, n_.waits, n_.renders, n_.rests);
  assert(argc > 1 || (n_.holds > 50 && n_.answers > 50 && n_.news > 10 && n_.lists > 100 && n_.waits > 20 && n_.rests > 50));
  puts("the Ask page under anything, in any order: every word stays with its bot, only a hold records, and every hold does, it comes to rest: PASS");
  return 0;
}
