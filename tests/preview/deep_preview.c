/* HOST RENDER ONLY: Sparkles style Deep through the firmware's own page renderer, fictional sessions.
 *   deep_preview OUT_DIR WORKING IDLE FRAMES   writes f000.ppm ... at 15 fps after 4 s of settling. */
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include "home_render.h"
static uint16_t px[SPARKLES_PIXELS];
int main(int argc,char**argv){
 if(argc<5){fprintf(stderr,"usage: deep_preview OUT_DIR WORKING IDLE FRAMES\n");return 2;}
 int working=atoi(argv[2]),idle=atoi(argv[3]),frames=atoi(argv[4]);assert(working>=0&&idle>=0&&working+idle<=LIVE_MAX);
 static home_ui s;s.page=SPARKLES;home_sparkle_entry(&s);
 s.live.valid=true;s.live.count=(uint16_t)(working+idle);s.live.idle_count=(uint16_t)idle;s.live.level=working?2:0;
 for(int i=0;i<working+idle;i++){s.live.ids[i]=(uint64_t)(i+1)*0x1234567ull+77;s.live.idle[i]=i>=working;}
 for(int f=-60;f<frames;f++){
  s.input.scene.time=10.f+(f+60)/15.f;s.live_now_us=s.live.received_us=1000000+(f+60)*66667ll;
  assert(home_render(&s,px,SPARKLES_PIXELS));if(f<0)continue;
  char path[512];snprintf(path,sizeof path,"%s/f%03d.ppm",argv[1],f);FILE*o=fopen(path,"wb");assert(o);
  fprintf(o,"P6\n368 448\n255\n");
  for(int i=0;i<SPARKLES_PIXELS;i++){fputc((px[i]>>11)*255/31,o);fputc(((px[i]>>5)&63)*255/63,o);fputc((px[i]&31)*255/31,o);}
  fclose(o);
 }
 return 0;
}
