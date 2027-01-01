#pragma once
/* Ask page controls: the one control row, and the grid of large cells the Settings bot pages pick Thinking and
 * Model from. Pure C, host-tested in tests/host/ask_controls_test.c; drawing is ask_render.h, the state machine
 * that uses this is helper_ui.h, the pages the grid is on are home_ui.h (Settings > a bot).
 *
 * The control row holds the round glowing mic alone, centred on ASK_ROW_CY (a new chat is a swipe down from the
 * top of the page). Its target is at least 72 px each way and goes on down to the screen's edge, where a low thumb
 * lands; the swipe back to Home starts there too, but that finger moves and this one rests (home_ui.h). Nothing is drawn
 * at y >= ASK_BAND_Y, the mic's glow included: the panel's rounded bottom.
 *
 * The choice grid: a 2-column picker of large cells (Default first), the current choice marked. Each bot keeps its
 * own choice (ask_prefs.h); picking one sends nothing by itself, it applies from the next message. */
#include <stdbool.h>
#include <stdint.h>
#include "ask_prefs.h"

#define ASK_BAND_Y 420
#define ASK_ROW_CY 382
#define ASK_MIC_X 184
#define ASK_MIC_R 30            /* the drawn disc */
#define ASK_GLOW_R 38           /* its light ends here: 382 + 38 = 420 */
#define ASK_MIC_HIT_R 37        /* its hit area: 74 px across, round on top (y 345), down to the screen's edge */
#define ASK_SIDE_Y 346          /* the top of the control row: the bot's hold box and the chat end above it */

/* The grid */
#define ASK_CELL_X0 24
#define ASK_CELL_W 152
#define ASK_CELL_X1 192
#define ASK_CELL_H 72
#define ASK_CELL_Y0 89
#define ASK_CELL_PITCH 80
#define ASK_CELLS_MAX (1 + ASK_MODELS_MAX)

enum { ASK_PICK_NONE, ASK_PICK_THINK, ASK_PICK_MODEL };   /* which picker is open */

typedef struct { int x, y, w, h; } ask_rect;

static inline bool ask_in(ask_rect r, int x, int y) { return x >= r.x && x < r.x + r.w && y >= r.y && y < r.y + r.h; }
static inline bool ask_hit_mic(int x, int y) {
  int dx = x - ASK_MIC_X, dy = y < ASK_ROW_CY ? y - ASK_ROW_CY : 0;
  return dx * dx + dy * dy <= ASK_MIC_HIT_R * ASK_MIC_HIT_R;
}
static inline ask_rect ask_rect_cell(int i) {
  return (ask_rect){i % 2 ? ASK_CELL_X1 : ASK_CELL_X0, ASK_CELL_Y0 + (i / 2) * ASK_CELL_PITCH, ASK_CELL_W, ASK_CELL_H};
}
/* How many cells a picker has: every Thinking level, or Default and each model the bridge lists for the bot. */
static inline int ask_cells(int pick, int models) { return pick == ASK_PICK_THINK ? ASK_THINK_N : (pick == ASK_PICK_MODEL ? 1 + models : 0); }
/* The pref index shown as chosen in the model picker: 0 = Default, else 1 + the list position. */
static inline int ask_model_choice(const ask_pref *p, const ask_bot_models *m) {
  if (!p->model[0]) return 0;
  if (m) for (int i = 0; i < m->n; i++) if (!strcmp(m->m[i].arg, p->model)) return 1 + i;
  return -1;   /* a saved choice the bridge no longer lists: still sent, shown as Custom */
}
static inline const char *ask_model_label(const ask_pref *pf, const ask_bot_models *m, char *out, size_t cap) {
  int c = ask_model_choice(pf, m);
  if (c == 0) return "Default";
  if (c > 0) { snprintf(out, cap, "%s", m->m[c - 1].name); return out; }
  return "Custom";
}
/* A tap on cell i of a picker. Returns true when the saved choice changed (the caller then saves it); the choice
 * is sent again either way, which is how a refused one is retried. */
static inline bool ask_pick(int pick, int i, ask_pref *p, ask_sess *s, const ask_bot_models *m) {
  int models = m ? m->n : 0;
  if (i < 0 || i >= ask_cells(pick, models)) return false;
  bool changed;
  if (pick == ASK_PICK_THINK) { changed = p->think != i; ask_pick_think(p, s, (unsigned)i); }
  else if (i == 0) { changed = p->model[0] != 0; ask_pick_model(p, s, ""); }
  else { changed = strcmp(p->model, m->m[i - 1].arg) != 0; ask_pick_model(p, s, m->m[i - 1].arg); }
  return changed;
}
