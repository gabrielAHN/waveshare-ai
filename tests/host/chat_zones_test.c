/* Continued talk: the chat bubbles and the controls (status row, the compact bot with its listening
 * pulse, working orbit and stop badge, and the round mic in its light) must never paint the same pixel, in any state or
 * animation phase, with a full conversation on screen. Renders each part alone over the same orbs. On its way to
 * another chat (ask_move.h) the chat keeps clear of its own info row; what comes down is gone before the mic. */
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "home_render.h"
static uint16_t base[SPARKLES_PIXELS], chat[SPARKLES_PIXELS], ctl[SPARKLES_PIXELS], head[SPARKLES_PIXELS];
static int shared(helper_view *h, int *row, bool mic) {
  orbs_render(&h->orbs, base);
  memcpy(chat, base, sizeof base); helper_chat(chat, h, HELPER_CHAT_CLIP);
  memcpy(ctl, base, sizeof base); helper_chat_info(h, ctl, BOT_LOOK_CODING, ""); if (mic) ask_draw_mic(ctl, h);
  memcpy(head, base, sizeof base); helper_bot_header(head, h, "Helper");
  int n = 0;
  for (int i = 0; i < SPARKLES_PIXELS; i++) {
    int c = chat[i] != base[i], k = ctl[i] != base[i], t = head[i] != base[i];
    if (c + k + t > 1) { if (!n) *row = i / 368; n++; }
  }
  return n;
}
/* The live steps card: the current step is all there, on two lines when it needs them (two phrases that only part near their
 * end must not look alike), the older ones make room for it, and nothing leaves the card. */
static void steps_card(void) {
  static helper_view h;
  static const char *const phrase[] = {"Reading the page", "Checking your calendar", "Checking your calls", "Looking for the trains to Kyoto tomorrow",
                                       "Looking for the trains to Kyoto on Friday"};
  enum { PHRASES = sizeof phrase / sizeof phrase[0] };
  h.chat = true; h.state = HV_RUNNING; strcpy(h.id, "0123456789abcdef0123456789abcdef");
  for (int before = 0; before < ASK_STEPS; before++) {
    static uint16_t shot[PHRASES][SPARKLES_PIXELS];
    for (int k = 0; k < PHRASES; k++) {
      ask_steps_clear(&h.steps);
      for (int i = 0; i < before; i++) { char done[24]; snprintf(done, sizeof done, "Step number %d", i + 1); ask_steps_push(&h.steps, done); }
      ask_steps_push(&h.steps, phrase[k]);
      assert(h.steps.n == before + 1 && h.steps.live);
      memset(base, 0x5a, sizeof base); memcpy(shot[k], base, sizeof base);
      ask_draw_card(shot[k], &h, "", 0);
      for (int i = 0; i < SPARKLES_PIXELS; i++) if (shot[k][i] != base[i]) {
        const int x = i % 368, y = i / 368;
        assert(x >= HELPER_CARD_X - 1 && x <= HELPER_CARD_X + HELPER_CARD_W && y >= HELPER_STATUS_Y - 1 && y <= HELPER_STATUS_Y + HELPER_CARD_H);
      }
      for (int j = 0; j < k; j++) assert(memcmp(shot[j], shot[k], sizeof shot[k]));
    }
  }
}
int main(void) {
  steps_card();
  static helper_view h;
  h.chat = true; h.cont = true; h.nbots = 3;
  static char longtxt[900];
  for (size_t i = 0; i + 1 < sizeof longtxt; i++) longtxt[i] = i % 9 == 8 ? ' ' : (char)('a' + i % 7);
  for (int t = 0; t < 3; t++) { helper_log_push(&h.log, 'U', "a question from me about tomorrow"); helper_log_push(&h.log, 'B', longtxt); }
  struct { helper_state st; bool id; bool block; const char *name; } cases[] = {
    {HV_DONE, 0, 0, "done"}, {HV_LISTENING, 0, 0, "listening"}, {HV_TRANSCRIBING, 0, 0, "sending"},
    {HV_TRANSCRIBING, 1, 0, "sent"}, {HV_RUNNING, 1, 0, "running"}, {HV_STOPPING, 1, 0, "stopping"},
    {HV_ERROR, 0, 0, "error"}, {HV_INTERRUPTED, 0, 0, "stopped"}, {HV_DONE, 0, 1, "no-quota"},
  };
  int checked = 0;
  for (size_t c = 0; c < sizeof cases / sizeof cases[0]; c++) {
    h.state = cases[c].st; h.block = cases[c].block ? BR_EXHAUSTED : 0;
    strcpy(h.id, cases[c].id ? "0123456789abcdef0123456789abcdef" : "");
    strcpy(h.transcript, cases[c].st == HV_LISTENING ? "" : "and what about the day after tomorrow?");
    strcpy(h.reply, cases[c].st == HV_DONE ? "The day after is clear except for a 4pm call." : "");
    helper_note(&h, cases[c].st == HV_ERROR ? "Could not reach Hermes" : "");
    h.reveal = (float)strlen(h.reply); h.user_in = h.bot_in = 1;
    h.level_milli = 1000;
    h.orbs.level = h.orbs.gather = 1;   /* the brightest light */
    for (int way = 0; way < 4; way++)
      for (int scroll = 0; scroll <= 400; scroll += 200)
        for (int f = 0; f < 24; f++) {  /* orbit / halo / dots phases */
          h.orbs.time = f * 0.137f; h.scroll = scroll;
          h.move = (ask_move){.phase = way ? ASK_DRAG : ASK_STILL, .down = way == 3, .at = way == 1 ? -9.f * f : (way == 2 ? 9.f * f : (way == 3 ? 6.f * f : 0))};
          int row = -1, n = shared(&h, &row, !way);
          if (n) { fprintf(stderr, "%s way=%d scroll=%d f=%d: %d shared px, first at y=%d\n", cases[c].name, way, scroll, f, n, row); return 1; }
          if (way == 3) {   /* down: below the line where it is gone there is only light and the mic */
            memcpy(chat, base, sizeof base); helper_render_overlay(&h, chat, HELPER_CHAT_CLIP, BOT_LOOK_CODING, "");
            memcpy(ctl, base, sizeof base); ask_draw_mic(ctl, &h);
            if (h.move.at >= 28) for (int i = HELPER_SINK_Y * 368; i < SPARKLES_PIXELS; i++) if (chat[i] != ctl[i]) { fprintf(stderr, "%s pulled %.0f px: the old chat shows at y=%d, by the mic\n", cases[c].name, (double)h.move.at, i / 368); return 1; }
          }
          checked++;
        }
  }
  printf("chat zones: bubbles, controls and header never share a pixel (%d frames): PASS\n", checked);
  return 0;
}
