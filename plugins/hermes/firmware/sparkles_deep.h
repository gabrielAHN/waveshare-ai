#pragma once
/* Sparkles style "Deep": looking up through the water at the sun, one bubble per open Hermes session.
 * Included by sparkles.h only.
 *   working session = a large bubble that rides the stream: out of the cloud at the lower left, past the sun on its
 *                     right side, then nearly straight up, faster and larger on the way, out over the top, and from
 *                     the cloud again
 *   idle session    = a smaller, dimmer bubble that floats in the cloud
 *   new session     = comes out of the cloud, small at first; closed session = its bubble swells and pops
 * The cloud is only the hazy water at the lower left. Nothing else floats in the water: every bubble is a session, or
 * was made by a finger.
 * The path, its width and its pace, the outlines and the light in them are measured from a reference clip of rising air
 * bubbles (a generated one, not a film), "the clip" below (sparkles_clip.h). Each session has its own piece of a bubble's
 * life there, mirrored or not, and flaps through it.
 *   two that come close      = their skins reach for each other, a neck forms, and one skin goes round both, with a thin
 *                     dark line between them, so each can still be counted (sp_deep_lights)
 *   one behind another       = is drawn into its wake, catches up, presses into it, goes with it for some seconds and comes
 *                     off again (sp_deep_meet). So do idle ones in the cloud
 *   finger on a session's bubble = that bubble slowly grows and goes with the finger; let go, it goes its way again
 *   finger on open water         = bubbles of its own (sparkles_finger.h), several at once, each of its own size and
 *                     outline, rising and wobbling, the large ones faster; the sessions' move aside for a large one
 *   session starts to work = its bubble swells for a moment and joins the stream
 * The Home tile (home_render.h) has the same bubbles: sp_deep_step, sp_deep_note and sp_deep_over.
 * Memory: 53 KB of tables, 42 KB for the sessions and what is to be drawn, and 29 KB for every eight bubbles that were ever
 * in the picture at once, all of it in PSRAM on the board (sp_deep_store).
 * The scene is grey, so a frame is an 8-bit light grid (93x113), smoothly doubled to 2 px cells and mapped through
 * one dithered RGB565 palette. Bubbles are drawn into each panel row at full resolution before it leaves internal
 * RAM (sp_deep_compose), on the 8-bit light and not on RGB565, so their soft parts do not band. The light grid loop
 * is written in Blood (blood/src/sparkles_kernels.blood); the C version below is the reference the host tests run. */
#include "sparkles_clip.h"
#define SP_DEEP 1
#define SP_DEEP_MAX 128
#define SP_DEEP_W (SPARKLES_W/4+1)   /* grid corners, so every 2 px cell lies between two of them */
#define SP_DEEP_H (SPARKLES_H/4+1)
#define SP_DEEP_CELLS (SP_DEEP_W*SP_DEEP_H)
#define SP_DEEP_BEAMS 1024
#define SP_DEEP_CLOSE 64         /* of them, the last: they go over into the first ones */
#define SP_DEEP_SUN_X 203.f      /* where the clip's streaks of light meet */
#define SP_DEEP_SUN_Y 192.f
#define SP_DEEP_POP .35f        /* seconds a closed session's bubble takes to pop */
/* gone: seconds since closed, <0 = open; out: when it last left the cloud; form: which outline it has; want: works
 * (1) or idle (0); kick: when it last started to work; swell: 0..1, larger for a finger or a start; sway: how far it
 * is in its sway, 0..2 pi (kept, not worked out of the time: its pace follows the work); sx,sy,sr: where the page last
 * drew it and how large, sr 0 = nowhere.
 * lead: the key of the bubble it has run into from behind, 0: none; join: 0..1, how far; until: when the two part; rest:
 * before that it joins no other; near: 0..1, how close it is behind another; hit: 0..1, how much
 * of the last meeting it still feels; shake: how much its skin trembles from that, and beat: where in it it is; at: its outline now, and flip: mirrored (sp_deep_flap). */
typedef struct {uint32_t key;float x,y,work,gone,out;uint32_t form;float want,kick,swell,sway,sx,sy,sr;
 uint32_t lead;float join,until,rest,near,hit,shake,beat,at;bool flip;} sp_deep_bubble;
static sp_deep_bubble *sp_deep_b;
static unsigned sp_deep_n;
static float sp_deep_time=-1;            /* the last step */
static uint16_t *sp_deep_angle;          /* beam index per backdrop cell */
static uint8_t *sp_deep_glow,*sp_deep_reach,*sp_deep_grid;
#define SP_DEEP_PAL 512
static uint16_t sp_deep_pal[SP_DEEP_PAL]; /* brightness + dither -> LCD-order RGB565 */
static uint8_t sp_deep_beam[SP_DEEP_BEAMS];
/* An outline as it is drawn (sp_deep_shape_of): at: where on the clip's list, between two of its pictures; flip:
 * mirrored; c,s: its tilt; wide: so much wider than in the clip, and that much lower; soft: 0..1 out of focus;
 * left..bottom: the box round it, in radii; id: whose it is. */
typedef struct {float at,c,s,wide,soft,left,right,top,bottom;uint32_t id;int kind;bool flip;float back;} sp_deep_shape;
/* The two pictures it is between as one, by the way (sparkles_clip.h; the first two columns again at the end): edge:
 * to the outline, in radii, and inv: 1/edge; light: +128, as it was for `id` at `was` (sp_deep_skin_of). from..to: the
 * columns it is looked at on each row of its box (sp_deep_span). */
#define SP_DEEP_COLS (SP_CLIP_WAYS+2)
#define SP_DEEP_TALL 256
typedef struct {float edge[SP_DEEP_COLS],inv[SP_DEEP_COLS],was;uint32_t id;bool flip;int8_t back;uint8_t light[SP_CLIP_RINGS][SP_DEEP_COLS];int16_t from[SP_DEEP_TALL],to[SP_DEEP_TALL];} sp_deep_skin;
/* One bubble to draw: centre and radius in px; amp: its light; fade: 1, less for one that comes or goes; neck: how far its
 * skin reaches for another's, px; far: from its middle, in radii, squared: farther out it is nothing; its box on the panel
 * (x0..y1), and where it is looked at (a0..b1): farther out with another one near. */
typedef struct {sp_deep_shape h;sp_deep_skin*skin;float cx,cy,R,inv,amp,fade,neck,far;int16_t x0,x1,y0,y1,a0,a1,b0,b1,next;} sp_deep_sprite;
#define SP_DEEP_SPRITES (SP_DEEP_MAX+SP_OWN_MAX)
/* One bubble on one row: its offset in the tilted frame at column 0 and what a column adds, its columns and its light.
 * Inside, every column is looked up: its light is finer than two of them. Beside it, jump * ((distance / edge)^2 -
 * SP_DEEP_PAST) are skipped. */
typedef struct {const sp_deep_sprite*s;const sp_deep_skin*skin;float U,V,dU,dV,amp,fade,jump,far;int a,b;} sp_deep_run;
static sp_deep_sprite*sp_deep_sprites;
static sp_deep_run*sp_deep_runs;
/* All of it in blocks larger than SP_DEEP_SMALL, which malloc puts in PSRAM on the board: the internal RAM that is free there
 * (about 50 KB) is for Wi-Fi and the DMA. Skins: eight more whenever there are more bubbles to draw than ever before. */
#define SP_DEEP_SMALL 16384              /* CONFIG_SPIRAM_MALLOC_ALWAYSINTERNAL */
#define SP_DEEP_EIGHT 8
typedef struct {sp_deep_sprite sprite[SP_DEEP_SPRITES];sp_deep_run run[SP_DEEP_SPRITES];sp_deep_bubble b[SP_DEEP_MAX];} sp_deep_store;
_Static_assert(sizeof(sp_deep_store)>SP_DEEP_SMALL&&SP_DEEP_EIGHT*sizeof(sp_deep_skin)>SP_DEEP_SMALL,"not out of the internal RAM");
static sp_deep_skin*sp_deep_skins[(SP_DEEP_SPRITES+SP_DEEP_EIGHT-1)/SP_DEEP_EIGHT];
static inline sp_deep_skin*sp_deep_skin_at(int i){
 sp_deep_skin**m=&sp_deep_skins[i/SP_DEEP_EIGHT];
 if(!*m){*m=malloc(SP_DEEP_EIGHT*sizeof**m);assert(*m);for(int k=0;k<SP_DEEP_EIGHT;k++){(*m)[k].id=0;(*m)[k].was=-9;(*m)[k].flip=false;(*m)[k].back=0;}}   /* (-9: nobody's yet) */
 return*m+i%SP_DEEP_EIGHT;
}
static int sp_deep_sprite_n;
static inline uint32_t sp_deep_key(uint64_t id){const uint32_t k=sp_hash((uint32_t)id^sp_hash((uint32_t)(id>>32)+0x9e3779b9u));return k?k:1;}   /* (0: no bubble) */
static inline void sp_deep_bubbles_init(void){
 if(sp_deep_b)return;
 sp_deep_store*m=calloc(1,sizeof*m);assert(m);sp_deep_sprites=m->sprite;sp_deep_runs=m->run;sp_deep_b=m->b;
}
/* ---- the stream ----
 * Its middle at panel row y, in px, where the clip has it: out of the cloud to the upper right, past the sun on the right
 * side of it, where the water is darker and a bubble stands out, and from there nearly straight up. */
static inline float sp_deep_path(float y){
 static const float at[13]={.907f,.905f,.903f,.901f,.898f,.890f,.860f,.770f,.633f,.546f,.495f,.454f,.432f};   /* y = -.1 .. 1.1 of the height */
 float f=sp_clamp(y*(10.f/SPARKLES_H)+1,0,11.99f);int i=(int)f;float u=f-i;
 float a=at[i?i-1:0],b=at[i],c=at[i+1],e=at[i<11?i+2:12];
 return SPARKLES_W*(b+.5f*u*(c-a+u*(2*a-5*b+4*c-e+u*(3*(b-c)+e-a))));
}
/* Half its width: a wide cloud, a narrow stream. */
static inline float sp_deep_half(float y){return SPARKLES_W*(.12f+.11f*sp_smooth((y*(1.f/SPARKLES_H)-.45f)*2.4f));}
/* The still part of the water at panel pixel (x,y): glow 0..1 (sun and cloud, as bright as in the clip), reach 0..1 (how
 * strongly a beam shows there) and the beam index (its angle from straight down). */
#define SP_DEEP_RAYS 78.f
#define SP_DEEP_BEAMED .30f              /* what the beams add on average, of their reach: the glow leaves room for it */
static inline float sp_deep_still(float x,float y){
 const float f=sp_clamp(x*(1.f/46.f),0,7.999f),g=sp_clamp(y*(1.f/32.f),0,13.999f);const int i=(int)f,j=(int)g;const float u=f-(float)i,v=g-(float)j;
 const float a[4]={(1-u)*(1-u)*(1-u),3*u*u*u-6*u*u+4,-3*u*u*u+3*u*u+3*u+1,u*u*u},b[4]={(1-v)*(1-v)*(1-v),3*v*v*v-6*v*v+4,-3*v*v*v+3*v*v+3*v+1,v*v*v};
 float s=0;for(int q=0;q<4;q++)for(int p=0;p<4;p++){const int c=i+p-1,d=j+q-1;s+=a[p]*b[q]*sp_clip_water[d<0?0:d>14?14:d][c<0?0:c>8?8:c];}
 return s*(1.f/36.f);
}
/* 0..1: how much a bubble there has the light behind it. Where the water is brighter than about 200 the clip's bubbles
 * have a dark line along their whole edge, the top too (sp_deep_skin_of); in darker water their top is bright. */
static inline float sp_deep_backlit(float x,float y){return sp_smooth((sp_deep_still(x,y)-165)*(1.f/60.f));}
static inline int sp_deep_backdrop(float x,float y,float*glow_out,float*reach_out){
 const float dx=x-SP_DEEP_SUN_X,dy=y-SP_DEEP_SUN_Y,r=sqrtf(dx*dx+dy*dy),v=y*(1.f/SPARKLES_H),a=atan2f(dx,dy);   /* a: 0 = straight down */
 /* beams come out of the glow all round and fade out near the floor; a level one is fainter: along the rows it would look like a seam */
 const float reach=SP_DEEP_RAYS*sp_smooth((r-46)*(1.f/100.f))*expf(-r*(1.f/420.f))*(1-.85f*sp_smooth((v-.62f)*(1.f/.38f)))*(1-.6f*expf(-60*dy*dy/(r*r+1)));
 const float floor=1-.55f*sp_smooth((v-.80f)*(1.f/.22f));                                     /* the picture ends here, the clip does not: it gets darker */
 *glow_out=sp_clamp((sp_deep_still(x,y)-SP_DEEP_BEAMED*reach)*floor,0,255)*(1.f/255.f);
 *reach_out=sp_clamp(reach*floor,0,255)*(1.f/255.f);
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
static inline float sp_deep_noise1(float x,uint32_t from,uint32_t salt){
 float f=floorf(x);uint32_t i=from+(uint32_t)(int32_t)f;float u=sp_smooth(x-f);
 return sp_random(i*0x9e3779b9u+salt)*(1-u)+sp_random((i+1)*0x9e3779b9u+salt)*u;
}
/* Beams: two irregular combs drifting past each other, so shafts brighten, narrow and vanish, and broad ones under them,
 * as strong and as wide as in the clip. They never repeat: each comb drifts by whole steps a round of the clock, and the
 * rounds it was set back by count as whole numbers, so they stay exact. */
static inline float sp_deep_beam_at(int i,float t,unsigned rounds){
 const float turn=t*(1.f/SP_CLOCK_ROUND);
 float a=sp_deep_noise1(i*(1.f/14.f)+turn*10,rounds*10,11),b=sp_deep_noise1(i*(1.f/7.f)-turn*16,0-rounds*16,29),c=sp_deep_noise1(i*(1.f/130.f)+turn*2,rounds*2,47);
 float v=.7f*(a*(.55f+.45f*b)+c);v=sp_clamp((v-.25f)*2.f,0,1);
 return v*v*(3-2*v);
}
/* All round the sun; straight up, where the two ends of the table meet, the last go over into what comes before the first. */
static inline void sp_deep_beams(float t,unsigned rounds){
 for(int i=0;i<SP_DEEP_BEAMS;i++){
  float v=sp_deep_beam_at(i,t,rounds);const int k=i-(SP_DEEP_BEAMS-SP_DEEP_CLOSE);
  if(k>0){const float u=(float)k*(1.f/SP_DEEP_CLOSE);v=v*(1-u)+sp_deep_beam_at(i-SP_DEEP_BEAMS,t,rounds)*u;}
  sp_deep_beam[i]=(uint8_t)(v*255);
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
static float sp_deep_water_time=-1;static unsigned sp_deep_water_rounds;
static inline void sp_deep_water(float t,unsigned rounds){
 if(sp_deep_water_time>=0&&rounds==sp_deep_water_rounds&&t>=sp_deep_water_time&&t-sp_deep_water_time<SP_DEEP_WATER)return;
 sp_deep_water_time=t;sp_deep_water_rounds=rounds;
 sp_deep_beams(t,rounds);
 uint32_t bad=deep_light(sp_deep_angle,SP_DEEP_CELLS,sp_deep_glow,SP_DEEP_CELLS,sp_deep_reach,SP_DEEP_CELLS,sp_deep_beam,SP_DEEP_BEAMS,sp_deep_grid,SP_DEEP_CELLS);
 assert(!bad);(void)bad;
}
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
static inline float sp_deep_lane(uint32_t k){return 1.2f*sp_random(k+1)-1;}   /* rather on its left: the right edge would cut it off */
static inline float sp_deep_home(uint32_t k,float crowd){return SPARKLES_W*(.08f+(.54f+.40f*(1-crowd))*sp_random(k+2));}
static inline float sp_deep_depth(uint32_t k){return SPARKLES_H*(.53f+.36f*sp_random(k+3));}
static inline float sp_deep_mouth(uint32_t k){return SPARKLES_H*(.78f+.09f*sp_random(k+5));}   /* where it leaves the cloud */
#define SP_DEEP_OUT 1.62f       /* radii past the top: out of sight, whatever the outline */
#define SP_DEEP_LEAVE 1.8f      /* radii/s more for one that is mostly over the edge: small ones have less to go */
/* Where a bubble travels at height y. When many share the water the way is wider, but not wider than the picture. */
static inline float sp_deep_way_at(uint32_t k,float y,float wide){return fmaxf(sp_deep_path(y)+sp_deep_lane(k)*sp_deep_half(y)*wide,20.f);}
/* Many sessions share the water: bubbles shrink so the total area stays bounded. */
static inline float sp_deep_crowd(unsigned n){return n<=10?1.f:fmaxf(sqrtf(10.f/n),.36f);}
static inline float sp_deep_radius(uint32_t k,float work,float crowd){
 const float r=sp_random(k+4);return fmaxf(((12.f+4.f*r)+(8.1f+9.9f*r*r)*work)*crowd,6.f);  /* idle 12..16, working 20..34 px: few are large, as in the clip */
}
/* Working ones grow on their way up. */
static inline float sp_deep_grow(float y,float work){return 1+(.18f-.26f*sp_clamp(y*(1.f/SPARKLES_H),0,1))*work;}
static inline float sp_deep_size(const sp_deep_bubble*b,float now,float crowd){
 float r=sp_deep_radius(b->key,b->work,crowd)*sp_deep_grow(b->y,b->work)*(.30f+.70f*sp_smooth((now-b->out)*(1.f/1.8f)));
 return r+(sp_clamp(r*1.75f,40.f,58.f)-r)*b->swell;
}
/* 1 = it goes with the stream, 0 = it floats in the cloud. Bubbles do not sink: one whose session goes idle high up
 * leaves with the stream and is in the cloud again. */
static inline float sp_deep_line(uint32_t k){return sp_deep_depth(k)-SPARKLES_H*.12f;}   /* above this it goes, whatever its session does */
static inline float sp_deep_going(const sp_deep_bubble*b){return b->y<sp_deep_line(b->key)?1.f:b->work;}
/* The kinds of outline, each a piece of a bubble's life in the clip (sp_deep_flap), and which one a seed gives. */
enum {SP_DEEP_DROP,SP_DEEP_LUMP,SP_DEEP_LENS,SP_DEEP_DOME,SP_DEEP_CAP,SP_DEEP_HELMET,SP_DEEP_BEAN,SP_DEEP_KINDS};
_Static_assert(SP_DEEP_KINDS==SP_OWN_FORMS,"each form of the finger's own is an outline");
static inline int sp_deep_kind(uint32_t k){
 static const float upto[SP_DEEP_KINDS-1]={.11f,.24f,.38f,.53f,.69f,.85f};
 float r=sp_random(k+8);int kind=0;while(kind<SP_DEEP_KINDS-1&&r>=upto[kind])kind++;
 return kind;
}
/* An outline for a new session: of the kind the open ones have least, so no two are alike while there are kinds left. */
static inline uint32_t sp_deep_form(uint32_t key){
 uint32_t best=key,f=key;unsigned least=~0u,used[SP_DEEP_KINDS]={0};
 for(unsigned i=0;i<sp_deep_n;i++)if(sp_deep_b[i].key!=key)used[sp_deep_kind(sp_deep_b[i].form)]++;
 for(int t=0;t<40&&least;t++,f=sp_hash(f+0x9e3779b9u)){unsigned n=used[sp_deep_kind(f)];if(n<least){least=n;best=f;}}
 return best;
}
/* ---- a session's bubble at the finger ----
 * A press on a session's bubble, where the page last drew it, takes hold of that bubble; so does one just below it,
 * where the finger's own would rise into it. Any other press gets its own (sparkles_finger.h). Kept here: which
 * press has which session. A press goes by its number, the how manieth it is: after days awake the clock takes steps
 * that are longer than a frame, and times no longer tell one press from the next. */
#define SP_DEEP_ABOVE 82.f   /* px: how far below a bubble a press still takes it */
static struct {unsigned press;uint32_t key;} sp_deep_caught[SP_PRESSES];
static unsigned sp_deep_caught_n;
static unsigned sp_deep_looked;  /* this many presses have been dealt with */
static inline unsigned sp_deep_oldest(const sparkles_state*s){return s->press_n>SP_PRESSES?s->press_n-SP_PRESSES:0;}
static inline bool sp_deep_taken(unsigned press){
 for(unsigned i=0;i<sp_deep_caught_n&&i<SP_PRESSES;i++)if(sp_deep_caught[i].press==press)return true;
 return false;
}
/* The newest press that has this session, or NULL. */
static inline const sp_press*sp_deep_grip(const sparkles_state*s,uint32_t key){
 for(unsigned j=s->press_n;j>sp_deep_oldest(s);j--)
  for(unsigned i=0;i<sp_deep_caught_n&&i<SP_PRESSES;i++)if(sp_deep_caught[i].press==j-1&&sp_deep_caught[i].key==key)return &s->press[(j-1)%SP_PRESSES];
 return NULL;
}
static inline bool sp_deep_stale(float now){return sp_deep_time<0||now<sp_deep_time||now-sp_deep_time>2.f;}   /* page just opened */
static inline void sp_deep_catch(const sparkles_state*s,float now){
 if(sp_deep_stale(now)||s->press_n<sp_deep_looked){                    /* only a finger that is still down keeps its session */
  const unsigned last=s->press_n-1;uint32_t key=0;bool keep=false;
  if(s->press_n&&s->press_n==sp_deep_looked&&s->press[last%SP_PRESSES].up<0)
   for(unsigned i=0;i<sp_deep_caught_n&&i<SP_PRESSES;i++)if(sp_deep_caught[i].press==last){keep=true;key=sp_deep_caught[i].key;}
  sp_deep_caught_n=keep;sp_deep_caught[0].press=last;sp_deep_caught[0].key=key;sp_deep_looked=s->press_n;return;
 }
 for(unsigned j=sp_deep_oldest(s);j<s->press_n;j++){   /* oldest first */
  const sp_press*p=&s->press[j%SP_PRESSES];
  if(j<sp_deep_looked)continue;
  const sp_deep_bubble*hit=NULL;
  for(int way=0;way<2&&!hit;way++){float best=way?22.f:30.f;           /* px outside its rim: a fingertip is wide */
   for(unsigned i=0;i<sp_deep_n;i++){
    const sp_deep_bubble*b=&sp_deep_b[i];if(b->gone>=0||b->sr<=0)continue;
    float dx=b->sx-p->x,dy=b->sy-p->y+(way?SP_DEEP_ABOVE:0),d=sqrtf(dx*dx+dy*dy)-b->sr;
    if(d<best){best=d;hit=b;}
   }}
  if(hit){sp_deep_caught[sp_deep_caught_n%SP_PRESSES].press=j;sp_deep_caught[sp_deep_caught_n++%SP_PRESSES].key=hit->key;}
 }
 sp_deep_looked=s->press_n;
}
/* ---- shapes ----
 * A bubble of the clip is never one shape: it starts as a flat lens, arches into a cap and a wide helmet, and its base
 * goes hollow; the one behind it stays rounder and higher. Each kind here swings along its own piece of that life, so at any
 * moment it is a shape between two measured ones, and dwells at the measured ones as a real one flaps from shape to shape.
 * While its session works it is one that leads, whatever its kind; the round ones are idle, or in the wake of another. */
static inline float sp_deep_flap(uint32_t k,float t,float work,float near){
 static const struct {float idle,lead,to;} life[SP_DEEP_KINDS]={{.25f,2.6f,.6f},{1.5f,5.1f,.7f},{3.1f,3.6f,.6f},{4.4f,4.4f,.7f},{5.8f,5.8f,.8f},{7.2f,7.2f,.8f},{8.5f,8.4f,.6f}};
 const int kind=sp_deep_kind(k);const float turns=floorf(11+7*sp_random(k+10));               /* a round: once in 2.7 to 4.4 seconds */
 float at=life[kind].idle+(life[kind].lead-life[kind].idle)*work+life[kind].to*(1+.5f*work)*sinf(t*turns*SP_TURN+sp_random(k+9)*6.2831853f);
 at=sp_clamp(at+(1.f-at)*.5f*near,0,SP_CLIP-1.001f);                                       /* in the wake of another: rounder */
 const float i=floorf(at);return i+sp_smooth(at-i);
}
static inline bool sp_deep_flipped(uint32_t k){return sp_random(k+15)<.5f;}
static inline __attribute__((always_inline)) float sp_deep_inverse(float x){   /* 1/x within 0.18 %, without a division */
 union {float f;uint32_t u;} n={.f=x};
#ifdef __XTENSA__                                                              /* (left alone the compiler goes through the memory, here and back) */
 __asm__("rfr %0,%1":"=a"(n.u):"f"(x));n.u=0x7F000000u-n.u;__asm__("wfr %0,%1":"=f"(n.f):"a"(n.u));
#else
 n.u=0x7F000000u-n.u;                                                          /* (3 - x)/2 between two powers of 2: 1 to 1.125 times too large */
#endif
 return n.f*(1.8856f-.88734f*x*n.f);
}
/* Which way a point lies from the middle, y down: the diamond angle (sparkles_clip.h), 0..SP_CLIP_WAYS. */
static inline __attribute__((always_inline)) float sp_deep_way(float x,float y){
 const float a=fabsf(x),q=a*sp_deep_inverse(a+fabsf(y)+1e-6f);
 return (SP_CLIP_WAYS/4)*(y<0?(x<0?4-q:q):(x<0?2+q:2-q));
}
/* From the middle to the edge that way, in radii, for an outline that is not tilted. */
static inline float sp_deep_edge(float at,bool flip,float x,float y){
 const float w=sp_deep_way(flip?-x:x,y);const int i=(int)w,a=(int)at,l=i%SP_CLIP_WAYS,r=(i+1)%SP_CLIP_WAYS;const float f=w-(float)i,u=at-(float)a;
 const uint8_t*p=sp_clip_edge[a],*q=sp_clip_edge[a+1];const float e=p[l]+(float)(p[r]-p[l])*f,g=q[l]+(float)(q[r]-q[l])*f;
 return (e+(g-e)*u)*(1.f/150.f);
}
/* The shape now of a bubble of `size` px radius; work, near: see sp_deep_flap; soft: out of focus; shake 0..1 (a finger
 * close by, a meeting, a start) lets it swing wider, beat: where in its tremble it is; lean: the angle it travels at. Small
 * bubbles stay nearly round, as they do in water. Each also keeps a width and a tilt of its own. */
static inline sp_deep_shape sp_deep_shape_of(uint32_t k,float t,float size,float work,float near,float soft,float shake,float beat,float lean){
 sp_deep_shape h={.id=k,.kind=sp_deep_kind(k),.flip=sp_deep_flipped(k),.soft=sp_clamp(soft,0,1)};const float big=sp_smooth((size-3.f)*(1.f/8.f)),ph=sp_random(k+9)*6.2831853f;
 shake=sp_clamp(shake,0,1);h.at=sp_deep_flap(k,t,work,near)*big;
 const float turns=floorf(15+8*sp_random(k+11));
 h.wide=1+(.13f*(sp_random(k+16)-.5f)+(.030f+.05f*shake)*sinf(t*turns*SP_TURN+ph*2.1f)+.11f*shake*sinf(beat))*(.4f+.6f*big);
 const float tilt=lean*.12f+(.30f*(sp_random(k+14)-.5f)+(.06f+.16f*shake)*sinf(t*5*SP_TURN+ph*1.3f))*(.4f+.6f*big);
 h.c=cosf(tilt);h.s=sinf(tilt);h.left=h.top=9;h.right=h.bottom=-9;
 static const float turn[16][2]={{0,-1},{.383f,-.924f},{.707f,-.707f},{.924f,-.383f},{1,0},{.924f,.383f},{.707f,.707f},{.383f,.924f},{0,1},{-.383f,.924f},{-.707f,.707f},{-.924f,.383f},{-1,0},{-.924f,-.383f},{-.707f,-.707f},{-.383f,-.924f}};
 const float thin=1/h.wide;
 for(int i=0;i<48;i++){                                                                        /* walk round it */
  const int j=i/3,n=(j+1)&15;const float u=(float)(i%3)*(1.f/3),x=turn[j][0]+(turn[n][0]-turn[j][0])*u,y=turn[j][1]+(turn[n][1]-turn[j][1])*u,e=sp_deep_edge(h.at,h.flip,x,y)*(u>0?1.021f:1.f);
  const float U=x*e*h.wide,V=y*e*thin,a=U*h.c-V*h.s,b=U*h.s+V*h.c;
  h.left=fminf(h.left,a);h.right=fmaxf(h.right,a);h.top=fminf(h.top,b);h.bottom=fmaxf(h.bottom,b);
 }
 h.left-=.04f;h.right+=.04f;h.top-=.04f;h.bottom+=.04f;                                        /* between two of the steps */
 return h;
}
/* The outline is new in every picture. The light in it changes slowly and is a lot of work: again only when it is another
 * bubble's, or has changed enough to be seen. */
#define SP_DEEP_LINE (-64)                /* as dark as the line along the edge of one in bright water gets: half the water's light */
static inline void sp_deep_skin_of(const sp_deep_shape*h,sp_deep_skin*t){
 static const int16_t line[SP_CLIP_RINGS]={[9]=26,[10]=77,[11]=141,[12]=218,[13]=256,[14]=256,[15]=192,[16]=77};   /* how much of it each ring has, of 256 */
 const int a=(int)h->at;const float u=h->at-(float)a;
 const uint8_t*p=sp_clip_edge[a],*q=sp_clip_edge[a+1];
 for(int i=0;i<SP_DEEP_COLS;i++){int c=i<SP_CLIP_WAYS?i:i-SP_CLIP_WAYS;if(h->flip&&c)c=SP_CLIP_WAYS-c;const float e=(p[c]+(float)(q[c]-p[c])*u)*(1.f/150.f);t->edge[i]=e;t->inv[i]=sp_deep_inverse(e);}
 const float off=h->at-t->was;const int back=(int)(sp_clamp(h->back,0,1)*16+.5f);if(t->id==h->id&&t->flip==h->flip&&t->back==back&&off<.1f&&off>-.1f)return;
 t->id=h->id;t->flip=h->flip;t->back=(int8_t)back;t->was=h->at;const int w=(int)(u*256);
 for(int j=0;j<SP_CLIP_RINGS;j++){
  const int8_t*l=sp_clip_light[a][j],*r=sp_clip_light[a+1][j];uint8_t*o=t->light[j];
  o[0]=(uint8_t)(128+l[0]+(((r[0]-l[0])*w)>>8));
  if(h->flip)for(int i=1;i<SP_CLIP_WAYS;i++){const int c=SP_CLIP_WAYS-i,v=l[c];o[i]=(uint8_t)(128+v+(((r[c]-v)*w)>>8));}
  else for(int i=1;i<SP_CLIP_WAYS;i++){const int v=l[i];o[i]=(uint8_t)(128+v+(((r[i]-v)*w)>>8));}
  const int k=line[j]*back;if(k)for(int i=0;i<SP_CLIP_WAYS;i++){const int v=o[i]-128;if(v>SP_DEEP_LINE)o[i]=(uint8_t)(128+v+((SP_DEEP_LINE-v)*k)/4096);}
  o[SP_CLIP_WAYS]=o[0];o[SP_CLIP_WAYS+1]=o[1];
 }
}
/* ---- how they move and meet ----
 * One that travels right behind another is in its wake: it is drawn in, faster and to the middle. When their outlines
 * touch, the two press into each other, about a quarter of the way as in the clip, so each session keeps its own lobe; they
 * travel as one for a while, then come off again and keep apart for a few seconds. In the cloud idle ones do the same.
 * With few in the stream the wake reaches far, so they find each other; with many they keep the stream evenly filled. */
typedef struct {float x,y,r;} sp_deep_block;   /* a large one of the finger's own: the sessions' make room for it */
#define SP_DEEP_BLOCKS 4
#define SP_DEEP_HURRY 320.f      /* px/s: no push moves one faster, if a finger is in the water */
#define SP_DEEP_GENTLE 85.f      /* and among themselves, unless one hides the other */
#define SP_DEEP_FIRM 130.f       /* then no faster than this */
#define SP_DEEP_IN .27f          /* of the distance at which two touch: so far they press into each other in the stream */
#define SP_DEEP_IN_IDLE .22f     /* and in the cloud */
#define SP_DEEP_STAY 6.f         /* seconds they stay joined, and up to 5 more */
#define SP_DEEP_REST 3.5f        /* seconds until one that came off joins another, and up to 3 more */
#define SP_DEEP_KIN 3            /* no more in one than so many, in the cloud one less */
#define SP_DEEP_WAKE 90.f        /* px behind another it is felt, */
#define SP_DEEP_WAKE_FEW 130.f   /* and so much farther when only two are in the stream, less so up to five */
static float sp_deep_wake=SP_DEEP_WAKE;
static inline int sp_deep_find(uint32_t key){for(unsigned i=0;i<sp_deep_n;i++)if(sp_deep_b[i].key==key)return (int)i;return -1;}
/* The first of those it is joined with, and how many they are. */
static inline unsigned sp_deep_root(unsigned i){
 for(int t=0;t<SP_DEEP_KIN&&sp_deep_b[i].lead;t++){const int j=sp_deep_find(sp_deep_b[i].lead);if(j<0)break;i=(unsigned)j;}
 return i;
}
/* That one for each, and there how many: kept up to date in sp_deep_swim. */
static uint8_t sp_deep_top[SP_DEEP_MAX],sp_deep_many[SP_DEEP_MAX];
static inline void sp_deep_families(void){memset(sp_deep_many,0,sizeof sp_deep_many);for(unsigned i=0;i<sp_deep_n;i++)sp_deep_many[sp_deep_top[i]=(uint8_t)sp_deep_root(i)]++;}
static inline void sp_deep_part(sp_deep_bubble*f,sp_deep_bubble*g,float now){
 const float r=now+SP_DEEP_REST*(1+.85f*sp_random(f->key^(uint32_t)(int32_t)now));
 f->lead=0;f->join=0;f->rest=fmaxf(f->rest,r);f->hit=fmaxf(f->hit,.7f);
 if(g){g->rest=fmaxf(g->rest,r);g->hit=fmaxf(g->hit,.5f);}
}
/* They touch: one hangs on to the other, in the stream the lower one, else the smaller. false: neither is free to. */
static inline bool sp_deep_tie(unsigned i,unsigned j,const float*r,const uint8_t*held,float now){
 sp_deep_bubble*a=&sp_deep_b[i],*b=&sp_deep_b[j];
 bool first=held[j]||(!held[i]&&(a->work*b->work>.25f?a->y>b->y:r[i]<r[j]));
 if((first?a:b)->lead)first=!first;
 sp_deep_bubble*f=first?a:b,*g=first?b:a;if(f->lead)return false;
 f->lead=g->key;f->join=0;f->until=now+SP_DEEP_STAY+5*sp_random(f->key^sp_hash((uint32_t)(int32_t)now));
 f->hit=fmaxf(f->hit,.8f);g->hit=fmaxf(g->hit,.5f);sp_deep_families();
 return true;
}
/* Two of them for dt seconds. r: their radii; held: in the hand, it gives no way; near: how close each is behind another;
 * firm: how fast one that hides another is pushed off it, px/s. */
static inline void sp_deep_meet(unsigned i,unsigned j,const float*r,const uint8_t*held,float*near,float firm,float now,float dt){
 sp_deep_bubble*a=&sp_deep_b[i],*b=&sp_deep_b[j];float dx=b->x-a->x,dy=b->y-a->y;const float sum=r[i]+r[j],both=a->work*b->work,far=sum*1.6f+6+sp_deep_wake*both;
 const bool tied=a->lead==b->key||b->lead==a->key;if((!tied&&(dx>far||dx<-far||dy>far||dy<-far))||a->gone>=0||b->gone>=0)return;
 float l=sqrtf(dx*dx+dy*dy);if(l<1){dx=a->key<b->key?-1:1;dy=0;l=1;}
 const float touch=sp_deep_edge(a->at,a->flip,dx,dy)*r[i]+sp_deep_edge(b->at,b->flip,-dx,-dy)*r[j];const bool hand=held[i]||held[j],pass=fabsf(a->work-b->work)>.5f;   /* pass: one that goes through the cloud, and one that is in it */
 float want,pace;
 if(tied){
  sp_deep_bubble*f=a->lead==b->key?a:b,*g=f==a?b:a;const bool over=now>=f->until||(pass&&!hand);
  f->join=sp_clamp(f->join+(over?-dt*(1/1.4f):dt*(1/.9f)),0,1);near[f-sp_deep_b]=1;
  if((over&&f->join<=0)||l>touch*1.5f+18){sp_deep_part(f,g,now);sp_deep_families();return;}                       /* (pulled off by a finger, or its leader is out of the picture) */
  want=touch*(1-(SP_DEEP_IN_IDLE+(SP_DEEP_IN-SP_DEEP_IN_IDLE)*both)*sp_smooth(f->join));pace=l<want*.85f?16:6;                         /* squeezed by others: each stays to be seen */
 }else{
  const unsigned p=sp_deep_top[i],q=sp_deep_top[j];const bool one=p==q;                           /* in one already, through a third */
  const bool may=!one&&now>=a->rest&&now>=b->rest&&(hand||!pass)&&sp_deep_many[p]+sp_deep_many[q]<=(both>.25f?SP_DEEP_KIN:SP_DEEP_KIN-1);
  if(may&&l-touch<2.5f&&sp_deep_tie(i,j,r,held,now))return;
  if(may&&both>.1f&&!hand){                                                                      /* the lower one in the wake of the upper */
   const unsigned low=dy>0?j:i;sp_deep_bubble*f=&sp_deep_b[low],*g=low==j?a:b;
   const float pull=both*sp_clamp(1.15f-(l-touch)/sp_deep_wake,0,1)*sp_clamp(1.9f-fabsf(dx)/(.9f*sum),0,1);
   near[low]=fmaxf(near[low],pull);f->x+=(g->x-f->x)*fminf(pull*.8f*dt,1);
  }
  if(may&&!hand&&a->work+b->work<.5f){                                                           /* idle ones near each other drift together */
   const float pull=sp_clamp(1.1f-(l-touch)*(1/SP_DEEP_WAKE),0,1)*13*dt/l;a->x+=dx*pull;a->y+=dy*pull;b->x-=dx*pull;b->y-=dy*pull;
  }
  want=one||pass?touch*.88f:touch+(may?0:7);if(l>=want)return;                                  /* (these may brush each other) */
  const float deep=1-l/want;pace=(hand?9:4)+40*deep*deep;                                       /* soft at the skin, firm where one would hide the other */
 }
 const float most=(hand?SP_DEEP_HURRY:SP_DEEP_GENTLE+(firm-SP_DEEP_GENTLE)*sp_smooth(1.6f-3.f*l/want))*dt,move=sp_clamp((want-l)*(1-expf(-dt*pace)),-most,most)/l;
 const float part=held[i]?0:held[j]?1:r[j]*r[j]/(r[i]*r[i]+r[j]*r[j]);                          /* the smaller one goes farther */
 a->x-=dx*move*part;a->y-=dy*move*part;b->x+=dx*move*(1-part);b->y+=dy*move*(1-part);
}
/* How fast each in the stream goes. Many keep it evenly filled: slower close behind the next one (that it is not joined
 * with), faster close ahead of one. Two or three seek each other instead, but not while one of them rests from the last time. */
static inline void sp_deep_spread(float*pace,float now){
 const float loop=SPARKLES_H*.95f;unsigned n=0;for(unsigned i=0;i<sp_deep_n;i++){pace[i]=1;n+=sp_deep_b[i].gone<0&&sp_deep_b[i].work>.5f;}
 sp_deep_wake=SP_DEEP_WAKE+SP_DEEP_WAKE_FEW*sp_clamp((5.f-(float)n)*(1.f/3),0,1);
 if(n<2||n>24)return;
 sp_deep_families();
 for(unsigned i=0;i<sp_deep_n;i++){
  const sp_deep_bubble*b=&sp_deep_b[i];if(b->gone>=0||b->work<=.5f)continue;
  const unsigned root=sp_deep_top[i];float above=loop,below=loop;bool rest=now<b->rest;
  for(unsigned j=0;j<sp_deep_n;j++){const sp_deep_bubble*o=&sp_deep_b[j];if(j==i||o->gone>=0||o->work<=.5f||sp_deep_top[j]==root)continue;
   float d=b->y-o->y;if(d<0)d+=loop;
   rest|=now<o->rest;
   if(d<above)above=d;
   if(loop-d<below)below=loop-d;}
  pace[i]=1+(n<4&&!rest?-.4f:.35f)*sp_clamp((above-below)*(float)n*(.5f/loop),-1,1);
 }
}
/* All of them for dt seconds, up to `now`. s: whose presses hold bubbles (NULL: none, the Home tile); own: the finger's own. */
static inline void sp_deep_swim(float now,float dt,float crowd,float wide,const sparkles_state*s,const sp_deep_block*own,int owns){
 static float r[SP_DEEP_MAX],y0[SP_DEEP_MAX],near[SP_DEEP_MAX],pace[SP_DEEP_MAX];static uint8_t held[SP_DEEP_MAX];
 unsigned keep=0;bool finger=owns>0;sp_deep_spread(pace,now);
 for(unsigned i=0;i<sp_deep_n;i++){
  sp_deep_bubble b=sp_deep_b[i];
  if(b.gone>=0){b.gone+=dt;if(b.gone>=SP_DEEP_POP)continue;}
  /* A tap grows it as much as a hold; a session that starts to work grows less. */
  const sp_press*p=s&&b.gone<0?sp_deep_grip(s,b.key):NULL;const bool down=p&&p->up<0;
  float big=p&&(down||now-p->born<1.1f)?1.f:(now-b.kick<.8f?.4f:0.f);
  b.swell+=big>b.swell?fminf((big-b.swell)*4.f,.9f)*dt:(big-b.swell)*(1-expf(-dt*1.7f));   /* as slowly as one of the finger's own */
  if(big==0&&b.swell<.004f)b.swell=0;
  b.sway+=(.55f+.5f*b.work)*dt;if(b.sway>6.2831853f)b.sway-=6.2831853f;
  if(!s)b.sr=0;
  float size=sp_deep_size(&b,now,crowd),was=b.y;
  b.hit*=expf(-1.3f*dt);b.shake+=(b.hit-b.shake)*(1-expf(-dt*6));b.beat+=dt*(240.f/(size+10));if(b.beat>6.2831853f)b.beat-=6.2831853f;
  if(down){   /* with the finger: it grows where it is and slowly comes to stand above the fingertip */
   float age=now-p->born,edge=size*1.5f+2,x=p->x,y=p->y-(size*.75f+34.f)*sp_smooth(age);
   sp_own_aside(&x,&y,size*.95f+4);x=sp_clamp(x,edge,SPARKLES_W-edge);y=fminf(y,SPARKLES_H-size*.8f);
   float f=1-expf(-dt*11.f*sp_smooth(age*1.4f));b.x+=(x-b.x)*f;b.y+=(y-b.y)*f;
  }else{
   float home=sp_deep_depth(b.key),go=sp_deep_going(&b);
   /* slow in the cloud, more than twice as fast at the top, as in the clip; a swollen one is quicker, and one in a wake */
   float rise=(10.f+21.f*(1-sp_clamp(b.y*(1.f/SPARKLES_H),0,1)))*(.85f+.30f*sp_random(b.key+6))*go*(1+1.2f*b.swell+(b.lead?0:.8f*b.near))*pace[i];   /* px/s */
   float hover=sp_clamp((home-b.y)*.7f,-26.f,6.f)*(1-go);      /* back to its place in the cloud */
   const float out=size*SP_DEEP_OUT;
   if(was<-out&&go>.5f){               /* it was out of sight in the last picture: from the cloud again */
    if(b.work>.5f){b.y=sp_deep_mouth(b.key);b.x=sp_deep_way_at(b.key,b.y,wide);}else{b.y=home;b.x=sp_deep_home(b.key,crowd);}
    b.out=now;b.sr=0;b.lead=0;b.join=b.near=0;b.rest=now+2;was=b.y;size=sp_deep_size(&b,now,crowd);
   }
   else{
    b.y+=(hover-rise)*dt;
    if(go>.5f&&b.y<-size*.4f)b.y-=SP_DEEP_LEAVE*size*dt;   /* more than half over the top: the sooner it is back in the cloud */
    float aim=sp_deep_home(b.key,crowd)+30*crowd*sinf(now*(1+floorf(2*sp_random(b.key+13)))*SP_TURN+sp_random(b.key+7)*6.2831853f);aim+=   /* they wander in the cloud */
     (sp_deep_way_at(b.key,b.y,wide)-aim)*go;
    b.x+=(sp_deep_path(b.y)-sp_deep_path(was))*go+(aim-b.x)*sp_clamp(dt*.6f,0,1)*(1-.85f*b.join);    /* one that hangs on another leaves its lane */
    was-=.3f*rise*dt;
   }
  }
  b.at=sp_deep_flap(b.form,now,b.work,b.near);b.flip=sp_deep_flipped(b.form);
  held[keep]=down;finger|=down;near[keep]=0;r[keep]=size;y0[keep]=was;sp_deep_b[keep++]=b;
 }
 sp_deep_n=keep;
 for(unsigned i=0;i<sp_deep_n;i++)if(sp_deep_b[i].lead){const int j=sp_deep_find(sp_deep_b[i].lead);if(j<0||sp_deep_b[j].gone>=0||-sp_deep_b[j].y>r[j]*.4f)sp_deep_part(&sp_deep_b[i],NULL,now);}
 sp_deep_families();for(unsigned i=0;i<sp_deep_n;i++)for(unsigned j=i+1;j<sp_deep_n;j++)sp_deep_meet(i,j,r,held,near,finger?SP_DEEP_HURRY:SP_DEEP_FIRM,now,dt);
 for(unsigned i=0;i<sp_deep_n;i++){
  sp_deep_bubble*b=&sp_deep_b[i];b->near+=(near[i]-b->near)*(1-expf(-dt*1.6f));
  if(held[i])continue;
  for(int k=0;k<owns;k++){                                                                       /* room for a large one at the finger */
   float dx=b->x-own[k].x,dy=b->y-own[k].y,l=sqrtf(dx*dx+dy*dy);if(l<1){dx=b->key&1?1:-1;dy=0;l=1;}
   const float want=sp_deep_edge(b->at,b->flip,-dx,-dy)*r[i]+own[k].r,move=fminf((want-l)*(1-expf(-dt*6)),SP_DEEP_HURRY*dt)/l;
   if(l<want){b->x+=dx*move;b->y+=dy*move;}
  }
  const float go=y0[i]<sp_deep_line(b->key)?1.f:b->work;                                         /* (as it was before any push) */
  if(go>.5f)b->y=fminf(b->y,y0[i]);                                                              /* never down, whoever pulls */
  else{                                                                                          /* one that floats in the cloud stays there: higher up it would leave with the stream. What pushes it there pushes it aside */
   const float y=sp_clamp(b->y,sp_deep_line(b->key)+2,SPARKLES_H-r[i]*.8f);b->x+=b->x<sp_deep_path(y)?-fabsf(y-b->y):fabsf(y-b->y);b->y=y;
  }
  b->x=sp_clamp(b->x,22.f,SPARKLES_W-r[i]*.9f);                                                  /* the stream leaves over the top only: at the right at most a fifth of one is cut off */
 }
}
/* Match the bubbles to the open sessions, then move them by the time that passed. */
static inline void sp_deep_move(const uint64_t*ids,const uint8_t*idle,unsigned count,float now,float crowd,const sparkles_state*s,const sp_deep_block*own,int owns){
 sp_deep_bubbles_init();
 count=ids?(count>SP_DEEP_MAX?SP_DEEP_MAX:count):0;
 const bool fresh=sp_deep_stale(now);                                   /* already in place */
 const float dt=fresh?0:sp_clamp(now-sp_deep_time,0,.25f),wide=1+1.4f*(1-crowd);sp_deep_time=now;
 if(fresh)sp_deep_n=0;
 for(unsigned i=0;i<sp_deep_n;i++)if(sp_deep_b[i].gone<0)sp_deep_b[i].gone=0;   /* closed unless listed below */
 for(unsigned i=0;i<count;i++){
  uint32_t key=sp_deep_key(ids[i]);float want=idle&&idle[i]?0.f:1.f;
  const int at=sp_deep_find(key);sp_deep_bubble*b=at<0?NULL:&sp_deep_b[at];
  if(!b){
   uint32_t form=sp_deep_form(key);
   if(sp_deep_n==SP_DEEP_MAX){   /* full: a popping bubble gives up its place */
    for(unsigned j=0;j<sp_deep_n&&!b;j++)if(sp_deep_b[j].gone>0)b=&sp_deep_b[j];
    if(!b)continue;
   }else b=&sp_deep_b[sp_deep_n++];
   float y=want<=0?sp_deep_depth(key):(fresh?SPARKLES_H*(.20f+.64f*sp_random(key+5)):sp_deep_mouth(key)),since=fresh?now-20:now;
   float x=want<=0?sp_deep_home(key,crowd):sp_deep_way_at(key,y,wide);
   *b=(sp_deep_bubble){.key=key,.x=x,.y=y,.work=want,.gone=-1,.out=since,.form=form,.want=want,.kick=now-20,.rest=fresh?now-20:now+2};
  }
  if(want>b->want&&b->y>SPARKLES_H*.3f)b->kick=now;       /* not one that is about to leave the picture */
  b->want=want;b->gone=-1;b->work+=(want-b->work)*(1-expf(-dt*1.8f));
 }
 if(fresh){for(int k=80;k-->0;)sp_deep_swim(now-(float)k*.1f,.1f,crowd,wide,NULL,NULL,0);}   /* as if it had been open for a while: some have met */
 else{const int n=1+(int)(dt*(1/.07f));for(int k=1;k<=n;k++)sp_deep_swim(now-dt*(float)(n-k)/(float)n,dt/(float)n,crowd,wide,s,own,owns);}
}
/* The clock was set back by this much (sp_follow). */
static inline void sp_deep_back(float by){
 if(sp_deep_time>=0)sp_deep_time-=by;
 for(unsigned i=0;i<sp_deep_n;i++){sp_deep_bubble*b=&sp_deep_b[i];b->out-=by;b->kick-=by;b->until-=by;b->rest-=by;}
}
/* Without a finger: the Home tile. */
static inline void sp_deep_step(const uint64_t*ids,const uint8_t*idle,unsigned count,float now,float crowd){sp_deep_move(ids,idle,count,now,crowd,NULL,NULL,0);}
/* ---- drawing ----
 * All bubbles of a picture are one surface. Each has a depth at a pixel: how far inside its outline that is, in px (below 0:
 * outside), 1/2 L (1 - (distance / L)^2) with L from its middle to its edge that way. Where only one is near, its light is
 * looked up by that depth, a little past the edge too, where it throws light into the water (SP_DEEP_PAST). Where two are,
 * their depths join smoothly (within `neck` px), so their skins reach for each other and a neck forms, and the light of both
 * is looked up by the joint depth. Where they are equally deep the film between them shows as a dark line, half as bright as
 * what is beside it, as in the clip: two that are joined can still be told apart. One that comes or goes is laid over the
 * others as they are without it, so nothing jumps when it is gone. */
#define SP_DEEP_PAST ((SP_CLIP_RINGS-1.f)/SP_CLIP_RIM)   /* (distance / edge)^2 where its light ends */
#define SP_DEEP_HALO 1.065f                /* and the distance: the root of it */
#define SP_DEEP_REACH .85f                /* necks: that far outside its outline a bubble still changes another */
#define SP_DEEP_MANY 8                    /* no more at one pixel */
#define SP_DEEP_FILM (-120.f)             /* the light of the line between two: of the water's, 255 less is none */
#define SP_DEEP_THIN .62f                 /* and how wide it is, of the smaller neck: 5 px between two large ones */
#define SP_DEEP_FAINT .74f                /* below this (an idle one's own) it is one that comes or goes */
/* Note a bubble down for the frame: centre and radius in px. */
static inline void sp_deep_put(float cx,float cy,float R,float alpha,const sp_deep_shape*h){
 if(sp_deep_sprite_n>=SP_DEEP_SPRITES||!(alpha>.004f)||!(R>=1.f)||!(cx+R*h->right>=0)||!(cy+R*h->bottom>=0)||!(cx+R*h->left<SPARKLES_W)||!(cy+R*h->top<SPARKLES_H))return;
 const int i=sp_deep_sprite_n++;
 sp_deep_skin_of(h,sp_deep_skin_at(i));
 const float q=R*SP_DEEP_HALO;const int x0=(int)(cx+q*h->left),x1=(int)(cx+q*h->right)+1,y0=(int)(cy+q*h->top),y1=(int)(cy+q*h->bottom)+1;
 const float neck=sp_clamp(.42f*R,1.5f,12.f),far=fmaxf(fmaxf(h->right,-h->left),fmaxf(h->bottom,-h->top))*1.15f+13/R;
 sp_deep_sprite*s=&sp_deep_sprites[i];
 *s=(sp_deep_sprite){.far=far*far,.h=*h,.skin=sp_deep_skin_at(i),.cx=cx,.cy=cy,.R=R,.inv=1.f/R,.amp=sp_clamp(alpha,SP_DEEP_FAINT,1),.fade=sp_clamp(alpha*(1/SP_DEEP_FAINT),0,1),.neck=neck,
  .x0=(int16_t)(x0<0?0:x0),.x1=(int16_t)(x1>SPARKLES_W-1?SPARKLES_W-1:x1),.y0=(int16_t)(y0<0?0:y0),.y1=(int16_t)(y1>SPARKLES_H-1?SPARKLES_H-1:y1),.next=-1};
}
/* Where each of its rows is looked at: round the outline, and g px farther out. */
static inline void sp_deep_span(const sp_deep_sprite*s,int g){
 static float ray[SP_CLIP_WAYS][2];                                                           /* the ways as unit vectors */
 if(ray[0][1]==0)for(int i=0;i<SP_CLIP_WAYS;i++){const int k=i*4/SP_CLIP_WAYS;const float f=(float)i*(4.f/SP_CLIP_WAYS)-(float)k,x=k==0?f:k==1?1-f:k==2?-f:f-1,y=k==0?f-1:k==1?f:k==2?1-f:-f,l=1/sqrtf(x*x+y*y);ray[i][0]=x*l;ray[i][1]=y*l;}
 sp_deep_skin*t=s->skin;const int rows=s->b1-s->b0+1,step=s->R<18?2:1;assert(rows>0&&rows<=SP_DEEP_TALL);
 for(int y=0;y<rows;y++){t->from[y]=SPARKLES_W;t->to[y]=-1;}
 const float more=((float)g+1.5f)*s->inv,a=s->R*s->h.wide,b=s->R/s->h.wide,xx=a*s->h.c,xy=-b*s->h.s,yx=a*s->h.s,yy=b*s->h.c,top=(float)s->b0;
 float x0=0,y0=0;
 for(int i=-step;i<SP_CLIP_WAYS;i+=step){                                                       /* (from the last one on, so it closes) */
  const int k=i<0?SP_CLIP_WAYS-step:i;const float e=t->edge[k]*SP_DEEP_HALO+more,U=ray[k][0]*e,V=ray[k][1]*e,x=s->cx+xx*U+xy*V,y=s->cy+yx*U+yy*V-top;
  if(i>=0){
   const bool down=y>y0,right=x>x0;int p=(int)(down?y0:y),q=(int)(down?y:y0);const int l=(int)(right?x0:x),r=(int)(right?x:x0)+1;
   if(p<0)p=0;
   if(q>rows-1)q=rows-1;
   for(;p<=q;p++){if(l<t->from[p])t->from[p]=(int16_t)l;if(r>t->to[p])t->to[p]=(int16_t)r;}
  }
  x0=x;y0=y;
 }
 for(int y=0;y<rows;y++){if(t->from[y]<s->a0)t->from[y]=s->a0;if(t->to[y]>s->a1)t->to[y]=s->a1;}
}
/* Who is near another: it is looked at as far out as their necks can reach. */
static inline void sp_deep_gather(void){
 static uint8_t reach[SP_DEEP_SPRITES];memset(reach,0,(size_t)sp_deep_sprite_n);
 for(int i=0;i<sp_deep_sprite_n;i++){sp_deep_sprite*s=&sp_deep_sprites[i];s->a0=s->x0;s->a1=s->x1;s->b0=s->y0;s->b1=s->y1;}
 for(int i=0;i<sp_deep_sprite_n;i++)for(int j=i+1;j<sp_deep_sprite_n;j++){
  sp_deep_sprite*s=&sp_deep_sprites[i],*t=&sp_deep_sprites[j];const int g=(int)(SP_DEEP_REACH*fminf(s->neck,t->neck))+1;
  if(s->x0-g>t->x1+g||t->x0-g>s->x1+g||s->y0-g>t->y1+g||t->y0-g>s->y1+g)continue;
  for(int k=0;k<2;k++){sp_deep_sprite*o=k?t:s;const int x0=o->x0-g,x1=o->x1+g,y0=o->y0-g,y1=o->y1+g;
   if(x0<o->a0)o->a0=(int16_t)(x0<0?0:x0);
   if(x1>o->a1)o->a1=(int16_t)(x1>SPARKLES_W-1?SPARKLES_W-1:x1);
   if(y0<o->b0)o->b0=(int16_t)(y0<0?0:y0);
   if(y1>o->b1)o->b1=(int16_t)(y1>SPARKLES_H-1?SPARKLES_H-1:y1);
   if(g>reach[k?j:i])reach[k?j:i]=(uint8_t)g;}
 }
 for(int i=0;i<sp_deep_sprite_n;i++)sp_deep_span(&sp_deep_sprites[i],reach[i]);
}
/* The light a bubble has at (distance / edge)^2 = e2, f of the way from column i to the next: -127..127. */
static inline __attribute__((always_inline)) float sp_deep_tone(const sp_deep_skin*t,float e2,int i,float f){
 float g=e2*SP_CLIP_RIM;const int j=(int)g;g-=(float)j;
 const uint8_t*p=&t->light[j][i];const int l=p[0],m=p[SP_DEEP_COLS];const float a=(float)l+(float)(p[1]-l)*f,b=(float)m+(float)(p[SP_DEEP_COLS+1]-m)*f;
 return a+(b-a)*g-128.f;
}
/* Columns a..b where only this bubble is. */
static inline void sp_deep_one(const sp_deep_run*r,int a,int b,int16_t*lit){
 const sp_deep_skin*t=r->skin;const float dU=r->dU,dV=r->dV,amp=r->amp*r->fade,jump=r->jump;float U=r->U+dU*(float)a,V=r->V+dV*(float)a;
 for(int x=a;x<=b;){
  const float w=sp_deep_way(U,V);const int i=(int)w;const float f=w-(float)i,inv=t->inv[i]+(t->inv[i+1]-t->inv[i])*f,e2=(U*U+V*V)*inv*inv;
  if(e2<SP_DEEP_PAST-.001f){lit[x++]=(int16_t)(sp_deep_tone(t,e2,i,f)*amp);U+=dU;V+=dV;}
  else{const int go=1+(int)((e2-SP_DEEP_PAST)*jump);x+=go;U+=dU*(float)go;V+=dV*(float)go;}           /* beside it: closer, and not past its edge */
 }
}
/* One of several at a pixel: how deep it is there, the way it lies, and the way back from depth to (distance / edge)^2. */
typedef struct {const sp_deep_run*r;float d,f,inv;int i;} sp_deep_hit;
/* The joint light of those that are at least so much there (fade). */
static inline __attribute__((always_inline)) float sp_deep_joint(const sp_deep_hit*hit,int hits,float least){
 float w[SP_DEEP_MANY],D=-99,neck=0,film=0,v=0;
 for(int p=0;p<hits;p++){
  const float d=hit[p].d,own=hit[p].r->s->neck;w[p]=0;if(hit[p].r->fade<least)continue;
  if(neck<=0){w[p]=1;D=d;neck=own;continue;}
  const float k=neck<own?neck:own,gap=d>D?d-D:D-d,line=1-gap*sp_deep_inverse(SP_DEEP_THIN*k);float part=.5f+.5f*(d-D)*sp_deep_inverse(k);if(part<0)part=0;else if(part>1)part=1;
  film*=1-part;if(line>film)film=line;
  D+=(d-D)*part+k*part*(1-part);for(int o=0;o<p;o++)w[o]*=1-part;
  w[p]=part;if(neck<own)neck=own;
 }
 for(int p=0;p<hits;p++)if(w[p]>.01f){const float e2=1-D*hit[p].inv;if(e2<SP_DEEP_PAST-.001f)v+=w[p]*hit[p].r->amp*sp_deep_tone(hit[p].r->skin,e2>0?e2:0,hit[p].i,hit[p].f);}
 if(film>0&&D>0&&v>SP_DEEP_FILM)v+=(SP_DEEP_FILM-v)*film*(D<3?D*(1.f/3):1);                      /* (at the outline is its own dark edge) */
 return v;
}
/* With some that come or go: the light without them, and over it that of each one more, as much as it is there. */
static __attribute__((noinline)) float sp_deep_faint(const sp_deep_hit*hit,int hits){
 float v=sp_deep_joint(hit,hits,1);
 for(float above=1;;){float next=-1;for(int p=0;p<hits;p++){const float u=hit[p].r->fade;if(u<above&&u>next)next=u;}
  if(next<0)return v;
  v+=next*(sp_deep_joint(hit,hits,next)-v);above=next;}
}
/* Columns a..b where these two are, both there for good: nearly all of what is joined, so it has a loop of its own. What it
 * gives is what sp_deep_join would. */
static inline void sp_deep_pair(const sp_deep_run*p,const sp_deep_run*q,int a,int b,int16_t*lit){
 const sp_deep_skin*tp=p->skin,*tq=q->skin;const float k=p->s->neck<q->s->neck?p->s->neck:q->s->neck,part1=sp_deep_inverse(k),thin=sp_deep_inverse(SP_DEEP_THIN*k),hp=.5f*p->s->R,hq=.5f*q->s->R;
 float U=p->U+p->dU*(float)a,V=p->V+p->dV*(float)a,X=q->U+q->dU*(float)a,Y=q->V+q->dV*(float)a;
 for(int x=a;x<=b;x++,U+=p->dU,V+=p->dV,X+=q->dU,Y+=q->dV){
  float f=sp_deep_way(U,V),g=sp_deep_way(X,Y);const int i=(int)f,j=(int)g;f-=(float)i;g-=(float)j;
  const float m=tp->inv[i],n=tq->inv[j],mm=m+(tp->inv[i+1]-m)*f,nn=n+(tq->inv[j+1]-n)*g;
  float e=(U*U+V*V)*mm*mm,o=(X*X+Y*Y)*nn*nn;                                                     /* (distance / edge)^2 in each */
  const float d=hp*tp->edge[i]*(1-e),c=hq*tq->edge[j]*(1-o),gap=c-d;float v=0;
  if(gap>=k||d<=-13){if(c>-13&&o<SP_DEEP_PAST-.001f)v=sp_deep_tone(tq,o,j,g)*q->amp;}            /* the one is so much deeper that the other does not count */
  else if(gap<=-k||c<=-13){if(e<SP_DEEP_PAST-.001f)v=sp_deep_tone(tp,e,i,f)*p->amp;}
  else{
   const float part=.5f+.5f*gap*part1,rest=1-part,D=d+(gap+k*rest)*part;
   if(rest>.01f){e=1-D*2*m*p->s->inv;if(e<SP_DEEP_PAST-.001f)v=rest*p->amp*sp_deep_tone(tp,e>0?e:0,i,f);}
   if(part>.01f){o=1-D*2*n*q->s->inv;if(o<SP_DEEP_PAST-.001f)v+=part*q->amp*sp_deep_tone(tq,o>0?o:0,j,g);}
   const float film=1-(gap<0?-gap:gap)*thin;if(film>0&&D>0&&v>SP_DEEP_FILM)v+=(SP_DEEP_FILM-v)*film*(D<3?D*(1.f/3):1);
  }
  lit[x]=(int16_t)v;
 }
}
/* Columns a..b where several are, or are near. */
static inline void sp_deep_join(const sp_deep_run*const*in,int n,int a,int b,int16_t*lit){
 struct {float U,V;} at[SP_DEEP_MANY];if(n>SP_DEEP_MANY)n=SP_DEEP_MANY;
 bool faint=false;for(int q=0;q<n;q++){at[q].U=in[q]->U+in[q]->dU*(float)a;at[q].V=in[q]->V+in[q]->dV*(float)a;faint|=in[q]->fade<1;}
 for(int x=a;x<=b;){
  sp_deep_hit hit[SP_DEEP_MANY];int hits=0;
  for(int q=0;q<n;q++){
   const sp_deep_run*r=in[q];const float U=at[q].U,V=at[q].V,d2=U*U+V*V;if(d2>r->far)continue;
   const sp_deep_skin*t=r->skin;const float w=sp_deep_way(U,V);const int i=(int)w;const float f=w-(float)i,inv=t->inv[i]+(t->inv[i+1]-t->inv[i])*f,d=.5f*r->s->R*t->edge[i]*(1-d2*inv*inv);
   if(d>-13)hit[hits++]=(sp_deep_hit){.r=r,.d=d,.f=f,.inv=2*t->inv[i]*r->s->inv,.i=i};          /* the way back from d: alone it has the very light sp_deep_one gives it */
  }
  int step=1;
  if(!hits)step=4;                                                                               /* all of them are 13 px deep outside: none is there in the next four */
  else if(hits==1){const float e2=1-hit->d*hit->inv;if(e2<SP_DEEP_PAST-.001f)lit[x]=(int16_t)(sp_deep_tone(hit->r->skin,e2>0?e2:0,hit->i,hit->f)*hit->r->amp*hit->r->fade);}
  else lit[x]=(int16_t)(faint?sp_deep_faint(hit,hits):sp_deep_joint(hit,hits,0));
  x+=step;
  for(int q=0;q<n;q++){at[q].U+=in[q]->dU*(float)step;at[q].V+=in[q]->dV*(float)step;}
 }
}
/* The light of the noted bubbles list[0..n) on panel row y, by column: -255: none of the water's is left, 0: as the water,
 * 255: white. Returns which 16 px blocks they touch, as bits; lit counts only there. */
static inline uint32_t sp_deep_lights(const int16_t*list,int n,int y,int16_t*lit){
 sp_deep_run*const run=sp_deep_runs;static const sp_deep_run*in[SP_DEEP_SPRITES];int m=0;uint32_t touched=0;
 for(int k=0;k<n;k++){
  const sp_deep_sprite*s=&sp_deep_sprites[list[k]];if(y<s->b0||y>s->b1)continue;
  const int from=s->skin->from[y-s->b0],to=s->skin->to[y-s->b0];if(from>to)continue;
  const float v=((float)y+.5f-s->cy)*s->inv,u=(.5f-s->cx)*s->inv,thin=1/s->h.wide;int at=m++;
  while(at&&run[at-1].a>from){run[at]=run[at-1];at--;}                                          /* from the left */
  run[at]=(sp_deep_run){.s=s,.skin=s->skin,.U=(u*s->h.c+v*s->h.s)*thin,.V=(v*s->h.c-u*s->h.s)*s->h.wide,.dU=s->inv*s->h.c*thin,.dV=-s->inv*s->h.s*s->h.wide,
   .amp=s->amp*(2-.7f*s->h.soft),.fade=s->fade,.jump=.13f*s->R,.far=s->far,.a=from,.b=to};
  for(int g=from>>4;g<=to>>4;g++)if(!(touched>>g&1)){touched|=1u<<g;memset(lit+g*16,0,16*sizeof*lit);}
 }
 for(int live=0,next=0,x=0;live||next<m;){
  if(!live&&x<run[next].a)x=run[next].a;
  while(next<m&&run[next].a<=x){int at=live++;while(at&&in[at-1]->s>run[next].s){in[at]=in[at-1];at--;}in[at]=&run[next++];}   /* in the same order on every row: where three meet it counts */
  int end=next<m?run[next].a-1:SPARKLES_W-1,left=0;
  for(int q=0;q<live;q++)if(in[q]->b<end)end=in[q]->b;
  if(end>=x){if(live==1)sp_deep_one(in[0],x,end,lit);else if(live==2&&in[0]->fade>=1&&in[1]->fade>=1)sp_deep_pair(in[0],in[1],x,end,lit);else if(live)sp_deep_join(in,live,x,end,lit);x=end+1;}
  for(int q=0;q<live;q++)if(in[q]->b>=x)in[left++]=in[q];
  live=left;
 }
 return touched;
}
/* The bubbles on a row: those that start there come in (head: sp_deep_rows), those that are past go. */
static int16_t sp_deep_head[SPARKLES_H],sp_deep_on[SP_DEEP_SPRITES];
static inline void sp_deep_rows(void){
 sp_deep_gather();memset(sp_deep_head,255,sizeof sp_deep_head);
 for(int i=sp_deep_sprite_n-1;i>=0;i--){sp_deep_sprite*s=&sp_deep_sprites[i];s->next=sp_deep_head[s->b0];sp_deep_head[s->b0]=(int16_t)i;}
}
static inline int sp_deep_row_on(int y,int n){
 int keep=0;for(int k=0;k<n;k++)if(sp_deep_sprites[sp_deep_on[k]].b1>=y)sp_deep_on[keep++]=sp_deep_on[k];
 for(int i=sp_deep_head[y];i>=0;i=sp_deep_sprites[i].next)sp_deep_on[keep++]=(int16_t)i;
 return keep;
}
static int16_t sp_deep_lit[SPARKLES_W];
/* What light v (sp_deep_lights) makes of water as bright as p, 0..255. A bubble is clear: what it adds follows the water
 * behind it, so in the dark its inside stays dark; only the band that has the sun in it is bright anywhere.
 * clear: sp_deep_clear(p), the same for a whole cell of water. */
static inline __attribute__((always_inline)) int sp_deep_clear(int p){const int up=255-p,near=p+(p>>3)+18;return near<up?near:up;}
static inline __attribute__((always_inline)) int sp_deep_through(int p,int clear,int v){
 return v<0?p+((p*v)>>8):p+((v*(clear+(((255-p-clear)*((v*v)>>8))>>8)))>>8);
}
typedef bool(*sp_deep_clip)(int x,int y,const void*ctx);
/* The noted bubbles straight onto an RGB565 picture (the Home tile). `clip` says which pixels may change. */
static inline void sp_deep_over(uint16_t*out,unsigned stride,sp_deep_clip clip,const void*ctx){
 const uint16_t silver=sp_pack_lcd(243,250,255);sp_deep_rows();
 for(int y=0,n=0;y<SPARKLES_H;y++){
  n=sp_deep_row_on(y,n);if(!n)continue;
  const uint32_t touched=sp_deep_lights(sp_deep_on,n,y,sp_deep_lit);uint16_t*row=out+(size_t)y*stride;
  for(int g=0;g<SPARKLES_W/16;g++)if(touched>>g&1)for(int x=g*16;x<g*16+16;x++){
   const int v=sp_deep_lit[x];if((v<4&&v>-4)||(clip&&!clip(x,y,ctx)))continue;
   if(v<0){row[x]=sp_blend565(row[x],0,(unsigned)-v);continue;}
   const int p=row[x]>>3&0xfc;                                                                    /* its green, 0..252 */
   row[x]=sp_blend565(row[x],silver,(unsigned)(((sp_deep_through(p,sp_deep_clear(p),v)-p)<<8)/(256-p)));
  }
 }
}
/* The whole frame. Every cell row is built once in internal RAM and copied to its two panel rows; where bubbles are,
 * each panel row is redone at full resolution from the 8-bit light, 16 px blocks at a time and only those touched.
 * mix < 256: over what is there (a swipe to this style). */
#define SP_DEEP_ROW (SPARKLES_W/2)       /* 2 px cells in a row */
static inline void sp_deep_compose(uint16_t*out,unsigned stride,unsigned mix){
 static const uint32_t bayer[4]={0x05010400u,0x03070206u,0x04000501u,0x02060307u};   /* 0..7, 4x4 ordered */
 static uint32_t cells[SP_DEEP_ROW];static uint16_t mixed[SPARKLES_W];int n=0;
 sp_deep_rows();
 for(int y=0;y<SPARKLES_H/2;y++){
  const uint8_t*top=sp_deep_grid+(y>>1)*SP_DEEP_W,*below=top+(y&1)*SP_DEEP_W;
  uint32_t bad=deep_row(top,SP_DEEP_W,below,SP_DEEP_W,sp_deep_pal,SP_DEEP_PAL,bayer[y&3],cells,SP_DEEP_ROW);
  assert(!bad);(void)bad;
  for(int yy=2*y;yy<2*y+2;yy++){
   n=sp_deep_row_on(yy,n);const uint32_t touched=n?sp_deep_lights(sp_deep_on,n,yy,sp_deep_lit):0;
   if(!touched){sp_put_row(out+(size_t)yy*stride,(const uint16_t*)(const void*)cells,mix);continue;}
   memcpy(mixed,cells,sizeof cells);
   for(int g=0;g<SPARKLES_W/16;g++)if(touched>>g&1){
    const uint8_t*t=top+g*4,*w=below+g*4;const int16_t*l=sp_deep_lit+g*16;uint16_t*o=mixed+g*16;
    for(int c=0;c<8;c++,l+=2,o+=2){if(!(l[0]|l[1]))continue;                                       /* the water of this cell, as deep_row has it, under the bubbles' light */
     const int k=c>>1,left=t[k]+w[k],p=c&1?(left+t[k+1]+w[k+1])>>2:left>>1;const unsigned d=(bayer[y&3]>>((c&3)*8))&7;   /* deep_row's dither: no seam around a block */
     const int clear=sp_deep_clear(p);const uint16_t*pal=sp_deep_pal+d;o[0]=pal[sp_deep_through(p,clear,l[0])];o[1]=pal[sp_deep_through(p,clear,l[1])];
    }
   }
   sp_put_row(out+(size_t)yy*stride,mixed,mix);
  }
 }
}
/* ---- what a finger makes (sparkles_finger.h), as bubbles ----
 * Each rises with the stream, a large one faster than a small one as in water, wobbles from side to side and follows the
 * stream's way as far as there is room before the edge. Small ones slide off the sessions' bubbles, close enough for their
 * skins to join on the way; the sessions' make room for the large ones (sp_deep_swim). */
static inline float sp_deep_room(float x,float mid){return sp_clamp((SPARKLES_W-14.f-x)/fmaxf(SPARKLES_W-14.f-mid,60.f),0,1);}
static inline void sp_deep_drift(sp_own*o,float now,float dt){
 const float mid=sp_deep_path(o->y),go=.6f+.4f*sp_smooth(o->age*(1.f/.9f)),ph=sp_random(o->k+3)*6.2831853f;(void)now;   /* it rises from the start */
 const float rise=(13.f+25.f*(1-sp_clamp(o->y*(1.f/SPARKLES_H),0,1)))*(.85f+.35f*sp_random(o->k+6))*(.50f+.50f*fminf(o->r*(1.f/26),1))*go*dt;   /* a large one as fast as a session's at most */
 o->x+=(sp_deep_path(o->y-rise)-mid)*sp_deep_room(o->x,mid)+cosf(o->age*(2.f+1.5f*sp_random(o->k+5))+ph)*(16.f-.3f*o->r)*go*dt;o->y-=rise;
 for(unsigned i=0;i<sp_deep_n&&!sp_own_large(o);i++){
  const sp_deep_bubble*b=&sp_deep_b[i];if(b->sr<=0||b->gone>=0)continue;
  float dx=o->x-b->sx,dy=o->y-b->sy,d2=dx*dx+dy*dy;const float far=o->r+b->sr*1.62f+2;
  if(d2>=far*far)continue;
  if(d2<.25f){dx=o->k&1?1.f:-1.f;dy=0;d2=1;}
  const float want=o->r*1.05f+b->sr*sp_deep_edge(b->at,b->flip,dx,dy)+1,d=sqrtf(d2);if(d>=want)continue;
  const float push=fminf(want-d,110.f*dt)/d;o->x+=dx*push;o->y+=dy*push;
  if(dy>0)o->x+=(dx<0?-1.5f:1.5f)*dy*push;                               /* below it: round it, not held under it */
 }
}
static inline void sp_deep_owns(float now){
 const int noted=sp_deep_sprite_n;                                        /* the sessions' */
 for(unsigned i=0;i<sp_own_n;i++){
  const sp_own*o=&sp_owns[i];float a=sp_own_alpha(o);if(a<=0)continue;
  uint32_t k=o->k;for(int t=0;t<64&&sp_deep_kind(k)!=(int)(o->k&7);t++)k=sp_hash(k);   /* of its own form */
  for(int j=0;j<noted&&!sp_own_large(o);j++){                             /* no room left between two sessions: it fades */
   const sp_deep_sprite*b=&sp_deep_sprites[j];const float dx=o->x-b->cx,dy=o->y-b->cy,near=.8f*(o->r+b->R);
   if(dx*dx+dy*dy<near*near)a*=sp_clamp(1-(near-sqrtf(dx*dx+dy*dy))*2.f/o->r,0,1);
  }
  const float lean=sp_deep_lean(o->y)*sp_deep_room(o->x,sp_deep_path(o->y))*sp_smooth(o->age);
  /* shaped as a larger one, so a small one keeps its outline; it trembles most as it comes */
  sp_deep_shape h=sp_deep_shape_of(k,now,o->r+8.f,0,0,0,.2f+.6f*sp_smooth(o->age*4.f)*expf(-1.6f*o->age),o->age*9.f,lean);
  h.back=sp_deep_backlit(o->x,o->y);sp_deep_put(o->x,o->y,o->r,a,&h);
 }
}
/* Where a session's bubble is drawn now: its slow sway on top of the stepped position. Idle ones stay whole. */
static inline void sp_deep_place(const sp_deep_bubble*b,float now,float r,float*x,float*y,float*alpha){
 const float ph=sp_random(b->key+7)*6.2831853f,edge=r*1.5f+2,free=4.f*sp_clamp(r*.05f,.4f,1);   /* (a flat one reaches so far sideways); small ones sway less */
 *x=sp_clamp(b->x+sinf(b->sway+ph)*free*(1-.6f*b->near),edge,SPARKLES_W-edge*(1-.45f*sp_deep_going(b)));
 *y=b->y+sinf(now*6*SP_TURN+ph*1.7f)*free*(1-b->work);
 *alpha=(.74f+.26f*b->work)*sp_smooth((now-b->out)*(1.f/.7f)+.1f);
}
/* How far out of focus: working bubbles are sharp, about half of the idle ones soft. */
static inline float sp_deep_softness(const sp_deep_bubble*b){return (1-b->work)*(sp_random(b->key+12)<.5f?.45f:.10f);}
/* Every session's bubble as it is now, noted down for sp_deep_compose or sp_deep_over, ox px to the right. s: whose finger
 * stirs those near it (NULL: nobody's). */
static inline void sp_deep_note(const sparkles_state*s,float now,float crowd,int ox){
 const float fx=s?(s->touch_x+1)*.5f*(SPARKLES_W-1):0,fy=s?(s->touch_y+1)*.5f*(SPARKLES_H-1):0;
 for(unsigned i=0;i<sp_deep_n;i++){
  sp_deep_bubble*b=&sp_deep_b[i];float r=sp_deep_size(b,now,crowd),x,y,a,shake=fmaxf(b->shake,.45f*b->swell);
  sp_deep_place(b,now,r,&x,&y,&a);
  if(b->gone>=0){float u=b->gone*(1.f/SP_DEEP_POP);r*=1+.55f*u;a*=(1-u)*(1-u);}
  if(s&&s->strength>.002f){float dx=x-fx,dy=y-fy;shake=fmaxf(shake,sp_clamp(1-sqrtf(dx*dx+dy*dy)*(1.f/130.f),0,1)*s->strength);}
  sp_deep_shape h=sp_deep_shape_of(b->form,now,r,b->work,b->near,sp_deep_softness(b)*(1-b->swell),shake,b->beat,sp_deep_lean(b->y)*b->work);
  h.back=sp_deep_backlit(x,y);sp_deep_put(x+(float)ox,y,r,a,&h);b->sx=x;b->sy=y;b->sr=r;
 }
}
/* Every bubble of the page. */
static inline void sp_deep_bubbles(const sparkles_state*s,float now){
 sp_deep_bubbles_init();sp_deep_sprite_n=0;
 float crowd=sp_deep_crowd(s->bubble_count);sp_deep_block own[SP_DEEP_BLOCKS];int owns=0;
 sp_deep_catch(s,now);if(s->style==SP_DEEP)sp_own_step(s,now,-1,sp_deep_taken,sp_deep_drift);   /* (on its way out it only draws them) */
 for(unsigned i=sp_own_n;i-->0&&owns<SP_DEEP_BLOCKS;){const sp_own*o=&sp_owns[i];if(sp_own_large(o)&&sp_own_alpha(o)>.3f)own[owns++]=(sp_deep_block){o->x,o->y,o->r*1.18f+1};}
 sp_deep_move(s->bubble_ids,s->bubble_idle,s->bubble_count,now,crowd,s,own,owns);
 sp_deep_note(s,now,crowd,0);
 sp_deep_owns(now);
}
