/* The real helper_voice.c against a scripted Hermes gateway (tests/host/voice_settings_test.py builds it with the
 * stand-in ESP headers in tests/host/esp_stubs). Rule under test: whatever Hermes does with a Thinking / Model
 * command, the spoken message is delivered exactly once and the reply on screen is the reply to the message; Stop before
 * the message is handed over sends nothing; an older message's late answer is never on the screen, not even for a moment
 * (gateway_traces.h: replayed recordings of a real Hermes). */
#include <stdarg.h>
#include <stdio.h>
#include <string.h>
#define CONFIG_WAVESHARE_AI_GATEWAY_PORT 8443
#include "helper_voice.c"
#include "gateway_traces.h"

enum { OK, SILENT, PROMPT, NO_END, ERROR_FRAME, DROP, REFUSED, LATE, LATE_NO_TURN, SECOND_SILENT, LATE_NOTICE, SCENARIOS };
static const char *const names[] = {"ok", "never answers", "asks for a confirmation", "turn.end lost", "error frame",
  "connection dropped", "refused", "late answer after the reconnect", "late answer without a turn", "second command never answered", "question expired after the reconnect"};

/* ---- time, tasks, storage ---- */
static int64_t now_us;
static int lock_word, lock_depth;
int64_t esp_timer_get_time(void) { return now_us; }
void vTaskDelay(unsigned ticks) { now_us += (int64_t)ticks * 1000; }
void xSemaphoreTake(SemaphoreHandle_t s, unsigned ticks) { (void)s; (void)ticks; assert(!lock_depth); lock_depth++; }
void xSemaphoreGive(SemaphoreHandle_t s) { (void)s; assert(lock_depth == 1); lock_depth--; }
void stub_log(const char *tag, const char *fmt, ...) { char b[512]; va_list a; (void)tag; va_start(a, fmt); vsnprintf(b, sizeof b, fmt, a); va_end(a); }
static uint64_t counter_store;
esp_err_t nvs_open(const char *ns, int mode, nvs_handle_t *h) { (void)ns; (void)mode; *h = 1; return ESP_OK; }
esp_err_t nvs_get_u64(nvs_handle_t h, const char *k, uint64_t *v) { (void)h; (void)k; *v = counter_store; return ESP_OK; }
esp_err_t nvs_set_u64(nvs_handle_t h, const char *k, uint64_t v) { (void)h; (void)k; counter_store = v; return ESP_OK; }
esp_err_t nvs_commit(nvs_handle_t h) { (void)h; return ESP_OK; }
void nvs_close(nvs_handle_t h) { (void)h; }

/* ---- the rest of the board ---- */
bool power_sleeping(void) { return false; }
static pair_pin_ctx pin;
pair_pin_ctx *pair_tls_ctx(pair_tls_slot slot) { (void)slot; return &pin; }
esp_err_t pair_tls_attach_voice(void *c) { (void)c; return ESP_OK; }
bool home_pair_load(pair_record *r, unsigned char token[32]) {
  memset(r, 0, sizeof *r); snprintf(r->base, sizeof r->base, "https://bridge.example.com:8443"); memset(token, 7, 32); return true;
}
esp_codec_dev_handle_t bsp_audio_codec_microphone_init(void) { return NULL; }
esp_codec_dev_handle_t bsp_audio_codec_speaker_init(void) { return NULL; }
int esp_codec_dev_open(esp_codec_dev_handle_t d, esp_codec_dev_sample_info_t *f) { (void)d; (void)f; return 1; }
int esp_codec_dev_close(esp_codec_dev_handle_t d) { (void)d; return 0; }
int esp_codec_dev_read(esp_codec_dev_handle_t d, void *p, int n) { (void)d; (void)p; (void)n; return 1; }
int esp_codec_dev_write(esp_codec_dev_handle_t d, void *p, int n) { (void)d; (void)p; (void)n; return 1; }
int esp_codec_dev_set_in_gain(esp_codec_dev_handle_t d, float g) { (void)d; (void)g; return 0; }
int esp_codec_dev_set_out_vol(esp_codec_dev_handle_t d, int v) { (void)d; (void)v; return 0; }

/* ---- the gateway ---- */
struct stub_link { bool ws, open; };
static home_ui ui;
static int scenario, links_alive, connects, commands, messages, session_news, reading;
static size_t pcm_bytes;
static int64_t stop_at;   /* the user presses Stop then */
static int stop_on_connect, fail_on_connect, fail_from, stop_on_frame, frames, cancels;   /* ... or during that connection / PCM frame */
static void press_stop(void) { assert(helper_stop_visible(&ui.helper)); helper_stop(&ui.helper); }
/* What Hermes does with the message itself: its own turn at once, or an older message's turn is still running there. */
enum { NOW, OLD_ENDS, OLD_LAST, QUEUED, STEERED, OLD_ONLY_STOPPED, OURS_FAILS, TURNS, TRACE };
static const char *const turns[] = {"own turn", "older turn ends first", "older turn ends after ours", "an older waiting message runs first", "handed to the running turn", "stopped with the older turn", "older turn ends, ours fails"};
static int turn_mode;
#define OLD_ID "0123456789abcdef00000000000000aa"
static const trace_case *trace;
static int wrong_shown;   /* text that is not the answer to this message was on the screen */
static void look(void) {
  static const char *const never[] = {"Old", "New session", "Reasoning effort", "Model switched", "Interrupting", "Queued for", "Steered into", "Stopped."};
  const char *r = ui.helper.reply, *q = strstr(r, "question ");
  for (unsigned i = 0; i < sizeof never / sizeof *never; i++) if (strstr(r, never[i])) wrong_shown++;
  if (q && turn_mode == TRACE && q[9] && atoi(q + 9) != trace->ours) wrong_shown++;
}
static bool closed_by_peer, saw_global;
static char order[256], rid_seen[40];
static struct { int64_t at; char text[256]; } queue[32];
static int queued;
static void say(int ms, const char *fmt, ...) {
  va_list a; va_start(a, fmt); assert(queued < 32);
  queue[queued].at = now_us + ms * 1000LL; vsnprintf(queue[queued].text, sizeof queue[0].text, fmt, a); queued++; va_end(a);
}
esp_transport_handle_t esp_transport_ssl_init(void) { links_alive++; return calloc(1, sizeof(struct stub_link)); }
esp_transport_handle_t esp_transport_ws_init(esp_transport_handle_t p) { (void)p; links_alive++; esp_transport_handle_t t = calloc(1, sizeof *t); t->ws = true; return t; }
void esp_transport_ssl_crt_bundle_attach(esp_transport_handle_t t, esp_err_t (*a)(void *)) { (void)t; (void)a; }
void esp_transport_ssl_skip_common_name_check(esp_transport_handle_t t) { (void)t; }
void esp_transport_ws_set_path(esp_transport_handle_t t, const char *p) { (void)t; assert(p[0]); }
esp_err_t esp_transport_ws_set_subprotocol(esp_transport_handle_t t, const char *p) { (void)t; (void)p; return ESP_OK; }
esp_err_t esp_transport_ws_set_headers(esp_transport_handle_t t, const char *h) { (void)t; assert(strlen(h) > 40); return ESP_OK; }  /* the bearer: still there for the second connection */
int esp_transport_ws_get_upgrade_request_status(esp_transport_handle_t t) { (void)t; return 101; }
int esp_transport_connect(esp_transport_handle_t t, const char *h, int port, int ms) {
  (void)ms; assert(t && t->ws && !strcmp(h, "bridge.example.com") && port == 8443);
  /* what Hermes still had to say reaches the new connection, except the frames of a dead one */
  if (scenario != LATE && scenario != LATE_NO_TURN && scenario != LATE_NOTICE) queued = 0;
  t->open = true; closed_by_peer = false; connects++; now_us += 300000;
  if (connects == stop_on_connect) press_stop();
  if (connects == fail_on_connect || (fail_from && connects >= fail_from)) return -1;
  return 0;
}
int esp_transport_close(esp_transport_handle_t t) { t->open = false; return 0; }
int esp_transport_destroy(esp_transport_handle_t t) { links_alive--; free(t); return 0; }
static void command(const char *text) {
  char id[24] = ""; const char *p = strstr(text, "\"ask-"); int c = ++commands;
  assert(p); snprintf(id, sizeof id, "%.*s", (int)strcspn(p + 1, "\""), p + 1);
  if (strstr(text, "global")) saw_global = true;
  strcat(order, strstr(text, "/model") ? "M" : "T");
  const char *yes = strstr(text, "/model") ? "Model switched to deep" : "Reasoning effort set to high";
  if (scenario == SECOND_SILENT && c == 2) return;
  switch (scenario) {
    case SILENT: return;
    case PROMPT: say(200, "{\"type\":\"turn.start\",\"turn\":\"s1:%s\"}", id); say(400, "{\"type\":\"prompt\",\"id\":\"q1\",\"text\":\"Costly model. Switch?\"}"); return;
    case LATE_NOTICE: say(400, "{\"type\":\"prompt\",\"id\":\"q1\",\"text\":\"Costly model. Switch?\"}"); say(1100, "{\"type\":\"notice\",\"text\":\"That question has expired\"}"); return;
    case NO_END: say(200, "{\"type\":\"turn.start\",\"turn\":\"s1:%s\"}", id); say(400, "{\"type\":\"reply\",\"turn\":\"s1:%s\",\"text\":\"%s\"}", id, yes); return;
    case ERROR_FRAME: say(200, "{\"type\":\"error\",\"code\":\"busy\"}"); return;
    case DROP: closed_by_peer = true; return;
    case REFUSED: yes = "Unknown reasoning effort"; break;
    case LATE:   /* the answer comes 0.6 s after the board gave up: after the new handshake, while the message runs */
      say(11300, "{\"type\":\"turn.start\",\"turn\":\"s1:%s\"}", id); say(11400, "{\"type\":\"reply\",\"turn\":\"s1:%s\",\"text\":\"%s\"}", id, yes);
      say(11500, "{\"type\":\"turn.end\",\"turn\":\"s1:%s\",\"outcome\":\"success\"}", id); return;
    case LATE_NO_TURN: say(10700, "{\"type\":\"reply\",\"text\":\"%s\"}", yes); say(10750, "{\"type\":\"turn.end\",\"turn\":\"\",\"outcome\":\"success\"}"); return;
    default: break;
  }
  say(200, "{\"type\":\"turn.start\",\"turn\":\"s1:%s\"}", id); say(500, "{\"type\":\"reply\",\"turn\":\"s1:%s\",\"text\":\"%s\"}", id, yes);
  say(600, "{\"type\":\"turn.end\",\"turn\":\"s1:%s\",\"outcome\":\"success\"}", id);
}
int esp_transport_ws_send_raw(esp_transport_handle_t t, int op, const char *b, int n, int ms) {
  (void)ms; assert(t && t->open && !lock_depth);
  if (closed_by_peer) return -1;
  if (op & WS_TRANSPORT_OPCODES_BINARY) { pcm_bytes += (size_t)n - 4; if (++frames == stop_on_frame) press_stop(); return n; }
  char m[1025]; assert(n < 1025); memcpy(m, b, (size_t)n); m[n] = 0;
  if (strstr(m, "\"hello\"")) say(50, "{\"type\":\"challenge\",\"nonce\":\"0123456789abcdef0123456789abcdef\",\"enrolled\":true}");
  else if (strstr(m, "\"auth\"")) say(50, "{\"type\":\"welcome\",\"paired\":true}");
  else if (strstr(m, "session.new")) { session_news++; strcat(order, "N"); say(100, "{\"type\":\"turn.end\",\"turn\":\"s1:new\",\"outcome\":\"success\"}"); say(150, "{\"type\":\"reply\",\"text\":\"New session started\"}"); }
  else if (strstr(m, "\"cancel\"") && turn_mode == TRACE) cancels++;   /* its effect is in the recording */
  else if (strstr(m, "\"cancel\"")) { cancels++; queued = 0; say(100, "{\"type\":\"turn.end\",\"turn\":\"0123456789abcdef0123456789abcdef:%s\",\"outcome\":\"cancelled\"}", turn_mode == OLD_ONLY_STOPPED ? OLD_ID : rid_seen); }
  else if (strstr(m, "\"text\"")) command(m);
  else if (strstr(m, "audio.start")) { strcat(order, "A"); const char *p = strstr(m, "\"id\":\""); snprintf(rid_seen, sizeof rid_seen, "%.32s", p + 6); }
  else if (strstr(m, "audio.end")) {
    messages++;
    if (turn_mode == TRACE) {
      if (trace->stop_ms) stop_at = now_us + trace->stop_ms * 1000LL;
      for (int i = 0; i < trace->n; i++) {
        const trace_frame *f = &trace->f[i];
        char id[72] = "", text[160]; size_t o = 0;
        if (f->turn == trace->ours) snprintf(id, sizeof id, "0123456789abcdef0123456789abcdef:%s", rid_seen);
        else if (f->turn < 0) snprintf(id, sizeof id, "0123456789abcdef0123456789abcdef:cancel");
        else if (f->turn) snprintf(id, sizeof id, "0123456789abcdef0123456789abcdef:0123456789abcdef%016x", f->turn);
        for (const char *p = f->text; *p; p++) { if (*p == '"') text[o++] = '\\'; text[o++] = *p; }
        text[o] = 0;
        say(f->ms, "{\"type\":\"%s\"%s%s%s%s%s%s,\"text\":\"%s\"}", f->kind, id[0] ? ",\"turn\":\"" : "", id, id[0] ? "\"" : "",
            f->outcome[0] ? ",\"outcome\":\"" : "", f->outcome, f->outcome[0] ? "\"" : "", text);
      }
      return n;
    }
    /* The board came back on a new connection: the older turn's replies carry no turn any more, its end still does. */
    const char *old = "0123456789abcdef0123456789abcdef:" OLD_ID;
    if (turn_mode == OLD_ENDS || turn_mode == OLD_LAST || turn_mode == QUEUED || turn_mode == OURS_FAILS) {
      say(100, "{\"type\":\"reply.delta\",\"text\":\"Old ans\"}");
      say(200, "{\"type\":\"reply\",\"text\":\"Old answer\"}");
      say(turn_mode == OLD_LAST ? 1550 : 300, "{\"type\":\"turn.end\",\"turn\":\"%s\",\"outcome\":\"success\"}", old);
    }
    if (turn_mode == QUEUED) {   /* one more given-up message was waiting before ours: a whole turn of its own */
      say(400, "{\"type\":\"turn.start\",\"turn\":\"%.63sbb\"}", old);
      say(500, "{\"type\":\"transcript\",\"text\":\"tell me a joke\"}");
      say(600, "{\"type\":\"reply\",\"turn\":\"%.63sbb\",\"text\":\"Older answer\"}", old);
      say(700, "{\"type\":\"turn.end\",\"turn\":\"%.63sbb\",\"outcome\":\"success\"}", old);
    }
    if (turn_mode == STEERED) {
      say(500, "{\"type\":\"transcript\",\"text\":\"what is the weather\"}");
      say(510, "{\"type\":\"reply\",\"text\":\"Steered into current run\"}");
      say(4000, "{\"type\":\"reply\",\"text\":\"Old answer\"}");
      say(9000, "{\"type\":\"reply\",\"text\":\"Both answered\"}");
      say(9100, "{\"type\":\"turn.end\",\"turn\":\"%s\",\"outcome\":\"success\"}", old);
    }
    if (turn_mode == STEERED || turn_mode == OLD_ONLY_STOPPED) return n;
    if (turn_mode == OURS_FAILS) {
      say(900, "{\"type\":\"turn.start\",\"turn\":\"0123456789abcdef0123456789abcdef:%s\"}", rid_seen);
      say(1000, "{\"type\":\"transcript\",\"text\":\"what is the weather\"}");
      say(1600, "{\"type\":\"turn.end\",\"turn\":\"0123456789abcdef0123456789abcdef:%s\",\"outcome\":\"error\"}", rid_seen);
      return n;
    }
    say(900, "{\"type\":\"turn.start\",\"turn\":\"0123456789abcdef0123456789abcdef:%s\"}", rid_seen);
    say(1000, "{\"type\":\"transcript\",\"text\":\"what is the weather\"}");
    say(1500, "{\"type\":\"reply\",\"turn\":\"0123456789abcdef0123456789abcdef:%s\",\"text\":\"Sunny\"}", rid_seen);
    say(1600, "{\"type\":\"turn.end\",\"turn\":\"0123456789abcdef0123456789abcdef:%s\",\"outcome\":\"success\"}", rid_seen);
  }
  return n;
}
int esp_transport_read(esp_transport_handle_t t, char *buf, int len, int ms) {
  assert(t && t->open && !lock_depth);
  look();
  if (stop_at && now_us >= stop_at) { stop_at = 0; press_stop(); }
  if (closed_by_peer) return -1;
  int k = -1;
  for (int i = 0; i < queued; i++) if (k < 0 || queue[i].at < queue[k].at) k = i;
  if (k < 0 || queue[k].at > now_us + ms * 1000LL) { now_us += ms * 1000LL; return 0; }
  if (queue[k].at > now_us) now_us = queue[k].at;
  reading = (int)strlen(queue[k].text); assert(reading <= len); memcpy(buf, queue[k].text, (size_t)reading);
  memmove(&queue[k], &queue[k + 1], (size_t)(--queued - k) * sizeof *queue);   /* frames of one moment keep their order */
  return reading;
}
ws_transport_opcodes_t esp_transport_ws_get_read_opcode(esp_transport_handle_t t) { (void)t; return WS_TRANSPORT_OPCODES_TEXT; }
int esp_transport_ws_get_read_payload_len(esp_transport_handle_t t) { (void)t; return reading; }

/* ---- one spoken message ---- */
static unsigned char pcm[VOICE_RATE * 2 * 2];
static double speak(bool cont) {
  queued = connects = commands = messages = session_news = frames = cancels = 0; pcm_bytes = 0; order[0] = 0;
  ui.helper.cont = cont; ui.helper.state = HV_TRANSCRIBING; ui.helper.want_stop = ui.helper.want_record = false;
  memset(ui.helper.reply, 0, sizeof ui.helper.reply);
  wrong_shown = 0;
  int64_t t0 = now_us;
  send_command_gateway(VOICE_RATE * 2, "test");
  look();
  assert(!lock_depth && !links_alive && !ui.helper.net_busy && !saw_global);
  return (double)(now_us - t0) / 1e6;
}
int main(void) {
  state = &ui; lock = &lock_word; audio = pcm; now_us = 60000000;
  int bad = 0;
  for (scenario = 0; scenario < SCENARIOS; scenario++) for (int cont = 0; cont < 2; cont++) {
    memset(&ui, 0, sizeof ui);
    ui.helper.pref[0].think = 2;                                   /* Thinking and a model chosen on the sheet */
    snprintf(ui.helper.pref[0].model, sizeof ui.helper.pref[0].model, "deep --provider acme");
    double s = speak(cont);
    bool ok = messages == 1 && !wrong_shown && pcm_bytes == sizeof pcm && ui.helper.state == HV_DONE && !strcmp(ui.helper.reply, "Sunny") &&
              !strcmp(ui.helper.transcript, "what is the weather") && s < 25;
    if (!ok) bad++;
    printf("%s %-34s %s: delivered=%d connections=%d order=%s state=%d reply=\"%s\" note=\"%s\" %.1f s\n", ok ? "ok  " : "LOST",
           names[scenario], cont ? "same chat" : "new chat ", messages, connects, order, (int)ui.helper.state, ui.helper.reply, ui.helper.note, s);
    /* The settings were tried: what follows in this chat is not held up again (a command never sent gets one try). */
    double a = speak(true), b = speak(true);
    if (messages != 1 || a > 13 || b > 13 || (a > 4 && b > 4)) { bad++; printf("LOST ... later messages: %.1f s, %.1f s\n", a, b); }
  }
  /* Stop while Hermes keeps the board waiting on a setting: at once, and nothing is sent. */
  scenario = SILENT; memset(&ui, 0, sizeof ui); ui.helper.pref[0].think = 2; stop_at = now_us + 3000000;
  double s = speak(true);
  if (messages || connects != 1 || ui.helper.state != HV_INTERRUPTED || s > 4) { bad++; printf("LOST "); }
  printf("stop during the settings: sent=%d state=%d %.1f s\n", messages, (int)ui.helper.state, s);
  /* Stop pressed while the board reconnects (also when that fails), or during the upload: nothing is sent either. */
  for (int k = 0; k < 4; k++) {
    memset(&ui, 0, sizeof ui); scenario = k < 3 ? SILENT : OK; ui.helper.pref[0].think = 2;
    stop_on_connect = k < 2 ? 2 : 0; fail_on_connect = k == 1 ? 2 : 0; stop_on_frame = k >= 2 ? 3 : 0;
    s = speak(true); stop_on_connect = fail_on_connect = stop_on_frame = 0;
    if (messages || cancels || ui.helper.state != HV_INTERRUPTED || ui.helper.want_stop) { bad++; printf("LOST "); }
    printf("stop %s: sent=%d state=%d note=\"%s\" %.1f s\n", k == 0 ? "during the reconnect" : k == 1 ? "during a failing reconnect" : k == 2 ? "during the upload after a reconnect" : "during the upload",
           messages, (int)ui.helper.state, ui.helper.note, s);
  }
  /* The reconnect fails once: one more try delivers the message. It keeps failing: the screen says so. */
  for (int k = 0; k < 2; k++) {
    memset(&ui, 0, sizeof ui); scenario = SILENT; ui.helper.pref[0].think = 2;
    if (k) fail_from = 2; else fail_on_connect = 2;
    s = speak(true); fail_from = fail_on_connect = 0;
    bool ok = connects == 3 && (k ? !messages && ui.helper.state == HV_ERROR && !strcmp(ui.helper.note, "Hermes unreachable")
                                  : messages == 1 && ui.helper.state == HV_DONE && !strcmp(ui.helper.reply, "Sunny"));
    if (!ok) { bad++; printf("LOST "); }
    printf("reconnect fails %s: sent=%d state=%d note=\"%s\" %.1f s\n", k ? "every time" : "once", messages, (int)ui.helper.state, ui.helper.note, s);
  }
  /* An older message's turn is still running in Hermes, with and without settings and a reconnect before ours. */
  for (turn_mode = NOW; turn_mode < TURNS; turn_mode++) for (int k = 0; k < 3; k++) {
    memset(&ui, 0, sizeof ui); scenario = k == 2 ? SILENT : OK; if (k) ui.helper.pref[0].think = 2;
    if (turn_mode == OLD_ONLY_STOPPED) stop_at = now_us + (k == 2 ? 15000000 : 5000000);
    s = speak(true); stop_at = 0;
    const char *want = turn_mode == STEERED ? "Both answered" : "Sunny";
    bool ok = messages == 1 && !wrong_shown;
    if (turn_mode == OLD_ONLY_STOPPED) ok &= ui.helper.state == HV_INTERRUPTED && cancels == 1 && s < 17;
    else if (turn_mode == OURS_FAILS) ok &= ui.helper.state == HV_ERROR && !ui.helper.reply[0] && !strcmp(ui.helper.note, "Hermes could not finish") && s < 14;
    else ok &= ui.helper.state == HV_DONE && !strcmp(ui.helper.reply, want) && !strcmp(ui.helper.transcript, "what is the weather") && s < (turn_mode == STEERED ? 25 : 14);
    if (!ok) { bad++; printf("LOST "); }
    printf("%s, %s: sent=%d state=%d reply=\"%s\" %.1f s\n", turns[turn_mode], k == 0 ? "no settings" : k == 1 ? "settings" : "settings and a reconnect", messages, (int)ui.helper.state, ui.helper.reply, s);
  }
  /* The recordings of a real gateway, with and without a setting that made the board reconnect first. */
  turn_mode = TRACE;
  for (unsigned i = 0; i < sizeof traces / sizeof *traces; i++) for (int k = 0; k < 2; k++) {
    trace = &traces[i]; memset(&ui, 0, sizeof ui); scenario = k ? SILENT : OK; if (k) ui.helper.pref[0].think = 2;
    s = speak(true); stop_at = 0;
    char said[24]; snprintf(said, sizeof said, "question %d", trace->ours);
    double end = trace->f[trace->n - 1].ms / 1000.0;
    bool ok = messages == 1 && !wrong_shown;
    if (trace->stop_ms) ok &= ui.helper.state == HV_INTERRUPTED && cancels == 1;
    else ok &= ui.helper.state == HV_DONE && strstr(ui.helper.reply, trace->want) && !strcmp(ui.helper.transcript, said) && s < end + (k ? 16 : 5);
    if (!ok) { bad++; printf("LOST "); }
    printf("recorded (%s%s): state=%d wrong=%d transcript=\"%s\" reply=\"%s\" %.1f s\n", trace->name, k ? ", after a reconnect" : "", (int)ui.helper.state,
           wrong_shown, ui.helper.transcript, ui.helper.reply, s);
  }
  return bad != 0;
}
