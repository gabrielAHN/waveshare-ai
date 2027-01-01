#pragma once
#include "plugins.h"
#include "account.h"
#include "direct_input.h"
#include "home_credentials.h"
#include "live_state.h"
#include "helper_ui.h"
#include "pair_ui.h"
#include "bots_view.h"
#include "bots_shown.h"
#include "phone_qr.h"
#include "settings_ui.h"
#include "tile_plugins.h"
#include "sensors_view.h"
#include "sparkle_source.h"
#include "battery_estimate.h"
#include "power_button.h"
#include "theme.h"
#include "ui_easing.h"
/* Home tiles (swipe order, what each needs) are the plugin table in tile_plugins.h. */
/* Pages that exist in this build. A page of a disabled plugin is never entered (USB WLV1, gestures and
 * restored state fall back to Home). */
static inline bool home_page_enabled(int page){
 switch(page){
  case HOME:case SETTINGS:return true;
  case SPARKLES:return WAVESHARE_AI_PLUGIN_SPARKLES;
  case HELPER:return WAVESHARE_AI_PLUGIN_AI;
  case SENSORS:return WAVESHARE_AI_PLUGIN_HOME_ASSISTANT;
  default:return false;
 }
}
/* Settings levels in this build (settings_ui.h): Device (Wi-Fi, Display, Battery, and Sound: the AI completion click, with
 * Ask built); Sparkles (what drives them, with its tile built); Ask (one page per bot of the bridge's list: show on Ask, Thinking,
 * Model; until that list has come, the Bots page waits for it); Accounts (each provider built has its own sign-in page, Contract
 * D: Hermes, Home Assistant; a sub-menu only when both are built). */
static inline bool home_settings_tab_enabled(int tab){
 switch(tab){
  case SETTINGS_MENU:case SETTINGS_DEVICE:return true;
  case SETTINGS_WIFI:return true;
  case SETTINGS_DISPLAY:return true;
  case SETTINGS_SOUND:return WAVESHARE_AI_PLUGIN_AI;
  case SETTINGS_BATTERY:return true;
  case SETTINGS_SPARKLES:return WAVESHARE_AI_PLUGIN_SPARKLES;
  case SETTINGS_ASK:case SETTINGS_BOTS:case SETTINGS_BOT0:case SETTINGS_BOT1:case SETTINGS_BOT2:return WAVESHARE_AI_PLUGIN_AI;
  case SETTINGS_HERMES:return WAVESHARE_AI_PROVIDER_HERMES;
  case SETTINGS_HOME_ASSISTANT:return WAVESHARE_AI_PROVIDER_HOME_ASSISTANT;
  case SETTINGS_ACCOUNTS:return WAVESHARE_AI_PROVIDER_HERMES&&WAVESHARE_AI_PROVIDER_HOME_ASSISTANT;
  default:return false;
 }
}
/* Settings is a short top menu with a sub-menu per service (settings_ui.h, settings_menu.h), with no text entry: Wi-Fi
 * arrives with the flash (.env -> tools/flash.sh -> USB), the bridge is found by mDNS (or handed over USB, tools/pair_usb.py),
 * and each provider's sign-in is a phone QR. Every control is a LARGE full-width target (>= SET_BTN_MIN_H tall).
 *
 * Safe-area rule (tests/host/settings_ui_test.c checks every pixel, text box and target of every state):
 * nothing is drawn closer than SET_EDGE px to a panel edge, closer than SET_EDGE px to the rounded
 * corner arc (radius SET_PANEL_R; ~40 px measured on the Waveshare 1.8" V2 dimension photo, 56 used
 * as margin), or inside the bottom SET_HOME_BAND px (the panel's rounded bottom; the lowest rows of the
 * Home pull zone, HOME_PULL_ZONE_Y below). */
typedef enum {HOME_NONE,HOME_SAVE,HOME_FORGET} home_action;
/* Motion (SPEC2 Contract M, home_sample below): the last touch samples (release speeds) and what the
 * touch poller logs: HOME_PULL start when a touch becomes the swipe back to Home (wait_ms = after how long),
 * HOME_GESTURE when it is let go (kind home or cancel, offset = the finger's way up, drag_ms, anim_ms), HOME_PULL end
 * when its circle is done (ms), HOME_SLIDE when a carousel settle ends. */
#define HOME_TRACK 16
typedef struct {int64_t t[HOME_TRACK];short x[HOME_TRACK],y[HOME_TRACK],v[HOME_TRACK];unsigned char n,head;} home_track;
typedef struct {bool gesture,home,slide,pull,done,done_home;int offset,speed_milli,from,to,ms,wait_ms,drag_ms,anim_ms,done_ms;} home_motion_note;
enum {HOME_MOTION_NONE,HOME_MOTION_DRAG,HOME_MOTION_BACK,HOME_MOTION_OUT,HOME_MOTION_OPEN};
/* A Settings screen as the slide draws it (home_settings_slide_*): its level, its open picker (bot_pick) and its open sign-in
 * flow (SET_FLOW_*: the QR, the sign-out question). */
enum {SET_FLOW_NONE,SET_FLOW_QR,SET_FLOW_SIGNOUT};
enum {SET_SLIDE_NONE,SET_SLIDE_DRAG,SET_SLIDE_GO};
typedef struct {signed char tab;unsigned char pick,flow;} settings_shown;
/* The centered circular Home-reveal aperture; w == h and n == 2 for every active frame. */
#define HOME_BLOB_HAS_ALPHA 1
typedef struct {float cx,cy,w,h,n,alpha;} home_blob;
typedef struct {
 direct_input input;
 live_state live;int64_t live_now_us;
 home_page page;
 int tile,drag_offset,start_x,start_y,last_x,last_y,max_move;
 int64_t start_us,home_slide_us;
 int home_slide_from;
 bool down,edge,consumed;
 /* The swipe back to Home (home_pull_watch): pull_wait = this touch started in the lowest quarter of pull_page and can still
  * become it, whatever the page does with it meanwhile; edge = it has (pull_us: since when), and is not the page's any more. blob = the circle
  * now, blob_f = how much of the finger's way it shows; blob_from = the circle at the release, blob_ax/ay = where the
  * finger went down, blob_f0/vf = blob_f and its speed (px/ms) at the release. */
 bool pull_wait;home_page pull_page;
 int64_t pull_us;
 home_blob blob,blob_from;short blob_ax,blob_ay;float blob_f,blob_f0,blob_vf;
 /* Motion. page_y: where the page layer is while a tile opens (448 = still below, 0 = in place; Home
  * shows above it), moved by slide_kind (the swipe back to Home: the circle above; a tile opening:
  * page_y) from slide_y0 at slide_us over slide_len ms (slide_vt = start speed x
  * length, px); slide_page = the page in that layer; motion_id = new per page motion (the renderer's
  * snapshot key).
  * Carousel settle: from home_slide_from px at home_slide_us over home_slide_len ms, home_slide_vt
  * likewise; drag_base = where a caught settle was (raw px), caught = this touch caught it (never a tap). */
 int page_y,slide_y0,drag_base,home_slide_tile;
 /* The shown Home tile's icon, a share of its size: < 0 while a finger rests on it, > 0 for a moment after a swipe
  * lands on it, 0 at rest (home_pop_tick). press = 0..1 how far it is pressed; land_us = when the strip arrived. */
 float tile_pop,press;int64_t land_us;
 float slide_len,slide_vt,home_slide_len,home_slide_vt;
 int64_t slide_us;
 unsigned char slide_kind;
 bool caught;
 home_page slide_page;
 unsigned motion_id;
 home_track track;
 home_motion_note note;
 home_credentials credentials;  /* from NVS / USB only; the SSID is shown, the password never */
 home_action action;           /* HOME_SAVE after a USB WSP1 frame, HOME_FORGET from WPC1 (tools/pair_usb.py) */
 bool busy,saved,connected;
 /* iPhone Personal Hotspot fallback (wifi_choice.h): its name only, never its password. */
 bool hotspot_saved,on_hotspot;char hotspot_ssid[33];
 bool auto_scan,auto_qr;       /* once per Settings visit: search for the bridge / open the phone QR */
 settings_page settings_tab;   /* the open level: SETTINGS_MENU = the top menu (settings_menu.h); reset to it whenever Settings is not on screen */
 bool settings_gesture_cancel;
 settings_target finger_on;    /* what the finger came down on (SA_NONE: nothing; SA_TITLE: the title strip); a tap does that, or nothing */
 /* The Settings slide (home_settings_slide_*): set_kind DRAG = the page follows the finger, GO = it slides to rest. set_x = where the
  * open level's picture is (0 = in place); the other picture (set_other) is beside it, left when set_x > 0, right when < 0. It
  * belongs to set_tab: a level changed by anything else ends it. GO: from set_x0 at set_us over set_len ms (set_vt = start speed x
  * length). set_id = new per slide (the renderer's key), set_front = which snapshot frame holds the open level. */
 unsigned char set_kind,set_front;short set_x,set_x0;settings_page set_tab;settings_shown set_other;
 settings_shown set_touch;   /* the Settings screen the finger came down on: a swipe goes back from that one only */
 float set_len,set_vt;int64_t set_us;unsigned set_id;
 unsigned char bot_pick;       /* a bot's page: which picker is open (ask_controls.h ASK_PICK_*), 0 = the page itself; reset by every other screen */
 bool sound_off,sound_save;    /* completion click preference only; playback is owned elsewhere */
 /* What drives the Sparkles (Settings > Sound, sparkle_source.h): session_off = Off; else session_src
  * (SPARKLE_SRC_HERMES / SPARKLE_SRC_HA). Zero-init = Hermes sessions (the product default).
  * session_save asks the low-priority Wi-Fi/NVS worker to persist; any change also clears the live
  * roster/level immediately. */
 bool session_off,session_save;unsigned char session_src;
 /* Sparkles swipe style (sparkles.h SP_STYLES): a quick horizontal flick on the Sparkles page picks
  * the next (left) / previous (right) style, wrapping, until you leave the page: every entry starts on
  * SP_STYLE_OPEN, Deep (home_sparkle_entry); never saved. sparkle_open = the page was Sparkles
  * at the last check (an entry is its change to true). */
 bool sparkle_open;
 /* Colour theme (Settings > Display, theme.h): theme_mode 0 = light, 1 = dark; accent 0..4 (0 = Orange).
  * Zero-init = light + Orange. theme_save asks the NVS worker to persist (key "theme"). */
 uint8_t theme_mode,accent;
 bool theme_save;
 char status[48],ip[16];
 helper_view helper;
 pair_view pair;
 /* Ask-page bots (bridge /v1/bots, WBT1): per-bot availability from the official quota, written by
  * the live worker while the Ask page is visible. No quota is ever drawn; it only disables a bot's
  * mic. bots_busy = a /v1/bots TLS request is in flight (the voice upload waits for it). */
 bots_view bots;
 bool bots_busy;
 /* Settings > Bots (bots_shown.h): the bots hidden from the Ask page, by id. bots_save asks the NVS worker to persist. */
 bots_hidden bots_off;
 bool bots_save;
 /* Phone sign-in per provider (device grant via the bridge, phone_qr.h), mirrored by the live worker:
  * phone = the Hermes provider (Ask), phone_ha = the Home Assistant provider (Sensor). */
 phone_view phone;
#if WAVESHARE_AI_PROVIDER_HOME_ASSISTANT
 phone_view phone_ha;
#endif
 bool signin_shared;  /* a status with PHONE_FLAG_SHARED (8) arrived this boot (RAM only): home_signin_shared */
 /* Sensor page (sensors_view.h): WHS1 from the bridge's /v1/home, polled only while it is open (and, with the Sparkles source
  * Home Assistant, while Home or the Sparkles page shows: home_sparkle_wants_sensors). */
 sensors_view sensors;
 /* Settings > Battery (battery_estimate.h): written every ~15 s by the battery poll task (direct_main.c). */
 battery_view battery;
 /* Power-off countdown overlay (power_button.h / power_ui.h), set by the power task (power_main.c). */
 power_view power;
} home_ui;
/* Tile status from the plugin table (tile_plugins.h). User rules 2026-09-30 / 2026-10-02: every tile
 * that talks to Hermes shows LOADING (animated: "Joining Wi-Fi", "Checking sign-in", "Connecting to
 * Hermes") while the board is still finding out, never "disabled" then; OFF only on a real answer:
 *   no Wi-Fi saved/up -> "No Wi-Fi"        (tap: Settings > Wi-Fi)
 *   no host linked      -> "Set up bridge"   (tap: its provider's Settings tab, which pairs the host)
 *   host says signed out-> "Sign in"         (tap: its provider's sign-in QR)  TILE_HERMES_REQUIRED only
 *   live feed gone     -> "Hermes unavailable" (30 s after the first failed poll)  TILE_HERMES_OPTIONAL only
 *   (with the Home Assistant source the Sparkles tile says the same about Home Assistant instead: "Sign in",
 *    "Not set up", "Checking sign-in", "Loading sensors", "Sensors unavailable")
 *   provider not on the bridge -> "Not set up" (its sign-in status answered 404; tap: its Settings tab)
 * `blocks` = a tap opens the fix instead of the page: only TILE_HERMES_REQUIRED tiles block. A
 * TILE_HERMES_OPTIONAL tile (Sparkles) keeps its colours and always opens; its line just says what
 * the Hermes part (or the Home Assistant part) is doing. With the Sparkles off it has none at all. */
typedef enum {TILE_ON,TILE_LOADING,TILE_OFF} tile_state;
typedef struct {tile_state state;bool blocks;const char*label;} tile_status;
/* ---- Providers (plugins.h): each one built owns a phone sign-in view and a Settings tab ---- */
static inline bool home_provider_tab(int tab){return tab==SETTINGS_HERMES||tab==SETTINGS_HOME_ASSISTANT;}
/* A provider tab's sign-in view, or NULL (not a provider tab, or that provider is not built). */
static inline phone_view*home_tab_phone(home_ui*s,int tab){
 if(tab==SETTINGS_HERMES)return WAVESHARE_AI_PROVIDER_HERMES?&s->phone:NULL;
#if WAVESHARE_AI_PROVIDER_HOME_ASSISTANT
 if(tab==SETTINGS_HOME_ASSISTANT)return &s->phone_ha;
#endif
 return NULL;
}
static inline const phone_view*home_tab_phone_c(const home_ui*s,int tab){return home_tab_phone((home_ui*)s,tab);}
/* The provider has a tile that needs its sign-in (Hermes: Ask; Home Assistant: Sensor). A Sparkles-only
 * Hermes build needs none (the live feed is board-token only). */
static inline bool home_provider_signin(int tab){
 return tab==SETTINGS_HERMES?(WAVESHARE_AI_PROVIDER_HERMES&&WAVESHARE_AI_PLUGIN_AI):(tab==SETTINGS_HOME_ASSISTANT&&WAVESHARE_AI_PLUGIN_HOME_ASSISTANT);
}
/* Its sign-in label (account.h): the tab title. */
static inline const char*home_provider_label(int tab){return tab==SETTINGS_HOME_ASSISTANT?WAVESHARE_AI_HOME_ASSISTANT_ACCOUNT_NAME:WAVESHARE_AI_HERMES_ACCOUNT_NAME;}
static inline int home_provider_other(int tab){return tab==SETTINGS_HERMES?SETTINGS_HOME_ASSISTANT:SETTINGS_HERMES;}
/* Shared sign-in (SPEC3 Contract S): both providers are built with a sign-in (Ask and Sensor) and a status
 * with flag 8 has arrived (kept in RAM for the boot; until then the tabs stay separate, no guessing).
 * Settings then has ONE account tab, the Hermes one, for both: the Home Assistant tab is unreachable. */
static inline bool home_signin_shared(const home_ui*s){
#if WAVESHARE_AI_PROVIDER_HOME_ASSISTANT
 if(!home_provider_signin(SETTINGS_HERMES)||!home_provider_signin(SETTINGS_HOME_ASSISTANT))return false;
 return s->signin_shared||phone_shared(&s->phone)||phone_shared(&s->phone_ha);
#else
 (void)s;return false;
#endif
}
/* The Settings tab that holds a provider's sign-in: its own tab, or the shared one. */
static inline int home_signin_tab(const home_ui*s,int tab){return tab==SETTINGS_HOME_ASSISTANT&&home_signin_shared(s)?SETTINGS_HERMES:tab;}
/* Shared: no Home Assistant tab, so nothing of its sign-in is open either (a QR or sign-out question that
 * was open when flag 8 arrived closes, a requested code is dropped: a second device flow on the shared
 * gateway would put the other provider back to pending); the shared tab offers its own. */
static inline void home_signin_fold(home_ui*s){
 if(!home_signin_shared(s))return;
 phone_view*v=home_tab_phone(s,SETTINGS_HOME_ASSISTANT);
 if(v)v->showing=v->confirm_signout=v->want_start=false;
 if(s->settings_tab==SETTINGS_HOME_ASSISTANT)s->settings_tab=SETTINGS_HERMES;
}
/* The Settings tab of a Home tile's provider, or -1 (the Settings tile). */
static inline int home_tile_tab(int tile){
 if(tile<0||tile>=HOME_TILES)return -1;
 switch(home_tiles[tile].provider){
  case TILE_PROVIDER_HERMES:return SETTINGS_HERMES;
  case TILE_PROVIDER_HOME_ASSISTANT:return SETTINGS_HOME_ASSISTANT;
  default:return -1;
 }
}
/* Open a provider's sign-in QR (a fresh code). One QR or sign-out question is open at a time. */
static inline void home_phone_start(home_ui*s,int tab){
 for(int k=SETTINGS_HERMES;k<=SETTINGS_HOME_ASSISTANT;k++){phone_view*o=home_tab_phone(s,k);if(o&&k!=tab)o->showing=o->confirm_signout=false;}
 phone_view*v=home_tab_phone(s,tab);
 if(v)phone_request_start(v);
}
/* Close every provider's QR and sign-out question (leaving Settings, losing Wi-Fi). */
static inline void home_phone_close(home_ui*s){
 for(int k=SETTINGS_HERMES;k<=SETTINGS_HOME_ASSISTANT;k++){phone_view*v=home_tab_phone(s,k);if(v)v->showing=v->confirm_signout=false;}
}
/* Sensor readings need the Home Assistant sign-in: "off" on an explicit answer (signed out, refused,
 * or not set up on the bridge); unknown status never disables anything (the bridge answers 409). */
static inline bool home_ha_absent(const home_ui*s){const phone_view*v=home_tab_phone_c(s,SETTINGS_HOME_ASSISTANT);return v&&v->absent;}
static inline bool home_ha_off(const home_ui*s){
 const phone_view*v=home_tab_phone_c(s,SETTINGS_HOME_ASSISTANT);
 return !v||v->absent||(v->st.valid&&!phone_signed_in(v));
}
/* Which pages poll a provider's sign-in status (phone_poll_due: 60 s while visible, 3 s while its QR
 * shows): Hermes on Home, Ask and Settings; Home Assistant on Home, Sensor and its own Settings tab (the
 * shared tab when the sign-in is shared: both are polled while it shows). */
static inline bool home_phone_visible(const home_ui*s,int tab){
 if(!home_tab_phone_c(s,tab))return false;
 if(s->page==HOME)return true;
 if(tab==SETTINGS_HERMES)return s->page==HELPER||s->page==SETTINGS;
 return s->page==SENSORS||((s->page==SETTINGS)&&(int)s->settings_tab==home_signin_tab(s,SETTINGS_HOME_ASSISTANT));
}
/* What drives the Sparkles now. Home Assistant only counts when its plugin is built. */
static inline sparkle_mode home_sparkle_mode(const home_ui*s){return sparkle_mode_make(s->session_off,s->session_src,WAVESHARE_AI_PLUGIN_HOME_ASSISTANT);}
static inline tile_status home_tile_status(const home_ui*s,int tile){
 tile_status r={TILE_ON,false,""};
 if(tile<0||tile>=HOME_TILES)return r;
 const tile_plugin*t=&home_tiles[tile];
 if(t->need==TILE_STANDALONE)return r;
 sparkle_mode sm=home_sparkle_mode(s);
 if(t->need==TILE_HERMES_OPTIONAL&&sm==SPARKLE_OFF)return r;   /* Sparkles without a source */
 bool ha_src=t->need==TILE_HERMES_OPTIONAL&&sm==SPARKLE_HA;
 r.blocks=t->need==TILE_HERMES_REQUIRED;
 if(!s->connected){
  if(s->saved||s->hotspot_saved){r.state=TILE_LOADING;r.label="Joining Wi-Fi";}
  else{r.state=TILE_OFF;r.label="No Wi-Fi";}
  return r;
 }
 if(s->pair.state<PAIR_ENROLLED_UNPAIRED){r.state=TILE_OFF;r.label="Set up bridge";return r;}
 /* The bridge does not have this tile's provider (404 from its sign-in status). */
 const phone_view*v=home_tab_phone_c(s,ha_src?SETTINGS_HOME_ASSISTANT:home_tile_tab(tile));
 if(v&&v->absent){r.state=TILE_OFF;r.label="Not set up";return r;}
 if(ha_src){
  /* The readings, not the Hermes feed: signed in, then fresh (45 s) readings. Never blocks. A stale reading
   * with no failed poll yet is a poll on its way (loading); a failed or refused one is unavailable. */
  if(!v||!v->st.valid){r.state=TILE_LOADING;r.label="Checking sign-in";return r;}
  if(!phone_signed_in(v)){r.state=TILE_OFF;r.label="Sign in";return r;}
  if(sensors_fresh(&s->sensors,s->live_now_us?s->live_now_us:s->input.stamp_us)){r.state=TILE_ON;return r;}
  bool waiting=!s->sensors.attempts||(!s->sensors.fails&&s->sensors.http!=409&&(!s->sensors.data.valid||s->sensors.data.state==SS_OK));
  if(waiting){r.state=TILE_LOADING;r.label="Loading sensors";}
  else{r.state=TILE_OFF;r.label="Sensors unavailable";}
  return r;
 }
 if(t->need==TILE_HERMES_OPTIONAL){
  /* The live feed only needs the board's own link to the host (no phone sign-in). */
  if(s->pair.live_ok){r.state=TILE_ON;r.blocks=false;return r;}
  if(s->pair.live_down){r.state=TILE_OFF;r.label="Hermes unavailable";}
  else{r.state=TILE_LOADING;r.label="Connecting to Hermes";}
  return r;
 }
 if(!v)v=&s->phone;
 if(!v->st.valid){r.state=TILE_LOADING;r.label="Checking sign-in";return r;}
 /* Ask: the Hermes gate (required and not signed in; grandfathered boards pass). Sensor: its own
  * provider signed in. */
 bool off=t->gate==TILE_GATE_HOME_ASSISTANT?!phone_signed_in(v):phone_gate(v);
 if(off){r.state=TILE_OFF;r.label="Sign in";}
 else{r.state=TILE_ON;r.blocks=false;}
 return r;
}
static inline tile_state home_tile_state(const home_ui*s,int tile){return home_tile_status(s,tile).state;}
/* Closed: a tap opens the fix (Wi-Fi / the phone sign-in), not the page. Only Hermes-required tiles close. */
static inline bool home_tile_disabled(const home_ui*s,int tile){tile_status t=home_tile_status(s,tile);return t.blocks&&t.state!=TILE_ON;}
static inline const char*home_tile_off_label(const home_ui*s,int tile){return home_tile_status(s,tile).label;}
static inline bool home_tiles_loading(const home_ui*s){
 for(int t=0;t<HOME_TILES;t++)if(home_tile_state(s,t)==TILE_LOADING)return true;
 return false;
}
/* Bots: one page per bot of the bridge's list (SETTINGS_BOT0 + its place in it). Before the list has come there is the one Bots page,
 * which only says it is waiting; the pages never exist together. */
static inline int home_bots_rows(const home_ui*s){return bots_listed(&s->bots)?s->bots.data.count:0;}
static inline bool home_bot_tab(int tab){return tab>=SETTINGS_BOT0&&tab<=SETTINGS_BOT2;}
/* The bridge's models for bot i of the list (NULL = none set up, or the list has not come): what the model picker offers. */
static inline const ask_bot_models*home_bot_models(const home_ui*s,int i){return ask_models_for(&s->helper.models,bots_id(&s->bots,i));}
/* The levels there are now: Bots (the wait) or each bot's page, and the Ask sub-menu with 2 or more bots; the provider pages (each
 * titled with its sign-in label; ONE, the Hermes page, when they share a sign-in) and the Accounts sub-menu (two of them) only
 * when there is Wi-Fi to reach them. */
static inline bool home_settings_tab_reachable(const home_ui*s,int tab){
 if(!home_settings_tab_enabled(tab))return false;
 if(home_bot_tab(tab))return tab-SETTINGS_BOT0<home_bots_rows(s);
 if(tab==SETTINGS_BOTS)return !home_bots_rows(s);
 if(tab==SETTINGS_ASK)return home_bots_rows(s)>=2;
 if(tab==SETTINGS_ACCOUNTS)return home_settings_tab_reachable(s,SETTINGS_HERMES)&&home_settings_tab_reachable(s,SETTINGS_HOME_ASSISTANT);
 return (!home_provider_tab(tab)||s->connected)&&home_signin_tab(s,tab)==tab;
}
/* The level a level's Back goes up to: a page's menu (a group that holds just one page has no sub-menu: that page's is the top
 * menu), a sub-menu's the top menu. */
static inline int home_settings_parent(const home_ui*s,int tab){
 if(tab<=SETTINGS_BATTERY)return SETTINGS_DEVICE;
 if(tab==SETTINGS_BOTS||home_bot_tab(tab))return home_settings_tab_reachable(s,SETTINGS_ASK)?SETTINGS_ASK:SETTINGS_MENU;
 if(home_provider_tab(tab))return home_settings_tab_reachable(s,SETTINGS_ACCOUNTS)?SETTINGS_ACCOUNTS:SETTINGS_MENU;
 return SETTINGS_MENU;
}
/* Nothing saved at all (no home Wi-Fi, no iPhone hotspot): Wi-Fi has to come with the next flash. */
static inline bool home_wifi_unconfigured(const home_ui*s){return !s->saved&&!s->hotspot_saved;}
/* The Ask page uses bot availability, so it polls while it is open. Settings > Bots and a bot's page need only the list: one answer
 * per visit (refresh, home_settings_arrive), again after a failure. */
static inline bool home_bots_surface(const home_ui*s){
 return s->page==HELPER||(s->page==SETTINGS&&(s->settings_tab==SETTINGS_BOTS||home_bot_tab(s->settings_tab))&&(!bots_listed(&s->bots)||s->bots.fails||s->bots.refresh));
}
/* The model list (one answer holds every bot's) is asked for while a screen that shows it is open: the Ask page does not, but a bot's
 * page (and its Model picker) does, for the bot whose page it is, whichever bot Ask has selected. */
static inline bool home_models_surface(const home_ui*s){return s->page==HELPER||(s->page==SETTINGS&&home_bot_tab(s->settings_tab));}
/* Never compete with the mic: no poll while recording or while a voice command talks to the bridge. */
static inline bool home_bots_paused(const home_ui*s){return s->helper.state==HV_LISTENING||s->helper.net_busy||s->helper.holding;}
/* Refresh the selected bot's mic gate from the latest frame (called under the owner mutex). */
/* Signed in with the phone QR: opening Ask (the mic tile) shows every bot enabled at once. Only
 * explicit per-bot evidence blocks it: a reported reason (No quota, provider sign-in, plugin), a
 * FRESH frame saying the route is down, repeated poll failures, or no Wi-Fi. A merely old frame or
 * no frame yet never disables the mic (the bridge still enforces quota with 409 on submit). */
/* User rule 2026-09-30: while the board is still finding out (joining Wi-Fi, first answer on its way,
 * a dropped poll), show loading instead of "disabled". Only BOTS_GIVE_UP_FAILS polls in a row with no
 * answer (~30 s) turn into "Hermes unavailable". */
#define BOTS_SIGNED_FAILS 2
static inline bots_reason home_bots_signed(const home_ui*s,int64_t now){
 if(!s->connected)return s->saved||s->hotspot_saved?BR_LOADING:BR_UPSTREAM;
 if(s->bots.fails>=BOTS_GIVE_UP_FAILS)return BR_UPSTREAM;
 if(s->bots.fails>=BOTS_SIGNED_FAILS)return BR_LOADING;
 const bots_view*v=&s->bots;int i=s->helper.bot;
 if(!v->data.valid||!v->data.count)return BR_LOADING;   /* first answer on its way */
 if(i<0||i>=v->data.count)return BR_UPSTREAM;
 const bots_entry*e=&v->data.b[i];
 if(e->reason==BR_PHONE)return BR_NONE; /* frame predates the sign-in; a refresh is requested */
 if(e->reason!=BR_NONE)return (bots_reason)e->reason;
 if(!e->available&&now-v->data.received_us<=BOTS_EVIDENCE_US)return BR_UPSTREAM;
 return BR_NONE;
}
/* The Settings page under the finger gave way to another one by itself: what the finger was doing there ends (the pull Home goes on). */
static inline void home_touch_void(home_ui*s){if(s->down&&!s->edge)s->consumed=true;}
/* A bot's Settings page in a new list: it goes with its bot (SETTINGS_ASK: the bot is not on that list, so its group; with fewer
 * than 2 bots left home_settings_tick takes that on to the top menu). Other levels stay. */
static inline int home_bot_tab_in(const bots_data*d,const bots_data*was,int tab){
 const int i=tab-SETTINGS_BOT0;
 if(!home_bot_tab(tab)||i>=was->count)return tab;
 for(int k=0;k<d->count;k++)if(!strcmp(d->b[k].id,was->b[i].id))return SETTINGS_BOT0+k;
 return SETTINGS_ASK;
}
/* A good answer to /v1/bots. When the list itself is another one, what is kept for each bot goes with it (helper_take_bots), and
 * so does its Settings page. Between commands only: a message that is being spoken or answered stays with the list it began
 * with (false), and the bridge is asked again. */
static inline bool home_bots_take(home_ui*s,const bots_data*d){
 bool same=s->bots.data.valid&&s->bots.data.count==d->count;
 for(int i=0;same&&i<d->count;i++)same=!strcmp(s->bots.data.b[i].id,d->b[i].id);
 if(!same&&!helper_can_switch(&s->helper)){s->bots.refresh=true;return false;}
 const int tab=home_bot_tab_in(d,&s->bots.data,s->settings_tab);
 if(s->finger_on.action==SA_OPEN)s->finger_on.page=(signed char)home_bot_tab_in(d,&s->bots.data,s->finger_on.page);   /* a gone bot's row: now none */
 s->bots.data=*d;
 if(same)return true;
 if(helper_take_bots(&s->helper,d))s->helper.pref_save=true;
 if(home_bot_tab(s->settings_tab)&&!home_bot_tab(tab))home_touch_void(s);
 s->settings_tab=(settings_page)tab;
 return true;
}
static inline void home_bots_sync(home_ui*s,int64_t now){
 s->helper.nbots=bots_count(&s->bots);
 s->helper.shown=(unsigned char)bots_shown_mask(&s->bots_off,&s->bots);
 helper_leave_hidden(&s->helper);
 bots_reason r;
 if(phone_signed_in(&s->phone)){
  r=home_bots_signed(s,now);
  if(s->bots.data.valid&&s->helper.bot<s->bots.data.count&&s->bots.data.b[s->helper.bot].reason==BR_PHONE)s->bots.refresh=true;
 }else if(!s->connected&&(s->saved||s->hotspot_saved))r=BR_LOADING;     /* joining Wi-Fi */
 else if(s->connected&&!s->phone.st.valid&&s->pair.state>=PAIR_ENROLLED_UNPAIRED)r=BR_LOADING;  /* sign-in status on its way */
 else r=phone_gate(&s->phone)?BR_PHONE:bots_block(&s->bots,s->helper.bot,now);
 s->helper.block=(unsigned char)r;
}
/* Apply a provider's phone status (worker, under the state lock). Becoming signed in to Hermes asks for
 * a fresh /v1/bots poll so per-bot reasons from the gated frame are replaced. A shared sign-in (flag 8)
 * that signs in or out asks the other provider's view to poll again, so one QR approval / one sign-out
 * shows on both providers; flag 8 is remembered for the boot and folds the two account tabs into one at
 * once (no frame of a hidden tab). Returns phone_apply's "new QR" flag. */
static inline bool home_provider_apply(home_ui*s,int tab,const phone_status*st,bool polled){
 phone_view*v=home_tab_phone(s,tab);
 if(!v)return false;
 bool was=phone_signed_in(v),shared=phone_shared(v)||(st->valid&&(st->flags&PHONE_FLAG_SHARED));
 bool qr=phone_apply(v,st,polled);
 bool now=phone_signed_in(v);
 if(tab==SETTINGS_HERMES&&!was&&now)s->bots.refresh=true;
 if(was!=now&&shared){phone_view*o=home_tab_phone(s,home_provider_other(tab));if(o)o->refresh=true;}
 if(st->valid&&(st->flags&PHONE_FLAG_SHARED))s->signin_shared=true;
 home_signin_fold(s);
 return qr;
}
/* The Hermes provider's status (Ask). */
static inline bool home_phone_apply(home_ui*s,const phone_status*st,bool polled){return home_provider_apply(s,SETTINGS_HERMES,st,polled);}
/* Choose it. Returns whether it changed. Any change drops the live snapshot at once, so a roster or
 * reading of the other source never shows (the live worker re-checks under the lock) and the live worker
 * then polls only what the new source needs: Hermes the live feed, Home Assistant the sensors, Off nothing. */
static inline bool home_set_sparkle(home_ui*s,sparkle_mode m){
 if(home_sparkle_mode(s)==m)return false;
 s->session_off=m==SPARKLE_OFF;s->session_src=m==SPARKLE_HA?SPARKLE_SRC_HA:SPARKLE_SRC_HERMES;s->session_save=true;
 memset(&s->live,0,sizeof s->live);
 return true;
}
/* The Home Assistant source's live view (sparkle_source.h), rebuilt from the readings by whoever draws (the
 * owner, each frame: a reading then holds its 45 s between two polls). Never keeps a Hermes roster. */
static inline void home_sparkle_view(home_ui*s,int64_t now_us){
 if(home_sparkle_mode(s)!=SPARKLE_HA)return;
 memset(&s->live,0,sizeof s->live);
 if(!home_ha_off(s))sparkle_from_sensors(&s->live,&s->sensors,now_us);
}
/* The sensors are read for the Sparkles while they show: Home (the tile exists) or the Sparkles page. */
static inline bool home_sparkle_wants_sensors(const home_ui*s){
 return WAVESHARE_AI_PLUGIN_SPARKLES&&WAVESHARE_AI_PLUGIN_HOME_ASSISTANT&&home_sparkle_mode(s)==SPARKLE_HA&&
  ((s->page==HOME&&home_tile_index(SPARKLES)>=0)||s->page==SPARKLES);
}
/* ---- Settings: screen model shared by the renderer, the touch handler and the tests ---- */
static inline bool home_settings_page(const home_ui*s){return s->page==SETTINGS;}
static inline settings_screen home_settings_screen(const home_ui*s){
 if(home_settings_menu(s->settings_tab))return SS_MENU;
 if(home_bot_tab(s->settings_tab))return s->bot_pick?SS_PICK:SS_BOT;
 if(s->settings_tab==SETTINGS_DISPLAY||s->settings_tab==SETTINGS_SOUND||s->settings_tab==SETTINGS_BATTERY||s->settings_tab==SETTINGS_BOTS||s->settings_tab==SETTINGS_SPARKLES)return SS_STATUS;
 if(s->settings_tab==SETTINGS_WIFI){if(!s->connected)return s->saved?SS_JOINING:SS_NO_WIFI;return SS_STATUS;}
 if(!s->connected)return SS_STATUS;
 /* Pairing with the bridge shows on whichever provider tab is open while the board is not paired. */
 if(s->pair.step==PV_ENROLLING)return SS_CODE;
 if(s->pair.state<PAIR_ENROLLED_UNPAIRED)return SS_FIND;
 const phone_view*v=home_tab_phone_c(s,s->settings_tab);
 if(!v)return SS_STATUS;
 if(phone_signed_in(v))return v->confirm_signout?SS_SIGNOUT:SS_STATUS;
 return v->showing?SS_QR:SS_STATUS;
}
static inline const char*settings_screen_name(settings_screen m){
 static const char*n[]={"no_wifi","joining","find","code","qr","status","signout","menu","bot","pick"};return m<=SS_PICK?n[m]:"?";
}
/* Still finding out (a spinner, no buttons that could be wrong yet): Wi-Fi joining a saved network,
 * or a provider tab before the host has said whether this board is signed in there. */
static inline bool home_settings_loading(const home_ui*s){
 if(!s->connected)return s->settings_tab==SETTINGS_WIFI&&(s->saved||s->hotspot_saved);
 const phone_view*v=home_tab_phone_c(s,s->settings_tab);
 return v&&home_provider_signin(s->settings_tab)&&s->pair.state>=PAIR_ENROLLED_UNPAIRED&&!v->st.valid&&!v->showing&&!v->absent;
}
/* Up to three large targets per screen, in reading order (WPC1 5/6 press the first/second). */
static inline const char*settings_action_name(int a){
 static const char*n[]={"none","scan","pick0","pick1","cancel","retry","back","signin","signout_ask","signout_yes","signout_no","sound","?","theme","accent","menu","open","bot0","bot1","bot2","think","model","up","cell0","cell1","cell2","cell3","cell4","cell5","title"};
 return a>=0&&a<=SA_TITLE?n[a]:"?";
}
static inline void settings_add(settings_buttons*b,int y,int h,int action,const char*label,const char*caption,bool primary){
 if(b->count>=SETTINGS_MAX_BUTTONS)return;
 settings_target*t=&b->t[b->count++];memset(t,0,sizeof *t);
 t->x=SET_X;t->y=y;t->w=SET_W;t->h=h;t->action=action;t->primary=primary;t->caption=caption;
 size_t n=strlen(label);if(n>SET_LABEL_LEN-1)n=SET_LABEL_LEN-1;memcpy(t->label,label,n);t->label[n]=0;
}
/* Main Settings rows (fixed positions so the screen never jumps). */
#define SET_ROW1_Y 68
#define SET_ROW2_Y 168
#define SET_STATUS_Y 216
#include "settings_menu.h"
/* The pair-list picks sit above the Back button (SET_SLOT_B). */
#define SET_PICK_A_Y 132
#define SET_PICK_B_Y 220
/* Back: every page screen has one, last, at SET_BACK_Y (the QR, the code and the sign-out question have their own
 * Back / Cancel / Keep signed in in the same slot). Beside Sign out it is half width. */
static inline void home_settings_add_back(settings_buttons*b){
 bool half=false;
 for(int k=0;k<b->count;k++)if(b->t[k].action==SA_SIGNOUT_ASK)half=true;
 settings_add(b,SET_BACK_Y,SET_BTN_H,SA_MENU,"Back",NULL,false);
 if(b->count&&b->t[b->count-1].action==SA_MENU&&half)b->t[b->count-1].w=SET_BACK_NARROW_W;
}
/* The targets of the page, not counting its Back. */
static inline int home_settings_content_count(const settings_buttons*b){
 int n=0;for(int k=0;k<b->count;k++)if(b->t[k].action!=SA_MENU)n++;return n;
}
/* A menu's rows: every one on screen (a menu has at most SET_MENU_MAX). */
static inline void home_settings_menu_buttons(const home_ui*s,settings_buttons*b){
 settings_list l;home_menu_items(s,&l);
 for(int i=0;i<l.n;i++){
  const settings_item*it=&l.it[i];
  settings_add(b,home_menu_row_y(i),SET_MENU_ROW_H,SA_OPEN,it->name,NULL,false);
  settings_target*t=&b->t[b->count-1];
  t->x=SET_MENU_X;t->w=SET_MENU_W;t->page=it->page;t->icon=it->icon;
  snprintf(t->value,sizeof t->value,"%s",it->value);
 }
}
/* A bot's page (Settings > its row): title = its name, a small note under it, then three rows: Show on Ask (a switch), Thinking and Model
 * (each opens a picker). The red lines of a choice Hermes refused go under the rows, so Back sits as low as the bottom band allows, and
 * the picker's Back in the same place: the thumb finds it again. With no models for the bot the Model row is a small line of text. */
#define SET_TEXT_COLS 32     /* small glyphs that fit the text width of a page (home_render.h SET_TEXT_W, 288 px) */
#define SET_BOT_NOTE_Y 64
#define SET_BOT_Y 89
#define SET_BOT_PITCH 76      /* 72 px rows, 4 px apart: the third ends at 313, one small red line fits before Back */
#define SET_BOT_RED_Y 321
#define SET_BOT_BACK_Y 348    /* the lowest a 72 px Back can sit above the Home band */
#define SET_BOT_BACK_X 32     /* narrower than the other pages' Back: the rounded bottom corners start to cut at this height */
#define SET_BOT_BACK_W (SET_W-2*(SET_BOT_BACK_X-SET_X))
#define SET_BOT_NOTE "Applies from your next message"
static inline int home_bot_of(const home_ui*s){return s->settings_tab-SETTINGS_BOT0;}
/* What Hermes refused of bot i's choices, as one line of at most 32 characters (the width of the page): its own words when they
 * fit, else short ones. "" = nothing refused. */
static inline const char*home_bot_refused(const home_ui*s,int i,char*o,size_t n){
 const ask_sess*ss=&s->helper.sess[i];
 bool t=ss->think_note[0],m=ss->model_note[0];
 const char*own=t&&!m?ss->think_note:(m&&!t?ss->model_note:"");
 if(t&&m)snprintf(o,n,"Thinking and Model not accepted");
 else if(t||m)snprintf(o,n,"%s",strlen(own)<=SET_TEXT_COLS?own:(t?"Thinking not accepted":"Model not accepted"));
 else o[0]=0;
 return o;
}
static inline int home_bot_row_y(int k){return SET_BOT_Y+k*SET_BOT_PITCH;}
/* The last bot that shows cannot be switched off: Ask never runs out of bots. Its row is a card without a switch and is no target. */
static inline bool home_bot_locked(const home_ui*s,int i){return bots_shown_last(&s->bots_off,&s->bots,i);}
static inline void home_bot_show_row(const home_ui*s,int i,settings_target*t){
 bool on=bots_shown_mask(&s->bots_off,&s->bots)>>i&1u,locked=home_bot_locked(s,i);
 memset(t,0,sizeof *t);
 t->x=SET_X;t->w=SET_W;t->h=SET_BTN_H;t->y=home_bot_row_y(0);
 t->action=SA_BOT0+i;t->toggle=!locked;t->on=on;
 t->caption=locked?"The only bot on Ask":(on?"On the Ask page":"Not on the Ask page");
 snprintf(t->label,sizeof t->label,"Show on Ask");
}
/* Choose cell c of the open picker for the bot whose page it is; back to the bot's page. True = it did something (the choice is
 * saved when it changed, and sent from the next message either way). */
static inline bool home_bot_pick(home_ui*s,int c){
 int i=home_bot_of(s);
 if(!home_bot_tab(s->settings_tab)||!s->bot_pick||i<0||i>=home_bots_rows(s))return false;
 const ask_bot_models*m=home_bot_models(s,i);
 if(c<0||c>=ask_cells(s->bot_pick,m?m->n:0))return false;
 bool changed=ask_pick(s->bot_pick,c,&s->helper.pref[i],&s->helper.sess[i],m);
 if(changed)s->helper.pref_save=true;
 s->bot_pick=ASK_PICK_NONE;
 return true;
}
/* The Sparkles page's choices, in order: Hermes sessions, Home Assistant (with its plugin built), Off. */
static inline int home_sparkle_cells(void){return WAVESHARE_AI_PLUGIN_HOME_ASSISTANT?3:2;}
static inline sparkle_mode home_sparkle_cell_mode(int c){return c==0?SPARKLE_HERMES:(c==home_sparkle_cells()-1?SPARKLE_OFF:SPARKLE_HA);}
/* ---- The Settings slide (the rest is with the motion below): a level change shown as the pages sliding ----
 * Only with the renderer's two snapshot frames (home_settings_slides, direct_main.c): without them the level just changes.
 * The level always changes first (a tap, a release); the slide only shows it, and ends when the level changes by anything else. */
static bool home_slide_frames;
static unsigned home_slide_ids;   /* each slide's pictures have their own key, whichever home_ui it is */
static inline void home_settings_slides(bool on){home_slide_frames=on;}
static inline void home_settings_slide_end(home_ui*s){s->set_kind=SET_SLIDE_NONE;s->set_x=0;}
/* The open screen as the slide draws it. */
static inline settings_shown home_settings_view_now(const home_ui*s){
 const phone_view*v=home_tab_phone_c(s,s->settings_tab);
 settings_shown w={(signed char)s->settings_tab,s->bot_pick,(unsigned char)(v&&v->confirm_signout?SET_FLOW_SIGNOUT:(v&&v->showing?SET_FLOW_QR:SET_FLOW_NONE))};
 return w;
}
/* The level just changed (from `was`): the new one slides in from x0 (368 = from the right, -368 = from the left), ease-out. */
static inline void home_settings_slide_begin(home_ui*s,settings_shown was,int x0){
 home_settings_slide_end(s);
 if(!home_slide_frames||!home_settings_page(s))return;
 s->set_kind=SET_SLIDE_GO;s->set_tab=s->settings_tab;s->set_other=was;s->set_id=++home_slide_ids;s->set_front=0;
 s->set_x=s->set_x0=(short)x0;s->set_us=s->input.stamp_us;s->set_len=SETTINGS_SLIDE_MS;s->set_vt=-3.f*(float)x0;
}
static inline settings_buttons home_settings_buttons(const home_ui*s,int64_t now){
 settings_buttons b;memset(&b,0,sizeof b);
 if(home_settings_menu(s->settings_tab)){home_settings_menu_buttons(s,&b);return b;}
 /* Wi-Fi and Battery are status only: the networks come with the flash (.env -> tools/flash.sh -> USB); each has its Back. */
 if(s->settings_tab==SETTINGS_WIFI||s->settings_tab==SETTINGS_BATTERY){home_settings_add_back(&b);return b;}
 switch(home_settings_screen(s)){
  case SS_FIND:
   if(s->pair.step==PV_SCANNING){home_settings_add_back(&b);break;}
   if(s->pair.step==PV_LIST&&s->pair.list.count){
    for(int i=0;i<2&&i<s->pair.list.count;i++)settings_add(&b,i?SET_PICK_B_Y:SET_PICK_A_Y,SET_BTN_H,SA_PICK0+i,s->pair.list.items[i].name,"Use this bridge",i==0);
   }else settings_add(&b,SET_SLOT_A,SET_BTN_H,SA_SCAN,"Search again",NULL,true);
   home_settings_add_back(&b);
   break;
  case SS_CODE:settings_add(&b,SET_SLOT_B,SET_BTN_H,SA_CANCEL,"Cancel",NULL,false);break;
  case SS_QR:{
   const phone_view*v=home_tab_phone_c(s,s->settings_tab);
   if(!v)break;
   phone_state d=phone_display(v,now);
   bool waiting=(d==PH_PENDING&&v->qr_ok)||(d==PH_NONE&&!v->note[0]);
   if(d==PH_PENDING&&v->qr_ok){
    /* QR on screen: a compact (still >= 72x140) Back beside the user code, under the symbol. */
    settings_add(&b,PHONE_QR_ROW_Y,SET_BTN_H,SA_BACK,"Back",NULL,false);
    b.t[0].x=SET_X+SET_W-SET_QR_BACK_W;b.t[0].w=SET_QR_BACK_W;
    break;
   }
   if(!waiting)settings_add(&b,SET_SLOT_A,SET_BTN_H,SA_RETRY,"Try again",NULL,true);
   settings_add(&b,SET_SLOT_B,SET_BTN_H,SA_BACK,"Back",NULL,false);
   break;}
  case SS_STATUS:{
   /* Row 1 = the provider's sign-in. No target until the bridge has said whether this board is signed
    * in (avoids a stray "Sign in" for the first second after boot); the page then shows a status line. */
   if(s->settings_tab==SETTINGS_DISPLAY){
    /* Colour theme (theme.h): Theme toggles Light / Dark, Accent steps to the next colour (wrapping).
     * Both work without Wi-Fi; the swatch in the switch slot shows the choice, "Tap to change" says it can. */
    settings_add(&b,SET_ROW1_Y,SET_ROW_H,SA_THEME,theme_mode_name(s->theme_mode),SET_THEME_CAPTION,false);
    b.t[b.count-1].swatch=SET_SWATCH_THEME;b.t[b.count-1].on=s->theme_mode==THEME_DARK;
    settings_add(&b,SET_ROW2_Y,SET_ROW_H,SA_ACCENT,theme_accent_name(s->accent),SET_ACCENT_CAPTION,false);
    b.t[b.count-1].swatch=SET_SWATCH_ACCENT;
   }else if(s->settings_tab==SETTINGS_SOUND){
    settings_add(&b,SET_ROW1_Y,SET_ROW_H,SA_SOUND,s->sound_off?"Off":"On","Completion sound",false);
    b.t[b.count-1].toggle=true;b.t[b.count-1].on=!s->sound_off;
   }else if(s->settings_tab==SETTINGS_SPARKLES){
    /* What drives them, as the picker's cells with the current one marked. They follow Hermes sessions (or Home Assistant)
     * through the host: no choice without Wi-Fi. */
    if(s->connected)for(int c=0;c<home_sparkle_cells();c++){
     ask_rect r=ask_rect_cell(c);
     settings_add(&b,r.y,r.h,SA_CELL0+c,sparkle_mode_label(home_sparkle_cell_mode(c)),NULL,false);
     b.t[b.count-1].x=r.x;b.t[b.count-1].w=r.w;b.t[b.count-1].on=home_sparkle_cell_mode(c)==home_sparkle_mode(s);
    }
   }else if(home_provider_tab(s->settings_tab)){
    /* Each provider's own phone sign-in (the phone scans its QR); none when its provider is not set up
     * on the bridge, or when none of its tiles needs one. Signed in: the account card above, then a real
     * Sign out button (red, beside Back) that still asks first. */
    const phone_view*v=home_tab_phone_c(s,s->settings_tab);
    if(v&&!v->absent&&home_provider_signin(s->settings_tab)){
     bool ha=s->settings_tab==SETTINGS_HOME_ASSISTANT;
     if(phone_signed_in(v)){
      settings_add(&b,SET_BACK_Y,SET_BTN_H,SA_SIGNOUT_ASK,"Sign out",NULL,false);
      b.t[b.count-1].x=SET_X+SET_W-SET_SIGNOUT_W;b.t[b.count-1].w=SET_SIGNOUT_W;b.t[b.count-1].danger=true;
     }else if(v->st.valid)settings_add(&b,SET_ROW1_Y,SET_ROW_H,SA_SIGNIN,"Scan to sign in",ha?WAVESHARE_AI_HOME_ASSISTANT_SIGNED_OUT:WAVESHARE_AI_HERMES_SIGNED_OUT,true);
    }
   }
   home_settings_add_back(&b);
   break;}
  case SS_BOT:{
   int i=home_bot_of(s);const ask_pref*pf=&s->helper.pref[i];const ask_bot_models*m=home_bot_models(s,i);char mb[ASK_NAME+4];
   if(!home_bot_locked(s,i))home_bot_show_row(s,i,&b.t[b.count++]);
   settings_add(&b,home_bot_row_y(1),SET_BTN_H,SA_BOT_THINK,ask_think_label[pf->think<ASK_THINK_N?pf->think:0],"Thinking",false);b.t[b.count-1].chev=true;
   if(m&&m->n>0){settings_add(&b,home_bot_row_y(2),SET_BTN_H,SA_BOT_MODEL,ask_model_label(pf,m,mb,sizeof mb),"Model",false);b.t[b.count-1].chev=true;}
   settings_add(&b,SET_BOT_BACK_Y,SET_BTN_H,SA_MENU,"Back",NULL,false);b.t[b.count-1].x=SET_BOT_BACK_X;b.t[b.count-1].w=SET_BOT_BACK_W;
   break;}
  case SS_PICK:{
   int i=home_bot_of(s);const ask_pref*pf=&s->helper.pref[i];const ask_bot_models*m=home_bot_models(s,i);
   int n=ask_cells(s->bot_pick,m?m->n:0),chosen=s->bot_pick==ASK_PICK_THINK?pf->think:ask_model_choice(pf,m);
   for(int c=0;c<n&&c<ASK_CELLS_MAX;c++){
    ask_rect r=ask_rect_cell(c);
    settings_add(&b,r.y,r.h,SA_CELL0+c,s->bot_pick==ASK_PICK_THINK?ask_think_label[c]:(c?m->m[c-1].name:"Default"),NULL,false);
    b.t[b.count-1].x=r.x;b.t[b.count-1].w=r.w;b.t[b.count-1].on=c==chosen;
   }
   settings_add(&b,SET_BOT_BACK_Y,SET_BTN_H,SA_UP,"Back",NULL,false);b.t[b.count-1].x=SET_BOT_BACK_X;b.t[b.count-1].w=SET_BOT_BACK_W;
   break;}
  case SS_SIGNOUT:
   settings_add(&b,SET_SLOT_A,SET_BTN_H,SA_SIGNOUT_YES,"Yes, sign out",NULL,true);
   settings_add(&b,SET_SLOT_B,SET_BTN_H,SA_SIGNOUT_NO,"Keep signed in",NULL,false);break;
  case SS_NO_WIFI:case SS_JOINING:home_settings_add_back(&b);break;
  default:break;
 }
 return b;
}
/* Which target a point hits (index, or -1). */
static inline int home_settings_hit(const settings_buttons*b,int x,int y){
 for(int k=0;k<b->count;k++){const settings_target*t=&b->t[k];if(x>=t->x&&x<t->x+t->w&&y>=t->y&&y<t->y+t->h)return k;}
 return -1;
}
static inline int home_settings_find(const settings_buttons*b,int action){for(int k=0;k<b->count;k++)if(b->t[k].action==action)return k;return -1;}
/* A target's action. The sign-in actions (SA_SIGNIN ... SA_SIGNOUT_NO) act on the open provider tab's
 * own sign-in view, whichever provider it is. */
static inline bool home_settings_do(home_ui*s,int action){
 phone_view*v=home_tab_phone(s,s->settings_tab);
 switch(action){
  case SA_SCAN:pair_request_scan(&s->pair);return true;
  case SA_PICK0:case SA_PICK1:return pair_request_enroll(&s->pair,action-SA_PICK0);
  case SA_CANCEL:s->pair.want_cancel=true;return true;
  case SA_RETRY:case SA_SIGNIN:if(!v)return false;home_phone_start(s,s->settings_tab);return true;
  case SA_BACK:{if(!v)return false;settings_shown was=home_settings_view_now(s);v->showing=false;s->auto_qr=true;home_settings_slide_begin(s,was,-368);return true;}  /* stays closed for this visit */
  case SA_SIGNOUT_ASK:if(!v)return false;v->confirm_signout=true;return true;
  case SA_SIGNOUT_YES:if(!v)return false;v->want_forget=true;v->confirm_signout=false;
   /* shared: the bridge signs out both providers; re-poll the other one at once too */
   if(home_signin_shared(s)){phone_view*o=home_tab_phone(s,home_provider_other(s->settings_tab));if(o)o->refresh=true;}
   return true;
  case SA_SIGNOUT_NO:{if(!v)return false;settings_shown was=home_settings_view_now(s);v->confirm_signout=false;home_settings_slide_begin(s,was,-368);return true;}
  case SA_SOUND:s->sound_off=!s->sound_off;s->sound_save=true;return true;
  case SA_THEME:s->theme_mode=s->theme_mode==THEME_DARK?THEME_LIGHT:THEME_DARK;s->accent=(uint8_t)theme_accent_clamp(s->accent);s->theme_save=true;return true;
  case SA_ACCENT:s->accent=(uint8_t)((theme_accent_clamp(s->accent)+1)%THEME_ACCENTS);s->theme_mode=(uint8_t)theme_mode_clamp(s->theme_mode);s->theme_save=true;return true;
  case SA_BOT0:case SA_BOT1:case SA_BOT2:{
   int i=action-SA_BOT0;
   if(!bots_show(&s->bots_off,&s->bots,i,!(bots_shown_mask(&s->bots_off,&s->bots)>>i&1u)))return false;
   s->bots_save=true;return true;}
  case SA_BOT_THINK:if(!home_bot_tab(s->settings_tab))return false;s->bot_pick=ASK_PICK_THINK;return true;
  case SA_BOT_MODEL:{
   const ask_bot_models*m=home_bot_tab(s->settings_tab)?home_bot_models(s,home_bot_of(s)):NULL;
   if(!m||m->n<=0)return false;
   s->bot_pick=ASK_PICK_MODEL;return true;}
  case SA_UP:{settings_shown was=home_settings_view_now(s);s->bot_pick=ASK_PICK_NONE;home_settings_slide_begin(s,was,-368);return true;}   /* Back from a picker: one step up */
  case SA_CELL0:case SA_CELL1:case SA_CELL2:case SA_CELL3:case SA_CELL4:case SA_CELL5:
   if(s->settings_tab==SETTINGS_SPARKLES){   /* the choice is made at once; the page stays */
    int c=action-SA_CELL0;
    if(!s->connected||c>=home_sparkle_cells())return false;
    home_set_sparkle(s,home_sparkle_cell_mode(c));return true;
   }
   return home_bot_pick(s,action-SA_CELL0);
  case SA_MENU:{   /* Back: up to the page's menu (a QR or sign-out question closes through its own Back first) */
   settings_shown was=home_settings_view_now(s);
   s->settings_tab=(settings_page)home_settings_parent(s,s->settings_tab);
   home_settings_slide_begin(s,was,-368);return true;}
  default:return false;
 }
}
/* A page was just opened (a menu row, a Back). The bridge's bot list may have changed since Ask was open, and a bot's page
 * shows its models: both are asked again (each poll rate limits itself; the bots poll and the models poll do not share a flag). */
static inline void home_settings_arrive(home_ui*s){
 s->bot_pick=ASK_PICK_NONE;
 if(s->settings_tab==SETTINGS_BOTS||home_bot_tab(s->settings_tab))s->bots.refresh=true;
 if(home_bot_tab(s->settings_tab))s->helper.mpoll.refresh=true;
}
/* A menu row opens its sub-menu or page, which slides in from the right. A provider page only with Wi-Fi up
 * (home_settings_tab_reachable); a refused row does nothing. */
static inline bool home_settings_open(home_ui*s,int page){
 if(page<SETTINGS_WIFI||page>=SETTINGS_LEVELS||!home_settings_tab_reachable(s,page))return false;
 settings_shown was=home_settings_view_now(s);
 s->settings_tab=(settings_page)page;
 home_settings_arrive(s);
 home_settings_slide_begin(s,was,368);
 return true;
}
static inline bool home_settings_back(home_ui*s);
/* A target's action, with the page a menu row carries; the title strip is the screen's Back. */
static inline bool home_settings_do_target(home_ui*s,const settings_target*t){
 if(t->action==SA_TITLE)return home_settings_back(s);
 return t->action==SA_OPEN?home_settings_open(s,t->page):home_settings_do(s,t->action);
}
/* Press target k (0-based) of the current Settings screen: the WPC1 USB test hook (5 = first, 6 = second). */
static inline bool home_settings_press(home_ui*s,int k){
 settings_buttons b=home_settings_buttons(s,s->live_now_us?s->live_now_us:s->input.stamp_us);
 if(k<0||k>=b.count)return false;
 return home_settings_do_target(s,&b.t[k]);
}
/* A screen's Back, whatever it is called there (the QR's Back, Keep signed in, Cancel, Back up from a picker, or Back up to the
 * menu): its index in b, or -1. */
static inline int home_settings_back_at(const settings_buttons*b){
 static const int order[]={SA_BACK,SA_SIGNOUT_NO,SA_CANCEL,SA_UP,SA_MENU};
 for(unsigned o=0;o<sizeof order/sizeof order[0];o++){int k=home_settings_find(b,order[o]);if(k>=0)return k;}
 return -1;
}
/* Back, one level (WPC1 9, the title strip, a sideways swipe): the screen's Back button; a sub-menu (no room for one) goes up to
 * the top menu; the top menu has none. */
static inline bool home_settings_back(home_ui*s){
 if(s->settings_tab==SETTINGS_MENU)return false;
 if(home_settings_menu(s->settings_tab)){
  settings_shown was=home_settings_view_now(s);
  s->settings_tab=SETTINGS_MENU;home_settings_slide_begin(s,was,-368);return true;
 }
 settings_buttons b=home_settings_buttons(s,s->live_now_us?s->live_now_us:s->input.stamp_us);
 int k=home_settings_back_at(&b);
 return k>=0&&home_settings_do(s,b.t[k].action);
}
/* The provider whose QR opens by itself on a Settings visit: the first (tab order) whose status says
 * the board must sign in and is not signed in (not after a refusal: that account is known and not
 * allowed; the tab offers "Scan to sign in" instead). -1 = none; *known = a provider has answered "not
 * signed in" (the visit's decision is made; signed-in providers leave it open, as a sign-out may follow). */
static inline int home_settings_auto_qr(const home_ui*s,bool*known){
 *known=false;
 for(int k=SETTINGS_HERMES;k<=SETTINGS_HOME_ASSISTANT;k++){
  const phone_view*v=home_tab_phone_c(s,k);
  if(!v||!home_provider_signin(k)||home_signin_tab(s,k)!=k||!v->st.valid||phone_signed_in(v))continue;  /* shared: the Hermes QR only */
  *known=true;
  if(phone_gate(v)&&!v->showing&&v->st.state!=PH_REFUSED)return k;
 }
 return -1;
}
/* Every 10 ms sample: the Settings screen, and on
 * each visit search for the bridge once / open a phone QR once when the bridge requires it. */
static inline void home_settings_tick(home_ui*s){
 if(!home_settings_page(s)){s->auto_scan=s->auto_qr=false;s->settings_tab=home_wifi_unconfigured(s)?SETTINGS_WIFI:SETTINGS_MENU;home_settings_slide_end(s);s->bot_pick=ASK_PICK_NONE;return;}  /* the next visit (a tile, WLV1 page 2) starts on the menu */
 if(!home_settings_tab_enabled(s->settings_tab))s->settings_tab=SETTINGS_WIFI;
 /* The bridge's list decides which bot pages exist: when it has come, the waiting Bots page gives way to its menu (now with the bots), and
  * a bot's page whose bot is gone does too; the Ask sub-menu with fewer than 2 bots to the top menu. A picker closes with its page, and
  * with its choices when the bridge no longer lists models. */
 if((s->settings_tab==SETTINGS_BOTS||home_bot_tab(s->settings_tab))&&!home_settings_tab_reachable(s,s->settings_tab))s->settings_tab=(settings_page)home_settings_parent(s,s->settings_tab);
 if(s->settings_tab==SETTINGS_ASK&&!home_settings_tab_reachable(s,SETTINGS_ASK))s->settings_tab=SETTINGS_MENU;
 if(!home_bot_tab(s->settings_tab))s->bot_pick=ASK_PICK_NONE;
 else if(s->bot_pick==ASK_PICK_MODEL){const ask_bot_models*m=home_bot_models(s,home_bot_of(s));if(!m||m->n<=0)s->bot_pick=ASK_PICK_NONE;}
 if(!s->connected){
  /* No Wi-Fi: nothing that needs a provider (sign-in QR, sign-out, host search) is shown. */
  home_phone_close(s);
  if(s->settings_tab!=SETTINGS_MENU&&!home_settings_tab_reachable(s,s->settings_tab))s->settings_tab=SETTINGS_WIFI;
  return;
 }
 home_signin_fold(s);  /* shared sign-in: the one account page */
 if(s->settings_tab==SETTINGS_ACCOUNTS&&!home_settings_tab_reachable(s,SETTINGS_ACCOUNTS))s->settings_tab=SETTINGS_MENU;   /* one sign-in: no sub-menu */
 /* An open QR / sign-out question keeps (or brings back) its own provider's tab. */
 {const phone_view*o=home_tab_phone_c(s,s->settings_tab);
  if(!o||!(o->showing||o->confirm_signout))
   for(int k=SETTINGS_HERMES;k<=SETTINGS_HOME_ASSISTANT;k++){const phone_view*v=home_tab_phone_c(s,k);if(v&&(v->showing||v->confirm_signout)){s->settings_tab=(settings_page)k;break;}}}
 if(s->pair.state<PAIR_ENROLLED_UNPAIRED){
  if(!home_provider_tab(s->settings_tab))return;
  if(!s->auto_scan&&s->pair.step==PV_IDLE)pair_request_scan(&s->pair);
  s->auto_scan=true;return;
 }
 for(int k=SETTINGS_HERMES;k<=SETTINGS_HOME_ASSISTANT;k++){
  phone_view*v=home_tab_phone(s,k);if(!v)continue;
  if(phone_signed_in(v))v->showing=false;    /* approved: the QR closes */
  else v->confirm_signout=false;
 }
 /* The menu does not jump anywhere by itself: the sign-in QR opens when the user opens the account's page (or a tile's
  * fix, WPC1 4) with the sign-in still missing. */
 if(home_settings_menu(s->settings_tab))return;
 if(!s->auto_qr){
  bool known;int k=home_settings_auto_qr(s,&known);
  if(k>=0){s->settings_tab=(settings_page)k;home_phone_start(s,k);}
  if(known)s->auto_qr=true;
 }
}
static inline bool home_settings_has_keyboard(const home_ui*s){(void)s;return false;}
/* Sparkles flick: short, fast and clearly horizontal, so slow drags keep drawing sparkles. */
#define SPARKLE_FLICK_PX 80
#define SPARKLE_FLICK_US 450000
static inline const char*sparkle_style_name(int style){
 static const char*n[SP_STYLES]={"Sea","Deep"};return n[sp_style_clamp(style)];
}
/* Switch to style (wrapping), crossfading from the current one at the scene clock. It lasts until you
 * leave the page; nothing is saved (SPEC3 Contract S). */
static inline void home_sparkle_style(home_ui*s,int style){
 sparkles_state*c=&s->input.scene;
 style=((style%SP_STYLES)+SP_STYLES)%SP_STYLES;
 c->style_from=c->style;c->style=style;c->style_at=c->time;
}
static inline void home_sparkle_swipe(home_ui*s,int dir){home_sparkle_style(s,s->input.scene.style+(dir<0?1:-1));}
/* Entering the Sparkles page by any path (its tile, USB WLV1, any page switch) starts on the default
 * style SP_STYLE_OPEN (Deep): no crossfade, no style label. home_sample checks before and after every sample;
 * the USB page select (home_wifi.c) calls it as it switches the page, so even the first frame is Deep. */
static inline void home_sparkle_entry(home_ui*s){
 bool open=s->page==SPARKLES;
 if(open&&!s->sparkle_open){sparkles_state*c=&s->input.scene;sparkles_rewind(c);c->style=c->style_from=SP_STYLE_OPEN;c->style_at=0;}
 s->sparkle_open=open;
}
/* A closed tile opens its provider's Settings tab: that provider's QR at once when signed out there,
 * its status otherwise (signed in with Sign out; refused = "not for this account" with Scan to sign in;
 * or "Not set up on ..."). Without Wi-Fi: the Wi-Fi tab. */
static inline void home_open_settings(home_ui*s);
static inline void home_open_provider(home_ui*s,int tab){
 if(!s->connected){home_open_settings(s);s->settings_tab=SETTINGS_WIFI;return;}  /* Wi-Fi first */
 tab=home_signin_tab(s,tab);  /* shared sign-in: the one account tab (the Sensor fix too) */
 if(!home_provider_tab(tab)||!home_settings_tab_enabled(tab)){home_open_settings(s);return;}
 s->page=SETTINGS;s->settings_tab=(settings_page)tab;s->auto_qr=true;
 if(s->pair.state<PAIR_ENROLLED_UNPAIRED)return;  /* no host yet: the provider tab searches for it */
 const phone_view*v=home_tab_phone_c(s,tab);
 if(v&&!v->absent&&home_provider_signin(tab)&&!phone_signed_in(v)&&!(v->st.valid&&v->st.state==PH_REFUSED))home_phone_start(s,tab);
}
/* The fix for the current Home tile (Ask: Hermes; Sensor: Home Assistant). */
static inline void home_open_signin(home_ui*s){
 int t=s->tile<0?0:(s->tile>=HOME_TILES?HOME_TILES-1:s->tile);
 int tab=home_tile_tab(t);
 if(tab<0||!home_settings_tab_enabled(tab))tab=home_settings_tab_enabled(SETTINGS_HERMES)?SETTINGS_HERMES:SETTINGS_HOME_ASSISTANT;
 home_open_provider(s,tab);
}
/* A tapped Settings visit. An unconfigured board opens on the Wi-Fi tab, which says how to add Wi-Fi
 * (it comes with the flash); nothing starts on the board. */
static inline void home_open_settings(home_ui*s){
 s->page=SETTINGS;
 s->settings_tab=home_wifi_unconfigured(s)?SETTINGS_WIFI:SETTINGS_MENU;  /* the top menu first; the Wi-Fi page when nothing was ever set up */
 home_settings_slide_end(s);
}
/* ---- Motion (SPEC2 Contract M): the swipe back to Home, page slides and the carousel ----
 * Every position is a function of the time since its slide started, never a per-sample step: a slow
 * poll or a dropped frame changes how often things are drawn, not where they are.
 * The swipe back to Home: on any page but Home, from the lowest quarter of the screen (y >= HOME_PULL_ZONE_Y) to its
 * middle. A finger that goes a little way up (home_pull_need), more up than sideways (up > 1.5|dx|), is that swipe.
 * The page has the finger from its first moment, so the mic answers at once; the swipe takes it off the page again and
 * the page does nothing with it. What the page has really begun with it stays the page's (home_pull_need): a recording,
 * a finger that plays with the water, scrolls a long menu or went down first. The very bottom edge (y >= HOME_PULL_EDGE_Y) lies under every
 * control: from there it is this swipe however long the finger rested or wandered first.
 * Meanwhile a circle in the middle of the panel opens on the real Home, a ring of the theme's colour round it
 * (home_blob_pull, home_render.h home_reveal_draw). It is as far as the finger is, but takes HOME_REVEAL_MS at least for
 * the whole way: a flick is over in 0.1 s and the panel shows only three pictures in that time.
 * Let go past HOME_PULL_GO of the way, or quickly upward: Home, and the circle goes on from where it is to the corners
 * (HOME_EXIT_FINISH_MS). Else it closes and the page is back (HOME_SPRING_MS). */
#define HOME_PULL_ZONE_Y 336
#define HOME_PULL_EDGE_Y 420
#define HOME_PULL_CENTER_Y 224
#define HOME_PULL_DECIDE_PX 12     /* = HELPER_ARM_SLOP: a resting thumb trembles less */
#define HOME_PULL_WATER_US 300000  /* Sparkles: a finger this long on the water plays with it */
#define HOME_PULL_GO .6f           /* the circle is as wide as the panel then */
#define HOME_PULL_FLICK_SPEED .5f  /* px/ms over HOME_SPEED_US, ... */
#define HOME_PULL_FLICK_PX 24      /* ... after this much of the way, ... */
#define HOME_PULL_STROKE_PX 56     /* ... or this much from above the bottom edge: little strokes there are the page's */
#define HOME_REVEAL_MS 260
#define HOME_REVEAL_RADIUS 291.f   /* from the middle to past the farthest corner */
#define HOME_REVEAL_DIAMETER (2.f*HOME_REVEAL_RADIUS)
#define HOME_EXIT_FINISH_MS 240
#define HOME_SPRING_MS 220         /* the circle closes: 120..220 ms by how far it was */
#define HOME_SPRING_MIN_MS 120
#define HOME_SPEED_US 80000        /* release speeds: the last 80 ms of the touch */
#define HOME_OPEN_MS 220           /* a tile's page slides up over Home: 220 ms, cubic ease-out */
#define HOME_RUBBER .35f           /* carousel: past the first / last tile the strip moves 0.35x */
#define HOME_FLICK_SPEED .35f      /* a flick (px/ms over HOME_SPEED_US) ... */
#define HOME_FLICK_PX 24           /* ... this long moves one tile in its direction */
#define HOME_SETTLE_MIN_MS 120     /* the settle lasts 120..300 ms by the distance left */
#define HOME_SETTLE_MAX_MS 300
#define HOME_LAND_MS 220           /* a swipe that changed the tile ends in one swell of its icon ... */
#define HOME_LAND_POP .07f         /* ... this much larger */
#define HOME_PRESS_MS 90           /* a finger resting on a tile presses its icon in, and lets it out, this fast ... */
#define HOME_PRESS_POP .07f        /* ... this much smaller */
static inline int home_round(float v){return (int)(v<0?v-.5f:v+.5f);}
static inline void home_track_add(home_track*k,int64_t now,int x,int y,int v){
 k->t[k->head]=now;k->x[k->head]=(short)x;k->y[k->head]=(short)y;k->v[k->head]=(short)v;
 k->head=(unsigned char)((k->head+1)%HOME_TRACK);if(k->n<HOME_TRACK)k->n++;
}
static inline float home_track_at(const home_track*k,int i,int axis){return axis==0?k->x[i]:(axis==1?k->y[i]:k->v[i]);}
/* Speed in px/ms (axis 0 = finger x, 1 = finger y, 2 = the layer it moves) over the last HOME_SPEED_US
 * before the newest sample. The position that long before is interpolated between the samples around
 * it, so uneven sample gaps measure the same speed; a younger touch uses its first sample. */
static inline float home_track_speed(const home_track*k,int axis){
 if(k->n<2)return 0;
 int last=(k->head+HOME_TRACK-1)%HOME_TRACK,i=last;
 int64_t t1=k->t[last],want=t1-HOME_SPEED_US;
 float p1=home_track_at(k,last,axis);
 for(int c=1;c<k->n;c++){
  int j=(i+HOME_TRACK-1)%HOME_TRACK;
  if(k->t[j]<=want){
   float span=(float)(k->t[i]-k->t[j]),f=span>0?(float)(want-k->t[j])/span:1.f;
   float p0=home_track_at(k,j,axis)+(home_track_at(k,i,axis)-home_track_at(k,j,axis))*f;
   return (p1-p0)*1000.f/HOME_SPEED_US;
  }
  i=j;
 }
 int64_t dt=t1-k->t[i];
 return dt>0?(p1-home_track_at(k,i,axis))*1000.f/(float)dt:0;
}
/* A settle's distance left at u (0..1 of its length): it starts d px away moving at vt/length px/ms
 * and comes to rest at 0 (cubic Hermite). With vt = -3d this is exactly the cubic ease-out d(1-u)^3. */
static inline float home_settle_at(float d,float vt,float u){return d*(2*u*u*u-3*u*u+1)+vt*(u*u*u-2*u*u+u);}
/* Carousel strip offset from tile `tile`'s rest (px, + = toward the previous tile) for a raw finger
 * offset: 1:1 between the first and the last tile, HOME_RUBBER past either end; and back. */
static inline int home_rubber(int tile,float raw){
 float p=raw-tile*368.f,lo=-(HOME_TILES-1)*368.f;
 if(p>0)p*=HOME_RUBBER;
 else if(p<lo)p=lo+(p-lo)*HOME_RUBBER;
 return home_round(p)+tile*368;
}
static inline float home_unrubber(int tile,int offset){
 float p=offset-tile*368.f,lo=-(HOME_TILES-1)*368.f;
 if(p>0)p/=HOME_RUBBER;
 else if(p<lo)p=lo+(p-lo)/HOME_RUBBER;
 return p+tile*368.f;
}
/* The carousel settles from drag_offset to 0, starting at the strip's speed v (px/ms). Its length grows
 * with the distance (120..300 ms); moving toward the tile it arrives at the finger's pace (a shorter
 * settle, never under 120 ms), and it never starts faster than a cubic ease-out (no overshoot). */
static inline void home_settle_start(home_ui*s,int64_t now,float v){
 int d=s->drag_offset;
 s->home_slide_from=d;s->home_slide_us=now;s->home_slide_vt=0;s->home_slide_len=0;
 if(!d)return;
 float ad=d<0?-(float)d:(float)d,ms=HOME_SETTLE_MIN_MS+(HOME_SETTLE_MAX_MS-HOME_SETTLE_MIN_MS)*ad/368.f;
 if(ms>HOME_SETTLE_MAX_MS)ms=HOME_SETTLE_MAX_MS;
 float av=v<0?-v:v;
 if(v*d<0&&3*ad<av*ms)ms=3*ad/av;   /* moving toward the tile: arrive at the finger's pace */
 if(ms<HOME_SETTLE_MIN_MS)ms=HOME_SETTLE_MIN_MS;
 float vmax=3*ad/ms;
 if(v>vmax)v=vmax;
 if(v<-vmax)v=-vmax;
 s->home_slide_len=ms;s->home_slide_vt=v*ms;
}
static inline void home_settle_tick(home_ui*s,int64_t now){
 if(!s->home_slide_from)return;
 float u=s->home_slide_len>0?(now-s->home_slide_us)/(s->home_slide_len*1000.f):1.f;
 if(u<1){s->drag_offset=home_round(home_settle_at((float)s->home_slide_from,s->home_slide_vt,u));return;}
 s->drag_offset=0;s->home_slide_from=0;
 if(s->home_slide_tile!=s->tile)s->land_us=now;
 s->note.slide=true;s->note.from=s->home_slide_tile;s->note.to=s->tile;s->note.ms=(int)s->home_slide_len;
}
/* The icon under the finger, `dt` us after the last sample: by the clock, so a slow poll only draws it less often. */
static inline void home_pop_tick(home_ui*s,int64_t now,int64_t dt,bool down){
 if(s->page!=HOME){s->tile_pop=s->press=0;s->land_us=0;return;}
 bool rest=down&&!s->consumed&&!s->caught&&s->max_move<=SETTINGS_CANCEL_PX&&set_safe_px(s->start_x,s->start_y);  /* where a tap opens it */
 float step=dt<=0?0.f:(dt>=HOME_PRESS_MS*1000?1.f:(float)dt/(HOME_PRESS_MS*1000.f));
 s->press+=rest?step:-step;s->press=s->press<0?0:(s->press>1?1:s->press);
 float land=0;
 if(s->land_us){
  float u=(float)(now-s->land_us)/(HOME_LAND_MS*1000.f);
  if(u>=1||down)s->land_us=0;
  else if(u>0)land=6.75f*u*(1-u)*(1-u);   /* up fast (its top at a third), then back to 0 without a corner */
 }
 s->tile_pop=HOME_LAND_POP*land-HOME_PRESS_POP*s->press*s->press*(3-2*s->press);
}
/* Release on Home: a flick moves one tile its way, anything else goes to the nearest tile. */
static inline void home_carousel_release(home_ui*s,int64_t now,bool flick){
 int dx=s->last_x-s->start_x,dy=s->last_y-s->start_y,to=s->tile;
 float vx=home_track_speed(&s->track,0);
 if(flick&&(vx>=HOME_FLICK_SPEED||vx<=-HOME_FLICK_SPEED)&&abs(dx)>=HOME_FLICK_PX&&abs(dx)>abs(dy)&&vx*dx>0)to+=dx<0?1:-1;
 else to-=home_round(s->drag_offset/368.f);
 if(to<0)to=0;
 if(to>HOME_TILES-1)to=HOME_TILES-1;
 s->home_slide_tile=s->tile;s->drag_offset+=(to-s->tile)*368;s->tile=to;
 home_settle_start(s,now,home_track_speed(&s->track,2));
}
/* ---- The Settings slide, moving (home_settings_slide_begin is with the Settings actions above) ----
 * A sideways drag on a level below the top menu: from SETTINGS_FOLLOW_PX on the page follows the finger 1:1, the screen its Back
 * shows beside it on the side it comes from. Let go, it goes back one level (home_settings_swipe) or slides back into place;
 * either way at the finger's speed, in SETTINGS_SLIDE_MS at most. home_compose draws each of the two pictures once. */
/* Where the open level's picture is now (0 = at rest, or no slide). */
static inline int home_settings_slide_x(const home_ui*s){
 return s->set_kind!=SET_SLIDE_NONE&&!s->edge&&home_settings_page(s)&&s->set_tab==s->settings_tab?s->set_x:0;
}
static inline bool home_settings_slide_moving(const home_ui*s){return s->set_kind==SET_SLIDE_GO&&home_settings_slide_x(s)!=0;}
/* The screen the open screen's Back shows, when it can be drawn beside it: a page's menu, a picker's bot page, a QR's or a
 * sign-out question's account page. False: no Back, or one that is not a level (Cancel of the pairing code). */
static inline bool home_settings_back_view(const home_ui*s,settings_shown*to){
 if(s->settings_tab==SETTINGS_MENU)return false;
 settings_shown w={(signed char)SETTINGS_MENU,ASK_PICK_NONE,SET_FLOW_NONE};
 if(!home_settings_menu(s->settings_tab)){
  settings_buttons b=home_settings_buttons(s,s->input.stamp_us);
  int k=home_settings_back_at(&b);
  if(k<0||b.t[k].action==SA_CANCEL)return false;
  w.tab=(signed char)(b.t[k].action==SA_MENU?home_settings_parent(s,s->settings_tab):s->settings_tab);
 }
 *to=w;return true;
}
/* From d px to rest, cubic ease-out: in SETTINGS_SLIDE_MS, or sooner when the finger (v px/ms toward rest) is quicker. */
static inline void home_settings_slide_release(home_ui*s,int64_t now,int d,float v){
 if(!d){home_settings_slide_end(s);return;}
 const float ad=d<0?-(float)d:(float)d,toward=v*(float)d<0?(v<0?-v:v):0.f;
 float ms=SETTINGS_SLIDE_MS;
 if(toward>0&&3*ad<toward*ms)ms=3*ad/toward;
 if(ms<16)ms=16;
 s->set_kind=SET_SLIDE_GO;s->set_x=s->set_x0=(short)d;s->set_us=now;s->set_len=ms;s->set_vt=-3.f*(float)d;
}
static inline void home_settings_slide_tick(home_ui*s,int64_t now){
 if(s->set_kind==SET_SLIDE_NONE)return;
 if(!home_settings_page(s)||s->set_tab!=s->settings_tab){home_settings_slide_end(s);return;}   /* the level changed by itself */
 if(s->set_kind!=SET_SLIDE_GO)return;
 float u=s->set_len>0?(float)(now-s->set_us)/(s->set_len*1000.f):1.f;
 if(u<0)u=0;
 if(u>=1){home_settings_slide_end(s);return;}
 s->set_x=(short)home_round(home_settle_at((float)s->set_x0,s->set_vt,u));
 if(!s->set_x)home_settings_slide_end(s);
}
/* The screen the finger came down on is still the one open (the level, a picker, a QR or sign-out question). */
static inline bool home_settings_touch_here(const home_ui*s){
 settings_shown v=home_settings_view_now(s);
 return v.tab==s->set_touch.tab&&v.pick==s->set_touch.pick&&v.flow==s->set_touch.flow;
}
/* A finger on the Settings page moved (dx, dy) from where it came down. */
static inline void home_settings_drag(home_ui*s,int dx,int dy){
 if(s->max_move>SETTINGS_CANCEL_PX)s->settings_gesture_cancel=true;   /* no tap any more */
 if(s->set_kind!=SET_SLIDE_DRAG){
  if(!home_settings_touch_here(s))return;
  if(!home_slide_frames||abs(dx)<=SETTINGS_FOLLOW_PX||abs(dx)<=abs(dy))return;
  settings_shown to;
  if(!home_settings_back_view(s,&to))return;
  s->set_kind=SET_SLIDE_DRAG;s->set_tab=s->settings_tab;s->set_other=to;s->set_id=++home_slide_ids;s->set_front=0;
 }
 int x=dx<0?dx+SETTINGS_FOLLOW_PX:dx-SETTINGS_FOLLOW_PX;
 s->set_x=(short)(x<-368?-368:(x>368?368:x));
}
/* Let go after a drag: far enough sideways (or a flick) goes back one level, as the screen's Back does. The page the finger held
 * goes on from where it is and its parent (already drawn) comes the rest of the way; else it slides back. */
static inline void home_settings_swipe(home_ui*s,int64_t now,int dx,int dy){
 if(!home_settings_touch_here(s)){home_settings_slide_end(s);return;}   /* the screen changed under the finger: it is not this one's */
 const float v=home_track_speed(&s->track,0),av=v<0?-v:v;
 const bool go=abs(dx)>abs(dy)&&(abs(dx)>=SETTINGS_SWIPE_PX||(abs(dx)>=SETTINGS_FLICK_PX&&av>=SETTINGS_FLICK_SPEED&&v*(float)dx>0));
 const bool held=s->set_kind==SET_SLIDE_DRAG&&home_settings_slide_x(s)!=0;
 const int x=s->set_x;const unsigned id=s->set_id;
 if(go&&home_settings_back(s)){
  if(held&&s->set_kind==SET_SLIDE_GO){   /* the pictures of the drag: the parent, in the second frame, is the open level now */
   s->set_id=id;s->set_front=1;
   home_settings_slide_release(s,now,x<0?x+368:x-368,v);
  }
 }else if(held)home_settings_slide_release(s,now,x,v);
}
/* Every sample, last: a new touch ends a slide on the final layout; below the top menu the title strip takes a touch that
 * starts outside the safe area (it is a tap target); a drag the page lost (broken off, its level changed, the swipe Home took
 * the finger) lets go of the page. */
static inline void home_settings_slide_sample(home_ui*s,bool down_edge,bool down){
 if(down_edge){
  if(s->set_kind==SET_SLIDE_GO)home_settings_slide_end(s);
  s->set_touch=home_settings_view_now(s);
  if(s->finger_on.action==SA_TITLE&&!s->edge)s->consumed=false;
 }
 if(s->set_kind!=SET_SLIDE_DRAG)return;
 if(s->edge||s->consumed||!home_settings_page(s)||!home_settings_touch_here(s))home_settings_slide_end(s);
 else if(!down)home_settings_slide_release(s,s->input.stamp_us,s->set_x,0);   /* let go without a swipe decision */
}
/* The page layer: start a slide of `kind` from page_y, `ms` long, vt = start speed x ms (px). */
static inline void home_slide_begin(home_ui*s,int kind,int64_t now,float ms,float vt){
 s->slide_kind=(unsigned char)kind;s->slide_us=now;s->slide_y0=s->page_y;s->slide_len=ms;s->slide_vt=vt;
}
/* A slide belongs to the page shown: out = Home showing, the others = their own page. A page switched
 * under a slide (USB, a plugin page that is not built) drops it at the next sample; until then it is
 * neither drawn nor counted as motion. */
static inline bool home_slide_valid(const home_ui*s){
 int k=s->slide_kind;
 return k!=HOME_MOTION_NONE&&(k==HOME_MOTION_OUT?s->page==HOME:s->page==s->slide_page);
}
/* The page layer's offset while a tile opens (the only translated slide). */
static inline int home_page_offset(const home_ui*s){return home_slide_valid(s)&&s->slide_kind==HOME_MOTION_OPEN?s->page_y:0;}
/* The circle of the swipe back to Home shows: the finger holds it, it closes, or it opens all the way. */
static inline bool home_blob_shown(const home_ui*s){
 int k=s->slide_kind;
 return home_slide_valid(s)&&(k==HOME_MOTION_DRAG||k==HOME_MOTION_BACK||k==HOME_MOTION_OUT);
}
/* Nothing of the page layer moved: a frame is the plain page (a snapshot source, direct_main.c). */
static inline bool home_layer_rest(const home_ui*s){return !home_page_offset(s)&&!home_blob_shown(s);}
/* The circle for a finger `f` px up from y = ay: closed at HOME_PULL_DECIDE_PX, past every corner when the finger is in
 * the middle of the screen. Only that distance counts, so the same way back gives the same circles. */
static inline home_blob home_blob_pull(int ax,int ay,float f,float dx){
 (void)ax;(void)dx;
 float span=(float)(ay-HOME_PULL_CENTER_Y-HOME_PULL_DECIDE_PX);
 float u=span>0.f?(f-(float)HOME_PULL_DECIDE_PX)/span:1.f;
 if(u<0.f)u=0.f;
 if(u>1.f)u=1.f;
 float q=ui_ease_quad_in_out(u,0.f,1.f,1.f);
 home_blob b={184.f,224.f,HOME_REVEAL_DIAMETER*q,HOME_REVEAL_DIAMETER*q,2.f,q};
 if(u<=0.f)b.w=b.h=b.alpha=0.f;
 if(u>=1.f){b.w=b.h=HOME_REVEAL_DIAMETER;b.alpha=1.f;}
 return b;
}
/* Let go to Home: on from the circle at the release, at its speed, to past the corners. */
static inline home_blob home_blob_finish(const home_ui*s,float t){
 float len=s->slide_len,u=len>0.f?t/len:1.f;
 if(u<0)u=0;
 if(u>1)u=1;
 const float target=(float)(s->blob_ay-HOME_PULL_CENTER_Y);
 home_blob b=home_blob_pull(s->blob_ax,s->blob_ay,target+home_settle_at(s->blob_f0-target,s->blob_vf*len,u),0.f);
 /* Cubic settling can round travel/easing to its exact float endpoint one or more samples early.
  * Keep an active unfinished reveal one ULP interior; the exact terminal sample remains unchanged. */
 if(t<len&&s->blob_from.w<HOME_REVEAL_DIAMETER){
  if(b.w>=HOME_REVEAL_DIAMETER)b.w=b.h=nextafterf(HOME_REVEAL_DIAMETER,0.f);
  if(b.alpha>=1.f)b.alpha=nextafterf(1.f,0.f);
 }
 return b;
}
/* The Hermite-to-endpoint curve in its equivalent convex cubic-Bezier form. With bounded control
 * points this evaluation also avoids a tiny negative radius from cancellation near u=1. */
static inline float home_blob_settle(float from,float velocity,float target,float len,float u){
 if(u<=0.f)return from;
 if(u>=1.f)return target;
 if(from==target&&velocity==0.f)return target;
 float one=1.f-u,p1=from+velocity*len/3.f;
 return one*one*one*from+3.f*one*one*u*p1+u*u*(3.f*one+u)*target;
}
/* Let go too early: the circle closes, from where it was and at its speed, and is gone only at the very end. */
static inline home_blob home_blob_back(const home_ui*s,float t){
 float len=s->slide_len,u=len>0.f?t/len:1.f;
 if(u<0)u=0;
 if(u>1)u=1;
 const float dt=.25f;
 home_blob target=home_blob_pull(s->blob_ax,s->blob_ay,(float)HOME_PULL_DECIDE_PX,0.f);
 home_blob before=home_blob_pull(s->blob_ax,s->blob_ay,s->blob_f0-s->blob_vf*dt,0.f);
 home_blob after=home_blob_pull(s->blob_ax,s->blob_ay,s->blob_f0+s->blob_vf*dt,0.f);
 home_blob out;
#define HOME_BACK_FIELD(field) out.field=home_blob_settle(s->blob_from.field,(after.field-before.field)*.5f/dt,target.field,len,u)
 HOME_BACK_FIELD(cx);HOME_BACK_FIELD(cy);HOME_BACK_FIELD(w);HOME_BACK_FIELD(h);HOME_BACK_FIELD(n);HOME_BACK_FIELD(alpha);
#undef HOME_BACK_FIELD
 return out;
}
/* A Hermite field is the cubic Bezier [from, from + velocity*len/3, target, target]. Shorten only
 * the time interval when that velocity control point would cross the target or a physical field
 * bound. The measured release tangent is unchanged; the endpoint remains exact with zero tangent. */
static inline float home_blob_back_len(const home_ui*s,float len){
 const float dt=.25f;
 home_blob target=home_blob_pull(s->blob_ax,s->blob_ay,(float)HOME_PULL_DECIDE_PX,0.f);
 home_blob before=home_blob_pull(s->blob_ax,s->blob_ay,s->blob_f0-s->blob_vf*dt,0.f);
 home_blob after=home_blob_pull(s->blob_ax,s->blob_ay,s->blob_f0+s->blob_vf*dt,0.f);
#define HOME_BACK_LIMIT(field,low,high) do { \
  float v=(after.field-before.field)*.5f/dt; \
  if(fabsf(v)>1e-6f){ \
   float delta=target.field-s->blob_from.field; \
   float room=v*delta>0.f?fabsf(delta):(v>0.f?(high)-s->blob_from.field:s->blob_from.field-(low)); \
   if(room>0.f){float safe=2.9f*room/fabsf(v);if(safe<len)len=safe;} \
  } \
 } while(0)
 HOME_BACK_LIMIT(cx,0.f,368.f);HOME_BACK_LIMIT(cy,0.f,448.f);
 HOME_BACK_LIMIT(w,0.f,HOME_REVEAL_DIAMETER);HOME_BACK_LIMIT(h,0.f,HOME_REVEAL_DIAMETER);
 HOME_BACK_LIMIT(alpha,0.f,1.f);
#undef HOME_BACK_LIMIT
 return len;
}
static inline void home_pull_end(home_ui*s,int64_t now){
 if(s->slide_kind==HOME_MOTION_OUT||s->slide_kind==HOME_MOTION_BACK){
  s->note.done=true;s->note.done_home=s->slide_kind==HOME_MOTION_OUT;s->note.done_ms=(int)((now-s->slide_us)/1000);
 }
 s->slide_kind=HOME_MOTION_NONE;s->page_y=0;
}
static inline void home_slide_tick(home_ui*s,int64_t now){
 home_settings_slide_tick(s,now);
 int k=s->slide_kind;
 if(k==HOME_MOTION_NONE)return;
 if(!home_slide_valid(s)){s->slide_kind=HOME_MOTION_NONE;s->page_y=0;return;}
 if(k==HOME_MOTION_DRAG)return;
 float ms=(now-s->slide_us)/1000.f,u=s->slide_len>0?ms/s->slide_len:1.f,y0=(float)s->slide_y0;
 if(u>=1){
  if(k==HOME_MOTION_OUT)s->blob=home_blob_pull(s->blob_ax,s->blob_ay,(float)(s->blob_ay-HOME_PULL_CENTER_Y),0.f);
  else if(k==HOME_MOTION_BACK)s->blob=home_blob_pull(s->blob_ax,s->blob_ay,(float)HOME_PULL_DECIDE_PX,0.f);
  home_pull_end(s,now);return;
 }
 if(k==HOME_MOTION_OUT)s->blob=home_blob_finish(s,ms);
 else if(k==HOME_MOTION_BACK)s->blob=home_blob_back(s,ms);
 else s->page_y=home_round(home_settle_at(y0,s->slide_vt,u));  /* open: cubic ease-out to 0 */
}
/* Something moves (repaint every frame); a finger holding the page still is not motion. */
static inline bool home_motion_moving(const home_ui*s){
 if(home_settings_slide_moving(s))return true;
 return (s->page==HOME&&(s->home_slide_from||s->land_us))||(home_slide_valid(s)&&s->slide_kind!=HOME_MOTION_DRAG);
}
/* How far up a finger must go to be the swipe. Above the bottom edge: further than a tap may roll. What the page has
 * really begun with it: a finger that plays with the water or scrolls a long menu stays there, and a recording ends only
 * for a quick swipe from the bottom edge, longer than the flick of a thumb that leaves the mic. */
static inline int home_pull_need(const home_ui*s,int64_t now){
 const bool edge=s->start_y>=HOME_PULL_EDGE_Y;
 if(s->page==HELPER&&s->helper.press_us>=s->start_us)
  return edge&&-home_track_speed(&s->track,1)>=HOME_PULL_FLICK_SPEED?HOME_PULL_STROKE_PX:448;
 if(edge)return HOME_PULL_DECIDE_PX;
 if(home_menu_scrolls(s))return 448;
 return s->page==SPARKLES&&now-s->start_us>HOME_PULL_WATER_US?448:SETTINGS_CANCEL_PX+1;
}
/* Every sample of a touch that can still become the swipe: once it does, it is not the page's any more (edge), and the
 * circle starts (a new motion id: new pictures of the page and of Home, home_render.h home_compose). */
static inline void home_pull_watch(home_ui*s,int64_t now,bool down,int x,int y){
 const int dx=x-s->start_x,up=s->start_y-y;
 if(s->page!=s->pull_page)s->consumed=true;   /* switched under the finger (USB): this touch is nobody's */
 if(!down||s->page!=s->pull_page||(up<-HOME_PULL_DECIDE_PX&&s->start_y<HOME_PULL_EDGE_Y)){s->pull_wait=false;return;}
 if(up<HOME_PULL_DECIDE_PX||2*up<=3*abs(dx)||up<home_pull_need(s,now))return;
 s->pull_wait=s->consumed=false;s->edge=true;
 if(s->page==HELPER)helper_leave(&s->helper);   /* what the finger began there is dropped, a recording too */
 s->slide_kind=HOME_MOTION_DRAG;s->slide_page=s->page;s->motion_id++;s->page_y=0;
 s->pull_us=now;s->blob_ax=(short)s->start_x;s->blob_ay=(short)s->start_y;s->blob_f=(float)HOME_PULL_DECIDE_PX;
 s->note.pull=true;s->note.wait_ms=(int)((now-s->start_us)/1000);
}
/* The circle's highest speed, in px of the finger's way per ms: all of it in HOME_REVEAL_MS. */
static inline float home_blob_pace(const home_ui*s){return (float)(s->blob_ay-HOME_PULL_CENTER_Y-HOME_PULL_DECIDE_PX)/HOME_REVEAL_MS;}
/* The finger is `up` px up, `dt` us after the last sample: the circle goes there, no faster than that. */
static inline void home_blob_follow(home_ui*s,int64_t dt,int up){
 const float step=home_blob_pace(s)*(float)dt/1000.f,low=(float)HOME_PULL_DECIDE_PX,high=(float)(s->blob_ay-HOME_PULL_CENTER_Y);
 float f=(float)up<low?low:((float)up>high?high:(float)up);
 if(f>s->blob_f+step)f=s->blob_f+step;
 if(f<s->blob_f-step)f=s->blob_f-step;
 s->blob_f=f;s->blob=home_blob_pull(s->blob_ax,s->blob_ay,f,0.f);
}
/* Let go: Home (live at once, while the circle opens the rest of the way over it) or back to the page. A touch that
 * broke off (consumed) always goes back. The note: offset = the finger's way up, drag_ms, anim_ms. */
static inline void home_pull_release(home_ui*s,int64_t now){
 const int up=s->start_y-s->last_y;
 const float v=-home_track_speed(&s->track,1),way=(float)(s->blob_ay-HOME_PULL_CENTER_Y),pace=home_blob_pace(s);
 const int quick=s->start_y>=HOME_PULL_EDGE_Y?HOME_PULL_FLICK_PX:HOME_PULL_STROKE_PX;
 const bool go=!s->consumed&&v>-HOME_PULL_FLICK_SPEED&&((float)up>=HOME_PULL_GO*way||(up>=quick&&v>=HOME_PULL_FLICK_SPEED));
 s->note.gesture=true;s->note.home=go;s->note.offset=up;s->note.speed_milli=home_round(v*1000);
 s->note.drag_ms=(int)((now-s->pull_us)/1000);
 /* It goes on at its own speed: the finger's, or its highest while it is still behind the finger. */
 const float behind=((float)up<way?(float)up:way)-s->blob_f;
 s->blob_from=s->blob;s->blob_f0=s->blob_f;
 s->blob_vf=behind>1.f||v>pace?pace:(behind<-1.f||v<-pace?-pace:v);
 if(go){
  if(s->page==HELPER)helper_leave(&s->helper);
  s->page=HOME;home_phone_close(s);s->pair.confirm_forget=false;
  const float left=way-s->blob_f0;
  float ms=left>0.f?HOME_EXIT_FINISH_MS:1.f;
  if(s->blob_vf>0.f&&3.f*left/s->blob_vf<ms)ms=3.f*left/s->blob_vf;
  if(ms<1.f)ms=1.f;
  home_slide_begin(s,HOME_MOTION_OUT,now,ms,0);
  s->note.anim_ms=(int)ms;
  return;
 }
 if(s->blob_f0<=(float)HOME_PULL_DECIDE_PX){   /* nothing of it shows yet */
  s->slide_kind=HOME_MOTION_NONE;s->page_y=0;s->note.anim_ms=0;
  s->note.done=true;s->note.done_home=false;s->note.done_ms=0;return;
 }
 float ms=HOME_SPRING_MIN_MS+(HOME_SPRING_MS-HOME_SPRING_MIN_MS)*(s->blob_f0>100.f?1.f:s->blob_f0/100.f);
 ms=home_blob_back_len(s,ms);
 home_slide_begin(s,HOME_MOTION_BACK,now,ms,0);
 s->note.anim_ms=(int)ms;
}
/* What is at this point of the Settings page (SA_NONE: nothing): a target, or below the top menu the title strip (SA_TITLE), which
 * is the screen's Back. */
static inline settings_target home_settings_under(const home_ui*s,int x,int y){
 settings_target none={0};
 if(!home_settings_page(s))return none;
 const settings_buttons b=home_settings_buttons(s,s->input.stamp_us);
 if(y<SET_STRIP_H&&s->settings_tab!=SETTINGS_MENU&&(home_settings_menu(s->settings_tab)||home_settings_back_at(&b)>=0)){
  none.action=SA_TITLE;none.w=368;none.h=SET_STRIP_H;none.page=s->settings_tab;   /* the Back of this screen, not of the next one */
  snprintf(none.label,sizeof none.label,"%s",settings_screen_name(home_settings_screen(s)));return none;
 }
 const int hit=home_settings_hit(&b,x,y);
 return hit<0?none:b.t[hit];
}
/* The page can change under a resting finger (a bridge is found, the list of bots comes): is it still the same thing? A menu row is the
 * page it opens (home_bots_take keeps that with its bot; names can be the same), a found bridge or a choice goes by its name too, and
 * the switch of a bot's page is that bot's, wherever it is in the list now. */
static inline bool home_settings_same(const settings_target*a,const settings_target*b){
 if(a->action>=SA_BOT0&&a->action<=SA_BOT2)return b->action>=SA_BOT0&&b->action<=SA_BOT2;
 const bool named=a->action==SA_PICK0||a->action==SA_PICK1||(a->action>=SA_CELL0&&a->action<=SA_CELL5)||a->action==SA_TITLE;
 return a->action==b->action&&a->page==b->page&&(!named||!strcmp(a->label,b->label));
}
static inline void home_tap(home_ui*s,int x,int y){
 if(s->page==HOME&&set_safe_px(x,y)){
  int t=s->tile<0?0:(s->tile>=HOME_TILES?HOME_TILES-1:s->tile);
  /* A closed (Hermes-required) tile opens the fix; LOADING opens the page, which shows its own loading. */
  if(home_tile_disabled(s,t)&&home_tile_state(s,t)==TILE_OFF){home_open_signin(s);return;}
  if(home_tiles[t].page==SETTINGS){home_open_settings(s);return;}
  if(home_page_enabled(home_tiles[t].page))s->page=home_tiles[t].page;
  return;
 }
 if(s->page==SENSORS){s->sensors.refresh=true;return;}  /* tap = read again now */
 if(!home_settings_page(s))return;
 const settings_target at=home_settings_under(s,x,y);
 if(!home_settings_same(&s->finger_on,&at))return;
 if(at.action!=SA_NONE)home_settings_do_target(s,&at);
 else{phone_view*v=home_tab_phone(s,s->settings_tab);if(v)v->confirm_signout=false;}  /* a tap beside the buttons backs out of the sign-out question */
}
static inline void home_sample(home_ui*s,int64_t now,bool contact,int x,int y){
 if(now<s->input.stamp_us)return;
 int64_t since=now-s->input.stamp_us;
 if(!home_page_enabled(s->page)){s->page=HOME;s->consumed=s->down;}  /* page of a plugin not in this build */
 if(s->tile>=HOME_TILES)s->tile=HOME_TILES-1;
 home_sparkle_entry(s);  /* a page switch outside this poller (USB) into Sparkles */
 const settings_page open=s->settings_tab;
 home_settings_tick(s);
 if(home_settings_page(s)&&s->settings_tab!=open)home_touch_void(s);
 home_page entry=s->page;
 home_slide_tick(s,now);
 home_settle_tick(s,now);
 bool down=contact&&x>=0&&y>=0&&x<368&&y<448;
 if(contact&&!down)s->consumed=true;
 bool down_edge=down&&!s->down,up_edge=!down&&s->down;
 /* The panel reports no point on release (direct_main.c passes 0,0): a release happens where the
  * finger last was, so release-time page and button hit tests use that last position. */
 if(up_edge){x=s->last_x;y=s->last_y;}
 if(down_edge){
  s->start_x=x;s->start_y=y;s->start_us=now;s->max_move=0;s->caught=false;s->drag_base=0;s->track.n=0;
  /* A touch ends a page slide at once: the finger lands on the final layout (during a drop: Home). */
  if(s->slide_kind!=HOME_MOTION_NONE){s->slide_kind=HOME_MOTION_NONE;s->page_y=0;}
  /* It can become the swipe back to Home; the page has it from now on all the same. */
  s->edge=false;s->pull_page=s->page;s->pull_wait=s->page!=HOME&&y>=HOME_PULL_ZONE_Y;
  /* Home still settling: the finger catches the strip where it is (a drag, never a tap). */
  if(s->page==HOME&&s->home_slide_from){s->caught=true;s->home_slide_from=0;s->drag_base=home_round(home_unrubber(s->tile,s->drag_offset));}
  s->consumed=home_settings_page(s)&&!set_safe_px(x,y);s->settings_gesture_cancel=false;
  s->finger_on=home_settings_under(s,x,y);
 }
 if(s->pull_wait)home_pull_watch(s,now,down,x,y);
 bool page_touch=!s->edge&&!s->consumed;
 if(s->page==HELPER){
  helper_tick(&s->helper,now);
  home_bots_sync(s,now);
  if(page_touch)helper_touch(&s->helper,now,down_edge,down,up_edge,x,y);
  else if(up_edge&&!page_touch){if(s->helper.holding)helper_release(&s->helper,now);helper_let_go(&s->helper);}
  home_bots_sync(s,now); /* a committed swipe shows the new bot's gate in the same frame */
 }
 if(down){
  s->last_x=x;s->last_y=y;
  int dx=x-s->start_x,dy=y-s->start_y;
  int move=abs(dx)>abs(dy)?abs(dx):abs(dy);if(move>s->max_move)s->max_move=move;
  /* Home: the strip follows the finger 1:1, with rubber-band resistance past the first/last tile. */
  if(s->page==HOME&&!s->consumed)s->drag_offset=home_rubber(s->tile,(float)(s->drag_base+dx));
  if(s->edge&&!s->consumed&&s->slide_kind==HOME_MOTION_DRAG&&s->page==s->slide_page)home_blob_follow(s,since,-dy);
  if(home_settings_page(s)&&page_touch)home_settings_drag(s,dx,dy);   /* a sideways drag: the page follows the finger */
  home_track_add(&s->track,now,x,y,s->page==HOME?s->drag_offset:s->page_y);
 }
 direct_sample(&s->input,now,down&&s->page==SPARKLES&&page_touch,(unsigned)x,(unsigned)y);
 /* The swipe back to Home decides on release, a touch that broke off too (it goes back). */
 if(up_edge&&s->edge&&s->slide_kind==HOME_MOTION_DRAG)home_pull_release(s,now);
 if(up_edge&&!s->consumed&&!s->edge){
  int dx=s->last_x-s->start_x,dy=s->last_y-s->start_y;
  bool tap=s->max_move<=SETTINGS_CANCEL_PX&&now-s->start_us<=500000;
  if(s->page==HOME){
   home_carousel_release(s,now,true);
   if(tap&&!s->caught)home_tap(s,s->start_x,s->start_y);
  }
  else if(s->page==SPARKLES&&abs(dx)>=SPARKLE_FLICK_PX&&abs(dx)>abs(dy)*2&&now-s->start_us<=SPARKLE_FLICK_US)
   home_sparkle_swipe(s,dx);
  else if(home_settings_page(s)&&s->settings_gesture_cancel)home_settings_swipe(s,now,dx,dy);   /* sideways: back one level */
  else if(tap)home_tap(s,s->start_x,s->start_y);
 }else if(up_edge&&s->page==HOME&&!s->home_slide_from&&s->drag_offset)home_carousel_release(s,now,false);  /* broken off: nearest tile */
 /* A tile opened from Home: its page slides up over Home. */
 if(entry==HOME&&s->page!=HOME){s->page_y=448;s->slide_page=s->page;s->motion_id++;home_slide_begin(s,HOME_MOTION_OPEN,now,HOME_OPEN_MS,-3.f*448);}
 if(s->page!=HOME){s->drag_offset=0;s->home_slide_from=0;}
 home_settings_slide_sample(s,down_edge,down);
 home_pop_tick(s,now,since,down);
 home_sparkle_entry(s);  /* opened in this sample (its tile): Deep before the page is first drawn */
 s->down=down;
}
