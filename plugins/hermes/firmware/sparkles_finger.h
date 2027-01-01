#pragma once
/* What a finger makes on the water: bubbles in Deep, sparkles in Sea. Included by sparkles.h only.
 * Never one alone, never two alike, and all of them moving:
 *   tap  = 3 to 6 come out round the fingertip within a quarter of a second, each going its own way
 *   hold = then one more every 0.12 to 0.25 s for as long as the finger stays, each away from the fingertip at once; now
 *          and then a clearly larger one
 *   drag = more of them along the finger's way, as far apart as they are large
 *   on a session's own = that one goes with the finger (the styles), and a few small ones come out round it
 * Sizes: about a third small (radius 5 to 8 px), under half medium (9 to 16), the rest large (17 to 28); of a tap the
 * largest is at least 2.5 times the smallest. Forms: each its own of SP_OWN_FORMS, never one of the two before it; Deep
 * draws it as the outline, Sea as the rays. Each grows in from a third of its size and fades out smaller, moves from the
 * moment it comes and then drifts as the style wants it (the drift function): SP_OWN_LIFE seconds after it came at the
 * latest it is gone, so the sessions stay countable.
 * Cost: together never more area (r*r) than SP_OWN_AREA, three quarters of what the worst case drew when a hold was one
 * bubble (one full grown at the finger and 39 small ones on its way), as outlines and rays cost more a pixel; more, and
 * all are drawn that much smaller. For a new one the oldest go faster and fade out; none is ever refused: on a full list
 * the least to be seen makes room.
 * They move by the time that passed, not by the frame. A touch too short for a frame counts as well: presses are kept
 * with the touch samples (sparkles_advance). */
#define SP_OWN_MAX 40
#define SP_OWN_AREA (.75f*(54.f*54.f+39*11.5f*11.5f))   /* px^2 */
#define SP_OWN_FORMS 7
#define SP_OWN_LIFE 4.2f    /* seconds from its birth until it is gone, at the latest */
#define SP_OWN_FADE 1.2f    /* the last of them */
#define SP_OWN_HURRY .6f    /* or this, when it makes room for a new one */
#define SP_OWN_BURST .25f   /* seconds in which a tap's come */
#define SP_OWN_ABOVE 28.f   /* px: a session's in the hand stands this far above the fingertip (the styles) */
/* x,y: its centre; r: its radius now, full: grown; age: seconds since it came, <0: it comes that much later; gone: 0..1
 * faded, by `fade` a second; vx,vy: the push it came with, px/s; k: its own traits, the low 3 bits its form. */
typedef struct {float x,y,r,full,age,gone,fade,vx,vy;uint32_t k;} sp_own;
static sp_own sp_owns[SP_OWN_MAX];   /* oldest first */
static unsigned sp_own_n,sp_own_looked;   /* looked: this many presses have been dealt with */
static float sp_own_time=-1;
/* The newest press's stream: where and when the last one came (x,y,at) and how large (r); the next one's size (nr) and
 * seconds after it (next); since how many no large one came (big); which press it is, its number + 1 (0: none); few: it
 * holds a session's, so only small ones come, and only along its way. */
static struct {float x,y,at,r,nr,next;unsigned big,press;bool few;} sp_own_way;
static uint32_t sp_own_seed;
static float sp_own_fall=-1;   /* which way the style's drift goes: -1 up (Deep), 0 none (Sea); pushes are turned to it */
/* The clock was set back by this much (sp_follow). */
static inline void sp_own_back(float by){if(sp_own_time>=0)sp_own_time-=by;sp_own_way.at-=by;}
static inline float sp_own_alpha(const sp_own*o){return o->age<=0?0:sp_smooth((o->age+.06f)*(1.f/.5f))*(1-sp_smooth(o->gone*1.12f));}   /* (out a little before it is gone) */
/* Large ones have room made for them; small ones make room. */
static inline bool sp_own_large(const sp_own*o){return o->r>=22.f;}
/* Above the finger; where there is no room above, beside it. */
static inline void sp_own_aside(float*x,float*y,float low){
 if(*y<low){*x+=(*x>SPARKLES_W*.5f?-1.f:1.f)*sp_clamp((low-*y)*1.3f,0,96.f);*y=low;}
}
/* A radius: about a third small, under half medium, the rest large. */
static inline float sp_own_pick(uint32_t h){const float q=sp_random(h),u=sp_random(h+1);return q<.34f?5+3*u:q<.84f?9+7*u:17+11*u;}
/* The oldest go faster while there are too many, or too much of them. */
static inline void sp_own_room(void){
 float area=0;unsigned n=0;
 for(unsigned i=0;i<sp_own_n;i++)if(sp_owns[i].fade<1/SP_OWN_HURRY){area+=sp_owns[i].full*sp_owns[i].full;n++;}
 for(unsigned i=0;i<sp_own_n&&(n>SP_OWN_MAX-16||area>SP_OWN_AREA*.75f);i++){
  sp_own*o=&sp_owns[i];if(o->fade>=1/SP_OWN_HURRY||o->age<=0)continue;
  o->fade=1/SP_OWN_HURRY;area-=o->full*o->full;n--;
 }
}
/* t seconds on: the push it came with dies away, it grows in, fades and drifts. false: it is gone. */
static inline bool sp_own_move(sp_own*o,float now,float t,void(*drift)(sp_own*o,float now,float dt)){
 const float slow=expf(-2.2f*t),go=(1-slow)*(1.f/2.2f);
 o->x+=o->vx*go;o->y+=o->vy*go;o->vx*=slow;o->vy*=slow;
 if(o->fade==0&&o->age>=SP_OWN_LIFE-SP_OWN_FADE-.9f*sp_random(o->k+30))o->fade=1/SP_OWN_FADE;
 o->gone+=o->fade*t;if(o->gone>=1)return false;
 o->r=o->full*(.3f+.7f*sp_smooth(o->age*(1.f/.8f)))*(1-.5f*sp_smooth(o->gone));
 drift(o,now,t);
 return o->y>=-1.6f*o->r;
}
/* A new one, `age` seconds old (<0: it comes that much later), pushed off at vx,vy. Never refused: on a full list the
 * least to be seen makes room. */
static inline sp_own*sp_own_add(float x,float y,float age,float full,float vx,float vy,uint32_t h){
 static unsigned last[2]={SP_OWN_FORMS,SP_OWN_FORMS};
 if(sp_own_n>=SP_OWN_MAX){
  unsigned i=0;float least=9;                                              /* the least to be seen gives up its place, never one just come */
  for(unsigned j=0;j<sp_own_n;j++){const sp_own*o=&sp_owns[j];const float seen=sp_own_alpha(o)+(o->age>0&&o->age<.4f?2:0);if(seen<least){least=seen;i=j;}}
  sp_own_n--;memmove(&sp_owns[i],&sp_owns[i+1],(sp_own_n-i)*sizeof*sp_owns);
 }
 unsigned form=0;for(unsigned pick=sp_hash(h+7)%(SP_OWN_FORMS-2);;form++)if(form!=last[0]&&form!=last[1]&&!pick--)break;
 last[1]=last[0];last[0]=form;
 if(sp_own_fall!=0){const float v=sqrtf(vx*vx+vy*vy),a=.62f*atan2f(vx,vy*sp_own_fall);vx=v*sinf(a);vy=v*cosf(a)*sp_own_fall;}   /* turned to the drift's way, mostly */
 sp_own*o=&sp_owns[sp_own_n++];
 *o=(sp_own){.x=x,.y=y,.r=.3f*full,.full=full,.age=age,.vx=vx,.vy=vy,.k=(sp_hash(h)&~7u)|form};
 sp_own_room();
 return o;
}
/* A tap's: 3 to 6 round the fingertip (few: 3 small ones), one small and one large among them. Returns when the last comes. */
static inline float sp_own_burst(const sp_press*p,float now,bool few,void(*drift)(sp_own*o,float now,float dt)){
 const uint32_t h0=sp_hash(++sp_own_seed*0x9e3779b9u);
 const unsigned n=few?3:3+sp_hash(h0)%4,small=sp_hash(h0+1)%n,large=(small+1+sp_hash(h0+2)%(n-1))%n,slot=sp_hash(h0+3)%n;
 const float turn=6.2831853f*sp_random(h0+4);float last=p->born;
 for(unsigned i=0;i<n;i++){
  const uint32_t h=sp_hash(h0+977u*(i+1));const float u=sp_random(h+2),r=few||i==small?5+(few?3:2)*u:i==large?19+9*u:sp_own_pick(h);
  const float a=turn+6.2831853f*(i+.3f*sp_random(h+3)-.15f)/n,d=.8f*r+10+8*sp_random(h+4),v=35+35*sp_random(h+5);
  const unsigned order=(i*7+slot)%n;const float at=p->born+(order?SP_OWN_BURST*(order+.7f*sp_random(h+6))/n:0);last=fmaxf(last,at);   /* in no order round the finger */
  sp_own*o=sp_own_add(p->x+cosf(a)*d,p->y+sinf(a)*d,now-at,r,cosf(a)*v,sinf(a)*v-12,h);
  if(o->age>0&&!sp_own_move(o,now,o->age,drift))sp_own_n--;
 }
 return last;
}
/* The next of the stream, and its size: now and then a clearly larger one. */
static inline void sp_own_next(void){
 const uint32_t h=sp_hash(++sp_own_seed*0x85ebca6bu);
 sp_own_way.next=.12f+.13f*sp_random(h);sp_own_way.big++;
 if(sp_own_way.few)sp_own_way.nr=5+3*sp_random(h+2);
 else if(sp_own_way.big>=9||(sp_own_way.big>=4&&sp_random(h+1)<.3f)){sp_own_way.nr=28+6*sp_random(h+2);sp_own_way.big=0;}else sp_own_way.nr=sp_own_pick(h+3);
}
static inline void sp_own_start(const sp_press*p,unsigned press,float at,bool few){
 sp_own_way.x=p->x;sp_own_way.y=p->y;sp_own_way.at=at;sp_own_way.r=few?6:10;sp_own_way.big=0;sp_own_way.press=press+1;sp_own_way.few=few;sp_own_next();
}
/* While the newest press is down: one by the time, at the fingertip, or one by the way it went, where it went. */
static inline void sp_own_stream(const sparkles_state*s,float now,void(*drift)(sp_own*o,float now,float dt)){
 if(!s->press_n||sp_own_way.press!=s->press_n)return;
 const sp_press*p=&s->press[(s->press_n-1)%SP_PRESSES];const float end=p->up<0?now:p->up;
 for(int more=0;more<8;more++){
  const float dx=p->x-sp_own_way.x,dy=p->y-sp_own_way.y,far=sqrtf(dx*dx+dy*dy),gap=(sp_own_way.r+sp_own_way.nr)*1.1f+8;
  float at=sp_own_way.at+sp_own_way.next,x=p->x,y=p->y,a,v;const bool along=at>end||sp_own_way.few;
  const uint32_t h=sp_hash(++sp_own_seed*0xc2b2ae35u);const float r=sp_own_way.nr;
  if(along){                                                    /* the way: as far apart as they are large */
   at=sp_own_way.at+.06f;if(far<gap||at>end)break;
   x=sp_own_way.x+dx*gap/far+(sp_random(h)-.5f)*8;y=sp_own_way.y+dy*gap/far+(sp_random(h+1)-.5f)*8;a=6.2831853f*sp_random(h+2);v=15+25*sp_random(h+3);
  }else{                                                        /* the fingertip: up or aside, away from it at once */
   a=-1.5708f+(sp_own_fall?1.8f:3.8f)*(sp_random(h+2)-.5f);v=(sp_own_fall?30:50)+30*sp_random(h+3);const float d=.9f*r+12+4*sp_random(h+4);x+=cosf(a)*d;y=fmaxf(y+sinf(a)*d,.6f*r);
  }
  sp_own*o=sp_own_add(x,y,now-at,r,cosf(a)*v,sinf(a)*v,h);
  if(o->age>0&&!sp_own_move(o,now,o->age,drift))sp_own_n--;
  sp_own_way.at=at;if(along){sp_own_way.x=x;sp_own_way.y=y;}sp_own_way.r=r;sp_own_next();
 }
}
/* taken: this press has a session's own, so only a few small ones come there, and then small ones along its way (NULL:
 * never). */
static inline void sp_own_step(const sparkles_state*s,float now,float fall,bool(*taken)(unsigned press),void(*drift)(sp_own*o,float now,float dt)){
 sp_own_fall=fall;
 const unsigned oldest=s->press_n>SP_PRESSES?s->press_n-SP_PRESSES:0;
 if(sp_own_time<0||now<sp_own_time||now-sp_own_time>2.f||s->press_n<sp_own_looked){   /* the page just opened: only a finger that is still down counts */
  sp_own_n=0;sp_own_looked=s->press_n;sp_own_time=now;sp_own_way.press=0;
  const sp_press*p=s->press_n?&s->press[(s->press_n-1)%SP_PRESSES]:NULL;
  if(p&&p->up<0){if(now-p->born<SP_OWN_BURST)sp_own_looked--;else sp_own_start(p,s->press_n-1,now,taken&&taken(s->press_n-1));}   /* on with its stream */
 }
 const float dt=sp_clamp(now-sp_own_time,0,.25f);sp_own_time=now;
 unsigned keep=0;
 for(unsigned i=0;i<sp_own_n;i++){
  sp_own o=sp_owns[i];o.age+=dt;
  if(o.age>0&&!sp_own_move(&o,now,fminf(o.age,dt),drift))continue;
  sp_owns[keep++]=o;
 }
 sp_own_n=keep;
 for(unsigned j=sp_own_looked>oldest?sp_own_looked:oldest;j<s->press_n;j++){
  const sp_press*p=&s->press[j%SP_PRESSES];const bool few=taken&&taken(j);const float last=sp_own_burst(p,now,few,drift);
  if(j==s->press_n-1)sp_own_start(p,j,last,few);
 }
 sp_own_looked=s->press_n;
 sp_own_stream(s,now,drift);
 float area=0;for(unsigned i=0;i<sp_own_n;i++)if(sp_owns[i].age>0)area+=sp_owns[i].r*sp_owns[i].r;   /* what the old worst case drew, and not more */
 if(area>SP_OWN_AREA){const float f=sqrtf(SP_OWN_AREA/area)*.999f;for(unsigned i=0;i<sp_own_n;i++)sp_owns[i].r*=f;}
 const float ease=sp_clamp(dt*7.f,0,1);                                   /* clear of each other: the small and the new ones make room */
 for(unsigned i=0;i<sp_own_n;i++)for(unsigned j=i+1;j<sp_own_n;j++){
  sp_own*a=&sp_owns[i],*b=&sp_owns[j];if(a->age<=0||b->age<=0)continue;
  float dx=b->x-a->x,dy=b->y-a->y,d2=dx*dx+dy*dy;const float want=(a->r+b->r)*(fall?1.15f:.9f)+2;
  if(d2>=want*want)continue;
  if(d2<.25f){dx=a->k&8?1.f:-1.f;dy=0;d2=1;}
  const float d=sqrtf(d2),push=fminf((want-d)*ease,40*dt),A=a->r*a->r*fminf(a->age*2,1)+.01f,B=b->r*b->r*fminf(b->age*2,1)+.01f,part=B/(A+B);
  float nx=dx/d,ny=dy/d;if(fall){nx=dx<0?-1.f:1.f;ny=0;}                   /* bubbles go round each other: each rises at its own pace */
  a->x-=nx*push*part;a->y-=ny*push*part;b->x+=nx*push*(1-part);b->y+=ny*push*(1-part);
  const float meet=(b->vx-a->vx)*nx+(b->vy-a->vy)*ny;                      /* two that run into each other go off apart */
  if(meet<0){a->vx+=nx*meet;a->vy+=ny*meet;b->vx-=nx*meet;b->vy-=ny*meet;}
 }
 if(sp_own_way.press&&sp_own_way.press==s->press_n&&s->press[(s->press_n-1)%SP_PRESSES].up<0){   /* off a finger that stays */
  const sp_press*p=&s->press[(s->press_n-1)%SP_PRESSES];
  for(unsigned i=0;i<sp_own_n;i++){
   sp_own*o=&sp_owns[i];float dx=o->x-p->x,dy=o->y-p->y;const float want=o->r+12,d2=dx*dx+dy*dy;
   if(o->age<=0||d2>=want*want)continue;
   if(fall){dy=0;if(dx*dx<.25f)dx=o->k&8?1.f:-1.f;                         /* aside, where the drift takes it past the finger */
    if(dx>0?p->x+want>SPARKLES_W-o->r:p->x-want<o->r){dx=0;dy=fall;}}          /* no room aside: on its way */
   else if(d2<.25f)dy=-1.f;
   const float d=sqrtf(dx*dx+dy*dy),push=fminf(want-sqrtf(d2),90*dt)/d;o->x+=dx*push;o->y+=dy*push;
   const float lo=o->r*1.05f,hi=SPARKLES_W-lo,ex=o->x<lo?lo-o->x:o->x>hi?hi-o->x:0;   /* what the glass keeps from it goes up or down */
   if(ex!=0){o->x+=ex;o->y+=(o->y<p->y||(o->y==p->y&&fall<=0)?-1.f:1.f)*fabsf(ex);}
  }
 }
 for(unsigned i=0;i<sp_own_n;i++){                                         /* off an edge as off glass */
  sp_own*o=&sp_owns[i];const float lo=o->r*1.05f,hi=SPARKLES_W-lo,ex=o->x<lo?lo-o->x:o->x>hi?o->x-hi:0;
  if(ex>0&&!fall)o->y+=(o->k&8?1.f:-1.f)*ex;                              /* what is pushed against it slides along it */
  if(o->x<lo){o->x=lo;o->vx=fabsf(o->vx);}else if(o->x>hi){o->x=hi;o->vx=-fabsf(o->vx);}
  if(o->y>SPARKLES_H-o->r){o->y=SPARKLES_H-o->r;o->vy=-fabsf(o->vy);}
 }
}
