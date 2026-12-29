/* Sparkles swipe styles (HOST SIMULATION ONLY): a quick left/right flick on the Sparkles page steps
 * between Sea and Deep, either way (Deep has its own suite, sparkle_deep_test). Sea (style 0, zero-init) is the
 * original renderer.
 *   build/host-tests/sparkle_style_test [OUT_DIR]   also writes one PPM per style (+ crossfade, label). */
#include <assert.h>
#include <stdio.h>
#include "home_render.h"
static int64_t now;
static void sample(home_ui*s,bool down,int x,int y){home_sample(s,now+=10000,down,x,y);}
static void flick(home_ui*s,int dir,int steps){ /* dir -1 = finger moves left */
 for(int k=0;k<=steps;k++)sample(s,true,184-dir*75+dir*150*k/steps,220);
 sample(s,false,184+dir*75,220);
}
static uint16_t px[SPARKLES_PIXELS];
static void rgb(uint16_t p,int*r,int*g,int*b){*r=((p>>11)&31)*255/31;*g=((p>>5)&63)*255/63;*b=(p&31)*255/31;}
static void mean_rows(int y0,int y1,int*r,int*g,int*b){long R=0,G=0,B=0,n=0;
 for(int y=y0;y<y1;y++)for(int x=8;x<SPARKLES_W-8;x++){int a,c,d;rgb(px[y*SPARKLES_W+x],&a,&c,&d);R+=a;G+=c;B+=d;n++;}
 *r=(int)(R/n);*g=(int)(G/n);*b=(int)(B/n);}
static void mean(int*r,int*g,int*b){mean_rows(0,SPARKLES_H,r,g,b);}
static void save(const char*dir,const char*name){
 if(!dir)return;char path[256];snprintf(path,sizeof path,"%s/%s.ppm",dir,name);FILE*f=fopen(path,"wb");assert(f);
 fprintf(f,"P6\n368 448\n255\n");for(int i=0;i<SPARKLES_PIXELS;i++){int r,g,b;rgb(px[i],&r,&g,&b);fputc(r,f);fputc(g,f);fputc(b,f);}fclose(f);
}
/* Render one style, settled (after the crossfade), busy ambient field (density step 4). */
static void render_style(int style,float t){
 sparkles_state s={.time=t,.density=4,.usage=SP_USAGE_DEFAULT,.style=style,.style_from=style};
 sp_direct_water_time=-1;assert(sparkles_render_direct(&s,px,SPARKLES_PIXELS));
}
int main(int argc,char**argv){
 const char*dir=argc>1?argv[1]:NULL;
 assert(SP_STYLES==2&&SP_DEEP==1&&SP_STYLE_OPEN==SP_DEEP);
 /* --- gestures: 2 styles, either direction goes to the other one --- */
 home_ui s={0};s.page=SPARKLES;s.session_off=false;/* calm: touch only */
 sample(&s,false,0,0);assert(s.input.scene.style==SP_DEEP);                     /* the page opens on Deep */
 flick(&s,-1,8);assert(s.page==SPARKLES&&s.input.scene.style==0&&s.input.scene.style_from==SP_DEEP);  /* wraps forward */
 flick(&s,-1,8);assert(s.input.scene.style==SP_DEEP&&s.input.scene.style_from==0);
 flick(&s,1,8);assert(s.input.scene.style==0);                                  /* right = previous */
 flick(&s,1,8);assert(s.input.scene.style==SP_DEEP);                            /* wraps back */
 /* not a flick: slow horizontal drag (drawing), vertical drags, short moves */
 flick(&s,-1,60);assert(s.input.scene.style==1);  /* 600 ms: a drag, not a flick */
 for(int k=0;k<=8;k++)sample(&s,true,184,120+20*k);sample(&s,false,184,280);assert(s.input.scene.style==1);
 for(int k=0;k<=8;k++)sample(&s,true,184+5*k,220);sample(&s,false,224,220);assert(s.input.scene.style==1);
 /* the Home pull still goes Home and never changes the style */
 for(int k=0;k<=8;k++)sample(&s,true,100+2*k,440-27*k);sample(&s,false,0,0);assert(s.page==HOME&&s.input.scene.style==1);
 /* on Home a flick changes the TILE, not the style */
 now+=400000;sample(&s,false,0,0);int tile=s.tile;flick(&s,-1,8);assert(s.page==HOME&&s.tile!=tile&&s.input.scene.style==1);
 /* the flick itself still sparkles (it is a touch on the Sparkles page) */
 s.page=SPARKLES;float st=s.input.scene.strength;flick(&s,-1,8);assert(s.input.scene.strength>st||s.input.scene.strength>.5f);
 assert(s.input.scene.style==0);  /* back on the page it opened on Deep (sparkle_default_test), the flick picked Sea */
 /* --- label: name + 2 dots for SPARKLE_LABEL_S after a swipe --- */
 assert(home_sparkle_label_on(&s));
 assert(!strcmp(sparkle_style_name(0),"Sea")&&!strcmp(sparkle_style_name(1),"Deep")&&!strcmp(sparkle_style_name(7),"Deep"));
 home_ui q=s;q.input.scene.time=s.input.scene.style_at+SPARKLE_LABEL_S+.01f;assert(!home_sparkle_label_on(&q));
 home_ui z={0};z.page=SPARKLES;assert(!home_sparkle_label_on(&z));   /* boot: no label */
 /* --- rendering --- */
 static const char*names[SP_STYLES]={"0-sea","1-deep"};
 for(int k=0;k<SP_STYLES;k++){render_style(k,7.3f);int r,g,b;mean(&r,&g,&b);save(dir,names[k]);
  printf("style %s mean=%d,%d,%d\n",sparkle_style_name(k),r,g,b);}
 /* Sea is still the original: identical to a state that never had a style */
 {sparkles_state a={.time=4.1f,.density=3},b=a;uint16_t*o=malloc(SPARKLES_PIXELS*2);assert(o);
  sp_direct_water_time=-1;sparkles_render_direct(&a,px,SPARKLES_PIXELS);memcpy(o,px,sizeof px);
  b.style=0;b.style_from=0;b.style_at=3.f;sp_direct_water_time=-1;sparkles_render_direct(&b,px,SPARKLES_PIXELS);
  assert(!memcmp(o,px,sizeof px));free(o);}
 /* crossfade: halfway through, the water sits between light Sea and dark Deep, both ways */
 for(int to=0;to<SP_STYLES;to++){int a[3],b[3],m[3];render_style(!to,10.f);mean(&a[0],&a[1],&a[2]);render_style(to,10.f);mean(&b[0],&b[1],&b[2]);
  sparkles_state c={.time=10.f,.density=4,.style=to,.style_from=!to,.style_at=10.f-SP_STYLE_FADE/2};
  sp_direct_water_time=-1;assert(sparkles_render_direct(&c,px,SPARKLES_PIXELS));mean(&m[0],&m[1],&m[2]);save(dir,to?"2-sea-to-deep":"3-deep-to-sea");
  printf("crossfade to %s: from=%d,%d,%d mid=%d,%d,%d to=%d,%d,%d\n",sparkle_style_name(to),a[0],a[1],a[2],m[0],m[1],m[2],b[0],b[1],b[2]);
  for(int k=0;k<3;k++){float way=(float)(m[k]-a[k])/(b[k]-a[k]);assert(abs(b[k]-a[k])>40&&way>.2f&&way<.8f);}
  assert(sp_style_mix(&c,10.f-SP_STYLE_FADE/2)==0&&sp_style_mix(&c,10.f+SP_STYLE_FADE)==256);}
 /* label pixels over the page right after the swipe */
 {home_ui v={0};v.page=SPARKLES;v.session_off=false;v.input.scene.time=5;home_sparkle_style(&v,1);assert(v.input.scene.style==1);v.input.scene.time=5.2f;
  assert(home_render(&v,px,SPARKLES_PIXELS));save(dir,"4-label");
  int white=0;for(int y=44;y<104;y++)for(int x=100;x<268;x++){int r,g,b;rgb(px[y*368+x],&r,&g,&b);white+=r>240&&g>240&&b>240;}
  assert(white>150);}
 /* FULL SCREEN: the animation reaches every edge (no pale printed-paper frame around it): the outer
  * 2 px ring has the same colour as the ring just inside it (8..12 px), for Sea (Deep fades to black at the floor by design). */
 {sparkles_state c={.time=6.f,.quiet=1};
  sp_direct_water_time=-1;sparkles_render_direct(&c,px,SPARKLES_PIXELS);
  long o[3]={0},in[3]={0},no=0,ni=0;
  for(int y=0;y<SPARKLES_H;y++)for(int x=0;x<SPARKLES_W;x++){
   int e=x;if(SPARKLES_W-1-x<e)e=SPARKLES_W-1-x;if(y<e)e=y;if(SPARKLES_H-1-y<e)e=SPARKLES_H-1-y;
   if(e>=2&&(e<8||e>=12))continue;int r,g,b;rgb(px[y*SPARKLES_W+x],&r,&g,&b);
   if(e<2){o[0]+=r;o[1]+=g;o[2]+=b;no++;}else{in[0]+=r;in[1]+=g;in[2]+=b;ni++;}}
  int worst=0;for(int k=0;k<3;k++){int d=(int)labs(o[k]/no-in[k]/ni);if(d>worst)worst=d;}
  printf("edge vs inside max channel diff=%d\n",worst);assert(worst<=10);}
 puts("sparkle swipe styles: flick steps between Sea and Deep both ways, crossfade, label, full screen: PASS");
 return 0;
}
