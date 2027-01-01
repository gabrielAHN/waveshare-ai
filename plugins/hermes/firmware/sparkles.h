#pragma once
#include <math.h>
#include <stdbool.h>
#include <stdint.h>
#include <string.h>
#include <stdlib.h>
#include <assert.h>
/* The Sparkles page: moving water with one thing on it per open Hermes session, in two styles.
 *   sparkles_sea.h     light on powder blue water, a sparkle per session
 *   sparkles_deep.h    the sun seen from under dark water, a bubble per session
 *   sparkles_finger.h  what a finger makes in either
 * Here: the scene's state and clock, what the styles share, and the change from one to the other.
 * Output: native LCD-order RGB565 frames, 368 pixels per row (direct owner, direct_main.c).
 * All time is seconds, never a per-frame phase. No storage or panel access. */
#define SPARKLES_W 368
#define SPARKLES_H 448
#define SPARKLES_PIXELS (SPARKLES_W*SPARKLES_H)
/* A press, in panel px and scene seconds: where the finger is (or let go), when it came down and when it left (<0 = still
 * down). The last few are kept, so what a press lets go can outlive it. */
typedef struct {float x,y,born,up;} sp_press;
#define SP_PRESSES 3
/* style: the Sparkles-page swipe style 0..SP_STYLES-1. style_from + style_at (scene seconds): the one before it and when
 * that changed; for SP_STYLE_FADE they mix. touch_x, touch_y: where the finger is or was last, -1..1; strength: 1 with a
 * finger on the water, then fading. */
typedef struct {float time,strength,touch_x,touch_y;
 int style,style_from;float style_at;
 /* The open sessions, one bubble or sparkle each. Set only on the copy that is being drawn (home_render.h), so they
  * point into that frame's live_state. idle[i] = open but not working. */
 const uint64_t*bubble_ids;const uint8_t*bubble_idle;unsigned bubble_count;
 float time_rest;                 /* seconds not yet in `time` (sparkles_advance) */
 unsigned rounds;                 /* how many SP_CLOCK_ROUND `time` has been set back by in all (sparkles_rewind) */
 sp_press press[SP_PRESSES];unsigned press_n;int pressed;   /* the newest is press[(press_n-1)%SP_PRESSES] */
} sparkles_state;
static inline float sp_clamp(float x,float a,float b){return x>a?(x<b?x:b):a;}   /* (what is no number: a) */
static inline float sp_smooth(float x){x=sp_clamp(x,0,1);return x*x*(3-2*x);}
static inline uint32_t sp_hash(uint32_t x){x^=x>>16;x*=0x7feb352du;x^=x>>15;x*=0x846ca68bu;return x^(x>>16);}
static inline float sp_random(uint32_t x){return (sp_hash(x)&65535)*(1.f/65535.f);}
/* The clock is a float, and that gets coarse: 8 ms steps after a day, a whole second after half a year. So it is set back to
 * its first minutes when the page opens (home_ui.h) and after a sleep, and else once a day. Nothing on the water notices:
 * it is set back by whole rounds, and what swings does so in whole turns a round (SP_TURN); what has come knows when, and
 * those times are set back with it (sp_follow); and Deep's beams, which never repeat, count the rounds as well. */
#define SP_CLOCK_DAY 86400.f
#define SP_CLOCK_ROUND 48.f
#define SP_TURN (6.2831853f/SP_CLOCK_ROUND)   /* radians a second: one turn a round */
static inline void sparkles_rewind(sparkles_state*s){
 const float rounds=floorf(s->time*(1.f/SP_CLOCK_ROUND))-1,back=rounds*SP_CLOCK_ROUND;   /* less one: the last frame's time stays above 0 */
 if(back<3600)return;
 s->time-=back;s->style_at-=back;s->rounds+=(unsigned)rounds;
 for(int i=0;i<SP_PRESSES;i++){sp_press*p=&s->press[i];p->born-=back;if(p->up>=0)p->up=fmaxf(p->up-back,0);}
}
static inline void sparkles_advance(sparkles_state*s,float dt,float x,float y,int down){
 dt=fmaxf(0,dt);
 s->strength=down?1:s->strength*expf(-dt*2.8f);
 if(dt>60){sparkles_rewind(s);dt=2.5f;}   /* it slept: nothing was drawn, and nothing moved on */
 else if(s->time>SP_CLOCK_DAY-60)sparkles_rewind(s);
 /* What a step does not add to a float waits in time_rest, so the scene keeps its pace. */
 s->time_rest+=dt;float before=s->time;s->time+=s->time_rest;s->time_rest-=s->time-before;
 if(down){
  s->touch_x=sp_clamp(x,-1,1);s->touch_y=sp_clamp(y,-1,1);
  float px=(s->touch_x+1)*.5f*(SPARKLES_W-1),py=(s->touch_y+1)*.5f*(SPARKLES_H-1);
  if(!s->pressed||!s->press_n)s->press[s->press_n++%SP_PRESSES]=(sp_press){px,py,s->time,-1};
  else{sp_press*p=&s->press[(s->press_n-1)%SP_PRESSES];float f=1-expf(-dt*14.f);p->x+=(px-p->x)*f;p->y+=(py-p->y)*f;}   /* follows, a little behind */
 }else if(s->pressed&&s->press_n)s->press[(s->press_n-1)%SP_PRESSES].up=s->time;
 s->pressed=down!=0;
}
#ifdef ESP_PLATFORM
static int64_t sp_stages[4];
#define SP_STAMP(i) sp_stages[i]=esp_timer_get_time()
#else
#define SP_STAMP(i) ((void)0)
#endif
static inline uint16_t sp_blend565(uint16_t base,uint16_t foreground,unsigned alpha){
 unsigned w=(alpha+4)>>3;if(w>32)w=32;
 uint32_t b=((uint32_t)base|((uint32_t)base<<16))&0x07e0f81fu;
 uint32_t f=((uint32_t)foreground|((uint32_t)foreground<<16))&0x07e0f81fu;
 uint32_t v=((b*(32-w)+f*w)>>5)&0x07e0f81fu;
 return (uint16_t)(v|(v>>16));
}
static inline uint16_t sp_pack_lcd(unsigned r,unsigned g,unsigned b){return ((r>>3)<<11)|((g>>2)<<5)|(b>>3);}
/* One finished panel row to the picture; mix < 256: over what is there. */
static inline void sp_put_row(uint16_t*out,const uint16_t*row,unsigned mix){
 if(mix>=256){memcpy(out,row,SPARKLES_W*sizeof*row);return;}
 for(int x=0;x<SPARKLES_W;x++)out[x]=sp_blend565(out[x],row[x],mix);
}
/* A change of style: for so long the two mix. Weight (0..256) of the new one against style_from, at scene time t. */
#define SP_STYLE_FADE .45f
static inline unsigned sp_style_mix(const sparkles_state*s,float t){
 if(s->style==s->style_from)return 256;
 return (unsigned)(sp_smooth((t-s->style_at)/SP_STYLE_FADE)*256);
}
#include "sparkles_finger.h"
#include "sparkles_deep.h"
#include "sparkles_sea.h"
/* ---- Swipe styles (Sparkles page: swipe left = next, right = previous, wrapping; home_ui.h) ----
 * 0 Sea (SP_SEA), 1 Deep (SP_DEEP). The page opens on SP_STYLE_OPEN. */
#define SP_STYLES 2
#define SP_STYLE_OPEN SP_DEEP
static inline int sp_style_clamp(int style){return style<0?0:(style>=SP_STYLES?SP_STYLES-1:style);}
/* Whoever draws the page's own scene calls this first (sparkles_render_direct, the live Home tile): when its clock was set
 * back, so are the times kept of what is on the water. */
static inline void sp_follow(const sparkles_state*s){
 static unsigned seen;const float back=(float)(int)(s->rounds-seen)*SP_CLOCK_ROUND;
 if(back==0)return;
 seen=s->rounds;sp_own_back(back);sp_deep_back(back);sp_sea_back(back);
}
static inline void sp_style_draw(int style,const sparkles_state*s,uint16_t*out,unsigned stride,unsigned mix){
 const float now=s->time;
 if(style==SP_DEEP){
  sp_deep_init();
  SP_STAMP(0);sp_deep_water(now,s->rounds);
  SP_STAMP(1);sp_deep_bubbles(s,now);
  SP_STAMP(2);sp_deep_compose(out,stride,mix);
 }else{
  sp_sea_init();
  SP_STAMP(0);sp_sea_water(now);
  SP_STAMP(1);sp_sea_sparkles(s,now);
  SP_STAMP(2);sp_sea_compose(out,stride,mix);sp_sea_lights(out,stride,mix,now);
 }
 SP_STAMP(3);
}
static inline int sparkles_render_direct(const sparkles_state*s,uint16_t*out,size_t pixels){
 if(!s||!out||pixels<SPARKLES_PIXELS)return 0;
 const unsigned mix=sp_style_mix(s,s->time);
 sp_follow(s);
 if(mix<256)sp_style_draw(s->style_from,s,out,SPARKLES_W,256);
 sp_style_draw(s->style,s,out,SPARKLES_W,mix);
 return 1;
}
