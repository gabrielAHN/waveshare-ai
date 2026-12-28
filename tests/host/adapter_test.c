#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "adapter.h"
int main(void) {
 uint16_t shadow[368*4]={0}; unsigned char out[16]={0};
 shadow[1*368+2]=0x1234; shadow[1*368+3]=0xabcd;
 shadow[2*368+2]=0x5678; shadow[2*368+3]=0xef01;
 pack_window(shadow,out,2,1,2,2);
 assert(out[0]==0x12 && out[1]==0x34 && out[2]==0xab && out[3]==0xcd);
 assert(out[4]==0x56 && out[5]==0x78 && out[6]==0xef && out[7]==1);
 /* Whole aligned rows (two pixels per store) = the plain per-pixel result, every stripe, nothing outside. */
 static _Alignas(4) uint16_t frame[368*448+2];static _Alignas(4) unsigned char fast[368*16*2+8];
 uint32_t v=1;for(int i=0;i<368*448;i++){v=v*1664525u+1013904223u;frame[i]=(uint16_t)(v>>16);}
 for(int y=0;y<448;y+=16){
  memset(fast,0xa5,sizeof fast);pack_window(frame,fast+4,0,y,368,16);
  for(int i=0;i<368*16;i++){uint16_t c=frame[y*368+i];assert(fast[4+2*i]==(c>>8)&&fast[5+2*i]==(c&255));}
  for(int k=0;k<4;k++)assert(fast[k]==0xa5&&fast[4+368*32+k]==0xa5);
  memset(fast,0xa5,sizeof fast);pack_window(frame,fast+3,0,y,368,16); /* unaligned: the per-pixel path */
  for(int i=0;i<368*16;i++){uint16_t c=frame[y*368+i];assert(fast[3+2*i]==(c>>8)&&fast[4+2*i]==(c&255));}
 }
 puts("packing stride/endian PASS");
}
