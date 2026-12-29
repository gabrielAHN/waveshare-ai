/* Settings pages: Wi-Fi, Display, Sound, Battery (the device core), then the Bots page (one page per bot once the bridge's
 * list has come, in its place), then one tab per provider -- Hermes (titled
 * WAVESHARE_AI_HERMES_ACCOUNT_NAME), Home Assistant (titled WAVESHARE_AI_HOME_ASSISTANT_ACCOUNT_NAME) -- in that swipe
 * order. Battery is core (every build, with or without Wi-Fi), has no targets, and repaints only when the
 * battery reading visibly changes. Through the real swipe path (home_sample) and renderer. */
#include <assert.h>
#include <stdio.h>
#include "home_render.h"

static int64_t t = 1000000;
static void swipe(home_ui *s, int dir) {  /* dir +1 = next page (finger moves left) */
  for (int j = 0; j <= 8; j++) { t += 10000; home_sample(s, t, true, 184 - dir * 12 * j, 220); }
  t += 10000; home_sample(s, t, false, 0, 0);
}
static home_ui board(bool wifi) {
  home_ui s; memset(&s, 0, sizeof s);
  s.page = SETTINGS; s.connected = s.saved = wifi;
  s.pair.state = PAIR_ENROLLED_UNPAIRED; s.pair.live_http = 200;
  s.phone.st.valid = true; s.phone.st.state = PH_AUTHORIZED; s.phone.st.flags = PHONE_FLAG_REQUIRED;
  s.phone_ha.st = s.phone.st;
  s.input.stamp_us = s.live_now_us = t;
  return s;
}
/* The pages the Settings menu lists: one row each. */
static int menu_pages(const home_ui *s) {
  settings_list l;
  home_menu_items(s, &l);
  int n = 0;
  for (int i = 0; i < l.n; i++) n += !l.it[i].head;
  return n;
}
int main(void) {
  /* Order and names. */
  assert(SETTINGS_TABS == 10 && SETTINGS_WIFI == 0 && SETTINGS_DISPLAY == 1 && SETTINGS_SOUND == 2 && SETTINGS_BATTERY == 3 && SETTINGS_BOTS == 4 &&
         SETTINGS_BOT0 == 5 && SETTINGS_BOT1 == 6 && SETTINGS_BOT2 == 7 && SETTINGS_HERMES == 8 && SETTINGS_HOME_ASSISTANT == 9);
  static const char *names[SETTINGS_TABS] = {"wifi", "display", "sound", "battery", "bots", "bot0", "bot1", "bot2", "hermes", "home_assistant"};
  for (int k = 0; k < SETTINGS_TABS; k++) assert(!strcmp(settings_tab_name(k), names[k]));
  assert(!strcmp(settings_tab_name(SETTINGS_MENU), "menu") && SETTINGS_MENU == SETTINGS_TABS && !strcmp(settings_tab_name(SETTINGS_MENU + 1), "?"));
  assert(home_settings_tab_enabled(SETTINGS_BATTERY) && home_settings_tab_enabled(SETTINGS_WIFI) && home_settings_tab_enabled(SETTINGS_DISPLAY));
  /* With Wi-Fi: 7 pages, swiped in order, clamped at both ends. */
  home_ui s = board(true);
  assert(home_settings_tabs(&s) == 7);
  settings_page seen[8]; int n = 0;
  seen[n++] = s.settings_tab;
  for (int k = 0; k < 7; k++) { swipe(&s, 1); seen[n++] = s.settings_tab; }
  assert(seen[0] == SETTINGS_WIFI && seen[1] == SETTINGS_DISPLAY && seen[2] == SETTINGS_SOUND && seen[3] == SETTINGS_BATTERY && seen[4] == SETTINGS_BOTS &&
         seen[5] == SETTINGS_HERMES && seen[6] == SETTINGS_HOME_ASSISTANT && seen[7] == SETTINGS_HOME_ASSISTANT);
  swipe(&s, -1); assert(s.settings_tab == SETTINGS_HERMES);
  s.bots.refresh = false;
  swipe(&s, -1); assert(s.settings_tab == SETTINGS_BOTS && s.bots.refresh);  /* a swipe asks for a fresh list too */
  swipe(&s, -1); assert(s.settings_tab == SETTINGS_BATTERY);
  /* The bridge's list has come: the bot pages take the place of the Bots page, in the list's order (2 bots here). */
  {home_ui l = board(true);
   l.bots.data = (bots_data){.valid = true, .count = 2, .received_us = t};
   strcpy(l.bots.data.b[0].id, "helper"); strcpy(l.bots.data.b[0].name, "Helper"); strcpy(l.bots.data.b[1].id, "atlas"); strcpy(l.bots.data.b[1].name, "Atlas");
   assert(home_settings_tabs(&l) == 8 && !home_settings_tab_reachable(&l, SETTINGS_BOTS) && home_settings_tab_reachable(&l, SETTINGS_BOT1) && !home_settings_tab_reachable(&l, SETTINGS_BOT2));
   l.settings_tab = SETTINGS_BATTERY;
   settings_page order[5]; int k = 0;
   for (; k < 4; k++) { swipe(&l, 1); order[k] = l.settings_tab; }
   assert(order[0] == SETTINGS_BOT0 && order[1] == SETTINGS_BOT1 && order[2] == SETTINGS_HERMES && order[3] == SETTINGS_HOME_ASSISTANT);
   swipe(&l, -1); swipe(&l, -1); swipe(&l, -1); assert(l.settings_tab == SETTINGS_BOT0 && l.helper.mpoll.refresh);   /* arriving asks for the models again */
   swipe(&l, -1); assert(l.settings_tab == SETTINGS_BATTERY);}
  /* The sign-in QR keeps the sign-in page: a swipe there never lands on Battery (or Sound). */
  home_ui q = board(true); q.settings_tab = SETTINGS_HERMES; q.phone.showing = true; q.phone.st.state = PH_PENDING;
  swipe(&q, 1); assert(q.settings_tab == SETTINGS_HERMES);
  swipe(&q, -1); assert(q.settings_tab == SETTINGS_HERMES);
  /* ... and the Home Assistant QR keeps the Home Assistant page. */
  home_ui qa = board(true); qa.settings_tab = SETTINGS_HOME_ASSISTANT; qa.phone_ha.showing = true; qa.phone_ha.st.state = PH_PENDING;
  swipe(&qa, -1); assert(qa.settings_tab == SETTINGS_HOME_ASSISTANT);
  swipe(&qa, 1); assert(qa.settings_tab == SETTINGS_HOME_ASSISTANT);
  /* A closed Ask tile (signed out) still opens the phone sign-in QR, never the new Battery page,
   * and the QR stays up through swipes until the sign-in ends. */
  home_ui h = board(true); h.page = HOME; h.phone.st.state = PH_NONE; h.phone.st.flags = PHONE_FLAG_REQUIRED;
  int ask = -1;
  for (int i = 0; i < HOME_TILES; i++) if (home_tiles[i].page == HELPER) ask = i;
  assert(ask >= 0);
  h.tile = ask;
  assert(home_tile_disabled(&h, ask));
  home_open_signin(&h);
  assert(h.page == SETTINGS && h.settings_tab == SETTINGS_HERMES && h.auto_qr && h.phone.showing);
  h.phone.st.state = PH_PENDING; h.phone.st.valid = true;
  assert(home_settings_screen(&h) == SS_QR);
  for (int k = 0; k < 3; k++) { swipe(&h, 1); assert(h.settings_tab == SETTINGS_HERMES && home_settings_screen(&h) == SS_QR); }
  swipe(&h, -1); assert(h.settings_tab == SETTINGS_HERMES && home_settings_screen(&h) == SS_QR);
  /* A closed Sensor tile opens the Home Assistant page and its QR, never the Hermes one. */
  home_ui e = board(true); e.page = HOME; e.phone_ha.st.state = PH_NONE;
  e.tile = home_tile_index(SENSORS); assert(e.tile >= 0 && home_tile_disabled(&e, e.tile));
  home_open_signin(&e);
  assert(e.page == SETTINGS && e.settings_tab == SETTINGS_HOME_ASSISTANT && e.phone_ha.showing && !e.phone.showing);
  /* Without Wi-Fi: no sign-in page; Display, Sound, Battery, then Bots. */
  home_ui o = board(false);
  assert(home_settings_tabs(&o) == 5 && home_settings_tab_reachable(&o, SETTINGS_BATTERY) && home_settings_tab_reachable(&o, SETTINGS_DISPLAY) &&
         !home_settings_tab_reachable(&o, SETTINGS_HERMES));
  swipe(&o, 1); assert(o.settings_tab == SETTINGS_DISPLAY);
  swipe(&o, 1); assert(o.settings_tab == SETTINGS_SOUND);
  swipe(&o, 1); assert(o.settings_tab == SETTINGS_BATTERY);
  swipe(&o, 1); assert(o.settings_tab == SETTINGS_BOTS);
  swipe(&o, 1); assert(o.settings_tab == SETTINGS_BOTS);
  swipe(&o, -1); assert(o.settings_tab == SETTINGS_BATTERY);
  swipe(&o, -1); assert(o.settings_tab == SETTINGS_SOUND);
  /* Battery page: status only (just its Back), a tap elsewhere does nothing, the menu lists one row per reachable page (7). */
  s = board(true); s.settings_tab = SETTINGS_BATTERY;
  s.battery = (battery_view){.known = true, .ok = true, .present = true, .vbus = true, .charging = true, .percent = 58, .vbat_mv = 3924, .eta_min = 80};
  assert(home_settings_screen(&s) == SS_STATUS && home_settings_buttons(&s, t).count == 1 && home_settings_buttons(&s, t).t[0].action == SA_MENU);  /* Back only */
  home_ui before = s; home_tap(&s, 184, 150);
  assert(s.settings_tab == SETTINGS_BATTERY && s.page == SETTINGS && s.sound_off == before.sound_off && s.session_off == before.session_off);
  static uint16_t a[SPARKLES_PIXELS], b[SPARKLES_PIXELS];
  settings_record rec; memset(&rec, 0, sizeof rec); set_rec = &rec;
  assert(home_render(&s, a, SPARKLES_PIXELS)); set_rec = NULL;
  bool title = false, pct = false, line = false, detail = false;
  for (int k = 0; k < rec.count; k++) {
    title |= !strcmp(rec.t[k].text, "Battery");
    pct |= !strcmp(rec.t[k].text, "58%") && rec.t[k].scale == 3;
    line |= !strcmp(rec.t[k].text, "Charging") && rec.t[k].scale == 2;
    detail |= !strcmp(rec.t[k].text, "about 1 h 20 min to full");
  }
  assert(title && pct && line && detail);
  int dots = menu_pages(&s);  /* the menu lists one row per reachable page (there are no tab dots any more) */
  assert(dots == home_settings_tabs(&s) && dots == 7);
  /* A shared sign-in (flag 8 from either provider, SPEC3 Contract S) folds the two account tabs into one:
   * 6 pages, 6 dots, and the last swipe ends on the shared (Hermes) tab. */
  {home_ui sh = s; sh.phone_ha.st.flags |= PHONE_FLAG_SHARED;
   assert(home_settings_tabs(&sh) == 6 && !home_settings_tab_reachable(&sh, SETTINGS_HOME_ASSISTANT) && home_render(&sh, b, SPARKLES_PIXELS));
   assert(menu_pages(&sh) == 6);  /* one account row when the sign-in is shared */
   swipe(&sh, 1); assert(sh.settings_tab == SETTINGS_BOTS); swipe(&sh, 1); assert(sh.settings_tab == SETTINGS_HERMES); swipe(&sh, 1); assert(sh.settings_tab == SETTINGS_HERMES);
   swipe(&sh, -1); assert(sh.settings_tab == SETTINGS_BOTS);}
  /* Repaints when the reading changes on the Battery page, never because of it elsewhere. */
  home_ui c = s; assert(home_visual_equal(&s, &c));
  c.battery.percent = 59; assert(!home_visual_equal(&s, &c));
  c = s; c.battery.eta_min = 75; assert(!home_visual_equal(&s, &c));
  home_ui w = s, w2 = s; w.settings_tab = w2.settings_tab = SETTINGS_SOUND; w2.battery.percent = 12;
  assert(home_visual_equal(&w, &w2));
  /* Charging shows the bolt: the battery differs from the same percent on battery. */
  c = s; c.battery.vbus = c.battery.charging = false; c.battery.eta_min = -1;
  assert(home_render(&c, b, SPARKLES_PIXELS));
  int diff = 0; for (int y = BATT_Y0; y < BATT_Y0 + BATT_H; y++) for (int x = BATT_X0; x < BATT_X0 + BATT_W; x++) diff += a[y * 368 + x] != b[y * 368 + x];
  assert(diff > 400);
  /* The core-only firmware keeps Battery too (home_settings_tab_enabled has no plugin switch for it). */
  puts("settings_tabs: Wi-Fi, Display, Sound, Battery, Hermes, Home Assistant in swipe order (4 without Wi-Fi, 5 when the sign-in is shared), Battery = status page, repaint on change: PASS");
  return 0;
}
