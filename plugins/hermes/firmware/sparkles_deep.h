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
 * Memory: 52 KB of tables, 24 KB of bubbles waiting to be drawn (PSRAM on the board) and 10 KB of light profiles.
 * Deep allocates neither the glint mask (41 KB), the noise water (64 KB), the sprite cache (281 KB) nor the colour
 * keyframes (124 KB) of Sea and Sunset.
 * The scene is grey, so a frame is an 8-bit light grid (93x113), smoothly doubled to 2 px cells and mapped through
 * one dithered RGB565 palette. Bubbles are drawn into each panel row at full resolution before it leaves internal
 * RAM (sp_deep_compose), on the 8-bit light and not on RGB565, so their soft parts do not band. The light grid loop
 * is written in Blood (blood/src/sparkles_kernels.blood); the C version below is the reference the host tests run. */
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
/* How a bubble takes the light, by q = (distance / outline)^2: one profile per size, the rim about 1.5 px wide in
 * all of them. rim: the bright line; dark: the band inside it that bends the light away from us (it darkens the
 * water behind); far: light gathered on the side away from the sun; arc: the sun mirrored in the near side; body:
 * the faint film; soft: the whole bubble when it is out of focus. */
typedef struct {uint8_t rim,dark,far,arc,body,soft,lit,unused;} sp_deep_tone;   /* lit: any of rim, far, arc */
#define SP_DEEP_Q 160                    /* steps of q, 0..1.25 */
#define SP_DEEP_LOOKS 8
static const float sp_deep_look_r[SP_DEEP_LOOKS]={2.5f,4,6,9,13,19,27,38};   /* px */
static sp_deep_tone(*sp_deep_looks)[SP_DEEP_Q];
/* A joined pair, or an outline that is bent (sp_deep_shape_of). */
typedef struct {float a2x,a2y,a3x,a3y,ext,soft;int kind;float x1,y1,i1,x2,y2,i2;} sp_deep_shape;  /* ext: reach in radii */
/* One bubble to draw: centre and radius in px, the unit vector to the sun, its panel rows and columns. */
typedef struct {sp_deep_shape h;const sp_deep_tone*look;float cx,cy,R,inv,amp,sx,sy;int16_t x0,x1,y0,y1,next;} sp_deep_sprite;
#define SP_DEEP_SPRITES 256              /* 128 sessions, 64 trailing beads, 64 of fizz */
static sp_deep_sprite*sp_deep_sprites;
static int sp_deep_sprite_n;
static inline uint32_t sp_deep_key(uint64_t id){return sp_hash((uint32_t)id^sp_hash((uint32_t)(id>>32)+0x9e3779b9u));}
static inline float sp_deep_bell(float x){return expf(-x*x);}
/* What every bubble needs, on the page and on the Home tile: the list and the rim profiles. */
static inline void sp_deep_bubbles_init(void){
 if(sp_deep_b)return;
 sp_deep_looks=malloc(SP_DEEP_LOOKS*sizeof*sp_deep_looks);assert(sp_deep_looks);
 for(int k=0;k<SP_DEEP_LOOKS;k++){
  float R=sp_deep_look_r[k],w=fmaxf(.042f,.62f/R),c=1-1.25f*w,from=1-.9f/R,to=fminf(1.11f,1+.6f/R),tiny=sp_smooth((6-R)*.25f);
  for(int j=0;j<SP_DEEP_Q;j++){
   float d=sqrtf((j+.5f)*(1.25f/SP_DEEP_Q)),edge=1-sp_smooth((d-from)/(to-from)),d3=d*d*d;
   sp_deep_tone*t=&sp_deep_looks[k][j];
#define SP_DEEP_TONE(v) (uint8_t)(sp_clamp(v,0,1)*255)
   t->rim=SP_DEEP_TONE(sp_deep_bell((d-c)/w)*edge);
   t->dark=SP_DEEP_TONE(.42f*sp_deep_bell((d-(c-2.1f*w-.03f))/(.9f*w+.05f))*edge*(1-tiny));
   t->far=SP_DEEP_TONE(.52f*sp_deep_bell((d-.80f)*(1.f/.15f))*edge);
   t->arc=SP_DEEP_TONE(.95f*sp_deep_bell((d-.72f)/(.05f+.42f/R))*edge);
   t->body=SP_DEEP_TONE((.03f+.15f*d3*d3+.34f*tiny)*edge);
   t->soft=SP_DEEP_TONE((.26f+.22f*sp_deep_bell((d-.76f)*(1.f/.17f)))*(1-sp_smooth((d-.66f)*(1.f/.44f))));
#undef SP_DEEP_TONE
   t->lit=t->rim|t->far|t->arc;t->unused=0;
  }
 }
 sp_deep_sprites=malloc(SP_DEEP_SPRITES*sizeof*sp_deep_sprites);assert(sp_deep_sprites);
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
/* One row of 2x2 px cells: grid rows `top` and `below` (the same row on even cell rows) doubled in x, then dither
 * (4 packed bytes, one per cell column) and palette. */
static inline uint32_t deep_row(const uint8_t*top,uint32_t top_n,const uint8_t*below,uint32_t below_n,
 const uint16_t*pal,uint32_t pal_n,uint32_t dither,uint32_t*out,uint32_t out_n){
 uint32_t half=out_n>>1;
 if(out_n>1024||(out_n&1)||top_n<=half||below_n<=half||pal_n!=SP_DEEP_PAL)return 1;
 uint32_t left=(uint32_t)top[0]+below[0];
 for(uint32_t c=0;c<half;c++){   /* two cells per step: on a grid corner, then half way to the next */
  uint32_t right=(uint32_t)top[c+1]+below[c+1],step=dither>>((c&1)*16),v0=left>>1,v1=(left+right)>>2;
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
 float r=sp_random(k+4);return fmaxf(((12.f+5.f*r)+(11.f+7.f*r)*work)*crowd,6.f);  /* idle 12..17, working 23..35 px */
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
  float want=2.5f*crowd*(13.5f+6.8f*(a->work+b->work));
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
static inline int sp_deep_kind(uint32_t k){float r=sp_random(k+8);return r<.28f?SP_DEEP_OVAL:(r<.60f?SP_DEEP_CAP:(r<.76f?SP_DEEP_LUMP:(r<.87f?SP_DEEP_PAIR:SP_DEEP_BEAD)));}
/* The outline now, for a bubble of `size` px radius: every bubble wobbles at its own pace; shake 0..1 (a finger close
 * by) makes it swing wider. Small bubbles stay nearly round, as they do in water. */
static inline sp_deep_shape sp_deep_shape_of(uint32_t k,float t,float size,float soft,float shake){
 sp_deep_shape h={0};h.kind=sp_deep_kind(k);h.soft=sp_clamp(soft,0,1);
 float bend=sp_clamp((size-4.f)*(1.f/7.f),.12f,1);
 if(h.kind==SP_DEEP_PAIR&&size<9.f)h.kind=SP_DEEP_OVAL;
 float ph=sp_random(k+9)*6.2831853f,w=1.5f+1.2f*sp_random(k+10),o=sinf(t*w+ph),o2=sinf(t*w*1.37f+ph*2.1f),a2,a3=0;
 float tilt=(.26f+.4f*shake)*sinf(t*.7f+ph*1.3f);
 shake=sp_clamp(shake,0,1);
 if(h.kind==SP_DEEP_PAIR){
  float r2=.44f+.12f*sp_random(k+11),turn=ph+tilt,gap=.92f+.06f*o,c=cosf(turn),s=sinf(turn);   /* two lobes, slowly rocking */
  float r1=.74f,s1=-.30f,s2=s1+gap;
  h.x1=c*s1;h.y1=s*s1;h.i1=1.f/(r1*r1);h.x2=c*s2;h.y2=s*s2;h.i2=1.f/(r2*r2);
  h.ext=fmaxf(-s1+r1,s2+r2)*1.10f+.08f;
  return h;
 }
 if(h.kind==SP_DEEP_OVAL){a2=.25f+.05f*o+.06f*shake*o2;a3=.02f*o2;}
 else if(h.kind==SP_DEEP_CAP){a2=.20f+.04f*o+.05f*shake*o2;a3=.11f+.025f*o2;tilt*=.6f;}
 else if(h.kind==SP_DEEP_LUMP){a2=.14f+.05f*o+.05f*shake*o2;a3=.10f+.03f*o2;}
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
static inline float sp_deep_inverse(float x){   /* 1/x within 1.5 %, without a division */
 union {float f;uint32_t u;} n={.f=x};n.u=0x7EF311C7u-n.u;return n.f*(2-x*n.f);
}
/* One bubble on one row (v fixed): q is a cubic in u, its gradient (half of it) two quadratics. */
typedef struct {float c0,c1,c2,c3,e0,e1,e2,v,ext2;} sp_deep_row;
static inline sp_deep_row sp_deep_row_of(const sp_deep_shape*h,float v){
 float vv=v*v;
 return (sp_deep_row){.c0=vv*(1+h->a2x+h->a3y*v),.c1=3*h->a3x*vv-2*h->a2y*v,.c2=1-h->a2x-3*h->a3y*v,.c3=-h->a3x,
  .e0=v*(1+h->a2x+1.5f*h->a3y*v),.e1=3*h->a3x*v-h->a2y,.e2=-1.5f*h->a3y,.v=v,.ext2=h->ext*h->ext-vv};
}
/* Light of one bubble at (u, the row's v), 0..255 and a little over, and how much it darkens the water behind it.
 * (sx,sy) is the unit vector to the sun. The shading follows the outline's normal (the gradient of q), so a flat base
 * is lit as a flat base: the rim is strong where it faces the sun or looks away from it and thin at the sides. */
static inline __attribute__((always_inline)) float sp_deep_light(const sp_deep_shape*h,const sp_deep_row*r,const sp_deep_tone*look,float u,float sx,float sy,float*dark){
 float q,gu=0,gv=0;
 *dark=0;
 if(u*u>=r->ext2)return 0;
 if(h->kind==SP_DEEP_PAIR){
  float u1=u-h->x1,v1=r->v-h->y1,u2=u-h->x2,v2=r->v-h->y2,q1=(u1*u1+v1*v1)*h->i1,q2=(u2*u2+v2*v2)*h->i2;
  float m=sp_clamp(.5f+(q2-q1)*(.5f/.55f),0,1);
  q=q2+(q1-q2)*m-.55f*m*(1-m);
  gu=u2*h->i2;gv=v2*h->i2;gu+=(u1*h->i1-gu)*m;gv+=(v1*h->i1-gv)*m;
 }else q=r->c0+u*(r->c1+u*(r->c2+u*r->c3));
 if(q>=1.25f)return 0;
 const sp_deep_tone*t=&look[q>0?(int)(q*(SP_DEEP_Q/1.25f)):0];
 float a=t->body;
 if(t->lit){
  if(h->kind!=SP_DEEP_PAIR){gu=.5f*r->c1+u*(r->c2+1.5f*r->c3*u);gv=r->e0+u*(r->e1+u*r->e2);}
  float l=gu*sx+gv*sy,c=l*l*sp_deep_inverse(gu*gu+gv*gv+1e-6f);if(c>1)c=1;   /* cos^2 of the angle to the sun */
  if(l>0){a+=t->rim*(.34f+.66f*c);if(c>.80f)a+=t->arc*fminf((c-.80f)*7.f,1);}
  else{a+=t->rim*(.30f+.50f*c)+t->far*c*c;if(c>.95f)a+=t->arc*(c-.95f)*10.f;}
 }
 *dark=t->dark;
 if(h->soft>0){a+=(t->soft-a)*h->soft;*dark*=1-h->soft;}
 return a;
}
static inline float sp_deep_shade(const sp_deep_shape*h,const sp_deep_tone*look,float u,float v,float sx,float sy,float*dark){
 sp_deep_row r=sp_deep_row_of(h,v);return sp_deep_light(h,&r,look,u,sx,sy,dark);
}
static inline const sp_deep_tone*sp_deep_look(float R){
 int k=0;while(k<SP_DEEP_LOOKS-1&&R*R>sp_deep_look_r[k]*sp_deep_look_r[k+1])k++;
 return sp_deep_looks[k];
}
/* Note a bubble down for the frame: centre and radius in px, the sun's place on the same canvas. */
static inline void sp_deep_put(float cx,float cy,float R,float alpha,const sp_deep_shape*h,float sunx,float suny){
 float out=R*h->ext;
 if(sp_deep_sprite_n>=SP_DEEP_SPRITES||!(alpha>.004f)||!(R>=1.f)||!(cx+out>=0)||!(cy+out>=0)||!(cx-out<SPARKLES_W)||!(cy-out<SPARKLES_H))return;
 sp_deep_sprite*s=&sp_deep_sprites[sp_deep_sprite_n++];
 float sx=sunx-cx,sy=suny-cy,sl=1.f/sqrtf(sx*sx+sy*sy+1.f);
 int x0=(int)(cx-out),x1=(int)(cx+out)+1,y0=(int)(cy-out),y1=(int)(cy+out)+1;
 *s=(sp_deep_sprite){.h=*h,.look=sp_deep_look(R),.cx=cx,.cy=cy,.R=R,.inv=1.f/R,.amp=sp_clamp(alpha,0,1),.sx=sx*sl,.sy=sy*sl,
  .x0=(int16_t)(x0<0?0:x0),.x1=(int16_t)(x1>SPARKLES_W-1?SPARKLES_W-1:x1),.y0=(int16_t)(y0<0?0:y0),.y1=(int16_t)(y1>SPARKLES_H-1?SPARKLES_H-1:y1),.next=-1};
}
/* The columns [*a,*b] a bubble can reach on panel row y; false when none. */
static inline bool sp_deep_span(const sp_deep_sprite*s,int y,int*a,int*b){
 float v=((float)y+.5f-s->cy)*s->inv,w=s->h.ext*s->h.ext-v*v;
 if(y<s->y0||y>s->y1||w<=0)return false;
 w=sqrtf(w)*s->R;int xa=(int)(s->cx-w),xb=(int)(s->cx+w)+1;
 *a=xa<s->x0?s->x0:xa;*b=xb>s->x1?s->x1:xb;return *a<=*b;
}
/* One row of one bubble over 8-bit light: it darkens what is behind it, then adds its own. */
static inline void sp_deep_sprite_line(const sp_deep_sprite*s,int y,int a,int b,uint8_t*line){
 const sp_deep_shape h=s->h;const sp_deep_row r=sp_deep_row_of(&h,((float)y+.5f-s->cy)*s->inv);const sp_deep_tone*look=s->look;
 const float inv=s->inv,sx=s->sx,sy=s->sy,amp=s->amp;float u=((float)a+.5f-s->cx)*inv;
 for(int x=a;x<=b;x++,u+=inv){
  float dark,l=sp_deep_light(&h,&r,look,u,sx,sy,&dark)*amp;
  if(l<=0&&dark<=0)continue;
  int p=line[x],k=l>=255.f?255:(int)l;
  if(dark>0)p-=(p*(int)(dark*amp))>>8;
  p+=((255-p)*k+128)>>8;line[x]=(uint8_t)p;
 }
}
/* The noted bubbles straight onto an RGB565 picture (a crossfade between styles, the Home tile). `clip` says which
 * pixels may change; its region is convex, so with all four corners of a bubble inside, every pixel is. */
typedef bool(*sp_deep_clip)(int x,int y,const void*ctx);
static inline void sp_deep_over(uint16_t*out,unsigned stride,sp_deep_clip clip,const void*ctx){
 const uint16_t silver=sp_pack_lcd(243,250,255);
 for(int i=0;i<sp_deep_sprite_n;i++){
  const sp_deep_sprite*s=&sp_deep_sprites[i];
  bool all=!clip||(clip(s->x0,s->y0,ctx)&&clip(s->x1,s->y0,ctx)&&clip(s->x0,s->y1,ctx)&&clip(s->x1,s->y1,ctx));
  for(int y=s->y0;y<=s->y1;y++){
   int a,b;if(!sp_deep_span(s,y,&a,&b))continue;
   uint16_t*row=out+(size_t)y*stride;sp_deep_row r=sp_deep_row_of(&s->h,((float)y+.5f-s->cy)*s->inv);float u=((float)a+.5f-s->cx)*s->inv;
   for(int x=a;x<=b;x++,u+=s->inv){
    float dark,l=sp_deep_light(&s->h,&r,s->look,u,s->sx,s->sy,&dark)*s->amp;dark*=s->amp;
    if((l<4.f&&dark<4.f)||(!all&&!clip(x,y,ctx)))continue;
    uint16_t p=row[x];if(dark>=4.f)p=sp_blend565(p,0,(unsigned)dark);
    row[x]=sp_blend565(p,silver,l>=255.f?255u:(unsigned)l);
   }
  }
 }
}
/* The whole frame. Every cell row is built once in internal RAM and copied to its two panel rows; where bubbles are,
 * each panel row is redone at full resolution from the 8-bit light, 16 px blocks at a time and only those touched. */
static inline void sp_deep_compose(uint16_t*out,unsigned stride){
 static const uint32_t bayer[4]={0x05010400u,0x03070206u,0x04000501u,0x02060307u};   /* 0..7, 4x4 ordered */
 static uint32_t cells[SP_MW];static uint16_t mixed[SPARKLES_W];static uint8_t line[SPARKLES_W];
 static int16_t head[SPARKLES_H],active[SP_DEEP_SPRITES];
 int n=0;
 memset(head,255,sizeof head);
 for(int i=sp_deep_sprite_n-1;i>=0;i--){sp_deep_sprite*s=&sp_deep_sprites[i];s->next=head[s->y0];head[s->y0]=(int16_t)i;}
 for(int y=0;y<SP_MH;y++){
  const uint8_t*top=sp_deep_grid+(y>>1)*SP_DEEP_W,*below=top+(y&1)*SP_DEEP_W;
  uint32_t bad=deep_row(top,SP_DEEP_W,below,SP_DEEP_W,sp_deep_pal,SP_DEEP_PAL,bayer[y&3],cells,SP_MW);
  assert(!bad);(void)bad;
  for(int yy=2*y;yy<2*y+2;yy++){
   for(int i=head[yy];i>=0;i=sp_deep_sprites[i].next)active[n++]=(int16_t)i;
   uint32_t touched=0;int keep=0;
   for(int k=0;k<n;k++){
    const sp_deep_sprite*s=&sp_deep_sprites[active[k]];int a,b;
    if(yy>s->y1)continue;
    active[keep++]=active[k];
    if(!sp_deep_span(s,yy,&a,&b))continue;
    for(int g=a>>4;g<=b>>4;g++)if(!(touched>>g&1)){   /* the water under this block, as deep_row has it */
     touched|=1u<<g;uint8_t*l=line+g*16;const uint8_t*t=top+g*4,*w=below+g*4;
     for(int c=0;c<4;c++,l+=4){unsigned left=(unsigned)t[c]+w[c];l[0]=l[1]=(uint8_t)(left>>1);l[2]=l[3]=(uint8_t)((left+t[c+1]+w[c+1])>>2);}
    }
    sp_deep_sprite_line(s,yy,a,b,line);
   }
   n=keep;
   if(!touched){memcpy(out+(size_t)yy*stride,cells,sizeof cells);continue;}
   memcpy(mixed,cells,sizeof cells);
   for(int g=0;g<SPARKLES_W/16;g++)if(touched>>g&1)
    for(int x=g*16;x<g*16+16;x++)mixed[x]=sp_deep_pal[line[x]+((bayer[y&3]>>(((x>>1)&3)*8))&7)];   /* deep_row's dither: no seam around a block */
   memcpy(out+(size_t)yy*stride,mixed,sizeof mixed);
  }
 }
}
/* ---- fizz: what a finger does ----
 * Every point of the touch trail (direct_input.h, sampled with the touch and not with the frames, so a quick tap
 * counts too) lets go a few small bubbles. Where each one is follows from its birth and its age alone: nothing is
 * stored, and a dropped frame changes nothing. */
#define SP_DEEP_FIZZ_LIFE 2.4f   /* the oldest birth that can still have a bubble */
#define SP_DEEP_FIZZ_MAX 64      /* per frame; the newest go first */
#define SP_DEEP_FIZZ_R 9.f       /* the small ones: an idle session starts at 12 */
#define SP_DEEP_FIZZ_BIG 17.f    /* the few large ones a touch lets go first; a working session starts at 23 */
static inline uint32_t sp_deep_bits(float f){uint32_t u;memcpy(&u,&f,sizeof u);return u;}
typedef struct {float x,y,r,a,soft,shake;uint32_t k;} sp_deep_fizzle;
static inline int sp_deep_fizz(const sparkles_state*s,float now){
 static sp_deep_fizzle f[SP_DEEP_FIZZ_MAX];
 int n=0;unsigned count=s->trail_count>SP_TRAIL_MAX?SP_TRAIL_MAX:s->trail_count;
 for(unsigned i=0;i<count&&n<SP_DEEP_FIZZ_MAX;i++){
  const sp_trail_particle*b=&s->trail[(s->trail_next+2*SP_TRAIL_MAX-1-i)%SP_TRAIL_MAX];
  float age=now-b->born;if(age<0)continue;
  if(age>=SP_DEEP_FIZZ_LIFE)break;                 /* births are in order: the rest are older */
  /* A full ring has lost what came before its oldest point: that one is not a new touch. */
  float gap=i+1<count?b->born-s->trail[(s->trail_next+2*SP_TRAIL_MAX-2-i)%SP_TRAIL_MAX].born:(count<SP_TRAIL_MAX?1.f:0.f);
  uint32_t seed=sp_hash(sp_deep_bits(b->born)^sp_hash(sp_deep_bits(b->x)+31u*sp_deep_bits(b->y)));
  /* Few and apart, or their rims tangle: a new touch lets go three large ones, one after the other and side by side,
   * then a handful of small ones; a hold streams single bubbles; a fast stroke leaves a thin line of them. */
  bool touch=gap>.25f,stream=gap>.03f;
  if(!touch&&sp_random(seed+6)<(stream?.60f:.75f))continue;
  for(int j=0;j<(touch?10:1)&&n<SP_DEEP_FIZZ_MAX;j++){
   uint32_t k=sp_hash(seed+977u*(unsigned)j);float size=sp_random(k),life=1.1f+.6f*sp_random(k+1);
   bool big=touch?j<3:stream&&sp_random(seed+5)<.08f;
   float old=age-(touch?(big?.17f*j:.70f*sp_random(k+7)):.12f*sp_random(k+7));
   if(big){life=1.5f+.4f*sp_random(k+1);for(int t=0;t<8&&sp_deep_kind(k)==SP_DEEP_BEAD;t++)k=sp_hash(k);}
   if(old<0||old>=life)continue;
   float turn=sp_random(k+2)*6.2831853f,ph=sp_random(k+3)*6.2831853f,ease=1-.75f*expf(-4*old);
   float ox=cosf(turn),oy=sinf(turn)*.7f,out=(touch?16.f+36.f*sp_random(k+4):6.f+34.f*sp_random(k+4))*ease;
   if(touch&&big){ox=j==2?.15f:((j==0)==(sp_random(seed+4)<.5f)?-1.f:1.f);oy=.2f;out=(19.f+6.f*sp_random(k+4))*ease;}
   float rise=(big?112.f+26.f*size:58.f+70.f*size)*(old-(1-expf(-4*old))*(1.f/4.f));   /* starts still, then rises: the big ones faster */
   float x=b->x+ox*out+sinf(old*(3.f+2.f*sp_random(k+5))+ph)*(1.5f+5.f*old),y=b->y+oy*out-rise;
   float r=1.8f+4.4f*size*size;                                    /* mostly specks */
   if(big)r=touch?(SP_DEEP_FIZZ_BIG-2.f*size)*(1.f-.25f*j):10.f+5.f*size;
   else if(!touch&&sp_random(k+8)<.25f)r=5.5f+(SP_DEEP_FIZZ_R-5.5f)*size;
   r*=.5f+.5f*sp_smooth(old*(1.f/.18f));
   float a=(big?1.f:.76f+.24f*size)*sp_smooth(old*(1.f/.08f)+.35f)*(1-sp_smooth((old/life-.62f)*(1.f/.38f)))*sp_smooth((y-14.f)*(1.f/36.f));
   /* some out of focus; a fresh large one wobbles hard */
   f[n++]=(sp_deep_fizzle){x,y,r,sp_clamp(a,0,1),!big&&sp_random(k+6)<.22f?.75f:0.f,big?1-sp_smooth(old):0.f,k};
  }
 }
 /* They make room, or their rims tangle: from the oldest on, each is pushed clear of the session bubbles already noted
  * and of the older ones, as far as those are visible, so a bubble that appears or fades moves its neighbours gently. */
 const int noted=sp_deep_sprite_n;
 for(int i=n-1;i>=0;i--){
  sp_deep_fizzle*b=&f[i];
  for(int j=0;j<noted;j++){
   const sp_deep_sprite*o=&sp_deep_sprites[j];if(o->R<6)continue;      /* not the trailing beads */
   float dx=b->x-o->cx,dy=b->y-o->cy,want=(b->r+o->R)*1.12f+2,d2=dx*dx+dy*dy;
   if(d2>=want*want)continue;
   if(d2<.25f){dx=b->k&1?1.f:-1.f;dy=0;d2=1;}
   float d=sqrtf(d2),push=(want-d)*o->amp/d;b->x+=dx*push;b->y+=dy*push;
  }
  for(int j=n-1;j>i;j--){
   const sp_deep_fizzle*o=&f[j];float dx=b->x-o->x,dy=b->y-o->y,want=(b->r+o->r)*1.22f+2,d2=dx*dx+dy*dy;
   if(d2>=want*want)continue;
   if(d2<.25f){dx=b->k&1?1.f:-1.f;dy=0;d2=1;}
   float d=sqrtf(d2),push=(want-d)*o->a/d;b->x+=dx*push;b->y+=dy*push*.6f;
  }
  sp_deep_shape h=sp_deep_shape_of(b->k,now,b->r,b->soft,b->shake);
  sp_deep_put(b->x,b->y,b->r,b->a,&h,SP_DEEP_SUN_X,SP_DEEP_SUN_Y);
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
/* Every bubble of the frame, noted down for sp_deep_compose or sp_deep_over. */
static inline void sp_deep_bubbles(const sparkles_state*s,float now){
 sp_deep_bubbles_init();sp_deep_sprite_n=0;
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
   float bx=x+sinf(now*1.1f+ph-lag)*(2.f+1.6f*j)+(sp_random(k)-.5f)*r*.9f,by=y+r*1.12f+(7.f+9.f*sp_random(k+1))*(j+.4f);
   float br=1.9f+3.4f*sp_random(k+2)*sp_random(k+3);sp_deep_shape h=sp_deep_shape_of(k,now,br,sp_random(k+4)<.3f?.6f:0.f,0);
   sp_deep_put(bx,by,br,a*b->work*(.92f-.15f*j),&h,SP_DEEP_SUN_X,SP_DEEP_SUN_Y);
  }
  sp_deep_shape h=sp_deep_shape_of(b->key,now,r,sp_deep_softness(b),shake);
  sp_deep_put(x,y,r,a,&h,SP_DEEP_SUN_X,SP_DEEP_SUN_Y);
 }
 sp_deep_fizz(s,now);
}
