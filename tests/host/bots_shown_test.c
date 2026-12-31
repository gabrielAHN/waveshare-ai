/* Settings > a bot's page (bots_shown.h): whether the Ask page shows it. The rules on their own (by id, never none, saved blob),
 * then the page, the menu row and the Ask page through the real touch path (home_sample) and renderer. */
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include "home_render.h"
#include "settings_states.h"

static uint16_t px[SPARKLES_PIXELS], px2[SPARKLES_PIXELS];
static int64_t t = 1;
static void sample(home_ui *s, bool down, int x, int y) { home_sample(s, t += 10000, down, x, y); }
static void idle(home_ui *s, int ms) { for (int i = 0; i < ms / 10; i++) sample(s, false, 0, 0); }
static void tap(home_ui *s, int x, int y) { sample(s, true, x, y); sample(s, true, x, y); sample(s, false, x, y); idle(s, 100); }
static void drag(home_ui *s, int x0, int x1, int y) {
  int step = x1 > x0 ? 8 : -8;
  sample(s, true, x0, y);
  for (int x = x0; step > 0 ? x < x1 : x > x1; x += step) sample(s, true, x, y);
  sample(s, true, x1, y);
  sample(s, false, x1, y);
  idle(s, 600);
}
static bots_view list(int n, const char *a, const char *b, const char *c) {
  const char *id[3] = {a, b, c};
  bots_view v;
  memset(&v, 0, sizeof v);
  v.data.valid = true; v.data.count = n; v.data.received_us = t;
  for (int i = 0; i < n; i++) {
    snprintf(v.data.b[i].id, BOTS_TEXT, "%s", id[i]);
    snprintf(v.data.b[i].name, sizeof v.data.b[i].name, "%s", id[i]);
    v.data.b[i].name[0] = (char)(v.data.b[i].name[0] - 32);
    v.data.b[i].available = true;
  }
  return v;
}
static home_ui board(int n) {
  home_ui s;
  settings_state(12, &s);
  t = s.input.stamp_us + 1000000;
  s.bots = list(n, "helper", "atlas", "coding");
  s.helper.bot = 0;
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

static void rules(void) {
  bots_hidden h;
  memset(&h, 0, sizeof h);
  bots_view none;
  memset(&none, 0, sizeof none);
  assert(bots_shown_mask(&h, &none) == 0 && !bots_show(&h, &none, 0, false));  /* no list yet: nothing to hide */
  bots_view v = list(3, "helper", "atlas", "coding");
  assert(bots_shown_mask(&h, &v) == 7u);
  assert(!bots_show(&h, &v, 1, true) && !bots_show(&h, &v, 3, false) && !bots_show(&h, &v, -1, false));
  assert(bots_show(&h, &v, 1, false) && bots_shown_mask(&h, &v) == 5u);
  /* By id: the same bot stays hidden when the bridge's order changes, and a new bot shows. */
  bots_view r = list(3, "atlas", "coding", "writer");
  assert(bots_shown_mask(&h, &r) == 6u);
  assert(bots_show(&h, &v, 0, false) && bots_shown_mask(&h, &v) == 4u && bots_shown_last(&h, &v, 2));
  assert(!bots_show(&h, &v, 2, false) && bots_shown_mask(&h, &v) == 4u);       /* never the last one */
  /* The bridge now offers only hidden bots: all of them show, and hiding one of those works. */
  bots_view two = list(2, "helper", "atlas", "");
  assert(bots_shown_mask(&h, &two) == 3u);
  assert(bots_show(&h, &two, 0, false) && bots_shown_mask(&h, &two) == 2u);
  /* Full of bots that are gone: their place is reused. */
  bots_hidden full = {{"old1", "old2", "old3"}};
  assert(bots_show(&full, &v, 1, false) && bots_shown_mask(&full, &v) == 5u);
  assert(bots_show(&full, &v, 1, true) && bots_shown_mask(&full, &v) == 7u);
}
static void random_rules(void) {
  const char *pool[6] = {"a1", "b2", "c3", "d4", "e5", "f6"};
  bots_hidden h;
  memset(&h, 0, sizeof h);
  srand(7);
  for (int n = 0; n < 200000; n++) {
    int c = 1 + rand() % 3, a = rand() % 6;
    bots_view v = list(c, pool[a], pool[(a + 1) % 6], pool[(a + 2) % 6]);
    int i = rand() % c;
    bool show = rand() & 1;
    unsigned before = bots_shown_mask(&h, &v);
    bool changed = bots_show(&h, &v, i, show);
    unsigned after = bots_shown_mask(&h, &v);
    assert(after && bots_shown_count(after) >= 1);
    if (changed) assert(after == (before ^ 1u << i)); else assert(after == before);
    /* refused only when there is nothing to do or it is the last bot */
    if (!changed) assert((before >> i & 1u) == (unsigned)show || (!show && before == 1u << i));
  }
}
static void blob(void) {
  bots_hidden h = {{"atlas", "", "coding"}}, back;
  unsigned char raw[BOTS_HIDDEN_SIZE];
  bots_hidden_encode(&h, raw);
  assert(bots_hidden_decode(&back, raw, sizeof raw) && !memcmp(&back, &h, sizeof h));
  for (size_t k = 0; k < sizeof raw; k++) {   /* any damaged byte: nothing hidden */
    raw[k] ^= 0x20;
    assert(!bots_hidden_decode(&back, raw, sizeof raw) && !back.id[0][0] && !back.id[2][0]);
    raw[k] ^= 0x20;
  }
  assert(!bots_hidden_decode(&back, raw, sizeof raw - 1) && !bots_hidden_decode(&back, NULL, 0));
}
static void page(void) {
  /* One page per bot (Settings > its row): Show on Ask is its first control, unless it is the last bot that shows. */
  for (int n = 1; n <= 3; n++) {
    home_ui s = board(n);
    s.settings_tab = SETTINGS_MENU;
    assert(home_settings_open(&s, SETTINGS_BOT0) && s.bots.refresh && home_bots_surface(&s) && s.helper.mpoll.refresh && home_models_surface(&s));
    s.bots.refresh = false;
    assert(!home_bots_surface(&s));             /* it has its list: no more polling of it here */
    assert(home_settings_screen(&s) == SS_BOT && drawn(&s, "Helper") && drawn(&s, "Show on Ask") && drawn(&s, "Applies from your next message"));
    settings_buttons b = home_settings_buttons(&s, t);
    assert(b.count == (n == 1 ? 2 : 3) && b.t[b.count - 1].action == SA_MENU);   /* [Show], Thinking, Back */
    if (n == 1) { assert(drawn(&s, "The only bot on Ask") && find(&s, SA_BOT0) < 0); continue; }
    assert(find(&s, SA_BOT0) == 0);
    assert(home_settings_open(&s, SETTINGS_BOT1));
    press(&s, SA_BOT1);
    assert(s.bots_save && bots_shown_mask(&s.bots_off, &s.bots) == (n == 2 ? 1u : 5u) && drawn(&s, "Not on the Ask page"));
    s.bots_save = false;
    if (n == 3) { assert(home_settings_open(&s, SETTINGS_BOT2)); press(&s, SA_BOT2); }
    /* Helper is the last one: still drawn, but a tap on it does nothing. */
    assert(home_settings_open(&s, SETTINGS_BOT0));
    assert(find(&s, SA_BOT0) < 0 && drawn(&s, "The only bot on Ask"));
    settings_target row;
    home_bot_show_row(&s, 0, &row);
    assert(!row.toggle);                        /* no switch that would not answer */
    s.bots_save = false;
    tap(&s, row.x + row.w / 2, row.y + row.h / 2);
    assert(!s.bots_save && bots_shown_mask(&s.bots_off, &s.bots) == 1u && s.settings_tab == SETTINGS_BOT0);
    assert(home_settings_open(&s, SETTINGS_BOT1));
    press(&s, SA_BOT1);
    assert(s.bots_save && bots_shown_mask(&s.bots_off, &s.bots) == 3u);
  }
  /* The menu has a row per bot, with its name, and is repainted when one is hidden. */
  home_ui s = board(3);
  s.settings_tab = SETTINGS_MENU;
  settings_list l;
  home_menu_items(&s, &l);
  char value[3][64] = {"", "", ""};
  int rows = 0;
  for (int k = 0; k < l.n; k++) if (!l.it[k].head && l.it[k].page >= SETTINGS_BOT0 && l.it[k].page <= SETTINGS_BOT2) { snprintf(value[l.it[k].page - SETTINGS_BOT0], 64, "%s|%s", l.it[k].name, l.it[k].value); rows++; }
  printf("BOTS_ROWS %s / %s / %s items=%d\n", value[0], value[1], value[2], l.n);
  assert(rows == 3 && l.n <= SET_MENU_MAX);
  assert(!strncmp(value[0], "Helper|", 7) && !strncmp(value[1], "Atlas|", 6) && !strncmp(value[2], "Coding|", 7));
  home_ui hid = s;
  assert(home_visual_equal(&s, &hid) && bots_show(&hid.bots_off, &hid.bots, 0, false) && !home_visual_equal(&s, &hid));
  /* No list: a reason, only Back, and it keeps asking. */
  home_ui w = board(0);
  memset(&w.bots, 0, sizeof w.bots);
  w.settings_tab = SETTINGS_BOTS;
  assert(home_bots_surface(&w) && home_settings_buttons(&w, t).count == 1 && drawn(&w, "Checking"));
  w.bots.fails = BOTS_GIVE_UP_FAILS;
  assert(home_bots_surface(&w) && drawn(&w, "No answer"));
  w.connected = false; w.saved = false;
  assert(home_bots_surface(&w) && drawn(&w, "No bots yet"));   /* no Wi-Fi: nobody to ask */
}
static void ask(void) {
  home_ui s = board(3);
  s.page = HELPER;
  assert(bots_show(&s.bots_off, &s.bots, 1, false));
  idle(&s, 100);
  assert(s.helper.shown == 5u && s.helper.bot == 0);
  drag(&s, 300, 120, 150); idle(&s, 1200);
  assert(s.helper.bot == 2);                     /* Atlas is skipped */
  drag(&s, 300, 120, 150); idle(&s, 1200);
  assert(s.helper.bot == 0);                     /* after the last one the first again */
  drag(&s, 90, 270, 150); idle(&s, 1200);
  assert(s.helper.bot == 2);
  drag(&s, 90, 270, 150); idle(&s, 1200);
  assert(s.helper.bot == 0);
  /* The bot in use is hidden: Ask moves to a neighbour that shows, and saves it. */
  home_ui u = board(3);
  u.page = HELPER;
  u.helper.bot = 1;
  idle(&u, 50);
  u.helper.bot_save = false;
  assert(bots_show(&u.bots_off, &u.bots, 1, false));
  idle(&u, 50);
  assert(u.helper.bot == 0 && u.helper.bot_save);
  /* ... but never under a running command: only once it has ended. */
  home_ui r = board(3);
  r.page = HELPER;
  r.helper.bot = 1;
  idle(&r, 50);
  r.helper.state = HV_RUNNING;
  assert(bots_show(&r.bots_off, &r.bots, 1, false));
  home_bots_sync(&r, t);
  assert(r.helper.bot == 1);
  r.helper.state = HV_IDLE;
  home_bots_sync(&r, t);
  assert(r.helper.bot == 0);
  /* One bot left: a swipe only rubber-bands; the page draws differently from three bots (its dots). */
  home_ui one = board(3);
  one.page = HELPER;
  idle(&one, 100);
  assert(home_render(&one, px, SPARKLES_PIXELS));
  assert(bots_show(&one.bots_off, &one.bots, 1, false) && bots_show(&one.bots_off, &one.bots, 2, false));
  home_ui was = one;
  home_bots_sync(&one, t);
  assert(!home_visual_equal(&was, &one));
  assert(home_render(&one, px2, SPARKLES_PIXELS) && memcmp(px, px2, sizeof px));
  drag(&one, 300, 120, 150);
  assert(one.helper.bot == 0);
}

int main(void) {
  rules(); random_rules(); blob(); page(); ask();
  puts("bots_shown: by id, never none, survives list changes; page, menu row, Ask swipes and dots PASS");
  return 0;
}
