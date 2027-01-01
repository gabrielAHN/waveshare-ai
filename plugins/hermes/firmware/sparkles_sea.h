#pragma once
/* Sparkles style "Sea": light on soft, powder blue water, one sparkle per open Hermes session. Included by sparkles.h only.
 * A sparkle is nothing but light: a soft, longish spot out of focus that now and then flashes up white. With every wave that
 * passes under it, it rises, swells, leans over and turns; on the crest it is brightest, and lights the water round it.
 *   working session = a large, warm one that flashes again and again
 *   idle session    = a small, cool, quiet one: on a crest it is still smaller than a working one in a hollow
 *   new session     = its sparkle comes up where there is most room; closed session = its sparkle flares up and is gone
 *   session starts to work = its sparkle flashes, grows and turns warm
 * Nothing else sparkles: every one is a session, or was made by a finger.
 *   finger on a session's sparkle = that one slowly grows and goes with the finger; let go, it returns to its place
 *   finger on open water          = sparkles of its own (sparkles_finger.h), several at once, each of its own size and
 *                                   look (sp_sea_look_of), all as soft as a session's; they ride the waves, turn and
 *                                   twinkle; the sessions' near a large one move aside
 * The water is out of focus, not real and not drawn: broad swells that roll toward us, small and close together far off at
 * the top, wide in front, and slow clouds of light and shade over them. It is an 8-bit light grid as in Deep (93x113), made
 * anew for every frame, smooth down to the single pixel and mapped through one palette with a fine, even grain. The light
 * round every sparkle is laid on the grid, the sparkles themselves on the finished picture; they know the grain step a pixel
 * was stored with and take it off before they mix, so nothing bands.
 * Memory: one block, in PSRAM on the board, and 7 KB of tables in internal RAM. */
#define SP_SEA 0
#define SP_SEA_MAX SP_DEEP_MAX
#define SP_SEA_LOOP SP_CLOCK_ROUND  /* seconds until the water repeats */
#define SP_SEA_STEP 6.f             /* seconds from one wave to the next */
#define SP_SEA_GONE .6f             /* seconds a closed session's sparkle takes to go */
#define SP_SEA_HELD .6f             /* how brightly one shines in the hand, of a full flash */
#define SP_SEA_TAU 6.2831853f
#define SP_SEA_TURN SP_TURN         /* whole multiples of this times the seconds: the loop has no seam */
/* px^2: what the finger's own may take of the water together (the sum of size^2), what the worst case drew when a hold was
 * one sparkle: one full grown in the hand and 39 small ones */
#define SP_SEA_OWN ((16+.38f*54)*(16+.38f*54)+39*(16+.38f*11.5f)*(16+.38f*11.5f))
#define SP_SEA_RAYED 1.8f           /* a finger's sparkle costs up to this much more a pixel than those did (host, -O2) */
#define SP_SEA_LEAST 13.f           /* px: none of a finger's is drawn smaller */
/* x,y: its place on the water; ox,oy: how far from there a finger has it; work: 1 working .. 0 idle; gone: seconds since
 * closed, <0 = open; kick: when it last started to work; swell: 0..1, larger at a finger; grip: the press that has it, its
 * number + 1, 0 = none; sx,sy,sr: where the page last drew it and how large. */
typedef struct {uint32_t key;float x,y,ox,oy,work,want,gone,born,kick,swell,sx,sy,sr;unsigned grip;} sp_sea_star;
/* What the wave at a place does: h 1 on its crest .. -1 in the hollow; slope 1 .. -1 on the way there; turn: one whole
 * turn for every wave that passes; deep: how near to us, 0 .. 1. */
typedef struct {float h,slope,turn,deep;} sp_sea_ride;
/* One sparkle to draw: centre and size in px (its light reaches that far), its colour, light, and the wave; own: the
 * finger's. */
typedef struct {uint32_t key;float x,y,size,work,amp,flash;sp_sea_ride w;bool own;} sp_sea_spark;
#define SP_SEA_SPARKS (SP_SEA_MAX+SP_OWN_MAX)
static struct sp_sea_block {uint8_t grid[SP_DEEP_CELLS];sp_sea_star star[SP_SEA_MAX];sp_sea_spark spark[SP_SEA_SPARKS];} *sp_sea;
static unsigned sp_sea_n;
static int sp_sea_spark_n;
static unsigned sp_sea_looked;      /* this many presses have been dealt with */
static float sp_sea_time=-1,sp_sea_crowd=1;
/* The grain: which of 8 steps a pixel is stored with, spread as evenly as can be; 32x32, two to a byte. A step adds 2 to
 * every colour, less half of them all: a grain that can just be seen, and at the same time the dither. */
#define SP_SEA_STEP_OF(q) (2*(q)-7)
#define SP_SEA_GRAIN 32
static const char sp_sea_seed[SP_SEA_GRAIN*SP_SEA_GRAIN/2+1]=
 "\x12\x50\x73\x05\x76\x47\x04\x51\x02\x71\x74\x13\x14\x24\x31\x06"
 "\x37\x16\x15\x72\x14\x01\x62\x63\x76\x04\x50\x62\x73\x60\x75\x25"
 "\x06\x43\x62\x43\x62\x53\x53\x14\x24\x36\x12\x45\x05\x72\x31\x74"
 "\x52\x02\x40\x15\x07\x27\x40\x76\x01\x52\x47\x31\x61\x15\x06\x32"
 "\x16\x73\x65\x73\x64\x10\x62\x53\x63\x70\x51\x07\x43\x47\x54\x07"
 "\x24\x51\x03\x20\x23\x55\x27\x02\x51\x46\x36\x53\x26\x03\x22\x65"
 "\x70\x25\x47\x45\x60\x73\x14\x31\x70\x61\x24\x05\x16\x57\x14\x03"
 "\x53\x72\x60\x17\x34\x20\x57\x64\x52\x43\x75\x27\x41\x20\x65\x71"
 "\x16\x41\x36\x42\x17\x56\x21\x20\x61\x70\x16\x03\x53\x64\x32\x34"
 "\x24\x07\x52\x05\x60\x13\x64\x53\x32\x54\x36\x47\x10\x72\x17\x05"
 "\x72\x51\x36\x47\x23\x64\x01\x76\x15\x06\x21\x32\x64\x35\x56\x46"
 "\x13\x66\x40\x31\x42\x51\x74\x20\x67\x32\x75\x07\x41\x60\x21\x30"
 "\x45\x01\x27\x17\x60\x72\x36\x14\x24\x15\x06\x43\x05\x24\x75\x27"
 "\x22\x37\x45\x43\x51\x45\x03\x75\x30\x57\x42\x16\x37\x61\x30\x64"
 "\x06\x53\x02\x60\x27\x14\x72\x50\x76\x31\x37\x51\x40\x23\x75\x15"
 "\x74\x16\x27\x16\x46\x12\x60\x23\x14\x26\x04\x07\x24\x64\x02\x31"
 "\x30\x27\x04\x35\x03\x75\x34\x65\x70\x45\x36\x42\x57\x16\x27\x65"
 "\x47\x54\x36\x27\x15\x02\x17\x10\x26\x17\x21\x36\x13\x03\x54\x02"
 "\x60\x21\x15\x04\x52\x76\x42\x53\x47\x30\x56\x07\x15\x74\x11\x73"
 "\x14\x56\x74\x16\x13\x40\x37\x06\x12\x54\x24\x53\x42\x62\x64\x26"
 "\x27\x30\x23\x37\x57\x16\x51\x35\x14\x06\x70\x27\x05\x03\x53\x05"
 "\x04\x14\x57\x04\x20\x42\x04\x73\x67\x31\x13\x51\x63\x71\x07\x47"
 "\x52\x76\x12\x61\x36\x53\x76\x12\x02\x54\x76\x24\x42\x45\x26\x13"
 "\x16\x03\x36\x35\x72\x11\x30\x55\x46\x02\x40\x71\x60\x76\x43\x06"
 "\x35\x27\x50\x41\x04\x75\x62\x37\x13\x71\x63\x23\x52\x30\x17\x54"
 "\x71\x41\x42\x73\x62\x30\x46\x03\x60\x53\x50\x64\x16\x14\x63\x20"
 "\x26\x65\x06\x14\x06\x41\x71\x51\x42\x71\x24\x72\x57\x45\x21\x65"
 "\x13\x03\x72\x57\x52\x72\x53\x74\x63\x51\x65\x10\x30\x20\x70\x44"
 "\x75\x24\x53\x20\x33\x04\x12\x05\x10\x54\x03\x64\x64\x63\x56\x30"
 "\x53\x17\x10\x67\x16\x75\x67\x42\x73\x72\x71\x52\x71\x51\x42\x72"
 "\x06\x05\x64\x42\x54\x01\x31\x52\x60\x16\x52\x40\x13\x27\x01\x53"
 "\x27\x43\x21\x63\x03\x25\x37\x06\x35\x43\x03\x76\x56\x05\x64\x74";
static uint8_t sp_sea_grain[SP_SEA_GRAIN][SP_SEA_GRAIN];
static uint16_t sp_sea_pal[8][256]; /* grain step, light -> LCD-order RGB565 */
#define SP_SEA_INKS 32
static uint32_t sp_sea_ink[2][4][SP_SEA_INKS];   /* idle, working; hue; faint .. full light, 0xRRGGBB */
#define SP_SEA_RAYS 64
static uint8_t sp_sea_ray[SP_SEA_RAYS];
static int8_t sp_sea_swell[256],sp_sea_sine[256];   /* the light over one wave: from its crest down the side we see, the hollow, up again */
static inline void sp_sea_init(void){
 if(sp_sea)return;
 sp_sea=calloc(1,sizeof*sp_sea);assert(sp_sea);
 for(int i=0;i<SP_SEA_GRAIN*SP_SEA_GRAIN;i++)sp_sea_grain[i/SP_SEA_GRAIN][i%SP_SEA_GRAIN]=(uint8_t)(sp_sea_seed[i>>1]>>(i&1?0:4)&7);
 static const float at[7]={0,46,88,120,164,210,255};            /* powder blue (#B0E0E6) is the water half way up a wave */
 static const float ink[7][3]={{88,130,200},{112,160,214},{143,195,224},{176,224,230},{198,233,238},{222,241,248},{252,252,255}};
 for(int l=0;l<256;l++){
  int k=0;while(k<5&&l>at[k+1])k++;
  const float f=(l-at[k])/(at[k+1]-at[k]);unsigned c[3];
  for(int q=0;q<8;q++){for(int n=0;n<3;n++)c[n]=(unsigned)sp_clamp(ink[k][n]+(ink[k+1][n]-ink[k][n])*f+SP_SEA_STEP_OF(q)+(n==1?2:4),0,255);sp_sea_pal[q][l]=sp_pack_lcd(c[0],c[1],c[2]);}
 }
 for(int i=0;i<256;i++){const float a=i*(SP_SEA_TAU/256);sp_sea_swell[i]=(int8_t)lrintf(127*sp_clamp((cosf(a)+.24f*cosf(2*a-.5f)-.05f)*(1.f/1.18f),-1,1));sp_sea_sine[i]=(int8_t)lrintf(127*sinf(a));}
 for(int i=0;i<SP_SEA_RAYS;i++)sp_sea_ray[i]=(uint8_t)(255*(1.f/(1+i*.125f)-1.f/(1+SP_SEA_RAYS*.125f))/(1-1.f/(1+SP_SEA_RAYS*.125f))+.5f);
 static const float hue[2][4][3]={{{218,242,255},{224,234,255},{214,246,252},{230,240,255}},{{255,240,216},{255,226,234},{238,226,255},{255,232,224}}};
 for(int w=0;w<2;w++)for(int h=0;h<4;h++)for(int i=0;i<SP_SEA_INKS;i++){
  const float l=sp_smooth(i*(1.7f/(SP_SEA_INKS-1)));uint32_t v=0;for(int n=0;n<3;n++)v=v<<8|(uint32_t)(hue[w][h][n]+(255-hue[w][h][n])*l);
  sp_sea_ink[w][h][i]=v;
 }
}
/* ---- the water ----
 * One number says it all: how many waves lie between a place and the horizon. It grows down the panel, by about four, and
 * falls with time, one every SP_SEA_STEP, so the waves come toward us; two slow bends keep their crests from being straight.
 * A bend is a curve along x times one along y: two short tables per frame, one product per cell. */
#define SP_SEA_BENDS 2
static const struct {float x,o,p,y,a,b;} sp_sea_bend[SP_SEA_BENDS]={   /* waves across the panel, turns per loop, start; curve along y; how far, far off .. in front */
 {.62f,1,.10f,.55f,.13f,.32f},{1.35f,-2,.62f,.85f,.15f,.08f}};
static inline float sp_sea_come(float y){return logf((y*(1.f/SPARKLES_H)+.20f)*(1.f/.15f))*(1.f/.46f);}
static inline float sp_sea_bend_x(int n,float x,float t){return sinf(SP_SEA_TAU*(sp_sea_bend[n].x*x*(1.f/SPARKLES_W)+sp_sea_bend[n].p)+SP_SEA_TURN*sp_sea_bend[n].o*t);}
static inline float sp_sea_bend_y(int n,float y,float t){
 const float u=y*(1.f/SPARKLES_H);return (sp_sea_bend[n].a+(sp_sea_bend[n].b-sp_sea_bend[n].a)*u)*sinf(SP_SEA_TAU*(sp_sea_bend[n].y*u+.17f+.4f*n)+SP_SEA_TURN*(1+n)*t);
}
static inline float sp_sea_waves(float x,float y,float t){float v=sp_sea_come(y)-t*(1.f/SP_SEA_STEP);for(int n=0;n<SP_SEA_BENDS;n++)v+=sp_sea_bend_x(n,x,t)*sp_sea_bend_y(n,y,t);return v;}
/* The light of the water: the waves, and long slow clouds that lie across it in all directions, bent like the waves. In
 * 1/16 levels until it is stored. */
#define SP_SEA_CLOUDS 4
static inline void sp_sea_water(float time){
 static const struct {float x,y,o,p;int a;} cloud[SP_SEA_CLOUDS]={   /* waves across and down the panel, turns per loop, start; how strong */
  {.55f,.70f,1,.05f,140},{-.95f,1.30f,-1,.40f,125},{1.60f,.45f,2,.70f,95},{-1.30f,-2.30f,1,.25f,75}};
 const float t=fmodf(time,SP_SEA_LOOP);
 int16_t bx[SP_SEA_BENDS][SP_DEEP_W],sun[SP_DEEP_W];uint16_t cx[SP_SEA_CLOUDS][SP_DEEP_W];
 const float sx=SPARKLES_W*(.64f+.10f*sinf(SP_SEA_TURN*t));
 for(int i=0;i<SP_DEEP_W;i++){
  const float x=i*4,d=(x-sx)*(1.f/190);
  for(int n=0;n<SP_SEA_BENDS;n++)bx[n][i]=(int16_t)(1024*sp_sea_bend_x(n,x,t));
  for(int n=0;n<SP_SEA_CLOUDS;n++)cx[n][i]=(uint16_t)(int)(65536*(cloud[n].x*x*(1.f/SPARKLES_W)));
  sun[i]=(int16_t)(1024*expf(-d*d));
 }
 for(int j=0;j<SP_DEEP_H;j++){
  const float y=j*4,u=y*(1.f/SPARKLES_H),e=(y+20)*(1.f/230);float whole=sp_sea_come(y)-t*(1.f/SP_SEA_STEP);whole-=floorf(whole);
  int by[SP_SEA_BENDS],cy[SP_SEA_CLOUDS];const int from=(int)(whole*65536);
  for(int n=0;n<SP_SEA_BENDS;n++)by[n]=(int)(64*sp_sea_bend_y(n,y,t));
  for(int n=0;n<SP_SEA_CLOUDS;n++)cy[n]=(int)(65536*(2+cloud[n].y*u+cloud[n].p+cloud[n].o*t*(1.f/SP_SEA_LOOP)));
  const int high=(int)((12+15*u)*16),bright=(int)(30*16*expf(-e*e)),base=(int)((104-10*u)*16);
  uint8_t*g=sp_sea->grid+j*SP_DEEP_W;
  for(int i=0;i<SP_DEEP_W;i++){
   int bend=0,v=0;for(int n=0;n<SP_SEA_BENDS;n++)bend+=bx[n][i]*by[n];
   const int warp=bend>>1;int cloudy=sp_sea_sine[(cx[0][i]+cy[0]+warp)>>8&255]*cloud[0].a;
   for(int n=1;n<SP_SEA_CLOUDS;n++)cloudy+=sp_sea_sine[(cx[n][i]+cy[n]+(n&1?-warp:warp))>>8&255]*cloud[n].a;
   v=cloudy>>7;                                                        /* a wave is higher where a cloud is light */
   v+=((sun[i]*bright)>>10)+base+((sp_sea_swell[(from+bend)>>8&255]*(high+(v*3>>2)))>>7);
   g[i]=(uint8_t)(v<0?0:v>255*16?255:v>>4);
  }
 }
}
/* What the wave there does to a thing that floats at (x,y). */
static inline sp_sea_ride sp_sea_ride_at(float x,float y,float time){
 const float t=fmodf(time,SP_SEA_LOOP),a=SP_SEA_TAU*sp_sea_waves(x,y,t);
 return (sp_sea_ride){cosf(a),-sinf(a),-a,sp_clamp(y*(1.f/SPARKLES_H),0,1)};
}
/* The water on the panel, row by row in internal RAM. mix < 256: over what is there (a swipe to this style). */
static inline void sp_sea_compose(uint16_t*out,unsigned stride,unsigned mix){
 static uint16_t row[SPARKLES_W];const uint16_t*pal=sp_sea_pal[0];
 for(int y=0;y<SPARKLES_H;y++){
  const int f=y&3;const uint8_t*a=sp_sea->grid+(y>>2)*SP_DEEP_W,*b=a+SP_DEEP_W,*q=sp_sea_grain[y%SP_SEA_GRAIN];
  int left=a[0]*(4-f)+b[0]*f;uint16_t*r=row;
  for(int i=1;i<SP_DEEP_W;i++,r+=4){                                   /* smoothly from one grid corner to the next */
   const int right=a[i]*(4-f)+b[i]*f,step=right-left;int v=left*4+8;const uint8_t*k=q+((i-1)*4)%SP_SEA_GRAIN;
   r[0]=pal[k[0]<<8|v>>4];v+=step;r[1]=pal[k[1]<<8|v>>4];v+=step;r[2]=pal[k[2]<<8|v>>4];v+=step;r[3]=pal[k[3]<<8|v>>4];left=right;
  }
  sp_put_row(out+(size_t)y*stride,row,mix);
 }
}
/* ---- a sparkle ---- */
/* ink (0xRRGGBB) over a pixel that was stored with grain step q; a: 0..256. */
static inline __attribute__((always_inline)) void sp_sea_mix(uint16_t*p,int q,uint32_t ink,int a){
 const int v=*p,s=SP_SEA_STEP_OF(q);int r=(v>>11<<3)-s,g=(v>>5&63)*4-s,b=((v&31)<<3)-s;
 r+=((((int)(ink>>16)-r)*a+128)>>8)+s+4;g+=((((int)((ink>>8&255)+(ink>>14&3))-g)*a+128)>>8)+s+2;b+=((((int)(ink&255)-b)*a+128)>>8)+s+4;
 *p=sp_pack_lcd((unsigned)(r>255?255:r<0?0:r),(unsigned)(g>255?255:g<0?0:g),(unsigned)(b>255?255:b<0?0:b));
}
/* How a light looks: rays 0 (a plain glow), 4, or 8 (four of them short); wide: its width across `turn` against along it (a
 * long axis when small); reach: how far out its rays go, of R; fine: how thin they are; core: how small its bright point; sharp: how
 * clearly its rays show when it does not flash; spin: whole turns a loop; soft: how much of the wide glow it has; show: how
 * bright its rays are (1: full); halo: how bright a soft ring round its point; lean: how much the wave bends it. A session's is
 * sp_sea_plain. */
typedef struct {int rays;float wide,reach,fine,core,sharp;int spin;float soft,show,halo,lean;} sp_sea_look;
static const sp_sea_look sp_sea_plain={4,.88f,1,1,1,0,0,1,.50f,0,1};
/* One light round (cx,cy) that ends R px away. Out of focus (sharp 0) it is a soft, round glow. As it flashes (.. 1) it comes
 * into focus: a small, round, white point in the middle of that glow, and fine, faint rays (a session's: four, the two along
 * `turn` a little longer than the two across), bent by `lean`. Never a diamond: what is bright is round, and a ray only
 * starts outside it, where the light is faint (d: the square of the distance; uv: about the distance to the nearest ray
 * times that from the middle, 0 along a ray). `glow`, `point`: how bright the wide and the small light are. */
static inline void sp_sea_light_as(uint16_t*out,unsigned stride,float cx,float cy,float R,float turn,float lean,float glow,float point,float sharp,const uint32_t*ink,const sp_sea_look*look){
 if(!(R>1.2f)||!(glow+point>.01f))return;
 uint8_t spot[128];const float bell=look->core/(.30f-.10f*sharp),wide=look->wide,ring=look->halo*glow;glow*=look->soft;
 for(int i=0;i<128;i++){
  const float d=i*(1.f/128),a=1-d,b=fmaxf(1-d*bell,0);float dark=(1-glow*a*a*a)*(1-point*b*b*b*(.6f+.4f*b));
  if(ring>0){const float q=(sqrtf(d)-.66f)*(1.f/.26f),h=fmaxf(1-q*q,0);dark*=1-ring*h*h;}
  spot[i]=(uint8_t)(255*(1-dark));
 }
 const float in=1024/R,ca=cosf(turn)*in/wide,sa=sinf(turn)*in/wide,cb=cosf(turn+lean)*in,sb=sinf(turn+lean)*in;
 const int S=look->rays?(int)fminf(sharp*sharp*look->show*256,255):0,thin=(int)(8*1024/fmaxf(.013f*1024,.55f*in)*look->fine),du=(int)(cb*64),dv=(int)(-sa*64);
 const int end=(int)(look->reach*look->reach*1024),fall=(int)(256*1024/end),rays=look->rays;
 const int y0=cy-R<0?0:(int)(cy-R),y1=cy+R>SPARKLES_H-1?SPARKLES_H-1:(int)(cy+R);
 for(int y=y0;y<=y1;y++){
  const float dy=y+.5f-cy,w=R*R-dy*dy;if(w<=0)continue;
  const float half=sqrtf(w);const int x0=cx-half<0?0:(int)(cx-half),x1=cx+half>SPARKLES_W-1?SPARKLES_W-1:(int)(cx+half);
  const float dx=x0+.5f-cx;int u=(int)((dx*cb+dy*sb)*64),v=(int)((dy*ca-dx*sa)*64);uint16_t*o=out+(size_t)y*stride;const uint8_t*q=sp_sea_grain[y%SP_SEA_GRAIN];
  for(int x=x0;x<=x1;x++,u+=du,v+=dv){
   const int U=u>>6,V=v>>6,d=(U*U+V*V)>>10;if(d>=1024)continue;
   int uv=U*V>>10;
   if(rays==8){const int q=V*V-U*U,m=((q<0?-q:q)>>11)+(d>>2),n=uv<0?-uv:uv;uv=n<m?n:m;}   /* four long ones, and four short ones between them */
   else if(!rays)uv=0;
   const int far=d+(uv*uv>>9);int a=far<1024?spot[far>>3]:0;
   if(S&&d<end){const int z=(uv<0?-uv:uv)*thin>>10;if(z<SP_SEA_RAYS){const int m=((end-d)*fall)>>10,k=d<154?d*427>>8:256;a+=(256-a)*((((sp_sea_ray[z]*m>>8)*m>>8)*k>>8)*S>>8)>>8;}}
   if(a>1)sp_sea_mix(o+x,q[x%SP_SEA_GRAIN],ink[a>>3],a);
  }
 }
}
static inline void sp_sea_light(uint16_t*out,unsigned stride,float cx,float cy,float R,float turn,float lean,float glow,float point,float sharp,const uint32_t*ink){
 sp_sea_light_as(out,stride,cx,cy,R,turn,lean,glow,point,sharp,ink,&sp_sea_plain);
}
/* The finger's own, each of its form (sparkles_finger.h) and its own hash. */
static inline sp_sea_look sp_sea_look_of(uint32_t k){
 static const sp_sea_look form[SP_OWN_FORMS]={                            /* all about as soft as a session's own light; what rays have is faint, or the haze round them gets corners */
  {0,1,1,1,.75f,0,1,1.25f,0,0,.3f},                 /* a plain round glow */
  {0,.64f,1,1,1.6f,0,2,.50f,0,.42f,.5f},            /* an oval halo with a point in it */
  {8,1,.75f,1.3f,1.9f,.95f,3,.20f,.80f,0,.2f},      /* a twinkle: four fine rays, four short ones between them */
  {0,1,1,1,2.3f,0,1,.14f,0,.58f,.3f},               /* a soft ring with a point in it */
  {4,1,1,1.6f,1.2f,.95f,4,.50f,.60f,0,0},           /* a round glow with four faint rays */
  {0,1,1,1,2.4f,0,1,.62f,0,.34f,.3f},               /* a pale disc with a point in it */
  {0,.64f,1,1,.8f,0,2,1.05f,0,0,.5f}};              /* an oval glow */
 sp_sea_look l=form[(k&7)%SP_OWN_FORMS];
 l.reach*=.9f+.1f*sp_random(k+60);l.fine*=.85f+.3f*sp_random(k+61);l.spin*=k&16?1:-1;
 return l;
}
/* 0..1 and back, `slow` times a loop or up to `more` times more often. */
static inline float sp_sea_blink(uint32_t k,float turn,int slow,int more){return .5f+.5f*sinf(turn*(slow+(int)(more*sp_random(k)))+SP_SEA_TAU*sp_random(k+1));}
static inline float sp_sea_pow6(float x){const float a=x*x;return a*a*a;}
/* How brightly it flashes now, 0..1: once on every crest, and in between at its own times, a working one far more often. */
static inline float sp_sea_flash(const sp_sea_spark*o,float turn){
 const float crest=sp_smooth((o->w.h-.76f)*(1.f/.22f)),own=fmaxf(sp_sea_pow6(sp_sea_blink(o->key+600,turn,24,8)),sp_sea_pow6(sp_sea_blink(o->key+605,turn,31,10)))*(.82f+.14f*o->w.h);
 const float rare=.55f*sp_sea_pow6(sp_sea_blink(o->key+610,turn,9,4));
 return fmaxf(o->flash,fmaxf(crest*(.62f+.38f*o->work),rare+(own-rare)*o->work));
}
static inline void sp_sea_sparkle(const sp_sea_spark*o,float time,uint16_t*out,unsigned stride){
 const uint32_t k=o->key;const float turn=SP_SEA_TURN*fmodf(time,SP_SEA_LOOP),dir=k&1?1:-1,flash=sp_sea_flash(o,turn),size=o->size;
 /* round: half a turn with each wave; over to one side and back with its slope */
 const float round=SP_SEA_TAU*sp_random(k+42)+dir*(.5f*o->w.turn+.45f*o->w.slope),lean=dir*.30f*o->w.slope;
 const unsigned hue=k>>3&3;uint32_t own[SP_SEA_INKS];const uint32_t*ink=sp_sea_ink[o->work>.99f][hue];
 if(o->work>.01f&&o->work<=.99f){                                       /* on its way from cool to warm */
  const unsigned w=(unsigned)(o->work*256);
  for(int i=0;i<SP_SEA_INKS;i++){const uint32_t a=sp_sea_ink[0][hue][i],b=sp_sea_ink[1][hue][i];own[i]=((((a&0xff00ff)*(256-w)+(b&0xff00ff)*w)>>8)&0xff00ff)|((((a&0xff00)*(256-w)+(b&0xff00)*w)>>8)&0xff00);}
  ink=own;
 }
 const float glow=.40f+.10f*o->work+.10f*o->w.h,point=.30f+.16f*o->work+.12f*o->w.h;
 if(!o->own){sp_sea_light(out,stride,o->x,o->y,size,round,lean,(glow-.16f*flash)*o->amp,(point+(1-point)*flash)*o->amp,flash,ink);return;}
 const sp_sea_look l=sp_sea_look_of(k);                                 /* the finger's: its own look, and it turns on its own */
 sp_sea_light_as(out,stride,o->x,o->y,size,round+l.spin*turn,lean*l.lean,(glow-.16f*flash)*o->amp,(point+(1-point)*flash)*o->amp,fmaxf(flash,l.sharp)*sqrtf(o->amp),ink,&l);   /* its rays come and go with it */
}
/* The light a sparkle throws on the water round it, on the grid: it lies along the waves and catches on their crests; just
 * outside it the water is a little deeper, so it stands out. */
static inline void sp_sea_lay(const sp_sea_spark*o,float turn){
 const float far=2.5f*o->size,flat=1.7f,in=1.f/(far*far),flash=sp_sea_flash(o,turn);const int dark=(int)(.16f*o->amp*256),light=(int)((.24f+.12f*o->work+.40f*flash)*o->amp*256);
 int i0=(int)((o->x-far)*.25f),i1=(int)((o->x+far)*.25f)+1,j0=(int)((o->y-far/flat)*.25f),j1=(int)((o->y+far/flat)*.25f)+1;
 i0=i0<0?0:i0;j0=j0<0?0:j0;i1=i1>SP_DEEP_W-1?SP_DEEP_W-1:i1;j1=j1>SP_DEEP_H-1?SP_DEEP_H-1:j1;
 for(int j=j0;j<=j1;j++){
  uint8_t*g=sp_sea->grid+j*SP_DEEP_W;const float dy=(j*4-o->y)*flat;
  for(int i=i0;i<=i1;i++){
   const float dx=i*4-o->x;const int q=256-(int)((dx*dx+dy*dy)*in*256);if(q<=0)continue;
   int v=g[i];const int crest=v<60?0:v>160?256:(v-60)*164>>6,lit=(255-v)*crest>>8,k=q-40;
   v-=((v*dark>>8)*(q*q>>8))>>8;if(k>0){const int c=k*303>>8;v+=(lit*((c*c>>8)*c>>8)*light)>>16;}
   g[i]=(uint8_t)(v>255?255:v);
  }
 }
}
/* ---- the sessions ---- */
/* A place for a new one: of 40, the one farthest from those that are open. */
static inline void sp_sea_place(sp_sea_star*b){
 float best=-1;
 for(uint32_t q=0;q<40;q++){
  const float x=44+280*sp_random(b->key+q*2+101),y=62+326*sp_random(b->key+q*2+102);float near=1e9f;
  for(unsigned i=0;i<sp_sea_n;i++){const sp_sea_star*o=&sp_sea->star[i];if(o!=b&&o->gone<0)near=fminf(near,(o->x-x)*(o->x-x)+(o->y-y)*(o->y-y));}
  if(near>best){best=near;b->x=x;b->y=y;}
 }
}
static inline float sp_sea_crowded(unsigned n){return n<=7?1.f:fmaxf(sqrtf(7.f/n),.36f);}   /* many share the water: smaller ones */
/* Its size half way between crest and hollow, at the upper edge; nearer to us all are a little larger. */
static inline float sp_sea_size(const sp_sea_star*b,float now){
 const float own=sp_random(b->key+4);return (20.f+2*own+(12.f+.6f*own)*b->work)*sp_sea_crowd*(.30f+.70f*sp_smooth((now-b->born)*(1.f/1.8f)));
}
static inline float sp_sea_near(float deep){return .86f+.34f*deep;}
static inline float sp_sea_heave(float h,float work){return 1+(h>0?(.15f+.21f*work)*h:.20f*h);}   /* a crest makes it larger, a hollow smaller */
/* The presses that are for a session's sparkle, by number (+1; 0: none), as Deep keeps them: two taps between two pictures
 * are two presses, and `grip` only knows the newest. */
static unsigned sp_sea_caught[SP_PRESSES];
static inline bool sp_sea_taken(unsigned press){return sp_sea_caught[press%SP_PRESSES]==press+1;}
/* What a finger made: it stays on the water, glides on the way it came and sways from side to side. */
static inline void sp_sea_drift(sp_own*o,float now,float dt){
 const float a0=sp_random(o->k+7)*SP_SEA_TAU,wx=o->vx+.01f*cosf(a0),wy=o->vy+.01f*sinf(a0),v=sqrtf(wx*wx+wy*wy),ux=wx/v,uy=wy/v;   /* (its own way when it came still) */
 const float ph=sp_random(o->k+3)*SP_SEA_TAU;(void)now;
 const float glide=(9.f+5.f*sp_random(o->k+6))*dt,sway=cosf(o->age*(.8f+.6f*sp_random(o->k+5))+ph)*10.f*dt;   /* sways across its way */
 o->x+=ux*glide-uy*sway;o->y+=uy*glide+ux*sway;
}
/* The clock was set back by this much (sp_follow). */
static inline void sp_sea_back(float by){
 if(sp_sea_time>=0)sp_sea_time-=by;
 for(unsigned i=0;i<sp_sea_n;i++){sp_sea->star[i].born-=by;sp_sea->star[i].kick-=by;}
}
/* Match the sparkles to the open sessions and move what a finger moves. */
static inline void sp_sea_sessions(const sparkles_state*s,float now){
 const bool fresh=sp_sea_time<0||now<sp_sea_time||now-sp_sea_time>2.f||s->press_n<sp_sea_looked;   /* the page just opened: everything in its place */
 const float dt=fresh?0:sp_clamp(now-sp_sea_time,0,.25f),since=fresh?now-10:now;sp_sea_time=now;
 const unsigned count=!s->bubble_ids?0:s->bubble_count>SP_SEA_MAX?SP_SEA_MAX:s->bubble_count;
 for(unsigned i=0;i<sp_sea_n;i++)if(sp_sea->star[i].gone<0)sp_sea->star[i].gone=0;   /* closed unless listed below */
 for(unsigned i=0;i<count;i++){
  const uint32_t key=sp_deep_key(s->bubble_ids[i]);const float want=s->bubble_idle&&s->bubble_idle[i]?0.f:1.f;sp_sea_star*b=NULL;
  for(unsigned j=0;j<sp_sea_n&&!b;j++)if(sp_sea->star[j].key==key)b=&sp_sea->star[j];
  if(!b){
   if(sp_sea_n<SP_SEA_MAX)b=&sp_sea->star[sp_sea_n++];
   else for(unsigned j=0;j<sp_sea_n&&!b;j++)if(sp_sea->star[j].gone>0)b=&sp_sea->star[j];   /* full: one that is going gives up its place */
   if(!b)continue;
   *b=(sp_sea_star){.key=key,.work=want,.want=want,.born=since,.kick=now-10};sp_sea_place(b);
  }
  if(want>b->want)b->kick=now;
  b->want=want;b->gone=-1;b->work=fresh?want:b->work+(want-b->work)*(1-expf(-dt*1.8f));
 }
 const float crowd=sp_sea_crowded(count);sp_sea_crowd=fresh?crowd:sp_sea_crowd+(crowd-sp_sea_crowd)*(1-expf(-dt*2.f));
 const unsigned oldest=s->press_n>SP_PRESSES?s->press_n-SP_PRESSES:0;
 if(fresh)memset(sp_sea_caught,0,sizeof sp_sea_caught);
 for(unsigned j=fresh?s->press_n:sp_sea_looked>oldest?sp_sea_looked:oldest;j<s->press_n;j++){   /* a new press on one, where the page last drew it, takes it */
  const sp_press*p=&s->press[j%SP_PRESSES];sp_sea_star*hit=NULL;float best=22.f;                /* px outside it: a fingertip is wide */
  for(unsigned i=0;i<sp_sea_n;i++){sp_sea_star*b=&sp_sea->star[i];const float dx=b->sx-p->x,dy=b->sy-p->y,d=sqrtf(dx*dx+dy*dy)-b->sr*.8f;if(b->gone<0&&b->sr>0&&d<best){best=d;hit=b;}}
  if(hit)sp_sea_caught[j%SP_PRESSES]=hit->grip=j+1;
 }
 sp_sea_looked=s->press_n;
 unsigned keep=0;
 for(unsigned i=0;i<sp_sea_n;i++){
  sp_sea_star b=sp_sea->star[i];
  if(b.gone>=0){b.gone+=dt;if(b.gone>=SP_SEA_GONE||fresh)continue;}
  if(fresh||b.grip<=oldest||b.gone>=0)b.grip=0;
  if(fresh){b.ox=b.oy=b.swell=0;b.born=fminf(b.born,since);if(b.kick>now)b.kick=since;}   /* (whatever the clock did meanwhile) */
  const sp_press*p=b.grip?&s->press[(b.grip-1)%SP_PRESSES]:NULL;const bool down=p&&p->up<0;
  const float big=p&&(down||now-p->born<1.1f)?1.f:0.f;                 /* a tap grows it for a moment */
  b.swell+=big>b.swell?fminf((big-b.swell)*4.f,.9f)*dt:(big-b.swell)*(1-expf(-dt*1.7f));
  const float r=b.sr>0?b.sr:sp_sea_size(&b,now);float x=0,y=0,pace=.9f;   /* back to its place, slowly */
  if(down){
   const float age=now-p->born;x=p->x;y=p->y-(r*.9f+SP_OWN_ABOVE)*sp_smooth(age);sp_own_aside(&x,&y,r+4);
   x=sp_clamp(x,r,SPARKLES_W-r)-b.x;y=sp_clamp(y,r,SPARKLES_H-r)-b.y;pace=11.f*sp_smooth(age*1.4f);
  }else for(unsigned k=0;k<sp_own_n;k++){                              /* room for a large one of the finger's own */
   const sp_own*o=&sp_owns[k];const float a=sp_own_large(o)?sp_own_alpha(o):0,want=o->r*.8f+r*1.3f;
   float dx=b.x-o->x,dy=b.y-o->y,d=sqrtf(dx*dx+dy*dy);if(a<=0||d>=want)continue;
   if(d<1){dx=b.key&1?1:-1;dy=0;d=1;}
   x+=dx/d*(want-d)*a;y+=dy/d*(want-d)*a;pace=2.6f;
  }
  if(!down){x=sp_clamp(b.x+x,r,SPARKLES_W-r)-b.x;y=sp_clamp(b.y+y,r,SPARKLES_H-r)-b.y;}
  const float f=1-expf(-dt*pace);b.ox+=(x-b.ox)*f;b.oy+=(y-b.oy)*f;
  sp_sea->star[keep++]=b;
 }
 sp_sea_n=keep;
}
/* Note one down for the frame, the far ones first: they are drawn in this order. */
static inline void sp_sea_put(const sp_sea_spark*o){
 if(sp_sea_spark_n>=SP_SEA_SPARKS||!(o->amp>.004f)||!(o->size>=2.f)||!(o->x>-2*o->size)||!(o->x<SPARKLES_W+2*o->size)||!(o->y>-2*o->size)||!(o->y<SPARKLES_H+2*o->size))return;
 int i=sp_sea_spark_n++;for(;i>0&&sp_sea->spark[i-1].y>o->y;i--)sp_sea->spark[i]=sp_sea->spark[i-1];
 sp_sea->spark[i]=*o;
}
/* Where the wave has what floats at (x,y): up on the crest, down behind it, farther the nearer it is to us. */
static inline void sp_sea_bob(float*x,float*y,const sp_sea_ride*w,float time,float much){
 const float side=sinf(8*SP_SEA_TURN*fmodf(time,SP_SEA_LOOP)+*y*.013f);*x+=(3+5*w->deep)*side*much;*y-=(3+10*w->deep)*w->h*much;
}
/* Whole on the screen, also where a finger took it to the very edge. */
static inline void sp_sea_whole(sp_sea_spark*o){o->x=sp_clamp(o->x,o->size,SPARKLES_W-o->size);o->y=sp_clamp(o->y,o->size,SPARKLES_H-o->size);}
/* Every sparkle of the frame, noted down for sp_sea_lights; the light round them on the water. */
static inline void sp_sea_sparkles(const sparkles_state*s,float now){
 sp_sea_spark_n=0;
 sp_sea_sessions(s,now);if(s->style==SP_SEA)sp_own_step(s,now,0,sp_sea_taken,sp_sea_drift);   /* (on its way out it only draws them) */
 for(unsigned i=0;i<sp_sea_n;i++){
  sp_sea_star*b=&sp_sea->star[i];const float still=1-b->swell,k=(now-b->kick-.35f)*(1.f/.35f);
  sp_sea_spark o={.key=b->key,.x=b->x+b->ox,.y=b->y+b->oy,.work=b->work,.amp=sp_smooth((now-b->born)*(1.f/.9f)),.flash=fmaxf(expf(-k*k),SP_SEA_HELD*b->swell)};
  o.w=sp_sea_ride_at(o.x,o.y,now);const float r=sp_sea_size(b,now)*sp_sea_near(o.w.deep);
  o.size=r*sp_sea_heave(o.w.h,b->work);o.size+=(sp_clamp(r*1.6f,26.f,42.f)-o.size)*b->swell;
  sp_sea_bob(&o.x,&o.y,&o.w,now,still);sp_sea_whole(&o);                /* in the hand it does not bob */
  b->sx=o.x;b->sy=o.y;b->sr=o.size;
  if(b->gone>=0){const float u=b->gone*(1.f/SP_SEA_GONE);o.size*=1+.45f*u;o.amp*=(1-u)*(1-u);o.flash=fmaxf(o.flash,1-u);}
  sp_sea_put(&o);
 }
 for(unsigned i=0;i<sp_own_n;i++){                                      /* the finger's: a glint as each comes */
  const sp_own*o=&sp_owns[i];const float go=sp_smooth(o->age);
  sp_sea_spark p={.key=o->k,.x=o->x,.y=o->y,.work=.5f,.amp=sp_own_alpha(o),.flash=.8f*sp_smooth(o->age*5.f)*expf(-3.f*o->age),.own=true};
  p.w=sp_sea_ride_at(p.x,p.y,now);p.size=fmaxf((10+1.25f*o->r)*(1+(sp_sea_heave(p.w.h,.5f)-1)*go),SP_SEA_LEAST);   /* never a speck, not in a trough either */
  sp_sea_bob(&p.x,&p.y,&p.w,now,go);sp_sea_whole(&p);
  sp_sea_put(&p);
 }
 float a=0,b=0,c=-SP_SEA_OWN/SP_SEA_RAYED;                               /* what they cost: over the limit, what they have over the least size shrinks */
 for(int i=0;i<sp_sea_spark_n;i++)if(sp_sea->spark[i].own){const float more=sp_sea->spark[i].size-SP_SEA_LEAST;a+=more*more;b+=2*SP_SEA_LEAST*more;c+=SP_SEA_LEAST*SP_SEA_LEAST;}
 if(a+b+c>0){const float f=fmaxf((sqrtf(b*b-4*a*c)-b)/(2*a),0)*.9999f;for(int i=0;i<sp_sea_spark_n;i++)if(sp_sea->spark[i].own)sp_sea->spark[i].size=SP_SEA_LEAST+(sp_sea->spark[i].size-SP_SEA_LEAST)*f;}
 for(int i=0;i<sp_sea_spark_n;i++)sp_sea_lay(&sp_sea->spark[i],SP_SEA_TURN*fmodf(now,SP_SEA_LOOP));
}
/* The sparkles on the picture. mix as in sp_sea_compose. */
static inline void sp_sea_lights(uint16_t*out,unsigned stride,unsigned mix,float now){
 for(int i=0;i<sp_sea_spark_n;i++){sp_sea_spark o=sp_sea->spark[i];o.amp*=mix*(1.f/256);sp_sea_sparkle(&o,now,out,stride);}
}
