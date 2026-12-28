/* The Ask page's round mic, new chat / settings buttons, live steps card and settings sheet, through the real
 * touch path (home_sample) and the real renderer:
 *  - every target is >= 72 px, inside the rounded safe area (set_safe_px) and clear of the bottom Home band;
 *  - nothing the controls draw reaches y >= ASK_BAND_Y, in either layout, any state, any animation phase,
 *    Light and Dark; the bot, the control row and the card/caption never share a pixel; bubbles never touch them;
 *  - hold on the mic records exactly like holding the bot; a tap only hints; while working the mic is Stop;
 *    blocked (quota / sign in / connecting) it neither records nor stops; the side buttons never record;
 *  - the gear opens the sheet without touching a running turn, Back leaves one step at a time, picking a
 *    choice saves it and returns, new chat is refused while a turn runs. */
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
  ask_sync(&s.helper, "helper");
  if (chat) {
    s.helper.chat = true; s.helper.state = HV_DONE;
    helper_log_push(&s.helper.log, 'U', "earlier question");
    helper_log_push(&s.helper.log, 'B', "earlier answer");
  }
  return s;
}
static ask_models models_for_helper(void) {
  ask_models m;
  memset(&m, 0, sizeof m);
  m.valid = true; m.count = 1;
  strcpy(m.b[0].id, "helper"); m.b[0].n = 2;
  strcpy(m.b[0].m[0].name, "Fast"); strcpy(m.b[0].m[0].arg, "vendor/fast-model");
  strcpy(m.b[0].m[1].name, "Deep"); strcpy(m.b[0].m[1].arg, "deep-model --provider acme");
  return m;
}

/* ---- geometry ---------------------------------------------------------------------------------- */
static bool rect_safe(ask_rect r) {
  return set_safe_px(r.x, r.y) && set_safe_px(r.x + r.w - 1, r.y) && set_safe_px(r.x, r.y + r.h - 1) &&
         set_safe_px(r.x + r.w - 1, r.y + r.h - 1) && r.y + r.h <= ASK_BAND_Y;
}
static void geometry(void) {
  ask_rect nr = ask_rect_new(), gr = ask_rect_gear(), br = ask_rect_back();
  assert(nr.w >= 72 && nr.h >= 72 && gr.w >= 72 && gr.h >= 72 && br.h >= 72);
  assert(rect_safe(nr) && rect_safe(gr) && rect_safe(br));
  assert(2 * ASK_MIC_HIT_R >= 72 && ASK_ROW_CY + ASK_MIC_HIT_R <= ASK_BAND_Y && ASK_ROW_CY - ASK_MIC_HIT_R >= ASK_SIDE_Y - 2);
  /* The mic hit disc: every point of its rim is safe, and nothing of it is in the Home band. */
  int rim = 0;
  for (int a = 0; a < 360; a += 5) {
    int x = ASK_MIC_X + (int)(ASK_MIC_HIT_R * cosf(a * 3.14159265f / 180)), y = ASK_ROW_CY + (int)(ASK_MIC_HIT_R * sinf(a * 3.14159265f / 180));
    assert(set_safe_px(x, y) && ask_hit_mic(x, y));
    rim++;
  }
  assert(!ask_hit_mic(ASK_MIC_X + ASK_MIC_HIT_R + 1, ASK_ROW_CY) && !ask_hit_mic(ASK_MIC_X, ASK_BAND_Y + 2));
  /* The three buttons do not touch each other. */
  assert(nr.x + nr.w <= ASK_MIC_X - ASK_MIC_HIT_R && gr.x >= ASK_MIC_X + ASK_MIC_HIT_R && nr.x + nr.w <= gr.x);
  /* Sheet rows, cells and the note line: safe, >= 72 px high, and clear of Back. */
  for (int i = 0; i < ASK_CELLS_MAX; i++) {
    ask_rect c = ask_rect_cell(i);
    assert(c.h >= 72 && c.w >= 72 && rect_safe(c) && c.y + c.h <= ASK_BACK_Y - 8);
    for (int j = 0; j < i; j++) { ask_rect d = ask_rect_cell(j); assert(c.x + c.w <= d.x || d.x + d.w <= c.x || c.y + c.h <= d.y || d.y + d.h <= c.y); }
  }
  for (int i = 0; i < 2; i++) { ask_rect r = ask_rect_row(i); assert(r.h >= 72 && rect_safe(r) && r.y + r.h <= ASK_BACK_Y - 8); }
  printf("geometry: targets >= 72 px, inside the safe area, nothing in the Home band (%d rim points)\n", rim);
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
              h.nbots = 3; h.chat = chat; h.cont = chat; ask_sync(&h, "helper");
              strcpy(h.bot_id, "helper");
              set_state(&h, cases[c].st, cases[c].block);
              h.level_milli = (unsigned)lv; h.orbs.time = f * 0.31f; h.orbs.level = lv / 1000.f;
              for (int i = 0; i < HELPER_WAVE; i++) h.wave[i] = 250;
              for (int i = 0; i < steps; i++) { char s[40]; snprintf(s, sizeof s, "Reading file number %d of the project", i + 1); ask_steps_push(&h.steps, s); }
              if (cases[c].st == HV_ERROR) helper_note(&h, "Could not reach Hermes");
              if (cases[c].st == HV_LISTENING) h.holding = true;
              for (int i = 0; i < SPARKLES_PIXELS; i++) base[i] = 0x2104;
              /* three layers: bot, control row, caption / card (+ the level bars in the welcome layout) */
              for (int k = 0; k < 3; k++) memcpy(layer[k], base, sizeof base);
              helper_draw_bot(layer[0], &h, BOT_LOOK_HELPER);
              ask_draw_row(layer[1], &h);
              if (chat) ask_draw_card(layer[2], &h, helper_status(&h)[0] ? helper_status(&h) : "Hold the mic to talk", HH_TEXT);
              else if (cases[c].block) { helper_block_text bt = helper_block_lines(&h, "resets in 2h 00m"); helper_welcome_blocked(layer[2], &bt); }
              else { ask_caption(layer[2], 184, HELPER_BOT_TEXT_Y - 6, "Hold the mic to talk to Hermes", HH_TEXT); if (cases[c].st == HV_LISTENING) helper_side_wave(layer[2], &h, HELPER_BOT_Y, HELPER_WAVE_GAP_BIG, 6); }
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
    ask_draw_row(layer[1], &h);   /* layer[1] still holds an old frame: start from base */
    memcpy(layer[1], base, sizeof base); ask_draw_row(layer[1], &h);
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
    /* ...yet the gear still opens the sheet, so Thinking can be chosen while blocked. */
    finger_tap(&s, ASK_GEAR_X + 36, ASK_ROW_CY);
    assert(s.helper.ask.sheet == ASK_S_ROOT);
  }
  puts("blocked mic (quota, sign in, connecting): no record, no stop; settings still open");
}
static void side_buttons(void) {
  /* New chat: between commands only; it never records, and a hold on it is not a tap. */
  home_ui s = runnable(true);
  finger_tap(&s, ASK_NEW_X + 36, ASK_ROW_CY);
  assert(!s.helper.chat && !s.helper.log.used && !s.helper.want_record && !s.helper.ask.sheet);
  s = runnable(true);
  hold(&s, ASK_NEW_X + 36, ASK_ROW_CY, 900);
  sample(&s, false, 0, 0);
  assert(s.helper.chat && !s.helper.want_record);  /* a long press on it is neither a tap nor a recording */
  /* While Hermes works, new chat does nothing (it must not cancel the turn) and the gear opens the sheet. */
  for (int st = 0; st < 2; st++) {
    s = runnable(true);
    set_state(&s.helper, st ? HV_TRANSCRIBING : HV_RUNNING, 0);
    strcpy(s.helper.id, "0123456789abcdef0123456789abcdef");
    helper_state before = s.helper.state;
    finger_tap(&s, ASK_NEW_X + 36, ASK_ROW_CY);
    assert(s.helper.chat && s.helper.state == before && !s.helper.want_stop && s.helper.log.used);
    finger_tap(&s, ASK_GEAR_X + 36, ASK_ROW_CY);
    assert(s.helper.ask.sheet == ASK_S_ROOT && s.helper.state == before && !s.helper.want_stop && !s.helper.want_cancel);
    assert(s.helper.id[0] && s.helper.chat);
    /* Touching the sheet's empty space or the page under it never stops or records. */
    finger_tap(&s, ASK_MIC_X, 20);
    hold(&s, ASK_MIC_X, 30, 900);
    sample(&s, false, 0, 0);
    assert(s.helper.state == before && !s.helper.want_stop && !s.helper.want_record && s.helper.ask.sheet == ASK_S_ROOT);
    finger_tap(&s, ASK_BACK_X + 20, ASK_BACK_Y + 30);
    assert(s.helper.ask.sheet == ASK_S_CLOSED && s.helper.state == before && s.helper.id[0]);
  }
  /* A drag that starts on a side button is not a tap. */
  s = runnable(true);
  sample(&s, true, ASK_GEAR_X + 36, ASK_ROW_CY);
  for (int i = 0; i < 6; i++) sample(&s, true, ASK_GEAR_X + 36 - i * 8, ASK_ROW_CY);
  sample(&s, false, 0, 0);
  assert(!s.helper.ask.sheet);
  puts("side buttons: tap only; new chat never cancels a turn; the gear opens the sheet while Hermes works");
}
static void sheet_navigation(void) {
  home_ui s = runnable(true);
  s.helper.models = models_for_helper();
  ask_sync(&s.helper, "helper");
  assert(s.helper.nmodels == 2);
  finger_tap(&s, ASK_GEAR_X + 36, ASK_ROW_CY);
  assert(s.helper.ask.sheet == ASK_S_ROOT && s.helper.mpoll.refresh);
  /* Root: Model first, Thinking second. */
  finger_tap(&s, 100, ask_rect_row(1).y + 30);
  assert(s.helper.ask.sheet == ASK_S_THINK);
  finger_tap(&s, ask_rect_cell(3).x + 30, ask_rect_cell(3).y + 30);   /* Ultra */
  assert(s.helper.ask.sheet == ASK_S_ROOT && s.helper.pref[0].think == 3 && s.helper.pref_save);
  assert(!s.helper.sess[0].think_known);
  s.helper.pref_save = false;
  finger_tap(&s, 100, ask_rect_row(0).y + 30);
  assert(s.helper.ask.sheet == ASK_S_MODEL);
  finger_tap(&s, ask_rect_cell(2).x + 30, ask_rect_cell(2).y + 30);   /* the second listed model */
  assert(s.helper.ask.sheet == ASK_S_ROOT && !strcmp(s.helper.pref[0].model, "deep-model --provider acme") && s.helper.pref_save);
  /* Another bot keeps its own choice. */
  assert(s.helper.pref[1].think == 0 && !s.helper.pref[1].model[0]);
  /* Back from a picker returns to the root; Back from the root closes. */
  finger_tap(&s, 100, ask_rect_row(1).y + 30);
  finger_tap(&s, ASK_BACK_X + 20, ASK_BACK_Y + 30);
  assert(s.helper.ask.sheet == ASK_S_ROOT);
  finger_tap(&s, ASK_BACK_X + 20, ASK_BACK_Y + 30);
  assert(s.helper.ask.sheet == ASK_S_CLOSED);
  /* Without models: only Thinking is a row, at the first position; the model picker cannot be opened. */
  s = runnable(true);
  finger_tap(&s, ASK_GEAR_X + 36, ASK_ROW_CY);
  finger_tap(&s, 100, ask_rect_row(1).y + 30);
  assert(s.helper.ask.sheet == ASK_S_ROOT);
  finger_tap(&s, 100, ask_rect_row(0).y + 30);
  assert(s.helper.ask.sheet == ASK_S_THINK);
  /* Leaving the page closes the sheet. */
  helper_leave(&s.helper);
  assert(s.helper.ask.sheet == ASK_S_CLOSED);
  puts("sheet: Model/Thinking pickers save per bot, Back steps up, no models -> Thinking only");
}

/* ---- the sheet and the card render (every screen, both themes), nothing in the Home band ------------- */
static void sheet_render(void) {
  static uint16_t p[SPARKLES_PIXELS];
  for (int mode = THEME_LIGHT; mode <= THEME_DARK; mode++) {
    theme_use(mode, 0);
    for (int screen = ASK_S_ROOT; screen <= ASK_S_MODEL; screen++)
      for (int models = 0; models <= 1; models++) {
        home_ui s = runnable(true);
        if (models) { s.helper.models = models_for_helper(); ask_sync(&s.helper, "helper"); }
        if (screen == ASK_S_MODEL && !models) continue;
        s.helper.ask.sheet = (uint8_t)screen;
        strcpy(s.helper.sess[0].think_note, "Hermes did not accept it");
        home_render(&s, p, SPARKLES_PIXELS);
        int unique = 0;
        for (int y = 0; y < 448; y++) for (int x = 0; x < 368; x++) unique += p[y * 368 + x] != p[0];
        assert(unique > 5000);
        for (int y = ASK_BAND_Y; y < 448; y++) for (int x = 0; x < 368; x++) assert(p[y * 368 + x] == p[447 * 368 + 184]);
      }
  }
  theme_use(THEME_LIGHT, 0);
  puts("sheet render: every screen draws, nothing in the Home band (Light and Dark)");
}

int main(void) {
  geometry();
  zones();
  bubbles_clear();
  mic_hold_and_tap();
  mic_is_stop_when_working();
  blocked_mic_does_nothing();
  side_buttons();
  sheet_navigation();
  sheet_render();
  puts("ask controls: PASS");
  return 0;
}
