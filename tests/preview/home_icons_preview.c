/* Home tiles (home_icons.h): host simulation of the real renderer, NOT photos of the panel.
 *   cc -O1 -Idevices/waveshare-esp32-s3-touch-amoled-1-8-v2/firmware/main -Iplugins/hermes/firmware -Iplugins/home_assistant/firmware \
 *      tests/preview/home_icons_preview.c devices/waveshare-esp32-s3-touch-amoled-1-8-v2/firmware/components/qrcodegen/qrcodegen.c -lm -o build/home_icons_preview
 *   build/home_icons_preview OUT_DIR
 * Writes P6 PPMs to OUT_DIR:
 *   tiles-<light|dark>-<accent>-<tile>.ppm  every tile in each theme (accent 0, and every accent for the Settings tile),
 *   closed-<light|dark>-<tile>.ppm / loading-<light|dark>-<tile>.ppm  every tile closed (signed out) and loading (joining Wi-Fi),
 *   swipe-<n>.ppm  frames of one swipe from the Sparkles tile to the Ask tile (real touch path, board cache). */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "home_render.h"
static const char*dir;
static void save(const uint16_t*p,const char*name){
 char path[512];snprintf(path,sizeof path,"%s/%s.ppm",dir,name);
 FILE*f=fopen(path,"wb");if(!f){perror(path);exit(1);}
 fprintf(f,"P6\n368 448\n255\n");
 for(int i=0;i<SPARKLES_PIXELS;i++){unsigned v=p[i];fputc((v>>11)*255/31,f);fputc(((v>>5)&63)*255/63,f);fputc((v&31)*255/31,f);}
 fclose(f);puts(path);
}
static void working(home_ui*s){
 memset(s,0,sizeof *s);s->connected=s->saved=true;s->pair.state=PAIR_ENROLLED_UNPAIRED;
 pair_live_result(&s->pair,200,1);s->phone.st.valid=true;s->phone.st.state=PH_AUTHORIZED;s->phone.st.flags=PHONE_FLAG_REQUIRED;
#if WAVESHARE_AI_PROVIDER_HOME_ASSISTANT
 s->phone_ha.st=s->phone.st;
#endif
}
/* Fictional open sessions (3 working, 2 idle): their bubbles rise in the Sparkles tile. Runs them in, so none is
 * still entering from below. */
static void sessions(home_ui*s){
 s->live.valid=true;s->live.count=5;s->live.idle_count=2;s->live.level=2;
 for(int i=0;i<5;i++){s->live.ids[i]=(uint64_t)(i+1)*0x1234567ull+77;s->live.idle[i]=i>=3;}
 static uint16_t scratch[SPARKLES_PIXELS];
 for(int k=0;k<80;k++){s->input.scene.time+=.066f;s->live_now_us=s->live.received_us=(int64_t)(s->input.scene.time*1e6f)+1;assert(home_render(s,scratch,SPARKLES_PIXELS));}
}
static uint16_t frame[SPARKLES_PIXELS];
int main(int argc,char**argv){
 dir=argc>1?argv[1]:".";
 static home_ui s;
 for(int mode=0;mode<2;mode++)for(int tile=0;tile<HOME_TILES;tile++){
  working(&s);s.tile=tile;s.theme_mode=(uint8_t)mode;
  for(int a=0;a<THEME_ACCENTS;a++){
   if(a&&home_tiles[tile].icon!=TILE_ICON_SETTINGS)continue;
   if(tile==home_tile_index(SPARKLES)&&!a)sessions(&s);
   s.accent=(uint8_t)a;assert(home_render(&s,frame,SPARKLES_PIXELS));
   char n[64];snprintf(n,sizeof n,"tiles-%s-%d-%d",mode?"dark":"light",a,tile);save(frame,n);
  }
 }
 for(int mode=0;mode<2;mode++)for(int tile=0;tile<HOME_TILES;tile++){
  char n[64];
  working(&s);s.theme_mode=(uint8_t)mode;s.tile=tile;s.phone.st.state=PH_NONE;  /* closed: sign in */
#if WAVESHARE_AI_PROVIDER_HOME_ASSISTANT
  s.phone_ha.st.state=PH_NONE;
#endif
  assert(home_render(&s,frame,SPARKLES_PIXELS));snprintf(n,sizeof n,"closed-%s-%d",mode?"dark":"light",tile);save(frame,n);
  working(&s);s.theme_mode=(uint8_t)mode;s.tile=tile;s.pair.live_http=0;s.pair.live_ok=0;s.input.scene.time=1.7f;
  s.connected=false;s.saved=true;  /* joining Wi-Fi: loading */
  assert(home_render(&s,frame,SPARKLES_PIXELS));snprintf(n,sizeof n,"loading-%s-%d",mode?"dark":"light",tile);save(frame,n);
 }
 /* One swipe, Sparkles -> Ask, through the touch path and the cache: rest, three frames of the drag
  * (10 px per 10 ms sample), then the settle after the lift (a frame per 16 ms sample, nothing is
  * skipped). swipe-0 .. swipe-5. */
 working(&s);s.theme_mode=THEME_LIGHT;s.accent=1;s.tile=0;sessions(&s);
 int64_t t=s.live_now_us;int n=0;s.input.stamp_us=t;
 home_sample(&s,t,false,0,0);assert(home_render(&s,frame,SPARKLES_PIXELS));save(frame,"swipe-0");n=1;
 while(home_icons_still(&s,frame)>=0){}
 home_sample(&s,t+=10000,true,340,220);
 for(int k=1;k<=30;k++){
  home_sample(&s,t+=10000,true,340-k*10,220);
  if(k==8||k==17||k==28){assert(home_render(&s,frame,SPARKLES_PIXELS));char nm[32];snprintf(nm,sizeof nm,"swipe-%d",n++);save(frame,nm);}
 }
 for(int k=1;k<=40;k++){
  home_sample(&s,t+=16000,false,0,0);
  if(k==3||k==40){assert(home_render(&s,frame,SPARKLES_PIXELS));char nm[32];snprintf(nm,sizeof nm,"swipe-%d",n++);save(frame,nm);}
 }
 assert(n==6);
 return 0;
}
