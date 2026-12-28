/* Low power icon (low_power_ui.h): shown while the mode is on, in the same place on EVERY page (Home, Sparkles,
 * Ask, Sensor, the Settings menu and every Settings page; not over a sign-in QR code), in Light and Dark, in its looks (on battery, charging,
 * unknown percent); drawn last and only inside its own box, which sits inside the rounded safe area and clear of the
 * Ask bot-name pill, the page titles and every Settings text; readable (it differs from the page under it); and it
 * never makes a resting page repaint by itself: only a change of its look does. */
#include <assert.h>
#include <stdio.h>
#include "settings_states.h"

static uint16_t off[SPARKLES_PIXELS], on[SPARKLES_PIXELS], other[SPARKLES_PIXELS];
static bool rect_safe(int x, int y, int w, int h) {
  for (int yy = y; yy < y + h; yy++)
    for (int xx = x; xx < x + w; xx++)
      if (!set_safe_px(xx, yy)) return false;
  return true;
}
static bool apart(int ax, int ay, int aw, int ah, int bx, int by, int bw, int bh, int gap) {
  return ax >= bx + bw + gap || bx >= ax + aw + gap || ay >= by + bh + gap || by >= ay + ah + gap;
}
#define PAGES 11
/* Page i of the walk: Home (two tiles), Sparkles, Ask, Sensor, the menu and the Settings pages. */
static const char *page_state(int i, home_ui *s) {
  settings_state(12, s);  /* connected, signed in */
  s->page = SETTINGS;
  switch (i) {
    case 0: s->page = HOME; s->tile = 0; return "home";
    case 1: s->page = HOME; s->tile = HOME_TILES - 1; return "home-last-tile";
    case 2: s->page = SPARKLES; return "sparkles";
    case 3: s->page = HELPER; return "ask";
    case 4: s->page = SENSORS; return "sensor";
    case 5: s->settings_tab = SETTINGS_MENU; return "settings-menu";
    case 6: s->settings_tab = SETTINGS_WIFI; return "settings-wifi";
    case 7: s->settings_tab = SETTINGS_DISPLAY; return "settings-display";
    case 8: s->settings_tab = SETTINGS_SOUND; return "settings-sound";
    case 9: s->settings_tab = SETTINGS_BATTERY; return "settings-battery";
    default: s->settings_tab = SETTINGS_HOME_ASSISTANT; return "settings-home-assistant";
  }
}
/* 0 on battery 8 %, 1 charging 8 %, 2 on battery with the percent unknown, 3 on battery 10 %, 4 charging 100 %. */
static void set_low(home_ui *s, int look) {
  s->battery = (battery_view){.known = true, .ok = true, .present = true, .low = true, .vbat_mv = 3400, .eta_min = -1, .percent = 8};
  if (look == 1 || look == 4) { s->battery.vbus = true; s->battery.charging = true; }
  if (look == 2) s->battery.percent = -1;
  if (look == 3) s->battery.percent = 10;
  if (look == 4) s->battery.percent = 100;
}
static void not_low(home_ui *s) {
  s->battery = (battery_view){.known = true, .ok = true, .present = true, .percent = 64, .vbat_mv = 3900, .eta_min = -1};
}
int main(void) {
  int shown = 0;
  assert(LOWP_X >= SET_EDGE && LOWP_X + LOWP_W <= 368 - SET_EDGE && LOWP_Y >= SET_EDGE && LOWP_Y + LOWP_H <= 50 && rect_safe(LOWP_X, LOWP_Y, LOWP_W, LOWP_H));
  /* The Ask bot-name pill (helper_bot_header): a name has at most 11 characters, pill y 10..38, centred on 184. */
  int pill_w = 11 * 9 + 32, pill_x = 184 - pill_w / 2;
  assert(apart(LOWP_X, LOWP_Y, LOWP_W, LOWP_H, pill_x, 10, pill_w, 28, 4));
  /* The Settings titles end before the icon (the widest is the 14-character provider name, 252 px). */
  assert(SET_TITLE_X + SET_TITLE_W + 4 <= LOWP_X);
  for (int i = 0; i < PAGES; i++)
    for (int dark = 0; dark < 2; dark++)
      for (int look = 0; look < 5; look++) {
        home_ui a, b;
        const char *name = page_state(i, &a);
        a.theme_mode = (uint8_t)(dark ? THEME_DARK : THEME_LIGHT);
        if (!home_page_enabled(a.page) && a.page != SETTINGS) continue;  /* a page that is not in this build */
        not_low(&a);
        b = a;
        set_low(&b, look);
        settings_record rec;
        memset(&rec, 0, sizeof rec);
        set_rec = &rec;
        assert(home_render(&b, on, SPARKLES_PIXELS));
        set_rec = NULL;
        assert(home_render(&a, off, SPARKLES_PIXELS));
        int changed = 0;
        for (int y = 0; y < 448; y++)
          for (int x = 0; x < 368; x++) {
            if (on[y * 368 + x] == off[y * 368 + x]) continue;
            changed++;
            /* only inside the icon's box (a Settings page may also differ in its own battery text: the Battery row,
             * the Battery page) ... */
            bool in_box = x >= LOWP_X && x < LOWP_X + LOWP_W && y >= LOWP_Y && y < LOWP_Y + LOWP_H;
            bool own = a.page == SETTINGS && (a.settings_tab == SETTINGS_MENU || a.settings_tab == SETTINGS_BATTERY);
            if (!in_box && !own) printf("  PIXEL OUTSIDE THE ICON on %s dark=%d look=%d at %d,%d\n", name, dark, look, x, y);
            assert(in_box || own);
            if (in_box) assert(set_safe_px(x, y));
          }
        /* Readable: most of the 46 x 26 body differs from the page under it, on any page in either theme. */
        int box_changed = 0;
        for (int y = LOWP_Y; y < LOWP_Y + LOWP_H; y++)
          for (int x = LOWP_X; x < LOWP_X + LOWP_W; x++) box_changed += on[y * 368 + x] != off[y * 368 + x];
        if (box_changed < 46 * 26 * 6 / 10) printf("  ICON NOT READABLE on %s dark=%d look=%d: %d px differ\n", name, dark, look, box_changed);
        assert(box_changed >= 46 * 26 * 6 / 10 && changed >= box_changed);
        /* Settings: no drawn text (title, rows, values, notes) comes within 4 px of the icon box. */
        for (int k = 0; k < rec.count; k++) {
          const settings_text *t = &rec.t[k];
          if (!apart(t->x, t->y, t->w, t->h, LOWP_X, LOWP_Y, LOWP_W, LOWP_H, 4)) printf("  ICON OVERLAPS TEXT \"%s\" on %s\n", t->text, name);
          assert(apart(t->x, t->y, t->w, t->h, LOWP_X, LOWP_Y, LOWP_W, LOWP_H, 4));
        }
        /* Not low: nothing is drawn over the page (home_render == home_render_page). */
        assert(home_render_page(&a, other, SPARKLES_PIXELS) && !memcmp(other, off, sizeof other));
        /* The two looks differ: charging is not drawn like on battery. */
        if (look == 1) {
          home_ui c = b;
          set_low(&c, 0);
          assert(home_render(&c, other, SPARKLES_PIXELS) && memcmp(other, on, sizeof other));
        }
        shown++;
      }
  /* Every Settings state there is (sign-in steps, QR code with its countdown, longest names, errors), both themes:
   * no text and no button under the icon. */
  int crowded = 0, qr_pages = 0;
  for (int i = 0; i < SETTINGS_STATES; i++)
    for (int dark = 0; dark < 2; dark++) {
      static home_ui s;
      const char *name = settings_state(i, &s);
      s.theme_mode = (uint8_t)(dark ? THEME_DARK : THEME_LIGHT);
      set_low(&s, 0);
      settings_record rec;
      memset(&rec, 0, sizeof rec);
      set_rec = &rec;
      assert(home_render(&s, on, SPARKLES_PIXELS));
      set_rec = NULL;
      if (home_qr_page(&s)) {  /* the QR code is the one page without the icon: the same pixels as with a full battery */
        not_low(&s);
        assert(home_render(&s, other, SPARKLES_PIXELS) && !memcmp(other, on, sizeof other));
        qr_pages++;
        continue;
      }
      for (int k = 0; k < rec.count; k++) {
        const settings_text *t = &rec.t[k];
        if (apart(t->x, t->y, t->w, t->h, LOWP_X, LOWP_Y, LOWP_W, LOWP_H, 2)) continue;
        printf("  ICON OVERLAPS TEXT \"%s\" (%d,%d %dx%d) in state %d %s\n", t->text, t->x, t->y, t->w, t->h, i, name);
        crowded++;
      }
      settings_buttons bt = home_settings_buttons(&s, s.live_now_us);
      for (int k = 0; k < bt.count; k++) {
        if (apart(bt.t[k].x, bt.t[k].y, bt.t[k].w, bt.t[k].h, LOWP_X, LOWP_Y, LOWP_W, LOWP_H, 0)) continue;
        printf("  ICON OVER BUTTON %d in state %d %s\n", k, i, name);
        crowded++;
      }
    }
  assert(!crowded && qr_pages >= 2);
  /* Same place on every page: the icon's box holds the same pixels on two pages with the same flat background. */
  {
    home_ui a, b;
    static uint16_t pa[SPARKLES_PIXELS], pb[SPARKLES_PIXELS];
    page_state(6, &a);
    page_state(7, &b);
    set_low(&a, 0);
    set_low(&b, 0);
    assert(home_render(&a, pa, SPARKLES_PIXELS) && home_render(&b, pb, SPARKLES_PIXELS));
    for (int y = LOWP_Y; y < LOWP_Y + LOWP_H; y++)
      for (int x = LOWP_X; x < LOWP_X + LOWP_W; x++) assert(pa[y * 368 + x] == pb[y * 368 + x]);
  }
  /* ---- a resting page is not repainted by the icon ---- */
  for (int i = 0; i < PAGES; i++) {
    home_ui a, c;
    page_state(i, &a);
    if (!home_page_enabled(a.page) && a.page != SETTINGS) continue;
    not_low(&a);
    c = a;
    set_low(&c, 0);
    /* The icon adds no motion: the same pair of frames asks for the same repaint with and without it. */
    home_ui a2 = a, c2 = c;
    a2.input.scene.time += 7.f;
    c2.input.scene.time += 7.f;
    a2.live_now_us += 7LL * 1000 * 1000;
    c2.live_now_us += 7LL * 1000 * 1000;
    assert(home_visual_equal(&a, &a2) == home_visual_equal(&c, &c2));
    assert(home_visual_equal(&c, &c) == home_visual_equal(&a, &a));
    /* A change of its look repaints: percent, USB, the mode itself. */
    home_ui g = c;
    g.battery.percent = 7;
    assert(!home_visual_equal(&c, &g));
    g = c;
    g.battery.vbus = true;
    assert(!home_visual_equal(&c, &g));
    assert(!home_visual_equal(&a, &c));
    /* Readings that do not change what it shows do not repaint it (voltage, time to full). */
    g = c;
    g.battery.vbat_mv += 25;
    g.battery.eta_min = 90;
    if (!(c.page == SETTINGS && c.settings_tab == SETTINGS_BATTERY)) assert(home_visual_equal(&c, &g) == home_visual_equal(&c, &c));
    /* Off again: back to the page without it. */
    g = c;
    g.battery.low = false;
    g.battery.percent = a.battery.percent;
    assert(home_visual_equal(&g, &a) == home_visual_equal(&a, &a));
  }
  printf("low_power_ui: icon on %d page/theme/look combinations: same place, safe area, no overlap, readable, no repaint of a resting page: PASS\n", shown);
  return 0;
}
