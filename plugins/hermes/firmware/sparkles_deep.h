#pragma once
/* Sparkles style "Deep": looking up through dark water at the sun, one bubble per open Hermes session.
 * Included by sparkles.h only (it uses sp_random / sp_smooth / sp_mask from there).
 *   working session = a large bubble that keeps rising and wraps round to the bottom
 *   idle session    = a smaller, dimmer bubble that hovers at its own depth
 *   new session     = enters from below; closed session = its bubble swells and pops
 * Shapes follow the reference footage: domes with a flat base, flattened ovals, lopsided blobs, joined pairs and
 * near-round beads, all wobbling as they rise; idle ones are partly out of focus. A working bubble pulls a short
 * string of tiny beads.
 *   finger down     = fizz: a few large bubbles and a cloud of small ones burst from the contact and rise for about
 *                     two seconds, while the session bubbles near it are pushed aside and shake
 * Fizz stays smaller than a working session's bubble and is soon gone, so sessions remain countable.
 * The Home tile (home_icons.h, home_render.h) draws this same scene small: sp_deep_backdrop, sp_deep_step and
 * sp_deep_shade are shared with it.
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
static uint8_t sp_deep_ring[SP_DEEP_RINGS][SP_DEEP_RING_STEPS],sp_deep_soft[SP_DEEP_RING_STEPS],sp_deep_dot[SP_DEEP_RING_STEPS];
static inline uint32_t sp_deep_key(uint64_t id){return sp_hash((uint32_t)id^sp_hash((uint32_t)(id>>32)+0x9e3779b9u));}
static inline float sp_deep_ring_radius(int k){return 3.f+k*2.6f;}  /* mask cells */
/* What every bubble needs, on the page and on the Home tile: the list and the rim profiles. */
static inline void sp_deep_bubbles_init(void){
 if(sp_deep_b)return;
 for(int k=0;k<SP_DEEP_RINGS;k++){
  /* rim at .9 R, never thinner than one mask cell; a faint body inside */
  float width=fmaxf(.075f,.62f/sp_deep_ring_radius(k));
  for(int q=0;q<SP_DEEP_RING_STEPS;q++){
   float d=sqrtf((q+.5f)*(1.25f/SP_DEEP_RING_STEPS)),e=(d-.88f)/width,edge=1-sp_smooth((d-.96f)*(1.f/.14f));
   sp_deep_ring[k][q]=(uint8_t)(sp_clamp((.92f*expf(-e*e)+.05f+.13f*d*d*d)*edge,0,1)*255);
  }
 }
 for(int q=0;q<SP_DEEP_RING_STEPS;q++){   /* out of focus: a soft disc, a little brighter toward its edge */
  float d=sqrtf((q+.5f)*(1.25f/SP_DEEP_RING_STEPS)),e=(d-.72f)*(1.f/.20f);
  sp_deep_soft[q]=(uint8_t)(sp_clamp((.30f+.26f*expf(-e*e))*(1-sp_smooth((d-.62f)*(1.f/.48f))),0,1)*255);
  e=(d-.78f)*(1.f/.30f);                    /* too small for a ring: a bright bead, darker in the middle */
  sp_deep_dot[q]=(uint8_t)(sp_clamp((.34f+.48f*expf(-e*e))*(1-sp_smooth((d-.74f)*(1.f/.36f))),0,1)*255);
 }
 sp_deep_b=calloc(SP_DEEP_MAX,sizeof*sp_deep_b);assert(sp_deep_b);
}
/* The still part of the water at panel pixel (x,y): glow 0..1 (sun and haze), reach 0..1 (how strongly a beam
 * shows there) and the beam index (its angle from straight down). */
static inline int sp_deep_backdrop(float x,float y,float*glow_out,float*reach_out){
 float dx=x-SP_DEEP_SUN_X,dy=y-SP_DEEP_SUN_Y,r=sqrtf(dx*dx+dy*dy),v=y*(1.f/SPARKLES_H);
 float depth=1-.95f*sp_smooth((v-.42f)*(1.f/.58f));   /* light dies out toward the bottom */
 float top=.72f+.28f*sp_smooth(v*(1.f/.14f));          /* slight vignette at the surface */
 float glow=r<28?1:.80f*expf(-(r-28)*(1.f/46.f))+.20f*expf(-(r-28)*(1.f/170.f));
 float a=atan2f(dx,dy);                                /* 0 = straight down */
 *glow_out=sp_clamp(glow*(.30f+.70f*depth)*top*250.f+9.f*depth,0,255)*(1.f/255.f);
 /* beams start at the rim of the sun, carry furthest and fade out near the floor and behind the sun */
 float carry=sp_smooth((r-30)*(1.f/90.f))*expf(-r*(1.f/250.f))*depth*(1-sp_smooth((fabsf(a)-1.2f)*(1.f/.8f)));
 *reach_out=sp_clamp(carry*top*300.f,0,255)*(1.f/255.f);
 return (int)sp_clamp((a+3.14159265f)*(SP_DEEP_BEAMS/6.2831853f),0,SP_DEEP_BEAMS-1);
}
static inline void sp_deep_init(void){
 sp_deep_bubbles_init();
 if(sp_deep_angle)return;
 /* One block, so malloc places it in PSRAM (over the internal-heap threshold). */
 uint8_t*m=malloc(SP_DEEP_CELLS*5u);assert(m);
 uint16_t*angle=(uint16_t*)(void*)m;sp_deep_glow=m+SP_DEEP_CELLS*2;sp_deep_reach=m+SP_DEEP_CELLS*3;sp_deep_grid=m+SP_DEEP_CELLS*4;
 for(int i=0;i<SP_DEEP_PAL;i++){int v=i<6?0:(i>255?255:i-6+i*6/255);  /* silver, a breath cooler than grey; unlit water stays off */
  sp_deep_pal[i]=sp_pack_lcd((unsigned)(v*243/255),(unsigned)(v*250/255),(unsigned)v);}
 for(int j=0;j<SP_DEEP_H;j++)for(int i=0;i<SP_DEEP_W;i++){
  int k=j*SP_DEEP_W+i;float glow,reach;
  angle[k]=(uint16_t)sp_deep_backdrop(i*4,j*4,&glow,&reach);
  sp_deep_glow[k]=(uint8_t)(glow*255.f);sp_deep_reach[k]=(uint8_t)(reach*255.f);
 }
 sp_deep_angle=angle;
}
static inline float sp_deep_noise1(float x,uint32_t salt){
 float f=floorf(x);uint32_t i=(uint32_t)(int32_t)f;float u=sp_smooth(x-f);
 return sp_random(i*0x9e3779b9u+salt)*(1-u)+sp_random((i+1)*0x9e3779b9u+salt)*u;
}
/* Beams: two irregular combs drifting past each other, so shafts brighten, narrow and vanish. */
static inline float sp_deep_beam_at(int i,float t){
 float a=sp_deep_noise1(i*(1.f/27.f)+t*.10f,11),b=sp_deep_noise1(i*(1.f/13.f)-t*.16f,29),c=sp_deep_noise1(i*(1.f/61.f)+t*.05f,47);
 float v=a*(.55f+.45f*b)*(.45f+.55f*c);v=sp_clamp((v-.17f)*2.6f,0,1);
 return v*v*(3-2*v);
}
static inline void sp_deep_beams(float t){for(int i=0;i<SP_DEEP_BEAMS;i++)sp_deep_beam[i]=(uint8_t)(sp_deep_beam_at(i,t)*255);}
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
static inline void sp_deep_step(const uint64_t*ids,const uint8_t*idle,unsigned count,float now,float crowd){
 sp_deep_bubbles_init();
 count=ids?(count>SP_DEEP_MAX?SP_DEEP_MAX:count):0;
 bool fresh=sp_deep_time<0||now<sp_deep_time||now-sp_deep_time>2.f;   /* page just opened: already in place */
 float dt=fresh?0:sp_clamp(now-sp_deep_time,0,.25f);sp_deep_time=now;
 if(fresh)sp_deep_n=0;
 for(unsigned i=0;i<sp_deep_n;i++)if(sp_deep_b[i].gone<0)sp_deep_b[i].gone=0;   /* closed unless listed below */
 for(unsigned i=0;i<count;i++){
  uint32_t key=sp_deep_key(ids[i]);float want=idle&&idle[i]?0.f:1.f;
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
/* ---- shapes ----
 * A bubble's outline is q(u,v) = 1 in its own units (u,v = offset / radius). Round is q = u^2 + v^2; taking off a
 * share of Re/Im (u+iv)^2 flattens it, of (u+iv)^3 makes it lopsided: a few multiplies per pixel, no angles or
 * square roots. A joined pair is two round fields melted together (polynomial smooth minimum). */
enum {SP_DEEP_OVAL,SP_DEEP_CAP,SP_DEEP_LUMP,SP_DEEP_PAIR,SP_DEEP_BEAD,SP_DEEP_KINDS};   /* cap: a dome over a flat base, as large bubbles rise */
typedef struct {float a2x,a2y,a3x,a3y,ext,soft;int kind;float x1,y1,i1,x2,y2,i2;} sp_deep_shape;  /* ext: reach in radii */
static inline int sp_deep_kind(uint32_t k){float r=sp_random(k+8);return r<.24f?SP_DEEP_OVAL:(r<.54f?SP_DEEP_CAP:(r<.70f?SP_DEEP_LUMP:(r<.86f?SP_DEEP_PAIR:SP_DEEP_BEAD)));}
/* The outline now, for a bubble of `cells` pixels radius on its canvas: every bubble wobbles at its own pace; shake
 * 0..1 (a finger close by) makes it swing wider. Under four cells a bent outline is only a jagged one, so small
 * bubbles stay nearly round, as small bubbles do in water. */
static inline sp_deep_shape sp_deep_shape_of(uint32_t k,float t,float cells,float soft,float shake){
 sp_deep_shape h={0};h.kind=sp_deep_kind(k);h.soft=sp_clamp(soft,0,1);
 float bend=sp_clamp((cells-1.6f)*(1.f/2.6f),.12f,1);
 if(h.kind==SP_DEEP_PAIR&&cells<3.6f)h.kind=SP_DEEP_OVAL;
 float ph=sp_random(k+9)*6.2831853f,w=2.1f+1.7f*sp_random(k+10),o=sinf(t*w+ph),o2=sinf(t*w*1.37f+ph*2.1f),a2,a3=0;
 float tilt=(.38f+.5f*shake)*sinf(t*.9f+ph*1.3f);
 shake=sp_clamp(shake,0,1);
 if(h.kind==SP_DEEP_PAIR){
  float r2=.44f+.12f*sp_random(k+11),turn=ph+tilt,gap=.92f+.06f*o,c=cosf(turn),s=sinf(turn);   /* two lobes, slowly rocking */
  float r1=.74f,s1=-.30f,s2=s1+gap;
  h.x1=c*s1;h.y1=s*s1;h.i1=1.f/(r1*r1);h.x2=c*s2;h.y2=s*s2;h.i2=1.f/(r2*r2);
  h.ext=fmaxf(-s1+r1,s2+r2)*1.10f+.08f;
  return h;
 }
 if(h.kind==SP_DEEP_OVAL){a2=.33f+.07f*o+.06f*shake*o2;a3=.03f*o2;}
 else if(h.kind==SP_DEEP_CAP){a2=.25f+.06f*o+.05f*shake*o2;a3=.15f+.03f*o2;tilt*=.6f;}
 else if(h.kind==SP_DEEP_LUMP){a2=.16f+.07f*o+.05f*shake*o2;a3=.18f+.04f*o2;}
 else{a2=.07f*o+.12f*shake*o2;a3=.04f*o2;}
 a2*=bend;a3*=bend;
 /* Past this share of the third harmonic the outline would open on its flat side instead of closing (the cubic
  * 1 = r^2 (1-a2) - a3 r^3 loses its root); 1.6 keeps the soft edge (q up to 1.25) closed as well. */
 float room=1-fabsf(a2),most=sqrtf(room*room*room*(4.f/(27.f*1.6f)));a3=sp_clamp(a3,-most,most);
 float turn=ph+t*.45f;                                   /* the flat side stays level (it rocks); the lump turns */
 h.a2x=a2*cosf(2*tilt);h.a2y=a2*sinf(2*tilt);h.a3x=a3*cosf(3*turn);h.a3y=a3*sinf(3*turn);
 if(h.kind==SP_DEEP_CAP){h.a3x=-a3*sinf(3*tilt);h.a3y=a3*cosf(3*tilt);}   /* upright: the round side up */
 float A2=fabsf(a2),A3=fabsf(a3),p=1.12f;
 while(p<1.92f&&p*p*(1-A2)-A3*p*p*p<1.25f)p+=.04f;
 h.ext=p;
 return h;
}
/* Light of one bubble at (u,v), 0..255 and a little over: the rim (brighter toward the light), a faint body, a
 * specular spot on the side that faces the sun (sx,sy: unit vector to it) and a soft counter-glint opposite.
 * hk = 1 / spot radius^2. */
static inline float sp_deep_shade(const sp_deep_shape*h,const uint8_t*lut,float u,float v,float sx,float sy,float hk){
 float q=u*u+v*v;
 if(q>=h->ext*h->ext)return 0;
 if(h->kind==SP_DEEP_PAIR){
  float u1=u-h->x1,v1=v-h->y1,u2=u-h->x2,v2=v-h->y2,q1=(u1*u1+v1*v1)*h->i1,q2=(u2*u2+v2*v2)*h->i2;
  float m=sp_clamp(.5f+(q2-q1)*(.5f/.55f),0,1);
  q=q2+(q1-q2)*m-.55f*m*(1-m);
  if(q1<q2){u=u1*1.35f;v=v1*1.35f;}else{u=u2*2.f;v=v2*2.f;}   /* each lobe carries its own spot */
 }else{
  float uu=u*u,vv=v*v;
  q-=h->a2x*(uu-vv)+h->a2y*2*u*v+h->a3x*u*(uu-3*vv)+h->a3y*v*(3*uu-vv);
 }
 if(q>=1.25f)return 0;
 int i=q>0?(int)(q*(SP_DEEP_RING_STEPS/1.25f)):0;
 float a=lut[i]*(.66f+.44f*(u*sx+v*sy)),spot=1;
 if(h->soft>0){a+=(sp_deep_soft[i]-a)*h->soft;spot=1-.85f*h->soft;}
 float hx=u-.55f*sx,hy=v-.55f*sy,s=1-(hx*hx+hy*hy)*hk;if(s>0)a+=s*s*235.f*spot;
 float gx=u+.62f*sx,gy=v+.62f*sy,g=1-(gx*gx+gy*gy)*hk*.7f;if(g>0)a+=g*g*70.f*spot;
 return a>0?a:0;
}
static inline const uint8_t*sp_deep_lut(float R){   /* rim profile for a radius of R cells */
 if(R<3.2f)return sp_deep_dot;
 int ring=(int)((R-sp_deep_ring_radius(0))*(1.f/2.6f)+.5f);
 return sp_deep_ring[ring<0?0:(ring>=SP_DEEP_RINGS?SP_DEEP_RINGS-1:ring)];
}
/* One bubble into the half-resolution mask. Sub-cell positions keep slow bubbles gliding instead of stepping. */
static inline void sp_deep_stamp(float px,float py,float radius,float alpha,const sp_deep_shape*h){
 float R=radius*.5f,cx=px*.5f,cy=py*.5f,out=R*h->ext;
 int x0=(int)(cx-out),x1=(int)(cx+out)+1,y0=(int)(cy-out),y1=(int)(cy+out)+1;
 x0=x0<0?0:x0;y0=y0<0?0:y0;x1=x1>=SP_MW?SP_MW-1:x1;y1=y1>=SP_MH?SP_MH-1:y1;
 if(alpha<=.004f||R<.8f||x0>x1||y0>y1)return;
 const uint8_t*lut=sp_deep_lut(R);
 float inv=1.f/R,hs=fmaxf(.17f,.95f*inv),hk=1.f/(hs*hs),amp=sp_clamp(alpha,0,1);
 float sx=SP_DEEP_SUN_X-px,sy=SP_DEEP_SUN_Y-py,sl=1.f/sqrtf(sx*sx+sy*sy+1.f);sx*=sl;sy*=sl;   /* toward the sun */
 for(int y=y0;y<=y1;y++){
  float v=(y-cy)*inv,w=h->ext*h->ext-v*v;if(w<=0)continue;
  w=sqrtf(w)*R;int xa=(int)(cx-w),xb=(int)(cx+w)+1;xa=xa<x0?x0:xa;xb=xb>x1?x1:xb;   /* only what the reach covers on this row */
  uint8_t*row=sp_mask+y*SP_MW;
  for(int x=xa;x<=xb;x++){
   float a=sp_deep_shade(h,lut,(x-cx)*inv,v,sx,sy,hk)*amp;
   unsigned k=a>=255.f?255u:(unsigned)a;if(k>row[x])row[x]=(uint8_t)k;
  }
 }
}
/* ---- fizz: what a finger does ----
 * Every point of the touch trail (direct_input.h, sampled with the touch and not with the frames, so a quick tap
 * counts too) lets go a few small bubbles. Where each one is follows from its birth and its age alone: nothing is
 * stored, and a dropped frame changes nothing. */
#define SP_DEEP_FIZZ_LIFE 2.4f   /* the oldest birth that can still have a bubble */
#define SP_DEEP_FIZZ_MAX 64      /* stamps per frame; the newest go first */
#define SP_DEEP_FIZZ_R 9.f       /* the small ones: an idle session starts at 10 */
#define SP_DEEP_FIZZ_BIG 17.f    /* the few large ones a touch lets go first; a working session starts at 20 */
static inline uint32_t sp_deep_bits(float f){uint32_t u;memcpy(&u,&f,sizeof u);return u;}
static inline int sp_deep_fizz(const sparkles_state*s,float now){
 int n=0;unsigned count=s->trail_count>SP_TRAIL_MAX?SP_TRAIL_MAX:s->trail_count;
 for(unsigned i=0;i<count&&n<SP_DEEP_FIZZ_MAX;i++){
  const sp_trail_particle*b=&s->trail[(s->trail_next+2*SP_TRAIL_MAX-1-i)%SP_TRAIL_MAX];
  float age=now-b->born;if(age<0)continue;
  if(age>=SP_DEEP_FIZZ_LIFE)break;                 /* births are in order: the rest are older */
  /* A full ring has lost what came before its oldest point: that one is not a new touch. */
  float gap=i+1<count?b->born-s->trail[(s->trail_next+2*SP_TRAIL_MAX-2-i)%SP_TRAIL_MAX].born:(count<SP_TRAIL_MAX?1.f:0.f);
  uint32_t seed=sp_hash(sp_deep_bits(b->born)^sp_hash(sp_deep_bits(b->x)+31u*sp_deep_bits(b->y)));
  int burst=gap>.25f?18:(gap>.03f?3:1);             /* a new touch bursts, a hold streams, a fast stroke leaves a line */
  for(int j=0;j<burst&&n<SP_DEEP_FIZZ_MAX;j++){
   uint32_t k=sp_hash(seed+977u*(unsigned)j);float size=sp_random(k),life=1.2f+(SP_DEEP_FIZZ_LIFE-.45f-1.2f)*sp_random(k+1);
   float old=age-(burst>3?.45f:.12f)*sp_random(k+7);             /* they come loose one after another */
   /* A touch lets go three large ones at once and the cloud follows them; a hold adds one now and then. */
   bool big=burst>3?j<3:(burst>1&&j==0&&sp_random(seed+5)<.12f);
   if(big){old=age-.05f*j;life=1.5f+.4f*sp_random(k+1);for(int t=0;t<8&&sp_deep_kind(k)==SP_DEEP_BEAD;t++)k=sp_hash(k);}
   if(old<0||old>=life)continue;
   float turn=sp_random(k+2)*6.2831853f,ph=sp_random(k+3)*6.2831853f;
   float out=(big?16.f+12.f*sp_random(k+4):(burst>3?6.f+38.f*sp_random(k+4):8.f+30.f*sp_random(k+4)))*(1-expf(-4*old)*.75f);
   float rise=(big?118.f+30.f*size:64.f+84.f*size)*(old-(1-expf(-4*old))*(1.f/4.f));   /* starts still, then rises: the big ones faster */
   float x=b->x+cosf(turn)*out+sinf(old*(4.f+3.f*sp_random(k+5))+ph)*(1.5f+5.f*old),y=b->y+sinf(turn)*out*.7f-rise;
   float r=(big?12.f+(SP_DEEP_FIZZ_BIG-12.f)*size:2.8f+(SP_DEEP_FIZZ_R-2.8f)*size*size)*(.5f+.5f*sp_smooth(old*(1.f/.16f)));
   float a=(big?1.f:.76f+.24f*size)*sp_smooth(old*(1.f/.08f)+.35f)*(1-sp_smooth((old/life-.62f)*(1.f/.38f)))*sp_smooth((y-14.f)*(1.f/36.f));
   sp_deep_shape h=sp_deep_shape_of(k,now,r*.5f,!big&&sp_random(k+6)<.22f?.75f:0.f,big?1-sp_smooth(old):0);   /* some out of focus; a fresh large one wobbles hard */
   sp_deep_stamp(x,y,r,a,&h);n++;
  }
 }
 return n;
}
/* Where a session's bubble is drawn now: its slow sway on top of the stepped position. */
static inline void sp_deep_place(const sp_deep_bubble*b,float now,float r,float*x,float*y,float*alpha){
 float ph=sp_random(b->key+7)*6.2831853f;
 float edge=r*1.36f+3;                                 /* a flat one reaches this far sideways */
 *x=sp_clamp(b->x+sinf(now*(.55f+.5f*b->work)+ph)*(4.f+5.f*b->work),edge,SPARKLES_W-edge);
 *y=b->y+sinf(now*.8f+ph*1.7f)*4.f*(1-b->work);
 *alpha=(.74f+.26f*b->work)*sp_smooth((b->y-40.f)*(1.f/40.f));
}
/* How far out of focus: working bubbles are sharp, about half of the idle ones soft. */
static inline float sp_deep_softness(const sp_deep_bubble*b){return (1-b->work)*(sp_random(b->key+12)<.5f?.72f:.12f);}
#define SP_DEEP_BEADS 4          /* tiny beads trailing a working bubble */
#define SP_DEEP_BEADS_SESSIONS 16 /* above this many sessions the water is busy enough without them */
static inline void sp_deep_bubbles(const sparkles_state*s,float now){
 float crowd=sp_deep_crowd(s->bubble_count);sp_deep_step(s->bubble_ids,s->bubble_idle,s->bubble_count,now,crowd);
 float fx=(s->touch_x+1)*.5f*(SPARKLES_W-1),fy=(s->touch_y+1)*.5f*(SPARKLES_H-1);
 for(unsigned i=0;i<sp_deep_n;i++){
  const sp_deep_bubble*b=&sp_deep_b[i];float r=sp_deep_radius(b->key,b->work,crowd),x,y,a,shake=0;
  sp_deep_place(b,now,r,&x,&y,&a);
  if(b->gone>=0){float u=b->gone*(1.f/SP_DEEP_POP);r*=1+.55f*u;a*=(1-u)*(1-u);}
  if(s->strength>.002f){   /* the finger parts the bubbles; they drift back as its strength fades */
   float dx=x-fx,dy=y-fy,d=sqrtf(dx*dx+dy*dy);
   shake=sp_clamp(1-d*(1.f/112.f),0,1)*s->strength;
   if(d<1){dx=1;dy=0;d=1;}
   x+=dx/d*shake*58.f;y+=dy/d*shake*58.f;
  }
  if(b->work>.05f&&b->gone<0&&sp_deep_n<=SP_DEEP_BEADS_SESSIONS)for(int j=0;j<SP_DEEP_BEADS;j++){
   uint32_t k=sp_hash(b->key+31u*(unsigned)(j+1));float ph=sp_random(b->key+7)*6.2831853f,lag=.45f*(j+1);
   float bx=x+(sinf(now*1.7f+ph-lag)*(3.f+1.6f*j)+(sp_random(k)-.5f)*8.f),by=y+r*1.3f+(9.f+2.5f*sp_random(k+1))*j+4.f;
   float br=4.4f-.5f*j+1.2f*sp_random(k+2);sp_deep_shape h=sp_deep_shape_of(k,now,br*.5f,0,0);
   sp_deep_stamp(bx,by,br,a*b->work*(.80f-.13f*j),&h);
  }
  sp_deep_shape h=sp_deep_shape_of(b->key,now,r*.5f,sp_deep_softness(b),shake);
  sp_deep_stamp(x,y,r,a,&h);
 }
 sp_deep_fizz(s,now);
}
