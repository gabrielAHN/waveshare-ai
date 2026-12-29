#pragma once
/* Home tile icons: one matching "glowing glass" set.
 *
 * Every icon is the same soft glass body (164 px rounded square, same centre) with a gentle glow round it,
 * a thin bright rim, a soft inner light, a gloss on top and a small ground shadow, and its own subject
 * inside: Sparkles = the page it opens, small (sparkles_deep.h: the same dark water, sun and light beams; its
 * bubbles are the live ones, drawn over the icon by home_render.h home_tile_bubbles), Ask = Kotaro (bot_art.h,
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
 * Motion. The icon moves at 0.8x of its tile (parallax) and, leaving the centre, shrinks, sinks a little and
 * softens toward the paper (home_icon_pose_at), while the next one rises out of the depth toward you; the paper
 * under both blends from one tile's to the other's (home_render.h). A resting icon is an exact copy of its box
 * (rows of memcpy); a moving one is the same box resampled (bilinear, home_icon_put_scaled), so no vector art is
 * drawn in a swipe. `pop` swells or presses the shown icon: the landing after a swipe and a finger resting on it. */
#include <math.h>
#include <stdbool.h>
#include <stdint.h>
#include <string.h>
#include "theme.h"
#include "soft_shapes.h"
#include "bot_art.h"
#include "sparkles.h"  /* sparkles_deep.h: the Sparkles subject */
#include "tile_plugins.h"

#define HI_BOX 192          /* the icon box */
#define HI_X 88             /* its frame position while the tile rests */
#define HI_Y 130            /* the glass in the middle of the screen: tiles carry no name */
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
#define HI_FAR_SCALE .62f   /* size of the icon of a tile one page away */
#define HI_FAR_DROP 34.f    /* and how far it has sunk, px */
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
  {{206,214,222, 40,46,54},{120,128,138, 8,10,12}},     /* Sparkles: silver (Deep paints the whole glass) */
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
 if(kind==0){k.gloss_a=.07f;k.inner_a*=.5f;}   /* the sun is its light: keep the water dark */
 theme_rgb pr={(uint8_t)(((sp->paper>>11)&31)<<3),(uint8_t)(((sp->paper>>5)&63)<<2),(uint8_t)((sp->paper&31)<<3)};
 k.shadow=hi_mix(hi_make(pr.r,pr.g,pr.b),hi_make(62,44,36),.55f);k.shadow_a=dark?0.f:.50f;
 return k;
}

/* ---- subjects (coordinates relative to the body centre, y down; drawn on top of the glass tint) ---- */
/* The Deep page's still picture (its own functions, so the two cannot drift apart) with the sun near the top of
 * the glass, the page's width across it. */
#define HI_DEEP_SCALE (368.f/HI_BODY)
#define HI_DEEP_SUN (-50.f)     /* the sun's place in the glass, y from its centre */
#define HI_DEEP_SUN_X ((SP_DEEP_SUN_X-184.f)/HI_DEEP_SCALE)   /* and x: where the page has it */
#define HI_DEEP_TIME 21.4f      /* the moment whose beams it shows */
static inline void hi_deep(const hi_ctx*k,float fx,float fy,hi_rgb*c){
 float glow,reach;int beam=sp_deep_backdrop(184.f+fx*HI_DEEP_SCALE,SP_DEEP_SUN_Y+(fy-HI_DEEP_SUN)*HI_DEEP_SCALE,&glow,&reach);
 float v=255.f*hi_clamp01(glow+reach*sp_deep_beam_at(beam,HI_DEEP_TIME));
 *c=hi_c(k,v*(243.f/255.f),v*(250.f/255.f),v);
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
   if(k->kind==0)hi_deep(k,fx,fy,&body);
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
/* One flat colour over [x0,x1) of a row: aligned 32-bit stores in the middle (a lone pixel at either end by
 * the address, so any 2-byte-aligned frame works). */
static inline void hi_fill_span(uint16_t*row,int x0,int x1,uint16_t c){
 if(x0>=x1)return;
 if((uintptr_t)(row+x0)&2)row[x0++]=c;
 if(x1>x0&&((x1-x0)&1))row[--x1]=c;
 uint32_t v=(uint32_t)c|((uint32_t)c<<16),*w=(uint32_t*)(void*)(row+x0);
 for(int i=0,n=(x1-x0)>>1;i<n;i++)w[i]=v;
}
/* The paper of the whole frame. */
static inline void home_icon_paper(uint16_t*p,uint16_t c){for(int y=0;y<448;y++)hi_fill_span(p+y*368,0,368,c);}

/* ---- motion ---- */
/* Where the icon sits for a tile whose paper is at x: 0.8x of it (parallax), whole 2-pixel steps. */
static inline int home_icon_x(int x){return (x*4/5)&~1;}
/* How far the icon has softened toward its paper, 0 (centre) .. HI_FADE_MAX of 32 (a page away). */
static inline unsigned home_icon_fade_level(int x){
 int a=x<0?-x:x;if(a>368)a=368;
 float t=(float)a*(1.f/368.f);
 return (unsigned)((float)HI_FADE_MAX*t*t*(3.f-2.f*t)+.5f);
}

/* The icon of a tile whose paper is at x: its box centre in the frame, its size and its fade. */
typedef struct {float cx,cy,scale;unsigned fade;} home_icon_pose;
static inline home_icon_pose home_icon_pose_at(int x,float pop){
 int a=x<0?-x:x;if(a>368)a=368;
 float t=(float)a*(1.f/368.f),e=t*t*(3.f-2.f*t);
 return (home_icon_pose){HI_X+HI_BOX*.5f+(float)home_icon_x(x),HI_Y+HI_BOX*.5f+HI_FAR_DROP*e,(1.f-(1.f-HI_FAR_SCALE)*e)*(1.f+pop),home_icon_fade_level(x)};
}
/* The paper where the strip is now: `drag` px off tile `tile`, blended from one tile's paper to the next one's;
 * exactly a tile's own when it rests. Past either end it stays the end tile's. */
static inline uint16_t home_icon_strip_paper(const home_icon_spec*sp,int tile,int drag){
 int pos=tile*368-drag,last=(HOME_TILES-1)*368;
 pos=pos<0?0:(pos>last?last:pos);
 int i=pos/368,f=pos%368;
 return f?hi_mix565(sp[i].paper,hi_spread(sp[i+1].paper),(unsigned)(f*32+184)/368u):sp[i].paper;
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
/* A finished box at any size, over a frame already filled with `bg` (the paper now), `fade` of 32 toward it.
 * Bilinear; `quick` (a strip that moves) blends along the rows only, for two boxes in one frame. Outside the glass
 * the box holds glow over the tile's own `paper`; the difference to bg is added there, so its edge never shows. */
static inline void home_icon_put_scaled(uint16_t*p,const uint16_t*src,uint16_t paper,uint16_t bg,const home_icon_pose*q,bool quick){
 float half=HI_BOX*.5f*q->scale,inv=1.f/q->scale;
 int x0=(int)ceilf(q->cx-half),x1=(int)floorf(q->cx+half),y0=(int)ceilf(q->cy-half),y1=(int)floorf(q->cy+half);
 x0=x0<0?0:x0;y0=y0<0?0:y0;x1=x1>368?368:x1;y1=y1>448?448:y1;
 if(x0>=x1||y0>=y1)return;
 const int last=(HI_BOX-1)*65536-1;                                       /* the right / lower neighbour stays in the box */
 int step=(int)(65536.f*inv),sx0=(int)(((x0+.5f-q->cx)*inv+HI_BOX*.5f-.5f)*65536.f);
 uint32_t to=hi_spread(bg);
 int dr=(bg>>11)-(paper>>11),dg=((bg>>5)&63)-((paper>>5)&63),db=(bg&31)-(paper&31);bool shift=bg!=paper;
 for(int y=y0;y<y1;y++){
  int sy=(int)(((y+.5f-q->cy)*inv+HI_BOX*.5f-.5f)*65536.f);sy=sy<0?0:(sy>last?last:sy);
  unsigned fy=((unsigned)sy>>11)&31;const uint16_t*r0=src+(sy>>16)*HI_BOX,*r1=r0+HI_BOX;
  if(quick){if(fy>15)r0=r1;fy=0;}
  float by=fabsf((float)sy*(1.f/65536.f)+.5f-HI_CY)-(HI_HW-HI_R),w=0;      /* the glass on this row: HI_CX -+ w */
  if(by<HI_R)w=HI_HW-HI_R+(by>0?sqrtf(HI_R*HI_R-by*by):HI_R);
  int in0=(int)((HI_CX-w-.5f)*65536.f),in1=(int)((HI_CX+w-.5f)*65536.f);
  uint16_t*row=p+y*368;int sx=sx0;
  for(int x=x0;x<x1;x++,sx+=step){
   int u=sx<0?0:(sx>last?last:sx),i=u>>16;unsigned fx=((unsigned)u>>11)&31;
   uint16_t c=r0[i],d=r0[i+1];
   if(!fy&&c==paper&&d==paper)continue;                                   /* bare paper: the frame has it */
   if(c!=d||fy){
    uint32_t a=hi_spread(c);a=(a+(((hi_spread(d)-a)*fx)>>5))&0x07E0F81Fu;
    if(fy){uint32_t b=hi_spread(r1[i]);b=(b+(((hi_spread(r1[i+1])-b)*fx)>>5))&0x07E0F81Fu;a=(a+(((b-a)*fy)>>5))&0x07E0F81Fu;}
    c=hi_squeeze(a);
   }
   if(shift&&(u<in0||u>in1)){
    int r=(c>>11)+dr,g=((c>>5)&63)+dg,l=(c&31)+db;
    r=r<0?0:(r>31?31:r);g=g<0?0:(g>63?63:g);l=l<0?0:(l>31?31:l);c=(uint16_t)((r<<11)|(g<<5)|l);
   }
   row[x]=q->fade?hi_mix565(c,to,q->fade):c;
  }
 }
}
/* The icon of tile `i`, its tile at frame column x, over a frame filled with `bg`: from the cache, or without one
 * painted straight into the frame (it then keeps its size). At rest its tile's paper is bg. */
static inline void home_icon_put(uint16_t*p,int i,int x,const home_icon_spec*sp,uint16_t bg,float pop){
 home_icon_pose q=home_icon_pose_at(x,pop);
 if(!home_icon_usable(i,sp,x!=0)){
  int bx=HI_X+home_icon_x(x),x0=bx<0?0:bx,x1=bx+HI_BOX>368?368:bx+HI_BOX;
  if(x0>=x1)return;
  home_icon_draw(p,bx,sp);
  if(q.fade)for(int y=0;y<HI_BOX;y++){uint16_t*row=p+(HI_Y+y)*368+x0;hi_fade_pixels(row,row,x1-x0,hi_spread(bg),q.fade);}
  return;
 }
 const uint16_t*src=home_icon_store+(size_t)i*HI_PX;
 if(x||pop!=0.f){home_icon_put_scaled(p,src,sp->paper,bg,&q,x!=0);return;}
 for(int y=0;y<HI_BOX;y++)memcpy(p+(HI_Y+y)*368+HI_X,src+(size_t)y*HI_BOX,HI_BOX*sizeof *p);
}
/* Is frame pixel (x,y) inside the glass (3 px in from its rim) of an icon at pose q? */
static inline bool home_icon_inside(int x,int y,const home_icon_pose*q){
 float inv=1.f/q->scale,fx=((float)x+.5f-q->cx)*inv,fy=((float)y+.5f-q->cy)*inv+HI_BOX*.5f-HI_CY;
 return hi_sd(fx,fy)<-3.f;
}
