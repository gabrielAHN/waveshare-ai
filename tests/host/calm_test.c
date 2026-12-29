#include <assert.h>
#include <stdio.h>
#include "home_render.h"
int main(void){
 home_ui s={.page=SPARKLES};s.input.scene.time=3;uint16_t *x=malloc(SPARKLES_PIXELS*2),*y=malloc(SPARKLES_PIXELS*2);
 assert(home_render(&s,x,SPARKLES_PIXELS));assert(sparkles_render_direct(&s.input.scene,y,SPARKLES_PIXELS));assert(!memcmp(x,y,SPARKLES_PIXELS*2)); /* no Home overlay */
 s.page=HOME;assert(home_render(&s,x,SPARKLES_PIXELS));
 /* Every tile is a whole page of its service; the bottom band (the Home pull, y >= 420) holds nothing but the page:
  * plain paper, or the Sparkles page's own water. */
 for(int tile=0;tile<HOME_TILES;tile++){s.tile=tile;assert(home_render(&s,x,SPARKLES_PIXELS));
  if(home_tiles[tile].icon==TILE_ICON_SPARKLES){home_sparkle_still(y,home_tile_sparkle_style());assert(!memcmp(x+420*368,y+420*368,28*368*2));continue;}
  for(int row=420;row<448;row++)for(int col=1;col<368;col++)assert(x[row*368+col]==x[row*368]);}
 free(x);free(y);puts("unobstructed canvas and tile-only Home: PASS");
}
