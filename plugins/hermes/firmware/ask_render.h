#pragma once
/* Ask page drawing for the control row (the round mic), the captions, the live steps and the cell of the
 * Thinking / Model pickers (ask_controls.h / ask_prefs.h hold the geometry and the data). Included by home_render.h after the
 * Ask helpers it uses (HH_* colours, helper_glass_shape, helper_text, helper_wrap, home_rect, home_text).
 * Colours are theme roles (theme.h): Light and Dark both come out of the same calls.
 *
 * Rules every function keeps (tests/host/ask_controls_test.c draws each state and checks them):
 *  - nothing is drawn at y >= ASK_BAND_Y (the swipe-up Home band), the glow included;
 *  - the control row, the info zone (caption / steps card, compact bot) and the bubbles never share a pixel. */
#include <math.h>

/* A filled disc (also a ring: draw the bigger one first). */
static inline void ask_disc(uint16_t *p, int cx, int cy, int r, uint16_t col) { home_rect(p, cx - r, cy - r, 2 * r, 2 * r, r, col); }

/* ---- icons (plain shapes, one ink colour) ---------------------------------------------------- */
static inline void ask_icon_check(uint16_t *p, int cx, int cy, uint16_t ink) {
  for (int i = 0; i < 6; i++) home_rect(p, cx - 9 + i, cy + i - 1, 3, 3, 1, ink);
  for (int i = 0; i < 12; i++) home_rect(p, cx - 4 + i, cy + 4 - i, 3, 3, 1, ink);
}

/* ---- the control row ------------------------------------------------------------------------ */
#include "ask_mic.h"   /* the round mic, and the mark over a chat that is pulled down */

/* ---- captions ----------------------------------------------------------------------------------- */
/* A pill of the page's own paper, nearly opaque, soft edges and no outline: ink on it reads over any light. */
#define ASK_PILL_WARM 170   /* Light: this much (of 256) of the row colour is in it, so it shows on the white page as well */
static inline void ask_pill(uint16_t *p, int x, int y, int w, int h, int r) {
  uint16_t paper = theme_dark() ? theme_c(TC_ROW) : sp_blend565(theme_c(TC_CARD), theme_c(TC_ROW), ASK_PILL_WARM);
  ss_rrect(p, (float)x, (float)y, (float)(x + w), (float)(y + h), (float)r, paper, theme_dark() ? 214 : 232, 1);
}
static inline void ask_caption(uint16_t *p, int cx, int y, const char *text, uint16_t color) {
  int w = (int)strlen(text) * 9 + 36;
  if (w > 340) w = 340;
  ask_pill(p, cx - w / 2, y, w, 32, 16);
  home_text(p, cx - w / 2 + 18, y + 8, text, 1, color);
}

/* ---- the live steps card (chat layout, beside the compact bot) -------------------------------- */
#define ASK_CARD_COLS 20
#define ASK_CARD_PITCH 24
static inline void ask_step_line(uint16_t *p, int x, int y, const char *text, bool current, float t) {
  char line[ASK_CARD_COLS + 4];
  helper_fit(text, line, sizeof line, ASK_CARD_COLS);
  if (current) {
    home_rect(p, x + 6, y - 3, HELPER_CARD_W - 12, 24, 12, theme_c(TA_TINT));
    int pulse = (int)(1.5f * (.5f + .5f * sinf(t * 6.f)));
    ask_disc(p, x + 20, y + 8, 5 + pulse, theme_c(TA_FILL));
    home_text(p, x + 34, y, line, 1, HH_TEXT);
  } else {
    ask_disc(p, x + 20, y + 8, 3, HH_MUTED);
    home_text(p, x + 34, y, line, 1, HH_MUTED);
  }
}
static inline void ask_draw_card(uint16_t *p, const helper_view *h, const char *caption, uint16_t color) {
  const int x = HELPER_CARD_X + ask_move_x(&h->move), y0 = HELPER_STATUS_Y + ask_move_y(&h->move);
  bool work = h->state == HV_TRANSCRIBING || h->state == HV_RUNNING || h->state == HV_STOPPING;
  if (!work && !caption[0]) return;
  ask_pill(p, x, y0, HELPER_CARD_W, HELPER_CARD_H, 18);
  if (work) {
    int n = h->steps.n;
    if (h->state == HV_STOPPING || !n) {   /* no phrase yet: the state's own words as the one current step */
      int y = y0 + (HELPER_CARD_H - 18) / 2;
      ask_step_line(p, x, y, caption[0] ? caption : "Working...", true, h->orbs.time);
      return;
    }
    int top = y0 + (HELPER_CARD_H - (n * ASK_CARD_PITCH - 6)) / 2 + 3;
    for (int i = 0; i < n; i++) ask_step_line(p, x, top + i * ASK_CARD_PITCH, h->steps.s[i], i == n - 1 && h->steps.live, h->orbs.time);
    return;
  }
  static char lines[4][HELPER_COLS + 1];
  int n = helper_wrap(caption, ASK_CARD_COLS + 2, 3, lines);
  int top = y0 + (HELPER_CARD_H - n * 22) / 2 + 2;
  for (int i = 0; i < n; i++) home_text(p, x + 16, top + i * 22, lines[i], 1, color);
}

/* ---- the picker cell (Settings > a bot > Thinking / Model) ------------------------------------- */
/* One large cell: the chosen one filled in the accent with a check. The text is centred in the cell in the big font when it
 * fits, else the small one, else cut. The check sits at the right when the text leaves room for it, else in the top right
 * corner above the text. Returns the box the text took (`shown`, when given, gets the text as drawn), so a test can see that
 * it and the check stay inside the cell. */
static inline ask_rect ask_sheet_cell(uint16_t *p, ask_rect r, const char *text, bool chosen, char shown[20]) {
  uint16_t bg = chosen ? theme_c(TA_FILL) : theme_c(TC_ROW);
  uint16_t ink = chosen ? theme_c(TA_ON) : HH_TEXT;
  home_rect(p, r.x, r.y, r.w, r.h, 22, bg);
  int room = r.w - 16;
  char t[20];
  helper_fit(text, t, sizeof t, room / 9 < 15 ? room / 9 : 15);
  int len = (int)strlen(t), scale = len * 18 <= room ? 2 : 1, w = len * 9 * scale;
  bool corner = chosen && w > room - 30;   /* no room beside the text */
  int x = r.x + 8 + (room - w - (chosen && !corner ? 30 : 0)) / 2, y = r.y + (r.h - 17 * scale) / 2;
  home_text(p, x, y, t, scale, ink);
  if (chosen) ask_icon_check(p, corner ? r.x + r.w - 22 : r.x + r.w - 26, corner ? r.y + 12 : r.y + r.h / 2, ink);
  if (shown) memcpy(shown, t, strlen(t) + 1);
  return (ask_rect){x, y, w, 17 * scale};
}
