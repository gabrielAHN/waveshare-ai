#include <assert.h>
#include <stdio.h>
#include "home_render.h"
/* Settings > Sparkles: what drives them -- Hermes sessions (default), Home Assistant (with its plugin), Off -- as picker cells
 * (the Thinking / Model look), the current one marked. A tap on a cell chooses it at once and the page stays; render change,
 * persistence request flag, live snapshot cleared. (Was: one row on the Sound page that stepped through the three.) */
static int64_t t=0;
static void tap(home_ui*s,int x,int y){home_sample(s,t+=10000,true,x,y);home_sample(s,t+=10000,false,x,y);}
static uint16_t a[SPARKLES_PIXELS],b[SPARKLES_PIXELS];
static int cell_of(const home_ui*s,sparkle_mode m){
 settings_buttons bt=home_settings_buttons(s,0);
 for(int k=0;k<bt.count;k++)if(bt.t[k].action>=SA_CELL0&&bt.t[k].action<=SA_CELL5&&!strcmp(bt.t[k].label,sparkle_mode_label(m)))return k;
 return -1;
}
static void tap_cell(home_ui*s,sparkle_mode m){
 settings_buttons bt=home_settings_buttons(s,0);int k=cell_of(s,m);assert(k>=0);
 tap(s,bt.t[k].x+bt.t[k].w/2,bt.t[k].y+bt.t[k].h/2);
}
static sparkle_mode marked(const home_ui*s){
 settings_buttons bt=home_settings_buttons(s,0);int n=0;sparkle_mode m=SPARKLE_OFF;
 for(int k=0;k<bt.count;k++)if(bt.t[k].action>=SA_CELL0&&bt.t[k].action<=SA_CELL5&&bt.t[k].on){n++;m=home_sparkle_cell_mode(bt.t[k].action-SA_CELL0);}
 assert(n==1);return m;
}
int main(void){
 const bool H=WAVESHARE_AI_PLUGIN_HOME_ASSISTANT;
 home_ui s={.page=SETTINGS,.connected=true,.saved=true,.settings_tab=SETTINGS_SPARKLES};s.pair.state=PAIR_ENROLLED_UNPAIRED;
 assert(!s.session_off&&!s.session_save&&s.session_src==SPARKLE_SRC_HERMES&&home_sparkle_mode(&s)==SPARKLE_HERMES); /* zero-init = Hermes sessions */
 unsigned char w[18]={'W','L','S','4',1,0,3,1,9,0,0,0,0,0,0,0,0,1};
 assert(live_decode(&s.live,w,sizeof w,100));s.live_now_us=200;
 assert(home_settings_screen(&s)==SS_STATUS);
 /* 1. The cells: one per choice, >= 72 px, inside the safe area, then Back; Hermes sessions marked. */
 settings_buttons bt=home_settings_buttons(&s,0);
 assert(bt.count==home_sparkle_cells()+1&&home_sparkle_cells()==(H?3:2)&&bt.t[bt.count-1].action==SA_MENU);
 for(int k=0;k<bt.count-1;k++)assert(bt.t[k].h>=SET_BTN_MIN_H&&bt.t[k].w>=SET_BTN_MIN_W&&!bt.t[k].toggle);
 assert(cell_of(&s,SPARKLE_HERMES)>=0&&cell_of(&s,SPARKLE_OFF)>=0&&(cell_of(&s,SPARKLE_HA)>=0)==H&&marked(&s)==SPARKLE_HERMES);
 /* 2. A tap on a cell chooses it: drops the roster, requests a save, marks it, the page stays. */
 if(H){
  tap_cell(&s,SPARKLE_HA);
  assert(!s.session_off&&s.session_src==SPARKLE_SRC_HA&&home_sparkle_mode(&s)==SPARKLE_HA&&s.session_save&&!s.live.valid&&s.live.count==0&&home_live_points(&s)==0);
  assert(s.settings_tab==SETTINGS_SPARKLES&&marked(&s)==SPARKLE_HA);s.session_save=false;
 }
 tap_cell(&s,SPARKLE_OFF);assert(s.session_off&&home_sparkle_mode(&s)==SPARKLE_OFF&&s.session_save&&marked(&s)==SPARKLE_OFF&&s.settings_tab==SETTINGS_SPARKLES);s.session_save=false;
 tap_cell(&s,SPARKLE_HERMES);assert(!s.session_off&&s.session_src==SPARKLE_SRC_HERMES&&s.session_save&&marked(&s)==SPARKLE_HERMES);s.session_save=false;
 /* the chosen one again saves nothing; a tap beside the cells, or on another page, changes nothing */
 tap_cell(&s,SPARKLE_HERMES);assert(home_sparkle_mode(&s)==SPARKLE_HERMES&&!s.session_save&&s.settings_tab==SETTINGS_SPARKLES);
 {const settings_target*T=&bt.t[cell_of(&s,SPARKLE_OFF)];
  tap(&s,4,T->y+T->h/2);assert(home_sparkle_mode(&s)==SPARKLE_HERMES&&!s.session_save);
  s.page=SPARKLES;tap(&s,T->x+T->w/2,T->y+T->h/2);assert(home_sparkle_mode(&s)==SPARKLE_HERMES&&!s.session_save);s.page=SETTINGS;s.settings_tab=SETTINGS_SPARKLES;}   /* leaving Settings went back to the top menu */
 /* no choice without Wi-Fi (they follow the host): only Back */
 {home_ui o=s;o.connected=false;settings_buttons ob=home_settings_buttons(&o,0);assert(ob.count==1&&ob.t[0].action==SA_MENU&&!home_settings_do(&o,SA_CELL0));}
 /* the Sound page no longer has it */
 {home_ui o=s;o.settings_tab=SETTINGS_SOUND;settings_buttons ob=home_settings_buttons(&o,0);for(int k=0;k<ob.count;k++)assert(ob.t[k].action==SA_SOUND||ob.t[k].action==SA_MENU);}
 /* the bottom-edge UP Home pull is Home, not a cell */
 home_sample(&s,t+=10000,true,180,440);home_sample(&s,t+=10000,true,184,224);home_sample(&s,t+=10000,false,184,224);
 assert(s.page==HOME&&home_sparkle_mode(&s)==SPARKLE_HERMES&&!s.session_save);s.page=SETTINGS;s.settings_tab=SETTINGS_SPARKLES;  /* Settings opens on the menu */
 /* 3. home_set_sparkle is idempotent. */
 assert(!home_set_sparkle(&s,SPARKLE_HERMES)&&!s.session_save);
 assert(home_set_sparkle(&s,SPARKLE_OFF)&&s.session_off&&s.session_save&&!home_set_sparkle(&s,SPARKLE_OFF));s.session_save=false;
 assert(home_set_sparkle(&s,SPARKLE_HERMES)&&!s.session_off&&s.session_save);
 assert(live_decode(&s.live,w,sizeof w,300));s.live_now_us=400;s.page=SPARKLES;assert(home_live_points(&s)==1);s.page=SETTINGS;
 /* 4. Any change of source empties the live view at once (a roster never shows under the other source). */
 assert(home_set_sparkle(&s,SPARKLE_HA)&&!s.live.valid&&s.live.count==0);
 assert(live_decode(&s.live,w,sizeof w,300));assert(home_set_sparkle(&s,SPARKLE_HERMES)&&!s.live.valid);
 assert(live_decode(&s.live,w,sizeof w,300));assert(home_set_sparkle(&s,SPARKLE_OFF)&&!s.live.valid);
 assert(home_set_sparkle(&s,SPARKLE_HERMES));
 assert(live_decode(&s.live,w,sizeof w,300));
 /* 5. Render: the choices differ only inside the cells. */
 home_ui on=s,ha=s,off=s;ha.session_src=SPARKLE_SRC_HA;off.session_off=true;
 assert(!home_visual_equal(&on,&off)&&(!H||!home_visual_equal(&on,&ha))&&!home_visual_equal(&ha,&off));
 assert(home_render(&on,a,SPARKLES_PIXELS));
 int top=448,bottom=0;for(int k=0;k<bt.count-1;k++){if(bt.t[k].y<top)top=bt.t[k].y;if(bt.t[k].y+bt.t[k].h>bottom)bottom=bt.t[k].y+bt.t[k].h;}
 home_ui*other[2]={&off,&ha};
 for(int i=0;i<(H?2:1);i++){
  assert(home_render(other[i],b,SPARKLES_PIXELS));
  int diff=0,outside=0;for(int y=0;y<448;y++)for(int x=0;x<368;x++)if(a[y*368+x]!=b[y*368+x]){diff++;if(y<top||y>=bottom)outside++;}
  assert(diff>200&&outside==0);
 }
 puts("sparkles page: default Hermes, a cell per source (Hermes sessions / Home Assistant / Off) chosen by tap, current one marked, clears live state, persistence flag, render invalidation PASS");
 return 0;
}
