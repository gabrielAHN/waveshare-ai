/* The Ask page's control row (the round mic alone), live steps card and the choice grid, through the real touch path
 * (home_sample) and the real renderer:
 *  - every target is >= 72 px, inside the rounded safe area (set_safe_px) and clear of the bottom Home band;
 *  - nothing the controls draw reaches y >= ASK_BAND_Y, in either layout, any state, any animation phase,
 *    Light and Dark; the bot, the control row and the card/caption never share a pixel; bubbles never touch them;
 *  - hold on the mic records exactly like holding the bot; a tap only hints; while working the mic is Stop;
 *    blocked (quota / sign in / connecting) it neither records nor stops;
 *  - where the new chat and settings buttons were there is nothing now: a tap there does nothing;
 *  - the choice grid (Settings > a bot > Thinking / Model, tested in bot_settings_test.c with the pages): cells fit. */
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include "home_render.h"

static int64_t t = 1000000;
static void sample(home_ui *s, bool down, int x, int y) { t += 10000; home_sample(s, t, down, x, y); }
static void finger_tap(home_ui *s, int x, int y) { sample(s, true, x, y); sample(s, true, x, y); sample(s, false, 0, 0); }
static void hold(home_ui *s, int x, int y, int ms) { for (int i = 0; i < ms / 10; i++) sample(s, true, x, y); }
static home_ui runnable(bool chat) {
  home_ui s;
  memset(&s, 0, sizeof s);
  s.page = HELPER;
  s.bots.data = (bots_data){.valid = true, .count = 3, .received_us = t};
  const char *ids[3] = {"helper", "atlas", "coding"};
  for (int i = 0; i < 3; i++) { strcpy(s.bots.data.b[i].id, ids[i]); strcpy(s.bots.data.b[i].name, ids[i]); s.bots.data.b[i].available = true; s.bots.data.b[i].reset_s = BOTS_NONE32; }
  s.helper.nbots = 3;
  if (chat) {
    s.helper.chat = true; s.helper.state = HV_DONE;
    helper_log_push(&s.helper.log, 'U', "earlier question");
    helper_log_push(&s.helper.log, 'B', "earlier answer");
  }
  return s;
}

/* ---- geometry ---------------------------------------------------------------------------------- */
static bool rect_safe(ask_rect r) {
  return set_safe_px(r.x, r.y) && set_safe_px(r.x + r.w - 1, r.y) && set_safe_px(r.x, r.y + r.h - 1) &&
         set_safe_px(r.x + r.w - 1, r.y + r.h - 1) && r.y + r.h <= ASK_BAND_Y;
}
static void geometry(void) {
  assert(2 * ASK_MIC_HIT_R >= 72 && ASK_ROW_CY + ASK_MIC_HIT_R <= ASK_BAND_Y && ASK_ROW_CY - ASK_MIC_HIT_R >= ASK_SIDE_Y - 2);
  /* The mic: a disc, every point of its rim safe; from its middle down the target goes on to the screen's edge (a low thumb). */
  int rim = 0;
  for (int a = 0; a < 360; a += 5) {
    int x = ASK_MIC_X + (int)(ASK_MIC_HIT_R * cosf(a * 3.14159265f / 180)), y = ASK_ROW_CY + (int)(ASK_MIC_HIT_R * sinf(a * 3.14159265f / 180));
    assert(set_safe_px(x, y) && ask_hit_mic(x, y));
    rim++;
  }
  assert(!ask_hit_mic(ASK_MIC_X, ASK_ROW_CY - ASK_MIC_HIT_R - 1));
  for (int y = ASK_ROW_CY; y < 448; y++)
    assert(ask_hit_mic(ASK_MIC_X - ASK_MIC_HIT_R, y) && ask_hit_mic(ASK_MIC_X + ASK_MIC_HIT_R, y) &&
           !ask_hit_mic(ASK_MIC_X - ASK_MIC_HIT_R - 1, y) && !ask_hit_mic(ASK_MIC_X + ASK_MIC_HIT_R + 1, y));
  /* The grid's cells: safe, >= 72 px, in two columns, apart from each other and above the Back of a bot's pages. */
  for (int i = 0; i < ASK_CELLS_MAX; i++) {
    ask_rect c = ask_rect_cell(i);
    assert(c.h >= 72 && c.w >= 72 && rect_safe(c) && c.y + c.h <= SET_BOT_BACK_Y - 8);
    for (int j = 0; j < i; j++) { ask_rect d = ask_rect_cell(j); assert(c.x + c.w <= d.x || d.x + d.w <= c.x || c.y + c.h <= d.y || d.y + d.h <= c.y); }
  }
  printf("geometry: mic target >= 72 px, drawn inside the safe area, reaching down to the edge (%d rim points); grid cells fit\n", rim);
}

/* ---- drawing zones ------------------------------------------------------------------------------ */
static uint16_t base[SPARKLES_PIXELS], layer[3][SPARKLES_PIXELS];
static int diff_count(const uint16_t *a, int *maxy, int *minx, int *maxx) {
  int n = 0;
  *maxy = -1; *minx = 368; *maxx = -1;
  for (int i = 0; i < SPARKLES_PIXELS; i++)
    if (a[i] != base[i]) { n++; int y = i / 368, x = i % 368; if (y > *maxy) *maxy = y; if (x < *minx) *minx = x; if (x > *maxx) *maxx = x; }
  return n;
}
static int shared_px(const uint16_t *a, const uint16_t *b) {
  int n = 0;
  for (int i = 0; i < SPARKLES_PIXELS; i++) n += a[i] != base[i] && b[i] != base[i];
  return n;
}
static void set_state(helper_view *h, helper_state st, int block) {
  h->state = st; h->block = (unsigned char)block;
  strcpy(h->id, st == HV_RUNNING || st == HV_STOPPING ? "0123456789abcdef0123456789abcdef" : "");
}
static int zones(void) {
  static helper_view h;
  struct { helper_state st; int block; const char *name; } cases[] = {
    {HV_IDLE, 0, "idle"}, {HV_LISTENING, 0, "listening"}, {HV_TRANSCRIBING, 0, "sending"}, {HV_RUNNING, 0, "working"},
    {HV_STOPPING, 0, "stopping"}, {HV_DONE, 0, "done"}, {HV_ERROR, 0, "error"}, {HV_INTERRUPTED, 0, "stopped"},
    {HV_IDLE, BR_EXHAUSTED, "no quota"}, {HV_IDLE, BR_SIGNIN, "sign in"}, {HV_IDLE, BR_LOADING, "connecting"},
  };
  int frames = 0;
  for (int mode = THEME_LIGHT; mode <= THEME_DARK; mode++) {
    theme_use(mode, 0);
    for (int chat = 0; chat <= 1; chat++)
      for (size_t c = 0; c < sizeof cases / sizeof cases[0]; c++)
        for (int lv = 0; lv <= 1000; lv += 500)
          for (int steps = 0; steps <= 3; steps += 3)
            for (int f = 0; f < 16; f++) {
              memset(&h, 0, sizeof h);
              h.nbots = 3; h.chat = chat; h.cont = chat;
              set_state(&h, cases[c].st, cases[c].block);
              h.level_milli = (unsigned)lv; h.orbs.time = f * 0.31f; h.orbs.level = lv / 1000.f; h.orbs.gather = cases[c].st == HV_LISTENING;
              for (int i = 0; i < steps; i++) { char s[40]; snprintf(s, sizeof s, "Reading file number %d of the project", i + 1); ask_steps_push(&h.steps, s); }
              if (cases[c].st == HV_ERROR) helper_note(&h, "Could not reach Hermes");
              if (cases[c].st == HV_LISTENING) h.holding = true;
              for (int i = 0; i < SPARKLES_PIXELS; i++) base[i] = 0x2104;
              /* three layers: bot, control row, caption / card */
              for (int k = 0; k < 3; k++) memcpy(layer[k], base, sizeof base);
              helper_draw_bot(layer[0], &h, BOT_LOOK_HELPER);
              ask_draw_mic(layer[1], &h);
              if (chat) ask_draw_card(layer[2], &h, helper_status(&h)[0] ? helper_status(&h) : "Hold the mic to talk", HH_TEXT);
              else if (cases[c].block) { helper_block_text bt = helper_block_lines(&h, "resets in 2h 00m"); helper_welcome_blocked(layer[2], 0, 0, &bt); }
              else ask_caption(layer[2], 184, HELPER_BOT_TEXT_Y - 6, "Hold the mic to talk to Hermes", HH_TEXT);
              int my, mnx, mxx;
              for (int k = 0; k < 3; k++) {
                int n = diff_count(layer[k], &my, &mnx, &mxx);
                if (my >= ASK_BAND_Y) { fprintf(stderr, "%s chat=%d layer %d draws at y=%d (Home band)\n", cases[c].name, chat, k, my); exit(1); }
                if (k == 1) {  /* the row, glow included, stays inside the panel's width */
                  assert(n > 800 && mnx >= 16 && mxx < 368 - 16);
                }
              }
              for (int a = 0; a < 3; a++) for (int b = a + 1; b < 3; b++) {
                int sh = shared_px(layer[a], layer[b]);
                if (sh) { fprintf(stderr, "%s chat=%d mode=%d f=%d: layers %d and %d share %d px\n", cases[c].name, chat, mode, f, a, b, sh); exit(1); }
              }
              frames++;
            }
  }
  theme_use(THEME_LIGHT, 0);
  printf("zones: bot, control row and caption/card never share a pixel; nothing in the Home band (%d frames, Light and Dark)\n", frames);
  return frames;
}
/* Bubbles never reach the info zone or the row: render the chat on its own. */
static void bubbles_clear(void) {
  static helper_view h;
  memset(&h, 0, sizeof h);
  h.chat = true; h.cont = true; h.state = HV_DONE; h.nbots = 3;
  static char longtxt[900];
  for (size_t i = 0; i + 1 < sizeof longtxt; i++) longtxt[i] = i % 9 == 8 ? ' ' : (char)('a' + i % 7);
  for (int k = 0; k < 3; k++) { helper_log_push(&h.log, 'U', "a question from me about tomorrow"); helper_log_push(&h.log, 'B', longtxt); }
  strcpy(h.transcript, "and what about the day after?"); strcpy(h.reply, "Clear except a call.");
  h.reveal = 99; h.user_in = h.bot_in = 1;
  for (int i = 0; i < SPARKLES_PIXELS; i++) base[i] = 0x2104;
  for (int scroll = 0; scroll <= 400; scroll += 100) {
    h.scroll = scroll;
    memcpy(layer[0], base, sizeof base);
    helper_chat(layer[0], &h, HELPER_CHAT_CLIP);
    memcpy(layer[1], base, sizeof base); ask_draw_mic(layer[1], &h);
    memcpy(layer[2], base, sizeof base); ask_draw_card(layer[2], &h, "Hold the mic to talk", HH_TEXT);
    int my, a, b;
    diff_count(layer[0], &my, &a, &b);
    assert(my < HELPER_STATUS_Y);
    assert(shared_px(layer[0], layer[1]) == 0 && shared_px(layer[0], layer[2]) == 0);
  }
  puts("bubbles end above the info zone and never touch the row or the card");
}

/* ---- touch behaviour ----------------------------------------------------------------------------- */
static void mic_hold_and_tap(void) {
  for (int chat = 0; chat <= 1; chat++) {
    home_ui s = runnable(chat);
    /* A quick tap on the mic records nothing and says how. */
    finger_tap(&s, ASK_MIC_X, ASK_ROW_CY);
    assert(!s.helper.want_record && s.helper.state == (chat ? HV_DONE : HV_IDLE));
    assert(!strcmp(s.helper.note, "Hold to talk"));
    /* A hold arms after HELPER_ARM_US and records, exactly like holding the bot. */
    s = runnable(chat);
    hold(&s, ASK_MIC_X, ASK_ROW_CY, 600);
    assert(s.helper.state == HV_LISTENING && s.helper.want_record);
    sample(&s, false, 0, 0);
    assert(s.helper.state == HV_IDLE && s.helper.want_cancel && !s.helper.want_send);  /* too short: cancelled */
    s = runnable(chat);
    hold(&s, ASK_MIC_X, ASK_ROW_CY, 2000);
    assert(s.helper.state == HV_LISTENING);
    sample(&s, false, 0, 0);
    assert(s.helper.state == HV_TRANSCRIBING && s.helper.want_send && s.helper.chat);
    /* The edge of the disc records; just outside it does not (nothing else is there). */
    s = runnable(chat);
    hold(&s, ASK_MIC_X + ASK_MIC_HIT_R - 1, ASK_ROW_CY, 600);
    assert(s.helper.state == HV_LISTENING);
    s = runnable(chat);
    hold(&s, ASK_MIC_X + ASK_MIC_HIT_R + 4, ASK_ROW_CY, 600);
    assert(s.helper.state != HV_LISTENING && !s.helper.want_record);
    /* Holding the bot still works. */
    s = runnable(chat);
    float cx, cy, u; helper_bot_place(&s.helper, &cx, &cy, &u);
    hold(&s, (int)cx, (int)cy, 600);
    assert(s.helper.state == HV_LISTENING && s.helper.want_record);
  }
  puts("mic: tap hints, hold records and sends like the bot, the bot still records, the disc edge is exact");
}
static void mic_is_stop_when_working(void) {
  struct { helper_state st; bool id; bool stoppable; } cases[] = {
    {HV_RUNNING, 1, 1}, {HV_TRANSCRIBING, 1, 1}, {HV_TRANSCRIBING, 0, 0}, {HV_STOPPING, 1, 0},
  };
  for (size_t c = 0; c < sizeof cases / sizeof cases[0]; c++) {
    home_ui s = runnable(true);
    set_state(&s.helper, cases[c].st, 0);
    if (cases[c].id) strcpy(s.helper.id, "0123456789abcdef0123456789abcdef");
    finger_tap(&s, ASK_MIC_X, ASK_ROW_CY);
    assert(!s.helper.want_record);
    assert(s.helper.want_stop == cases[c].stoppable);
    if (cases[c].stoppable) assert(s.helper.state == HV_STOPPING);
    /* Holding it while working never records either. */
    s = runnable(true); set_state(&s.helper, cases[c].st, 0);
    if (cases[c].id) strcpy(s.helper.id, "0123456789abcdef0123456789abcdef");
    hold(&s, ASK_MIC_X, ASK_ROW_CY, 800);
    assert(!s.helper.want_record && s.helper.state != HV_LISTENING);
  }
  puts("mic: Stop while a command can be stopped; never records while working");
}
static void blocked_mic_does_nothing(void) {
  int blocks[] = {BR_EXHAUSTED, BR_SIGNIN, BR_LOADING};
  for (size_t b = 0; b < 3; b++) {
    home_ui s = runnable(true);
    if (blocks[b] == BR_LOADING) s.saved = true;   /* joining Wi-Fi: not connected yet */
    else { s.bots.data.b[0].available = false; s.bots.data.b[0].reason = (unsigned char)blocks[b]; }
    home_bots_sync(&s, t);
    assert(s.helper.block == blocks[b] && !helper_can_press_mic(&s.helper));
    hold(&s, ASK_MIC_X, ASK_ROW_CY, 1200);
    assert(!s.helper.want_record && s.helper.state == HV_DONE);
    sample(&s, false, 0, 0);
    assert(!s.helper.want_send && !s.helper.want_stop);
  }
  puts("blocked mic (quota, sign in, connecting): no record, no stop");
}
/* The row used to hold a new chat button on the left and a settings button on the right: both are gone, and a touch
 * where they were does nothing (a new chat is the swipe down from the top, helper_ui_test.c). */
static void nothing_beside_the_mic(void) {
  static const int xs[] = {36, 60, 100, 268, 300, 332};
  for (int st = 0; st < 3; st++)
    for (size_t k = 0; k < sizeof xs / sizeof xs[0]; k++) {
      home_ui s = runnable(true);
      if (st) { set_state(&s.helper, st == 2 ? HV_TRANSCRIBING : HV_RUNNING, 0); strcpy(s.helper.id, "0123456789abcdef0123456789abcdef"); }
      helper_state before = s.helper.state;
      finger_tap(&s, xs[k], ASK_ROW_CY);
      hold(&s, xs[k], ASK_ROW_CY, 900);
      sample(&s, false, 0, 0);
      assert(s.helper.chat && s.helper.log.used && s.helper.state == before && !s.helper.want_record && !s.helper.want_stop && !s.helper.want_cancel);
      assert(s.page == HELPER && s.helper.id[0] == (st ? '0' : 0));
    }
  puts("row: a touch where new chat and settings were does nothing; the page and a running turn stay");
}

/* ---- the choice grid ----------------------------------------------------------------------------- */
static void grid_picks(void) {
  ask_bot_models m;
  memset(&m, 0, sizeof m);
  m.n = 2;
  strcpy(m.m[0].name, "Fast"); strcpy(m.m[0].arg, "vendor/fast-model");
  strcpy(m.m[1].name, "Deep"); strcpy(m.m[1].arg, "deep-model --provider acme");
  ask_pref p; ask_sess ss;
  memset(&p, 0, sizeof p); ask_sess_fresh(&ss);
  assert(ask_cells(ASK_PICK_THINK, 2) == ASK_THINK_N && ask_cells(ASK_PICK_MODEL, 2) == 3 && ask_cells(ASK_PICK_NONE, 2) == 0 && ask_cells(ASK_PICK_MODEL, 0) == 1);
  assert(ask_pick(ASK_PICK_THINK, 3, &p, &ss, &m) && p.think == 3 && !ss.think_known);   /* Ultra */
  assert(!ask_pick(ASK_PICK_THINK, 3, &p, &ss, &m));                                      /* the same again: nothing new to save */
  assert(!ask_pick(ASK_PICK_THINK, ASK_THINK_N, &p, &ss, &m) && !ask_pick(ASK_PICK_THINK, -1, &p, &ss, &m) && p.think == 3);
  assert(ask_pick(ASK_PICK_MODEL, 2, &p, &ss, &m) && !strcmp(p.model, "deep-model --provider acme") && ask_model_choice(&p, &m) == 2);
  assert(ask_pick(ASK_PICK_MODEL, 0, &p, &ss, &m) && !p.model[0] && ask_model_choice(&p, &m) == 0);
  assert(!ask_pick(ASK_PICK_MODEL, 3, &p, &ss, &m) && !ask_pick(ASK_PICK_MODEL, 1, &p, &ss, NULL));
  strcpy(p.model, "gone-model");
  char label[ASK_NAME + 4];
  assert(ask_model_choice(&p, &m) == -1 && !strcmp(ask_model_label(&p, &m, label, sizeof label), "Custom"));
  puts("grid: Thinking and Model picks change only the pick, ignore cells that are not there, show Custom for an unlisted model");
}
/* A cell draws inside its box, in both themes, chosen or not, with the longest name. */
static void grid_cells_draw(void) {
  static uint16_t p[SPARKLES_PIXELS];
  for (int mode = THEME_LIGHT; mode <= THEME_DARK; mode++) {
    theme_use(mode, 0);
    for (int chosen = 0; chosen <= 1; chosen++)
      for (int i = 0; i < ASK_CELLS_MAX; i++) {
        for (int k = 0; k < SPARKLES_PIXELS; k++) p[k] = 0x2104;
        ask_rect r = ask_rect_cell(i);
        ask_rect box = ask_sheet_cell(p, r, i % 2 ? "Default" : "ultra-long-model-name", chosen, NULL);
        assert(box.x >= r.x && box.x + box.w <= r.x + r.w && box.y >= r.y && box.y + box.h <= r.y + r.h);
        int inside = 0, outside = 0;
        for (int y = 0; y < 448; y++) for (int x = 0; x < 368; x++) if (p[y * 368 + x] != 0x2104) { if (ask_in(r, x, y)) inside++; else outside++; }
        assert(inside > 3000 && outside == 0);
      }
  }
  theme_use(THEME_LIGHT, 0);
  puts("grid: a cell draws inside its box, chosen and not, Light and Dark");
}

int main(void) {
  geometry();
  zones();
  bubbles_clear();
  mic_hold_and_tap();
  mic_is_stop_when_working();
  blocked_mic_does_nothing();
  nothing_beside_the_mic();
  grid_picks();
  grid_cells_draw();
  puts("ask controls: PASS");
  return 0;
}
