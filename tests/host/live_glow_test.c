/* Open sessions on Home and on the Sea / Sunset styles. Home: the Sparkles tile shows the bubbles of the Deep page it
 * opens, one per session, only inside its glass; another tile showing = nothing drawn (and no repaint). Sea and
 * Sunset: a soft glow per session in its provider colour, each wandering on its own path. */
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
static void settle(home_ui*s){for(int k=0;k<90;k++){s->input.scene.time+=.066f;home_live_overlay(s,p);}}
/* Home: every changed pixel lies inside the Sparkles glass, wherever the tile is during a swipe and however large
 * its icon is, over many frames. */
static void confined_to_tile(void){
 const int drags[]={0,-60,-200,-300,40};const float pops[]={0,-.07f,.07f};
 unsigned total=0;
 home_ui w=busy(0,0,1.f,2);settle(&w);float t=w.input.scene.time;
 for(unsigned d=0;d<sizeof drags/sizeof*drags;d++)for(int f=0;f<60;f++){
  t+=.066f;home_ui s=busy(0,drags[d],t,2);s.tile_pop=drags[d]?0:pops[f%3];fill();home_live_overlay(&s,p);
  home_icon_pose q=home_icon_pose_at(drags[d],s.tile_pop);
  for(int y=0;y<448;y++)for(int x=0;x<368;x++){
   if(p[y*368+x]==SENTINEL)continue;total++;
   assert(home_icon_inside(x,y,&q));  /* inside the glass body (3 px in from the rim) */
  }
 }
 assert(total>0);
 /* Ask/Sensor/Settings tile showing (no swipe): nothing drawn, and no forced repaint. */
 for(int k=1;k<HOME_TILES;k++){
  home_ui a=busy(k,0,t,5),b=busy(k,0,t+.5f,5);fill();home_live_overlay(&a,p);assert(changed()==0);
  assert(home_visual_equal(&a,&b));
 }
 /* Sparkles tile showing: the bubbles rise, so the page repaints. */
 {home_ui a=busy(0,0,1.f,3),b=busy(0,0,1.5f,3);assert(!home_visual_equal(&a,&b));}
}
/* One bubble per open session, the very ones of the Deep page: opening the tile finds them where they were. */
static void same_bubbles(void){
 for(unsigned n=0;n<=4;n+=2){
  home_ui s=busy(0,0,40.f+n*20,2);s.live.count=(uint16_t)n;s.live.idle[1]=true;settle(&s);
  unsigned open=0;for(unsigned i=0;i<sp_deep_n;i++)open+=sp_deep_b[i].gone<0;
  assert(open==n);fill();home_live_overlay(&s,p);assert(n?changed()>0:changed()==0);
  if(!n)continue;
  float x[4],y[4];for(unsigned i=0;i<n;i++){x[i]=sp_deep_b[i].x;y[i]=sp_deep_b[i].y;}
  s.page=SPARKLES;home_sparkle_entry(&s);s.input.scene.time+=.033f;static uint16_t page[SPARKLES_PIXELS];assert(home_render(&s,page,SPARKLES_PIXELS));
  for(unsigned i=0;i<n;i++)assert(sp_deep_b[i].gone<0&&fabsf(sp_deep_b[i].x-x[i])<6&&fabsf(sp_deep_b[i].y-y[i])<6);
 }
 /* the session switch off: no bubbles on the tile either */
 home_ui s=busy(0,0,200.f,2);s.session_off=true;fill();home_live_overlay(&s,p);assert(changed()==0);
}
/* Battery: once the last bubble has popped Home is still again, however the sessions went away. */
static int repaints(home_ui*s,int n){
 int r=0;
 for(int k=0;k<n;k++){home_ui b=*s;home_sample(s,s->input.stamp_us+33000,false,0,0);s->live_now_us=s->input.stamp_us;
  if(!home_visual_equal(s,&b)){r++;assert(home_render(s,p,SPARKLES_PIXELS));}}
 return r;
}
/* The scene keeps its pace for weeks: a minute of 10 ms steps is a minute, and time never runs back. */
static void clock_keeps_pace(void){
 const float from[]={0,1000,131072,262144,345600,1048576,2097152};
 for(unsigned i=0;i<sizeof from/sizeof*from;i++){
  sparkles_state s={.time=from[i]};float last=s.time;
  for(int k=0;k<6000;k++){sparkles_advance(&s,.01f,0,0,0);assert(s.time>=last);last=s.time;}
  assert(fabsf(s.time-from[i]-60)<.3f);
 }
}
/* A pressed icon and a landing one look different from one at rest, and Home repaints for them. */
static void press_is_seen(void){
 static uint16_t rest[SPARKLES_PIXELS];
 for(int tile=0;tile<HOME_TILES;tile++)for(int k=-1;k<=1;k+=2){
  home_ui a=busy(tile,0,3.f,0);a.live.count=0;home_ui b=a;b.tile_pop=.06f*k;
  assert(!home_visual_equal(&a,&b)&&home_visual_equal(&a,&a));
  assert(home_render(&a,rest,SPARKLES_PIXELS)&&home_render(&b,p,SPARKLES_PIXELS));
  int n=0;for(int i=0;i<SPARKLES_PIXELS;i++)n+=p[i]!=rest[i];
  assert(n>2000);
 }
}
static void still_again(void){
 for(int how=0;how<6;how++){   /* 5: like 0, after four days awake, where a float clock would no longer take 10 ms steps */
  home_ui s=busy(0,0,how==5?345600.f:500.f+100*how,2);s.connected=s.saved=true;s.pair.state=PAIR_ENROLLED_UNPAIRED;s.pair.live_http=200;s.pair.live_ok=true;
  s.phone.st.valid=true;s.phone.st.state=PH_AUTHORIZED;s.phone.st.flags=PHONE_FLAG_REQUIRED;s.input.stamp_us=1000000;s.live.received_us=s.live_now_us=1000000;
  assert(repaints(&s,60)==60&&sp_deep_n==s.live.count);
  if(how==0||how==5){s.live.count=0;s.live.received_us+=900000000;}     /* the last session closed */
  if(how==1)s.live.received_us=s.live_now_us-LIVE_TTL_US;        /* the feed went stale */
  if(how==2)s.session_off=true;                                  /* switched off in Settings */
  if(how==3){s.live.count=0;s.live.received_us+=900000000;s.tile=1;assert(repaints(&s,60)==0);s.tile=0;}   /* while another tile showed */
  if(how==4){s.page=SPARKLES;home_sparkle_entry(&s);assert(home_render(&s,p,SPARKLES_PIXELS));s.live.count=0;s.live.received_us+=900000000;s.page=HOME;}
  repaints(&s,20);assert(repaints(&s,200)==0&&sp_deep_n==0);
 }
}
/* Each session wanders on its own path around the page (not a fixed dot with a 3 px wobble). */
static void wanders_per_session(void){
 home_ui s=busy(0,0,0,2);s.page=SPARKLES;
 float lo[4][2],hi[4][2];home_point pt[LIVE_MAX];
 for(int i=0;i<4;i++){lo[i][0]=lo[i][1]=1e9f;hi[i][0]=hi[i][1]=-1e9f;}
 for(int f=0;f<400;f++){
  s.input.scene.time=f*.1f;home_live_glow_layout(&s,pt);
  for(int i=0;i<4;i++){
   lo[i][0]=fminf(lo[i][0],pt[i].x);hi[i][0]=fmaxf(hi[i][0],pt[i].x);
   lo[i][1]=fminf(lo[i][1],pt[i].y);hi[i][1]=fmaxf(hi[i][1],pt[i].y);
   assert(pt[i].x>=0&&pt[i].x<368&&pt[i].y>=0&&pt[i].y<448);
  }
 }
 for(int i=0;i<4;i++){
  printf("session %d roams %.0f x %.0f px\n",i,hi[i][0]-lo[i][0],hi[i][1]-lo[i][1]);
  assert(hi[i][0]-lo[i][0]>=180&&hi[i][1]-lo[i][1]>=180);   /* covers most of the page */
 }
 /* Different sessions are on different paths at the same moment; the same roster is deterministic. */
 s.input.scene.time=7.3f;home_live_glow_layout(&s,pt);home_point again[LIVE_MAX];home_live_glow_layout(&s,again);
 assert(!memcmp(pt,again,4*sizeof*pt));
 for(int i=0;i<4;i++)for(int j=0;j<i;j++)assert(fabsf(pt[i].x-pt[j].x)+fabsf(pt[i].y-pt[j].y)>1.f);
}
/* Soft glow in the provider colour: many graded pixels (not a flat disc), and the lit pixels' hue
 * follows the provider (Anthropic coral: red-dominant; Codex green-dominant; OpenRouter blue > green). */
static void provider_glow(void){
 const uint8_t prov[]={LIVE_PROVIDER_ANTHROPIC,LIVE_PROVIDER_OPENAI_CODEX,LIVE_PROVIDER_OPENROUTER};
 for(unsigned k=0;k<3;k++){
  home_ui s={.page=SPARKLES,.live_now_us=100};s.input.scene.time=2.f;
  s.live=(live_state){.count=1,.ids={77},.providers={prov[k]},.valid=true,.received_us=100,.flags=LIVE_FLAG_MEASURED,.level=3};
  memset(p,0,sizeof p);home_live_overlay(&s,p);
  double r=0,g=0,b=0;unsigned lit=0,shades=0;static uint8_t seen[65536];memset(seen,0,sizeof seen);
  for(int i=0;i<SPARKLES_PIXELS;i++)if(p[i]){lit++;r+=(p[i]>>11)*8;g+=((p[i]>>5)&63)*4;b+=(p[i]&31)*8;if(!seen[p[i]]){seen[p[i]]=1;shades++;}}
  printf("provider %u: lit %u shades %u avg rgb %.0f %.0f %.0f\n",prov[k],lit,shades,r/lit,g/lit,b/lit);
  assert(lit>=300&&shades>=12);
  if(k==0)assert(r>g&&r>b);
  if(k==1)assert(g>r&&g>b);
  if(k==2)assert(b>g&&r>g);
 }
}
int main(void){
 confined_to_tile();same_bubbles();still_again();clock_keeps_pace();press_is_seen();wanders_per_session();provider_glow();
 puts("Sessions: the tile shows the Deep page's bubbles, only inside its glass; glows wander per session in the provider colour: PASS");
}
