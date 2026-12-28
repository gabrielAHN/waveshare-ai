#pragma once
/* Sparkles style "Deep": looking up through dark water at the sun, one bubble per open Hermes session.
 * Included by sparkles.h only (it uses sp_random / sp_smooth / sp_mask from there).
 *   working session = a large bubble that keeps rising and wraps round to the bottom
 *   idle session    = a smaller, dimmer bubble that hovers at its own depth
 *   new session     = enters from below; closed session = its bubble swells and pops
 * Nothing else in the scene looks like a bubble, so the number of bubbles is the number of sessions.
 * A finger pushes bubbles aside; it never makes new ones.
 * Memory: 52 KB of tables (PSRAM on the board) + the shared 41 KB mask. Deep allocates neither the noise
 * water (64 KB), the sprite cache (281 KB) nor the colour keyframes (124 KB) of Sea and Sunset.
 * The scene is grey, so a frame is an 8-bit light grid (93x113), smoothly doubled to 2 px cells with the
 * bubble mask on top and mapped through one dithered RGB565 palette. Those two loops are written in Blood
 * (blood/src/sparkles_kernels.blood); the C versions below are the reference the host tests run. */
#define SP_DEEP 2
#define SP_DEEP_MAX 128
#define SP_DEEP_W (SPARKLES_W/4+1)   /* grid corners, so every 2 px cell lies between two of them */
#define SP_DEEP_H (SPARKLES_H/4+1)
#define SP_DEEP_CELLS (SP_DEEP_W*SP_DEEP_H)
#define SP_DEEP_BEAMS 1024
#define SP_DEEP_SUN_X 184.f
#define SP_DEEP_SUN_Y 56.f
#define SP_DEEP_POP .35f        /* seconds a closed session's bubble takes to pop */
typedef struct {uint32_t key;float x,y,work,gone,born;} sp_deep_bubble;  /* gone: seconds since closed, <0 = open */
static sp_deep_bubble *sp_deep_b;
static unsigned sp_deep_n;
static float sp_deep_time=-1;
static uint16_t *sp_deep_angle;          /* beam index per backdrop cell */
static uint8_t *sp_deep_glow,*sp_deep_reach,*sp_deep_grid;
#define SP_DEEP_PAL 512
static uint16_t sp_deep_pal[SP_DEEP_PAL]; /* brightness + dither -> LCD-order RGB565 */
static uint8_t sp_deep_beam[SP_DEEP_BEAMS];
#define SP_DEEP_RINGS 6
#define SP_DEEP_RING_STEPS 80            /* 0..1.25 of (d/R)^2 */
static uint8_t sp_deep_ring[SP_DEEP_RINGS][SP_DEEP_RING_STEPS];
static inline uint32_t sp_deep_key(uint64_t id){return sp_hash((uint32_t)id^sp_hash((uint32_t)(id>>32)+0x9e3779b9u));}
static inline float sp_deep_ring_radius(int k){return 3.f+k*2.6f;}  /* mask cells */
static inline void sp_deep_init(void){
 if(sp_deep_angle)return;
 /* One block, so malloc places it in PSRAM (over the internal-heap threshold). */
 uint8_t*m=malloc(SP_DEEP_CELLS*5u);sp_deep_b=calloc(SP_DEEP_MAX,sizeof*sp_deep_b);assert(m&&sp_deep_b);
 uint16_t*angle=(uint16_t*)(void*)m;sp_deep_glow=m+SP_DEEP_CELLS*2;sp_deep_reach=m+SP_DEEP_CELLS*3;sp_deep_grid=m+SP_DEEP_CELLS*4;
 for(int i=0;i<SP_DEEP_PAL;i++){int v=i<6?0:(i>255?255:i-6+i*6/255);  /* silver, a breath cooler than grey; unlit water stays off */
  sp_deep_pal[i]=sp_pack_lcd((unsigned)(v*243/255),(unsigned)(v*250/255),(unsigned)v);}
 for(int j=0;j<SP_DEEP_H;j++)for(int i=0;i<SP_DEEP_W;i++){
  float dx=i*4-SP_DEEP_SUN_X,dy=j*4-SP_DEEP_SUN_Y,r=sqrtf(dx*dx+dy*dy),v=j*4*(1.f/SPARKLES_H);
  float depth=1-.95f*sp_smooth((v-.42f)*(1.f/.58f));   /* light dies out toward the bottom */
  float top=.72f+.28f*sp_smooth(v*(1.f/.14f));          /* slight vignette at the surface */
  float glow=r<28?1:.80f*expf(-(r-28)*(1.f/46.f))+.20f*expf(-(r-28)*(1.f/170.f));
  float a=atan2f(dx,dy);                                /* 0 = straight down */
  int k=j*SP_DEEP_W+i;
  angle[k]=(uint16_t)sp_clamp((a+3.14159265f)*(SP_DEEP_BEAMS/6.2831853f),0,SP_DEEP_BEAMS-1);
  sp_deep_glow[k]=(uint8_t)(sp_clamp(glow*(.30f+.70f*depth)*top*250.f+9.f*depth,0,255));
  /* beams start at the rim of the sun, carry furthest and fade out near the floor and behind the sun */
  float carry=sp_smooth((r-30)*(1.f/90.f))*expf(-r*(1.f/250.f))*depth*(1-sp_smooth((fabsf(a)-1.2f)*(1.f/.8f)));
  sp_deep_reach[k]=(uint8_t)(sp_clamp(carry*top*300.f,0,255));
 }
 for(int k=0;k<SP_DEEP_RINGS;k++){
  /* rim at .9 R, never thinner than one mask cell; a faint body inside */
  float width=fmaxf(.075f,.62f/sp_deep_ring_radius(k));
  for(int q=0;q<SP_DEEP_RING_STEPS;q++){
   float d=sqrtf((q+.5f)*(1.25f/SP_DEEP_RING_STEPS)),e=(d-.88f)/width,edge=1-sp_smooth((d-.96f)*(1.f/.14f));
   sp_deep_ring[k][q]=(uint8_t)(sp_clamp((.92f*expf(-e*e)+.05f+.13f*d*d*d)*edge,0,1)*255);
  }
 }
 sp_deep_angle=angle;
}
static inline float sp_deep_noise1(float x,uint32_t salt){
 float f=floorf(x);uint32_t i=(uint32_t)(int32_t)f;float u=sp_smooth(x-f);
 return sp_random(i*0x9e3779b9u+salt)*(1-u)+sp_random((i+1)*0x9e3779b9u+salt)*u;
}
/* Beams: two irregular combs drifting past each other, so shafts brighten, narrow and vanish. */
static inline void sp_deep_beams(float t){
 for(int i=0;i<SP_DEEP_BEAMS;i++){
  float a=sp_deep_noise1(i*(1.f/27.f)+t*.10f,11),b=sp_deep_noise1(i*(1.f/13.f)-t*.16f,29),c=sp_deep_noise1(i*(1.f/61.f)+t*.05f,47);
  float v=a*(.55f+.45f*b)*(.45f+.55f*c);v=sp_clamp((v-.17f)*2.6f,0,1);
  sp_deep_beam[i]=(uint8_t)(v*v*(3-2*v)*255);
 }
}
/* The two hot loops. On the board deep_light is a Blood kernel (WAVESHARE_AI_BLOOD_KERNELS, set by the device
 * build); every buffer comes with its length and a short one returns 1 without writing. deep_light_c is the
 * reference: host builds draw with it and sp_deep_kernel_check compares the two on the board. */
#if WAVESHARE_AI_BLOOD_KERNELS
extern uint32_t deep_light(const uint16_t*angle,uint32_t angle_n,const uint8_t*glow,uint32_t glow_n,const uint8_t*reach,uint32_t reach_n,
 const uint8_t*beam,uint32_t beam_n,uint8_t*out,uint32_t out_n);
#else
#define deep_light deep_light_c
#endif
static inline uint32_t deep_light_c(const uint16_t*angle,uint32_t angle_n,const uint8_t*glow,uint32_t glow_n,const uint8_t*reach,uint32_t reach_n,
 const uint8_t*beam,uint32_t beam_n,uint8_t*out,uint32_t out_n){
 if(out_n>16384||angle_n<out_n||glow_n<out_n||reach_n<out_n||beam_n!=SP_DEEP_BEAMS)return 1;
 for(uint32_t i=0;i<out_n;i++){uint32_t v=glow[i]+(((uint32_t)beam[angle[i]&(SP_DEEP_BEAMS-1)]*reach[i])>>8);out[i]=(uint8_t)(v>255?255:v);}
 return 0;
}
/* One row of 2x2 px cells: grid rows `top` and `below` (the same row on even cell rows) doubled in x, the
 * bubble mask lifting it toward white, then dither (4 packed bytes, one per cell column) and palette. */
static inline uint32_t deep_row(const uint8_t*top,uint32_t top_n,const uint8_t*below,uint32_t below_n,const uint8_t*mask,uint32_t mask_n,
 const uint16_t*pal,uint32_t pal_n,uint32_t dither,uint32_t*out,uint32_t out_n){
 uint32_t half=out_n>>1;
 if(out_n>1024||(out_n&1)||top_n<=half||below_n<=half||mask_n<out_n||pal_n!=SP_DEEP_PAL)return 1;
 uint32_t left=(uint32_t)top[0]+below[0];
 for(uint32_t c=0;c<half;c++){   /* two cells per step: on a grid corner, then half way to the next */
  uint32_t right=(uint32_t)top[c+1]+below[c+1],step=dither>>((c&1)*16),v0=left>>1,v1=(left+right)>>2,m0=mask[2*c],m1=mask[2*c+1];
  if(m0)v0+=((255-v0)*m0)>>8;
  if(m1)v1+=((255-v1)*m1)>>8;
  uint32_t p0=pal[(v0+(step&7))&(SP_DEEP_PAL-1)],p1=pal[(v1+((step>>8)&7))&(SP_DEEP_PAL-1)];
  out[2*c]=p0|(p0<<16);out[2*c+1]=p1|(p1<<16);left=right;
 }
 return 0;
}
#define SP_DEEP_WATER .12f    /* seconds between two beam updates; they drift a fraction of a cell in that time */
static float sp_deep_water_time=-1;
static inline void sp_deep_water(float t){
 if(sp_deep_water_time>=0&&t>=sp_deep_water_time&&t-sp_deep_water_time<SP_DEEP_WATER)return;
 sp_deep_water_time=t;
 sp_deep_beams(t);
 uint32_t bad=deep_light(sp_deep_angle,SP_DEEP_CELLS,sp_deep_glow,SP_DEEP_CELLS,sp_deep_reach,SP_DEEP_CELLS,sp_deep_beam,SP_DEEP_BEAMS,sp_deep_grid,SP_DEEP_CELLS);
 assert(!bad);(void)bad;
}
/* Backdrop brightness 0..255 at panel pixel x,y (crossfades to and from the other styles). */
static inline int sp_deep_light_at(int x,int y){return sp_deep_grid[(y>>2)*SP_DEEP_W+(x>>2)];}
#if WAVESHARE_AI_BLOOD_KERNELS&&defined(HELPER_VOICE_SELFTEST)
#include "esp_attr.h"
#include "esp_timer.h"
/* Test build: Blood (us[0]) and C (us[1]) over one real frame. Returns the number of differing bytes. */
static inline unsigned sp_deep_kernel_check(int64_t us[2]){
 static EXT_RAM_BSS_ATTR uint8_t grid[SP_DEEP_CELLS];unsigned bad=0;
 /* Whoever runs second finds the buffers in the cache: swap the order every check. */
 static unsigned turn;us[0]=us[1]=0;
 for(int k=0;k<2;k++){
  int64_t t0=esp_timer_get_time();int blood=(k^(int)(turn&1))==0;
  if(blood)deep_light(sp_deep_angle,SP_DEEP_CELLS,sp_deep_glow,SP_DEEP_CELLS,sp_deep_reach,SP_DEEP_CELLS,sp_deep_beam,SP_DEEP_BEAMS,sp_deep_grid,SP_DEEP_CELLS);
  else deep_light_c(sp_deep_angle,SP_DEEP_CELLS,sp_deep_glow,SP_DEEP_CELLS,sp_deep_reach,SP_DEEP_CELLS,sp_deep_beam,SP_DEEP_BEAMS,grid,SP_DEEP_CELLS);
  us[blood?0:1]+=esp_timer_get_time()-t0;
 }
 for(unsigned i=0;i<SP_DEEP_CELLS;i++)bad+=grid[i]!=sp_deep_grid[i];
 turn++;
 return bad;
}
#endif
/* The whole frame: every cell row is built once in internal RAM and copied to its two panel rows. */
static inline void sp_deep_compose(uint16_t*out,unsigned stride){
 static const uint32_t bayer[4]={0x05010400u,0x03070206u,0x04000501u,0x02060307u};   /* 0..7, 4x4 ordered */
 static uint32_t row[SP_MW];
 for(int y=0;y<SP_MH;y++){
  const uint8_t*top=sp_deep_grid+(y>>1)*SP_DEEP_W,*below=top+(y&1)*SP_DEEP_W;
  uint32_t bad=deep_row(top,SP_DEEP_W,below,SP_DEEP_W,sp_mask+y*SP_MW,SP_MW,sp_deep_pal,SP_DEEP_PAL,bayer[y&3],row,SP_MW);
  assert(!bad);(void)bad;
  memcpy(out+2*y*stride,row,sizeof row);memcpy(out+(2*y+1)*stride,row,sizeof row);
 }
}
/* A session's own traits, all from its id: a lane at the lower left or up the right side (a few in the
 * middle), a hover depth and a size. */
static inline float sp_deep_lane(uint32_t k){
 float r=sp_random(k+1),u=sp_random(k+2);
 return r<.45f?SPARKLES_W*(.08f+.30f*u):(r<.86f?SPARKLES_W*(.64f+.28f*u):SPARKLES_W*(.40f+.22f*u));
}
static inline float sp_deep_depth(uint32_t k){return 186.f+212.f*sp_random(k+3);}
/* Many sessions share the water: bubbles shrink so the total area stays bounded. */
static inline float sp_deep_crowd(unsigned n){return n<=10?1.f:fmaxf(sqrtf(10.f/n),.36f);}
static inline float sp_deep_radius(uint32_t k,float work,float crowd){
 float r=sp_random(k+4);return fmaxf(((10.f+4.f*r)+(10.f+8.f*r)*work)*crowd,6.f);  /* idle 10..14, working 20..32 px */
}
/* Match the bubbles to the open sessions, then move them by the time that passed. */
static inline void sp_deep_step(const sparkles_state*s,float now,float crowd){
 unsigned count=s->bubble_ids?(s->bubble_count>SP_DEEP_MAX?SP_DEEP_MAX:s->bubble_count):0;
 bool fresh=sp_deep_time<0||now<sp_deep_time||now-sp_deep_time>2.f;   /* page just opened: already in place */
 float dt=fresh?0:sp_clamp(now-sp_deep_time,0,.25f);sp_deep_time=now;
 if(fresh)sp_deep_n=0;
 for(unsigned i=0;i<sp_deep_n;i++)if(sp_deep_b[i].gone<0)sp_deep_b[i].gone=0;   /* closed unless listed below */
 for(unsigned i=0;i<count;i++){
  uint32_t key=sp_deep_key(s->bubble_ids[i]);float want=s->bubble_idle&&s->bubble_idle[i]?0.f:1.f;
  sp_deep_bubble*b=NULL;
  for(unsigned j=0;j<sp_deep_n&&!b;j++)if(sp_deep_b[j].key==key)b=&sp_deep_b[j];
  if(!b){
   if(sp_deep_n==SP_DEEP_MAX){   /* full: a popping bubble gives up its place */
    for(unsigned j=0;j<sp_deep_n&&!b;j++)if(sp_deep_b[j].gone>0)b=&sp_deep_b[j];
    if(!b)continue;
   }else b=&sp_deep_b[sp_deep_n++];
   *b=(sp_deep_bubble){key,sp_deep_lane(key),fresh?(want>0?120.f+300.f*sp_random(key+5):sp_deep_depth(key)):SPARKLES_H+34.f,want,-1,now};
  }
  b->gone=-1;b->work+=(want-b->work)*(1-expf(-dt*1.8f));
 }
 unsigned keep=0;
 for(unsigned i=0;i<sp_deep_n;i++){
  sp_deep_bubble b=sp_deep_b[i];
  if(b.gone>=0){b.gone+=dt;if(b.gone>=SP_DEEP_POP||fresh)continue;}
  float rise=(30.f+22.f*sp_random(b.key+6))*b.work;                              /* px/s */
  float hover=sp_clamp((sp_deep_depth(b.key)-b.y)*.7f,-70.f,26.f)*(1-b.work);      /* back to its depth */
  b.y+=(hover-rise)*dt;
  if(b.y<40.f)b.y+=SPARKLES_H-26.f;                                              /* dissolved in the light: from below again */
  sp_deep_b[keep++]=b;
 }
 sp_deep_n=keep;
 /* Bubbles that touch drift apart sideways, so each session stays countable. */
 for(unsigned i=0;i<sp_deep_n;i++)for(unsigned j=i+1;j<sp_deep_n;j++){
  sp_deep_bubble*a=&sp_deep_b[i],*b=&sp_deep_b[j];float dy=b->y-a->y,dx=b->x-a->x;
  float want=2.15f*crowd*(11.f+8.f*(a->work+b->work));
  if(dy>want||dy<-want||dx>want||dx<-want||dx*dx+dy*dy>=want*want)continue;
  float push=(want-sqrtf(dx*dx+dy*dy))*(fresh?.5f:sp_clamp(dt*1.6f,0,.5f))*(dx<0||(dx==0&&a->key<b->key)?-1.f:1.f);
  a->x=sp_clamp(a->x-push,24.f,SPARKLES_W-24.f);b->x=sp_clamp(b->x+push,24.f,SPARKLES_W-24.f);
 }
}
/* One bubble into the half-resolution mask: bright rim (brighter toward the light), faint body, a
 * specular spot on the side that faces the sun and a soft counter-glint opposite. Sub-cell positions keep
 * slow bubbles gliding instead of stepping. */
static inline void sp_deep_stamp(float px,float py,float radius,float alpha){
 float R=radius*.5f,cx=px*.5f,cy=py*.5f,out=R*1.12f;
 int x0=(int)(cx-out),x1=(int)(cx+out)+1,y0=(int)(cy-out),y1=(int)(cy+out)+1;
 x0=x0<0?0:x0;y0=y0<0?0:y0;x1=x1>=SP_MW?SP_MW-1:x1;y1=y1>=SP_MH?SP_MH-1:y1;
 if(alpha<=.004f||R<1||x0>x1||y0>y1)return;
 int ring=(int)((R-sp_deep_ring_radius(0))*(1.f/2.6f)+.5f);ring=ring<0?0:(ring>=SP_DEEP_RINGS?SP_DEEP_RINGS-1:ring);
 const uint8_t*lut=sp_deep_ring[ring];
 float inv=1.f/R,inv2=inv*inv,hs=fmaxf(.17f,.95f*inv),hk=1.f/(hs*hs),amp=sp_clamp(alpha,0,1);
 float sx=SP_DEEP_SUN_X-px,sy=SP_DEEP_SUN_Y-py,sl=1.f/sqrtf(sx*sx+sy*sy+1.f);sx*=sl;sy*=sl;   /* toward the sun */
 for(int y=y0;y<=y1;y++){
  float dy=y-cy,v=dy*inv;uint8_t*row=sp_mask+y*SP_MW;
  for(int x=x0;x<=x1;x++){
   float dx=x-cx,q=(dx*dx+dy*dy)*inv2;if(q>=1.25f)continue;
   float u=dx*inv,a=lut[(int)(q*(SP_DEEP_RING_STEPS/1.25f))]*(.66f+.44f*(u*sx+v*sy))*amp;
   float hx=u-.55f*sx,hy=v-.55f*sy,h=1-(hx*hx+hy*hy)*hk;if(h>0)a+=h*h*235.f*amp;
   float gx=u+.62f*sx,gy=v+.62f*sy,g=1-(gx*gx+gy*gy)*hk*.7f;if(g>0)a+=g*g*70.f*amp;
   unsigned k=a>=255.f?255u:(unsigned)a;if(k>row[x])row[x]=(uint8_t)k;
  }
 }
}
static inline void sp_deep_bubbles(const sparkles_state*s,float now){
 float crowd=sp_deep_crowd(s->bubble_count);sp_deep_step(s,now,crowd);
 float fx=(s->touch_x+1)*.5f*(SPARKLES_W-1),fy=(s->touch_y+1)*.5f*(SPARKLES_H-1);
 for(unsigned i=0;i<sp_deep_n;i++){
  const sp_deep_bubble*b=&sp_deep_b[i];float ph=sp_random(b->key+7)*6.2831853f,r=sp_deep_radius(b->key,b->work,crowd);
  float x=b->x+sinf(now*(.55f+.5f*b->work)+ph)*(4.f+5.f*b->work),y=b->y+sinf(now*.8f+ph*1.7f)*4.f*(1-b->work);
  x=sp_clamp(x,r+4,SPARKLES_W-r-4);
  float a=(.74f+.26f*b->work)*sp_smooth((b->y-40.f)*(1.f/40.f));
  if(b->gone>=0){float u=b->gone*(1.f/SP_DEEP_POP);r*=1+.55f*u;a*=(1-u)*(1-u);}
  if(s->strength>.002f){   /* the finger parts the bubbles; they drift back as its strength fades */
   float dx=x-fx,dy=y-fy,d=sqrtf(dx*dx+dy*dy),f=sp_clamp(1-d*(1.f/112.f),0,1)*s->strength*58.f;
   if(d<1){dx=1;dy=0;d=1;}
   x+=dx/d*f;y+=dy/d*f;
  }
  sp_deep_stamp(x,y,r,a);
 }
}
