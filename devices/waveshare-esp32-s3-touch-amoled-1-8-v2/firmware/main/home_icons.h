#pragma once
/* Home tile icons: one matching "glowing glass" set.
 *
 * Every icon is the same soft glass body (164 px rounded square, same centre) with a gentle glow round it,
 * a thin bright rim, a soft inner light, a gloss on top and a small ground shadow, and its own subject
 * inside: Sparkles = the sun seen up through water (light beams, a few bubbles), Ask = Kotaro (bot_art.h,
 * plain, no outfit), Sensor = a thermometer with air streams, Settings = a gear. A closed tile (Hermes
 * required and not ready) is the same glass in greys; a loading Ask tile keeps Kotaro dozing in colour.
 * Glass tints are per subject; the glow follows the accent (theme.h TA_FILL); Light and Dark have their
 * own glass. Gradients are painted in float and dithered (4x4 ordered) into RGB565, so they do not band.
 *
 * Cost. An icon is a 192 x 192 box (x 88.., y 108.. when the tile rests) painted over its flat tile paper.
 * Painting one costs about 20 whole cached frames (host timing, tests/perf/home_swipe_cost.c), so the owner keeps one finished box per
 * tile in PSRAM (home_icons_set_storage; HOME_TILES x 72 KB) and a frame only copies rows of it: a swipe
 * frame draws no vector art. A box is rebuilt only when its key changes (tile, state, theme, accent, paper,
 * and for a loading Ask tile the doze step), at the rest position of the frame being painted, before
 * the frame's own tiles are drawn over it. Without storage (allocation failed) the same icon is painted
 * straight into the frame at its swipe position: the same pixels, only slower.
 *
 * Motion. The icon moves at 0.8x of its tile (parallax; its x is kept even so every row copy is an aligned
 * 32-bit store) and softens toward the paper as it leaves the centre (home_icon_fade_level, 0..14 of 32).
 * Fade is a per-pixel mix with the flat paper, so the direct and the cached path agree to the bit. */
#include <math.h>
#include <stdbool.h>
#include <stdint.h>
#include <string.h>
#include "theme.h"
#include "soft_shapes.h"
#include "bot_art.h"
#include "tile_plugins.h"

#define HI_BOX 192          /* the icon box */
#define HI_X 88             /* its frame position while the tile rests */
#define HI_Y 108
#define HI_PX (HI_BOX*HI_BOX)
#define HI_CX 96.f          /* glass body centre in the box */
#define HI_CY 94.f
#define HI_HW 82.f          /* half size: 164 px square */
#define HI_R 46.f           /* corner radius */
#define HI_GLOW 13.f        /* glow reach beyond the body */
#define HI_BODY 164         /* the glass body's box inside the icon box */
#define HI_BODY_X 14
#define HI_BODY_Y 12
#define HI_FADE_MAX 14      /* of 32, a tile one page away */
enum {HI_ON,HI_LOADING,HI_OFF};
/* Steps per second of Kotaro's doze while the Ask tile loads. A step repaints the whole icon (80 to 150 ms on the
 * board) and "Joining Wi-Fi" can last for as long as the network is away, so this stays low. */
#define HI_DOZE_HZ 1.f
typedef struct {uint8_t kind,state,mode,accent;uint16_t step,paper;} home_icon_spec;
typedef struct {float r,g,b;} hi_rgb;
typedef struct {
 int kind;bool dark,grey;unsigned step;
 hi_rgb top,bot,glow,rim,shadow,light,accent;
 float glow_a,rim_a,shadow_a,gloss_a,inner_a,sat;
} hi_ctx;

static inline float hi_clamp01(float v){return v<0.f?0.f:(v>1.f?1.f:v);}
static inline float hi_smooth(float v){v=hi_clamp01(v);return v*v*(3.f-2.f*v);}
static inline hi_rgb hi_make(float r,float g,float b){hi_rgb c={r,g,b};return c;}
static inline hi_rgb hi_mix(hi_rgb a,hi_rgb b,float t){return hi_make(a.r+(b.r-a.r)*t,a.g+(b.g-a.g)*t,a.b+(b.b-a.b)*t);}
static inline hi_rgb hi_over(hi_rgb under,hi_rgb col,float a){return a<=0.f?under:hi_mix(under,col,a>1.f?1.f:a);}
/* A subject colour: its own hue, or grey in a closed tile. */
static inline hi_rgb hi_c(const hi_ctx*k,float r,float g,float b){
 hi_rgb c=hi_make(r,g,b);
 if(k->sat<1.f){float y=.30f*r+.59f*g+.11f*b;c=hi_mix(hi_make(y,y,y),c,k->sat);}
 return c;
}
static inline hi_rgb hi_unpack(uint16_t v){return hi_make((float)((v>>11)<<3),(float)(((v>>5)&63)<<2),(float)((v&31)<<3));}
static const uint8_t hi_bayer[16]={0,8,2,10,12,4,14,6,3,11,1,9,15,7,13,5};
/* t = 0..15 ordered-dither rank. Pixels that carry no layer keep their exact paper value. */
static inline uint16_t hi_pack(hi_rgb c,int t){
 float th=((float)t+.5f)*.5f;   /* 0..8 for the 5-bit channels, half of it for green */
 int r=(int)((c.r+th)*.125f),g=(int)((c.g+th*.5f)*.25f),b=(int)((c.b+th)*.125f);
 r=r<0?0:(r>31?31:r);g=g<0?0:(g>63?63:g);b=b<0?0:(b>31?31:b);
 return (uint16_t)((r<<11)|(g<<5)|b);
}
/* Rounded square: signed distance, < 0 inside. Only the four corners need a square root. */
static inline float hi_sd(float x,float y){
 float qx=fabsf(x)-(HI_HW-HI_R),qy=fabsf(y)-(HI_HW-HI_R);
 if(qx>0.f&&qy>0.f)return sqrtf(qx*qx+qy*qy)-HI_R;
 return (qx>qy?qx:qy)-HI_R;
}
static inline float hi_cap(float x,float y,float x0,float y0,float x1,float y1,float r){
 float px=x-x0,py=y-y0,bx=x1-x0,by=y1-y0,h=hi_clamp01((px*bx+py*by)/(bx*bx+by*by));
 float dx=px-bx*h,dy=py-by*h;return sqrtf(dx*dx+dy*dy)-r;
}
static inline float hi_smin(float a,float b,float k){float h=hi_clamp01(.5f+.5f*(b-a)/k);return b+(a-b)*h-k*h*(1.f-h);}

/* ---- the glass set: colours per subject, mode and state ---- */
static inline hi_ctx hi_ctx_of(const home_icon_spec*sp){
 static const uint8_t tint[4][2][6]={  /* Light top, Light bottom; Dark top, Dark bottom */
  {{150,222,236, 28,98,164},{50,126,160, 6,36,72}},     /* Sparkles: sea */
  {{224,214,255,162,146,232},{74,64,128, 26,20,58}},    /* Ask: lilac */
  {{152,228,204, 52,156,142},{40,112,98, 10,46,46}},    /* Sensor: mint */
  {{168,186,230, 78, 98,156},{92,104,136, 28,32,50}},   /* Settings: slate */
 };
 hi_ctx k;memset(&k,0,sizeof k);
 int kind=sp->kind<4?sp->kind:0,mode=theme_mode_clamp(sp->mode);bool dark=mode==THEME_DARK;
 theme_rgb ac=theme_rgb_of(mode,sp->accent,TA_FILL);
 k.kind=kind;k.dark=dark;k.step=sp->step;k.grey=sp->state==HI_OFF;
 k.accent=hi_make(ac.r,ac.g,ac.b);k.sat=k.grey?0.f:1.f;
 const uint8_t*t=tint[kind][dark?1:0];
 k.top=hi_make(t[0],t[1],t[2]);k.bot=hi_make(t[3],t[4],t[5]);
 if(k.grey){
  k.top=dark?hi_make(64,64,62):hi_make(206,206,203);k.bot=dark?hi_make(26,26,26):hi_make(152,152,149);
  k.glow=dark?hi_make(120,120,116):hi_make(255,255,255);k.glow_a=dark?.20f:.28f;
  k.rim=dark?hi_make(160,160,156):hi_make(255,255,255);k.rim_a=dark?.55f:.85f;
  k.light=dark?hi_make(150,150,146):hi_make(255,255,255);k.inner_a=dark?.18f:.28f;
 }else{
  k.glow=hi_mix(k.accent,hi_mix(k.top,k.bot,.5f),dark?.25f:.30f);k.glow_a=dark?.55f:.50f;
  k.rim=dark?hi_mix(k.accent,hi_make(255,255,255),.62f):hi_make(255,255,255);k.rim_a=dark?.85f:.92f;
  k.light=dark?hi_mix(k.accent,hi_make(255,255,255),.45f):hi_make(255,255,255);k.inner_a=dark?.34f:.30f;
 }
 k.gloss_a=dark?.15f:.34f;
 theme_rgb pr={(uint8_t)(((sp->paper>>11)&31)<<3),(uint8_t)(((sp->paper>>5)&63)<<2),(uint8_t)((sp->paper&31)<<3)};
 k.shadow=hi_mix(hi_make(pr.r,pr.g,pr.b),hi_make(62,44,36),.55f);k.shadow_a=dark?0.f:.50f;
 return k;
}

/* ---- subjects (coordinates relative to the body centre, y down; drawn on top of the glass tint) ---- */
static inline void hi_sea(const hi_ctx*k,float fx,float fy,hi_rgb*c){
 float dys=fy+44.f,rs2=fx*fx+dys*dys;
 if(rs2<74.f*74.f){float g=1.f-sqrtf(rs2)/74.f;*c=hi_over(*c,hi_c(k,255,238,176),g*g*.8f);}   /* the sun's glow */
 if(dys>4.f){                                                                                   /* light beams, fanning down */
  float u=fx/(dys+24.f),v=.62f*sinf(u*10.f+1.1f)+.38f*sinf(u*21.f-.4f)-.10f;
  if(v>0.f){float fall=hi_clamp01(1.f-dys/124.f)*hi_clamp01((dys-4.f)/22.f)*hi_clamp01(1.45f-fabsf(u));
   *c=hi_over(*c,hi_c(k,255,250,218),hi_clamp01(v*v*1.5f)*fall*.55f);}
 }
 float rs=sqrtf(rs2);                                                                           /* the sun */
 *c=hi_over(*c,hi_c(k,255,244,206),hi_clamp01((16.f-rs)*.5f)*.55f);
 *c=hi_over(*c,hi_c(k,255,253,240),hi_clamp01(12.5f-rs));
 static const float bub[6][3]={{-42,24,10.5f},{-28,56,6.2f},{42,12,7.8f},{29,41,4.8f},{54,52,3.6f},{-56,-4,3.6f}};
 for(int i=0;i<6;i++){                                                                          /* bubbles */
  float dx=fx-bub[i][0],dy=fy-bub[i][1],r=bub[i][2],lim=r+2.f;
  if(dx>lim||dx<-lim||dy>lim||dy<-lim)continue;
  float d=sqrtf(dx*dx+dy*dy);if(d>lim)continue;
  hi_rgb w=hi_c(k,232,250,255);
  if(d<r)*c=hi_over(*c,w,.18f);
  *c=hi_over(*c,w,hi_clamp01(1.3f-fabsf(d-r))*.95f);
  float sx=dx+.42f*r,sy=dy+.42f*r;
  *c=hi_over(*c,hi_c(k,255,255,255),hi_clamp01((.26f*r+.5f-sqrtf(sx*sx+sy*sy)))*.9f);
 }
}
static inline void hi_ask_back(const hi_ctx*k,float fx,float fy,hi_rgb*c){   /* a soft light behind Kotaro */
 float dy=fy-10.f,r2=fx*fx+dy*dy;
 if(r2<70.f*70.f){float g=1.f-sqrtf(r2)/70.f;*c=hi_over(*c,hi_c(k,255,250,255),g*g*(k->dark?.20f:.46f));}
}
static inline void hi_sensor(const hi_ctx*k,float fx,float fy,hi_rgb*c){
 fx+=10.f;                                                                                       /* centre the group */
 float cx=-24.f;
 float tube=hi_smin(hi_cap(fx,fy,cx,-48.f,cx,22.f,11.f),sqrtf((fx-cx)*(fx-cx)+(fy-36.f)*(fy-36.f))-20.5f,8.f);
 if(tube<1.5f){                                                                                 /* thermometer glass */
  *c=hi_over(*c,hi_c(k,255,255,255),hi_clamp01(.5f-tube)*.38f);
  *c=hi_over(*c,hi_c(k,255,255,255),hi_clamp01(1.3f-fabsf(tube+.9f))*.95f);
  float m=hi_smin(hi_cap(fx,fy,cx,-2.f,cx,36.f,5.f),sqrtf((fx-cx)*(fx-cx)+(fy-36.f)*(fy-36.f))-13.5f,5.f);
  if(m<.5f)*c=hi_over(*c,hi_mix(hi_c(k,255,150,118),hi_c(k,224,50,58),hi_clamp01((fx-cx+13.f)*(1.f/26.f))),hi_clamp01(.5f-m));
  float hl=hi_cap(fx,fy,cx-6.5f,-42.f,cx-6.5f,-14.f,1.4f);
  *c=hi_over(*c,hi_c(k,255,255,255),hi_clamp01(.5f-hl)*.6f);
  float sp=sqrtf((fx-cx+5.5f)*(fx-cx+5.5f)+(fy-31.f)*(fy-31.f));
  *c=hi_over(*c,hi_c(k,255,255,255),hi_clamp01(3.2f-sp)*.85f);
 }
 for(int i=0;i<5;i++){                                                                          /* scale ticks */
  float ty=-42.f+i*12.f,len=(i&1)?5.f:9.f;
  if(fx>-7.f&&fx<-7.f+len&&fabsf(fy-ty)<1.6f)*c=hi_over(*c,hi_c(k,255,255,255),hi_clamp01(1.8f-fabsf(fy-ty))*.85f);
 }
 static const float row[3][2]={{-30.f,0.f},{-4.f,1.7f},{22.f,3.1f}};
 for(int i=0;i<3;i++){                                                                          /* air streams */
  if(fx<12.f||fx>64.f)continue;
  float wy=row[i][0]+4.6f*sinf((fx-12.f)*(6.2831853f/38.f)+row[i][1]),dy=fabsf(fy-wy)*.92f;
  float ends=hi_smooth((fx-12.f)*(1.f/7.f))*hi_smooth((64.f-fx)*(1.f/9.f));
  *c=hi_over(*c,hi_c(k,255,255,255),hi_clamp01(3.6f-dy)*ends*.95f);
 }
}
/* Gear coverage 0..1 at (x,y) from its centre: 8 chunky teeth, a round hole. */
static inline float hi_gear(float x,float y){
 float r=sqrtf(x*x+y*y);
 if(r>58.f||r<14.f)return 0.f;
 float fr=atan2f(y,x)*(8.f/6.2831853f);fr-=floorf(fr);
 float q=fabsf(fr-.5f),rb=37.f+11.f*hi_clamp01((.27f-q)/.11f);
 return hi_clamp01(.5f-(r-rb)*.9f)*hi_clamp01(r-15.f);
}
static inline void hi_settings(const hi_ctx*k,float fx,float fy,hi_rgb*c){
 float gy=fy-2.f;
 float sh=hi_gear(fx,gy-4.f);
 if(sh>0.f)*c=hi_over(*c,hi_c(k,38,52,92),sh*(k->dark?.40f:.30f));
 float g=hi_gear(fx,gy);
 if(g>0.f){
  hi_rgb face=hi_mix(hi_c(k,255,255,255),hi_c(k,206,216,240),hi_smooth((gy+50.f)*(1.f/100.f)));
  float r=sqrtf(fx*fx+gy*gy);
  float edge=hi_gear(fx*.93f,gy*.93f)>.99f?0.f:1.f;   /* 1 in a thin band along the tooth sides and the hole */
  face=hi_over(face,hi_c(k,92,108,158),edge*.62f);
  if(r<22.f)face=hi_over(face,hi_c(k,120,134,176),hi_clamp01((22.f-r)*.25f)*.35f);
  *c=hi_over(*c,face,g);
 }
 float r=sqrtf(fx*fx+gy*gy);                                                                    /* the hub: accent */
 if(r<9.5f){hi_rgb hub=k->grey?hi_c(k,150,150,150):k->accent;
  *c=hi_over(*c,hi_c(k,255,255,255),hi_clamp01(9.5f-r)*.9f);
  *c=hi_over(*c,hub,hi_clamp01(7.5f-r));
  *c=hi_over(*c,hi_c(k,255,255,255),hi_clamp01(2.6f-sqrtf((fx+2.5f)*(fx+2.5f)+(gy+2.5f)*(gy+2.5f)))*.8f);}
}

/* One pixel of the icon. stage 1 = ground shadow, glow, glass and subject; stage 2 = the light on the glass
 * (inner light, gloss, rim). Ask paints Kotaro between the two stages, the others do both at once. */
static inline hi_rgb hi_shade(const hi_ctx*k,float fx,float fy,float d,hi_rgb c,int stage){
 if(stage&1){
  if(k->shadow_a>0.f&&fy>HI_HW-4.f){
   float ex=fx*(1.f/56.f),ey=(fy-(HI_HW+6.f))*(1.f/6.5f),q=ex*ex+ey*ey;
   if(q<1.f){float s=1.f-q;c=hi_over(c,k->shadow,k->shadow_a*s*s);}
  }
  if(d>0.f){
   if(d<HI_GLOW){float t=1.f-d*(1.f/HI_GLOW);c=hi_over(c,k->glow,k->glow_a*t*t*t);}
  }
  if(d<.5f){
   float cov=hi_clamp01(.5f-d),v=hi_smooth((fy+HI_HW)*(1.f/(2.f*HI_HW)));
   hi_rgb body=hi_mix(k->top,k->bot,v);
   if(k->kind==0)hi_sea(k,fx,fy,&body);
   else if(k->kind==1)hi_ask_back(k,fx,fy,&body);
   else if(k->kind==2)hi_sensor(k,fx,fy,&body);
   else hi_settings(k,fx,fy,&body);
   c=hi_over(c,body,cov);
  }
 }
 if((stage&2)&&d<1.f){
  float cov=hi_clamp01(.5f-d);
  if(d>-20.f){                                                              /* inner light, strongest low on the glass */
   float t=1.f-(-d)*(1.f/20.f);if(t<0.f)t=0.f;
   float w=.35f+.65f*hi_smooth((fy+30.f)*(1.f/100.f));
   c=hi_over(c,k->light,k->inner_a*t*t*t*w*cov);
  }
  float gx=(fx+6.f)*(1.f/70.f),gy=(fy+54.f)*(1.f/30.f),q=gx*gx+gy*gy;     /* gloss */
  if(q<1.f){float g=1.f-q;c=hi_over(c,hi_make(255,255,255),k->gloss_a*g*g*cov);}
  if(d>-2.4f){                                                              /* rim, brighter at the top */
   float ring=hi_clamp01(1.f-fabsf(d+.9f)*(1.f/1.5f));
   float top=.55f+.45f*hi_smooth((HI_HW-fy)*(1.f/(2.f*HI_HW)));
   c=hi_over(c,k->rim,k->rim_a*ring*top);
  }
 }
 return c;
}
static inline void hi_pass(uint16_t*p,int bx,const hi_ctx*k,int stage){
 int xa=bx<0?-bx:0,xb=bx+HI_BOX>368?368-bx:HI_BOX;
 for(int y=0;y<HI_BOX;y++){
  int fyp=HI_Y+y;if(fyp<0||fyp>=448)continue;
  uint16_t*row=p+fyp*368+bx;float fy=y+.5f-HI_CY;
  bool shadow_row=k->shadow_a>0.f&&fy>HI_HW-4.f;
  for(int x=xa;x<xb;x++){
   float fx=x+.5f-HI_CX,d=hi_sd(fx,fy);
   if(stage&1){
    if(d>HI_GLOW&&!(shadow_row&&fx<56.f&&fx>-56.f))continue;
   }else if(d>=1.f||(d<-20.f&&fy>-20.f))continue;
   int u=x<HI_BOX-1-x?x:HI_BOX-1-x;                                          /* mirrored: the dither is symmetric */
   row[x]=hi_pack(hi_shade(k,fx,fy,d,hi_unpack(row[x]),stage),hi_bayer[(y&3)*4+(u&3)]);
  }
 }
}
static inline void hi_kotaro(uint16_t*p,int bx,const hi_ctx*k,int state){
 bot_pose b;memset(&b,0,sizeof b);
 float t=state==HI_LOADING?(float)k->step*(1.f/HI_DOZE_HZ):.6f;
 b.t=t;b.mood_t=t;b.shadow=true;b.grey=state==HI_OFF;
 b.mood=state==HI_OFF?BOT_SLEEP:(state==HI_LOADING?BOT_LOADING:BOT_IDLE);
 b.look=BOT_LOOK_PLAIN;b.u=.86f;b.cx=(float)bx+HI_CX;b.cy=(float)HI_Y+102.f;b.gaze=0;
 bot_art_draw(p,&b);
}
/* Paint the icon of `sp` over what is in the frame (its flat tile paper) with its box at frame column bx. */
static inline void home_icon_draw(uint16_t*p,int bx,const home_icon_spec*sp){
 hi_ctx k=hi_ctx_of(sp);
 if(k.kind==1){hi_pass(p,bx,&k,1);hi_kotaro(p,bx,&k,sp->state);hi_pass(p,bx,&k,2);}
 else hi_pass(p,bx,&k,3);
}

/* ---- row copies ---- */
static inline uint32_t hi_spread(uint16_t c){return ((uint32_t)c|((uint32_t)c<<16))&0x07E0F81Fu;}
static inline uint16_t hi_squeeze(uint32_t s){return (uint16_t)(s|(s>>16));}
/* bg + (fg - bg) x a/32 per channel */
static inline uint16_t hi_mix565(uint16_t bg,uint32_t fg_spread,unsigned a){
 uint32_t b=hi_spread(bg);return hi_squeeze((b+(((fg_spread-b)*a)>>5))&0x07E0F81Fu);
}
static inline void hi_fade_pixels(uint16_t*dst,const uint16_t*src,int n,uint32_t paper,unsigned a){
 for(int i=0;i<n;i++)dst[i]=hi_mix565(src[i],paper,a);
}
/* n pixels (even), 4-byte aligned both sides, dst may equal src: each mixed a/32 toward the paper. */
static inline void hi_fade_words(uint32_t*dst,const uint32_t*src,int words,uint32_t paper,unsigned a){
 for(int i=0;i<words;i++){
  uint32_t w=src[i];
  uint16_t lo=hi_mix565((uint16_t)w,paper,a),hi=hi_mix565((uint16_t)(w>>16),paper,a);
  dst[i]=(uint32_t)lo|((uint32_t)hi<<16);
 }
}
/* One flat colour over [x0,x1) of a row: aligned 32-bit stores in the middle (a lone pixel at either end by
 * the address, so any 2-byte-aligned frame works). */
static inline void hi_fill_span(uint16_t*row,int x0,int x1,uint16_t c){
 if(x0>=x1)return;
 if((uintptr_t)(row+x0)&2)row[x0++]=c;
 if(x1>x0&&((x1-x0)&1))row[--x1]=c;
 uint32_t v=(uint32_t)c|((uint32_t)c<<16),*w=(uint32_t*)(void*)(row+x0);
 for(int i=0,n=(x1-x0)>>1;i<n;i++)w[i]=v;
}
/* Both ends 4-byte aligned? (always so on the board: frames and the cache are 4-byte aligned, and so are
 * the even columns used here; the test frames are not guaranteed to be) */
static inline bool hi_aligned(const void*a,const void*b){return !(((uintptr_t)a|(uintptr_t)b)&3);}
/* A tile's paper: columns [x, x+368) of every row, clipped to the frame. */
static inline void home_icon_paper(uint16_t*p,int x,uint16_t c){
 int x0=x<0?0:x,x1=x+368>368?368:x+368;
 if(x0>=x1)return;
 for(int y=0;y<448;y++)hi_fill_span(p+y*368,x0,x1,c);
}
static inline void home_icon_background(uint16_t*p,int x0,int x1,uint16_t c){
 if(x0<0)x0=0;
 if(x1>368)x1=368;
 if(x0>=x1)return;
 for(int y=0;y<448;y++)hi_fill_span(p+y*368,x0,x1,c);
}

/* ---- motion ---- */
/* Where the icon sits for a tile whose paper is at x: 0.8x of it (parallax), whole 2-pixel steps. */
static inline int home_icon_x(int x){return (x*4/5)&~1;}
/* How far the icon has softened toward its paper, 0 (centre) .. HI_FADE_MAX of 32 (a page away). */
static inline unsigned home_icon_fade_level(int x){
 int a=x<0?-x:x;if(a>368)a=368;
 float t=(float)a*(1.f/368.f);
 return (unsigned)((float)HI_FADE_MAX*t*t*(3.f-2.f*t)+.5f);
}

/* ---- the owner-scoped cache ---- */
static uint16_t*home_icon_store;                                   /* HOME_TILES boxes, or NULL = paint directly */
static struct {uint64_t key;bool valid;} home_icon_slot[HOME_TILES];
static unsigned home_icon_builds;                                  /* boxes painted for the cache (diagnostics, tests) */
#ifndef ESP_PLATFORM
static uint16_t home_icon_host_store[(size_t)HOME_TILES*HI_PX];
static uint16_t*home_icon_host_default(void){return home_icon_host_store;}
#else
static uint16_t*home_icon_host_default(void){return NULL;}
#endif
static bool home_icon_store_init;
static inline void home_icons_set_storage(uint16_t*mem){
 home_icon_store=mem;home_icon_store_init=true;
 for(int i=0;i<HOME_TILES;i++)home_icon_slot[i].valid=false;
}
static inline uint16_t*home_icon_storage(void){
 if(!home_icon_store_init){home_icon_store=home_icon_host_default();home_icon_store_init=true;}
 return home_icon_store;
}
static inline uint64_t home_icon_key(const home_icon_spec*sp){
 return (uint64_t)sp->paper|((uint64_t)sp->kind<<16)|((uint64_t)sp->state<<20)|((uint64_t)sp->mode<<24)|((uint64_t)sp->accent<<28)|((uint64_t)sp->step<<32);
}
/* Paint tile `i`'s box into its slot, using the frame's rest-position box as the canvas (the frame is
 * painted afterwards). False when there is no storage. */
static inline bool home_icon_build(uint16_t*frame,int i,const home_icon_spec*sp){
 uint16_t*store=home_icon_storage();
 if(!store||i<0||i>=HOME_TILES)return false;
 for(int y=0;y<HI_BOX;y++)hi_fill_span(frame+(HI_Y+y)*368,HI_X,HI_X+HI_BOX,sp->paper);
 home_icon_draw(frame,HI_X,sp);
 for(int y=0;y<HI_BOX;y++)memcpy(store+(size_t)i*HI_PX+(size_t)y*HI_BOX,frame+(HI_Y+y)*368+HI_X,HI_BOX*sizeof *store);
 home_icon_slot[i].key=home_icon_key(sp);home_icon_slot[i].valid=true;home_icon_builds++;
 return true;
}
static inline bool home_icon_ready(int i,const home_icon_spec*sp){
 return home_icon_storage()&&i>=0&&i<HOME_TILES&&home_icon_slot[i].valid&&home_icon_slot[i].key==home_icon_key(sp);
}
/* Good enough while the strip moves: the box is right but for the doze step (a step waits for the strip to rest). */
static inline bool home_icon_usable(int i,const home_icon_spec*sp,bool moving){
 return home_icon_ready(i,sp)||(moving&&home_icon_storage()&&i>=0&&i<HOME_TILES&&home_icon_slot[i].valid&&(uint32_t)home_icon_slot[i].key==(uint32_t)home_icon_key(sp));
}
static inline bool home_icon_visible(int i,int tile,int drag){int x=(i-tile)*368+drag;return x<368&&x+368>0;}
/* Before a frame is painted: finish the box of every tile in view. Returns the boxes painted. Never a
 * neighbour's: painting one takes longer than several frames, and this runs in the middle of a swipe. */
static inline int home_icons_prepare(uint16_t*frame,const home_icon_spec*sp,int tile,int drag){
 int built=0;
 for(int i=0;i<HOME_TILES;i++)if(home_icon_visible(i,tile,drag)&&!home_icon_usable(i,&sp[i],drag!=0)&&home_icon_build(frame,i,&sp[i]))built++;
 return built;
}
/* While the screen is still: paint one missing box, the nearest tile first, on `canvas` (a frame nobody is
 * showing or sending). Returns the tile painted, -1 when all are ready. So a swipe only copies rows. */
static inline int home_icons_idle(uint16_t*canvas,const home_icon_spec*sp,int tile){
 for(int d=0;d<HOME_TILES;d++)for(int sgn=1;sgn>=-1;sgn-=2){
  int i=tile+sgn*d;
  if(i<0||i>=HOME_TILES||home_icon_usable(i,&sp[i],i==tile))continue;  /* the shown tile's doze is the frame's job */
  return home_icon_build(canvas,i,&sp[i])?i:-1;
 }
 return -1;
}
/* The icon of tile `i`, its tile paper at frame column x: from the cache, or painted straight into the frame. */
static inline void home_icon_put(uint16_t*p,int i,int x,const home_icon_spec*sp){
 int bx=HI_X+home_icon_x(x);unsigned fade=home_icon_fade_level(x);
 int x0=bx<0?0:bx,x1=bx+HI_BOX>368?368:bx+HI_BOX;
 if(x0>=x1)return;
 uint32_t paper=hi_spread(sp->paper);
 if(!home_icon_usable(i,sp,x!=0)){
  home_icon_draw(p,bx,sp);
  if(fade)for(int y=0;y<HI_BOX;y++){
   uint16_t*row=p+(HI_Y+y)*368+x0;
   if(hi_aligned(row,row)&&!((x1-x0)&1))hi_fade_words((uint32_t*)(void*)row,(const uint32_t*)(void*)row,(x1-x0)>>1,paper,fade);
   else hi_fade_pixels(row,row,x1-x0,paper,fade);
  }
  return;
 }
 const uint16_t*src=home_icon_store+(size_t)i*HI_PX+(x0-bx);
 for(int y=0;y<HI_BOX;y++){
  uint16_t*row=p+(HI_Y+y)*368+x0;const uint16_t*s=src+(size_t)y*HI_BOX;
  bool words=hi_aligned(row,s)&&!((x1-x0)&1);
  if(fade){if(words)hi_fade_words((uint32_t*)(void*)row,(const uint32_t*)(const void*)s,(x1-x0)>>1,paper,fade);
   else hi_fade_pixels(row,s,x1-x0,paper,fade);}
  else memcpy(row,s,(size_t)(x1-x0)*sizeof *row);
 }
}
/* Is frame pixel (x,y) inside the Sparkles glass (3 px in from the rim)? `bx`,`by` = its box position. */
static inline bool home_icon_inside(int x,int y,int bx,int by){
 float fx=(float)(x-bx)+.5f-HI_CX,fy=(float)(y-by)+.5f-HI_CY;
 return hi_sd(fx,fy)<-3.f;
}
