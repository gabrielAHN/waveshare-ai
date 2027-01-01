/* Plugin switches (the named device's firmware/main/plugins.h): the Home tile list holds exactly the enabled plugins in
 * the fixed order Sparkles, Ask, Sensor, then Settings (always last), with no gaps; swipes walk every
 * tile and stop at both ends; a tap opens the tile's page; pages of plugins that are not built are
 * never shown; Settings only swipes through its enabled pages. tests/run_host_tests.sh builds this
 * suite for every -DWAVESHARE_AI_PLUGIN_SPARKLES/AI/HOME_ASSISTANT=0|1 combination (PLUGIN_MATRIX). */
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "home_render.h"
static uint16_t p[SPARKLES_PIXELS+2];
static int64_t t;
static void sample(home_ui*s,bool down,int x,int y){home_sample(s,t+=10000,down,x,y);}
static void settle(home_ui*s){for(int k=0;k<40;k++)home_sample(s,t+=10000,false,0,0);}
static void tap(home_ui*s,int x,int y){sample(s,true,x,y);sample(s,true,x,y);sample(s,false,x,y);settle(s);}
static void swipe(home_ui*s,int x0,int x1,int y){for(int k=0;k<=8;k++)sample(s,true,x0+(x1-x0)*k/8,y);sample(s,false,x1,y);settle(s);}
static void home_edge(home_ui*s){for(int k=0;k<=8;k++)sample(s,true,184,440-27*k);sample(s,false,0,0);settle(s);}  /* bottom-UP Home pull */
/* A board on Wi-Fi, paired and signed in: every built tile is usable (no_wifi_gate_test covers offline). */
static home_ui ready(void){
 home_ui s;memset(&s,0,sizeof s);s.page=HOME;s.connected=s.saved=true;
 s.phone.st.valid=true;s.phone.st.state=PH_AUTHORIZED;s.phone.st.flags=PHONE_FLAG_REQUIRED;
#if WAVESHARE_AI_PROVIDER_HOME_ASSISTANT
 s.phone_ha.st=s.phone.st;  /* the Sensor tile's own (Home Assistant) sign-in */
#endif
 s.pair.state=PAIR_ENROLLED_UNPAIRED;s.pair.live_http=200;
 return s;
}
/* Light Home tiles: one warm white paper for all of them, (255,252,247) (independent oracle of theme.h
 * theme_tile_paper); the Sparkles tile is its page, edge to edge. */
static uint16_t tile_paper(void){return sp_pack_lcd(255,252,247);}
int main(void){
 const int S=WAVESHARE_AI_PLUGIN_SPARKLES,A=WAVESHARE_AI_PLUGIN_AI,H=WAVESHARE_AI_PLUGIN_HOME_ASSISTANT;
 /* 1. The tile list: enabled plugins only, fixed order, Settings last. */
 home_page want[4];int n=0;
 if(S)want[n++]=SPARKLES;
 if(A)want[n++]=HELPER;
 if(H)want[n++]=SENSORS;
 want[n++]=SETTINGS;
 assert(HOME_TILES==n&&HOME_TILE_SETTINGS==n-1);
 for(int i=0;i<n;i++)assert(home_tiles[i].page==want[i]&&home_tile_index(want[i])==i);
 assert(home_tile_index(SPARKLES)==(S?0:-1));
 assert((home_tile_index(HELPER)>=0)==A&&(home_tile_index(SENSORS)>=0)==H);
 if(S&&A&&H){assert(HOME_TILES==4&&HOME_TILE_SETTINGS==3&&home_tile_index(HELPER)==1&&home_tile_index(SENSORS)==2);}
 assert(home_page_enabled(HOME)&&home_page_enabled(SETTINGS));
 assert(home_page_enabled(SPARKLES)==S&&home_page_enabled(HELPER)==A&&home_page_enabled(SENSORS)==H);

 /* 2. Every tile renders edge to edge: the Sparkles page, or the one tile paper (the Home background never shows). */
 home_ui s=ready();
 const uint16_t bg=sp_pack_lcd(181,207,213);
 for(int k=0;k<HOME_TILES;k++){
  s.tile=k;p[0]=p[SPARKLES_PIXELS+1]=0x9876;
  assert(home_render(&s,p+1,SPARKLES_PIXELS));
  assert(p[0]==0x9876&&p[SPARKLES_PIXELS+1]==0x9876);
  if(home_tiles[k].icon==TILE_ICON_SPARKLES){assert(p[1+200*368+18]!=bg&&p[1+200*368+18]!=tile_paper());continue;}
  assert(p[1+200*368+18]==tile_paper()&&p[1+200*368+18]!=bg);
  assert(p[1+20*368+350]==tile_paper());
 }
 s.tile=0;

 /* 3. Swipes walk every tile in order and stop at both ends (rubber band only). */
 for(int k=1;k<HOME_TILES+2;k++){swipe(&s,300,120,200);assert(s.page==HOME&&s.tile==(k<HOME_TILES?k:HOME_TILES-1)&&s.drag_offset==0);}
 assert(s.tile==HOME_TILE_SETTINGS);
 for(int k=HOME_TILES-2;k>=-2;k--){swipe(&s,90,270,200);assert(s.page==HOME&&s.tile==(k>0?k:0)&&s.drag_offset==0);}

 /* 4. A tap opens exactly that tile's page, it renders, and the Home pull returns Home. */
 for(int k=0;k<HOME_TILES;k++){
  s.page=HOME;s.tile=k;s.drag_offset=0;s.home_slide_from=0;
  tap(&s,184,220);
  assert(s.page==home_tiles[k].page);
  assert(home_render(&s,p+1,SPARKLES_PIXELS));
  home_edge(&s);assert(s.page==HOME);
 }

 /* 5. A page whose plugin is not built (USB WLV1, stale state) falls back to Home on the next sample;
  *    built pages stay put. */
 static const home_page every[]={SPARKLES,HELPER,SENSORS};
 for(unsigned k=0;k<sizeof every/sizeof every[0];k++){
  home_ui u={0};u.page=every[k];home_sample(&u,10000,false,0,0);
  assert(u.page==(home_page_enabled(every[k])?every[k]:HOME));
 }
 { home_ui u={0};u.tile=7;home_sample(&u,10000,false,0,0);assert(u.tile==HOME_TILES-1); }

 /* 6. Live session glows exist only with the Sparkles plugin (Home and page). */
 {
  home_ui u={0};u.live.valid=true;u.live.count=2;u.live.ids[0]=11;u.live.ids[1]=22;u.live.received_us=1;u.live_now_us=2;
  u.page=HOME;u.tile=0;
  assert((home_live_points(&u)>0)==(S&&live_fresh(&u.live,u.live_now_us)));
  assert(home_live_tile_visible(&u)==(bool)S);
 }

 /* 7. The Settings menus reach only enabled pages, each once: Wi-Fi, Display (core), Sound (Ask), Battery (core) under Device;
  *    Sparkles; Bots (Ask); one page per provider built (Hermes, Home Assistant). A sideways swipe goes back one level. */
 {
  home_ui u=ready();u.page=SETTINGS;u.settings_tab=SETTINGS_MENU;
  int expect=1+1+A+1+A+S+WAVESHARE_AI_PROVIDER_HERMES+WAVESHARE_AI_PROVIDER_HOME_ASSISTANT,reached=0;
  bool seen[SETTINGS_LEVELS]={0};
  int stack[8]={SETTINGS_MENU},n=1;
  while(n>0){
   home_ui m=u;m.settings_tab=(settings_page)stack[--n];
   settings_list l;home_menu_items(&m,&l);assert(l.n<=SET_MENU_MAX);
   for(int i=0;i<l.n;i++){
    const int pg=l.it[i].page;assert(!seen[pg]&&home_settings_tab_enabled(pg));seen[pg]=true;
    if(home_settings_menu(pg)){assert(n<8);stack[n++]=pg;}else reached++;
    home_ui v=m;assert(home_settings_open(&v,pg)&&(int)v.settings_tab==pg&&home_render(&v,p+1,SPARKLES_PIXELS));
    for(int j=0;j<=8;j++)home_sample(&v,t+=10000,true,300-24*j,200);
    home_sample(&v,t+=10000,false,108,200);
    assert(v.settings_tab==m.settings_tab);   /* back one level, to the menu it came from */
   }
  }
  assert(reached==expect);
  /* A disabled tab is never kept (e.g. restored state). */
  u.settings_tab=SETTINGS_SOUND;home_sample(&u,t+=10000,false,0,0);assert(home_settings_tab_enabled(u.settings_tab));
  u.settings_tab=SETTINGS_HERMES;home_sample(&u,t+=10000,false,0,0);assert(home_settings_tab_enabled(u.settings_tab));
  assert(u.settings_tab==(WAVESHARE_AI_PROVIDER_HERMES?SETTINGS_HERMES:SETTINGS_WIFI));
  u.settings_tab=SETTINGS_HOME_ASSISTANT;home_sample(&u,t+=10000,false,0,0);assert(home_settings_tab_enabled(u.settings_tab));
  assert(u.settings_tab==(WAVESHARE_AI_PROVIDER_HOME_ASSISTANT?SETTINGS_HOME_ASSISTANT:SETTINGS_WIFI));
  /* The Sound page: the completion sound (AI) only; the Sparkles page (Sparkles): one cell per source -- Hermes sessions, Home
   * Assistant (with its plugin), Off; without the Home Assistant plugin a stored Home Assistant choice runs as Hermes. */
  if(A){
   u.settings_tab=SETTINGS_SOUND;settings_buttons b=home_settings_buttons(&u,0);
   assert(home_settings_content_count(&b)==1&&home_settings_find(&b,SA_SOUND)==0&&b.t[0].y==SET_ROW1_Y);
  }
  assert(home_settings_tab_enabled(SETTINGS_SPARKLES)==(bool)S&&home_settings_tab_enabled(SETTINGS_SOUND)==(bool)A);
  if(S){
   home_ui c=u;c.settings_tab=SETTINGS_SPARKLES;c.session_off=false;c.session_src=SPARKLE_SRC_HERMES;
   settings_buttons b=home_settings_buttons(&c,0);
   assert(home_settings_content_count(&b)==2+H&&home_sparkle_mode(&c)==SPARKLE_HERMES);
   if(H){assert(home_settings_do(&c,SA_CELL0+1)&&home_sparkle_mode(&c)==SPARKLE_HA);}
   assert(home_settings_do(&c,SA_CELL0+1+H)&&home_sparkle_mode(&c)==SPARKLE_OFF);
   assert(home_settings_do(&c,SA_CELL0)&&home_sparkle_mode(&c)==SPARKLE_HERMES&&c.session_save);
   home_ui f=u;f.session_off=false;f.session_src=SPARKLE_SRC_HA;assert(home_sparkle_mode(&f)==(H?SPARKLE_HA:SPARKLE_HERMES));
   f.session_off=true;assert(home_sparkle_mode(&f)==SPARKLE_OFF);
  }
 }
 /* 8. A shared sign-in (flag 8, SPEC3 Contract S) folds the account tabs into one only when BOTH sign-ins
  *    are built (Ask and Sensor); every other build keeps its own tabs (Sparkles + Sensor: the Hermes tab
  *    has no sign-in, so the Home Assistant tab stays). */
#if WAVESHARE_AI_PROVIDER_HOME_ASSISTANT
 {
  home_ui u=ready();u.page=SETTINGS;u.phone_ha.st.flags|=PHONE_FLAG_SHARED;
  bool fold=A&&H;
  assert(home_signin_shared(&u)==fold&&home_settings_tab_reachable(&u,SETTINGS_HOME_ASSISTANT)==!fold);
  assert(home_settings_tab_reachable(&u,SETTINGS_ACCOUNTS)==(WAVESHARE_AI_PROVIDER_HERMES&&!fold));   /* two sign-ins: the Accounts sub-menu */
  u.settings_tab=SETTINGS_HOME_ASSISTANT;home_sample(&u,t+=10000,false,0,0);
  assert(u.settings_tab==(fold?SETTINGS_HERMES:SETTINGS_HOME_ASSISTANT));
 }
#endif
 printf("plugin tiles sparkles=%d ai=%d home_assistant=%d (providers hermes=%d home_assistant=%d): %d tiles, order + swipes + taps + fallback + settings: PASS\n",
  S,A,H,WAVESHARE_AI_PROVIDER_HERMES,WAVESHARE_AI_PROVIDER_HOME_ASSISTANT,HOME_TILES);
 return 0;
}
