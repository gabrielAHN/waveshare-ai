#include <assert.h>
#include <stdio.h>
#include "home_render.h"
static uint16_t p[SPARKLES_PIXELS];
static int sparkles(home_ui*s){for(int k=0;k<5;k++){s->input.scene.time+=.2f;assert(home_render(s,p,SPARKLES_PIXELS));}return sp_sea_spark_n;}
int main(void){home_ui s={.page=SPARKLES,.live_now_us=100};s.input.scene.time=3;
 assert(sparkles(&s)==0);                                              /* no feed */
 s.live=(live_state){.count=2,.ids={11,22},.valid=true,.received_us=100,.flags=LIVE_FLAG_MEASURED};assert(home_live_points(&s)==2&&sparkles(&s)==2);
 /* A stale feed fails closed. */
 home_ui before=s;s.live_now_us=100+LIVE_TTL_US;assert(!home_live_points(&s));assert(!home_visual_equal(&s,&before));assert(sparkles(&s)==0);
 /* Working or idle: a working session's bubble in the Home tile is larger than an idle one's, so the tile shows how
  * many sessions are busy, not only that they exist. */
 {home_ui h={.page=HOME,.live_now_us=100,.session_off=false};h.input.scene.time=3;
  unsigned lit[2]={0,0};
  for(int k=0;k<2;k++){
   h.live=(live_state){.count=1,.ids={11},.valid=true,.received_us=100,.flags=LIVE_FLAG_MEASURED,.level=(uint8_t)(k?2:0)};h.live.idle[0]=!k;h.live.idle_count=(uint16_t)!k;
   for(int f=0;f<60;f++){h.input.scene.time+=.066f;for(int i=0;i<SPARKLES_PIXELS;i++)p[i]=0;home_tile_bubbles(&h,p);}
   float r=0;for(int i=0;i<sp_deep_sprite_n;i++)r=fmaxf(r,sp_deep_sprites[i].R);lit[k]=(unsigned)(r*20);   /* the largest one drawn is the session's */
  }
  printf("bubble width idle=%u working=%u tenths of a px\n",lit[0],lit[1]);assert(lit[0]>=80&&lit[1]>=lit[0]*3/2);
  home_ui a=h,b=h;a.live.level=1;b.live.level=4;assert(!home_visual_equal(&a,&b));}
 /* User rule (2026-09-29): Sparkles off = the page plays by itself (not linked to Hermes): the water moves, feed or no
  * feed, and shows no session. */
 {home_ui o={.page=SPARKLES,.live_now_us=100,.session_off=true};o.input.scene.time=20;static uint16_t was[SPARKLES_PIXELS];
  assert(sparkles(&o)==0);memcpy(was,p,sizeof p);
  o.live=(live_state){.count=2,.ids={11,22},.valid=true,.received_us=100,.flags=LIVE_FLAG_MEASURED,.level=5};
  assert(sparkles(&o)==0&&memcmp(was,p,sizeof p)&&!home_live_points(&o));}
 s.page=HOME;s.live_now_us=200;assert(home_live_points(&s)==2);before=s;s.input.scene.time+=.1f;assert(!home_visual_equal(&s,&before));s.page=SETTINGS;assert(!home_live_points(&s));puts("Session sparkles and tile bubbles fail closed: PASS");}
