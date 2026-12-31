/* The WGS1 gestures (gesture_replay.h, run by home_wifi.c) must behave like a finger: drag down = older messages,
 * drag up = newer ones and never a new chat, the Home pull (bottom-edge UP to centre) = Home, the Home tile
 * swipe + tap reopens Ask with the SAME conversation, and the pull from the top = a new chat. */
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "home_render.h"
#include "gesture_replay.h"
static int64_t t = 1000000;
static uint16_t px[SPARKLES_PIXELS];
static void replay(home_ui *ui, unsigned g) { int64_t c = t; gesture_replay(ui, g, &c); t = c + 10000; }
static void idle(home_ui *s, int ms) { for (int i = 0; i < ms / 10; i++) { t += 10000; home_sample(s, t, false, 0, 0); } }
static void paint(home_ui *s) { s->live_now_us = t; assert(home_render(s, px, SPARKLES_PIXELS)); helper_measured(&s->helper, &s->helper, helper_scroll_extent); }

int main(void) {
  home_ui s = (home_ui){.connected=true,.saved=true,.pair={.state=PAIR_ENROLLED_UNPAIRED},.phone={.st={.valid=true,.state=PH_AUTHORIZED,.flags=PHONE_FLAG_REQUIRED}}}; s.page = HELPER; s.tile = 1;  /* Ask ON: Wi-Fi, linked host, signed in */
  s.bots.data = (bots_data){.valid = true, .count = 3, .received_us = t};
  const char *ids[3] = {"helper", "atlas", "coding"};
  for (int i = 0; i < 3; i++) { strcpy(s.bots.data.b[i].id, ids[i]); strcpy(s.bots.data.b[i].name, ids[i]); s.bots.data.b[i].available = true; s.bots.data.b[i].reset_s = BOTS_NONE32; }
  /* a finished, long conversation */
  helper_view *h = &s.helper;
  static char longtxt[1200];
  for (size_t i = 0; i + 1 < sizeof longtxt; i++) longtxt[i] = i % 9 == 8 ? ' ' : 'a' + (char)(i % 7);
  for (int turn = 0; turn < 3; turn++) {
    helper_log_push(&h->log, 'U', "a question from me"); helper_log_push(&h->log, 'B', longtxt);
  }
  h->chat = true; h->cont = true; h->state = HV_DONE;
  idle(&s, 100); paint(&s);
  assert(h->scroll_max > 0);
  unsigned used = h->log.used;
  replay(&s, GESTURE_OLDER); idle(&s, 50);
  assert(s.page == HELPER && h->scroll > 0 && h->cont && h->log.used == used);  /* read older, nothing lost */
  replay(&s, GESTURE_HOME); idle(&s, 400);
  assert(s.page == HOME);
  replay(&s, GESTURE_OPEN_ASK); idle(&s, 400);
  assert(s.page == HELPER && h->cont && h->chat && h->log.used == used);         /* back to the same chat */
  paint(&s);
  s.tile = 0; replay(&s, GESTURE_HOME); idle(&s, 400); assert(s.page == HOME);
  replay(&s, GESTURE_OPEN_ASK); idle(&s, 400); assert(s.page == HELPER && s.tile == 1 && h->log.used == used);
  replay(&s, GESTURE_HOME); idle(&s, 400); assert(s.page == HOME);
  s.tile = 2; replay(&s, GESTURE_OPEN_ASK); idle(&s, 400); assert(s.page == HELPER && s.tile == 1 && h->log.used == used);
  /* Drag up = back to the newest message, and nothing more. */
  h->scroll = 0; paint(&s);
  replay(&s, GESTURE_OLDER); idle(&s, 50); paint(&s);
  int older = h->scroll;
  replay(&s, GESTURE_NEWER); idle(&s, 600);
  assert(older > 0 && h->scroll < older);
  replay(&s, GESTURE_NEWER); replay(&s, GESTURE_NEWER); idle(&s, 600);
  assert(h->scroll == 0 && h->cont && h->log.used == used && h->chat && h->move.phase == ASK_STILL);
  /* From the top down = new chat. */
  replay(&s, GESTURE_TOP_NEW); idle(&s, 1200);
  assert(!h->cont && h->log.used == 0 && !h->chat && h->move.phase == ASK_STILL);
  puts("WGS1 gesture replays (older, Home, reopen Ask keeps chat, new chat): PASS");
  return 0;
}
