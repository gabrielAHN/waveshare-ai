#include <assert.h>
#include <stdio.h>
#include "home_render.h"
int main(void){
 home_ui s={.page=SPARKLES};uint16_t*a=malloc(SPARKLES_PIXELS*2),*b=malloc(SPARKLES_PIXELS*2);assert(a&&b);
 /* No session: the water moves, nothing is on it, in either style. */
 for(int style=0;style<SP_STYLES;style++){
  s.input.scene.style=s.input.scene.style_from=style;s.input.scene.time=style*100+15;assert(home_render(&s,a,SPARKLES_PIXELS));
  s.input.scene.time+=.5f;assert(home_render(&s,b,SPARKLES_PIXELS));assert(memcmp(a,b,SPARKLES_PIXELS*2));
  assert(style==SP_DEEP?sp_deep_sprite_n==0:sp_sea_spark_n==0);
 }
 assert(home_live_points(&s)==0);
 s.page=HOME;s.tile=0;s.input.scene.time=1;assert(home_render(&s,a,SPARKLES_PIXELS));s.input.scene.time=20;assert(home_render(&s,b,SPARKLES_PIXELS));assert(!memcmp(a,b,SPARKLES_PIXELS*2));
 unsigned changes=0;for(int y=104;y<258;y++)for(int x=55;x<312;x++)changes+=a[y*368+x]!=a[104*368+55];assert(changes>1000); /* the tile's icon is there */
 free(a);free(b);puts("Only water without sessions; Home is a still picture: PASS");}
