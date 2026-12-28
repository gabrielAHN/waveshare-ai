#pragma once
/* Ask page controls: geometry, hit targets and the settings sheet's navigation. Pure C, host-tested in
 * tests/host/ask_controls_test.c; drawing is ask_render.h, the state machine that uses this is helper_ui.h.
 *
 * The control row (both layouts, the same place so the thumb learns it):
 *     [ new chat ]   ( round glowing mic )   [ settings ]        centre line y = ASK_ROW_CY
 * Every target is at least 72 px each way, inside the rounded safe area (settings_ui.h set_safe_px),
 * with nothing at y >= ASK_BAND_Y (the bottom band is the swipe-up Home gesture). The mic's glow is
 * drawn inside the same limits.
 *
 * The settings sheet (the gear): ROOT lists Model (only when the bridge supplied models for this bot)
 * and Thinking, each showing the current choice; a row opens a 2-column picker of large cells (the
 * current choice marked); picking returns to ROOT; Back (the big bar at the bottom) goes one step up
 * and closes the sheet from ROOT. Opening it never touches a running turn. */
#include <stdbool.h>
#include <stdint.h>
#include "ask_prefs.h"

#define ASK_BAND_Y 420
#define ASK_ROW_CY 382
#define ASK_MIC_X 184
#define ASK_MIC_R 27            /* the drawn disc (+ a 3 px white rim) */
#define ASK_GLOW_R 38           /* the glow ends here: 382 + 38 = 420 */
#define ASK_MIC_HIT_R 37        /* a round hit area, 74 px across (y 345..419) */
#define ASK_SIDE_W 72
#define ASK_SIDE_H 72
#define ASK_SIDE_Y 346
#define ASK_NEW_X 28
#define ASK_GEAR_X 268
#define ASK_SIDE_R 28           /* the drawn disc of the side buttons */

enum { ASK_T_NONE, ASK_T_MIC, ASK_T_NEW, ASK_T_GEAR, ASK_T_BACK, ASK_T_ROW_MODEL, ASK_T_ROW_THINK, ASK_T_CELL = 16 };
enum { ASK_S_CLOSED, ASK_S_ROOT, ASK_S_THINK, ASK_S_MODEL };

/* Sheet layout */
#define ASK_SHEET_X 24
#define ASK_SHEET_W 320
#define ASK_ROW_H 72
#define ASK_ROW0_Y 84
#define ASK_ROW_PITCH 80
#define ASK_CELL_W 152
#define ASK_CELL_X1 192
#define ASK_CELLS_MAX (1 + ASK_MODELS_MAX)
#define ASK_BACK_X 40
#define ASK_BACK_W 288
#define ASK_BACK_Y 346
#define ASK_BACK_H 72
#define ASK_NOTE_Y 262

typedef struct { int x, y, w, h; } ask_rect;
#define ASK_TAP_US 800000   /* a press longer than this on a button is not a tap */
typedef struct { uint8_t sheet; int8_t down; int64_t down_us; } ask_ui;   /* the open screen; the target pressed now (0 = none) and since when */

static inline bool ask_in(ask_rect r, int x, int y) { return x >= r.x && x < r.x + r.w && y >= r.y && y < r.y + r.h; }
static inline ask_rect ask_rect_new(void) { return (ask_rect){ASK_NEW_X, ASK_SIDE_Y, ASK_SIDE_W, ASK_SIDE_H}; }
static inline ask_rect ask_rect_gear(void) { return (ask_rect){ASK_GEAR_X, ASK_SIDE_Y, ASK_SIDE_W, ASK_SIDE_H}; }
static inline ask_rect ask_rect_back(void) { return (ask_rect){ASK_BACK_X, ASK_BACK_Y, ASK_BACK_W, ASK_BACK_H}; }
static inline bool ask_hit_mic(int x, int y) {
  int dx = x - ASK_MIC_X, dy = y - ASK_ROW_CY;
  return dx * dx + dy * dy <= ASK_MIC_HIT_R * ASK_MIC_HIT_R;
}
/* The three buttons of the row (not the sheet): NEW / GEAR here, the mic is ask_hit_mic. */
static inline int ask_row_target(int x, int y) {
  if (ask_in(ask_rect_new(), x, y)) return ASK_T_NEW;
  if (ask_in(ask_rect_gear(), x, y)) return ASK_T_GEAR;
  return ASK_T_NONE;
}
/* Sheet rows (ROOT): `models` = the bridge supplied models for this bot (a Model row exists). */
static inline ask_rect ask_rect_row(int index) { return (ask_rect){ASK_SHEET_X, ASK_ROW0_Y + index * ASK_ROW_PITCH, ASK_SHEET_W, ASK_ROW_H}; }
static inline ask_rect ask_rect_cell(int i) {
  return (ask_rect){i % 2 ? ASK_CELL_X1 : ASK_SHEET_X, ASK_ROW0_Y + (i / 2) * ASK_ROW_PITCH, ASK_CELL_W, ASK_ROW_H};
}
static inline int ask_cells(int sheet, int models) { return sheet == ASK_S_THINK ? ASK_THINK_N : (sheet == ASK_S_MODEL ? 1 + models : 0); }
/* Which sheet target is at (x, y) on this screen (ASK_T_NONE for the gaps). */
static inline int ask_sheet_target(int sheet, int models, int x, int y) {
  if (sheet == ASK_S_CLOSED) return ASK_T_NONE;
  if (ask_in(ask_rect_back(), x, y)) return ASK_T_BACK;
  if (sheet == ASK_S_ROOT) {
    if (models > 0 && ask_in(ask_rect_row(0), x, y)) return ASK_T_ROW_MODEL;
    if (ask_in(ask_rect_row(models > 0 ? 1 : 0), x, y)) return ASK_T_ROW_THINK;
    return ASK_T_NONE;
  }
  int n = ask_cells(sheet, models);
  for (int i = 0; i < n; i++) if (ask_in(ask_rect_cell(i), x, y)) return ASK_T_CELL + i;
  return ASK_T_NONE;
}
/* The pref index shown as chosen in the model picker: 0 = Default, else 1 + the list position. */
static inline int ask_model_choice(const ask_pref *p, const ask_bot_models *m) {
  if (!p->model[0]) return 0;
  if (m) for (int i = 0; i < m->n; i++) if (!strcmp(m->m[i].arg, p->model)) return 1 + i;
  return -1;   /* a saved choice the bridge no longer lists: still sent, shown as Custom */
}
/* Open / step back. Returns the new screen. */
static inline void ask_sheet_open(ask_ui *u) { u->sheet = ASK_S_ROOT; u->down = 0; }
static inline void ask_sheet_close(ask_ui *u) { u->sheet = ASK_S_CLOSED; u->down = 0; }
/* A completed tap on a sheet target. Returns true when the saved choice changed. */
static inline bool ask_sheet_activate(ask_ui *u, int id, ask_pref *p, ask_sess *s, const ask_bot_models *m) {
  int models = m ? m->n : 0;
  if (id == ASK_T_BACK) { if (u->sheet == ASK_S_ROOT) u->sheet = ASK_S_CLOSED; else u->sheet = ASK_S_ROOT; return false; }
  if (u->sheet == ASK_S_ROOT) {
    if (id == ASK_T_ROW_MODEL && models > 0) u->sheet = ASK_S_MODEL;
    else if (id == ASK_T_ROW_THINK) u->sheet = ASK_S_THINK;
    return false;
  }
  if (id < ASK_T_CELL || id >= ASK_T_CELL + ask_cells(u->sheet, models)) return false;
  int i = id - ASK_T_CELL;
  bool changed = false;
  if (u->sheet == ASK_S_THINK) { changed = p->think != i; ask_pick_think(p, s, (unsigned)i); }
  else if (i == 0) { changed = p->model[0] != 0; ask_pick_model(p, s, ""); }
  else { changed = strcmp(p->model, m->m[i - 1].arg) != 0; ask_pick_model(p, s, m->m[i - 1].arg); }
  u->sheet = ASK_S_ROOT;
  return changed;
}
