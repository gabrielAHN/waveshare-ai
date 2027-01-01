#pragma once
/* What drives the Sparkles (Settings > Sparkles, one cell each, the current one marked): Hermes sessions (the default),
 * Home Assistant (the sensor readings) or Off. Pure C, host-tested (tests/host/sparkle_source_test.c).
 *
 * home_ui keeps session_off (Off) and session_src (zero-init = Hermes sessions), so a board that never
 * chose anything runs on Hermes. The one stored byte (NVS key "session") is the mode itself:
 * 0 off, 1 Hermes, 2 Home Assistant; absent, unreadable or unknown = Hermes. Home Assistant needs its
 * plugin (plugins.h): without it the choice is not offered and a stored 2 behaves as Hermes.
 *
 * Home Assistant source: the readings become the same live view the renderer draws for Hermes
 * (sparkle_from_sensors): bubbles, sparkles and glows then need no drawing changes. */
#include <stdbool.h>
#include <stdint.h>
#include <string.h>
#include "plugins.h"
#include "live_state.h"
#include "sensors_view.h"

typedef enum {SPARKLE_OFF,SPARKLE_HERMES,SPARKLE_HA} sparkle_mode;   /* the value is the NVS byte */
enum {SPARKLE_SRC_HERMES=0,SPARKLE_SRC_HA=1};                        /* home_ui.session_src */

/* The mode a board runs: Off wins; Home Assistant only when its plugin is built (`ha`). */
static inline sparkle_mode sparkle_mode_make(bool off,unsigned src,bool ha){return off?SPARKLE_OFF:(src==SPARKLE_SRC_HA&&ha?SPARKLE_HA:SPARKLE_HERMES);}
/* Tap order: Hermes -> Home Assistant -> Off -> Hermes (Hermes <-> Off without the plugin). */
static inline sparkle_mode sparkle_mode_next(sparkle_mode m,bool ha){return m==SPARKLE_HERMES?(ha?SPARKLE_HA:SPARKLE_OFF):(m==SPARKLE_HA?SPARKLE_OFF:SPARKLE_HERMES);}
static inline uint8_t sparkle_mode_encode(sparkle_mode m){return (uint8_t)m;}
/* stored: the NVS byte, or -1 when absent / unreadable. Anything else unknown = Hermes. */
static inline sparkle_mode sparkle_mode_decode(int stored,bool ha){return stored==0?SPARKLE_OFF:(stored==2&&ha?SPARKLE_HA:SPARKLE_HERMES);}
static inline const char*sparkle_mode_label(sparkle_mode m){return m==SPARKLE_OFF?"Off":(m==SPARKLE_HA?"Home Assistant":"Hermes sessions");}
static inline const char*sparkle_mode_name(sparkle_mode m){return m==SPARKLE_OFF?"off":(m==SPARKLE_HA?"home_assistant":"hermes");}   /* logs */
/* The Settings menu row's value (22 small characters at most). */
static inline const char*sparkle_mode_summary(sparkle_mode m){return m==SPARKLE_OFF?"Sparkles off":(m==SPARKLE_HA?"Assistant sparkles":"Hermes sparkles");}

/* Home Assistant readings -> live_state: one entry per KNOWN reading (id = row + 1: fixed, nonzero, ascending;
 * provider unknown), idle = quality good, working = medium or bad. Level 0 when all are good, else by the worst:
 * medium 1 (2 when more than one reading is off), bad 3 (4 when more than one is off). Fresh exactly as the
 * Sensor page is (sensors_fresh: 45 s, not the 10 s LIVE_TTL_US, so a reading holds between two 10 s polls;
 * a 409 is never fresh): stamped `now_us`, so live_fresh follows it. Stale, unreachable, signed out or
 * not set up: nothing (calm water, like Hermes with no open session). */
static inline void sparkle_from_sensors(live_state*out,const sensors_view*v,int64_t now_us){
 memset(out,0,sizeof *out);
 if(!sensors_fresh(v,now_us))return;
 unsigned n=0,off=0;bool bad=false;
 for(int i=0;i<SENSORS_COUNT;i++){
  const sensors_row*r=&v->data.r[i];
  if(!r->known||r->quality>SQ_BAD)continue;
  out->ids[n]=(uint64_t)i+1;out->providers[n]=LIVE_PROVIDER_UNKNOWN;out->idle[n]=r->quality==SQ_GOOD;
  if(r->quality!=SQ_GOOD){off++;bad|=r->quality==SQ_BAD;}
  n++;
 }
 out->count=(uint16_t)n;out->idle_count=(uint16_t)(n-off);out->valid=true;out->received_us=now_us;
 out->level=off?(uint8_t)((bad?3:1)+(off>1)):0;
}
/* Reading the sensors for the Sparkles (not the Sensor page): every 10 s, every 5 s after a failure, and at once
 * when there is no attempt yet. A refusal (409: no sign-in at the bridge) is no hiccup: once a minute, like its sign-in
 * status. No quicker reopen poll: swiping between Home and Sparkles never adds requests. */
static inline bool sparkle_sensors_due(const sensors_view*v,int64_t now_us){
 if(!v->attempts)return true;
 return now_us-v->attempt_us>=(v->http==409?60000000LL:v->fails?SENSORS_RETRY_US:SENSORS_POLL_US);
}
