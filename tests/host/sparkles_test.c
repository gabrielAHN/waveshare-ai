#include <assert.h>
#include <math.h>
#include <stdio.h>
#include "sparkles.h"
/* The scene as a whole, in both styles: it moves by itself, a finger puts something on the water, and after it has gone
 * the water is as it would have been. */
static uint16_t a[SPARKLES_PIXELS],b[SPARKLES_PIXELS];
static unsigned changed(void){unsigned n=0;for(int i=0;i<SPARKLES_PIXELS;i++)n+=a[i]!=b[i];return n;}
int main(void) {
 for(int style=0;style<SP_STYLES;style++){
  sparkles_state s={.time=20,.style=style,.style_from=style};
  assert(sparkles_render_direct(&s,a,SPARKLES_PIXELS));
  for(int i=0;i<10;i++){sparkles_advance(&s,.05f,0,0,0);assert(sparkles_render_direct(&s,b,SPARKLES_PIXELS));}
  assert(changed()>1000);printf("style %d: 0.5 s changes %u pixels",style,changed());
  for(int i=0;i<30;i++){sparkles_advance(&s,.05f,.2f,-.1f,1);assert(sparkles_render_direct(&s,b,SPARKLES_PIXELS));}
  assert(sp_own_n>=6);sparkles_state bare=s;const unsigned own=sp_own_n;sp_own_n=0;assert(sparkles_render_direct(&bare,a,SPARKLES_PIXELS));   /* the same moment without what the finger made: several */
  assert(own>=6&&changed()>300);printf(", a finger %u\n",changed());
  for(int i=0;i<120;i++){sparkles_advance(&s,.05f,0,0,0);assert(sparkles_render_direct(&s,b,SPARKLES_PIXELS));}
  assert(s.strength<.001f&&sp_own_n==0);
  bare=(sparkles_state){.time=s.time,.style=style,.style_from=style};assert(sparkles_render_direct(&bare,a,SPARKLES_PIXELS)&&changed()==0);
 }
 puts("both styles move, take a finger and come back to rest: PASS");
 return 0;
}
