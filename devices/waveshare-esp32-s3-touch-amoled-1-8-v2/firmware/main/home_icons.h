#pragma once
/* Home tiles: each tile is a whole screen of its service and nothing round it.
 *
 * No card, rim, glow frame or shadow frame and no colour per tile: every tile has the same plain paper (Light: the
 * theme's warm white TC_PAPER; Dark: black, theme.h theme_tile_paper) with its service's graphic large in the middle, and no name:
 *   Sparkles = the page itself, edge to edge and at its own scale: the still water of the style it opens in
 *              (home_sparkle_still), with the live bubbles of the open sessions drawn over it by the page's own
 *              functions at the page's own places (home_render.h home_tile_bubbles). Opening it moves nothing.
 *   Ask      = Kotaro alone (bot_art.h) in the Helper's t-shirt, sitting, 7 px cells, and alive while the tile is shown and
 *              ready: he breathes, blinks and now and then does one of his gentle own things (hi_life_* below).
 *   Sensor   = Home Assistant: a rounded house with a pitched roof in its light blue, a white tree of three round
 *              nodes on it. Our own drawing in the brand's spirit, not the logo.
 *   Settings = a solid slate gear, chunky rounded teeth, a clean round hole, lit from the top left.
 * Every graphic ends above HI_PILL_TOP, so a closed tile's reason (home_render.h HOME_PILL_Y) never covers it.
 * Closed (Hermes required and not ready) = the same drawing in greys; a loading Ask tile keeps Kotaro dozing in
 * colour (his shirt on in all three states). Shapes are signed distances with a 1 px antialiased edge; colours are
 * float and dithered (4x4 ordered) into RGB565, so gradients do not band; a pixel no shape reaches keeps the exact
 * paper value (no box edge).
 *
 * Cost. The owner keeps every tile's finished picture in PSRAM (home_icons_set_storage): full-width rows over the
 * band its graphic can reach (all 448 for Sparkles; the paper outside it is a plain fill), about 1.0 MB for the
 * four tiles (four full screens would be 1.32 MB). A frame, at rest or in a swipe, only copies rows: per row one memcpy or fill per page in view. A picture is
 * rebuilt only when its key changes (kind, state, theme and paper, the Sparkles style, the doze or life step), on the frame
 * being painted (home_icons_prepare: tiles in view only) or on a spare frame while the screen is still
 * (home_icons_idle: the nearest first). Without storage the same pixels are painted straight into the frame.
 *
 * Kotaro's life. Everything about him is a function of the step in home_icon_spec, which is a function of the clock
 * (and of the seconds since the last touch): nothing of him is stored. The step changes only when his picture does (a
 * breath, a blink, a frame of a trick, a sleeping breath), so Home rests in between. While a finger is down or the strip
 * or a page moves the picture that is there stays (home_icon_spec.hold); he goes on from the clock afterwards.
 *
 * Motion. The pages move side by side 1:1 with the finger, as the pages they are: nothing shrinks, sinks or fades.
 * Two pages of the same paper meet without a seam; Sparkles meets its neighbour with a straight edge. */
#include <math.h>
#include <stdbool.h>
#include <stdint.h>
#include <string.h>
#include "theme.h"
#include "soft_shapes.h"
#include "bot_art.h"
#include "sparkles.h"
#include "tile_plugins.h"

#define HI_W 368
#define HI_H 448
#define HI_GX 184.f         /* the graphics' centre on the page */
#define HI_GY 210.f
#define HI_PILL_TOP 388     /* graphics end above this row: the status pill sits below */
enum {HI_ON,HI_LOADING,HI_OFF};
/* Steps per second of Kotaro's doze while the Ask tile loads. A step repaints his picture and "Joining Wi-Fi" can
 * last for as long as the network is away, so this stays low. */
#define HI_DOZE_HZ 1.f
/* What a tile looks like: kind (tile_icon), state, theme, the Sparkles style, the doze or life step and the paper (RGB565).
 * No accent: no tile draws it, so a new accent repaints nothing. hold (the Ask tile only): a finger is down, the strip moves
 * or a page does, so whatever picture of the tile is cached is right (its step is not in its key). */
typedef struct {uint8_t kind,state,mode,style,hold;uint16_t step,paper;} home_icon_spec;
typedef struct {float r,g,b;} hi_rgb;
typedef struct {int kind,state;bool dark,grey;unsigned step;hi_rgb paper;} hi_ctx;

static inline float hi_clamp01(float v){return v<0.f?0.f:(v>1.f?1.f:v);}
static inline float hi_smooth(float v){v=hi_clamp01(v);return v*v*(3.f-2.f*v);}
static inline hi_rgb hi_make(float r,float g,float b){hi_rgb c={r,g,b};return c;}
static inline hi_rgb hi_mix(hi_rgb a,hi_rgb b,float t){return hi_make(a.r+(b.r-a.r)*t,a.g+(b.g-a.g)*t,a.b+(b.b-a.b)*t);}
static inline hi_rgb hi_over(hi_rgb under,hi_rgb col,float a){return a<=0.f?under:hi_mix(under,col,a>1.f?1.f:a);}
static inline hi_rgb hi_grey(hi_rgb c){float y=.30f*c.r+.59f*c.g+.11f*c.b;return hi_make(y,y,y);}
static inline hi_rgb hi_unpack(uint16_t v){return hi_make((float)((v>>11)<<3),(float)(((v>>5)&63)<<2),(float)((v&31)<<3));}
static const uint8_t hi_bayer[16]={0,8,2,10,12,4,14,6,3,11,1,9,15,7,13,5};
/* t = 0..15 ordered-dither rank. */
static inline uint16_t hi_pack(hi_rgb c,int t){
 float th=((float)t+.5f)*.5f;   /* 0..8 for the 5-bit channels, half of it for green */
 int r=(int)((c.r+th)*.125f),g=(int)((c.g+th*.5f)*.25f),b=(int)((c.b+th)*.125f);
 r=r<0?0:(r>31?31:r);g=g<0?0:(g>63?63:g);b=b<0?0:(b>31?31:b);
 return (uint16_t)((r<<11)|(g<<5)|b);
}
static inline float hi_cap(float x,float y,float x0,float y0,float x1,float y1,float r){
 float px=x-x0,py=y-y0,bx=x1-x0,by=y1-y0,h=hi_clamp01((px*bx+py*by)/(bx*bx+by*by));
 float dx=px-bx*h,dy=py-by*h;return sqrtf(dx*dx+dy*dy)-r;
}
static inline float hi_smin(float a,float b,float k){float h=hi_clamp01(.5f+.5f*(b-a)/k);return b+(a-b)*h-k*h*(1.f-h);}
/* The page columns [u0,u1) that are in the frame when the page's left edge is at frame column ox. */
static inline void hi_cols(int ox,int u0,int u1,int*a,int*b){*a=u0>-ox?u0:-ox;*b=u1<HI_W-ox?u1:HI_W-ox;}

static inline hi_ctx hi_ctx_of(const home_icon_spec*sp){
 hi_ctx k;memset(&k,0,sizeof k);
 k.kind=sp->kind;k.state=sp->state;k.dark=theme_mode_clamp(sp->mode)==THEME_DARK;k.grey=sp->state==HI_OFF;k.step=sp->step;
 k.paper=hi_unpack(sp->paper);
 return k;
}

/* ---- Sensor: the Home Assistant house ----
 * A convex pentagon (walls, a pitched roof) with its own radius at the apex, the eaves and the base, in px from the
 * graphic centre. On it a white tree: a trunk up the middle to the top node and two branches at 45 degrees from
 * different heights, each ending in a round node; strokes have round ends. */
typedef struct {
 float w,h,rise;                    /* outer width and height, how far the roof rises above the eaves */
 float r_apex,r_eave,r_base;        /* corner radii */
 float stroke,node;                 /* stroke width, node radius */
 float trunk_lo,top;                /* the trunk from y trunk_lo (its round end) up to the top node at y top */
 float ly0,ly1,ry0,ry1,reach;       /* the left branch leaves the trunk at ly0 and ends at (-reach,ly1); the right at ry0, (reach,ry1) */
} hi_house_form;
static const hi_house_form hi_house_shape={276,296,112, 16,26,30, 26,25, 98,-60, 78,14,38,-26,64};
#define HI_GLOW 22.f      /* Dark: how far the blue glows out over the black */
typedef struct {float nx[5],ny[5],c[5],cx[5],cy[5],r[5],ix[5],iy[5],ox[5],oy[5];} hi_poly;
static inline void hi_house_poly(const hi_house_form*f,hi_poly*q){
 float x=f->w*.5f,top=-f->h*.5f,eave=top+f->rise,bot=f->h*.5f;
 const float vx[5]={0,x,x,-x,-x},vy[5]={top,eave,bot,bot,eave},r[5]={f->r_apex,f->r_eave,f->r_base,f->r_base,f->r_eave};
 for(int i=0;i<5;i++){int j=(i+1)%5;float dx=vx[j]-vx[i],dy=vy[j]-vy[i],l=sqrtf(dx*dx+dy*dy);   /* clockwise: (dy,-dx) points out */
  q->nx[i]=dy/l;q->ny[i]=-dx/l;q->c[i]=q->nx[i]*vx[i]+q->ny[i]*vy[i];q->ox[i]=dx/l;q->oy[i]=dy/l;}
 for(int i=0;i<5;i++){int h=(i+4)%5;                               /* the corner's circle touches both edges, moved in by r */
  float a=q->c[h]-r[i],b=q->c[i]-r[i],det=q->nx[h]*q->ny[i]-q->ny[h]*q->nx[i];
  q->cx[i]=(a*q->ny[i]-q->ny[h]*b)/det;q->cy[i]=(q->nx[h]*b-a*q->nx[i])/det;q->r[i]=r[i];q->ix[i]=q->ox[h];q->iy[i]=q->oy[h];}
}
/* Signed distance to the rounded house, < 0 inside: past both tangent points of a corner it is that corner's circle,
 * anywhere else the sharp pentagon's (the farthest edge plane), exact for a convex shape. */
static inline float hi_house_sd(const hi_poly*q,float x,float y){
 for(int i=0;i<5;i++){float dx=x-q->cx[i],dy=y-q->cy[i];
  if(dx*q->ix[i]+dy*q->iy[i]>0.f&&dx*q->ox[i]+dy*q->oy[i]<0.f)return sqrtf(dx*dx+dy*dy)-q->r[i];}
 float m=-1e9f;for(int i=0;i<5;i++){float d=q->nx[i]*x+q->ny[i]*y-q->c[i];m=d>m?d:m;}
 return m;
}
static inline float hi_tree_sd(const hi_house_form*f,float x,float y){
 float s=f->stroke*.5f,d=hi_cap(x,y,0,f->trunk_lo,0,f->top,s);
 float a=hi_cap(x,y,0,f->ly0,-f->reach,f->ly1,s),b=hi_cap(x,y,0,f->ry0,f->reach,f->ry1,s);
 d=x<0.f?hi_smin(d,a,9.f):fminf(d,a);d=x>0.f?hi_smin(d,b,9.f):fminf(d,b);   /* a small fillet where a branch leaves the trunk, on its side only */
 const float nx[3]={0,-f->reach,f->reach},ny[3]={f->top,f->ly1,f->ry1};
 for(int i=0;i<3;i++){float r=sqrtf((x-nx[i])*(x-nx[i])+(y-ny[i])*(y-ny[i]))-f->node;d=r<d?r:d;}
 return d;
}
static inline void hi_house(uint16_t*p,int ox,const hi_ctx*k,const hi_house_form*f){
 hi_poly q;hi_house_poly(f,&q);
 hi_rgb lit=hi_make(72,212,253),deep=hi_make(6,156,226),white=hi_make(255,255,255),glow=hi_make(24,188,242);
 if(k->grey){lit=hi_grey(lit);deep=hi_grey(deep);glow=hi_grey(glow);
  if(k->dark){lit=hi_mix(lit,hi_make(0,0,0),.30f);deep=hi_mix(deep,hi_make(0,0,0),.30f);white=hi_make(214,214,214);}}
 float reach=k->dark?HI_GLOW:1.f,hw=f->w*.5f+reach,hh=f->h*.5f+reach;
 int y0=(int)floorf(HI_GY-hh),y1=(int)ceilf(HI_GY+hh),a,b;hi_cols(ox,(int)floorf(HI_GX-hw),(int)ceilf(HI_GX+hw),&a,&b);
 y0=y0<0?0:y0;y1=y1>HI_H?HI_H:y1;
 float tx0=-f->reach-f->node-1.f,tx1=f->reach+f->node+1.f,ty0=fminf(f->top,fminf(f->ly1,f->ry1))-f->node-1.f,ty1=f->trunk_lo+f->stroke;
 for(int y=y0;y<y1;y++){
  uint16_t*row=p+y*HI_W+ox;float fy=y+.5f-HI_GY;
  for(int u=a;u<b;u++){
   float fx=u+.5f-HI_GX,d=hi_house_sd(&q,fx,fy);
   if(d>=reach)continue;
   hi_rgb c=k->paper;
   if(d>0.f&&k->dark)c=hi_over(c,glow,.17f*expf(-d*(1.f/8.f))*(1.f-d*(1.f/HI_GLOW)));   /* light, not a stroke: it fades from the edge */
   if(d<.5f){
    float t=hi_smooth(((fx+f->w*.5f)+(fy+f->h*.5f))*(1.f/(f->w+f->h))*1.2f-.1f);
    hi_rgb body=hi_mix(lit,deep,t);
    if(fx>tx0&&fx<tx1&&fy>ty0&&fy<ty1){float e=hi_tree_sd(f,fx,fy);if(e<.5f)body=hi_over(body,white,hi_clamp01(.5f-e));}
    c=hi_over(c,body,hi_clamp01(.5f-d));
   }
   row[u]=hi_pack(c,hi_bayer[(y&3)*4+(u&3)]);
  }
 }
}

/* ---- Settings: the gear ----
 * Teeth are rounded trapezoids joined to the round body by a fillet; a clean round hole in the middle. One
 * sector is worked out and folded onto the others (no atan2 per pixel). Lit from the top left: the colour runs light
 * to deep across it, the edges facing the light catch a little more and those turned away a little less. */
typedef struct {float tip,body,hole,base,top,round,fillet;} hi_gear_form;   /* radii; tooth half-widths at body and tip */
static const hi_gear_form hi_gear_shape={134,94,40, 24,18,8,9};
static inline float hi_trapezoid(float x,float y,float r1,float r2,float he){   /* x across (|x|), y along: r1 at -he, r2 at +he */
 x=fabsf(x);
 float cax=x-fminf(x,y<0.f?r1:r2),cay=fabsf(y)-he,k2x=r2-r1,k2y=2.f*he;
 float h=hi_clamp01(((r2-x)*k2x+(he-y)*k2y)/(k2x*k2x+k2y*k2y)),cbx=x-r2+k2x*h,cby=y-he+k2y*h;
 float s=(cbx<0.f&&cay<0.f)?-1.f:1.f;
 return s*sqrtf(fminf(cax*cax+cay*cay,cbx*cbx+cby*cby));
}
static inline float hi_gear_sd(const hi_gear_form*g,float x,float y,float r){
 float ax=fabsf(x),ay=fabsf(y);if(ay>ax){float t=ax;ax=ay;ay=t;}      /* into 0..45 degrees */
 const float s=.38268343f,c=.92387953f;float n=-s*ax+c*ay;             /* and onto 0..22.5: a tooth on the x axis */
 if(n>0.f){ax+=2.f*s*n;ay-=2.f*c*n;}
 const float lo=g->body-12.f,mid=(lo+g->tip)*.5f,he=(g->tip-lo)*.5f;
 float t=hi_trapezoid(ay,ax-mid,g->base-g->round,g->top-g->round,he-g->round)-g->round;
 float d=hi_smin(t,r-g->body,g->fillet);
 return fmaxf(d,g->hole-r);
}
static inline void hi_gear(uint16_t*p,int ox,const hi_ctx*k,const hi_gear_form*g){
 hi_rgb lit=k->dark?hi_make(186,194,210):hi_make(118,132,156),deep=k->dark?hi_make(110,120,140):hi_make(66,78,102);
 if(k->grey){lit=hi_grey(lit);deep=hi_grey(deep);}
 const float lx=-.70710678f,ly=-.70710678f,R=g->tip+1.f;
 int y0=(int)floorf(HI_GY-R),y1=(int)ceilf(HI_GY+R),a,b;hi_cols(ox,(int)floorf(HI_GX-R),(int)ceilf(HI_GX+R),&a,&b);
 for(int y=y0;y<y1;y++){
  uint16_t*row=p+y*HI_W+ox;float fy=y+.5f-HI_GY;
  for(int u=a;u<b;u++){
   float fx=u+.5f-HI_GX,r2=fx*fx+fy*fy;
   if(r2>R*R)continue;
   float r=sqrtf(r2),d;
   if(r<g->hole-1.f)d=g->hole-r;                                       /* the hole */
   else if(r>g->hole+1.f&&r<g->body-g->fillet-1.f)d=-9.f;              /* solid body */
   else d=hi_gear_sd(g,fx,fy,r);
   if(d>=.5f)continue;
   {hi_rgb c=k->paper;
    float t=hi_smooth(((fx+fy)*(1.f/(4.f*g->tip))+.5f)*1.15f-.075f);
    hi_rgb body=hi_mix(lit,deep,t);
    if(d>-8.f){   /* near an edge: the outward direction is roughly radial outside, inward at the hole */
     float nl=(fx*lx+fy*ly)/(r+1e-3f)*(r<g->hole+8.f?-1.f:1.f),w=1.f+d*(1.f/8.f);w=w*w;
     body=nl>0.f?hi_over(body,hi_make(255,255,255),nl*w*(k->dark?.18f:.22f)):hi_over(body,hi_make(0,0,0),-nl*w*.14f);
    }
    c=hi_over(c,body,hi_clamp01(.5f-d));
    row[u]=hi_pack(c,hi_bayer[(y&3)*4+(u&3)]);}
  }
 }
}

/* ---- Ask: Kotaro ---- */
#define HI_BOT_U 1.93f      /* bot_art.h scale: 7 px cells (grid 315 x 336 px) */
#define HI_BOT_CY 241.f     /* his body centre: his drawing sits on the graphics' centre */
/* He wears the Helper's outfit in every state (the Ask page's first bot); the pose is his bot_art.h pose. */
static inline bot_pose hi_bot_base(int ox,bool grey,bot_mood mood,float t){
 bot_pose b;memset(&b,0,sizeof b);
 b.t=b.mood_t=t;b.grey=grey;b.mood=mood;
 b.look=bot_look_of("helper");b.u=HI_BOT_U;b.cx=(float)ox+HI_GX;b.cy=HI_BOT_CY;b.gaze=0;
 return b;
}
/* ---- his life on a ready tile ----
 * His clock is the scene clock in ticks of a tenth of a second, his trick's own frame rate (bot_trick). A cycle is
 * HI_LIFE_CYCLE ticks (12.8 s); in each one of his gentle own things runs, in a fixed order (tail, yawn, stretch,
 * scratch: four different ones in any four in a row; not the pee or the roll-over), starting 4.0 to 5.2 s into the
 * cycle, so a trick follows the last by 7.8 to 12 s. Between them he breathes (the Ask page's breath, counted from the
 * end of his last trick) and blinks (a tick long, one in each 3.2 s with a place of its own). A picture is one of:
 *   a trick's frame (tick k of trick rt),  rest with his breath in or out and his eyes open or shut.
 * The step is the tick at which the picture in view began (the clock is quantised to it), a 15-bit number, the top bit
 * says asleep: 0x8000 + the seconds he has been lying down (four to lie down, then a 20 s round of sleeping breaths
 * and Zz). The cycle count divides 2^15, so the step wraps without a jump. */
#define HI_LIFE_HZ 10.f
#define HI_LIFE_CYCLE 128
#define HI_LIFE_MASK 0x7fffu
#define HI_LIFE_ASLEEP 0x8000u
static inline unsigned hi_hash(unsigned v){v^=v>>16;v*=0x7feb352du;v^=v>>15;v*=0x846ca68bu;v^=v>>16;return v;}
/* Cycle c's trick: its id, the tick it starts at and its length in ticks. */
static inline int hi_life_trick(unsigned c,int*at,int*len){
 static const int own[4]={BOT_RT_TAIL,BOT_RT_YAWN,BOT_RT_STRETCH,BOT_RT_SCRATCH};
 int rt=own[c&3];
 *at=40+(int)(hi_hash((c&255u)+77u)%13u);*len=(int)(bot_routine_len[rt]*HI_LIFE_HZ+.5f);
 return rt;
}
/* Tick n (ticks since the clock began): a trick's frame (>0: its number in the cycle, 1-based) or rest (0) with how long
 * his last trick ended ago, in ticks. */
static inline int hi_life_where(int64_t n,int*rt,int*since){
 unsigned c=(unsigned)(n>>7)&255u;int k=(int)(n&(HI_LIFE_CYCLE-1)),at,len;
 *rt=hi_life_trick(c,&at,&len);
 if(k>=at&&k<at+len){*since=0;return k-at+1;}
 if(k>=at+len){*since=k-at-len;return 0;}
 int pat,plen;hi_life_trick((c+255u)&255u,&pat,&plen);   /* before today's: since the last cycle's */
 *since=k+HI_LIFE_CYCLE-pat-plen;return 0;
}
/* What the picture at tick n is, so that two ticks with the same key look the same: a trick's frame is its own; at rest
 * the breath and the blink. */
static inline unsigned hi_life_key(int64_t n){
 int rt,since,f=hi_life_where(n,&rt,&since);
 if(f)return 0x100u+(unsigned)(n&(HI_LIFE_CYCLE-1));
 unsigned c=(unsigned)(n>>7)&255u,q=(unsigned)(n&(HI_LIFE_CYCLE-1))>>5;
 bool blink=(int)(n&31)==6+(int)(hi_hash(c*4u+q+0x51u)%19u);
 return (helper_breath_up((float)since*(1.f/HI_LIFE_HZ))?1u:0u)|(blink?2u:0u);
}
/* The step for the clock at `time` seconds (scene time) with `idle` seconds since the last touch. */
static inline uint16_t hi_life_step(float time,float idle){
 if(idle>=BOT_NAP_S){int m=(int)(idle-BOT_NAP_S);return (uint16_t)(HI_LIFE_ASLEEP|(unsigned)(m<4?m:4+(m-4)%20));}
 int64_t n=time>0.f?(int64_t)(time*HI_LIFE_HZ):0,at=n;
 unsigned key=hi_life_key(n);
 while(at>0&&n-at<64&&hi_life_key(at-1)==key)at--;    /* his picture began here */
 return (uint16_t)((unsigned)at&HI_LIFE_MASK);
}
/* Rest: the blink needs a clock of the Ask page's idle where he is not mid-wag, burst, glance or ear flick at the same
 * time as the open-eyed one, and the same tail: two clocks a whole number of tail sways apart. */
#define HI_LIFE_T_OPEN 5.073f
#define HI_LIFE_T_BLINK 7.49f
static inline bot_pose hi_bot_life(int ox,unsigned step){
 bot_pose b=hi_bot_base(ox,false,BOT_IDLE,HI_LIFE_T_OPEN);
 if(step&HI_LIFE_ASLEEP){                                    /* lying down, then sleeping: the Ask page's nap */
  unsigned m=step&HI_LIFE_MASK;
  if(m<4)b.idle_s=BOT_NAP_S+(float)m;
  else{unsigned q=m-4;b.idle_s=BOT_NAP_S+BOT_LIE_S+(float)(q%5);b.t=b.mood_t=(float)q;}
  return b;
 }
 unsigned n=step&HI_LIFE_MASK;int rt,since,f=hi_life_where((int64_t)n,&rt,&since);
 if(f){b.routine=rt;b.routine_s=(float)(f-1)*(1.f/HI_LIFE_HZ)+.001f;return b;}
 unsigned key=hi_life_key((int64_t)n);
 b.breath_s=key&1u?1.f:0.f;
 if(key&2u)b.t=b.mood_t=HI_LIFE_T_BLINK;
 return b;
}
/* t: his clock (a loading Ask tile's doze step in seconds; a ready one's life step at HI_LIFE_HZ; a closed one sleeps). */
static inline bot_pose hi_bot_pose(int ox,int state,float t){
 if(state==HI_ON)return hi_bot_life(ox,(unsigned)(t*HI_LIFE_HZ)&HI_LIFE_MASK);
 return hi_bot_base(ox,state==HI_OFF,state==HI_OFF?BOT_SLEEP:BOT_LOADING,state==HI_LOADING?t:.6f);
}
/* The grid's rows: Kotaro never draws outside them on Home. */
#define HI_BOT_Y0 ((int)floorf(HI_BOT_CY+BOT_BOTTOM*HI_BOT_U)-BOT_GH*7)
#define HI_BOT_Y1 ((int)floorf(HI_BOT_CY+BOT_BOTTOM*HI_BOT_U))

/* ---- Sparkles: the page's still water ----
 * The style's own water at a fixed moment, drawn exactly as the page draws it, without bubbles. For Deep only its water
 * functions run: sp_style_draw would also step the Deep bubble list from that moment and so restart the live bubbles. */
#define HI_SPARKLE_TIME 21.4f
static inline int home_tile_sparkle_style(void){return SP_STYLE_OPEN;}
static inline void home_sparkle_still(uint16_t*p,int style){
 if(style==SP_DEEP){sp_deep_init();sp_deep_water(HI_SPARKLE_TIME,0);int n=sp_deep_sprite_n;sp_deep_sprite_n=0;sp_deep_compose(p,HI_W,256);sp_deep_sprite_n=n;return;}
 sparkles_state sc;memset(&sc,0,sizeof sc);sc.time=HI_SPARKLE_TIME;sc.style=sc.style_from=style;
 sp_style_draw(style,&sc,p,HI_W,256);
}

/* The rows [y0,y1) a tile's picture can reach; outside them it is plain paper. */
static inline void home_icon_band(int kind,int*y0,int*y1){
 switch(kind){
 case TILE_ICON_SPARKLES:*y0=0;*y1=HI_H;break;
 case TILE_ICON_BOTS:*y0=HI_BOT_Y0;*y1=HI_BOT_Y1;break;
 case TILE_ICON_SENSORS:*y0=(int)floorf(HI_GY-hi_house_shape.h*.5f-HI_GLOW);*y1=(int)ceilf(HI_GY+hi_house_shape.h*.5f+HI_GLOW);break;
 default:*y0=(int)floorf(HI_GY-hi_gear_shape.tip-1.f);*y1=(int)ceilf(HI_GY+hi_gear_shape.tip+1.f);break;
 }
}
/* Paint the graphic of `sp` over the paper already in the frame, the page's left edge at frame column ox (Sparkles:
 * the whole frame, at ox 0 only). */
static inline void home_icon_draw(uint16_t*p,int ox,const home_icon_spec*sp){
 hi_ctx k=hi_ctx_of(sp);
 if(k.kind==TILE_ICON_SPARKLES){if(!ox)home_sparkle_still(p,sp->style);}
 else if(k.kind==TILE_ICON_BOTS){
  bot_pose b=sp->state==HI_ON?hi_bot_life(ox,sp->step):hi_bot_pose(ox,sp->state,(float)sp->step*(1.f/HI_DOZE_HZ));bot_art_draw(p,&b);}
 else if(k.kind==TILE_ICON_SENSORS)hi_house(p,ox,&k,&hi_house_shape);
 else hi_gear(p,ox,&k,&hi_gear_shape);
}

/* ---- row copies ---- */
static inline uint32_t hi_spread(uint16_t c){return ((uint32_t)c|((uint32_t)c<<16))&0x07E0F81Fu;}
static inline uint16_t hi_squeeze(uint32_t s){return (uint16_t)(s|(s>>16));}
/* bg + (fg - bg) x a/32 per channel */
static inline uint16_t hi_mix565(uint16_t bg,uint32_t fg_spread,unsigned a){
 uint32_t b=hi_spread(bg);return hi_squeeze((b+(((fg_spread-b)*a)>>5))&0x07E0F81Fu);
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
static inline void home_icon_paper(uint16_t*p,uint16_t c){for(int y=0;y<HI_H;y++)hi_fill_span(p+y*HI_W,0,HI_W,c);}

/* ---- the owner-scoped cache ---- */
static uint16_t*home_icon_store;                                   /* every tile's band of rows, or NULL = paint directly */
static struct {uint64_t key;bool valid;} home_icon_slot[HOME_TILES];
static unsigned home_icon_builds;                                  /* pictures painted for the cache (diagnostics, tests) */
static inline size_t home_icon_slot_px(int i){                     /* where tile i's rows start in the store */
 size_t at=0;
 for(int j=0;j<i&&j<HOME_TILES;j++){int y0,y1;home_icon_band(home_tiles[j].icon,&y0,&y1);at+=(size_t)(y1-y0)*HI_W;}
 return at;
}
static inline size_t home_icons_store_px(void){return home_icon_slot_px(HOME_TILES);}
#ifndef ESP_PLATFORM
static uint16_t home_icon_host_store[(size_t)HOME_TILES*SPARKLES_PIXELS];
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
/* The doze step is in the high half: a picture whose low half matches is right but for it. */
static inline uint64_t home_icon_key(const home_icon_spec*sp){
 return (uint64_t)sp->paper|((uint64_t)(sp->kind&7)<<16)|((uint64_t)(sp->state&7)<<19)|((uint64_t)(sp->mode&3)<<22)|
  ((uint64_t)(sp->style&15)<<24)|((uint64_t)sp->step<<32);
}
/* Paint tile i's picture into its slot, using the frame as the canvas (the frame is painted afterwards). False when
 * there is no storage. */
static inline bool home_icon_build(uint16_t*frame,int i,const home_icon_spec*sp){
 uint16_t*store=home_icon_storage();
 if(!store||i<0||i>=HOME_TILES)return false;
 int y0,y1;home_icon_band(sp->kind,&y0,&y1);
 if(sp->kind!=TILE_ICON_SPARKLES)for(int y=y0;y<y1;y++)hi_fill_span(frame+y*HI_W,0,HI_W,sp->paper);
 home_icon_draw(frame,0,sp);
 memcpy(store+home_icon_slot_px(i),frame+(size_t)y0*HI_W,(size_t)(y1-y0)*HI_W*sizeof *store);
 home_icon_slot[i].key=home_icon_key(sp);home_icon_slot[i].valid=true;home_icon_builds++;
 return true;
}
static inline bool home_icon_ready(int i,const home_icon_spec*sp){
 return home_icon_storage()&&i>=0&&i<HOME_TILES&&home_icon_slot[i].valid&&home_icon_slot[i].key==home_icon_key(sp);
}
/* Good enough while the strip moves or a finger is down (sp->hold): the picture is right but for the step (a step waits
 * for the strip to rest and the finger to lift). */
static inline bool home_icon_usable(int i,const home_icon_spec*sp,bool moving){
 return home_icon_ready(i,sp)||((moving||sp->hold)&&home_icon_storage()&&i>=0&&i<HOME_TILES&&home_icon_slot[i].valid&&(uint32_t)home_icon_slot[i].key==(uint32_t)home_icon_key(sp));
}
static inline bool home_icon_visible(int i,int tile,int drag){int x=(i-tile)*HI_W+drag;return x<HI_W&&x+HI_W>0;}
/* Before a frame is painted: finish the picture of every tile in view. Returns the pictures painted. Never a
 * neighbour's: painting one takes longer than several frames, and this runs in the middle of a swipe. */
static inline int home_icons_prepare(uint16_t*frame,const home_icon_spec*sp,int tile,int drag){
 int built=0;
 for(int i=0;i<HOME_TILES;i++)if(home_icon_visible(i,tile,drag)&&!home_icon_usable(i,&sp[i],drag!=0)&&home_icon_build(frame,i,&sp[i]))built++;
 return built;
}
/* While the screen is still: paint one missing picture, the nearest tile first, on `canvas` (a frame nobody is
 * showing or sending). Returns the tile painted, -1 when all are ready. So a swipe only copies rows. */
static inline int home_icons_idle(uint16_t*canvas,const home_icon_spec*sp,int tile){
 for(int d=0;d<HOME_TILES;d++)for(int sgn=1;sgn>=-1;sgn-=2){
  int i=tile+sgn*d;
  if(i<0||i>=HOME_TILES||home_icon_usable(i,&sp[i],true))continue;  /* a picture right but for its step stays: the shown tile's step is the frame's job, a neighbour's waits */
  return home_icon_build(canvas,i,&sp[i])?i:-1;
 }
 return -1;
}
/* Move every row of the frame x columns (the whole-frame Sparkles picture to its place in a swipe). */
static inline void hi_shift_rows(uint16_t*p,int x){
 if(!x||x>=HI_W||x<=-HI_W)return;
 for(int y=0;y<HI_H;y++){uint16_t*row=p+y*HI_W;
  if(x>0)memmove(row+x,row,(size_t)(HI_W-x)*sizeof *row);else memmove(row,row-x,(size_t)(HI_W+x)*sizeof *row);}
}
/* The strip: every page in view at its place, `drag` px off tile `tile`. A cached page is rows of memcpy (the paper
 * fill outside its band); without its picture a page is painted straight in, the same pixels. */
static inline void home_icons_strip(uint16_t*p,const home_icon_spec*sp,int tile,int drag){
 int xs[HOME_TILES];bool use[HOME_TILES];
 for(int i=0;i<HOME_TILES;i++){xs[i]=(i-tile)*HI_W+drag;use[i]=home_icon_visible(i,tile,drag)&&home_icon_usable(i,&sp[i],drag!=0);}
 for(int i=0;i<HOME_TILES;i++)if(home_icon_visible(i,tile,drag)&&!use[i]&&sp[i].kind==TILE_ICON_SPARKLES){
  home_icon_draw(p,0,&sp[i]);hi_shift_rows(p,xs[i]);break;}               /* first: it takes the whole frame */
 int lo=xs[0]<0?0:(xs[0]>HI_W?HI_W:xs[0]),hi=xs[HOME_TILES-1]+HI_W;hi=hi>HI_W?HI_W:(hi<0?0:hi);
 if(lo>0||hi<HI_W)for(int y=0;y<HI_H;y++){                              /* pulled past either end: paper beyond it */
  hi_fill_span(p+y*HI_W,0,lo,sp[tile].paper);hi_fill_span(p+y*HI_W,hi<lo?lo:hi,HI_W,sp[tile].paper);}
 for(int i=0;i<HOME_TILES;i++){
  if(!home_icon_visible(i,tile,drag)||(!use[i]&&sp[i].kind==TILE_ICON_SPARKLES))continue;
  int x=xs[i],a=x<0?0:x,b=x+HI_W>HI_W?HI_W:x+HI_W,y0=0,y1=0;
  if(use[i])home_icon_band(sp[i].kind,&y0,&y1);
  const uint16_t*src=use[i]?home_icon_store+home_icon_slot_px(i):NULL;
  for(int y=0;y<HI_H;y++){uint16_t*row=p+y*HI_W;
   if(y>=y0&&y<y1)memcpy(row+a,src+(size_t)(y-y0)*HI_W+(a-x),(size_t)(b-a)*sizeof *row);
   else hi_fill_span(row,a,b,sp[i].paper);}
  if(!use[i])home_icon_draw(p,x,&sp[i]);
 }
}
