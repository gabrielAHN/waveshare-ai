/* A fresh device (no Wi-Fi, nothing set up): every Home tile is still its service, large and centred. The Sparkles
 * tile is its page edge to edge; every other tile is one paper with its graphic in the middle, at least 250 px on its
 * longer side, ending above the pill's rows. */
#include <assert.h>
#include "home_render.h"
static uint16_t p[SPARKLES_PIXELS];
int main(void){
 home_ui s={0};
 for(int tile=0;tile<HOME_TILES;tile++){
  s.tile=tile;assert(home_render(&s,p,SPARKLES_PIXELS));
  uint16_t bg=theme_565(theme_tile_paper(THEME_LIGHT));
  if(home_tiles[tile].icon==TILE_ICON_SPARKLES){              /* the water reaches every corner */
   assert(p[0]!=bg&&p[367]!=bg&&p[447*368]!=bg&&p[447*368+367]!=bg);continue;}
  assert(p[0]==bg&&p[367]==bg&&p[447*368+367]==bg);
  int minx=368,maxx=-1,miny=448,maxy=-1;
  for(int y=0;y<HI_PILL_TOP;y++)for(int x=0;x<368;x++)if(p[y*368+x]!=bg){
   if(x<minx)minx=x;
   if(x>maxx)maxx=x;
   if(y<miny)miny=y;
   if(y>maxy)maxy=y;
  }
  assert(maxx>=minx&&abs(minx+maxx-367)<=8);
  assert((maxx-minx>=249||maxy-miny>=249)&&miny>=20&&maxy<HI_PILL_TOP-4);
 }
 return 0;
}
