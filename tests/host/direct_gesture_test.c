#include <assert.h>
#include <stdio.h>
#include "direct_input.h"
int main(void){
 direct_input a={0};direct_sample(&a,1000000,0,0,0);
 direct_sample(&a,1010000,1,180,220);assert(a.scene.strength>0&&a.scene.strength<.15f);
 float first=a.scene.strength;
 direct_sample(&a,1110000,1,180,120);assert(a.scene.strength>first&&a.scene.strength<.8f);
 float strength=a.scene.strength;
 /* One press per contact: where the finger is, when it came down, when it left. */
 const sp_press*p=&a.scene.press[0];assert(a.scene.press_n==1&&fabsf(p->x-180)<1&&p->y<220&&p->y>=120&&fabsf(p->born-1.01f)<1e-4f&&p->up<0);
 direct_sample(&a,1310000,0,0,0);assert(a.scene.strength<strength&&a.scene.press_n==1&&fabsf(p->up-1.31f)<1e-4f);
 direct_sample(&a,1320000,1,10,400);p=&a.scene.press[1];assert(a.scene.press_n==2&&fabsf(p->x-10)<1&&fabsf(p->y-400)<1&&p->up<0); /* a new contact starts where it is */
 direct_sample(&a,1325000,0,0,0);
 for(int i=0;i<9;i++){direct_sample(&a,1330000+i*20000,1,30+i,300);direct_sample(&a,1340000+i*20000,0,0,0);}
 assert(a.scene.press_n==11&&fabsf(a.scene.press[(a.scene.press_n-1)%SP_PRESSES].y-300)<1);   /* only the last few are kept */
 puts("gradual touch onset, one press per contact, no jump to a new contact: PASS");
}
