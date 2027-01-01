/* Settings > Ask page: one row per bot of the bridge's list, and each bot's own page (Show on Ask, Thinking, Model) with the
 * two pickers. Through the real touch path (home_sample) and the real renderer:
 *  - the top menu's Ask row opens the Bots page (no list yet) or the one bot's page; with 2 or 3 bots the Ask sub-menu
 *    lists them, each row says in a few words what the bot is set to;
 *  - a row opens that bot's page; Thinking and Model open a picker; a pick changes only that bot's choice, saves it and
 *    returns to the page; Back (and a sideways swipe) goes one step up; the last bot that shows cannot be hidden;
 *  - the bot whose page is open need not be the one on Ask; the model list is asked again when the page opens;
 *  - a choice Hermes refused is red on the page and says so in the menu row;
 *  - every page repaints when a value changes; every target is >= 72 px, inside the safe area and apart. */
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include "home_render.h"
#include "settings_states.h"

static uint16_t px[SPARKLES_PIXELS], px2[SPARKLES_PIXELS];
static int64_t t = 1;
static void sample(home_ui *s, bool down, int x, int y) { home_sample(s, t += 10000, down, x, y); }
static void tap(home_ui *s, int x, int y) { sample(s, true, x, y); sample(s, true, x, y); sample(s, false, x, y); for (int i = 0; i < 10; i++) sample(s, false, 0, 0); }
static home_ui board(int bots, int models) {
  home_ui s;
  settings_state(12, &s);
  t = s.input.stamp_us + 1000000;
  s.settings_tab = SETTINGS_MENU;
  if (bots) settings_bots(&s, bots, false, 0); else memset(&s.bots, 0, sizeof s.bots);
  if (bots && models) settings_models(&s, bots, models, false);
  return s;
}
static int find(const home_ui *s, int action) {
  settings_buttons b = home_settings_buttons(s, t);
  for (int k = 0; k < b.count; k++) if (b.t[k].action == action) return k;
  return -1;
}
static void press(home_ui *s, int action) {
  settings_buttons b = home_settings_buttons(s, t);
  int k = find(s, action);
  assert(k >= 0);
  tap(s, b.t[k].x + b.t[k].w / 2, b.t[k].y + b.t[k].h / 2);
}
/* Tap the row of the open menu that opens `page`; false when there is none. */
static bool tap_row(home_ui *s, int page) {
  settings_buttons b = home_settings_buttons(s, t);
  for (int k = 0; k < b.count; k++)
    if (b.t[k].action == SA_OPEN && b.t[k].page == page) { tap(s, b.t[k].x + b.t[k].w / 2, b.t[k].y + b.t[k].h / 2); return (int)s->settings_tab == page; }
  return false;
}
/* Open a bot's page from the top menu the way a finger does: the Ask row, then (2 or 3 bots) the bot's row of the Ask sub-menu. */
static void open_from_menu(home_ui *s, int bot) {
  s->settings_tab = SETTINGS_MENU;
  if (tap_row(s, SETTINGS_BOT0 + bot)) return;   /* one bot: the Ask row opens its page */
  assert(tap_row(s, SETTINGS_ASK) && tap_row(s, SETTINGS_BOT0 + bot));
}
/* The menu a bot's Back goes to: the Ask sub-menu with 2 or 3 bots, else the top menu. */
static int bots_menu(const home_ui *s) { return home_settings_tab_reachable(s, SETTINGS_ASK) ? SETTINGS_ASK : SETTINGS_MENU; }
static bool drawn(home_ui *s, const char *text) {
  settings_record rec;
  memset(&rec, 0, sizeof rec);
  set_rec = &rec;
  assert(home_render(s, px, SPARKLES_PIXELS));
  set_rec = NULL;
  assert(!rec.overflow);
  for (int k = 0; k < rec.count; k++) { assert(!rec.t[k].truncated); if (strstr(rec.t[k].text, text)) return true; }
  return false;
}
/* The colour a drawn text has: is `text` drawn in the error red? (look at the first pixel of its first glyph row that is ink) */
static bool drawn_red(home_ui *s, const char *text) {
  settings_record rec;
  memset(&rec, 0, sizeof rec);
  set_rec = &rec;
  assert(home_render(s, px, SPARKLES_PIXELS));
  set_rec = NULL;
  for (int k = 0; k < rec.count; k++) {
    if (!strstr(rec.t[k].text, text)) continue;
    int red = 0;
    for (int y = rec.t[k].y; y < rec.t[k].y + rec.t[k].h; y++) for (int x = rec.t[k].x; x < rec.t[k].x + rec.t[k].w; x++) red += px[y * 368 + x] == HH_ERROR;
    return red > 20;
  }
  return false;
}
/* The rows of the menu that lists the bots (the Ask sub-menu, or the top menu's one Ask row). */
static int menu_rows(const home_ui *s, settings_list *l, int *first_bot_row) {
  home_ui m = *s;
  m.settings_tab = (settings_page)bots_menu(s);
  home_menu_items(&m, l);
  int bots = 0;
  *first_bot_row = -1;
  for (int k = 0; k < l->n; k++)
    if ((l->it[k].page == SETTINGS_BOTS || (l->it[k].page >= SETTINGS_BOT0 && l->it[k].page <= SETTINGS_BOT2))) { if (*first_bot_row < 0) *first_bot_row = k; bots++; }
  return bots;
}

/* ---- the menu ------------------------------------------------------------------------------------ */
static void menu(void) {
  for (int n = 0; n <= 3; n++) {
    home_ui s = board(n, 0);
    settings_list l;
    int first, rows = menu_rows(&s, &l, &first);
    assert(rows == (n >= 2 ? n : 1) && l.n <= SET_MENU_MAX);
    if (!n) {   /* no list yet: the top menu's Ask row opens the Bots page */
      assert(l.it[first].page == SETTINGS_BOTS && !strcmp(l.it[first].name, "Ask") && !home_settings_tab_reachable(&s, SETTINGS_ASK));
      assert(home_settings_open(&s, SETTINGS_BOTS) && !home_settings_open(&s, SETTINGS_BOT0));
      continue;
    }
    static const char *names[3] = {"Helper", "Atlas", "Coding"};
    if (n == 1) {   /* one bot: no sub-menu, the Ask row (its name as the value) opens its page */
      assert(l.it[first].page == SETTINGS_BOT0 && !strcmp(l.it[first].name, "Ask") && !strcmp(l.it[first].value, "Helper") && !home_settings_tab_reachable(&s, SETTINGS_ASK));
      continue;
    }
    for (int k = 0; k < n; k++) {
      assert(l.it[first + k].page == SETTINGS_BOT0 + k && !strcmp(l.it[first + k].name, names[k]) && !strcmp(l.it[first + k].value, "Hermes defaults"));
      assert(home_settings_tab_reachable(&s, SETTINGS_BOT0 + k));
    }
    assert(!home_settings_tab_reachable(&s, SETTINGS_BOTS) && (n == 3 || !home_settings_tab_reachable(&s, SETTINGS_BOT0 + n)));
  }
  /* The words of a row: choices, hidden, refused. */
  home_ui s = board(3, 3);
  settings_list l;
  int first;
  s.helper.pref[0].think = 2;
  strcpy(s.helper.pref[1].model, "vendor/model-1");
  s.helper.pref[2].think = 4; strcpy(s.helper.pref[2].model, "vendor/model-0");
  assert(bots_show(&s.bots_off, &s.bots, 1, false));
  menu_rows(&s, &l, &first);
  printf("MENU_BOTS \"%s\" / \"%s\" / \"%s\"\n", l.it[first].value, l.it[first + 1].value, l.it[first + 2].value);
  assert(!strcmp(l.it[first].value, "Thinking high"));                 /* a model left at Default is not mentioned */
  assert(!strcmp(l.it[first + 1].value, "Hidden"));            /* hidden wins over the choices */
  assert(!strcmp(l.it[first + 2].value, "Thinking max, Fast"));
  s.bots_off = (bots_hidden){0};
  strcpy(s.helper.sess[0].think_note, "Hermes said no");
  menu_rows(&s, &l, &first);
  assert(!strcmp(l.it[first].value, "Thinking not accepted"));
  strcpy(s.helper.sess[0].model_note, "No such model");
  menu_rows(&s, &l, &first);
  assert(!strcmp(l.it[first].value, "Choices not accepted"));
  s.helper.sess[0].think_note[0] = 0;
  menu_rows(&s, &l, &first);
  assert(!strcmp(l.it[first].value, "Model not accepted"));
  /* The longest names and values still fit a row: nothing truncated, in every state of the gallery. */
  static const int menus[] = {72, 73, 80};
  for (int m = 0; m < 3; m++) { int i = menus[m]; home_ui g; settings_state(i, &g); assert(home_settings_screen(&g) == SS_MENU); drawn(&g, ""); g.settings_tab = (settings_page)bots_menu(&g); drawn(&g, ""); }
  puts("menu: 0 / 1 / 2 / 3 bots, each row says in plain words what the bot is set to (hidden, refused, choices)");
}

/* ---- opening and Back ---------------------------------------------------------------------------- */
static void pages_and_back(void) {
  for (int n = 1; n <= 3; n++) {
    home_ui s = board(n, 2);
    for (int k = 0; k < n; k++) {
      open_from_menu(&s, k);
      assert(home_settings_screen(&s) == SS_BOT && s.bot_pick == ASK_PICK_NONE && s.helper.mpoll.refresh && s.bots.refresh);
      static const char *names[3] = {"Helper", "Atlas", "Coding"};
      assert(drawn(&s, names[k]) && drawn(&s, "Applies from your next message") && drawn(&s, "Thinking") && drawn(&s, "Model"));
      settings_buttons b = home_settings_buttons(&s, t);
      assert(b.t[b.count - 1].action == SA_MENU && !strcmp(b.t[b.count - 1].label, "Back"));
      /* Thinking, a step down, Back one step up, Back again to the menu. */
      press(&s, SA_BOT_THINK);
      assert(home_settings_screen(&s) == SS_PICK && s.bot_pick == ASK_PICK_THINK && drawn(&s, "Medium"));
      press(&s, SA_UP);
      assert(home_settings_screen(&s) == SS_BOT && (int)s.settings_tab == (int)SETTINGS_BOT0 + k);
      press(&s, SA_BOT_MODEL);
      assert(home_settings_screen(&s) == SS_PICK && s.bot_pick == ASK_PICK_MODEL && drawn(&s, "Fast") && drawn(&s, "Deep"));
      assert(home_settings_back(&s) && home_settings_screen(&s) == SS_BOT);   /* the USB hook (WPC1 9) steps up too */
      press(&s, SA_MENU);
      assert((int)s.settings_tab == bots_menu(&s) && home_settings_screen(&s) == SS_MENU);
    }
  }
  /* The USB hooks: WPC1 5 / 6 press the first / second control, 9 steps back, on the new pages too. */
  home_ui s = board(3, 2);
  assert(home_settings_open(&s, SETTINGS_BOT1));
  assert(home_settings_press(&s, 1) && s.bot_pick == ASK_PICK_THINK);      /* Show on Ask is control 0, Thinking 1 */
  assert(home_settings_press(&s, 1) && home_settings_screen(&s) == SS_BOT && s.helper.pref[1].think == 1 && s.helper.pref_save);   /* the picker's control 1 = Medium */
  assert(home_settings_press(&s, 2) && s.bot_pick == ASK_PICK_MODEL && home_settings_press(&s, 1) && !strcmp(s.helper.pref[1].model, "vendor/model-0"));
  assert(home_settings_back(&s) && s.settings_tab == SETTINGS_ASK && home_settings_back(&s) && s.settings_tab == SETTINGS_MENU && !home_settings_back(&s));
  /* The old action numbers stay; the new ones come after. */
  assert(SA_MENU == 15 && SA_OPEN == 16 && SA_BOT0 == 17 && SA_BOT1 == 18 && SA_BOT2 == 19 && SA_BOT_THINK == 20 && SA_BOT_MODEL == 21 && SA_UP == 22 && SA_CELL0 == 23);
  assert(!strcmp(settings_action_name(SA_BOT2), "bot2") && !strcmp(settings_action_name(SA_BOT_THINK), "think") && !strcmp(settings_action_name(SA_BOT_MODEL), "model") &&
         !strcmp(settings_action_name(SA_UP), "up") && !strcmp(settings_action_name(SA_CELL5), "cell5") && !strcmp(settings_action_name(SA_TITLE), "title") && SA_TITLE == SA_CELL5 + 1 && !strcmp(settings_action_name(SA_TITLE + 1), "?") && !strcmp(settings_action_name(12), "?"));
  assert(!strcmp(settings_screen_name(SS_BOT), "bot") && !strcmp(settings_screen_name(SS_PICK), "pick") && SS_MENU == 7);
  /* A swipe sideways does what Back does, one level each: from a picker to its bot's page, from there to the Ask sub-menu. */
  s = board(3, 2);
  s.settings_tab = SETTINGS_ASK;
  assert(home_settings_open(&s, SETTINGS_BOT1) && home_settings_press(&s, 1) && s.bot_pick == ASK_PICK_THINK);
  for (int j = 0; j <= 8; j++) sample(&s, true, 184 + 12 * j, 220);
  sample(&s, false, 0, 0);
  assert(s.settings_tab == SETTINGS_BOT1 && s.bot_pick == ASK_PICK_NONE);
  for (int j = 0; j <= 8; j++) sample(&s, true, 184 - 12 * j, 220);
  sample(&s, false, 0, 0);
  assert(s.settings_tab == SETTINGS_ASK && s.bot_pick == ASK_PICK_NONE);
  puts("pages: a row opens its bot's page, pickers go a step down, Back and the USB hooks go a step up, old action numbers kept");
}

/* ---- picks ---------------------------------------------------------------------------------------- */
static void picks(void) {
  home_ui s = board(3, 3);
  s.helper.bot = 2;   /* Ask shows the third bot; the first bot's page is open */
  ask_sess ask_before = s.helper.sess[2];
  ask_pref other[2] = {s.helper.pref[1], s.helper.pref[2]};
  open_from_menu(&s, 0);
  press(&s, SA_BOT_THINK);
  press(&s, SA_CELL0 + 3);                                   /* Ultra */
  assert(s.settings_tab == SETTINGS_BOT0 && home_settings_screen(&s) == SS_BOT);
  assert(s.helper.pref[0].think == 3 && s.helper.pref_save && !s.helper.sess[0].think_known);
  assert(s.helper.bot == 2 && !memcmp(&s.helper.pref[1], &other[0], sizeof other[0]) && !memcmp(&s.helper.pref[2], &other[1], sizeof other[1]));
  assert(!memcmp(&s.helper.sess[2], &ask_before, sizeof ask_before));
  assert(drawn(&s, "Ultra"));
  s.helper.pref_save = false;
  press(&s, SA_BOT_MODEL);
  assert(drawn(&s, "Opus 4.5") || drawn(&s, "Deep"));
  press(&s, SA_CELL0 + 2);                                   /* the second listed model */
  assert(!strcmp(s.helper.pref[0].model, "vendor/model-1") && s.helper.pref_save && s.helper.pref[0].think == 3 && !s.helper.sess[0].model_known);
  assert(!memcmp(&s.helper.pref[1], &other[0], sizeof other[0]) && !memcmp(&s.helper.pref[2], &other[1], sizeof other[1]));
  assert(drawn(&s, "Deep"));
  /* The chosen cell is the filled one and says so; picking the same again saves nothing; Default resets only that choice. */
  press(&s, SA_BOT_MODEL);
  settings_buttons b = home_settings_buttons(&s, t);
  int chosen = 0;
  for (int k = 0; k < b.count; k++) if (b.t[k].action >= SA_CELL0 && b.t[k].action <= SA_CELL5 && b.t[k].on) { chosen++; assert(b.t[k].action == SA_CELL0 + 2); }
  assert(chosen == 1);
  s.helper.pref_save = false;
  press(&s, SA_CELL0 + 2);
  assert(!s.helper.pref_save && home_settings_screen(&s) == SS_BOT);
  press(&s, SA_BOT_MODEL); press(&s, SA_CELL0);
  assert(!s.helper.pref[0].model[0] && s.helper.pref[0].think == 3 && s.helper.pref_save);
  press(&s, SA_BOT_THINK); press(&s, SA_CELL0);
  assert(s.helper.pref[0].think == 0 && !s.helper.pref[0].model[0]);
  /* Each bot's page picks for that bot. */
  for (int k = 1; k < 3; k++) {
    open_from_menu(&s, k);
    press(&s, SA_BOT_THINK); press(&s, SA_CELL0 + 1 + k);
    assert(s.helper.pref[k].think == 1 + k);
  }
  assert(s.helper.pref[0].think == 0 && s.helper.pref[1].think == 2 && s.helper.pref[2].think == 3);
  /* A model the bridge no longer lists is Custom: no cell is chosen, and the row says so. */
  strcpy(s.helper.pref[1].model, "gone-model");
  open_from_menu(&s, 1);
  assert(drawn(&s, "Custom"));
  press(&s, SA_BOT_MODEL);
  b = home_settings_buttons(&s, t);
  for (int k = 0; k < b.count; k++) assert(!b.t[k].on);
  /* No models for this bot: the row is small words, not a control, and nothing opens. */
  home_ui q = board(3, 0);
  open_from_menu(&q, 0);
  assert(find(&q, SA_BOT_MODEL) < 0 && drawn(&q, "Model: the bridge offers none") && !home_settings_do(&q, SA_BOT_MODEL) && q.bot_pick == ASK_PICK_NONE);
  assert(home_settings_buttons(&q, t).count == 3);   /* Show on Ask, Thinking, Back */
  /* The bridge says the models are gone while the picker is open: it closes to the page. */
  home_ui g = board(3, 2);
  open_from_menu(&g, 0); press(&g, SA_BOT_MODEL);
  assert(g.bot_pick == ASK_PICK_MODEL);
  memset(&g.helper.models, 0, sizeof g.helper.models);
  sample(&g, false, 0, 0);
  assert(g.bot_pick == ASK_PICK_NONE && home_settings_screen(&g) == SS_BOT);
  /* The bot goes from the list while its page is open: back to its menu (the Ask sub-menu, still 2 bots); one bot left on
   * the Ask sub-menu: the top menu (a group of one has no sub-menu). */
  home_ui w = board(3, 0);
  open_from_menu(&w, 2);
  settings_bots(&w, 2, false, 0);
  sample(&w, false, 0, 0);
  assert(w.settings_tab == SETTINGS_ASK);
  settings_bots(&w, 1, false, 0);
  sample(&w, false, 0, 0);
  assert(w.settings_tab == SETTINGS_MENU);
  puts("picks: Thinking and Model change only that bot's choice, save it, return to the page; Default, Custom, no models, models gone");
}
/* The models come, change or go while a finger rests on the page: letting go does what the finger came down on, or nothing. */
static void rest(home_ui *s, int x, int y, const ask_models *next) {
  sample(s, true, x, y); sample(s, true, x, y);
  s->helper.models = *next;
  sample(s, true, x, y); sample(s, false, x, y); sample(s, false, 0, 0);
}
static void rest_on(home_ui *s, int action, const ask_models *next) {
  settings_buttons b = home_settings_buttons(s, t);
  int k = find(s, action);
  assert(k >= 0);
  rest(s, b.t[k].x + b.t[k].w / 2, b.t[k].y + b.t[k].h / 2, next);
}
static void models_under_a_finger(void) {
  const ask_models three = board(3, 3).helper.models, none = {0};
  ask_models other = three;
  strcpy(other.b[0].m[0].name, "Other"); strcpy(other.b[0].m[0].arg, "vendor/other");
  /* A row that only says something else now is still that row. */
  home_ui s = board(3, 2);
  strcpy(s.helper.pref[0].model, "vendor/model-2");
  open_from_menu(&s, 0);
  assert(drawn(&s, "Custom"));
  rest_on(&s, SA_BOT_MODEL, &three);
  assert(s.bot_pick == ASK_PICK_MODEL);
  press(&s, SA_UP);
  assert(s.bot_pick == ASK_PICK_NONE && drawn(&s, "Opus 4.5"));
  /* A cell that is another model now is not picked; one that stayed is, whatever the others became. */
  press(&s, SA_BOT_MODEL);
  s.helper.pref_save = false;
  rest_on(&s, SA_CELL0 + 1, &other);
  assert(s.bot_pick == ASK_PICK_MODEL && !s.helper.pref_save && !strcmp(s.helper.pref[0].model, "vendor/model-2"));
  rest_on(&s, SA_CELL0 + 2, &three);
  assert(s.bot_pick == ASK_PICK_NONE && s.helper.pref_save && !strcmp(s.helper.pref[0].model, "vendor/model-1"));
  /* The picker closed under the finger: nothing on the page behind it is pressed. */
  for (int x = 100; x < 300; x += 168) for (int y = 60; y < 420; y += 12) {
    home_ui g = board(3, 3);
    open_from_menu(&g, 0); press(&g, SA_BOT_MODEL);
    assert(g.bot_pick == ASK_PICK_MODEL);
    const unsigned shown = bots_shown_mask(&g.bots_off, &g.bots);
    g.helper.pref_save = false;
    rest(&g, x, y, &none);
    assert((int)g.settings_tab == SETTINGS_BOT0 && g.bot_pick == ASK_PICK_NONE && !g.helper.pref_save && bots_shown_mask(&g.bots_off, &g.bots) == shown);
  }
  puts("models that change under a finger: a tap does what it came down on, or nothing");
}

/* ---- the last bot that shows ----------------------------------------------------------------------- */
static void show_rule(void) {
  home_ui s = board(2, 0);
  open_from_menu(&s, 0);
  press(&s, SA_BOT0);
  assert(s.bots_save && bots_shown_mask(&s.bots_off, &s.bots) == 2u && drawn(&s, "Not on the Ask page"));
  s.bots_save = false;
  open_from_menu(&s, 1);
  assert(find(&s, SA_BOT1) < 0 && drawn(&s, "The only bot on Ask"));   /* the last one: a card, no switch */
  settings_target row;
  home_bot_show_row(&s, 1, &row);
  tap(&s, row.x + row.w / 2, row.y + row.h / 2);
  assert(!s.bots_save && bots_shown_mask(&s.bots_off, &s.bots) == 2u);
  assert(!home_settings_do(&s, SA_BOT1) && bots_shown_mask(&s.bots_off, &s.bots) == 2u);
  open_from_menu(&s, 0);
  press(&s, SA_BOT0);
  assert(s.bots_save && bots_shown_mask(&s.bots_off, &s.bots) == 3u);
  /* A hidden bot keeps its choices and still has its page. */
  s.helper.pref[0].think = 4;
  press(&s, SA_BOT0);
  assert(s.helper.pref[0].think == 4 && bots_shown_mask(&s.bots_off, &s.bots) == 2u && home_settings_screen(&s) == SS_BOT);
  puts("show rule: the switch is the Bots page's, the last visible bot cannot be hidden, a hidden bot keeps its choices");
}

/* ---- what Hermes refused ------------------------------------------------------------------------------ */
static void refused(void) {
  home_ui s = board(3, 2);
  open_from_menu(&s, 0);
  assert(!drawn_red(&s, "not accepted") && !drawn_red(&s, "Hermes"));
  strcpy(s.helper.sess[0].think_note, "Hermes did not accept it");
  assert(drawn(&s, "Hermes did not accept it") && drawn_red(&s, "Hermes did not accept it"));          /* its own words when they fit */
  strcpy(s.helper.sess[0].think_note, "Unknown reasoning level, use medium or high");
  assert(drawn(&s, "Thinking not accepted") && drawn_red(&s, "Thinking not accepted"));             /* too long: short words */
  strcpy(s.helper.sess[0].model_note, "Unknown model");
  assert(drawn_red(&s, "Thinking and Model not accepted"));
  s.helper.sess[0].think_note[0] = 0;
  assert(drawn_red(&s, "Unknown model"));
  /* Other bots' pages and the Ask page say nothing about it. */
  open_from_menu(&s, 1);
  assert(!drawn(&s, "Unknown model") && !drawn(&s, "not accepted"));
  home_ui a = s;
  a.page = HELPER; a.helper.bot = 0; a.helper.nbots = 3;
  assert(!drawn(&a, "Unknown model") && !drawn(&a, "not accepted"));
  /* A new choice clears the refusal (ask_prefs.h), and the page repaints without it. */
  open_from_menu(&s, 0);
  assert(drawn_red(&s, "Unknown model"));
  press(&s, SA_BOT_MODEL); press(&s, SA_CELL0 + 1);
  assert(!s.helper.sess[0].model_note[0] && !drawn(&s, "Unknown model"));
  puts("refused: red on the bot's page (Hermes' words, or short ones), a row value in the menu, nothing on Ask, cleared by a new choice");
}

/* ---- repaint ---------------------------------------------------------------------------------------------- */
static void repaint(void) {
  struct { int tab, pick; } shows[] = {{SETTINGS_ASK, 0}, {SETTINGS_BOT0, 0}, {SETTINGS_BOT0, ASK_PICK_THINK}, {SETTINGS_BOT0, ASK_PICK_MODEL}};
  for (size_t k = 0; k < sizeof shows / sizeof shows[0]; k++) {
    home_ui a = board(3, 3);
    a.settings_tab = (settings_page)shows[k].tab; a.bot_pick = (unsigned char)shows[k].pick;
    home_ui b = a;
    assert(home_visual_equal(&a, &b));
    b.helper.pref[0].think = 2;                     assert(!home_visual_equal(&a, &b)); b = a;
    strcpy(b.helper.pref[0].model, "vendor/model-2"); assert(!home_visual_equal(&a, &b)); b = a;
    strcpy(b.helper.sess[0].think_note, "no");       assert(!home_visual_equal(&a, &b)); b = a;
    strcpy(b.helper.sess[0].model_note, "no");       assert(!home_visual_equal(&a, &b)); b = a;
    strcpy(b.helper.models.b[0].m[0].name, "Other"); assert(!home_visual_equal(&a, &b)); b = a;
    bots_show(&b.bots_off, &b.bots, 1, false);       assert(!home_visual_equal(&a, &b)); b = a;
    if (shows[k].tab == SETTINGS_BOT0) { b.bot_pick = shows[k].pick ? 0 : ASK_PICK_THINK; assert(!home_visual_equal(&a, &b)); }
    /* ... and the picture really differs (not only the flag). */
    b = a; b.helper.pref[0].think = 3; strcpy(b.helper.pref[0].model, "vendor/model-1");
    assert(home_render(&a, px, SPARKLES_PIXELS) && home_render(&b, px2, SPARKLES_PIXELS) && memcmp(px, px2, sizeof px));
  }
  /* A bot's choice does not repaint the pages of other settings. */
  home_ui a = board(3, 3), b;
  a.settings_tab = SETTINGS_SOUND; b = a;
  b.helper.pref[0].think = 2; strcpy(b.helper.sess[1].think_note, "no");
  assert(home_visual_equal(&a, &b));
  puts("repaint: a changed choice, note, model, hidden bot or open picker repaints; other pages stay still");
}

/* ---- the model list is asked for ---------------------------------------------------------------------- */
static void polling(void) {
  home_ui s = board(3, 2);
  s.page = SETTINGS;
  s.settings_tab = SETTINGS_MENU;
  assert(!home_models_surface(&s) && !home_bots_surface(&s));
  assert(home_settings_open(&s, SETTINGS_BOT2));
  assert(home_models_surface(&s) && s.helper.mpoll.refresh && s.helper.mpoll.attempts == 0);
  /* Opened a bot's page: the model poll is due at once (never asked yet), 30 s after an answer, whichever bot Ask shows. */
  s.helper.bot = 0;
  assert(ask_models_due(&s.helper.mpoll, home_models_surface(&s), false, t));
  assert(!ask_models_due(&s.helper.mpoll, home_models_surface(&s), true, t));   /* never under the mic */
  ask_models got = s.helper.models;
  ask_models_result(&s.helper.mpoll, &s.helper.models, &got, 200, t);
  assert(!s.helper.mpoll.refresh && !ask_models_due(&s.helper.mpoll, true, false, t + 10LL * 1000000));
  assert(home_settings_open(&s, SETTINGS_BOT1) && s.helper.mpoll.refresh);
  assert(ask_models_due(&s.helper.mpoll, home_models_surface(&s), false, t + 31LL * 1000000) && !ask_models_due(&s.helper.mpoll, home_models_surface(&s), false, t + 20LL * 1000000));
  /* The two polls keep their own flags: the bots poll answering does not clear the models' refresh, nor the other way. */
  s.bots.refresh = false;   /* what bots_service does when it starts */
  assert(s.helper.mpoll.refresh);
  ask_models_result(&s.helper.mpoll, &s.helper.models, &got, 200, t + 40LL * 1000000);
  assert(!s.helper.mpoll.refresh);
  assert(home_settings_open(&s, SETTINGS_BOT0) && s.bots.refresh);
  /* The Ask page still polls the models; the menu and the other Settings pages do not. */
  home_ui a = board(3, 2);
  a.page = HELPER;
  assert(home_models_surface(&a) && home_bots_surface(&a));
  a.page = SETTINGS;
  for (int tab = SETTINGS_WIFI; tab < SETTINGS_TABS; tab++) { a.settings_tab = (settings_page)tab; assert(home_models_surface(&a) == (tab >= SETTINGS_BOT0 && tab <= SETTINGS_BOT2)); }
  a.settings_tab = SETTINGS_MENU; assert(!home_models_surface(&a));
  /* The choices of the bot whose page is open come from its own entry of the list, not the one Ask shows. */
  home_ui m = board(3, 0);
  settings_models(&m, 3, 2, false);
  m.helper.models.b[2].n = 4;
  assert(home_bot_models(&m, 0)->n == 2 && home_bot_models(&m, 2)->n == 4 && ask_cells(ASK_PICK_MODEL, home_bot_models(&m, 2)->n) == 5);
  m.helper.bot = 0;
  open_from_menu(&m, 2); press(&m, SA_BOT_MODEL);
  assert(home_settings_buttons(&m, t).count == 6);   /* Default + 4 models + Back */
  puts("polling: a bot's page asks for the models (and the list) when it opens, per its own bot, apart from the Ask page's poll");
}

/* ---- geometry, every look -------------------------------------------------------------------------------- */
static bool rect_safe(int x, int y, int w, int h) {
  return set_safe_px(x, y) && set_safe_px(x + w - 1, y) && set_safe_px(x, y + h - 1) && set_safe_px(x + w - 1, y + h - 1) && y + h <= 448 - SET_HOME_BAND;
}
static void geometry(void) {
  int shots = 0;
  for (int state = 62; state < SETTINGS_STATES; state++)
    for (int mode = THEME_LIGHT; mode <= THEME_DARK; mode++)
      for (int accent = 0; accent < THEME_ACCENTS; accent++) {
        home_ui s;
        settings_state(state, &s);
        if (home_settings_screen(&s) != SS_BOT && home_settings_screen(&s) != SS_PICK && home_settings_screen(&s) != SS_MENU) continue;
        s.theme_mode = (uint8_t)mode; s.accent = (uint8_t)accent;
        settings_record rec;
        memset(&rec, 0, sizeof rec);
        set_rec = &rec;
        assert(home_render(&s, px, SPARKLES_PIXELS));
        set_rec = NULL;
        for (int y = 448 - SET_HOME_BAND; y < 448; y++) for (int x = 0; x < 368; x++) assert(px[y * 368 + x] == PHONE_BG);   /* the Home band stays empty */
        for (int y = 0; y < 448; y++) for (int x = 0; x < 368; x++) if (px[y * 368 + x] != PHONE_BG) assert(set_safe_px(x, y));
        settings_buttons b = home_settings_buttons(&s, t);
        for (int k = 0; k < b.count; k++) {
          const settings_target *a = &b.t[k];
          assert(a->h >= 72 && a->w >= 72 && rect_safe(a->x, a->y, a->w, a->h) && a->label[0]);
          for (int j = 0; j < k; j++) { const settings_target *o = &b.t[j]; assert(a->x >= o->x + o->w || o->x >= a->x + a->w || a->y >= o->y + o->h || o->y >= a->y + a->h); }
        }
        for (int k = 0; k < rec.count; k++) {   /* text: inside the safe area, whole, clear of the others and of the targets it is not in */
          const settings_text *a = &rec.t[k];
          assert(!a->truncated && rect_safe(a->x, a->y, a->w, a->h));
          for (int j = 0; j < k; j++) { const settings_text *o = &rec.t[j]; assert(a->y >= o->y + o->h + 3 || o->y >= a->y + a->h + 3 || a->x >= o->x + o->w + 3 || o->x >= a->x + a->w + 3); }
        }
        shots++;
      }
  assert(shots > 100);
  printf("geometry: %d looks (every state, Light and Dark, every accent): targets >= 72 px, inside the safe area, apart; nothing in the Home band; no text cut\n", shots);
}

int main(void) {
  menu();
  pages_and_back();
  picks();
  models_under_a_finger();
  show_rule();
  refused();
  repaint();
  polling();
  geometry();
  puts("bot settings: PASS");
  return 0;
}
