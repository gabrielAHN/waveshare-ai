#include <assert.h>
#include <stdio.h>
#include "home_render.h"
#include "live_transport.h"
/* WLS4 level wire, WLS1/WLS2/WLS3 refused, fail-closed parsing, stale TTL. */
static unsigned char wire[LIVE_WIRE_MAX+16];
/* WLS4 records are (u64 id, u8 provider, u8 state). Other formats are rejected. */
static size_t build(const char*magic,unsigned count,unsigned b6,unsigned b7){
 unsigned stride=!memcmp(magic,"WLS4",4)?10:(!memcmp(magic,"WLS3",4)?9:8);
 memcpy(wire,magic,4);wire[4]=count&255;wire[5]=count>>8;wire[6]=b6;wire[7]=b7;
 for(unsigned i=0;i<count;i++){uint64_t id=1000+i*7;for(int j=0;j<8;j++){wire[8+i*stride+j]=(unsigned char)(id>>(8*j));}
  if(stride>=9)wire[16+i*stride]=0;
  if(stride==10)wire[17+i*stride]=1;}
 return 8+count*stride;
}
int main(void){
 live_state s={0};
 /* 1. WLS1/WLS2/WLS3 rosters are refused, whatever they carry. */
 for(unsigned c=0;c<=9;c++){size_t n=build("WLS1",c,0,0);assert(!live_decode(&s,wire,n,100));
  n=build("WLS2",c,c>5?5:c,0);assert(!live_decode(&s,wire,n,100));assert(!s.valid);
  n=build("WLS3",c,c?1:0,0);assert(!live_decode(&s,wire,n,100));}
 /* 2. WLS4: explicit level/flags. */
 size_t n;
 for(unsigned lv=0;lv<6;lv++){n=build("WLS4",3,lv,LIVE_FLAG_MEASURED);assert(live_decode(&s,wire,n,200));
  assert(s.level==lv&&s.count==3&&s.flags==LIVE_FLAG_MEASURED&&s.ids[2]==1014);}
 n=build("WLS4",0,0,0);assert(live_decode(&s,wire,n,300)&&s.count==0&&s.level==0);
 /* 3. Malformed WLS4 rejected without mutating the previous snapshot. */
 n=build("WLS4",2,4,0);assert(live_decode(&s,wire,n,400));live_state before=s;
 struct {const char*m;unsigned c,b6,b7;int trunc;int extra;} bad[]={
  {"WLS4",2,6,0,0,0},{"WLS4",2,255,0,0,0},{"WLS4",2,3,4,0,0},{"WLS4",2,3,0x80,0,0},
  {"WLS4",0,1,0,0,0},{"WLS4",2,3,0,1,0},{"WLS4",2,3,0,0,1},{"WLS4",129,3,0,0,0},
  {"WLS2",2,3,0,0,0},{"wls4",2,3,0,0,0},{"WLS4",2,3,0,0,0}};
 for(unsigned k=0;k<sizeof bad/sizeof *bad;k++){
  size_t m=bad[k].c<=LIVE_MAX?build(bad[k].m,bad[k].c,bad[k].b6,bad[k].b7):(build(bad[k].m,0,bad[k].b6,bad[k].b7),wire[4]=bad[k].c&255,wire[5]=bad[k].c>>8,8);
  if(k==sizeof bad/sizeof *bad-1){for(int j=18;j<26;j++){wire[j]=0;}} /* zero ID */
  m=m-bad[k].trunc+bad[k].extra;
  assert(!live_decode(&s,wire,m,500));assert(!memcmp(&s,&before,sizeof s));
 }
 /* unsorted / duplicate IDs */
 n=build("WLS4",2,2,0);memcpy(wire+18,wire+8,8);assert(!live_decode(&s,wire,n,500));
 assert(!live_decode(&s,wire,7,500)&&!live_decode(&s,NULL,8,500)&&!live_decode(NULL,wire,8,500));
 /* oversize body through the bounded transport */
 {live_http_body b={.media_ok=true};n=build("WLS4",LIVE_MAX,5,0);assert(live_body_append(&b,wire,(int)n));b.length=LIVE_WIRE_MAX;
  assert(!live_body_append(&b,wire,1));live_state t={0};assert(!live_body_finish(&b,200,1,&t)&&!t.valid);}
 /* 4. Stale TTL and toggle gate the sparkles. */
 home_ui ui={.page=SPARKLES};n=build("WLS4",1,5,1);assert(live_decode(&ui.live,wire,n,1000));
 ui.live_now_us=1000+LIVE_TTL_US-1;assert(home_live_points(&ui)==1);
 ui.live_now_us=1000+LIVE_TTL_US;assert(home_live_points(&ui)==0); /* stale -> only water */
 ui.live_now_us=999;assert(home_live_points(&ui)==0);
 ui.live_now_us=2000;ui.session_off=true;assert(home_live_points(&ui)==0);
 ui.session_off=false;ui.live.valid=false;assert(home_live_points(&ui)==0);
 puts("WLS4 level wire, WLS1/WLS2/WLS3 refused, fail-closed parsing, stale/toggle gating PASS");
 return 0;
}
