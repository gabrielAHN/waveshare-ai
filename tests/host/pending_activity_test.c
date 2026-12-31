#include <assert.h>
#include <stdio.h>
#include "home_render.h"
/* A real working session whose usage is still pending is not idle: its sparkle is there, and a large one. No feed, a stale
 * one, or Sparkles off: none. The token level and the flags of the feed change nothing: it is one sparkle per session. */
static uint16_t out[SPARKLES_PIXELS];
static int sparkles(home_ui*s){for(int k=0;k<5;k++){s->input.scene.time+=.2f;assert(home_render(s,out,SPARKLES_PIXELS));}return sp_sea_spark_n;}
int main(void){
 home_ui s={0};s.page=SPARKLES;s.input.scene.time=4;s.live_now_us=2;assert(sparkles(&s)==0);
 s.live=(live_state){.valid=true,.count=1,.received_us=1,.flags=0,.level=0};s.live.ids[0]=1;
 assert(home_live_points(&s)==1&&sparkles(&s)==1&&sp_sea->spark[0].work>.99f);
 for(unsigned level=0;level<LIVE_LEVELS;level++)for(unsigned flags=0;flags<4;flags++){s.live.level=(uint8_t)level;s.live.flags=(uint8_t)flags;assert(sparkles(&s)==1&&sp_sea->spark[0].work>.99f);}
 s.live.count=0;assert(sparkles(&s)==0&&home_live_points(&s)==0);
 s.live.count=1;assert(sparkles(&s)==1);s.live_now_us=LIVE_TTL_US+1;assert(sparkles(&s)==0);
 s.live_now_us=2;assert(sparkles(&s)==1);s.session_off=true;assert(sparkles(&s)==0&&home_live_points(&s)==0);
 puts("a session with pending usage has its sparkle; none without a feed, with a stale one, or off: PASS");
}
