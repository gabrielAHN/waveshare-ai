#include <assert.h>
#include <math.h>
#include <stdio.h>
#include "home_ui.h"
static int64_t now;
static void sample(home_ui *s,bool down,int x,int y){home_sample(s,now+=10000,down,x,y);}
int main(void){
 home_ui s={0};s.page=SPARKLES;s.session_off=false;
 /* Full scene routing, not only direct_input: no live session or network required. */
 sample(&s,true,1,1);
 float prior_x=s.input.scene.touch_x;
 for(int x=2;x<368;x++){
  sample(&s,true,x,100);
  assert(s.page==SPARKLES&&s.input.down);
  assert(s.input.scene.touch_x>prior_x);prior_x=s.input.scene.touch_x;
 }
 assert(s.input.scene.strength>.99f);
 /* Reverse and vertical swipes remain continuous rather than waiting for UP. */
 for(int x=366;x>=0;x--){sample(&s,true,x,100);assert(s.input.scene.touch_x<prior_x);prior_x=s.input.scene.touch_x;}
 for(int y=101;y<448;y++){sample(&s,true,180,y);assert(s.input.down&&s.page==SPARKLES);}
 const sp_press*p=s.input.scene.press;assert(s.input.scene.touch_y==1&&s.input.scene.press_n==1&&p[0].up<0);   /* one press all the way */
 float tail=s.input.scene.strength;
 sample(&s,false,0,0);assert(!s.input.down&&s.input.scene.strength<tail&&s.input.scene.touch_y==1&&p[0].up>p[0].born);
 /* UP from the bottom edge is the swipe back to Home: the water has the finger until then, and not any more after. */
 sample(&s,true,180,440);assert(s.input.down&&s.input.scene.press_n==2);sample(&s,true,184,224);
 assert(!s.input.down&&s.input.scene.press_n==2);
 sample(&s,false,184,224);
 assert(s.page==HOME&&!s.input.down&&s.input.scene.press_n==2);
 /* A new normal touch does not bridge old coordinates. */
 s.page=SPARKLES;sample(&s,true,350,50);assert(s.input.scene.press_n==3&&fabsf(p[2].x-350)<1&&fabsf(p[2].y-50)<1);
 puts("continuous full-screen drag/reverse/vertical routing and bottom Home: PASS");
}
