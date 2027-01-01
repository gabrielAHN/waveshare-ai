/* Open sessions on Home: the Sparkles tile shows the bubbles of the Deep page it opens, one per session, at the page's own
 * places and only on its own columns in a swipe; another tile showing = nothing drawn (and no repaint). Full rosters
 * never write outside the frame. A pressed or landing tile looks the same as one at rest. */
#include <assert.h>
#include <stdio.h>
#include "home_render.h"

#define SENTINEL 0x1234
static uint16_t p[SPARKLES_PIXELS];
static void fill(void){for(int i=0;i<SPARKLES_PIXELS;i++)p[i]=SENTINEL;}
static unsigned changed(void){unsigned n=0;for(int i=0;i<SPARKLES_PIXELS;i++)n+=p[i]!=SENTINEL;return n;}
static home_ui busy(int tile,int drag,float t,uint8_t level){
 home_ui s={.page=HOME,.live_now_us=100,.tile=tile,.drag_offset=drag};s.input.scene.time=t;
 s.live=(live_state){.count=4,.ids={11,22,33,44},.providers={LIVE_PROVIDER_ANTHROPIC,LIVE_PROVIDER_OPENAI_CODEX,
  LIVE_PROVIDER_OPENROUTER,LIVE_PROVIDER_ANTHROPIC},.valid=true,.received_us=100,.flags=LIVE_FLAG_MEASURED,.level=level};
 return s;
}
static void settle(home_ui*s){for(int k=0;k<90;k++){s->input.scene.time+=.066f;home_tile_bubbles(s,p);}}
/* Home: every changed pixel lies on the Sparkles page's columns, wherever the page is during a swipe, over many frames. */
static void confined_to_tile(void){
 const int drags[]={0,-60,-200,-300,40,-367};
 unsigned total=0;
 home_ui w=busy(0,0,1.f,2);settle(&w);float t=w.input.scene.time;
 for(unsigned d=0;d<sizeof drags/sizeof*drags;d++)for(int f=0;f<60;f++){
  t+=.066f;home_ui s=busy(0,drags[d],t,2);fill();home_tile_bubbles(&s,p);
  for(int y=0;y<448;y++)for(int x=0;x<368;x++){
   if(p[y*368+x]==SENTINEL)continue;total++;
   assert(x>=drags[d]&&x<drags[d]+368);
  }
 }
 assert(total>0);
 /* Ask/Sensor/Settings tile showing (no swipe): nothing drawn, and no forced repaint. */
 for(int k=1;k<HOME_TILES;k++){
  home_ui a=busy(k,0,t,5),b=busy(k,0,t+.5f,5);fill();home_tile_bubbles(&a,p);assert(changed()==0);
  assert(home_visual_equal(&a,&b));
 }
 /* Sparkles tile showing: the bubbles rise, so the page repaints. */
 {home_ui a=busy(0,0,1.f,3),b=busy(0,0,1.5f,3);assert(!home_visual_equal(&a,&b));}
}
/* One bubble per open session, the very ones of the Deep page: opening the tile finds them where they were. */
static void same_bubbles(void){
 for(int hours=0;hours<24;hours+=5)for(unsigned n=0;n<=4;n+=2){   /* after an hour awake opening the page sets the clock back */
  home_ui s=busy(0,0,40.f+n*20+hours*3600,2);s.live.count=(uint16_t)n;s.live.idle[1]=true;settle(&s);
  unsigned open=0;for(unsigned i=0;i<sp_deep_n;i++)open+=sp_deep_b[i].gone<0;
  assert(open==n);fill();home_tile_bubbles(&s,p);assert(n?changed()>0:changed()==0);
  if(!n)continue;
  float x[4],y[4];for(unsigned i=0;i<n;i++){x[i]=sp_deep_b[i].x;y[i]=sp_deep_b[i].y;}
  s.page=SPARKLES;home_sparkle_entry(&s);s.input.scene.time+=.033f;static uint16_t page[SPARKLES_PIXELS];assert(home_render(&s,page,SPARKLES_PIXELS));
  for(unsigned i=0;i<n;i++)assert(sp_deep_b[i].gone<0&&fabsf(sp_deep_b[i].x-x[i])<6&&fabsf(sp_deep_b[i].y-y[i])<6);
 }
 /* the session switch off: no bubbles on the tile either */
 home_ui s=busy(0,0,200.f,2);s.session_off=true;fill();home_tile_bubbles(&s,p);assert(changed()==0);
}
/* Battery: once the last bubble has popped Home is still again, however the sessions went away. */
static int repaints(home_ui*s,int n){
 int r=0;
 for(int k=0;k<n;k++){home_ui b=*s;home_sample(s,s->input.stamp_us+33000,false,0,0);s->live_now_us=s->input.stamp_us;
  if(!home_visual_equal(s,&b)){r++;assert(home_render(s,p,SPARKLES_PIXELS));}}
 return r;
}
/* The scene keeps its pace whatever its clock reads: a minute of 10 ms steps is a minute. The clock goes back once at most,
 * after a day, and by whole rounds of the Sea (sparkles_clock_test.c). */
static void clock_keeps_pace(void){
 const float from[]={0,1000,86300,86370,131072,262144,345600,1048576,2097152};
 for(unsigned i=0;i<sizeof from/sizeof*from;i++){
  sparkles_state s={.time=from[i]};float last=s.time,passed=0;int back=0;
  for(int k=0;k<6000;k++){
   sparkles_advance(&s,.01f,0,0,0);float d=s.time-last;last=s.time;
   if(d<0&&d<-SP_CLOCK_ROUND/2){back++;d+=roundf(-d/SP_CLOCK_ROUND)*SP_CLOCK_ROUND;}
   assert(d>(back?-.3f:-.0001f)&&d<.3f);passed+=d;
  }
  assert(fabsf(passed-60)<.3f&&back==(from[i]>SP_CLOCK_DAY-120)&&s.time<SP_CLOCK_DAY);
 }
}
/* The tiles are whole pages: a resting finger or a landing swipe changes nothing on them and asks for no repaint. */
static void press_is_seen(void){
 static uint16_t rest[SPARKLES_PIXELS];
 for(int tile=0;tile<HOME_TILES;tile++)for(int k=-1;k<=1;k+=2){
  home_ui a=busy(tile,0,3.f,0);a.live.count=0;home_ui b=a;b.tile_pop=.06f*k;
  assert(home_visual_equal(&a,&b));
  assert(home_render(&a,rest,SPARKLES_PIXELS)&&home_render(&b,p,SPARKLES_PIXELS));
  assert(!memcmp(p,rest,sizeof rest));
 }
}
/* A tile that never moves of itself (not the water, and not Kotaro, who lives on the Ask tile). */
static int quiet_tile(void){for(int i=0;i<HOME_TILES;i++)if(home_tiles[i].icon==TILE_ICON_SETTINGS)return i;return 0;}
static void still_again(void){
 for(int how=0;how<6;how++){   /* 5: like 0, after four days awake, where a float clock would no longer take 10 ms steps */
  home_ui s=busy(0,0,how==5?345600.f:500.f+100*how,2);s.connected=s.saved=true;s.pair.state=PAIR_ENROLLED_UNPAIRED;s.pair.live_http=200;s.pair.live_ok=true;
  s.phone.st.valid=true;s.phone.st.state=PH_AUTHORIZED;s.phone.st.flags=PHONE_FLAG_REQUIRED;s.input.stamp_us=1000000;s.live.received_us=s.live_now_us=1000000;
  assert(repaints(&s,60)==60&&sp_deep_n==s.live.count);
  if(how==0||how==5){s.live.count=0;s.live.received_us+=900000000;}     /* the last session closed */
  if(how==1)s.live.received_us=s.live_now_us-LIVE_TTL_US;        /* the feed went stale */
  if(how==2)s.session_off=true;                                  /* switched off in Settings */
  if(how==3){s.live.count=0;s.live.received_us+=900000000;s.tile=quiet_tile();assert(repaints(&s,60)==0);s.tile=0;}   /* while another tile showed */
  if(how==4){s.page=SPARKLES;home_sparkle_entry(&s);assert(home_render(&s,p,SPARKLES_PIXELS));s.live.count=0;s.live.received_us+=900000000;s.page=HOME;}
  repaints(&s,20);assert(repaints(&s,200)==0&&sp_deep_n==0);
 }
}
/* A full roster, whatever its ids look like: canaries either side of the frame, nothing on Settings, and once the feed is
 * stale the bubbles pop and are gone. */
static void full_roster(void){
 uint16_t*allocation=calloc(SPARKLES_PIXELS+2,sizeof*allocation);assert(allocation);uint16_t*o=allocation+1;allocation[0]=allocation[SPARKLES_PIXELS+1]=0xbeef;
 for(unsigned kind=0;kind<3;kind++){
  home_ui s=busy(0,0,3.f+kind*50,2);s.live.count=LIVE_MAX;
  for(unsigned i=0;i<LIVE_MAX;i++)s.live.ids[i]=kind==0?(uint64_t)i+1:kind==1?((uint64_t)i+1)<<32:UINT64_MAX-LIVE_MAX+1+i;
  for(int k=0;k<60;k++){s.input.scene.time+=.066f;memset(o,0,SPARKLES_PIXELS*sizeof*o);home_tile_bubbles(&s,o);}   /* they need a few frames to rise into view */
  unsigned lit=0;for(int i=0;i<SPARKLES_PIXELS;i++)lit+=o[i]!=0;
  assert(lit>0);
  s.page=SETTINGS;memset(o,0,SPARKLES_PIXELS*sizeof*o);home_tile_bubbles(&s,o);for(int i=0;i<SPARKLES_PIXELS;i++)assert(o[i]==0);
  s.page=HOME;s.live_now_us=100+LIVE_TTL_US;
  for(int k=0;k<12;k++){s.input.scene.time+=.066f;memset(o,0,SPARKLES_PIXELS*sizeof*o);home_tile_bubbles(&s,o);}
  for(int i=0;i<SPARKLES_PIXELS;i++)assert(o[i]==0);
  assert(allocation[0]==0xbeef&&allocation[SPARKLES_PIXELS+1]==0xbeef);
 }
 free(allocation);
}
int main(void){
 confined_to_tile();same_bubbles();still_again();clock_keeps_pace();press_is_seen();full_roster();
 puts("Sessions: the tile shows the Deep page's bubbles at its places, only on its page, still again without them; full rosters stay in the frame: PASS");
}
