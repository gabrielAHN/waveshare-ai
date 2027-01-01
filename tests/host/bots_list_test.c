/* The bridge's list of bots changes while the board is on: another order, a bot less, a new one. Whatever belongs to a bot
 * goes with it (its chat, its Thinking / Model choice, its Settings page) and never turns up under another one. */
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include "home_render.h"
#include "settings_states.h"

static int64_t t = 1;
static home_ui s;
static void idle(int ms) { for (int i = 0; i < ms / 10; i++) home_sample(&s, t += 10000, false, 0, 0); }
static bool alike;   /* every bot has the same name, that of an account */
static bots_data list(const char *ids) {   /* "abc": three bots, bot-a, bot-b, bot-c */
  bots_data d;
  memset(&d, 0, sizeof d);
  d.valid = true; d.received_us = t;
  for (; ids[d.count]; d.count++) {
    bots_entry *e = &d.b[d.count];
    snprintf(e->id, sizeof e->id, "bot-%c", ids[d.count]); if (alike) snprintf(e->name, sizeof e->name, "Hermes"); else snprintf(e->name, sizeof e->name, "Bot %c", ids[d.count]); e->available = true;
  }
  return d;
}
/* What the poll does with a good answer (home_live.c bots_service). */
static bool answer(const char *ids) { const bots_data d = list(ids); const bool took = home_bots_take(&s, &d); home_bots_sync(&s, t); return took; }
static char open_bot(void) { return bots_id(&s.bots, s.helper.bot)[4]; }
static void show(char bot) { for (int i = 0; i < s.helper.nbots; i++) if (bots_id(&s.bots, i)[4] == bot && i != s.helper.bot) assert(helper_select(&s.helper, i)); assert(open_bot() == bot); }
/* Say something to the open bot, and have its answer. */
static void talk(const char *word) {
  helper_view *h = &s.helper;
  snprintf(h->transcript, sizeof h->transcript, "%c hears %s", open_bot(), word); snprintf(h->reply, sizeof h->reply, "%c answers %s", open_bot(), word);
  h->state = HV_DONE; h->chat = h->cont = true; h->reveal = (float)strlen(h->reply); h->user_in = h->bot_in = 1;
}
static void choose(int think, const char *model) { ask_pref *p = &s.helper.pref[s.helper.bot]; p->think = (uint8_t)think; snprintf(p->model, sizeof p->model, "%s", model); ask_sess_fresh(&s.helper.sess[s.helper.bot]); }
static void begin(const char *ids) {
  settings_state(12, &s);
  t = s.input.stamp_us + 1000000;
  memset(&s.bots, 0, sizeof s.bots); memset(&s.helper, 0, sizeof s.helper);
  s.page = HELPER; assert(answer(ids)); idle(100);
}
static bool says(const char *text) { return !strcmp(s.helper.transcript, text); }

/* Another order: the page does not even notice, and the others have their chat where they are now. */
static void order(void) {
  begin("abc");
  show('a'); talk("one"); choose(1, "model-a"); show('b'); talk("two"); choose(2, "model-b"); show('c'); talk("three"); choose(3, "model-c");
  s.helper.pref_save = s.helper.bot_save = false;
  assert(answer("cab") && open_bot() == 'c' && says("c hears three") && s.helper.cont && s.helper.chat);
  assert(s.helper.pref_save && s.helper.bot_save && s.helper.bot == 0);
  assert(s.helper.pref[0].think == 3 && !strcmp(s.helper.pref[0].model, "model-c") && s.helper.pref[1].think == 1 && !strcmp(s.helper.pref[2].model, "model-b"));
  show('a'); assert(says("a hears one") && !strcmp(s.helper.reply, "a answers one")); show('b'); assert(says("b hears two")); show('c'); assert(says("c hears three"));
  s.helper.pref_save = false; assert(answer("cab") && !s.helper.pref_save);   /* the same list again: nothing to do, nothing to write */
}

/* The open bot is taken off the list: another one comes, with its own chat. Back on the list, it has its chat again. */
static void one_less(void) {
  begin("abc");
  show('b'); talk("two"); choose(2, "model-b"); show('c'); talk("three"); choose(3, "model-c");
  assert(answer("ab") && open_bot() == 'b' && says("b hears two") && s.helper.pref[1].think == 2);
  assert(answer("a") && open_bot() == 'a' && says("") && !s.helper.chat && !s.helper.cont && !s.helper.pref[0].think);
  assert(answer("abc")); show('c'); assert(says("c hears three") && s.helper.pref[2].think == 3); show('b'); assert(says("b hears two") && s.helper.pref[1].think == 2);
  /* The first of three goes: the others move up, each with what is its own. */
  show('a'); talk("one"); show('c'); assert(answer("bc") && open_bot() == 'c' && says("c hears three")); show('b'); assert(says("b hears two"));
}

/* A new bot in the place of another begins with nothing. */
static void a_new_one(void) {
  begin("abc");
  show('a'); talk("one"); choose(1, "model-a"); show('b'); talk("two"); choose(2, "model-b"); show('c'); talk("three"); choose(3, "model-c");
  assert(answer("adc") && open_bot() == 'c' && says("c hears three"));
  show('d'); assert(says("") && !s.helper.chat && !s.helper.cont && !s.helper.pref[1].think && !s.helper.pref[1].model[0]);
  show('a'); assert(says("a hears one") && s.helper.pref[0].think == 1);
  show('a'); assert(answer("dce") && open_bot() == 'd' && says("") && s.helper.state == HV_IDLE);   /* the open one is gone, and so is its place */
}

/* While he listens, or a command is under way, the message stays with the bot it is for: the new list waits. */
static void meanwhile(void) {
  begin("abc"); show('b'); talk("two");
  s.helper.state = HV_LISTENING; s.helper.holding = true; s.bots.refresh = false;
  assert(!answer("cab") && open_bot() == 'b' && s.helper.bot == 1 && s.bots.refresh && says("b hears two"));
  assert(answer("abc"));                                      /* the same bots: how they are doing is news at any time */
  s.helper.state = HV_RUNNING; s.helper.holding = false; assert(!answer("a") && open_bot() == 'b' && s.bots.data.count == 3);
  s.helper.state = HV_DONE; assert(answer("cab") && open_bot() == 'b' && s.helper.bot == 2 && says("b hears two"));
  /* A swipe on its way arrives first. */
  begin("abc"); show('a'); talk("one"); show('b'); talk("two"); show('a');
  assert(helper_swipe(&s.helper, HELPER_SWIPE_NEXT, 0) && s.helper.move.phase == ASK_LEAVE);
  assert(answer("cab") && open_bot() == 'b' && says("b hears two")); idle(1500); assert(open_bot() == 'b' && says("b hears two") && s.helper.move.phase == ASK_STILL);
  /* No list at all (the bridge starts up): nothing is lost. */
  assert(answer("") && s.helper.bot == 2 && says("b hears two")); assert(answer("abc") && open_bot() == 'b' && says("b hears two"));
}

/* It comes while a finger is on the page: what the finger began goes on, for the same bot. */
static void finger(bool down, int x, int y) { home_sample(&s, t += 10000, down, x, y); }
static void start(bool chat) { begin("abc"); show('b'); if (chat) talk("two"); idle(300); }
/* Where the menu has the row that opens this page (-1: nowhere), and which page is this bot's. */
static int row_of(int page) {
  const settings_buttons b = home_settings_buttons(&s, t);
  for (int k = 0; k < b.count; k++) if (b.t[k].action == SA_OPEN && b.t[k].page == page) return b.t[k].y + b.t[k].h / 2;
  return -1;
}
static int page_at(int y) { const settings_target at = home_settings_under(&s, 184, y); return at.action == SA_OPEN ? at.page : -1; }   /* the page the row there opens */
static int page_of(char bot) { for (int i = 0; i < s.bots.data.count; i++) if (s.bots.data.b[i].id[4] == bot) return SETTINGS_BOT0 + i; return -1; }
static const int menu_levels[] = {SETTINGS_ASK, SETTINGS_ACCOUNTS, SETTINGS_MENU};   /* the menus with a bot's or an account's row */
static void menu(int level) { begin("abc"); s.page = SETTINGS; s.settings_tab = (settings_page)level; idle(100); }
/* Where a menu whose rows changed under the finger is: itself, or the top menu when it is gone (the Ask sub-menu with < 2 bots). */
static int menu_now(int level) { return home_settings_tab_reachable(&s, level) ? level : SETTINGS_MENU; }
static void under_a_finger(void) {
  for (int chat = 0; chat < 2; chat++) for (int at = 0; at <= 40; at += 8) {   /* a hold */
    start(chat); const int x = chat ? HELPER_CHAT_BOT_X : HELPER_BOT_X, y = chat ? HELPER_CHAT_BOT_Y : HELPER_BOT_Y; int n = 0;
    while (n < 60 && s.helper.state != HV_LISTENING) { finger(true, x, y); if (n++ == at) assert(answer("cab") == (s.helper.state != HV_LISTENING)); }
    assert(s.helper.state == HV_LISTENING && n == 41 && open_bot() == 'b' && s.helper.want_record);
  }
  for (int at = 1; at < 20; at += 3) {                                            /* a swipe: it brings the next one of the new list */
    start(true); finger(true, 300, 200);
    for (int i = 1; i <= 20; i++) { finger(true, 300 - i * 10, 200); if (i == at) { const float was = s.helper.move.at; const bool moves = s.helper.swiping; assert(answer("bac") && s.helper.touching && s.helper.swiping == moves && s.helper.move.at == was); } }
    assert(s.helper.swiping); finger(false, 100, 200); idle(1500); assert(open_bot() == 'a' && s.helper.move.phase == ASK_STILL);
  }
  start(true); finger(true, 184, 40);                                             /* a pull: a new chat, of the same bot */
  for (int i = 1; i <= 20; i++) { finger(true, 184, 40 + i * 12); if (i == 10) assert(answer("cab") && s.helper.pulling); }
  finger(false, 184, 280); idle(1500); assert(open_bot() == 'b' && !s.helper.chat && !s.helper.transcript[0]);
  start(true); s.helper.scroll_max = 300; finger(true, 184, 200);                 /* reading back */
  for (int i = 1; i <= 20; i++) { finger(true, 184, 200 + i * 5); if (i == 10) assert(answer("cab")); }
  assert(s.helper.scrolling && s.helper.scroll == 100 && open_bot() == 'b' && says("b hears two")); finger(false, 184, 300);
  /* The bot under the finger is gone: another one opens, and nothing the finger was doing is meant for that one. */
  for (int chat = 0; chat < 2; chat++) {
    start(chat); const int x = chat ? HELPER_CHAT_BOT_X : HELPER_BOT_X, y = chat ? HELPER_CHAT_BOT_Y : HELPER_BOT_Y;
    for (int i = 0; i < 100; i++) { finger(true, x, y); if (i == 10) assert(answer("ac") && open_bot() == 'c'); assert(s.helper.state != HV_LISTENING && !s.helper.want_record); }
    finger(false, x, y); assert(open_bot() == 'c' && !s.helper.kot.tap_s);
  }
  start(true); finger(true, 300, 200);
  for (int i = 1; i <= 20; i++) { finger(true, 300 - i * 10, 200); if (i == 10) assert(answer("ac") && open_bot() == 'c' && s.helper.move.phase == ASK_STILL); }
  finger(false, 100, 200); idle(1500); assert(open_bot() == 'c');
  /* So is the Settings page under it: its bot gone, the page goes to its menu (the Ask sub-menu, 2 bots left), and letting go
   * does not press a row of the menu that is there now. */
  for (int y = 60; y < 420; y += 12) {
    begin("abc"); s.page = SETTINGS; s.settings_tab = SETTINGS_BOT0 + 1; idle(100);
    finger(true, 184, y); finger(true, 184, y); assert(answer("ac") && s.settings_tab == SETTINGS_ASK);
    finger(true, 184, y); finger(false, 184, y); idle(50); assert(s.settings_tab == SETTINGS_ASK);
  }
  for (int at = 0; at < 25; at += 4) {                                            /* (the pull Home goes on over it) */
    begin("abc"); s.page = SETTINGS; s.settings_tab = SETTINGS_BOT0 + 1; idle(100); finger(true, 184, 440);
    for (int i = 0; i < 25; i++) { finger(true, 184, 440 - i * 10); if (i == at) assert(answer("ac") && s.settings_tab == SETTINGS_ASK); }
    finger(false, 184, 200); idle(1500); assert(s.page == HOME);
  }
  for (int left = 0; left < 2; left++) for (int at = 1; at < 20; at += 3) {       /* nor does a swipe go on from the menu to another page */
    begin("abc"); s.page = SETTINGS; s.settings_tab = SETTINGS_BOT0 + 1; idle(100); finger(true, 184, 200);
    for (int i = 1; i <= 20; i++) { finger(true, left ? 184 - i * 7 : 184 + i * 7, 200); if (i == at) assert(answer("ac") && s.settings_tab == SETTINGS_ASK); }
    finger(false, 184, 200); idle(50); assert(s.settings_tab == SETTINGS_ASK);
  }
  /* The page that waits for the first list gives way to its menu (the Ask sub-menu, now with the bots), and the finger on it is
   * not on that menu. */
  for (int y = 60; y < 420; y += 12) for (int swipe = 0; swipe < 2; swipe++) {
    begin("abc"); memset(&s.bots, 0, sizeof s.bots); s.page = SETTINGS; s.settings_tab = SETTINGS_BOTS; idle(100); assert(s.settings_tab == SETTINGS_BOTS);
    finger(true, 300, y); finger(true, 300, y); assert(answer("abc"));
    for (int i = 0; i < 20; i++) finger(true, 300 - swipe * i * 7, y);
    assert(s.settings_tab == SETTINGS_ASK); finger(false, 300, y); idle(50); assert(s.settings_tab == SETTINGS_ASK);
  }
  /* A row of the menu opens the page that was under the finger, or none: never the one the new list put there, and were it of the same name
   * (bots may share one, with each other and with an account). */
  static const char *const lists[] = {"cab", "bac", "acb", "ab", "bc", "abd", "dab", "abc", "a", "c"};
  int opened = 0, refused = 0;
  for (int same = 0; same < 2; same++) for (int m = 0; m < 3; m++) for (int l = 0; l < 10; l++) for (char row = 'a'; row <= 'e'; row++) {
    const int top = menu_levels[m];
    alike = same; menu(top);
    const bool bot = row <= 'c'; const int account = row == 'd' ? SETTINGS_HERMES : SETTINGS_HOME_ASSISTANT;
    const int y = row_of(bot ? page_of(row) : account); if (y < 0) continue;
    /* it opens when its menu is still there (the Ask sub-menu goes with fewer than 2 bots) and the row there opens the same page */
    assert(answer(lists[l])); home_settings_tick(&s); const bool stays = (int)s.settings_tab == top && page_at(y) >= 0 && page_at(y) == (bot ? page_of(row) : account);
    menu(top);
    finger(true, 184, y); finger(true, 184, y); assert(answer(lists[l])); finger(true, 184, y); finger(false, 184, y); idle(50);
    if (stays) { assert((int)s.settings_tab == (bot ? page_of(row) : account)); opened++; }
    else { assert((int)s.settings_tab == menu_now(top)); refused++; }
  }
  alike = false; assert(opened > 30 && refused > 30);
  /* It is the same row when only its text is another: a bot with a new name, and its page still opens. */
  int renamed = 0;
  for (int m = 0; m < 3; m++) for (char row = 'a'; row <= 'c'; row++) {
    menu(menu_levels[m]); const int y = row_of(page_of(row)); if (y < 0) continue;
    finger(true, 184, y); finger(true, 184, y); alike = true; assert(answer("abc")); finger(true, 184, y); finger(false, 184, y); idle(50);
    alike = false; assert((int)s.settings_tab == page_of(row)); renamed++;
  }
  assert(renamed == 3);   /* the three rows of the Ask sub-menu */
  /* On a bot's page the finger stays on what is that bot's, wherever the bot is in the list now. */
  for (int k = 0; k < 2; k++) {
    begin("abc"); s.page = SETTINGS; s.settings_tab = SETTINGS_BOT0 + 1; idle(100);
    const settings_buttons b = home_settings_buttons(&s, t); const int n = home_settings_find(&b, k ? SA_BOT_THINK : SA_BOT1); assert(n >= 0);
    const int y = b.t[n].y + b.t[n].h / 2;
    finger(true, 184, y); finger(true, 184, y); assert(answer("bca")); finger(true, 184, y); finger(false, 184, y); idle(50);
    assert(s.settings_tab == SETTINGS_BOT0 && (k ? s.bot_pick == ASK_PICK_THINK : bots_shown_mask(&s.bots_off, &s.bots) == 6));
  }
}

/* The Settings page of a bot stays that bot's; a bot that is gone has none. */
static void its_page(void) {
  begin("abc"); show('b'); choose(2, "");
  s.page = SETTINGS; s.settings_tab = SETTINGS_BOT1; idle(50); assert(s.settings_tab == SETTINGS_BOT1);
  s.bot_pick = ASK_PICK_THINK;
  assert(answer("bca") && s.settings_tab == SETTINGS_BOT0 && s.bot_pick == ASK_PICK_THINK);
  assert(home_bot_pick(&s, 4) && s.helper.pref[0].think == 4 && !strcmp(s.helper.pref[0].bot, "bot-b"));
  s.bot_pick = ASK_PICK_THINK; assert(answer("ca")); idle(20); assert(s.settings_tab == SETTINGS_ASK && !s.bot_pick);   /* its menu: the Ask sub-menu (2 bots) */
}

/* Saved with the bots' ids. A choice saved before there were ids belongs to whoever has its place in the first list. */
static void saved(void) {
  begin("abc"); show('b'); choose(2, "model-b"); show('c'); choose(3, "");
  unsigned char blob[ASK_STORE_SIZE]; ask_store_encode(s.helper.pref, blob);
  begin(""); assert(ask_store_decode(s.helper.pref, blob, sizeof blob)); helper_restore_bot(&s.helper, 2);
  assert(answer("cb") && open_bot() == 'c' && s.helper.pref[0].think == 3 && !strcmp(s.helper.pref[1].model, "model-b"));

  unsigned char old[ASK_STORE_V1] = {1}; old[1 + 1] = 4; strcpy((char *)old + 1 + BOTS_MAX + 1 * ASK_ARG, "model-b");
  uint32_t crc = provision_crc(old, sizeof old - 4); for (int i = 0; i < 4; i++) old[sizeof old - 4 + i] = (unsigned char)(crc >> (8 * i));
  begin(""); assert(ask_store_decode(s.helper.pref, old, sizeof old)); s.helper.pref_save = false;
  assert(answer("abc") && s.helper.pref_save && s.helper.pref[1].think == 4 && !strcmp(s.helper.pref[1].bot, "bot-b"));
  assert(answer("ba") && s.helper.pref[0].think == 4 && !s.helper.pref[1].think);
}

/* Any list after any other, with talking and hiding in between: what a bot shows was said to it, what it is set to was set for it. */
static void any(void) {
  srand(7); begin("abc");
  for (int k = 0; k < 20000; k++) {
    char ids[4] = ""; const int n = 1 + rand() % 3; for (int i = 0; i < n;) { const char c = (char)('a' + rand() % 5); if (!strchr(ids, c)) { ids[i++] = c; ids[i] = 0; } }
    if (rand() % 3 == 0) assert(answer(ids));
    if (rand() % 6 == 0) { memset(&s.bots_off, 0, sizeof s.bots_off); if (rand() % 2) bots_show(&s.bots_off, &s.bots, rand() % s.bots.data.count, false); home_bots_sync(&s, t); }
    if (rand() % 2 == 0) helper_swipe(&s.helper, 1 + (unsigned)rand() % 2, 0);
    idle(10 * (rand() % 40));
    if (rand() % 3 == 0) { helper_settle(&s.helper); talk("it"); choose(1 + rand() % 4, ""); s.helper.pref[s.helper.bot].model[0] = open_bot(); s.helper.pref[s.helper.bot].model[1] = 0; }
    helper_settle(&s.helper); helper_memo_save(&s.helper);
    assert(s.helper.bot < s.bots.data.count && s.helper.nbots == s.bots.data.count);
    for (int i = 0; i < s.bots.data.count; i++) {
      const char id = s.bots.data.b[i].id[4]; const helper_memo *m = &s.helper.memo[i]; const ask_pref *p = &s.helper.pref[i];
      assert(!m->transcript[0] || m->transcript[0] == id); assert(!m->reply[0] || m->reply[0] == id); assert(!p->model[0] || p->model[0] == id); assert(p->bot[4] == id);
    }
  }
}

int main(void) {
  order(); one_less(); a_new_one(); meanwhile(); under_a_finger(); its_page(); saved(); any();
  puts("the list of bots changes: every chat, choice and page stays with its bot: PASS");
  return 0;
}
