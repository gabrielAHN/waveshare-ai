#pragma once
/* What a finger makes on the water: bubbles in Deep, sparkles in Sea. Included by sparkles.h only.
 * All of it comes slowly, at the pace of the sessions' own:
 *   tap  = a small one, that still grows a little on its way
 *   hold = one swells out of the fingertip for as long as the finger stays; full-grown it lets go by itself and the
 *          next one starts
 *   drag = the one at the finger comes along, and small ones stay behind on its way, each growing where it was left
 * Let go, they drift as the style wants it (the drift function) and fade: SP_OWN_LIFE seconds later nothing is left, so
 * the sessions stay countable.
 * They move by the time that passed, not by the frame. A touch too short for a frame counts as well: presses are kept
 * with the touch samples (sparkles_advance). */
#define SP_OWN_MAX 40
#define SP_OWN_BIG 54.f     /* px: the radius of a full-grown one */
#define SP_OWN_GROW 3.4f    /* seconds until then */
#define SP_OWN_REST .6f     /* and until it lets go */
#define SP_OWN_LIFE 4.2f    /* seconds from letting go until it is gone */
#define SP_OWN_FADE 1.4f    /* the last of them */
#define SP_OWN_ABOVE 28.f   /* px: its lower edge stands this far above the touch, clear of the fingertip */
#define SP_OWN_GAP 38.f     /* px of the finger's way between two small ones, */
#define SP_OWN_PACE .12f    /* and at least this many seconds */
/* x,y: its centre; r: its radius, full: the one it still grows to once let go; age: seconds since it was born, <0: it
 * waits; loose: seconds since it was let go, <0: at the finger, by press number `press`; k: its own traits. */
typedef struct {float x,y,r,full,age,loose;unsigned press;uint32_t k;} sp_own;
static sp_own sp_owns[SP_OWN_MAX];   /* oldest first */
static unsigned sp_own_n,sp_own_looked;   /* looked: this many presses have been dealt with */
static float sp_own_time=-1;
static struct {float x,y,at;unsigned press;} sp_own_way;   /* where and when the last small one was left, and by which press */
/* The clock was set back by this much (sp_follow). */
static inline void sp_own_back(float by){if(sp_own_time>=0)sp_own_time-=by;sp_own_way.at-=by;}
/* The radius after this long at the finger: soon large enough to be seen, then slower and slower. */
static inline float sp_own_size(float held){float u=sp_clamp(held*(1.f/SP_OWN_GROW),0,1);return 4.f+(SP_OWN_BIG-4.f)*u*(1.5f-.5f*u*u);}
static inline float sp_own_alpha(const sp_own*o){
 return o->age<=0?0:sp_smooth(o->age*(1.f/.35f))*(1-sp_smooth((o->loose-(SP_OWN_LIFE-SP_OWN_FADE))*(1.f/SP_OWN_FADE)));
}
/* Large ones have room made for them; small ones make room. */
static inline bool sp_own_large(const sp_own*o){return o->loose<0||o->r>=18.f;}
/* Above the finger; where there is no room above, beside it. */
static inline void sp_own_aside(float*x,float*y,float low){
 if(*y<low){*x+=(*x>SPARKLES_W*.5f?-1.f:1.f)*sp_clamp((low-*y)*1.3f,0,96.f);*y=low;}
}
/* A new one, let go at once. When there is no place left: NULL, or (must) the place of the one that is gone next. */
static inline sp_own*sp_own_add(float x,float y,float age,float full,uint32_t seed,bool must){
 static uint32_t births;
 if(sp_own_n==SP_OWN_MAX){
  if(!must)return NULL;
  unsigned i=0;for(unsigned j=1;j<sp_own_n;j++)if(sp_owns[j].loose>sp_owns[i].loose)i=j;
  sp_own_n--;memmove(&sp_owns[i],&sp_owns[i+1],(sp_own_n-i)*sizeof*sp_owns);
 }
 sp_own*o=&sp_owns[sp_own_n++];
 *o=(sp_own){.x=x,.y=y,.r=1+(full-1)*(1-expf(-1.6f*fmaxf(age,0))),.full=full,.age=age,.loose=fmaxf(age,0),.k=sp_hash(seed+0x9e3779b9u*++births)};
 return o;
}
/* The one at the finger, for press number `press`, held for `held` seconds so far. */
static inline sp_own*sp_own_start(const sp_press*p,unsigned press,float held){
 sp_own*o=sp_own_add(p->x,p->y,held,0,press,true);
 o->r=sp_own_size(held);o->y-=o->r;o->loose=-1;o->press=press;return o;
}
static inline void sp_own_loosen(sp_own*o,float since){o->loose=since;o->full=fmaxf(o->r,13.f+5.f*sp_random(o->k+1));}
/* taken: this press has a session's bubble, so none of the finger's own swells there (NULL: never). */
static inline void sp_own_step(const sparkles_state*s,float now,bool(*taken)(unsigned press),void(*drift)(sp_own*o,float now,float dt)){
 const unsigned oldest=s->press_n>SP_PRESSES?s->press_n-SP_PRESSES:0;
 if(sp_own_time<0||now<sp_own_time||now-sp_own_time>2.f||s->press_n<sp_own_looked){   /* the page just opened: only a finger that is still down counts */
  sp_own_n=0;sp_own_looked=s->press_n;if(s->press_n&&s->press[(s->press_n-1)%SP_PRESSES].up<0)sp_own_looked--;
  sp_own_time=now;sp_own_way.press=0;
 }
 const float dt=sp_clamp(now-sp_own_time,0,.25f);sp_own_time=now;
 unsigned keep=0;const sp_press*again=NULL;unsigned again_press=0;
 for(unsigned i=0;i<sp_own_n;i++){
  sp_own o=sp_owns[i];o.age+=dt;
  if(o.age>=0&&o.loose<0){
   const sp_press*p=&s->press[o.press%SP_PRESSES];const bool down=o.press>=oldest&&p->up<0;
   if(down&&o.age<SP_OWN_GROW+SP_OWN_REST){
    o.r=sp_own_size(o.age);
    float x=p->x,y=p->y-SP_OWN_ABOVE*sp_smooth(o.age*(1.f/.6f))-o.r;sp_own_aside(&x,&y,o.r*.9f+4);
    x=sp_clamp(x,o.r*1.05f,SPARKLES_W-o.r*1.05f);
    const float f=1-expf(-dt*14.f);o.x+=(x-o.x)*f;o.y+=(y-o.y)*f;      /* a little behind a quick finger: it is water */
   }else{sp_own_loosen(&o,0);if(down){again=p;again_press=o.press;}}
  }else if(o.age>=0){
   o.loose+=dt;o.r+=(o.full-o.r)*(1-expf(-dt*1.6f));drift(&o,now,dt);
   if(o.loose>=SP_OWN_LIFE||o.y<-1.6f*o.r)continue;
  }
  sp_owns[keep++]=o;
 }
 sp_own_n=keep;
 if(again)sp_own_start(again,again_press,0);
 for(unsigned j=sp_own_looked>oldest?sp_own_looked:oldest;j<s->press_n;j++){
  const sp_press*p=&s->press[j%SP_PRESSES];const bool down=p->up<0;
  if(!(taken&&taken(j))){
   sp_own*o=sp_own_start(p,j,down?sp_clamp(now-p->born,0,.25f):sp_clamp(p->up-p->born,0,SP_OWN_GROW));
   if(!down)sp_own_loosen(o,sp_clamp(now-p->up,0,.25f));
  }
 }
 sp_own_looked=s->press_n;
 if(s->press_n&&s->press[(s->press_n-1)%SP_PRESSES].up<0){               /* a moving finger leaves small ones behind */
  const float x=(s->touch_x+1)*.5f*(SPARKLES_W-1),y=(s->touch_y+1)*.5f*(SPARKLES_H-1),dx=x-sp_own_way.x,dy=y-sp_own_way.y;
  const bool anew=sp_own_way.press!=s->press_n;
  if(anew||(dx*dx+dy*dy>=SP_OWN_GAP*SP_OWN_GAP&&now-sp_own_way.at>=SP_OWN_PACE)){
   sp_own_way.x=x;sp_own_way.y=y;sp_own_way.at=now;sp_own_way.press=s->press_n;
   const uint32_t h=sp_hash((uint32_t)(int32_t)(x*31.f+y*17.f));const float q=sp_random(h);
   if(!anew)sp_own_add(x+(sp_random(h+1)-.5f)*16.f,y+(sp_random(h+2)-.5f)*16.f,0,4.5f+7.f*q*q,h,false);
  }
 }
 const float ease=sp_clamp(dt*7.f,0,1);                                   /* clear of each other; the one at the finger stays */
 for(unsigned i=0;i<sp_own_n;i++)for(unsigned j=i+1;j<sp_own_n;j++){
  sp_own*a=&sp_owns[i],*b=&sp_owns[j];if(a->age<0||b->age<0)continue;
  float dx=b->x-a->x,dy=b->y-a->y,d2=dx*dx+dy*dy;const float want=(a->r+b->r)*1.15f+2;
  if(d2>=want*want)continue;
  if(d2<.25f){dx=a->k&1?1.f:-1.f;dy=0;d2=1;}
  const float d=sqrtf(d2),push=(want-d)*ease/d,A=a->loose<0?1e9f:a->r*a->r,B=b->loose<0?1e9f:b->r*b->r,part=B/(A+B);
  a->x-=dx*push*part;a->y-=dy*push*part;b->x+=dx*push*(1-part);b->y+=dy*push*(1-part);
 }
 for(unsigned i=0;i<sp_own_n;i++){sp_own*o=&sp_owns[i];o->x=sp_clamp(o->x,o->r*1.05f,SPARKLES_W-o->r*1.05f);}
}
