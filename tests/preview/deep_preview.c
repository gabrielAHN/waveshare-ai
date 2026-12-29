/* HOST RENDER ONLY: Sparkles style Deep through the firmware's own page renderer, fictional sessions.
 *   deep_preview OUT_DIR WORKING IDLE FRAMES [tap|hold|drag]
 * writes f000.ppm ... at 15 fps after 4 s of settling. With a gesture the finger goes down at frame 3 (through the
 * real touch sampler): tap = 60 ms, hold = 1.2 s in place, drag = 0.8 s up and across. */
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include "home_render.h"
static uint16_t px[SPARKLES_PIXELS];
int main(int argc,char**argv){
 if(argc<5){fprintf(stderr,"usage: deep_preview OUT_DIR WORKING IDLE FRAMES [tap|hold|drag]\n");return 2;}
 int working=atoi(argv[2]),idle=atoi(argv[3]),frames=atoi(argv[4]);assert(working>=0&&idle>=0&&working+idle<=LIVE_MAX);
 char gesture=argc>5?argv[5][0]:0;int down_ms=gesture=='t'?60:(gesture=='h'?1200:(gesture=='d'?800:0));
 static home_ui s;s.page=SPARKLES;home_sparkle_entry(&s);
 s.live.valid=true;s.live.count=(uint16_t)(working+idle);s.live.idle_count=(uint16_t)idle;s.live.level=working?2:0;
 for(int i=0;i<working+idle;i++){s.live.ids[i]=(uint64_t)(i+1)*0x1234567ull+77;s.live.idle[i]=i>=working;}
 int64_t t=1000000;s.input.stamp_us=t;s.input.scene.time=10.f;
 for(int f=-60;f<frames;f++){
  for(int k=0;k<7;k++){   /* the touch poller runs at about 100 Hz between two frames */
   t+=9524;int ms=(int)((f-3)*66.667f+k*9.5f);bool down=gesture&&ms>=0&&ms<down_ms;
   int x=gesture=='d'?90+ms*200/800:184,y=gesture=='d'?330-ms*140/800:300;
   direct_sample(&s.input,t,down,down?(unsigned)x:0,down?(unsigned)y:0);
  }
  s.live_now_us=s.live.received_us=t;
  assert(home_render(&s,px,SPARKLES_PIXELS));if(f<0)continue;
  char path[512];snprintf(path,sizeof path,"%s/f%03d.ppm",argv[1],f);FILE*o=fopen(path,"wb");assert(o);
  fprintf(o,"P6\n368 448\n255\n");
  for(int i=0;i<SPARKLES_PIXELS;i++){fputc((px[i]>>11)*255/31,o);fputc(((px[i]>>5)&63)*255/63,o);fputc((px[i]&31)*255/31,o);}
  fclose(o);
 }
 return 0;
}
