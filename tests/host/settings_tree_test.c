/* Settings as a short top menu with a sub-menu per service (settings_menu.h, home_ui.h), swiping sideways goes back.
 *
 *   top menu (never more than 4 rows, no headings, no scrolling):
 *     Device    -> Wi-Fi, Display, Sound (with Ask built), Battery
 *     Sparkles  -> its own page: what drives them, as picker cells   (with the Sparkles tile built)
 *     Ask       -> one row per bot (2-3 bots); one bot or no list yet: that one page directly   (with Ask built)
 *     Accounts  -> Hermes, Home Assistant (two sign-ins); shared sign-in or one provider: that one page directly
 *
 * Below the top menu every level goes back ONE level by a tap on the title strip (y 0..67, full width, a '<' before the
 * title), by its Back button on a page (the menus have none) and by a sideways swipe left or right (|dx| >= 56 and
 * |dx| > |dy|, or a flick: >= 24 px at >= 0.35 px/ms); the top menu ignores swipes. The page follows the finger and
 * slides (home_compose); the level changes at the release or the tap, never by the slide. Through the real paths: home_sample, home_tap, home_compose.
 * Also built for every plugin combination (tests/run_host_tests.sh MATRIX_SUITES). */
#include <stdio.h>
#include <string.h>
#include "settings_states.h"
#include "pair_usb.h"

static int fails;
#define CHECK(c, rule) do { if (!(c)) { printf("FAIL %s:%d %s\n", __FILE__, __LINE__, rule); fails++; } } while (0)
#define HAS_HA (WAVESHARE_AI_PROVIDER_HOME_ASSISTANT && WAVESHARE_AI_PROVIDER_HERMES)
#define HERMES_SIGNIN (WAVESHARE_AI_PROVIDER_HERMES && WAVESHARE_AI_PLUGIN_AI)   /* without Ask the Hermes page has no sign-in */
#define CAN_SHARE (HAS_HA && HERMES_SIGNIN)                                    /* so a shared sign-in needs both */

static uint16_t px[SPARKLES_PIXELS], want_a[SPARKLES_PIXELS], want_b[SPARKLES_PIXELS];
static uint16_t snap_px[SPARKLES_PIXELS], snap_home[SPARKLES_PIXELS];
static int64_t t = 100LL * 1000 * 1000;

/* One round of the display task (direct_main.c): two frames in turn, and each handed on with the page it is a plain picture of. */
static uint16_t shadows[2][SPARKLES_PIXELS];
static struct { home_snapshot snap; const uint16_t *last; int last_page, back; } task_;
static void task_new(void) { memset(&task_, 0, sizeof task_); task_.snap.px = snap_px; task_.snap.home = snap_home; task_.snap.page = task_.last_page = -1; }
static const uint16_t *task_frame(home_ui *s) {
  uint16_t *f = shadows[task_.back];
  s->live_now_us = t;
  if (!home_compose(s, f, SPARKLES_PIXELS, &task_.snap, task_.last, task_.last_page)) fails++;
  task_.back ^= 1; task_.last = f; task_.last_page = home_frame_page(s);
  return f;
}
static int differ(const uint16_t *a, const uint16_t *b) { int n = 0; for (int i = 0; i < SPARKLES_PIXELS; i++) n += a[i] != b[i]; return n; }

__attribute__((unused)) static void sync(home_ui *s) { s->input.stamp_us = s->live_now_us = t; }
static void idle(home_ui *s, int ms) {  /* the poller's samples with no finger: 10 ms apart */
  for (int k = 0; k < ms / 10; k++) { t += 10000; home_sample(s, t, false, 0, 0); s->live_now_us = t; }
}
static void tap(home_ui *s, int x, int y) {
  t += 20000; home_sample(s, t, true, x, y);
  t += 40000; home_sample(s, t, false, x, y);
  s->live_now_us = t;
}
/* A straight drag from (x0,y0) by (dx,dy) in `steps` samples `ms` apart, then the release. */
static void drag(home_ui *s, int x0, int y0, int dx, int dy, int steps, int ms) {
  for (int k = 0; k <= steps; k++) { t += ms * 1000; home_sample(s, t, true, x0 + dx * k / steps, y0 + dy * k / steps); }
  t += ms * 1000; home_sample(s, t, false, 0, 0);
  s->live_now_us = t;
}
static void swipe(home_ui *s, int dir) { drag(s, dir < 0 ? 260 : 100, 200, dir * 110, 4, 8, 12); }  /* dir -1 = finger to the left */
static int find_open(const home_ui *s, int page) {
  settings_buttons b = home_settings_buttons(s, s->live_now_us);
  for (int k = 0; k < b.count; k++) if (b.t[k].action == SA_OPEN && b.t[k].page == page) return k;
  return -1;
}
static bool tap_open(home_ui *s, int page) {
  if (home_settings_slide_x(s)) idle(s, 240);   /* a screen on its way in takes no tap */
  settings_buttons b = home_settings_buttons(s, s->live_now_us);
  int k = find_open(s, page);
  if (k < 0) return false;
  tap(s, b.t[k].x + b.t[k].w / 2, b.t[k].y + b.t[k].h / 2);
  return true;
}
__attribute__((unused)) static bool tap_action(home_ui *s, int action) {
  if (home_settings_slide_x(s)) idle(s, 240);   /* a screen on its way in takes no tap */
  settings_buttons b = home_settings_buttons(s, s->live_now_us);
  int k = home_settings_find(&b, action);
  if (k < 0) return false;
  tap(s, b.t[k].x + b.t[k].w / 2, b.t[k].y + b.t[k].h / 2);
  return true;
}
static bool tap_back_button(home_ui *s) {
  if (home_settings_slide_x(s)) idle(s, 240);   /* a screen on its way in takes no tap */
  settings_buttons b = home_settings_buttons(s, s->live_now_us);
  static const int backs[] = {SA_BACK, SA_SIGNOUT_NO, SA_CANCEL, SA_UP, SA_MENU};
  for (unsigned o = 0; o < sizeof backs / sizeof backs[0]; o++) {
    int k = home_settings_find(&b, backs[o]);
    if (k >= 0) { tap(s, b.t[k].x + b.t[k].w / 2, b.t[k].y + b.t[k].h / 2); return true; }
  }
  return false;
}
static int rows_of(const home_ui *s, int *pages) {
  settings_list l;
  home_menu_items(s, &l);
  for (int i = 0; i < l.n; i++) pages[i] = l.it[i].page;
  return l.n;
}
static const char *value_of(const home_ui *s, int page) {
  static settings_list l;
  home_menu_items(s, &l);
  for (int i = 0; i < l.n; i++) if (l.it[i].page == page) return l.it[i].value;
  return NULL;
}
static bool eq(const char *a, const char *b) { return a && b && !strcmp(a, b); }
static bool has(const char *a, const char *b) { return a && strstr(a, b); }
static bool rect_safe(int x, int y, int w, int h) {
  for (int yy = y; yy < y + h; yy++)
    for (int xx = x; xx < x + w; xx++)
      if (!set_safe_px(xx, yy)) return false;
  return true;
}
/* Connected, paired, both signed in (separately), battery fine, the top menu. */
static home_ui board(void) {
  home_ui s;
  settings_state(54, &s);
  s.live_now_us = s.input.stamp_us = t;
  return s;
}
__attribute__((unused)) static void share(home_ui *s) {
  settings_phone(s, PH_AUTHORIZED, PHONE_FLAG_REQUIRED | PHONE_FLAG_SHARED, 0, "", "sam", "");
  settings_ha(s, PH_AUTHORIZED, PHONE_FLAG_REQUIRED | PHONE_FLAG_SHARED, 0, "", "sam", "");
}
/* The menu the state's open page is in: the top menu's row opens it, or a sub-menu's. */
static int expected_parent(const home_ui *s, int page) {
  if (page == SETTINGS_DEVICE || page == SETTINGS_ASK || page == SETTINGS_ACCOUNTS || page == SETTINGS_SPARKLES) return SETTINGS_MENU;
  if (page <= SETTINGS_BATTERY) return SETTINGS_DEVICE;
  if (page == SETTINGS_BOTS || (page >= SETTINGS_BOT0 && page <= SETTINGS_BOT2)) return home_bots_rows(s) >= 2 ? SETTINGS_ASK : SETTINGS_MENU;
  return (HAS_HA && !home_signin_shared(s)) ? SETTINGS_ACCOUNTS : SETTINGS_MENU;
}

int main(void) {
  home_settings_slides(true);   /* as on the board: both snapshot frames there (section 9 also runs without) */
  /* ---- 1. The top menu: Device, Sparkles, Ask, Accounts; at most 4 rows, no headings ---- */
  {
    home_ui s = board();
    int pages[16], n = rows_of(&s, pages), k = 0;
    CHECK(home_settings_screen(&s) == SS_MENU && s.settings_tab == SETTINGS_MENU, "Settings opens on the top menu");
    CHECK(n <= 4, "the top menu has at most 4 rows");
    CHECK(n > k && pages[k++] == SETTINGS_DEVICE, "first row: Device");
    if (WAVESHARE_AI_PLUGIN_SPARKLES) CHECK(n > k && pages[k++] == SETTINGS_SPARKLES, "then Sparkles, when built");
    if (WAVESHARE_AI_PLUGIN_AI) CHECK(n > k && pages[k++] == SETTINGS_BOTS, "then Ask, when built (no list yet: the Bots page; 2+ bots: its sub-menu)");
    if (WAVESHARE_AI_PROVIDER_HERMES || WAVESHARE_AI_PROVIDER_HOME_ASSISTANT)
      CHECK(n > k && pages[k++] == (HAS_HA ? SETTINGS_ACCOUNTS : (WAVESHARE_AI_PROVIDER_HERMES ? SETTINGS_HERMES : SETTINGS_HOME_ASSISTANT)),
            "then Accounts (two sign-ins: its sub-menu; one provider: that account page)");
    CHECK(n == k, "nothing else on the top menu");
    settings_list l;
    home_menu_items(&s, &l);
    for (int i = 0; i < l.n; i++) {
      CHECK(l.it[i].icon != SET_ICON_NONE && l.it[i].name[0], "every row has an icon and a name");
      CHECK(strlen(l.it[i].value) <= 22, "a group's small line fits 22 characters");
      for (int j = 0; j < i; j++) CHECK(l.it[i].icon != l.it[j].icon || l.it[i].page == l.it[j].page, "each top row has its own icon");
    }
    CHECK(!strcmp(l.it[0].name, "Device"), "the Device row is called Device");
    /* Device's line: the problem when there is one */
    home_ui o = s;
    o.connected = false; o.saved = false; o.hotspot_saved = false; o.credentials.ssid[0] = 0;
    CHECK(has(value_of(&o, SETTINGS_DEVICE), "Wi-Fi") && has(value_of(&o, SETTINGS_DEVICE), "No"), "Device says No Wi-Fi");
    o.saved = true;
    CHECK(has(value_of(&o, SETTINGS_DEVICE), "Joining"), "Device says it is joining Wi-Fi");
    home_ui lo = s;
    lo.battery.low = true; lo.battery.percent = 8;
    CHECK(has(value_of(&lo, SETTINGS_DEVICE), "8%"), "Device says the battery is low");
    CHECK(value_of(&s, SETTINGS_DEVICE) && value_of(&s, SETTINGS_DEVICE)[0], "Device says what is inside when all is well");
    /* Without Wi-Fi: no Accounts row (the account pages need Wi-Fi) */
    home_ui w = s;
    w.connected = false;
    CHECK(find_open(&w, SETTINGS_ACCOUNTS) < 0 && find_open(&w, SETTINGS_HERMES) < 0, "no Accounts row without Wi-Fi");
#if WAVESHARE_AI_PLUGIN_SPARKLES
    CHECK(eq(value_of(&s, SETTINGS_SPARKLES), "Hermes sessions"), "Sparkles' line says what drives them");
    home_ui off = s; off.session_off = true;
    CHECK(eq(value_of(&off, SETTINGS_SPARKLES), "Off"), "Sparkles off");
#endif
#if WAVESHARE_AI_PLUGIN_AI
    home_ui b3 = s; settings_bots(&b3, 3, false, 0);
    CHECK(has(value_of(&b3, SETTINGS_ASK), "Helper"), "Ask's line names the bots");
    home_ui bw = s; settings_bots(&bw, 3, true, 0);
    CHECK(has(value_of(&bw, SETTINGS_ASK), "3"), "long names: how many bots");
    home_ui b1 = s; settings_bots(&b1, 1, false, 0);
    CHECK(find_open(&b1, SETTINGS_BOT0) >= 0 && find_open(&b1, SETTINGS_ASK) < 0, "one bot: the Ask row opens its page directly");
    CHECK(find_open(&s, SETTINGS_BOTS) >= 0, "no list yet: the Ask row opens the Bots page directly");
#endif
#if CAN_SHARE
    home_ui sh = s; share(&sh);
    CHECK(find_open(&sh, SETTINGS_HERMES) >= 0 && find_open(&sh, SETTINGS_ACCOUNTS) < 0, "shared sign-in: Accounts opens the one account page");
#endif
#if HAS_HA
    CHECK(has(value_of(&s, SETTINGS_ACCOUNTS), "igned in"), "Accounts' line: the sign-in state");
#endif
  }
  /* ---- 2. The sub-menus ---- */
  {
    home_ui s = board();
    CHECK(tap_open(&s, SETTINGS_DEVICE) && s.settings_tab == SETTINGS_DEVICE, "Device opens its sub-menu");
    int pages[16], n = rows_of(&s, pages), k = 0;
    CHECK(n > k && pages[k++] == SETTINGS_WIFI, "Device: Wi-Fi");
    CHECK(n > k && pages[k++] == SETTINGS_DISPLAY, "Device: Display");
    if (WAVESHARE_AI_PLUGIN_AI) CHECK(n > k && pages[k++] == SETTINGS_SOUND, "Device: Sound, with Ask built");
    CHECK(n > k && pages[k++] == SETTINGS_BATTERY, "Device: Battery");
    CHECK(n == k, "Device holds nothing else");
    CHECK(eq(value_of(&s, SETTINGS_WIFI), "Home-Wi-Fi 5GHz Upstairs") && eq(value_of(&s, SETTINGS_BATTERY), "64%"), "rows keep today's values");
#if HAS_HA
    home_ui a = board();
    CHECK(tap_open(&a, SETTINGS_ACCOUNTS) && a.settings_tab == SETTINGS_ACCOUNTS, "Accounts opens its sub-menu");
    n = rows_of(&a, pages);
    CHECK(n == 2 && pages[0] == SETTINGS_HERMES && pages[1] == SETTINGS_HOME_ASSISTANT, "Accounts: Hermes, Home Assistant");
#endif
#if WAVESHARE_AI_PLUGIN_AI
    home_ui q = board(); settings_bots(&q, 3, false, 0);
    CHECK(tap_open(&q, SETTINGS_ASK) && q.settings_tab == SETTINGS_ASK, "Ask opens its sub-menu");
    n = rows_of(&q, pages);
    CHECK(n == 3 && pages[0] == SETTINGS_BOT0 && pages[2] == SETTINGS_BOT2, "Ask: one row per bot");
    CHECK(tap_open(&q, SETTINGS_BOT1) && q.settings_tab == SETTINGS_BOT1 && home_settings_screen(&q) == SS_BOT, "a bot's row opens its page as now");
#endif
#if WAVESHARE_AI_PLUGIN_SPARKLES
    /* Sparkles: what drives them, as directly tappable choices, the current one marked; the Sound page keeps only sound */
    home_ui p = board();
    CHECK(tap_open(&p, SETTINGS_SPARKLES) && p.settings_tab == SETTINGS_SPARKLES, "Sparkles opens its page");
    settings_buttons b = home_settings_buttons(&p, p.live_now_us);
    int cells = 0, marked = -1;
    for (int j = 0; j < b.count; j++)
      if (b.t[j].action >= SA_CELL0 && b.t[j].action <= SA_CELL5) { cells++; if (b.t[j].on) marked = b.t[j].action - SA_CELL0; }
    CHECK(cells == 2 + WAVESHARE_AI_PLUGIN_HOME_ASSISTANT && marked == 0, "Hermes sessions / Home Assistant / Off, the current one marked");
    CHECK(home_settings_find(&b, SA_MENU) == b.count - 1, "and its Back");
    CHECK(tap_action(&p, SA_CELL0 + 1 + WAVESHARE_AI_PLUGIN_HOME_ASSISTANT) && home_sparkle_mode(&p) == SPARKLE_OFF && p.session_save, "a tap on Off turns them off");
    CHECK(p.settings_tab == SETTINGS_SPARKLES, "the choice keeps the page");
#if WAVESHARE_AI_PLUGIN_HOME_ASSISTANT
    CHECK(tap_action(&p, SA_CELL1) && home_sparkle_mode(&p) == SPARKLE_HA, "a tap on Home Assistant");
#endif
    home_ui nw = p; nw.connected = false;
    b = home_settings_buttons(&nw, nw.live_now_us);
    CHECK(b.count == 1 && b.t[0].action == SA_MENU, "no choice without Wi-Fi (as before), just Back");
#endif
#if WAVESHARE_AI_PLUGIN_AI
    home_ui so = board(); so.settings_tab = SETTINGS_SOUND;
    settings_buttons bs = home_settings_buttons(&so, so.live_now_us);
    CHECK(bs.count == 2 && bs.t[0].action == SA_SOUND && bs.t[1].action == SA_MENU, "the Sound page: the completion sound and Back, no Sparkles row");
#endif
  }
  /* ---- 3. Every menu fits whole inside set_safe_px: every state, 0-3 bots, every level ---- */
  {
    static const int menus[] = {SETTINGS_MENU, SETTINGS_DEVICE, SETTINGS_ASK, SETTINGS_ACCOUNTS};
    int checked = 0;
    for (int i = 0; i < SETTINGS_STATES; i++)
      for (int bots = 0; bots <= 3; bots++)
        for (int m = 0; m < 4; m++) {
          home_ui s;
          settings_state(i, &s);
          if (bots) settings_bots(&s, bots, i & 1, 0);
          if (!home_settings_tab_reachable(&s, menus[m])) continue;
          s.settings_tab = (settings_page)menus[m];
          s.phone.showing = s.phone.confirm_signout = settings_ha_view(&s)->showing = settings_ha_view(&s)->confirm_signout = false;
          settings_list l;
          home_menu_items(&s, &l);
          settings_buttons b = home_settings_buttons(&s, s.live_now_us);
          CHECK(l.n >= 1 && l.n <= 4 && b.count == l.n, "every row of the menu is on screen (nothing to scroll)");
          int prev = 0;
          for (int k = 0; k < b.count; k++) {
            const settings_target *g = &b.t[k];
            CHECK(g->action == SA_OPEN && g->h == SET_BTN_MIN_H && g->w >= SET_BTN_MIN_W && rect_safe(g->x, g->y, g->w, g->h), "rows: 72 px, whole, safe");
            CHECK(g->y >= 68 && g->y >= prev + 12 && g->y + g->h <= 448 - SET_HOME_BAND - 8, "below the title, 12 px apart, above the Home band");
            prev = g->y + g->h;
          }
          if ((i + bots + m) % 7 == 0) {  /* rendered: every pixel inside the safe area, no text cut */
            settings_record rec; memset(&rec, 0, sizeof rec); set_rec = &rec;
            home_render(&s, px, SPARKLES_PIXELS); set_rec = NULL;
            bool safe = true;
            for (int y = 0; y < 448; y++) for (int x = 0; x < 368; x++) if (px[y * 368 + x] != PHONE_BG && !set_safe_px(x, y)) safe = false;
            CHECK(safe || s.battery.low, "the menu draws inside the safe area");
            for (int k = 0; k < rec.count; k++) CHECK(!rec.t[k].truncated, "no text cut");
          }
          checked++;
        }
    CHECK(checked > 100, "the fit was checked over many states");
  }
  /* ---- 4. Down and back: by the Back button, a tap on the title strip, a swipe left, a swipe right ---- */
  {
    static const int pages[] = {SETTINGS_DEVICE, SETTINGS_WIFI, SETTINGS_DISPLAY, SETTINGS_SOUND, SETTINGS_BATTERY, SETTINGS_SPARKLES,
                                SETTINGS_ASK, SETTINGS_BOT0, SETTINGS_BOT2, SETTINGS_BOTS, SETTINGS_ACCOUNTS, SETTINGS_HERMES, SETTINGS_HOME_ASSISTANT};
    for (unsigned pi = 0; pi < sizeof pages / sizeof pages[0]; pi++)
      for (int bots = 0; bots <= 3; bots += 3)
        for (int way = 0; way < 4; way++) {
          home_ui s = board();
          if (bots) settings_bots(&s, bots, false, 0);
          int page = pages[pi];
          if (!home_settings_tab_reachable(&s, page)) continue;
          s.settings_tab = (settings_page)page;
          int parent = expected_parent(&s, page);
          if (way == 0) CHECK(tap_back_button(&s) || home_settings_menu(page), "each page has its Back (sub-menus have none: no room)");
          if (way == 0 && home_settings_menu(page)) continue;
          if (way == 1) tap(&s, 184, 30);
          if (way == 2) swipe(&s, -1);
          if (way == 3) swipe(&s, +1);
          if ((int)s.settings_tab != parent) printf("  page %d way %d: at %d, want %d\n", page, way, s.settings_tab, parent);
          CHECK((int)s.settings_tab == parent, "Back / title tap / swipe left / swipe right: exactly one level up");
          CHECK(s.page == SETTINGS, "still in Settings");
        }
    /* the title strip: anywhere across, y 0..67 */
    home_ui s = board(); s.settings_tab = SETTINGS_DISPLAY;
    tap(&s, 3, 3);
    CHECK(s.settings_tab == SETTINGS_DEVICE, "a tap at the strip's far left corner goes back");
    s.settings_tab = SETTINGS_DISPLAY; tap(&s, 365, 66);
    CHECK(s.settings_tab == SETTINGS_DEVICE, "... and at its right end, y 66");
    s.settings_tab = SETTINGS_DISPLAY; uint8_t theme = s.theme_mode; tap(&s, 184, 69);
    CHECK(s.settings_tab == SETTINGS_DISPLAY && s.theme_mode != theme, "y 69 is the page (the Theme row), not the strip");
    /* one level per swipe, never two */
    home_ui d = board(); d.settings_tab = SETTINGS_WIFI;
    swipe(&d, -1);
    CHECK(d.settings_tab == SETTINGS_DEVICE, "one swipe: one level");
    idle(&d, 400);
    CHECK(d.settings_tab == SETTINGS_DEVICE, "and it stays there");
    swipe(&d, +1);
    CHECK(d.settings_tab == SETTINGS_MENU, "the next swipe: the next level");
    /* the top menu ignores swipes */
    swipe(&d, -1); CHECK(d.settings_tab == SETTINGS_MENU && d.page == SETTINGS, "top menu: a swipe left does nothing");
    swipe(&d, +1); CHECK(d.settings_tab == SETTINGS_MENU && d.page == SETTINGS, "top menu: a swipe right does nothing");
    CHECK(home_settings_slide_x(&d) == 0, "and nothing moves");
  }
  /* ---- 5. What counts as a swipe ---- */
  {
    home_ui s = board(); s.settings_tab = SETTINGS_BATTERY;
    drag(&s, 200, 200, -40, 0, 8, 40);   /* 40 px, slow */
    CHECK(s.settings_tab == SETTINGS_BATTERY, "a short slow drag does nothing");
    drag(&s, 200, 150, -80, 90, 8, 40);  /* more down than across */
    CHECK(s.settings_tab == SETTINGS_BATTERY, "a diagonal drag does nothing");
    drag(&s, 200, 200, -56, 0, 8, 40);
    CHECK(s.settings_tab == SETTINGS_DEVICE, "56 px across, slow: back");
    s.settings_tab = SETTINGS_BATTERY;
    drag(&s, 200, 200, 30, 0, 3, 10);    /* 30 px at 1 px/ms */
    CHECK(s.settings_tab == SETTINGS_DEVICE, "a quick 30 px flick: back");
    s.settings_tab = SETTINGS_BATTERY;
    drag(&s, 200, 200, 30, 0, 8, 40);    /* 30 px, slow */
    CHECK(s.settings_tab == SETTINGS_BATTERY, "30 px slow is no flick");
    drag(&s, 200, 200, 20, 0, 2, 5);     /* fast but only 20 px */
    CHECK(s.settings_tab == SETTINGS_BATTERY, "under 24 px is no flick");
    /* a swipe that starts on a button never presses it */
    home_ui d = board(); d.settings_tab = SETTINGS_DISPLAY;
    settings_buttons b = home_settings_buttons(&d, d.live_now_us);
    int k = home_settings_find(&b, SA_THEME); uint8_t theme = d.theme_mode;
    drag(&d, b.t[k].x + 200, b.t[k].y + 30, -120, 0, 8, 12);
    CHECK(d.settings_tab == SETTINGS_DEVICE && d.theme_mode == theme, "a swipe that starts on the Theme row goes back and does not switch it");
    home_ui m = board(); m.settings_tab = SETTINGS_DEVICE;
    b = home_settings_buttons(&m, m.live_now_us);
    drag(&m, b.t[1].x + 100, b.t[1].y + 30, 120, 0, 8, 12);
    CHECK(m.settings_tab == SETTINGS_MENU, "a swipe that starts on a menu row goes back, not into that row");
#if WAVESHARE_AI_PLUGIN_AI
    home_ui w = board(); settings_bots(&w, 3, false, 0); w.settings_tab = SETTINGS_BOT0;
    b = home_settings_buttons(&w, w.live_now_us);
    k = home_settings_find(&b, SA_BOT0); unsigned shown = bots_shown_mask(&w.bots_off, &w.bots);
    drag(&w, b.t[k].x + 280, b.t[k].y + 36, -120, 0, 8, 12);
    CHECK(w.settings_tab == SETTINGS_ASK && bots_shown_mask(&w.bots_off, &w.bots) == shown, "a swipe that starts on the switch goes back and does not flip it");
#endif
    /* a sideways swipe that starts in the bottom quarter still goes back (the swipe up Home starts there too) */
    home_ui q = board(); q.settings_tab = SETTINGS_BATTERY;
    drag(&q, 250, 380, -120, 0, 8, 12);
    CHECK(q.settings_tab == SETTINGS_DEVICE && q.page == SETTINGS, "a sideways swipe from the bottom quarter: back");
  }
  /* ---- 6. Swiping does what Back does on that screen ---- */
  {
#if WAVESHARE_AI_PLUGIN_AI
    home_ui p; settings_state(76, &p); sync(&p);   /* the Thinking picker of bot 0 of three */
    CHECK(home_settings_screen(&p) == SS_PICK, "the picker is open");
    swipe(&p, -1);
    CHECK(p.settings_tab == SETTINGS_BOT0 && home_settings_screen(&p) == SS_BOT, "from the picker: the bot's page");
    swipe(&p, +1);
    CHECK(p.settings_tab == SETTINGS_ASK, "then the Ask sub-menu");
#endif
#if WAVESHARE_AI_PROVIDER_HERMES
    home_ui so; settings_state(13, &so); sync(&so);  /* Sign out? on the Hermes page */
    swipe(&so, +1);
    CHECK(so.settings_tab == SETTINGS_HERMES && !so.phone.confirm_signout && !so.phone.want_forget, "out of the sign-out question, still signed in");
    home_ui qr; settings_state(9, &qr); sync(&qr);   /* the sign-in QR */
    swipe(&qr, -1);
    CHECK(qr.settings_tab == SETTINGS_HERMES && !qr.phone.showing, "out of the sign-in flow: the account page");
    home_ui cd; settings_state(6, &cd); sync(&cd);   /* pairing: the code */
    swipe(&cd, -1);
    CHECK(cd.pair.want_cancel, "the code's swipe is its Cancel");
#endif
  }
  /* ---- 7. Deep links, the first screen, leaving ---- */
  {
#if WAVESHARE_AI_PROVIDER_HERMES
    home_ui s = board(); s.page = HOME;
    home_open_provider(&s, SETTINGS_HERMES);
    CHECK(s.page == SETTINGS && s.settings_tab == SETTINGS_HERMES, "a closed tile opens the account page");
    tap_back_button(&s);
    CHECK(s.settings_tab == (HAS_HA ? SETTINGS_ACCOUNTS : SETTINGS_MENU), "Back from there: the page's parent");
#endif
#if HERMES_SIGNIN
    home_ui g = board(); g.page = HOME; settings_phone(&g, PH_NONE, PHONE_FLAG_REQUIRED, 0, "", "", "");
    home_open_provider(&g, SETTINGS_HERMES);
    CHECK(g.phone.showing, "signed out: the QR opens");
    tap_back_button(&g);
    CHECK(g.settings_tab == SETTINGS_HERMES && !g.phone.showing, "Back closes the QR first");
    tap_back_button(&g);
    CHECK(g.settings_tab == (HAS_HA ? SETTINGS_ACCOUNTS : SETTINGS_MENU), "then up to the parent");
#endif
#if CAN_SHARE
    home_ui h = board(); share(&h); h.page = HOME;
    home_open_provider(&h, SETTINGS_HOME_ASSISTANT);
    CHECK(h.settings_tab == SETTINGS_HERMES, "shared: the one account page");
    swipe(&h, -1);
    CHECK(h.settings_tab == SETTINGS_MENU, "shared: its parent is the top menu");
#endif
    home_ui v = board(); v.settings_tab = SETTINGS_DISPLAY;
    v.page = HOME; idle(&v, 20); v.page = SETTINGS; idle(&v, 20);
    CHECK(v.settings_tab == SETTINGS_MENU, "leaving Settings resets to the top menu");
    home_ui u = board(); u.page = HOME; u.settings_tab = SETTINGS_WIFI;
    home_open_settings(&u);
    CHECK(u.settings_tab == SETTINGS_MENU, "a Settings visit starts on the top menu");
    home_ui w = board(); w.page = HOME;
    CHECK(pair_cmd_apply(&w, PAIR_CMD_BUTTON_A) && w.settings_tab == SETTINGS_DEVICE, "WPC1 5 presses the first row");
    CHECK(pair_cmd_apply(&w, PAIR_CMD_BACK) && w.settings_tab == SETTINGS_MENU, "WPC1 9 goes back one level, also from a sub-menu");
    CHECK(!pair_cmd_apply(&w, PAIR_CMD_BACK), "and nothing on the top menu");
  }
  /* ---- 8. Data that changes the levels: the list of bots, the sign-in, Wi-Fi ---- */
  {
#if WAVESHARE_AI_PLUGIN_AI
    home_ui s = board(); settings_bots(&s, 3, false, 0); s.settings_tab = SETTINGS_ASK;
    bots_data d = s.bots.data; d.count = 1;
    home_bots_take(&s, &d); idle(&s, 20);
    CHECK(s.settings_tab == SETTINGS_MENU, "the Ask sub-menu with one bot left: the top menu");
    home_ui b = board(); settings_bots(&b, 3, false, 0); b.settings_tab = SETTINGS_BOT1;
    d = b.bots.data; d.b[1] = d.b[2]; d.count = 2;   /* bot 1 is gone */
    home_bots_take(&b, &d); idle(&b, 20);
    CHECK(b.settings_tab == SETTINGS_ASK, "its bot gone, two left: the page goes to the Ask sub-menu");
    home_ui c = board(); settings_bots(&c, 3, false, 0); c.settings_tab = SETTINGS_BOT2;
    d = c.bots.data; d.b[0] = d.b[2]; d.count = 1;   /* only bot 2 is left */
    home_bots_take(&c, &d); idle(&c, 20);
    CHECK(c.settings_tab == SETTINGS_BOT0 && home_settings_screen(&c) == SS_BOT, "its bot left alone: the page stays with it");
    swipe(&c, -1);
    CHECK(c.settings_tab == SETTINGS_MENU, "and its parent is now the top menu");
    home_ui f = board(); f.settings_tab = SETTINGS_BOTS;
    settings_bots(&f, 2, false, 0); idle(&f, 20);
    CHECK(f.settings_tab == SETTINGS_ASK, "the waiting Bots page gives way to its parent once the list has come");
    /* the list changes while a finger is down mid-swipe: the touch ends, nothing more happens */
    home_ui g = board(); settings_bots(&g, 3, false, 0); g.settings_tab = SETTINGS_BOT1;
    for (int k = 0; k <= 5; k++) { t += 12000; home_sample(&g, t, true, 260 - 18 * k, 200); }
    CHECK(home_settings_slide_x(&g) < 0, "mid-swipe the page follows the finger");
    d = g.bots.data; d.b[1] = d.b[2]; d.count = 2;
    home_bots_take(&g, &d);
    for (int k = 6; k <= 8; k++) { t += 12000; home_sample(&g, t, true, 260 - 18 * k, 200); }
    t += 12000; home_sample(&g, t, false, 0, 0); g.live_now_us = t;
    CHECK(g.settings_tab == SETTINGS_ASK && home_settings_slide_x(&g) == 0, "its bot went away under the finger: the parent, once, nothing sliding");
#endif
#if CAN_SHARE
    home_ui a = board(); a.settings_tab = SETTINGS_ACCOUNTS;
    share(&a); idle(&a, 20);
    CHECK(a.settings_tab == SETTINGS_MENU, "Accounts open, the sign-in turns out shared: the top menu");
#endif
#if HAS_HA
    home_ui w = board(); w.settings_tab = SETTINGS_ACCOUNTS;
    w.connected = false; idle(&w, 20);
    CHECK(w.settings_tab == SETTINGS_WIFI, "Wi-Fi lost in Accounts: the Wi-Fi page (as a lost account page did)");
    tap_back_button(&w);
    CHECK(w.settings_tab == SETTINGS_DEVICE, "whose parent is Device");
    /* Wi-Fi lost during a slide: the slide never decides, it ends on the current page */
    home_ui z = board();
    tap_open(&z, SETTINGS_ACCOUNTS);
    idle(&z, 40);
    z.connected = false; idle(&z, 400);
    CHECK(z.settings_tab == SETTINGS_WIFI && home_settings_slide_x(&z) == 0, "Wi-Fi lost mid-slide: the Wi-Fi page, at rest");
#endif
  }
  /* ---- 9. The slide: both pages, the right columns, a plain last frame, rest ---- */
  {
    home_snapshot snap; memset(&snap, 0, sizeof snap); snap.px = snap_px; snap.home = snap_home;
    home_settings_slides(true);
    home_ui s = board();
    tap_open(&s, SETTINGS_DEVICE);
    idle(&s, 60);
    int x = home_settings_slide_x(&s);
    CHECK(x > 0 && x < 368, "a level opens from the right");
    home_compose(&s, px, SPARKLES_PIXELS, &snap, NULL, -1);
    home_ui child = s; home_settings_slide_end(&child);
    home_ui parent = child; parent.settings_tab = SETTINGS_MENU;
    home_render(&child, want_a, SPARKLES_PIXELS);
    home_render(&parent, want_b, SPARKLES_PIXELS);
    int bad = 0;
    for (int y = 0; y < 448; y++)
      for (int c = 0; c < 368; c++) {
        uint16_t want = c >= x ? want_a[y * 368 + c - x] : want_b[y * 368 + c - x + 368];
        bad += px[y * 368 + c] != want;
      }
    CHECK(bad == 0, "the frame: the parent left of x, the new page from x on");
    idle(&s, 220);
    CHECK(home_settings_slide_x(&s) == 0, "done in ~220 ms");
    home_ui painted = s;
    home_compose(&s, px, SPARKLES_PIXELS, &snap, NULL, -1);
    home_render(&child, want_a, SPARKLES_PIXELS);
    CHECK(!memcmp(px, want_a, sizeof px), "the last frame is the plain page");
    idle(&s, 100);
    CHECK(home_visual_equal(&painted, &s), "no frame after rest");
    /* going back by button: the parent comes in from the left */
    s.settings_tab = SETTINGS_WIFI; idle(&s, 20);
    tap_back_button(&s); idle(&s, 30);
    CHECK(s.settings_tab == SETTINGS_DEVICE && home_settings_slide_x(&s) < 0, "back by button: the parent comes in from the left");
    idle(&s, 300);
    /* the finger: 1:1 once it is no tap any more (14 px), the parent beside it on the side it comes from */
    home_ui f = board(); f.settings_tab = SETTINGS_BATTERY; idle(&f, 20);
    for (int k = 0; k <= 10; k++) { t += 10000; home_sample(&f, t, true, 300 - 10 * k, 200); }
    CHECK(home_settings_slide_x(&f) == -86 && f.settings_tab == SETTINGS_BATTERY, "100 px to the left: the page at -86, the level not changed yet");
    home_compose(&f, px, SPARKLES_PIXELS, &snap, NULL, -1);
    home_ui fc = f; home_settings_slide_end(&fc); home_render(&fc, want_a, SPARKLES_PIXELS);
    home_ui fp = fc; fp.settings_tab = SETTINGS_DEVICE; home_render(&fp, want_b, SPARKLES_PIXELS);
    bad = 0;
    for (int y = 0; y < 448; y++)
      for (int c = 0; c < 368; c++) {
        uint16_t want = c < 282 ? want_a[y * 368 + c + 86] : want_b[y * 368 + c - 282];
        bad += px[y * 368 + c] != want;
      }
    CHECK(bad == 0, "the page follows the finger, its parent comes in on the right");
    for (int k = 0; k <= 4; k++) { t += 10000; home_sample(&f, t, true, 200 + 5 * k, 200); }
    CHECK(home_settings_slide_x(&f) == -66, "back toward the start, still 1:1");
    t += 10000; home_sample(&f, t, false, 0, 0);
    CHECK(f.settings_tab == SETTINGS_DEVICE, "released: the level changes at the release");
    idle(&f, 230);
    CHECK(home_settings_slide_x(&f) == 0, "and the slide ends in <= ~220 ms");
    home_ui r = board(); r.settings_tab = SETTINGS_BATTERY; idle(&r, 20);
    for (int k = 0; k <= 4; k++) { t += 40000; home_sample(&r, t, true, 300 - 8 * k, 200); }
    t += 40000; home_sample(&r, t, false, 0, 0);
    CHECK(r.settings_tab == SETTINGS_BATTERY, "too short: it stays");
    idle(&r, 230);
    CHECK(home_settings_slide_x(&r) == 0, "and slides back");
    /* a new touch ends a slide at once on the final layout */
    home_ui n = board();
    tap_open(&n, SETTINGS_DEVICE);
    t += 20000; home_sample(&n, t, true, 184, 300);
    CHECK(home_settings_slide_x(&n) == 0 && n.settings_tab == SETTINGS_DEVICE, "a new touch ends the slide on the final layout");
    t += 20000; home_sample(&n, t, false, 0, 0);
    /* without the buffers: the level just changes */
    home_settings_slides(false);
    home_ui o = board();
    tap_open(&o, SETTINGS_DEVICE);
    CHECK(o.settings_tab == SETTINGS_DEVICE && home_settings_slide_x(&o) == 0, "no buffers: no slide");
    home_compose(&o, px, SPARKLES_PIXELS, NULL, NULL, -1);
    home_ui oc = o; home_render(&oc, want_a, SPARKLES_PIXELS);
    CHECK(!memcmp(px, want_a, sizeof px), "no buffers: the plain page");
    home_settings_slides(true);
  }
  /* ---- 9b. The circle of the swipe Home never shows a page half way through its slide ---- */
  {
    home_settings_slides(true);
    /* sideways first, so the page follows, then up: the circle opens over the plain page */
    for (int way = -1; way <= 1; way += 2) {
      task_new();
      home_ui s = board(); s.settings_tab = SETTINGS_BATTERY; idle(&s, 20);
      memcpy(want_a, task_frame(&s), sizeof want_a);
      for (int k = 0; k <= 3; k++) { t += 10000; home_sample(&s, t, true, 184 + way * 10 * k, 380); task_frame(&s); }
      CHECK(home_settings_slide_x(&s) != 0 && task_.last_page == -1, "a picture of two pages side by side is no picture of the page");
      for (int k = 1; k <= 14; k++) { t += 10000; home_sample(&s, t, true, 184 + way * 30, 380 - 12 * k); task_frame(&s); }
      CHECK(home_blob_shown(&s) && !differ(snap_px, want_a), "sideways, then up: the circle opens over the plain page");
      t += 10000; home_sample(&s, t, false, 0, 0);
    }
    /* Back, and at once the swipe up: over the plain menu, however far the slide was */
    for (int wait = 10; wait <= 210; wait += 40) {
      task_new();
      home_ui s = board(); s.settings_tab = SETTINGS_BATTERY; idle(&s, 20); task_frame(&s);
      tap_back_button(&s); task_frame(&s);
      for (int k = 0; k < wait / 10; k++) { idle(&s, 10); task_frame(&s); }
      home_ui plain = s; home_settings_slide_end(&plain); home_render(&plain, want_a, SPARKLES_PIXELS);
      for (int k = 0; k <= 12; k++) { t += 10000; home_sample(&s, t, true, 184, 400 - 14 * k); if (home_blob_shown(&s)) task_frame(&s); }   /* (still busy with the slide before) */
      CHECK(home_blob_shown(&s) && !differ(snap_px, want_a), "Back, then up at once: the circle opens over the plain menu");
      t += 10000; home_sample(&s, t, false, 0, 0);
    }
  }
  /* ---- 9c. A touch is a tap or it moves the page, never both ---- */
  for (int way = -1; way <= 1; way += 2)
    for (int roll = 0; roll <= 20; roll++) {
      home_ui s = board(); s.settings_tab = SETTINGS_DISPLAY; idle(&s, 20);
      const settings_buttons b = home_settings_buttons(&s, t); const int k = home_settings_find(&b, SA_THEME);
      const int x = b.t[k].x + b.t[k].w / 2, y = b.t[k].y + b.t[k].h / 2, was = s.theme_mode;
      t += 10000; home_sample(&s, t, true, x, y);
      t += 30000; home_sample(&s, t, true, x + way * roll, y);
      const bool moved = home_settings_slide_x(&s) != 0;
      t += 30000; home_sample(&s, t, true, x + way * roll, y);
      t += 10000; home_sample(&s, t, false, 0, 0);
      const bool pressed = s.theme_mode != was;
      CHECK(moved == (roll > 14) && pressed == !moved, "up to 14 px a tap and the page stands, from 15 px on the page moves and nothing is pressed");
    }
  /* ---- 9d. A second tap while the next screen still slides in presses nothing there; a swipe still counts ---- */
  {
    home_settings_slides(true);
    static const int from[] = {SETTINGS_MENU, SETTINGS_DEVICE, SETTINGS_ASK, SETTINGS_DISPLAY, SETTINGS_BATTERY, SETTINGS_SPARKLES};
    int doubles = 0, swipes = 0;
    for (unsigned p = 0; p < sizeof from / sizeof *from; p++) {
      home_ui base = board(); base.settings_tab = (settings_page)from[p]; idle(&base, 20);
      const settings_buttons b = home_settings_buttons(&base, t);
      for (int k = 0; k < b.count; k++) {
        const int x = b.t[k].x + b.t[k].w / 2, y = b.t[k].y + b.t[k].h / 2;
        home_ui once = base; t += 10000; home_sample(&once, t, true, x, y); t += 40000; home_sample(&once, t, false, 0, 0);
        if (!home_settings_page(&once) || !home_settings_slide_x(&once)) continue;              /* this one opens no other screen */
        for (int wait = 20; wait <= 160; wait += 20) {
          home_ui two = once, still = once; const int64_t at = t;
          for (int q = 0; q < wait; q += 10) { t += 10000; home_sample(&two, t, false, 0, 0); home_sample(&still, t, false, 0, 0); }
          if (!home_settings_slide_x(&two)) { t = at; break; }
          t += 10000; home_sample(&two, t, true, x, y); home_sample(&still, t, false, 0, 0); t += 40000; home_sample(&two, t, false, 0, 0); home_sample(&still, t, false, 0, 0);
          idle(&two, 300); t -= 300000; idle(&still, 300);
          CHECK(two.settings_tab == still.settings_tab && two.theme_mode == still.theme_mode && two.accent == still.accent && two.bot_pick == still.bot_pick && two.page == still.page, "a second tap while the next screen slides in presses nothing on it");
          doubles++; t = at;
        }
        { home_ui w = once; t += 30000; home_sample(&w, t, false, 0, 0); const settings_page on = w.settings_tab;                 /* at once swiped back: that counts */
          if (on != SETTINGS_MENU && home_settings_slide_x(&w)) { t += 10000; home_sample(&w, t, true, 90, 220); for (int q = 1; q <= 8; q++) { t += 10000; home_sample(&w, t, true, 90 + 20 * q, 220); } t += 10000; home_sample(&w, t, false, 0, 0); idle(&w, 300);
            CHECK(w.settings_tab != on || w.bot_pick != once.bot_pick, "a swipe that begins while it slides in still goes back"); swipes++; } }
      }
    }
    CHECK(doubles > 20 && swipes > 5, "looked at enough of them"); printf("settings_tree: %d second taps, %d swipes during a slide\n", doubles, swipes);
  }
  /* ---- 9e. The finger goes back over where it came down: the page stays with it, never on the other side, without a jump ---- */
  for (int way = -1; way <= 1; way += 2) {
    home_settings_slides(true);
    home_ui s = board(); s.settings_tab = SETTINGS_BATTERY; idle(&s, 20);
    t += 10000; home_sample(&s, t, true, 184, 220);
    int was = 0, wrong = 0, jumps = 0;
    for (int k = 1; k <= 120; k++) {                                              /* 40 px out, back, and 40 px out the other way */
      const int dx = way * (k <= 40 ? k : 80 - k);
      t += 10000; home_sample(&s, t, true, 184 + dx, 220);
      const int x = home_settings_slide_x(&s), past = abs(dx) - 14;
      wrong += x != (past > 0 ? (dx < 0 ? -past : past) : 0); jumps += abs(x - was) > 1; was = x;
    }
    CHECK(wrong == 0 && jumps == 0, "the finger goes back over where it came down: the page goes with it, px by px");
    t += 10000; home_sample(&s, t, false, 0, 0); idle(&s, 300);
  }
  /* ---- 10. The '<' and the title ---- */
  {
    home_ui s = board(); s.settings_tab = SETTINGS_DEVICE;
    settings_record rec; memset(&rec, 0, sizeof rec); set_rec = &rec;
    home_render(&s, px, SPARKLES_PIXELS); set_rec = NULL;
    int lt = -1, title = -1;
    for (int k = 0; k < rec.count; k++) { if (!strcmp(rec.t[k].text, "<")) lt = k; if (!strcmp(rec.t[k].text, "Device")) title = k; }
    CHECK(lt >= 0 && title >= 0 && rec.t[lt].x + rec.t[lt].w <= rec.t[title].x && rec.t[lt].y < 68 && rect_safe(rec.t[lt].x, rec.t[lt].y, rec.t[lt].w, rec.t[lt].h),
          "a '<' before the title, inside the safe area");
    CHECK(title >= 0 && rec.t[title].x + rec.t[title].w <= 282, "the title ends before the low power icon");
    home_ui m = board();
    memset(&rec, 0, sizeof rec); set_rec = &rec;
    home_render(&m, px, SPARKLES_PIXELS); set_rec = NULL;
    lt = -1;
    for (int k = 0; k < rec.count; k++) if (!strcmp(rec.t[k].text, "<")) lt = k;
    CHECK(lt < 0, "the top menu has no '<'");
  }
  if (fails) { printf("settings_tree: %d rule(s) broken\n", fails); return 1; }
  puts("settings_tree: top menu of at most 4 services, sub-menus, one level back by Back / title / swipe either way, the slide, deep links, data changes, every build fits: PASS");
  return 0;
}
