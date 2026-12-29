#pragma once
/* Sparkles style "Sea": soft, drawn waves in powder blue that roll toward us, and one sparkle per open Hermes session.
 * Included by sparkles.h only.
 * A sparkle is a small cut crystal, not a star. With every wave that passes under it, it rises, swells, leans over and
 * turns half round; its sides flash white as they catch the light, its corners glint.
 *   working session = a large one in soft colours
 *   idle session    = a small, pale one: on a crest it is still smaller than a working one in a hollow
 *   new session     = its sparkle comes up where there is most room; closed session = its sparkle flares up and is gone
 *   session starts to work = its sparkle flashes, grows and takes on colour
 * Nothing else sparkles: every one is a session, or was made by a finger.
 *   finger on a session's sparkle = that one slowly grows and goes with the finger; let go, it returns to its place
 *   finger on open water          = sparkles of its own, as slow as the rest (sparkles_finger.h); the sessions' near a
 *                                   large one move aside
 * The water is meant to look drawn, not real: eight waves behind each other, each a soft lit crest and a darker hollow,
 * small and close together far off at the top, wide in front. It is an 8-bit light grid as in Deep (93x113), made anew
 * for every frame, smooth down to the single pixel and mapped through one dithered palette. The crystals are drawn on
 * the finished picture. They know the dither a pixel was stored with and take it off before they mix, so nothing bands.
 * Memory: 32 KB in one block, in PSRAM on the board, and 7 KB of tables in internal RAM. */
#define SP_SEA 0
#define SP_SEA_MAX SP_DEEP_MAX
#define SP_SEA_LOOP 48.f            /* seconds until the waves repeat */
#define SP_SEA_STEP 6.f             /* seconds from one wave to the next */
#define SP_SEA_WAVES 8
#define SP_SEA_GONE .6f             /* seconds a closed session's sparkle takes to go */
#define SP_SEA_TAU 6.2831853f
#define SP_SEA_TURN (SP_SEA_TAU/SP_SEA_LOOP)   /* whole multiples of this times the seconds: the waves' loop has no seam */
/* x,y: its place on the water; ox,oy: how far from there a finger has it; work: 1 working .. 0 idle; gone: seconds since
 * closed, <0 = open; kick: when it last started to work; swell: 0..1, larger at a finger; grip: the press that has it, its
 * number + 1, 0 = none; sx,sy,sr: where the page last drew it and how large. */
typedef struct {uint32_t key;float x,y,ox,oy,work,want,gone,born,kick,swell,sx,sy,sr;unsigned grip;} sp_sea_star;
/* What the wave at a place does: h 1 on its crest .. -1 in the hollow; slope 1 .. -1 on the way there; turn: one whole
 * turn for every wave that passes; deep: how near to us, 0 .. 5.7. */
typedef struct {float h,slope,turn,deep;} sp_sea_ride;
/* One crystal to draw: centre and size in px (it reaches that far from its centre), its colour, light, and the wave. */
typedef struct {uint32_t key;float x,y,size,work,amp,flash;sp_sea_ride w;} sp_sea_spark;
#define SP_SEA_SPARKS (SP_SEA_MAX+SP_OWN_MAX)
static struct sp_sea_block {
 float crest[SP_SEA_WAVES+1][SP_DEEP_W];   /* per wave and grid column: where its crest is, in px */
 uint8_t grid[SP_DEEP_CELLS];
 sp_sea_star star[SP_SEA_MAX];sp_sea_spark spark[SP_SEA_SPARKS];
} *sp_sea;
static unsigned sp_sea_n;
static int sp_sea_spark_n;
static unsigned sp_sea_looked;      /* this many presses have been dealt with */
static float sp_sea_time=-1,sp_sea_crowd=1;
static const uint8_t sp_sea_dither[4][4]={{0,4,1,5},{6,2,7,3},{1,5,0,4},{7,3,6,2}};   /* in 8-bit steps; green has one bit more and takes half */
static uint16_t sp_sea_pal[8][256]; /* dither step, light -> LCD-order RGB565 */
/* A wave from its crest down, 64 steps to the depth of the crest's edge: how much it covers what is behind it, and the
 * light on the crest. ease: 0..1 smoothly. */
#define SP_SEA_EDGE 176
static uint8_t sp_sea_cover[SP_SEA_EDGE],sp_sea_lit[SP_SEA_EDGE],sp_sea_ease[65],sp_sea_sun_x[SP_DEEP_W],sp_sea_sun_y[SP_DEEP_H];
/* The crystal: twelve corners, twenty sides; long, a little flat. */
#define SP_SEA_SIDES 20
static const float sp_sea_corner[12][3]={{-.41007f,1.02078f,0},{.41007f,1.02078f,0},{-.41007f,-1.02078f,0},{.41007f,-1.02078f,0},{0,-.63088f,.57844f},{0,.63088f,.57844f},
 {0,-.63088f,-.57844f},{0,.63088f,-.57844f},{.66351f,0,-.35750f},{.66351f,0,.35750f},{-.66351f,0,-.35750f},{-.66351f,0,.35750f}};
static const uint8_t sp_sea_side_of[SP_SEA_SIDES][3]={{0,11,5},{0,5,1},{0,1,7},{0,7,10},{0,10,11},{1,5,9},{5,11,4},{11,10,2},{10,7,6},{7,1,8},{3,9,4},{3,4,2},{3,2,6},{3,6,8},{3,8,9},{4,9,5},{2,4,11},{6,2,10},{8,6,7},{9,8,1}};
static float sp_sea_normal[SP_SEA_SIDES][3];
#define SP_SEA_INKS 64
static uint32_t sp_sea_ink[2][4][SP_SEA_INKS];   /* idle, working; hue; deep .. white, 0xRRGGBB */
#define SP_SEA_LIGHT_X (-.44f)      /* where the light comes from: the upper left, and a little from the front */
#define SP_SEA_LIGHT_Y (-.66f)
#define SP_SEA_LIGHT_Z .61f
static inline uint8_t sp_sea_byte(float v){return (uint8_t)(sp_clamp(v,0,1)*255.f+.5f);}
static inline void sp_sea_init(void){
 if(sp_sea)return;
 sp_sea=calloc(1,sizeof*sp_sea);assert(sp_sea);
 static const float at[7]={0,44,88,132,176,216,255};            /* powder blue (#B0E0E6) in the middle */
 static const float ink[7][3]={{104,160,196},{124,180,208},{148,202,220},{172,220,229},{194,232,236},{220,243,245},{250,254,255}};
 for(int l=0;l<256;l++){
  int k=0;while(k<5&&l>at[k+1])k++;
  const float f=(l-at[k])/(at[k+1]-at[k]);unsigned c[3];
  for(int q=0;q<8;q++){for(int n=0;n<3;n++)c[n]=(unsigned)fminf(ink[k][n]+(ink[k+1][n]-ink[k][n])*f+(n==1?.5f:1.f)*q,255);sp_sea_pal[q][l]=sp_pack_lcd(c[0],c[1],c[2]);}
 }
 for(int i=0;i<SP_SEA_EDGE;i++){const float z=(i+.5f)*(1.f/64),a=(2*z-1.9f)*(1.f/1.35f);sp_sea_cover[i]=sp_sea_byte(sp_smooth(z));sp_sea_lit[i]=sp_sea_byte(expf(-a*a));}
 for(int i=0;i<65;i++)sp_sea_ease[i]=sp_sea_byte(sp_smooth(i*(1.f/64)));
 for(int i=0;i<SP_DEEP_W;i++){const float x=(i*4-SPARKLES_W*.62f)*(1.f/210);sp_sea_sun_x[i]=sp_sea_byte(expf(-x*x));}
 for(int j=0;j<SP_DEEP_H;j++){const float y=(j*4+30)*(1.f/250);sp_sea_sun_y[j]=sp_sea_byte(expf(-y*y));}
 static const float shade[3]={92,140,200},hue[2][4][3]={{{186,222,248},{200,212,252},{172,230,242},{212,234,252}},{{255,220,150},{255,190,212},{208,194,255},{166,234,246}}};
 for(int w=0;w<2;w++)for(int h=0;h<4;h++)for(int i=0;i<SP_SEA_INKS;i++){
  const float l=i*(2.f/(SP_SEA_INKS-1));uint32_t v=0;
  for(int n=0;n<3;n++)v=v<<8|(uint32_t)(l<1?shade[n]+(hue[w][h][n]-shade[n])*l:hue[w][h][n]+(255-hue[w][h][n])*(l-1));
  sp_sea_ink[w][h][i]=v;
 }
 for(int f=0;f<SP_SEA_SIDES;f++){
  const float*a=sp_sea_corner[sp_sea_side_of[f][0]],*b=sp_sea_corner[sp_sea_side_of[f][1]],*c=sp_sea_corner[sp_sea_side_of[f][2]];
  const float u[3]={b[0]-a[0],b[1]-a[1],b[2]-a[2]},v[3]={c[0]-a[0],c[1]-a[1],c[2]-a[2]};float n[3]={u[1]*v[2]-u[2]*v[1],u[2]*v[0]-u[0]*v[2],u[0]*v[1]-u[1]*v[0]};
  const float k=(n[0]*a[0]+n[1]*a[1]+n[2]*a[2]<0?-1.f:1.f)/sqrtf(n[0]*n[0]+n[1]*n[1]+n[2]*n[2]);for(int j=0;j<3;j++)sp_sea_normal[f][j]=n[j]*k;
 }
}
/* ---- the waves ----
 * s: how far one has come, 0 = at the upper edge, 5.7 = at the lower one. Each has one of eight shapes. */
typedef struct {float y,amp,k,soft,top,deep,lit,p,q,r,dir;} sp_sea_wave;
static inline float sp_sea_y(float s){return SPARKLES_H*(.150f*expf(.36f*s)-.185f);}
static inline float sp_sea_come(float y){return logf((y*(1.f/SPARKLES_H)+.185f)*(1.f/.150f))*(1.f/.36f);}
#define SP_SEA_CALM .86f            /* how much of the light and shade on the waves shows: less is calmer */
static inline sp_sea_wave sp_sea_wave_at(int n,float t){
 const float roll=t*(1.f/SP_SEA_STEP),base=floorf(roll),s=n-1.5f+(roll-base),gap=SPARKLES_H*.150f*.36f*expf(.36f*s);
 const uint32_t id=(uint32_t)(n-(int)base)&7u;
 sp_sea_wave w={.y=sp_sea_y(s),.amp=2.5f+.150f*gap,.k=SP_SEA_TAU/(130.f*expf(.25f*s)),.soft=7+.15f*gap,.top=134-3*SP_SEA_CALM*s,.lit=(15+6.5f*s)*SP_SEA_CALM,
  .p=SP_SEA_TAU*sp_random(id*3+7),.q=SP_SEA_TAU*sp_random(id*3+8),.r=SP_SEA_TAU*sp_random(id*3+9),.dir=id&1?1.f:-1.f};
 w.deep=w.top-(24+8.5f*s)*SP_SEA_CALM;return w;
}
/* A sine along the columns, by turning a pointer: no sinf per cell. */
typedef struct {float s,c,ds,dc;} sp_sea_wheel;
static inline sp_sea_wheel sp_sea_wheel_at(float a,float step){return (sp_sea_wheel){sinf(a),cosf(a),sinf(step),cosf(step)};}
static inline float sp_sea_wheel_next(sp_sea_wheel*o){const float s=o->s;o->s=s*o->dc+o->c*o->ds;o->c=o->c*o->dc-s*o->ds;return s;}
/* Per column: where the crest is, in px, and how strongly it is lit there. */
static inline void sp_sea_crest(const sp_sea_wave*w,float t,float*at,float*lit){
 const float turn=SP_SEA_TURN*t,o=turn*w->dir,u=-.5f*SPARKLES_W*w->k,du=4*w->k;
 sp_sea_wheel a=sp_sea_wheel_at(u+8*o+w->p,du),b=sp_sea_wheel_at(.41f*u-4*o+w->r,.41f*du),c=sp_sea_wheel_at(1.9f*u-6*o+w->q,1.9f*du),d=sp_sea_wheel_at(.8f*u+4*turn+w->q,.8f*du);
 for(int i=0;i<SP_DEEP_W;i++){
  const float wide=sp_sea_wheel_next(&a),slow=sp_sea_wheel_next(&b);
  at[i]=w->y-w->amp*(wide*(1+.35f*slow)+.34f*sp_sea_wheel_next(&c));lit[i]=w->lit*(.62f+.38f*sp_sea_wheel_next(&d));
 }
}
/* The light of the water, far waves first, each over the ones behind it. In 1/16 levels until it is stored. */
static inline void sp_sea_water(float time){
 const float t=fmodf(time,SP_SEA_LOOP);float lit[2][SP_DEEP_W];
 sp_sea_wave w=sp_sea_wave_at(0,t);sp_sea_crest(&w,t,sp_sea->crest[0],lit[0]);
 for(int n=0;n<SP_SEA_WAVES;n++){
  const sp_sea_wave next=sp_sea_wave_at(n+1,t);const float*c=sp_sea->crest[n],*l=lit[n&1],*d=sp_sea->crest[n+1];sp_sea_crest(&next,t,sp_sea->crest[n+1],lit[~n&1]);
  const int top=(int)(w.top*16),drop=(int)((w.top-w.deep)*16),zs=(int)(2.f/w.soft*64*65536),glow=(int)(30*SP_SEA_CALM*16);const float soft=1.f/(2*w.soft);
  for(int i=0;i<SP_DEEP_W;i++){
   const float from=c[i]-w.soft,to=d[i]+next.soft,fall=1.1f*64/fmaxf(d[i]-c[i],16);
   const int j0=from<=0?0:(int)(from*.25f)+1,j1=to>=SPARKLES_H?SP_DEEP_H-1:(int)(to*.25f),shine=(int)(l[i]*16),sun=glow*sp_sea_sun_x[i];
   if(j0>j1)continue;
   int z=(int)((j0*4-from)*soft*(64*65536.f)),b=(int)((j0*4-c[i])*fall*65536.f);const int bs=(int)(4*fall*65536.f);
   uint8_t*g=sp_sea->grid+j0*SP_DEEP_W+i;
   for(int j=j0;j<=j1;j++,g+=SP_DEEP_W,z+=zs,b+=bs){
    const int e=z>>16,h=b<=0?0:b>=64<<16?64:b>>16;
    int v=top-((drop*sp_sea_ease[h])>>8)+((sun*sp_sea_sun_y[j])>>16);
    if(e<SP_SEA_EDGE)v+=(shine*sp_sea_lit[e])>>8;
    if(e<64){const int was=*g*16;v=was+(((v-was)*sp_sea_cover[e])>>8);}
    *g=(uint8_t)((v+8)>>4);
   }
  }
  w=next;
 }
}
/* What the wave drawn there does to a thing that floats at (x,y). */
static inline sp_sea_ride sp_sea_ride_at(float x,float y,float time){
 const float t=fmodf(time,SP_SEA_LOOP),u=sp_clamp(x*.25f,0,SP_DEEP_W-1.01f);const int i=(int)u;const float f=u-i;float from=0,to=0;int n=0;
 for(int k=0;k<=SP_SEA_WAVES;k++){const float*c=sp_sea->crest[k]+i;to=c[0]+(c[1]-c[0])*f;if(to>y&&k)break;from=to;n=k;}
 const float a=sp_clamp((y-from)/fmaxf(to-from,8.f),0,1);
 return (sp_sea_ride){cosf(SP_SEA_TAU*a),sinf(SP_SEA_TAU*a),-SP_SEA_TAU*(a+n-floorf(t*(1.f/SP_SEA_STEP))),sp_sea_come(sp_clamp(y,0,SPARKLES_H))};
}
/* The waves on the panel, row by row in internal RAM. mix < 256: over what is there (a swipe to this style). */
static inline void sp_sea_compose(uint16_t*out,unsigned stride,unsigned mix){
 static uint16_t row[SPARKLES_W];
 for(int y=0;y<SPARKLES_H;y++){
  const int f=y&3;const uint8_t*a=sp_sea->grid+(y>>2)*SP_DEEP_W,*b=a+SP_DEEP_W;const uint16_t*p0=sp_sea_pal[sp_sea_dither[f][0]],*p1=sp_sea_pal[sp_sea_dither[f][1]],*p2=sp_sea_pal[sp_sea_dither[f][2]],*p3=sp_sea_pal[sp_sea_dither[f][3]];
  int left=a[0]*(4-f)+b[0]*f;uint16_t*r=row;
  for(int i=1;i<SP_DEEP_W;i++,r+=4){                                   /* smoothly from one grid corner to the next */
   const int right=a[i]*(4-f)+b[i]*f,step=right-left;int v=left*4+8;
   r[0]=p0[v>>4];v+=step;r[1]=p1[v>>4];v+=step;r[2]=p2[v>>4];v+=step;r[3]=p3[v>>4];left=right;
  }
  sp_put_row(out+(size_t)y*stride,row,mix);
 }
}
/* ---- a crystal ---- */
/* ink (0xRRGGBB) over a pixel that was stored with dither step q; a: 0..256. */
static inline __attribute__((always_inline)) void sp_sea_mix(uint16_t*p,int q,uint32_t ink,int a){
 const int v=*p;int r=(v>>11<<3)+4-q,g=((v>>5&63)<<2)+2-(q>>1),b=((v&31)<<3)+4-q;
 r+=((((int)(ink>>16)-r)*a+128)>>8)+q;g+=((((int)(ink>>8&255)-g)*a+128)>>8)+(q>>1);b+=((((int)(ink&255)-b)*a+128)>>8)+q;
 *p=sp_pack_lcd((unsigned)(r>255?255:r),(unsigned)(g>255?255:g),(unsigned)(b>255?255:b));
}
/* One side: the triangle a b c in px, its light l (0 deep .. 1 white), `slope` more per px toward the light, brighter
 * along its edges. near: on our side; the ones behind also draw the thin blue rim that sets a crystal off the water. */
static inline __attribute__((always_inline)) void sp_sea_side(uint16_t*out,unsigned stride,const float*const p[3],const uint32_t*ink,float l,float slope,float alpha,bool near){
 const float margin=near?.75f:2.2f,mx=(p[0][0]+p[1][0]+p[2][0])*(1.f/3),my=(p[0][1]+p[1][1]+p[2][1])*(1.f/3);
 float ex[3],ey[3],e0[3],in[3];int step[3],lift[3];
 for(int e=0;e<3;e++){                                                  /* px inside each edge */
  const float*a=p[e],*b=p[e==2?0:e+1],*c=p[e?e-1:2];float nx=b[1]-a[1],ny=a[0]-b[0],k=1.f/fmaxf(sqrtf(nx*nx+ny*ny),.01f);
  if(nx*(c[0]-a[0])+ny*(c[1]-a[1])<0)k=-k;
  ex[e]=nx*k;ey[e]=ny*k;e0[e]=-(ex[e]*a[0]+ey[e]*a[1]);in[e]=fabsf(ex[e])<1e-3f?0:1.f/ex[e];step[e]=(int)(ex[e]*65536);
  lift[e]=(int)((.26f-.24f*(ex[e]*SP_SEA_LIGHT_X+ey[e]*SP_SEA_LIGHT_Y))*(SP_SEA_INKS-1)*256);
 }
 const float top=fminf(p[0][1],fminf(p[1][1],p[2][1]))-margin,low=fmaxf(p[0][1],fmaxf(p[1][1],p[2][1]))+margin;
 /* No farther out than the corners: past the tip of a side seen from its edge the margin would run on as a hair. */
 const float left=fmaxf(fminf(p[0][0],fminf(p[1][0],p[2][0]))-margin,.5f),right=fminf(fmaxf(p[0][0],fmaxf(p[1][0],p[2][0]))+margin,SPARKLES_W-.5f);
 const int y0=top<0?0:(int)top,y1=low>SPARKLES_H-1?SPARKLES_H-1:(int)low,A=(int)(alpha*256),ls=(int)(SP_SEA_LIGHT_X*slope*(SP_SEA_INKS-1)*65536);
 for(int y=y0;y<=y1;y++){
  const float Y=y+.5f;float from=left,to=right;bool none=false;
  for(int e=0;e<3;e++){
   const float base=ey[e]*Y+e0[e]+margin;
   if(in[e]==0)none|=base<0;else{const float x=-base*in[e];if(ex[e]>0)from=fmaxf(from,x);else to=fminf(to,x);}
  }
  if(none||from>to)continue;
  int x0=(int)(from+.5f),x1=(int)(to-.5f);if(x0>x1)continue;
  const float X=x0+.5f;int d0=(int)((ex[0]*X+ey[0]*Y+e0[0])*65536),d1=(int)((ex[1]*X+ey[1]*Y+e0[1])*65536),d2=(int)((ex[2]*X+ey[2]*Y+e0[2])*65536);
  int L=(int)((l+((X-mx)*SP_SEA_LIGHT_X+(Y-my)*SP_SEA_LIGHT_Y)*slope)*(SP_SEA_INKS-1)*65536);
  uint16_t*o=out+(size_t)y*stride;const uint8_t*q=sp_sea_dither[y&3];
  for(int x=x0;x<=x1;x++,d0+=step[0],d1+=step[1],d2+=step[2],L+=ls){
   int d=d0,e=0;if(d1<d){d=d1;e=1;}if(d2<d){d=d2;e=2;}
   int i=L>>16,c=256;
   if(near){
    if(d<104858){const int w=104858-d;i+=((w>65536?65536:w)>>8)*lift[e]>>16;if(d<16384){c=(d+49152)>>8;if(c<=0)continue;}}
   }else if(d<0){c=((d+144179)>>8)*51>>8;if(c>0)sp_sea_mix(o+x,q[x&3],0x6898D0,c*A>>8);continue;}
   sp_sea_mix(o+x,q[x&3],ink[i<0?0:i>SP_SEA_INKS-1?SP_SEA_INKS-1:i],c*A>>8);
  }
 }
}
/* A round flash of white: strongest in the middle, nothing left at r px. */
static inline void sp_sea_flash(uint16_t*out,unsigned stride,float cx,float cy,float r,float a){
 const int A=(int)(sp_clamp(a,0,1)*256);if(A<6)return;
 const float in=256.f/(r*r),seen=r*r*(1-cbrtf(2.f/A)),e=sqrtf(seen);      /* only as far out as it still changes a pixel */
 const int y0=cy-e<0?0:(int)(cy-e),y1=cy+e>SPARKLES_H-1?SPARKLES_H-1:(int)(cy+e);
 for(int y=y0;y<=y1;y++){
  const float dy=y+.5f-cy,w=r*r-dy*dy,h=seen-dy*dy;if(h<=0)continue;
  const float half=sqrtf(h);const int x0=cx-half<0?0:(int)(cx-half),x1=cx+half>SPARKLES_W-1?SPARKLES_W-1:(int)(cx+half);uint16_t*o=out+(size_t)y*stride;const uint8_t*q=sp_sea_dither[y&3];
  float dx=x0+.5f-cx;
  for(int x=x0;x<=x1;x++,dx+=1){const int k=(int)((w-dx*dx)*in);if(k<=0)continue;const int c=((k*k>>8)*k>>8)*A>>8;if(c>1)sp_sea_mix(o+x,q[x&3],0xffffff,c);}
 }
}
static inline float sp_sea_blink(uint32_t k,float turn,int slow,int more){return .5f+.5f*sinf(turn*(slow+(int)(more*sp_random(k)))+SP_SEA_TAU*sp_random(k+1));}
static inline float sp_sea_pow10(float x){const float a=x*x,b=a*a;return b*b*a;}
static inline void sp_sea_crystal(const sp_sea_spark*o,float time,uint16_t*out,unsigned stride){
 const uint32_t k=o->key;const float turn=SP_SEA_TURN*fmodf(time,SP_SEA_LOOP),dir=k&1?1:-1,size=o->size,amp=o->amp;
 /* lean: over to one side and back with each wave; nod; spin: half a turn with each wave, and slowly on its own */
 const float lean=.5f*(sp_random(k+41)-.5f)+dir*.80f*o->w.slope,nod=.45f*o->w.h+.22f*sinf(4*turn+SP_SEA_TAU*sp_random(k+44)),spin=SP_SEA_TAU*sp_random(k+42)+dir*(.5f*o->w.turn+4*turn);
 const float cl=cosf(lean),sl=sinf(lean),cn=cosf(nod),sn=sinf(nod),cs=cosf(spin),ss=sinf(spin);
 const float m[3][3]={{cl*cs-sl*sn*ss,-sl*cn,cl*ss+sl*sn*cs},{sl*cs+cl*sn*ss,cl*cn,sl*ss-cl*sn*cs},{-cn*ss,sn,cn*cs}};
 float v[12][2],face[12];                                               /* the corners on the panel; how far each faces the light */
 for(int i=0;i<12;i++){
  const float*c=sp_sea_corner[i],x=m[0][0]*c[0]+m[0][1]*c[1]+m[0][2]*c[2],y=m[1][0]*c[0]+m[1][1]*c[1]+m[1][2]*c[2],z=m[2][0]*c[0]+m[2][1]*c[1]+m[2][2]*c[2];
  v[i][0]=o->x+x*size;v[i][1]=o->y+y*size;face[i]=-.245f*x-.368f*y+.897f*z;
 }
 uint32_t own[4][SP_SEA_INKS];const uint32_t(*ink)[SP_SEA_INKS]=sp_sea_ink[o->work>.99f];
 if(o->work>.01f&&o->work<=.99f){                                       /* on its way from pale to coloured */
  const unsigned w=(unsigned)(o->work*256);
  for(int h=0;h<4;h++)for(int i=0;i<SP_SEA_INKS;i++){const uint32_t a=sp_sea_ink[0][h][i],b=sp_sea_ink[1][h][i];own[h][i]=((((a&0xff00ff)*(256-w)+(b&0xff00ff)*w)>>8)&0xff00ff)|((((a&0xff00)*(256-w)+(b&0xff00)*w)>>8)&0xff00);}
  ink=(const uint32_t(*)[SP_SEA_INKS])own;
 }
 const float slope=.50f/fmaxf(size,4.f);float bx[SP_SEA_SIDES],by[SP_SEA_SIDES],ba[SP_SEA_SIDES];int flashes=0;
 for(int near=0;near<2;near++)for(int f=0;f<SP_SEA_SIDES;f++){
  const float*n=sp_sea_normal[f],z=m[2][0]*n[0]+m[2][1]*n[1]+m[2][2]*n[2];if((z>0)!=(near==1))continue;
  const uint8_t*c=sp_sea_side_of[f];const float*const p[3]={v[c[0]],v[c[1]],v[c[2]]};const uint32_t*tint=ink[(f+(f>>2))&3];
  if(!near){sp_sea_side(out,stride,p,tint,.44f,slope,.90f*amp,false);continue;}
  const float x=m[0][0]*n[0]+m[0][1]*n[1]+m[0][2]*n[2],y=m[1][0]*n[0]+m[1][1]*n[1]+m[1][2]*n[2],mirror=fmaxf(-.245f*x-.368f*y+.897f*z,0);
  const float flash=fmaxf(fmaxf(sp_sea_pow10(mirror),.70f*sp_sea_pow10(sp_sea_blink(k+600+(uint32_t)f*5,turn,14,16))),.85f*o->flash);   /* as a mirror, or by itself */
  sp_sea_side(out,stride,p,tint,.40f+.26f*(x*SP_SEA_LIGHT_X+y*SP_SEA_LIGHT_Y+z*SP_SEA_LIGHT_Z)+.62f*flash,slope,(.80f+.20f*flash)*amp,true);
  if(flash>.12f){bx[flashes]=(p[0][0]+p[1][0]+p[2][0])*(1.f/3);by[flashes]=(p[0][1]+p[1][1]+p[2][1])*(1.f/3);ba[flashes++]=(flash-.12f)*.88f;}
 }
 for(int i=0;i<flashes;i++)sp_sea_flash(out,stride,bx[i],by[i],size*.86f,ba[i]*amp);
 for(int i=0;i<12;i++){                                                 /* the corners glint, each at its own times */
  const float a=sp_sea_blink(k+700+(uint32_t)i*5,turn,18,18),on=sp_smooth((face[i]-.15f)*2.2f)*a*a*a*a*a;if(on<.06f)continue;
  sp_sea_flash(out,stride,v[i][0],v[i][1],1.6f+size*.07f*on,1.5f*on*amp);sp_sea_flash(out,stride,v[i][0],v[i][1],size*.36f*(.5f+.5f*on)+1,.85f*on*amp);
 }
}
/* The water round a crystal, on the grid: a little darker, so it stands out, and lit close by. */
static inline void sp_sea_lay(const sp_sea_spark*o){
 const float far=2.f*o->size,in=1.f/(far*far);const int dark=(int)(.26f*o->amp*256),light=(int)((.50f+.30f*o->flash)*o->amp*256);
 int i0=(int)((o->x-far)*.25f),i1=(int)((o->x+far)*.25f)+1,j0=(int)((o->y-far)*.25f),j1=(int)((o->y+far)*.25f)+1;
 i0=i0<0?0:i0;j0=j0<0?0:j0;i1=i1>SP_DEEP_W-1?SP_DEEP_W-1:i1;j1=j1>SP_DEEP_H-1?SP_DEEP_H-1:j1;
 for(int j=j0;j<=j1;j++){
  uint8_t*g=sp_sea->grid+j*SP_DEEP_W;const float dy=j*4-o->y;
  for(int i=i0;i<=i1;i++){
   const float dx=i*4-o->x;const int q=256-(int)((dx*dx+dy*dy)*in*256);if(q<=0)continue;
   int v=g[i];v-=((v*dark>>8)*(q*q>>8))>>8;const int k=q-60;if(k>0){const int c=k*334>>8;v+=((255-v)*((c*c>>8)*c>>8)*light)>>16;}
   g[i]=(uint8_t)v;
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
 const float own=sp_random(b->key+4);return (17.5f+2*own+(11.5f+.6f*own)*b->work)*sp_sea_crowd*(.30f+.70f*sp_smooth((now-b->born)*(1.f/1.8f)));
}
static inline float sp_sea_near(float deep){return .86f+.06f*deep;}
static inline float sp_sea_heave(float h,float work){return 1+(h>0?(.15f+.21f*work)*h:.20f*h);}   /* a crest makes it larger, a hollow smaller */
static inline bool sp_sea_taken(unsigned press){for(unsigned i=0;i<sp_sea_n;i++)if(sp_sea->star[i].grip==press+1)return true;return false;}
/* What a finger made, let go: it stays on the water and comes slowly toward us with it. */
static inline void sp_sea_drift(sp_own*o,float now,float dt){
 const float go=sp_smooth(o->loose*(1.f/.9f)),ph=sp_random(o->k+3)*SP_SEA_TAU;
 o->x+=cosf(now*(.8f+.6f*sp_random(o->k+5))+ph)*7.f*go*dt;o->y+=(4.f+4.f*sp_random(o->k+6))*go*dt;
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
 for(unsigned j=fresh?s->press_n:sp_sea_looked>oldest?sp_sea_looked:oldest;j<s->press_n;j++){   /* a new press on one, where the page last drew it, takes it */
  const sp_press*p=&s->press[j%SP_PRESSES];sp_sea_star*hit=NULL;float best=22.f;                /* px outside it: a fingertip is wide */
  for(unsigned i=0;i<sp_sea_n;i++){sp_sea_star*b=&sp_sea->star[i];const float dx=b->sx-p->x,dy=b->sy-p->y,d=sqrtf(dx*dx+dy*dy)-b->sr*.8f;if(b->gone<0&&b->sr>0&&d<best){best=d;hit=b;}}
  if(hit)hit->grip=j+1;
 }
 sp_sea_looked=s->press_n;
 unsigned keep=0;
 for(unsigned i=0;i<sp_sea_n;i++){
  sp_sea_star b=sp_sea->star[i];
  if(b.gone>=0){b.gone+=dt;if(b.gone>=SP_SEA_GONE||fresh)continue;}
  if(fresh||b.grip<=oldest||b.gone>=0)b.grip=0;
  if(fresh)b.ox=b.oy=b.swell=0;
  const sp_press*p=b.grip?&s->press[(b.grip-1)%SP_PRESSES]:NULL;const bool down=p&&p->up<0;
  const float big=p&&(down||now-p->born<1.1f)?1.f:0.f;                 /* a tap grows it for a moment */
  b.swell+=big>b.swell?fminf((big-b.swell)*4.f,.9f)*dt:(big-b.swell)*(1-expf(-dt*1.7f));
  const float r=b.sr>0?b.sr:sp_sea_size(&b,now);float x=0,y=0,pace=.9f;   /* back to its place, slowly */
  if(down){
   const float age=now-p->born;x=p->x;y=p->y-(r*.9f+SP_OWN_ABOVE)*sp_smooth(age);sp_own_aside(&x,&y,r+4);
   x=sp_clamp(x,r,SPARKLES_W-r)-b.x;y-=b.y;pace=11.f*sp_smooth(age*1.4f);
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
 const float side=sinf(8*SP_SEA_TURN*fmodf(time,SP_SEA_LOOP)+*y*.013f);*x+=(3+w->deep)*side*much;*y-=(3+2*w->deep)*w->h*much;
}
/* Every sparkle of the frame, noted down for sp_sea_crystals; the water round them. */
static inline void sp_sea_sparkles(const sparkles_state*s,float now){
 sp_sea_spark_n=0;
 sp_sea_sessions(s,now);sp_own_step(s,now,sp_sea_taken,sp_sea_drift);
 for(unsigned i=0;i<sp_sea_n;i++){
  sp_sea_star*b=&sp_sea->star[i];const float still=1-b->swell,k=(now-b->kick-.35f)*(1.f/.35f);
  sp_sea_spark o={.key=b->key,.x=b->x+b->ox,.y=b->y+b->oy,.work=b->work,.amp=sp_smooth((now-b->born)*(1.f/.9f)),.flash=expf(-k*k)};
  o.w=sp_sea_ride_at(o.x,o.y,now);const float r=sp_sea_size(b,now)*sp_sea_near(o.w.deep);
  o.size=r*sp_sea_heave(o.w.h,b->work);o.size+=(sp_clamp(r*1.6f,26.f,42.f)-o.size)*b->swell;
  sp_sea_bob(&o.x,&o.y,&o.w,now,still);                                 /* in the hand it does not bob */
  b->sx=o.x;b->sy=o.y;b->sr=o.size;
  if(b->gone>=0){const float u=b->gone*(1.f/SP_SEA_GONE);o.size*=1+.45f*u;o.amp*=(1-u)*(1-u);o.flash=fmaxf(o.flash,1-u);}
  sp_sea_put(&o);
 }
 for(unsigned i=0;i<sp_own_n;i++){
  const sp_own*o=&sp_owns[i];const float go=sp_smooth(o->loose);
  sp_sea_spark p={.key=o->k,.x=o->x,.y=o->y,.work=.5f,.amp=sp_own_alpha(o)};
  p.w=sp_sea_ride_at(p.x,p.y,now);p.size=(3+.60f*o->r)*(1+(sp_sea_heave(p.w.h,.5f)-1)*go);
  sp_sea_bob(&p.x,&p.y,&p.w,now,go);sp_sea_put(&p);
 }
 for(int i=0;i<sp_sea_spark_n;i++)sp_sea_lay(&sp_sea->spark[i]);
}
/* The crystals on the picture. mix as in sp_sea_compose. */
static inline void sp_sea_crystals(uint16_t*out,unsigned stride,unsigned mix,float now){
 for(int i=0;i<sp_sea_spark_n;i++){sp_sea_spark o=sp_sea->spark[i];o.amp*=mix*(1.f/256);sp_sea_crystal(&o,now,out,stride);}
}
