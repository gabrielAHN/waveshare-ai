#pragma once
#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>
/* Panel byte order for one window of the 368-wide RGB565 shadow frame (direct_present.h): big-endian
   pixel bytes, row by row. No LCD/DMA access here. */
static inline void pack_window(const uint16_t *shadow, uint8_t *out, int x, int y, int w, int h) {
 /* Whole rows, both sides 4-byte aligned (every frame the board sends): two pixels per load and store. This runs
  * for each frame on the core that draws the next one, so its time is taken from the drawing. */
 if(x==0&&w==368&&!(((uintptr_t)shadow|(uintptr_t)out)&3)){
  const uint32_t *s=(const uint32_t*)(const void*)(shadow+(size_t)y*368);uint32_t *d=(uint32_t*)(void*)out;
  for(int i=0,n=w*h/2;i<n;i++){uint32_t v=s[i];d[i]=((v&0x00ff00ffu)<<8)|((v>>8)&0x00ff00ffu);}
  return;
 }
 for(int j=0;j<h;j++) for(int i=0;i<w;i++) {
  uint16_t p=shadow[(y+j)*368+x+i]; *out++=p>>8; *out++=p&255;
 }
}
