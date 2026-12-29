#pragma once
/* Ask page drawing for the control row, the captions, the live steps and the settings sheet
 * (ask_controls.h / ask_prefs.h hold the geometry and the data). Included by home_render.h after the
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
static inline void ask_icon_plus(uint16_t *p, int cx, int cy, uint16_t ink) {
  home_rect(p, cx - 10, cy - 2, 20, 4, 2, ink);
  home_rect(p, cx - 2, cy - 10, 4, 20, 2, ink);
}
static inline void ask_icon_sliders(uint16_t *p, int cx, int cy, uint16_t ink) {
  static const int knob[3] = {-6, 5, -2};
  for (int i = 0; i < 3; i++) {
    int y = cy + (i - 1) * 9;
    home_rect(p, cx - 11, y - 1, 22, 3, 1, ink);
    ask_disc(p, cx + knob[i], y, 4, ink);
  }
}
static inline void ask_icon_check(uint16_t *p, int cx, int cy, uint16_t ink) {
  for (int i = 0; i < 6; i++) home_rect(p, cx - 9 + i, cy + i - 1, 3, 3, 1, ink);
  for (int i = 0; i < 12; i++) home_rect(p, cx - 4 + i, cy + 4 - i, 3, 3, 1, ink);
}

/* ---- the control row ------------------------------------------------------------------------ */
#include "ask_mic.h"   /* the round mic, and the mark over a chat that is pulled down */
/* A side button: a glass disc with an accent ring and a dark icon; greyed when it cannot act. */
static inline void ask_draw_side(uint16_t *p, int cx, bool enabled, bool pressed, int target) {
  const int cy = ASK_ROW_CY;
  uint16_t ring = enabled ? theme_c(TA_FILL) : HH_OFF_INK, ink = enabled ? HH_TEXT : HH_OFF_INK;
  ask_disc(p, cx, cy, ASK_SIDE_R + 2, ring);
  ask_disc(p, cx, cy, ASK_SIDE_R, pressed ? theme_c(TA_TINT) : theme_c(TC_ROW));
  if (target == ASK_T_NEW) ask_icon_plus(p, cx, cy, ink);
  else ask_icon_sliders(p, cx, cy, ink);
}
static inline bool ask_has_refusal(const helper_view *h) {
  if (h->bot < 0 || h->bot >= HELPER_BOTS) return false;
  return h->sess[h->bot].think_note[0] || h->sess[h->bot].model_note[0];
}
static inline void ask_draw_row(uint16_t *p, const helper_view *h) {
  ask_draw_mic(p, h);
  bool can_new = helper_can_switch(h);
  ask_draw_side(p, ASK_NEW_X + ASK_SIDE_W / 2, can_new, h->ask.down == ASK_T_NEW, ASK_T_NEW);
  ask_draw_side(p, ASK_GEAR_X + ASK_SIDE_W / 2, true, h->ask.down == ASK_T_GEAR, ASK_T_GEAR);
  if (ask_has_refusal(h)) {   /* a choice Hermes did not take: a red dot on the gear */
    int bx = ASK_GEAR_X + ASK_SIDE_W / 2 + 20, by = ASK_ROW_CY - 20;
    ask_disc(p, bx, by, 8, HH_WHITE);
    ask_disc(p, bx, by, 6, HH_ERROR);
  }
}

/* ---- captions ----------------------------------------------------------------------------------- */
/* A pill of the page's own paper, nearly opaque, soft edges and no outline: ink on it reads over any light. */
static inline void ask_pill(uint16_t *p, int x, int y, int w, int h, int r) {
  uint16_t paper = theme_dark() ? theme_c(TC_ROW) : sp_blend565(theme_c(TC_CARD), theme_c(TC_ROW), 96);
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

/* ---- the settings sheet ----------------------------------------------------------------------- */
static inline void ask_sheet_row(uint16_t *p, ask_rect r, const char *label, const char *value, bool pressed, bool chevron) {
  home_rect(p, r.x, r.y, r.w, r.h, 22, pressed ? theme_c(TA_TINT) : theme_c(TC_ROW));
  home_text(p, r.x + 20, r.y + 7, label, 1, HH_MUTED);
  char v[20];
  helper_fit(value, v, sizeof v, 14);
  home_text(p, r.x + 20, r.y + 27, v, 2, HH_TEXT);
  if (chevron) home_text(p, r.x + r.w - 36, r.y + 27, ">", 2, HH_MUTED);
}
static inline void ask_sheet_cell(uint16_t *p, ask_rect r, const char *text, bool chosen, bool pressed) {
  uint16_t bg = chosen ? theme_c(TA_FILL) : (pressed ? theme_c(TA_TINT) : theme_c(TC_ROW));
  uint16_t ink = chosen ? theme_c(TA_ON) : HH_TEXT;
  home_rect(p, r.x, r.y, r.w, r.h, 22, bg);
  int len = (int)strlen(text), scale = len <= 7 ? 2 : 1, w = len * 9 * scale;
  if (len > 15) len = 15;
  char t[20];
  helper_fit(text, t, sizeof t, 15);
  w = (int)strlen(t) * 9 * scale;
  int x = r.x + (r.w - w) / 2 - (chosen ? 8 : 0);
  home_text(p, x, r.y + (r.h - 17 * scale) / 2, t, scale, ink);
  if (chosen) ask_icon_check(p, x + w + 16, r.y + r.h / 2, ink);
}
static inline const char *ask_model_label(const ask_pref *pf, const ask_bot_models *m, char *out, size_t cap) {
  int c = ask_model_choice(pf, m);
  if (c == 0) return "Default";
  if (c > 0) { snprintf(out, cap, "%s", m->m[c - 1].name); return out; }
  return "Custom";
}
static inline void ask_sheet_text_lines(uint16_t *p, int y, const char *text, int cols, int max_lines, uint16_t color) {
  static char lines[4][HELPER_COLS + 1];
  int n = helper_wrap(text, cols, max_lines, lines);
  for (int i = 0; i < n; i++) home_center(p, 0, y + i * 18, 368, lines[i], 1, color);
}
static inline void ask_render_sheet(uint16_t *p, const helper_view *h, const char *bot_name) {
  home_rect(p, 0, 0, 368, 448, 0, theme_c(TC_PAGE));
  int b = h->bot >= 0 && h->bot < HELPER_BOTS ? h->bot : 0;
  const ask_pref *pf = &h->pref[b];
  const ask_sess *ss = &h->sess[b];
  const ask_bot_models *m = helper_ask_models(h);
  int models = m ? m->n : 0, scr = h->ask.sheet, down = h->ask.down;
  const char *title = scr == ASK_S_THINK ? "Thinking" : (scr == ASK_S_MODEL ? "Model" : bot_name);
  home_center(p, 0, 22, 368, title, 2, HH_TEXT);
  home_center(p, 0, 58, 368, "Applies from your next message", 1, HH_MUTED);
  char buf[ASK_NAME + 4];
  if (scr == ASK_S_ROOT) {
    int row = 0;
    if (models > 0) { ask_sheet_row(p, ask_rect_row(row++), "Model", ask_model_label(pf, m, buf, sizeof buf), down == ASK_T_ROW_MODEL, true); }
    ask_sheet_row(p, ask_rect_row(row), "Thinking", ask_think_label[pf->think < ASK_THINK_N ? pf->think : 0], down == ASK_T_ROW_THINK, true);
    int y = ASK_ROW0_Y + (row + 1) * ASK_ROW_PITCH + 6;
    if (models == 0) {
      ask_sheet_text_lines(p, y, "Models are not configured on the bridge", 30, 2, HH_MUTED);
      y += 44;
    }
    if (ss->think_note[0]) {
      char l[ASK_NOTE + 24];
      snprintf(l, sizeof l, "Thinking: %s", ss->think_note);
      ask_sheet_text_lines(p, y, l, 34, 2, HH_ERROR);
      y += 40;
    }
    if (ss->model_note[0]) {
      char l[ASK_NOTE + 24];
      snprintf(l, sizeof l, "Model: %s", ss->model_note);
      ask_sheet_text_lines(p, y, l, 34, 2, HH_ERROR);
    }
  } else {
    int n = ask_cells(scr, models), chosen = scr == ASK_S_THINK ? pf->think : ask_model_choice(pf, m);
    for (int i = 0; i < n; i++) {
      const char *text = scr == ASK_S_THINK ? ask_think_label[i] : (i == 0 ? "Default" : m->m[i - 1].name);
      ask_sheet_cell(p, ask_rect_cell(i), text, i == chosen, down == ASK_T_CELL + i);
    }
    int y = ASK_ROW0_Y + ((n + 1) / 2) * ASK_ROW_PITCH + 4;
    home_center(p, 0, y, 368, scr == ASK_S_THINK ? "Default keeps Hermes' own level" : "Default keeps Hermes' own model", 1, HH_MUTED);
  }
  ask_rect back = ask_rect_back();
  home_rect(p, back.x, back.y, back.w, back.h, 28, down == ASK_T_BACK ? theme_c(TA_TINT) : theme_c(TC_ROW));
  home_center(p, back.x, back.y + (back.h - 34) / 2, back.w, "Back", 2, HH_TEXT);
  home_text(p, back.x + 24, back.y + (back.h - 34) / 2, "<", 2, HH_MUTED);
}
