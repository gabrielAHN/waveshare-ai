#include <assert.h>
#include <stdio.h>
#include "home_render.h"
/* The Sparkles row on Settings > Sound: one large full-width row; a tap steps Hermes sessions (default) ->
 * Home Assistant -> Off -> Hermes; render change, persistence request flag, live snapshot cleared. */
static int64_t t=0;
static void tap(home_ui*s,int x,int y){home_sample(s,t+=10000,true,x,y);home_sample(s,t+=10000,false,x,y);}
static uint16_t a[SPARKLES_PIXELS],b[SPARKLES_PIXELS];
int main(void){
 /* Status screen: on Wi-Fi, enrolled, with no pending phone gate. */
 home_ui s={.page=SETTINGS,.connected=true,.saved=true,.settings_tab=SETTINGS_SOUND};s.pair.state=PAIR_ENROLLED_UNPAIRED;
 assert(!s.session_off&&!s.session_save&&s.session_src==SPARKLE_SRC_HERMES&&home_sparkle_mode(&s)==SPARKLE_HERMES); /* zero-init = Hermes sessions */
 unsigned char w[18]={'W','L','S','4',1,0,3,1,9,0,0,0,0,0,0,0,0,1};
 assert(live_decode(&s.live,w,sizeof w,100));s.live_now_us=200;
 assert(home_settings_screen(&s)==SS_STATUS);
 settings_buttons bt=home_settings_buttons(&s,0);int k=home_settings_find(&bt,SA_SPARKLE);assert(k>=0);
 const settings_target T=bt.t[k];assert(!T.toggle&&!strcmp(T.label,"Hermes sessions")&&!strcmp(T.caption,SET_SPARKLE_CAPTION));
 /* 1. Tap the large row (>= 72 px, full width) -> Home Assistant: drops the roster, requests a save. */
 assert(T.h>=72&&T.w>=300);
 tap(&s,180,T.y+T.h/2);
 assert(!s.session_off&&s.session_src==SPARKLE_SRC_HA&&home_sparkle_mode(&s)==SPARKLE_HA&&s.session_save&&!s.live.valid&&s.live.count==0&&home_live_density(&s)==0);
 s.session_save=false;
 {settings_buttons nb=home_settings_buttons(&s,0);assert(nb.t[k].action==SA_SPARKLE&&!nb.t[k].toggle&&!strcmp(nb.t[k].label,"Home Assistant"));}
 /* ... then Off ... */
 tap(&s,T.x+1,T.y+1);assert(s.session_off&&home_sparkle_mode(&s)==SPARKLE_OFF&&s.session_save);s.session_save=false;
 {settings_buttons nb=home_settings_buttons(&s,0);assert(!strcmp(nb.t[k].label,"Off"));}
 /* ... and back to Hermes sessions (top and bottom edges of the target hit; outside changes nothing). */
 tap(&s,T.x+T.w-2,T.y+T.h-1);assert(!s.session_off&&s.session_src==SPARKLE_SRC_HERMES&&s.session_save);s.session_save=false;
 assert(!strcmp(home_settings_buttons(&s,0).t[k].label,"Hermes sessions"));
 tap(&s,180,T.y+T.h+4);assert(home_sparkle_mode(&s)==SPARKLE_HERMES&&!s.session_save);
 tap(&s,10,T.y+20);assert(home_sparkle_mode(&s)==SPARKLE_HERMES&&!s.session_save);
 s.page=SPARKLES;tap(&s,180,T.y+20);assert(home_sparkle_mode(&s)==SPARKLE_HERMES&&!s.session_save);s.page=SETTINGS;
 /* the bottom-edge UP Home pull is Home, not a button */
 home_sample(&s,t+=10000,true,180,440);home_sample(&s,t+=10000,true,184,224);home_sample(&s,t+=10000,false,184,224);
 assert(s.page==HOME&&home_sparkle_mode(&s)==SPARKLE_HERMES&&!s.session_save);s.page=SETTINGS;s.settings_tab=SETTINGS_SOUND;  /* Settings opens on the menu: go to the Sound page */
 /* 2. home_set_sparkle is idempotent. */
 assert(!home_set_sparkle(&s,SPARKLE_HERMES)&&!s.session_save);
 assert(home_set_sparkle(&s,SPARKLE_OFF)&&s.session_off&&s.session_save&&!home_set_sparkle(&s,SPARKLE_OFF));s.session_save=false;
 assert(home_set_sparkle(&s,SPARKLE_HERMES)&&!s.session_off&&s.session_save);
 assert(live_decode(&s.live,w,sizeof w,300));s.live_now_us=400;assert(home_live_density(&s)==4); /* 1 active session, level 3 */
 /* 3. Any change of source empties the live view at once (a roster never shows under the other source). */
 assert(home_set_sparkle(&s,SPARKLE_HA)&&!s.live.valid&&s.live.count==0);
 assert(live_decode(&s.live,w,sizeof w,300));assert(home_set_sparkle(&s,SPARKLE_HERMES)&&!s.live.valid);
 assert(live_decode(&s.live,w,sizeof w,300));assert(home_set_sparkle(&s,SPARKLE_OFF)&&!s.live.valid);
 assert(home_set_sparkle(&s,SPARKLE_HERMES));
 assert(live_decode(&s.live,w,sizeof w,300));
 /* 4. Render: Hermes sessions, Home Assistant and Off differ only inside the row. */
 home_ui on=s,ha=s,off=s;ha.session_src=SPARKLE_SRC_HA;off.session_off=true;
 assert(!home_visual_equal(&on,&off)&&!home_visual_equal(&on,&ha)&&!home_visual_equal(&ha,&off));
 assert(home_render(&on,a,SPARKLES_PIXELS));
 home_ui*other[2]={&ha,&off};
 for(int i=0;i<2;i++){
  assert(home_render(other[i],b,SPARKLES_PIXELS));
  int diff=0,outside=0;for(int y=0;y<448;y++)for(int x=0;x<368;x++)if(a[y*368+x]!=b[y*368+x]){diff++;if(y<T.y||y>=T.y+T.h)outside++;}
  assert(diff>200&&outside==0);
 }
 puts("sparkle source row: default Hermes, Hermes -> Home Assistant -> Off cycle by tap, clears live state, persistence flag, render invalidation PASS");
 return 0;
}
