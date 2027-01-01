/* Settings menus (settings_menu.h): Settings opens on a short top menu, one row per service (Device, Sparkles, Ask, Accounts;
 * ONE account row when the sign-in is shared), and a service with more than one page opens its sub-menu (Device: Wi-Fi,
 * Display, Sound, Battery). Each row is an icon, a name and the current value. A tap opens the row's sub-menu or page,
 * every level goes back ONE level (Back, the title strip, a sideways swipe), no menu is longer than the screen (nothing
 * scrolls, no row is ever cut or in the bottom Home band), and the swipe-up Home gesture from that band still works. Also:
 * the longest names, no Wi-Fi, no provider, WPC1 / home_open_* entry points, and the state of a visit (the next visit starts
 * on the top menu). The tree itself, the swipe and the slide: settings_tree_test.c. */
#include <assert.h>
#include <stdio.h>
#include "settings_states.h"
#include "pair_usb.h"

static uint16_t px[SPARKLES_PIXELS];
static void tap(home_ui *s, int x, int y) {
  int64_t t = s->input.stamp_us + 20000;
  home_sample(s, t, true, x, y);
  home_sample(s, t + 40000, false, x, y);
  s->input.stamp_us = t + 60000;
  s->live_now_us = s->input.stamp_us;
}
static void drag(home_ui *s, int x0, int y0, int x1, int y1) {
  int64_t t = s->input.stamp_us + 20000;
  int steps = 6;
  for (int k = 0; k <= steps; k++) home_sample(s, t + k * 10000, true, x0 + (x1 - x0) * k / steps, y0 + (y1 - y0) * k / steps);
  home_sample(s, t + (steps + 1) * 10000, false, x1, y1);
  s->input.stamp_us = t + (steps + 2) * 10000;
  s->live_now_us = s->input.stamp_us;
}
static int find_row(const home_ui *s, int page) {
  settings_buttons b = home_settings_buttons(s, s->live_now_us);
  for (int k = 0; k < b.count; k++)
    if (b.t[k].action == SA_OPEN && b.t[k].page == page) return k;
  return -1;
}
static void tap_row(home_ui *s, int page) {
  settings_buttons b = home_settings_buttons(s, s->live_now_us);
  int k = find_row(s, page);
  assert(k >= 0);
  tap(s, b.t[k].x + b.t[k].w / 2, b.t[k].y + b.t[k].h / 2);
}
static int tap_back(home_ui *s) {
  settings_buttons b = home_settings_buttons(s, s->live_now_us);
  for (int k = 0; k < b.count; k++)
    if (b.t[k].action == SA_MENU || b.t[k].action == SA_BACK || b.t[k].action == SA_CANCEL || b.t[k].action == SA_SIGNOUT_NO) {
      tap(s, b.t[k].x + b.t[k].w / 2, b.t[k].y + b.t[k].h / 2);
      return k;
    }
  return -1;
}
static bool rect_safe(int x, int y, int w, int h) {
  for (int yy = y; yy < y + h; yy++)
    for (int xx = x; xx < x + w; xx++)
      if (!set_safe_px(xx, yy)) return false;
  return true;
}
static int pages_listed(const settings_list *l, int *pages) {
  for (int i = 0; i < l->n; i++) pages[i] = l->it[i].page;
  return l->n;
}
static const char *value_of(const settings_list *l, int page) {
  for (int i = 0; i < l->n; i++)
    if (l->it[i].page == page) return l->it[i].value;
  return NULL;
}
static home_ui menu_board(void) {
  home_ui s;
  settings_state(54, &s);  /* connected, signed in, the top menu */
  return s;
}
static home_ui device_menu(void) {
  home_ui s = menu_board();
  s.settings_tab = SETTINGS_DEVICE;
  return s;
}
static const int menus[] = {SETTINGS_MENU, SETTINGS_DEVICE, SETTINGS_ASK, SETTINGS_ACCOUNTS};

int main(void) {
  /* ---- 1. The rows: order, values ---- */
  {
    home_ui s = menu_board();
    settings_list l;
    home_menu_items(&s, &l);
    int pages[SET_MENU_MAX], n = pages_listed(&l, pages);
    assert(home_settings_screen(&s) == SS_MENU && s.settings_tab == SETTINGS_MENU && SETTINGS_MENU == SETTINGS_TABS);
    assert(!strcmp(l.it[0].name, "Device") && pages[0] == SETTINGS_DEVICE);
    assert(n == 1 + WAVESHARE_AI_PLUGIN_SPARKLES + WAVESHARE_AI_PLUGIN_AI + (WAVESHARE_AI_PROVIDER_HERMES || WAVESHARE_AI_PROVIDER_HOME_ASSISTANT));
    /* the Device sub-menu */
    home_ui d = device_menu();
    home_menu_items(&d, &l);
    n = pages_listed(&l, pages);
    assert(n == 3 + WAVESHARE_AI_PLUGIN_AI);
    assert(pages[0] == SETTINGS_WIFI && pages[1] == SETTINGS_DISPLAY && (!WAVESHARE_AI_PLUGIN_AI || pages[2] == SETTINGS_SOUND) && pages[n - 1] == SETTINGS_BATTERY);
    /* values: plain words, the way the brief shows them */
    assert(!strcmp(value_of(&l, SETTINGS_WIFI), "Home-Wi-Fi 5GHz Upstairs"));       /* the network name */
    assert(!strcmp(value_of(&l, SETTINGS_DISPLAY), "Light, Orange"));
    assert(!strcmp(value_of(&l, SETTINGS_BATTERY), "64%"));
    if (WAVESHARE_AI_PLUGIN_AI) assert(!strcmp(value_of(&l, SETTINGS_SOUND), "Click on"));
    /* what drives the Sparkles is the Sparkles row's value (22 small characters fit) */
    if (WAVESHARE_AI_PLUGIN_SPARKLES) {
      for (int m = SPARKLE_OFF; m <= SPARKLE_HA; m++) assert(strlen(sparkle_mode_label((sparkle_mode)m)) <= 22);
      home_ui q = s;
      home_menu_items(&q, &l);
      assert(!strcmp(value_of(&l, SETTINGS_SPARKLES), "Hermes sessions"));
      q.session_src = SPARKLE_SRC_HA;
      home_menu_items(&q, &l);
      assert(!strcmp(value_of(&l, SETTINGS_SPARKLES), WAVESHARE_AI_PLUGIN_HOME_ASSISTANT ? "Home Assistant" : "Hermes sessions"));
      q.session_off = true;
      home_menu_items(&q, &l);
      assert(!strcmp(value_of(&l, SETTINGS_SPARKLES), "Off"));
    }
    home_menu_items(&s, &l);
    if (WAVESHARE_AI_PROVIDER_HERMES && !WAVESHARE_AI_PROVIDER_HOME_ASSISTANT) assert(!strcmp(value_of(&l, SETTINGS_HERMES), "Signed in"));
    if (WAVESHARE_AI_PROVIDER_HERMES && WAVESHARE_AI_PROVIDER_HOME_ASSISTANT) assert(!strcmp(value_of(&l, SETTINGS_ACCOUNTS), "Signed in"));
    /* every row of every menu has an icon and a name */
    for (int m = 0; m < 4; m++) {
      home_ui t = s;
      settings_bots(&t, 3, false, 0);
      t.settings_tab = (settings_page)menus[m];
      home_menu_items(&t, &l);
      for (int i = 0; i < l.n; i++) assert(l.it[i].icon != SET_ICON_NONE && l.it[i].name[0]);
    }
    /* the other states of the same values */
    home_ui t = d;
    t.battery.vbus = t.battery.charging = true;
    home_menu_items(&t, &l);
    assert(!strcmp(value_of(&l, SETTINGS_BATTERY), "64%, charging"));
    t.battery.vbus = t.battery.charging = false;
    t.battery.low = true;
    t.battery.percent = 8;
    home_menu_items(&t, &l);
    assert(!strcmp(value_of(&l, SETTINGS_BATTERY), "8%, low power"));
    t.battery = (battery_view){0};
    home_menu_items(&t, &l);
    assert(!strcmp(value_of(&l, SETTINGS_BATTERY), "Checking..."));
    t.battery = (battery_view){.known = true, .ok = true, .present = false, .percent = -1};
    home_menu_items(&t, &l);
    assert(!strcmp(value_of(&l, SETTINGS_BATTERY), "Not detected"));
    t = d;
    t.theme_mode = THEME_DARK;
    t.accent = 1;
    home_menu_items(&t, &l);
    assert(!strcmp(value_of(&l, SETTINGS_DISPLAY), "Dark, Blue"));
    t = d;
    t.connected = false;
    t.saved = false;
    t.credentials.ssid[0] = 0;
    home_menu_items(&t, &l);
    assert(!strcmp(value_of(&l, SETTINGS_WIFI), "Not set up"));
    t.saved = true;
    home_menu_items(&t, &l);
    assert(!strcmp(value_of(&l, SETTINGS_WIFI), "Joining..."));
    t = s;
    t.phone.st.state = PH_NONE;
    home_menu_items(&t, &l);
    if (WAVESHARE_AI_PROVIDER_HERMES && !WAVESHARE_AI_PROVIDER_HOME_ASSISTANT) assert(!strcmp(value_of(&l, SETTINGS_HERMES), "Not signed in"));
    if (WAVESHARE_AI_PROVIDER_HERMES && WAVESHARE_AI_PROVIDER_HOME_ASSISTANT) assert(!strcmp(value_of(&l, SETTINGS_ACCOUNTS), "1 of 2 signed in"));
  }
  /* ---- 2. The account row only with Wi-Fi up and a provider built; one account page when the sign-in is shared ---- */
  {
    home_ui s = menu_board(), o = s;
    o.connected = false;
    settings_list l;
    home_menu_items(&o, &l);
    int pages[SET_MENU_MAX], n = pages_listed(&l, pages);
    assert(n == 1 + WAVESHARE_AI_PLUGIN_SPARKLES + WAVESHARE_AI_PLUGIN_AI && !value_of(&l, SETTINGS_HERMES) && !value_of(&l, SETTINGS_HOME_ASSISTANT));
    for (int i = 0; i < l.n; i++) assert(strcmp(l.it[i].name, "Accounts"));  /* no empty group */
    home_ui sh;
    settings_state(58, &sh);  /* shared sign-in, dark */
    home_menu_items(&sh, &l);
    n = pages_listed(&l, pages);
    assert(n == 1 + WAVESHARE_AI_PLUGIN_SPARKLES + WAVESHARE_AI_PLUGIN_AI + (WAVESHARE_AI_PROVIDER_HERMES ? 1 : 0) && !value_of(&l, SETTINGS_HOME_ASSISTANT) && !value_of(&l, SETTINGS_ACCOUNTS));
    if (WAVESHARE_AI_PROVIDER_HERMES && WAVESHARE_AI_PROVIDER_HOME_ASSISTANT) assert(strstr(value_of(&l, SETTINGS_HERMES), "both"));
    /* a tap on a provider row without Wi-Fi opens nothing (and there is no such row to tap) */
    assert(find_row(&o, SETTINGS_HERMES) < 0 && find_row(&o, SETTINGS_ACCOUNTS) < 0 && !home_settings_open(&o, SETTINGS_HERMES) && !home_settings_open(&o, SETTINGS_ACCOUNTS) && o.settings_tab == SETTINGS_MENU);
  }
  /* ---- 3. Geometry: every menu, rows >= 72 px (the brief says 64), whole, safe, apart, below the title, above the Home band ---- */
  for (int i = 0; i < SETTINGS_STATES; i++)
    for (int m = 0; m < 4; m++) {
      home_ui s;
      settings_state(i, &s);
      if (!home_settings_tab_reachable(&s, menus[m])) continue;
      s.settings_tab = (settings_page)menus[m];
      s.phone.showing = s.phone.confirm_signout = false;
      settings_list l;
      home_menu_items(&s, &l);
      assert(l.n >= 1 && l.n <= SET_MENU_MAX && !home_menu_scrolls(&s));
      settings_buttons b = home_settings_buttons(&s, s.live_now_us);
      assert(b.count == l.n);   /* every row on screen: nothing to scroll */
      int prev_end = 0;
      for (int k = 0; k < b.count; k++) {
        const settings_target *t = &b.t[k];
        assert(t->action == SA_OPEN && t->h >= 64 && t->h >= SET_BTN_MIN_H && t->w >= SET_BTN_MIN_W && rect_safe(t->x, t->y, t->w, t->h));
        assert(t->y >= SET_MENU_TOP && t->y + t->h <= 448 - SET_HOME_BAND - 8);
        assert(t->y >= prev_end + 12 && t->y >= 60 + 8);  /* 12 px apart, clear of the title */
        prev_end = t->y + t->h;
        assert(t->icon != SET_ICON_NONE && t->label[0] && t->page >= 0 && t->page < SETTINGS_LEVELS && t->page == l.it[k].page);
      }
    }
  /* ---- 4. Rendered: everything drawn is inside the safe area, the menu draws the rows' texts, long names are
   *         shortened with ... and never run into the chevron or out of the card ---- */
  for (int i = 54; i < SETTINGS_STATES; i++)
    for (int m = 0; m < 4; m++) {
      home_ui s;
      settings_state(i, &s);
      if (!home_settings_menu(s.settings_tab) || !home_settings_tab_reachable(&s, menus[m])) continue;
      s.settings_tab = (settings_page)menus[m];
      settings_record rec;
      memset(&rec, 0, sizeof rec);
      set_rec = &rec;
      assert(home_render(&s, px, SPARKLES_PIXELS));
      set_rec = NULL;
      settings_buttons b = home_settings_buttons(&s, s.live_now_us);
      int ink = 0;
      for (int y = 0; y < 448; y++)
        for (int x = 0; x < 368; x++)
          if (px[y * 368 + x] != PHONE_BG) {
            ink++;
            assert(set_safe_px(x, y));
          }
      assert(ink > 1500 && rec.count > 0 && !rec.overflow);
      for (int k = 0; k < rec.count; k++) {
        const settings_text *t = &rec.t[k];
        assert(rect_safe(t->x, t->y, t->w, t->h) && !t->truncated && t->scale >= 1);
        for (int j = 0; j < b.count; j++) {  /* a row's text is inside its row, left of the chevron room */
          const settings_target *u = &b.t[j];
          bool inside = t->x >= u->x && t->y >= u->y && t->x + t->w <= u->x + u->w && t->y + t->h <= u->y + u->h;
          bool clear = t->y >= u->y + u->h + 8 || u->y >= t->y + t->h + 8 || t->x >= u->x + u->w + 8 || u->x >= t->x + t->w + 8;
          assert(inside || clear);
          if (inside && t->scale >= 1 && strcmp(t->text, ">")) assert(t->x + t->w <= u->x + u->w - SET_MENU_CHEV_W);
        }
        for (int j = 0; j < k; j++) {
          const settings_text *u = &rec.t[j];
          assert(t->y >= u->y + u->h + 4 || u->y >= t->y + t->h + 4 || t->x >= u->x + u->w + 4 || u->x >= t->x + t->w + 4);
        }
      }
      /* a row's name is in the big font when it fits (11 characters), else the body font; its value is the body font */
      for (int j = 0; j < b.count; j++) {
        bool name = false, value = false;
        for (int k = 0; k < rec.count; k++) {
          if (!strcmp(rec.t[k].text, b.t[j].label) && rec.t[k].x >= b.t[j].x && rec.t[k].y >= b.t[j].y &&
              rec.t[k].y < b.t[j].y + b.t[j].h && rec.t[k].scale == ((int)strlen(b.t[j].label) * 18 <= SET_MENU_TEXT_W ? 2 : 1))
            name = true;
          if (b.t[j].value[0] && rec.t[k].scale == 1 && rec.t[k].x >= b.t[j].x && rec.t[k].y >= b.t[j].y && rec.t[k].y < b.t[j].y + b.t[j].h &&
              rec.t[k].x == b.t[j].x + SET_MENU_TEXT_X && rec.t[k].y > b.t[j].y + 20)
            value = true;
        }
        assert(name && (value || !b.t[j].value[0]));
      }
    }
  /* the longest names: a 32-character network, a 32-character account name, the longest account label */
  {
    home_ui s;
    settings_state(57, &s);
    settings_list l;
    for (int m = 0; m < 4; m++) {
      s.settings_tab = (settings_page)menus[m];
      home_menu_items(&s, &l);
      for (int i = 0; i < l.n; i++) {
        char shown[SET_VALUE_LEN];
        set_fit(l.it[i].value, shown, sizeof shown, SET_MENU_COLS);
        assert((int)strlen(shown) <= SET_MENU_COLS && strlen(shown) >= 1);
        if (strlen(l.it[i].value) > (size_t)SET_MENU_COLS) assert(!strcmp(shown + strlen(shown) - 3, "..."));
      }
      if (menus[m] == SETTINGS_DEVICE) assert(value_of(&l, SETTINGS_WIFI) && strlen(value_of(&l, SETTINGS_WIFI)) >= 32);
    }
    char shown[SET_VALUE_LEN];
    set_fit("Home-Wi-Fi 5GHz Upstairs Office1", shown, sizeof shown, 22);
    assert(!strcmp(shown, "Home-Wi-Fi 5GHz Upsta...") || strlen(shown) == 22);
    set_fit("Short", shown, sizeof shown, 22);
    assert(!strcmp(shown, "Short"));
  }
  /* ---- 5. Navigation: a tap opens the row's level, Back returns to the menu it was opened from, every row of every menu ---- */
  {
    for (int m = 0; m < 4; m++)
      for (int bots = 0; bots <= 3; bots += 3) {
        home_ui s = menu_board();
        if (bots) settings_bots(&s, bots, false, 0);
        if (!home_settings_tab_reachable(&s, menus[m])) continue;
        s.settings_tab = (settings_page)menus[m];
        settings_buttons b = home_settings_buttons(&s, s.live_now_us);
        for (int k = 0; k < b.count; k++) {
          home_ui p = s;
          int page = b.t[k].page;
          tap(&p, b.t[k].x + b.t[k].w / 2, b.t[k].y + b.t[k].h / 2);
          assert(p.page == SETTINGS && (int)p.settings_tab == page);
          if (home_settings_menu(page)) assert(home_settings_back(&p));   /* a sub-menu has no Back button: no room */
          else assert(tap_back(&p) >= 0);
          assert(p.page == SETTINGS && (int)p.settings_tab == menus[m] && home_settings_screen(&p) == SS_MENU);
        }
      }
    /* the Back is the last control on every page, in the same place */
    for (int page = SETTINGS_WIFI; page < SETTINGS_TABS; page++) {
      home_ui p = menu_board();
      if (!home_settings_open(&p, page)) continue;
      settings_buttons b = home_settings_buttons(&p, p.live_now_us);
      int k = -1;
      for (int j = 0; j < b.count; j++)
        if (b.t[j].action == SA_MENU) k = j;
      assert(k == b.count - 1 && b.t[k].y == SET_BACK_Y && !strcmp(b.t[k].label, "Back") && b.t[k].h >= SET_BTN_MIN_H && b.t[k].w >= SET_BTN_MIN_W);
    }
    /* swiping sideways goes back one level, either way; on the top menu it does nothing (a menu row must not be mistaken for a tap) */
    home_ui p = menu_board();
    drag(&p, 300, 220, 190, 222);
    assert(p.page == SETTINGS && p.settings_tab == SETTINGS_MENU);
    drag(&p, 70, 220, 180, 222);
    assert(p.settings_tab == SETTINGS_MENU);
    p.settings_tab = SETTINGS_DISPLAY;
    drag(&p, 300, 220, 190, 222);
    assert(p.settings_tab == SETTINGS_DEVICE);
    drag(&p, 70, 220, 180, 222);
    assert(p.settings_tab == SETTINGS_MENU);
  }
  /* ---- 6. Nothing scrolls: a finger that goes up or down on a menu moves nothing and opens nothing ---- */
  {
    for (int m = 0; m < 2; m++) {
      home_ui s = menu_board();
      s.settings_tab = (settings_page)menus[m];
      home_ui before = s;
      drag(&s, 180, 320, 180, 120);  /* finger up (above the lowest quarter: from there it is the way Home) */
      assert(s.page == SETTINGS && s.settings_tab == before.settings_tab && home_visual_equal(&before, &s));
      drag(&s, 180, 120, 180, 320);  /* finger down */
      assert(s.settings_tab == before.settings_tab && home_visual_equal(&before, &s));
    }
    /* a small wobble is still a tap on the row under it; a wobble between rows taps nothing */
    home_ui w = menu_board();
    drag(&w, 180, 100, 184, 108);
    assert(w.settings_tab == SETTINGS_DEVICE);
    home_ui w2 = menu_board();
    drag(&w2, 180, 146, 184, 148);  /* the 12 px gap between rows 1 and 2 */
    assert(w2.settings_tab == SETTINGS_MENU);
    /* a drag that starts on a row and moves far up does not open that row */
    home_ui d = menu_board();
    settings_buttons b = home_settings_buttons(&d, d.live_now_us);
    drag(&d, b.t[1].x + 100, b.t[1].y + 30, b.t[1].x + 100, b.t[1].y - 60);
    assert(d.settings_tab == SETTINGS_MENU);
    /* the open level is part of the picture; a menu at rest is a still picture */
    home_ui e = menu_board(), f = device_menu();
    assert(!home_visual_equal(&e, &f));
    assert(home_render(&e, px, SPARKLES_PIXELS));
    f = e;
    f.input.scene.time += 5.f;
    assert(home_visual_equal(&e, &f));
  }
  /* ---- 7. The bottom of the screen keeps the swipe-up Home gesture on every menu ---- */
  {
    for (int m = 0; m < 2; m++) {
      home_ui s = menu_board();
      s.settings_tab = (settings_page)menus[m];
      int64_t t = s.input.stamp_us + 20000;
      home_sample(&s, t, true, 184, 440);
      home_sample(&s, t + 20000, true, 184, 224);
      home_sample(&s, t + 40000, false, 184, 224);
      assert(s.page == HOME);
    }
    home_ui q = menu_board();
    settings_buttons b = home_settings_buttons(&q, q.live_now_us);
    for (int k = 0; k < b.count; k++) assert(b.t[k].y + b.t[k].h <= 448 - SET_HOME_BAND - 8);
  }
  /* ---- 8. Entry points: a tile, WLV1 page 2, a closed tile's sign-in, WPC1 ---- */
  {
    /* a Settings visit starts on the top menu; an unconfigured board on the Wi-Fi page (it says how Wi-Fi is set up) */
    home_ui s;
    settings_state(12, &s);
    s.page = HOME;
    s.settings_tab = SETTINGS_SOUND;
    home_open_settings(&s);
    assert(s.page == SETTINGS && s.settings_tab == SETTINGS_MENU);
    home_ui u;
    settings_state(12, &u);
    u.saved = u.hotspot_saved = false;
    home_open_settings(&u);
    assert(u.settings_tab == SETTINGS_WIFI);
    /* leaving Settings (the Home swipe, a page change, WLV1) forgets the open level: the next visit starts on the top menu */
    home_ui v;
    settings_state(12, &v);
    v.settings_tab = SETTINGS_DISPLAY;
    v.page = HOME;
    home_settings_tick(&v);
    v.page = SETTINGS;  /* the USB page select (WLV1 page 2) sets just the page */
    home_settings_tick(&v);
    assert(v.settings_tab == SETTINGS_MENU);
    /* a provider tile's fix opens that provider's page straight away; without Wi-Fi the Wi-Fi page */
    home_ui p;
    settings_state(12, &p);
    p.page = HOME;
    home_open_provider(&p, SETTINGS_HERMES);
    assert(p.page == SETTINGS && p.settings_tab == (WAVESHARE_AI_PROVIDER_HERMES ? SETTINGS_HERMES : SETTINGS_MENU));
    p.connected = false;
    home_open_provider(&p, SETTINGS_HERMES);
    assert(p.settings_tab == SETTINGS_WIFI);
    /* WPC1 5 / 6 press the first / second row; 9 goes back one level and does nothing on the top menu */
    home_ui w = menu_board();
    w.page = HOME;
    assert(pair_cmd_apply(&w, PAIR_CMD_BUTTON_A) && w.page == SETTINGS && w.settings_tab == SETTINGS_DEVICE);
    assert(pair_cmd_apply(&w, PAIR_CMD_BUTTON_B) && w.settings_tab == SETTINGS_DISPLAY);
    assert(pair_cmd_apply(&w, PAIR_CMD_BACK) && w.settings_tab == SETTINGS_DEVICE);
    assert(pair_cmd_apply(&w, PAIR_CMD_BACK) && w.settings_tab == SETTINGS_MENU);
    assert(!pair_cmd_apply(&w, PAIR_CMD_BACK) && w.settings_tab == SETTINGS_MENU);
    home_ui h = menu_board();
    h.page = HOME;
    assert(!pair_cmd_apply(&h, PAIR_CMD_BACK));  /* not in Settings */
    /* 9 closes a sign-in QR / confirmation through its own Back first, then goes up to the page's menu */
    const int accounts = WAVESHARE_AI_PROVIDER_HOME_ASSISTANT ? SETTINGS_ACCOUNTS : SETTINGS_MENU;
    home_ui qh;
    settings_state(9, &qh);
    assert(pair_cmd_apply(&qh, PAIR_CMD_BACK) && !qh.phone.showing && qh.settings_tab == SETTINGS_HERMES);
    assert(pair_cmd_apply(&qh, PAIR_CMD_BACK) && (int)qh.settings_tab == accounts);
    home_ui co;
    settings_state(13, &co);
    assert(pair_cmd_apply(&co, PAIR_CMD_BACK) && !co.phone.confirm_signout && co.settings_tab == SETTINGS_HERMES);
    /* the menus do not open a sign-in QR by themselves; the account's page does (once) */
    home_ui m;
    settings_state(59, &m);  /* the top menu, Hermes signed out */
    m.auto_qr = false;
    tap(&m, 5, 5);
    assert(m.settings_tab == SETTINGS_MENU && !m.phone.showing && !m.phone.want_start);
    if (WAVESHARE_AI_PROVIDER_HOME_ASSISTANT) {
      tap_row(&m, SETTINGS_ACCOUNTS);
      assert(m.settings_tab == SETTINGS_ACCOUNTS && !m.phone.showing && !m.phone.want_start);
    }
    tap_row(&m, SETTINGS_HERMES);
    assert(m.settings_tab == SETTINGS_HERMES);
    tap(&m, 184, 440);   /* a touch in the Home band: nothing but a sample */
    assert(m.phone.showing && m.phone.want_start);
  }
  puts("settings_menu: a top menu of services with icon + name + value, sub-menus, one account page when shared, every menu whole (nothing scrolls), Back one level on every page, sideways swipe back, Home gesture, entry points, longest names: PASS");
  return 0;
}
