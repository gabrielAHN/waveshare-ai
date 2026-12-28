/* Host preview of the Ask page's controls from the real renderer: idle, listening (two levels), working with
 * live steps, a reply, blocked, and the settings sheet, in Light, plus idle / listening / sheet in Dark.
 * Writes <dir>-<name>.ppm (tests/preview/ask_sheet.py joins them into one PNG).
 * Host preview; compile against the named-device core and shared plugin headers. */
#include <stdio.h>
#include "home_render.h"

static void save(const char *dir, const char *name, const uint16_t *p) {
  char path[512];
  snprintf(path, sizeof path, "%s-%s.ppm", dir, name);
  FILE *f = fopen(path, "wb");
  if (!f) { perror(path); return; }
  fprintf(f, "P6\n368 448\n255\n");
  for (int i = 0; i < SPARKLES_PIXELS; i++) {
    unsigned char rgb[3] = {(unsigned char)((p[i] >> 11) * 255 / 31), (unsigned char)(((p[i] >> 5) & 63) * 255 / 63),
                            (unsigned char)((p[i] & 31) * 255 / 31)};
    fwrite(rgb, 1, 3, f);
  }
  fclose(f);
  printf("%s\n", path);
}
static int64_t now = 1;
static void tick(home_ui *s, float seconds) { for (int i = 0; i < (int)(seconds * 100); i++) helper_tick(&s->helper, now += 10000); }
static home_ui *fresh(int mode, bool chat) {
  static home_ui s;
  memset(&s, 0, sizeof s);
  s.page = HELPER; s.theme_mode = (uint8_t)mode;
  s.bots.data = (bots_data){.valid = true, .count = 3, .received_us = now};
  const char *ids[3] = {"helper", "atlas", "coding"}, *names[3] = {"Helper", "Atlas", "Coding"};
  for (int i = 0; i < 3; i++) { strcpy(s.bots.data.b[i].id, ids[i]); strcpy(s.bots.data.b[i].name, names[i]); s.bots.data.b[i].available = true; s.bots.data.b[i].reset_s = BOTS_NONE32; }
  s.helper.nbots = 3;
  strcpy(s.helper.bot_id, "helper");
  s.helper.models.valid = true; s.helper.models.count = 1;
  strcpy(s.helper.models.b[0].id, "helper"); s.helper.models.b[0].n = 3;
  strcpy(s.helper.models.b[0].m[0].name, "Fast"); strcpy(s.helper.models.b[0].m[0].arg, "fast-model");
  strcpy(s.helper.models.b[0].m[1].name, "Balanced"); strcpy(s.helper.models.b[0].m[1].arg, "balanced-model");
  strcpy(s.helper.models.b[0].m[2].name, "Deep"); strcpy(s.helper.models.b[0].m[2].arg, "deep-model --provider acme");
  ask_sync(&s.helper, "helper");
  if (chat) {
    s.helper.chat = true; s.helper.cont = true; s.helper.state = HV_DONE;
    helper_log_push(&s.helper.log, 'U', "What's on my calendar tomorrow morning?");
    helper_log_push(&s.helper.log, 'B', "You have a design review at 9:30 and a 1:1 with Sam at 11.");
    s.helper.user_in = s.helper.bot_in = 1; s.helper.reveal = 999;
  }
  tick(&s, 3);
  return &s;
}
static void listen(home_ui *s, unsigned level) {
  helper_press(&s->helper, now);
  for (int i = 0; i < 90; i++) { s->helper.level_milli = level; tick(s, 0.01f); }
}
int main(int argc, char **argv) {
  const char *dir = argc > 1 ? argv[1] : "ask-preview";
  static uint16_t p[SPARKLES_PIXELS];
  char name[64];
  for (int mode = THEME_LIGHT; mode <= THEME_DARK; mode++) {
    const char *m = mode == THEME_LIGHT ? "light" : "dark";
    home_ui *s = fresh(mode, false);
    home_render(s, p, SPARKLES_PIXELS); snprintf(name, sizeof name, "%s-1-idle", m); save(dir, name, p);
    listen(s, 250);
    home_render(s, p, SPARKLES_PIXELS); snprintf(name, sizeof name, "%s-2-listening-low", m); save(dir, name, p);
    if (mode == THEME_LIGHT) {
      listen(s, 950);
      home_render(s, p, SPARKLES_PIXELS); save(dir, "light-3-listening-loud", p);
      s = fresh(mode, true);
      s->helper.state = HV_RUNNING; strcpy(s->helper.id, "0123456789abcdef0123456789abcdef");
      strcpy(s->helper.transcript, "Find the best route to the airport");
      helper_note(&s->helper, "Checking traffic"); ask_steps_push(&s->helper.steps, "Searching the web");
      ask_steps_push(&s->helper.steps, "Opening a map"); ask_steps_push(&s->helper.steps, "Checking traffic");
      tick(s, 1.3f);
      home_render(s, p, SPARKLES_PIXELS); save(dir, "light-4-working", p);
      s = fresh(mode, true);
      tick(s, 1);
      home_render(s, p, SPARKLES_PIXELS); save(dir, "light-5-reply", p);
      s = fresh(mode, false);
      s->bots.data.b[0].available = false; s->bots.data.b[0].reason = BR_EXHAUSTED; s->bots.data.b[0].reset_s = 7200;
      home_bots_sync(s, now); tick(s, 1);
      home_render(s, p, SPARKLES_PIXELS); save(dir, "light-6-blocked", p);
    }
    s = fresh(mode, true);
    s->helper.pref[0].think = 3; strcpy(s->helper.pref[0].model, "deep-model --provider acme");
    ask_sheet_open(&s->helper.ask);
    home_render(s, p, SPARKLES_PIXELS); snprintf(name, sizeof name, "%s-7-sheet", m); save(dir, name, p);
    if (mode == THEME_LIGHT) {
      s->helper.ask.sheet = ASK_S_THINK;
      home_render(s, p, SPARKLES_PIXELS); save(dir, "light-8-sheet-thinking", p);
      s->helper.ask.sheet = ASK_S_ROOT; s->helper.models.valid = false; ask_sync(&s->helper, "helper");
      strcpy(s->helper.sess[0].think_note, "Unknown reasoning level 'ultra'");
      home_render(s, p, SPARKLES_PIXELS); save(dir, "light-9-sheet-no-models", p);
    }
  }
  return 0;
}
