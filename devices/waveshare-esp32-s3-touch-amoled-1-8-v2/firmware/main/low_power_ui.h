#pragma once
/* Low power icon (low_power.h): a small battery with the percent in it, drawn LAST on every page by
 * home_render (like power_ui_draw), in the same place on every page while the mode is on:
 *   box (LOWP_X, LOWP_Y) 50 x 26, top right, inside the rounded safe area (set_safe_px) with the
 *   bottom edge above y 50. Nothing else lives there: the Ask bot-name pill ends at x 250 (a bot
 *   name has at most 11 characters), the Sensor note ends at x 284, Settings titles end at x 282 (SET_TITLE_W:
 *   a longer title is drawn small), the Sparkles style name is centred, and
 *   the Sensor tiles start at y 50 (the box ends at y 49).
 *   On battery: red body, white percent (black in Dark, where the red is a light one). Charging (USB in, still latched): accent body, a bolt and the
 *   percent. Light and Dark: a 1 px rim in the dark (Light) / light (Dark) ink keeps it readable on any page.
 * It does not move or pulse: a page at rest is never repainted because of it; it repaints only when its
 * look changes (low_power_ui_equal: mode, USB, percent: once per percent, a few times an hour at most).
 * Needs the text and theme helpers and battery_bolt (home_render.h includes this after the Battery page). */
#define LOWP_X 286
#define LOWP_Y 24
#define LOWP_W 50
#define LOWP_H 26

/* Same look: the two views draw the same icon (nothing drawn when the mode is off in both). */
static inline bool low_power_ui_equal(const battery_view *a, const battery_view *b) {
  if (a->low != b->low) return false;
  return !a->low || (a->vbus == b->vbus && a->percent == b->percent);
}
/* The percent text ("10%", "--%" while unknown) the icon shows. */
static inline void low_power_ui_text(const battery_view *b, char *out, size_t cap) {
  if (b->percent < 0) snprintf(out, cap, "--%%");
  else snprintf(out, cap, "%d%%", b->percent > 100 ? 100 : b->percent);
}
static inline void low_power_ui_draw(const battery_view *b, uint16_t *p) {
  if (!b || !b->low) return;
  bool usb = b->vbus;
  uint16_t rim = theme_c(theme_dark() ? TC_POWER_INK : TC_POWER_CARD);
  uint16_t fill = usb ? HH_ORANGE : HH_ERROR, ink = theme_dark() ? 0 : usb ? theme_c(TA_ON) : HH_WHITE;  /* Dark: both fills are light, so black text */
  home_rect(p, LOWP_X + 45, LOWP_Y + 8, 5, 10, 2, rim);                         /* the nub */
  home_rect(p, LOWP_X, LOWP_Y, 46, LOWP_H, 9, rim);                              /* the rim */
  home_rect(p, LOWP_X + 1, LOWP_Y + 1, 44, LOWP_H - 2, 8, fill);                 /* the body */
  char t[8];
  low_power_ui_text(b, t, sizeof t);
  int w = (int)strlen(t) * 9, bolt = usb && w + 11 <= 42 ? 11 : 0;  /* "100%" has no room for the bolt (the accent body still says charging) */
  int x = LOWP_X + 1 + (44 - w - bolt) / 2;
  if (bolt) {
    battery_bolt(p, (float)x + 4.5f, (float)LOWP_Y + (float)LOWP_H / 2.f, .27f, ink);
    x += bolt;
  }
  home_text(p, x, LOWP_Y + (LOWP_H - 17) / 2, t, 1, ink);
}
