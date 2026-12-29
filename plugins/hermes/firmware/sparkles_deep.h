#pragma once
/* Sparkles style "Deep": looking up through dark water at the sun, one bubble per open Hermes session.
 * Included by sparkles.h only (it uses sp_random / sp_smooth / sp_mask from there).
 *   working session = a large bubble that rides the stream: out of the cloud at the lower left, up and to the right
 *                     in an arc, faster and larger on the way, out at the top right, and from the cloud again
 *   idle session    = a smaller, dimmer bubble that floats in the cloud
 *   new session     = comes out of the cloud, small at first; closed session = its bubble swells and pops
 *   mist            = the specks (under 5 px, a session's bubble is larger) that make the cloud and the stream
 *                     visible: full with a working session, thin with idle ones only, none without a session
 * The path, its width and its pace are measured from the reference footage (feature tracks over its 30 frames).
 * Shapes follow the reference footage: domes with a flat base, flattened ovals, lopsided blobs, joined pairs and
 * near-round beads, all wobbling as they rise; idle ones are partly out of focus.
 *   finger down     = fizz: a few large bubbles and a cloud of small ones burst from the contact and rise for about
 *                     two seconds, while the session bubbles near it are pushed aside and shake
 * Fizz stays smaller than a working session's bubble and is soon gone, so sessions remain countable.
 * The Home tile (home_icons.h, home_render.h) draws this same scene small: sp_deep_backdrop, sp_deep_step and
 * sp_deep_shade are shared with it.
 * Memory: 69 KB of tables, 38 KB of bubbles and specks waiting to be drawn (PSRAM on the board) and 10 KB of light profiles.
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
#define SP_DEEP_SUN_X 202.f
#define SP_DEEP_SUN_Y 112.f
#define SP_DEEP_POP .35f        /* seconds a closed session's bubble takes to pop */
typedef struct {uint32_t key;float x,y,work,gone,born,out;} sp_deep_bubble;  /* gone: seconds since closed, <0 = open; out: when it last left the cloud */
static sp_deep_bubble *sp_deep_b;
static unsigned sp_deep_n;
static float sp_deep_time=-1,sp_deep_level;   /* level: how much mist, 0..1 */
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
#define SP_DEEP_SPRITES 192              /* 128 sessions, 64 of fizz */
static sp_deep_sprite*sp_deep_sprites;
static int sp_deep_sprite_n;
/* A speck of mist: too small for an outline, so it is a round stamp from a table, cheap enough for hundreds. */
typedef struct {int16_t x,y,next;uint8_t kind,amp;} sp_deep_speck;   /* its top left pixel; kind: the stamp, and in the high half where in the pixel it sits */
#define SP_DEEP_SPECKS 1836
#define SP_DEEP_STAMPS 11                /* radius 1, 1.5 .. 4.5 px, then three soft discs near the lens */
static sp_deep_speck*sp_deep_specks;
static int sp_deep_speck_n;
static int8_t*sp_deep_stamp;             /* each drawn at 4x4 places within a pixel; > 0: light, < 0: the dark line round a bubble */
static uint16_t sp_deep_stamp_at[SP_DEEP_STAMPS];
static uint8_t sp_deep_stamp_w[SP_DEEP_STAMPS];static int8_t sp_deep_stamp_from[SP_DEEP_STAMPS][4];   /* side, and first pixel from the centre's */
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
   t->dark=SP_DEEP_TONE(.52f*sp_deep_bell((d-(c-2.1f*w-.03f))/(.9f*w+.05f))*edge*(1-tiny));
   t->far=SP_DEEP_TONE(.52f*sp_deep_bell((d-.80f)*(1.f/.15f))*edge);
   t->arc=SP_DEEP_TONE(.95f*sp_deep_bell((d-.72f)/(.05f+.42f/R))*edge);
   t->body=SP_DEEP_TONE((.03f+.15f*d3*d3+.62f*tiny)*edge);
   t->soft=SP_DEEP_TONE((.26f+.22f*sp_deep_bell((d-.76f)*(1.f/.17f)))*(1-sp_smooth((d-.66f)*(1.f/.44f))));
#undef SP_DEEP_TONE
   t->lit=t->rim|t->far|t->arc;t->unused=0;
  }
 }
 for(int pass=0,n=0;pass<2;pass++){       /* measure, then draw */
  if(pass){sp_deep_stamp=malloc((size_t)n);assert(sp_deep_stamp);n=0;}
  for(int k=0;k<SP_DEEP_STAMPS;k++){
   bool soft=k>7;float r=soft?4.2f+1.1f*(k-8):1+.5f*k,ring=soft?0:sp_smooth((r-1.2f)*1.2f),out=soft?r+.6f:r+.55f+.75f*ring,hollow=soft?0:sp_smooth((r-1.6f)*.5f);   /* the smallest have no ring */
   int w=(int)(2*out)+1;sp_deep_stamp_w[k]=(uint8_t)w;sp_deep_stamp_at[k]=(uint16_t)n;
   for(int f=0;f<4;f++)sp_deep_stamp_from[k][f]=(int8_t)ceilf(f*.25f-out-.5f);
   for(int f=0;f<16;f++)for(int y=0;y<w;y++)for(int x=0;x<w;x++,n++)if(pass){
    float dx=x+sp_deep_stamp_from[k][f&3]+.5f-(f&3)*.25f,dy=y+sp_deep_stamp_from[k][f>>2]+.5f-(f>>2)*.25f,far=sqrtf(dx*dx+dy*dy),in=1-sp_smooth((far-(r-.7f))*(1.f/1.2f));
    float v=soft?.62f*(1-sp_smooth((far-(r-2))*(1.f/3.2f))):in*(1-.62f*hollow*(1-sp_smooth((far-(r-1.9f))*(1.f/1.1f))))-.42f*ring*sp_deep_bell((far-(r+.75f))*(1.f/.45f))*(1-in);
    sp_deep_stamp[n]=far>out?0:(int8_t)(sp_clamp(v,-1,1)*127);
   }
  }
 }
 sp_deep_specks=malloc(SP_DEEP_SPECKS*sizeof*sp_deep_specks);assert(sp_deep_specks);
 sp_deep_sprites=malloc(SP_DEEP_SPRITES*sizeof*sp_deep_sprites);assert(sp_deep_sprites);
 sp_deep_b=calloc(SP_DEEP_MAX,sizeof*sp_deep_b);assert(sp_deep_b);
}
/* ---- the stream ----
 * Its middle at panel row y, in px: up out of the cloud and on over the right edge near the top, leaning about 30
 * degrees to the right all the way, a little more where it leaves the cloud. */
static inline float sp_deep_path(float y){
 static const float at[13]={1.14f,1.07f,1.f,.935f,.87f,.785f,.68f,.565f,.455f,.37f,.31f,.265f,.23f};   /* y = -.1 .. 1.1 of the height */
 float f=sp_clamp(y*(10.f/SPARKLES_H)+1,0,11.99f);int i=(int)f;float u=f-i;
 float a=at[i?i-1:0],b=at[i],c=at[i+1],e=at[i<11?i+2:12];
 return SPARKLES_W*(b+.5f*u*(c-a+u*(2*a-5*b+4*c-e+u*(3*(b-c)+e-a))));
}
/* Half its width: a wide cloud, a narrow stream. */
static inline float sp_deep_half(float y){return SPARKLES_W*(.14f+.15f*sp_smooth((y*(1.f/SPARKLES_H)-.20f)*2.6f));}
/* The still part of the water at panel pixel (x,y): glow 0..1 (sun and haze), reach 0..1 (how strongly a beam
 * shows there) and the beam index (its angle from straight down). */
static inline int sp_deep_backdrop(float x,float y,float*glow_out,float*reach_out){
 float dx=x-SP_DEEP_SUN_X,dy=y-SP_DEEP_SUN_Y,r=sqrtf(dx*dx+dy*dy),v=y*(1.f/SPARKLES_H);
 float depth=1-.97f*sp_smooth((v-.44f)*(1.f/.50f));   /* light dies out toward the bottom */
 float top=.74f+.26f*sp_smooth(v*(1.f/.16f));          /* slight vignette at the surface */
 /* a wide soft glow, white in the middle without an edge; darker around it than the footage, so bubbles stand out */
 float glow=.52f*expf(-r*r*(1.f/(92.f*92.f)))+.62f*expf(-r*r*(1.f/(205.f*205.f)));
 float a=atan2f(dx,dy);                                /* 0 = straight down */
 /* the light the cloud and the stream scatter, as in the footage */
 float cx=(x*(1.f/SPARKLES_W)-.33f)*(1.f/.42f),cy=(v-.61f)*(1.f/.15f),sx=(x-sp_deep_path(y))*(1.f/(.16f*SPARKLES_W));
 float haze=46.f*expf(-cx*cx-cy*cy)+20.f*expf(-sx*sx)*sp_smooth((.62f-v)*5.f);
 *glow_out=sp_clamp(glow*depth*top*255.f+4.f*depth+haze,0,255)*(1.f/255.f);
 /* beams come out of the glow, carry furthest downward and fade out near the floor and straight above */
 float carry=sp_smooth((r-26)*(1.f/90.f))*expf(-r*(1.f/230.f))*depth*(1-sp_smooth((fabsf(a)-2.f)*(1.f/.9f)));
 *reach_out=sp_clamp(carry*top*105.f,0,255)*(1.f/255.f);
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
 float a=sp_deep_noise1(i*(1.f/29.f)+t*.10f,11),b=sp_deep_noise1(i*(1.f/14.f)-t*.16f,29),c=sp_deep_noise1(i*(1.f/61.f)+t*.05f,47);
 float v=a*(.55f+.45f*b)*(.45f+.55f*c);v=sp_clamp((v-.10f)*2.0f,0,1);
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
/* The way it goes there: the angle from straight up, to the right. */
static inline float sp_deep_lean(float y){return atanf((sp_deep_path(y-12)-sp_deep_path(y+12))*(1.f/24.f));}
/* A session's own traits, all from its id: a lane in the stream, a place in the cloud and a size. */
static inline float sp_deep_lane(uint32_t k){return 1.45f*sp_random(k+1)-1;}   /* rather on its left: longer in the picture */
static inline float sp_deep_home(uint32_t k,float crowd){return SPARKLES_W*(.08f+(.54f+.40f*(1-crowd))*sp_random(k+2));}
static inline float sp_deep_depth(uint32_t k){return SPARKLES_H*(.53f+.36f*sp_random(k+3));}
static inline float sp_deep_mouth(uint32_t k){return SPARKLES_H*(.78f+.09f*sp_random(k+5));}   /* where it leaves the cloud */
#define SP_DEEP_TOP (-42.f)     /* a working bubble is out of the picture here, */
#define SP_DEEP_SIDE (SPARKLES_W+42.f)   /* or here */
/* Many sessions share the water: bubbles shrink so the total area stays bounded. */
static inline float sp_deep_crowd(unsigned n){return n<=10?1.f:fmaxf(sqrtf(10.f/n),.36f);}
static inline float sp_deep_radius(uint32_t k,float work,float crowd){
 float r=sp_random(k+4);return fmaxf(((12.f+4.f*r)+(9.5f+5.5f*r)*work)*crowd,6.f);  /* idle 12..16, working 21..31 px */
}
/* Working ones grow on their way up. */
static inline float sp_deep_grow(float y,float work){return 1+(.18f-.26f*sp_clamp(y*(1.f/SPARKLES_H),0,1))*work;}
static inline float sp_deep_size(const sp_deep_bubble*b,float now,float crowd){
 return sp_deep_radius(b->key,b->work,crowd)*sp_deep_grow(b->y,b->work)*(.30f+.70f*sp_smooth((now-b->out)*(1.f/1.8f)));
}
/* Match the bubbles to the open sessions, then move them by the time that passed. */
static inline void sp_deep_step(const uint64_t*ids,const uint8_t*idle,unsigned count,float now,float crowd){
 sp_deep_bubbles_init();
 count=ids?(count>SP_DEEP_MAX?SP_DEEP_MAX:count):0;
 bool fresh=sp_deep_time<0||now<sp_deep_time||now-sp_deep_time>2.f;   /* page just opened: already in place */
 float dt=fresh?0:sp_clamp(now-sp_deep_time,0,.25f),wide=1+1.4f*(1-crowd);sp_deep_time=now;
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
   float y=want<=0?sp_deep_depth(key):(fresh?SPARKLES_H*(.20f+.64f*sp_random(key+5)):sp_deep_mouth(key)),since=fresh?now-10:now;
   float x=want<=0?sp_deep_home(key,crowd):sp_deep_path(y)+sp_deep_lane(key)*sp_deep_half(y)*wide;
   *b=(sp_deep_bubble){key,x,y,want,-1,since,since};
  }
  b->gone=-1;b->work+=(want-b->work)*(1-expf(-dt*1.8f));
 }
 unsigned keep=0;float level=0;
 for(unsigned i=0;i<sp_deep_n;i++){
  sp_deep_bubble b=sp_deep_b[i];
  if(b.gone>=0){b.gone+=dt;if(b.gone>=SP_DEEP_POP||fresh)continue;}
  /* Bubbles do not sink: one whose session goes idle high up leaves with the stream and is in the cloud again. */
  float home=sp_deep_depth(b.key),go=b.y<home-SPARKLES_H*.12f?1.f:b.work;
  /* slow in the cloud, more than twice as fast at the top, as in the footage */
  float rise=(10.f+21.f*(1-sp_clamp(b.y*(1.f/SPARKLES_H),0,1)))*(.85f+.30f*sp_random(b.key+6))*go;   /* px/s */
  float hover=sp_clamp((home-b.y)*.7f,-26.f,6.f)*(1-go);      /* back to its place in the cloud */
  float was=b.y;b.y+=(hover-rise)*dt;
  if((b.y<SP_DEEP_TOP||b.x>SP_DEEP_SIDE)&&go>.5f){          /* from the cloud again */
   if(b.work>.5f){b.y=sp_deep_mouth(b.key);b.x=sp_deep_path(b.y)+sp_deep_lane(b.key)*sp_deep_half(b.y)*wide;}else{b.y=home;b.x=sp_deep_home(b.key,crowd);}
   b.out=now;
  }
  else{
   float aim=sp_deep_home(b.key,crowd);aim+=(sp_deep_path(b.y)+sp_deep_lane(b.key)*sp_deep_half(b.y)*wide-aim)*go;
   b.x+=(sp_deep_path(b.y)-sp_deep_path(was))*go+(aim-b.x)*sp_clamp(dt*.6f,0,1);
  }
  float here=(b.gone>=0?1-b.gone*(1.f/SP_DEEP_POP):1.f)*sp_smooth((now-b.born)*(1.f/1.5f))*(.30f+.70f*b.work);
  if(here>level)level=here;
  sp_deep_b[keep++]=b;
 }
 sp_deep_n=keep;sp_deep_level=level;
 /* Bubbles that touch make room, so each session stays countable: in the cloud sideways, in the stream the one in
  * front hurries on as well. Nothing is ever pushed down. */
 static float reach[SP_DEEP_MAX];
 for(unsigned i=0;i<sp_deep_n;i++)reach[i]=sp_deep_size(&sp_deep_b[i],now,crowd)*1.14f+2*crowd;
 for(int pass=0;pass<(fresh?12:1);pass++)for(unsigned i=0;i<sp_deep_n;i++)for(unsigned j=i+1;j<sp_deep_n;j++){
  sp_deep_bubble*a=&sp_deep_b[i],*b=&sp_deep_b[j];float dy=b->y-a->y,dx=b->x-a->x;
  float want=reach[i]+reach[j];
  if(dy>want||dy<-want||dx>want||dx<-want||dx*dx+dy*dy>=want*want)continue;
  float l=sqrtf(dx*dx+dy*dy),push=(want-l)*(fresh?.5f:sp_clamp(dt*3.f,0,.5f)),both=a->work*b->work,in=l>1?1.f/l:1.f;
  float side=(dx<0||(dx==0&&a->key<b->key)?-1.f:1.f)*(1-both)+dx*in*both,up=dy*in*push;
  a->x=sp_clamp(a->x-side*push,22.f,SPARKLES_W-16.f+90.f*a->work);b->x=sp_clamp(b->x+side*push,22.f,SPARKLES_W-16.f+90.f*b->work);
  if(up>0)a->y=fmaxf(a->y-up*a->work,fminf(a->y,SP_DEEP_TOP));else b->y=fmaxf(b->y+up*b->work,fminf(b->y,SP_DEEP_TOP));
 }
}
/* ---- shapes ----
 * A bubble's outline is q(u,v) = 1 in its own units (u,v = offset / radius). Round is q = u^2 + v^2; taking off a
 * share of Re/Im (u+iv)^2 flattens it, of (u+iv)^3 makes it lopsided: a few multiplies per pixel, no angles or
 * square roots. A joined pair is two round fields melted together (polynomial smooth minimum). */
enum {SP_DEEP_OVAL,SP_DEEP_CAP,SP_DEEP_LUMP,SP_DEEP_PAIR,SP_DEEP_BEAD,SP_DEEP_KINDS};   /* cap: a dome over a flat base, as large bubbles rise */
static inline int sp_deep_kind(uint32_t k){float r=sp_random(k+8);return r<.28f?SP_DEEP_OVAL:(r<.60f?SP_DEEP_CAP:(r<.76f?SP_DEEP_LUMP:(r<.87f?SP_DEEP_PAIR:SP_DEEP_BEAD)));}
/* The outline now, for a bubble of `size` px radius: every bubble wobbles at its own pace; shake 0..1 (a finger close
 * by) makes it swing wider. Small bubbles stay nearly round, as they do in water. lean: the angle it travels at, from
 * straight up to the right. Domes tip half way into it; most ovals lie along it, as in the footage, the rest level. */
static inline sp_deep_shape sp_deep_shape_of(uint32_t k,float t,float size,float soft,float shake,float lean){
 sp_deep_shape h={0};h.kind=sp_deep_kind(k);h.soft=sp_clamp(soft,0,1);
 float bend=sp_clamp((size-4.f)*(1.f/7.f),.12f,1);
 if(h.kind==SP_DEEP_PAIR&&size<9.f)h.kind=SP_DEEP_OVAL;
 float ph=sp_random(k+9)*6.2831853f,w=1.5f+1.2f*sp_random(k+10),o=sinf(t*w+ph),o2=sinf(t*w*1.37f+ph*2.1f),a2,a3=0;
 float tilt=(.26f+.4f*shake)*sinf(t*.7f+ph*1.3f);
 if(h.kind==SP_DEEP_OVAL&&lean!=0&&sp_random(k+13)<.6f)tilt+=lean-1.5707963f+.9f*(sp_random(k+14)-.5f);
 shake=sp_clamp(shake,0,1);
 if(h.kind==SP_DEEP_PAIR){
  float r2=.44f+.12f*sp_random(k+11),turn=ph+tilt,gap=.92f+.06f*o,c=cosf(turn),s=sinf(turn);   /* two lobes, slowly rocking */
  float r1=.74f,s1=-.30f,s2=s1+gap;
  h.x1=c*s1;h.y1=s*s1;h.i1=1.f/(r1*r1);h.x2=c*s2;h.y2=s*s2;h.i2=1.f/(r2*r2);
  h.ext=fmaxf(-s1+r1,s2+r2)*1.10f+.08f;
  return h;
 }
 if(h.kind==SP_DEEP_OVAL){a2=.25f+.05f*o+.06f*shake*o2;a3=.02f*o2;}
 else if(h.kind==SP_DEEP_CAP){a2=.20f+.04f*o+.05f*shake*o2;a3=.11f+.025f*o2;tilt=tilt*.6f+lean*.5f;}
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
/* Note a speck down: centre and radius in px (soft: 0..2 picks a soft disc instead). */
static inline void sp_deep_dot(float x,float y,float r,int soft,float alpha){
 int k=soft>=0?8+soft:(int)sp_clamp((r-1)*2+.5f,0,7),a=(int)(sp_clamp(alpha,0,1)*255);
 if(sp_deep_speck_n>=SP_DEEP_SPECKS||a<12||!(x>-8)||!(y>-8)||!(x<SPARKLES_W+8)||!(y<SPARKLES_H+8))return;
 int qx=(int)(x*4+64)-64,qy=(int)(y*4+64)-64;            /* quarters of a pixel, rounded down */
 sp_deep_specks[sp_deep_speck_n++]=(sp_deep_speck){(int16_t)((qx>>2)+sp_deep_stamp_from[k][qx&3]),(int16_t)((qy>>2)+sp_deep_stamp_from[k][qy&3]),-1,(uint8_t)(k|(qx&3)<<4|(qy&3)<<6),(uint8_t)a};
}
static inline int sp_deep_dot_top(const sp_deep_speck*s){return s->y<0?0:s->y;}
static inline int sp_deep_dot_end(const sp_deep_speck*s){return s->y+sp_deep_stamp_w[s->kind&15]-1;}
typedef bool(*sp_deep_clip)(int x,int y,const void*ctx);
static inline void sp_deep_dot_row(const sp_deep_speck*s,int y,uint16_t*row,uint16_t silver,sp_deep_clip clip,const void*ctx){
 int k=s->kind&15,w=sp_deep_stamp_w[k],amp=s->amp,j=s->x<0?-s->x:0,end=s->x+w>SPARKLES_W?SPARKLES_W-s->x:w;
 const int8_t*stamp=sp_deep_stamp+sp_deep_stamp_at[k]+((s->kind>>4)*w+y-s->y)*w;
 for(row+=s->x;j<end;j++){
  int v=stamp[j]*amp;if((v<1024&&v>-1024)||(clip&&!clip(s->x+j,y,ctx)))continue;
  row[j]=v>0?sp_blend565(row[j],silver,(unsigned)v>>7):sp_blend565(row[j],0,(unsigned)-v>>7);
 }
}
/* The noted bubbles straight onto an RGB565 picture (a crossfade between styles, the Home tile). `clip` says which
 * pixels may change; its region is convex, so with all four corners of a bubble inside, every pixel is. */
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
 for(int i=0;i<sp_deep_speck_n;i++){
  const sp_deep_speck*s=&sp_deep_specks[i];int end=sp_deep_dot_end(s);
  for(int y=sp_deep_dot_top(s);y<=end&&y<SPARKLES_H;y++)sp_deep_dot_row(s,y,out+(size_t)y*stride,silver,clip,ctx);
 }
}
/* The whole frame. Every cell row is built once in internal RAM and copied to its two panel rows; where bubbles are,
 * each panel row is redone at full resolution from the 8-bit light, 16 px blocks at a time and only those touched.
 * The mist goes on top, still in internal RAM. */
static inline void sp_deep_compose(uint16_t*out,unsigned stride){
 static const uint32_t bayer[4]={0x05010400u,0x03070206u,0x04000501u,0x02060307u};   /* 0..7, 4x4 ordered */
 static uint32_t cells[SP_MW];static uint16_t mixed[SPARKLES_W];static uint8_t line[SPARKLES_W];
 static int16_t head[SPARKLES_H],active[SP_DEEP_SPRITES],first[SPARKLES_H],near[SP_DEEP_SPECKS];
 const uint16_t silver=sp_pack_lcd(243,250,255);
 int n=0,m=0;
 memset(head,255,sizeof head);memset(first,255,sizeof first);
 for(int i=sp_deep_speck_n-1;i>=0;i--){sp_deep_speck*s=&sp_deep_specks[i];int y=sp_deep_dot_top(s);if(y>=SPARKLES_H||sp_deep_dot_end(s)<y)continue;s->next=first[y];first[y]=(int16_t)i;}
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
   for(int i=first[yy];i>=0;i=sp_deep_specks[i].next)near[m++]=(int16_t)i;
   if(!touched&&!m){memcpy(out+(size_t)yy*stride,cells,sizeof cells);continue;}
   memcpy(mixed,cells,sizeof cells);
   for(int g=0;g<SPARKLES_W/16;g++)if(touched>>g&1)
    for(int x=g*16;x<g*16+16;x++)mixed[x]=sp_deep_pal[line[x]+((bayer[y&3]>>(((x>>1)&3)*8))&7)];   /* deep_row's dither: no seam around a block */
   keep=0;
   for(int k=0;k<m;k++){const sp_deep_speck*s=&sp_deep_specks[near[k]];sp_deep_dot_row(s,yy,mixed,silver,NULL,NULL);if(sp_deep_dot_end(s)>yy)near[keep++]=near[k];}
   m=keep;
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
#define SP_DEEP_FIZZ_BIG 17.f    /* the few large ones a touch lets go first; a working session starts at 19 */
static inline uint32_t sp_deep_bits(float f){uint32_t u;memcpy(&u,&f,sizeof u);return u;}
typedef struct {float x,y,r,a,soft,shake,lean;uint32_t k;} sp_deep_fizzle;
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
   /* they join the stream's way: as far to the right as it goes over that height, less where the edge is near */
   float mid=sp_deep_path(b->y),room=sp_clamp((SPARKLES_W-14.f-b->x)/fmaxf(SPARKLES_W-14.f-mid,60.f),0,1);
   float x=b->x+ox*out+(sp_deep_path(b->y-rise)-mid)*room+sinf(old*(3.f+2.f*sp_random(k+5))+ph)*(1.5f+3.f*old),y=b->y+oy*out-rise;
   float r=1.8f+4.4f*size*size;                                    /* mostly specks */
   if(big)r=touch?(SP_DEEP_FIZZ_BIG-2.f*size)*(1.f-.25f*j):10.f+5.f*size;
   else if(!touch&&sp_random(k+8)<.25f)r=5.5f+(SP_DEEP_FIZZ_R-5.5f)*size;
   r*=.5f+.5f*sp_smooth(old*(1.f/.18f));
   float a=(big?1.f:.76f+.24f*size)*sp_smooth(old*(1.f/.08f)+.35f)*(1-sp_smooth((old/life-.62f)*(1.f/.38f)))*sp_smooth((y-14.f)*(1.f/36.f));
   /* some out of focus; a fresh large one wobbles hard */
   f[n++]=(sp_deep_fizzle){x,y,r,sp_clamp(a,0,1),!big&&sp_random(k+6)<.22f?.75f:0.f,big?1-sp_smooth(old):0.f,sp_deep_lean(y)*room,k};
  }
 }
 /* They make room, or their rims tangle: from the oldest on, each is pushed clear of the session bubbles already noted
  * and of the older ones, as far as those are visible, so a bubble that appears or fades moves its neighbours gently. */
 const int noted=sp_deep_sprite_n;
 for(int i=n-1;i>=0;i--){
  sp_deep_fizzle*b=&f[i];
  for(int j=0;j<noted;j++){
   const sp_deep_sprite*o=&sp_deep_sprites[j];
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
  for(int j=0;j<noted;j++){                                           /* no room left between two sessions: it fades */
   const sp_deep_sprite*o=&sp_deep_sprites[j];
   float dx=b->x-o->cx,dy=b->y-o->cy,near=b->r+o->R;
   if(dx*dx+dy*dy<near*near)b->a*=sp_clamp(1-(near-sqrtf(dx*dx+dy*dy))*2.f/b->r,0,1);
  }
  sp_deep_shape h=sp_deep_shape_of(b->k,now,b->r,b->soft,b->shake,b->lean);
  sp_deep_put(b->x,b->y,b->r,b->a,&h,SP_DEEP_SUN_X,SP_DEEP_SUN_Y);
 }
 return n;
}
/* Where a session's bubble is drawn now: its slow sway on top of the stepped position. The stream runs out over the
 * right edge, as it does in the footage; idle ones stay whole. */
static inline void sp_deep_place(const sp_deep_bubble*b,float now,float r,float*x,float*y,float*alpha){
 float ph=sp_random(b->key+7)*6.2831853f,edge=r*1.36f+3;                /* a flat one reaches this far sideways */
 *x=sp_clamp(b->x+sinf(now*(.55f+.5f*b->work)+ph)*4.f,edge,SPARKLES_W-edge+(edge+60.f)*b->work);
 *y=b->y+sinf(now*.8f+ph*1.7f)*4.f*(1-b->work);
 *alpha=(.74f+.26f*b->work)*sp_smooth((now-b->out)*(1.f/.7f)+.1f);
}
/* How far out of focus: working bubbles are sharp, about half of the idle ones soft. */
static inline float sp_deep_softness(const sp_deep_bubble*b){return (1-b->work)*(sp_random(b->key+12)<.5f?.72f:.12f);}
/* ---- mist ----
 * The specks of the footage: a stream of them along the path, a cloud that slowly spreads, and a few large soft ones
 * near the lens at the bottom. Where each one is follows from the time alone. */
#define SP_DEEP_MIST_STREAM 240  /* each with a companion, */
#define SP_DEEP_MIST_CLOUD 440   /* and these with two: they travel in clusters */
#define SP_DEEP_MIST_NEAR 36
_Static_assert(2*SP_DEEP_MIST_STREAM+3*SP_DEEP_MIST_CLOUD+SP_DEEP_MIST_NEAR<=SP_DEEP_SPECKS,"every speck has a place");
/* Where the page's area lies on the canvas: the page itself, or the glass of the Home tile. */
typedef struct {float x,y,kx,ky,size,dim;} sp_deep_view;
static inline float sp_deep_turn(uint32_t k,float now,float period,uint32_t*own){   /* 0..1 through its life, and a new self each time */
 float f=now/period+sp_random(k),n=floorf(f);*own=sp_hash(k^((uint32_t)(int32_t)n*0x9e3779b9u));return f-n;
}
static inline void sp_deep_mist(const sp_deep_view*w,float now,float level,float crowd,int every){
 sp_deep_speck_n=0;
 if(level<=.01f)return;
 float size=(.6f+.4f*crowd)*w->size;
 for(int i=0;i<SP_DEEP_MIST_STREAM+SP_DEEP_MIST_CLOUD+SP_DEEP_MIST_NEAR;i+=every){
  uint32_t k=sp_hash(0x6d697374u+(unsigned)i*0x01000193u),o;float x,y,r=0,a,p,q,on=sp_clamp((level-.9f*sp_random(k+1))*8,0,1);int soft=-1;
  if(on<=0)continue;
  if(i<SP_DEEP_MIST_STREAM){
   p=sp_deep_turn(k,now,17.f+9.f*sp_random(k+2),&o);q=sp_random(o+1);
   y=SPARKLES_H*(.68f-.72f*(.6f*p+.4f*p*p));                                    /* more than twice as fast at the end */
   x=sp_deep_path(y)+(sp_random(o+2)+sp_random(o+3)-1)*1.2f*sp_deep_half(y);
   r=1.f+(.5f+3.3f*q*q*q)*p;a=sp_smooth(p*8)*(1-sp_smooth((p-.94f)*16))*(.50f+.50f*sp_random(o+4));
  }else if(i<SP_DEEP_MIST_STREAM+SP_DEEP_MIST_CLOUD){
   p=sp_deep_turn(k,now,9.f+6.f*sp_random(k+2),&o);q=sp_random(o+1);
   float wide=.88f+.24f*p,at=sp_random(o+2);                                    /* spreads from its middle; lower on the right */
   x=SPARKLES_W*(.30f+.78f*wide*(at-.5f));
   y=SPARKLES_H*(.60f+.08f*at+.22f*wide*(sp_random(o+5)+sp_random(o+6)-1))-6.f*p;
   r=1.f+1.5f*q*q*q;a=sp_smooth(p*5)*(1-sp_smooth((p-.75f)*4))*(.35f+.65f*sp_random(o+4));
  }else{
   p=sp_deep_turn(k,now,8.f+6.f*sp_random(k+2),&o);soft=(int)(2.99f*sp_random(o+1));
   x=SPARKLES_W*(.05f+.70f*sp_random(o+2));y=SPARKLES_H*(.77f+.18f*sp_random(o+3))+10.f*p;x+=(x-SPARKLES_W*.45f)*.10f*p;
   a=sp_smooth(p*4)*(1-sp_smooth((p-.7f)*3.3f))*(.25f+.40f*sp_random(o+4));
   if(size<.8f){soft=-1;r=4;}                                                   /* the small picture has no soft ones */
  }
  a*=on*w->dim;sp_deep_dot(w->x+x*w->kx,w->y+y*w->ky,r*size,soft,a);
  for(int c=soft>=0||i>=SP_DEEP_MIST_STREAM+SP_DEEP_MIST_CLOUD?0:(i<SP_DEEP_MIST_STREAM?1:2);c>0;c--){
   uint32_t h=sp_hash(o+(unsigned)c*0x9e3779b9u);
   sp_deep_dot(w->x+(x+((int)(h&255)-128)*(11.f/128))*w->kx,w->y+(y+((int)(h>>8&255)-128)*(9.f/128))*w->ky,1.f+(h>>30)*.25f*size,-1,a*(.5f+(h>>16&255)*(.5f/255)));
  }
 }
}
/* Every bubble of the frame, noted down for sp_deep_compose or sp_deep_over. */
static inline void sp_deep_bubbles(const sparkles_state*s,float now){
 sp_deep_bubbles_init();sp_deep_sprite_n=0;
 float crowd=sp_deep_crowd(s->bubble_count);sp_deep_step(s->bubble_ids,s->bubble_idle,s->bubble_count,now,crowd);
 float fx=(s->touch_x+1)*.5f*(SPARKLES_W-1),fy=(s->touch_y+1)*.5f*(SPARKLES_H-1);
 for(unsigned i=0;i<sp_deep_n;i++){
  const sp_deep_bubble*b=&sp_deep_b[i];float r=sp_deep_size(b,now,crowd),x,y,a,shake=0,lean=sp_deep_lean(b->y)*b->work;
  sp_deep_place(b,now,r,&x,&y,&a);
  if(b->gone>=0){float u=b->gone*(1.f/SP_DEEP_POP);r*=1+.55f*u;a*=(1-u)*(1-u);}
  if(s->strength>.002f){   /* the finger parts the bubbles; they drift back as its strength fades */
   float dx=x-fx,dy=y-fy,d=sqrtf(dx*dx+dy*dy);
   shake=sp_clamp(1-d*(1.f/112.f),0,1)*s->strength;
   if(d<1){dx=1;dy=0;d=1;}
   x+=dx/d*shake*58.f;y+=dy/d*shake*58.f;
  }
  sp_deep_shape h=sp_deep_shape_of(b->key,now,r,sp_deep_softness(b),shake,lean);
  sp_deep_put(x,y,r,a,&h,SP_DEEP_SUN_X,SP_DEEP_SUN_Y);
 }
 sp_deep_fizz(s,now);
 sp_deep_mist(&(sp_deep_view){0,0,1,1,1,1},now,sp_deep_level,crowd,1);
}
