#pragma once
/* Settings menu drawing (settings_menu.h has the rows and the targets). Included by home_render.h after
 * the text helpers (set_draw, set_ascii_name, set_title) and before settings_render(). */
/* A row's icon: a 44 px rounded tile in the accent with a simple white glyph made of the same soft shapes as the rest. */
static inline void set_icon_ring(uint16_t*p,int cx,int cy,int r0,int r1,int cone,int sign,int vertical,uint16_t c){
 /* annulus r0..r1 around (cx,cy), limited to a 90 degree cone: up (vertical, sign -1), or to the right (sign +1) */
 for(int y=cy-r1;y<=cy+r1;y++)for(int x=cx-r1;x<=cx+r1;x++){
  int dx=x-cx,dy=y-cy,d2=dx*dx+dy*dy;
  if(d2<r0*r0||d2>r1*r1)continue;
  if(vertical?(dy*sign<=0&&abs(dx)<=abs(dy)+cone):(dx*sign>=0&&abs(dy)<=abs(dx)+cone))p[y*368+x]=c;
 }
}
static inline void set_icon(uint16_t*p,int icon,int x,int y){
 uint16_t tile=HH_ORANGE,ink=theme_c(TA_ON);
 float cx=(float)x+SET_MENU_ICON*.5f,cy=(float)y+SET_MENU_ICON*.5f;int ix=x+SET_MENU_ICON/2,iy=y+SET_MENU_ICON/2;
 ss_rrect(p,(float)x,(float)y,(float)(x+SET_MENU_ICON),(float)(y+SET_MENU_ICON),14,tile,255,1.f);
 switch(icon){
  case SET_ICON_WIFI:
   ss_disc(p,cx,cy+9.f,2.6f,ink,255,1.f);
   set_icon_ring(p,ix,iy+9,5,7,0,1,1,ink);set_icon_ring(p,ix,iy+9,11,13,0,1,1,ink);set_icon_ring(p,ix,iy+9,17,19,0,1,1,ink);
   break;
  case SET_ICON_DISPLAY:   /* half filled disc: the theme choice */
   for(int yy=-10;yy<=10;yy++)for(int xx=-10;xx<=10;xx++){int d2=xx*xx+yy*yy;if(d2>100)continue;if(xx<0||d2>=49)p[(iy+yy)*368+ix+xx]=ink;}
   break;
  case SET_ICON_SOUND:
   home_rect(p,ix-12,iy-4,7,8,1,ink);
   for(int xx=-5;xx<=3;xx++){int h=4+(xx+5)*7/8;for(int yy=-h;yy<=h;yy++)p[(iy+yy)*368+ix+xx]=ink;}   /* the cone, column by column (no seam) */
   set_icon_ring(p,ix+3,iy,8,10,0,1,0,ink);
   break;
  case SET_ICON_BATTERY:
   home_rect(p,ix-12,iy-7,24,14,3,ink);home_rect(p,ix+12,iy-3,3,6,1,ink);
   home_rect(p,ix-10,iy-5,20,10,2,tile);home_rect(p,ix-8,iy-3,11,6,1,ink);
   break;
  case SET_ICON_BOTS:     /* a bot's head: antenna, two eyes */
   ss_disc(p,cx,cy-11.f,2.6f,ink,255,1.f);home_rect(p,ix-1,iy-10,2,5,0,ink);
   home_rect(p,ix-12,iy-6,24,17,6,ink);home_rect(p,ix-7,iy-1,4,6,2,tile);home_rect(p,ix+3,iy-1,4,6,2,tile);
   break;
  case SET_ICON_HERMES:   /* a speech bubble with three dots */
   home_rect(p,ix-12,iy-10,24,16,6,ink);ss_tri(p,cx-7.f,cy+5.f,cx-3.f,cy+5.f,cx-8.f,cy+11.f,ink,255);
   for(int k=-1;k<=1;k++)home_rect(p,ix+k*6-1,iy-4,3,3,1,tile);
   break;
  case SET_ICON_HOME:     /* a house */
   ss_tri(p,cx,cy-12.f,cx-13.f,cy+0.f,cx+13.f,cy+0.f,ink,255);
   home_rect(p,ix-9,iy,18,11,2,ink);home_rect(p,ix-3,iy+4,6,7,0,tile);
   break;
  case SET_ICON_DEVICE:   /* this board: a rounded body, its screen, a button below */
   home_rect(p,ix-10,iy-13,20,26,5,ink);home_rect(p,ix-7,iy-10,14,16,2,tile);home_rect(p,ix-3,iy+8,6,2,1,tile);
   break;
  case SET_ICON_SPARKLES: /* a four-point star and a small one */
   ss_tri(p,cx-3.f,cy-1.f,cx+3.f,cy-1.f,cx,cy-14.f,ink,255);ss_tri(p,cx-3.f,cy+1.f,cx+3.f,cy+1.f,cx,cy+14.f,ink,255);
   ss_tri(p,cx-1.f,cy-3.f,cx-1.f,cy+3.f,cx-14.f,cy,ink,255);ss_tri(p,cx+1.f,cy-3.f,cx+1.f,cy+3.f,cx+14.f,cy,ink,255);
   ss_disc(p,cx,cy,3.5f,ink,255,1.f);
   ss_disc(p,cx+10.f,cy-10.f,2.6f,ink,255,1.f);
   break;
  case SET_ICON_ACCOUNT:  /* a person */
   ss_disc(p,cx,cy-5.f,5.5f,ink,255,1.f);home_rect(p,ix-10,iy+3,20,9,5,ink);
   break;
  default:break;
 }
}
/* A value that is wider than the row's text room is shortened with "..." (the page itself has the full text). */
static inline const char*set_fit(const char*in,char*out,size_t cap,int max_chars){
 char tmp[64];set_ascii_name(in,tmp,sizeof tmp);
 size_t n=strlen(tmp);
 if((int)n<=max_chars){snprintf(out,cap,"%s",tmp);return out;}
 size_t keep=(size_t)(max_chars>3?max_chars-3:0);
 if(keep>=cap)keep=cap-1;
 memcpy(out,tmp,keep);
 while(keep>0&&out[keep-1]==' ')keep--;  /* no space before the dots */
 snprintf(out+keep,cap-keep,"...");return out;
}
/* One menu row: the card (same fill as every Settings control), icon, name (big when it fits), value, a ">" that says it opens. */
static inline void set_menu_row(uint16_t*p,const settings_target*t){
 home_rect(p,t->x,t->y,t->w,t->h,20,PHONE_PILL);
 set_icon(p,t->icon,t->x+14,t->y+(t->h-SET_MENU_ICON)/2);
 size_t n=strlen(t->label);int scale=(int)n*18<=SET_MENU_TEXT_W?2:1;
 char val[SET_VALUE_LEN];set_fit(t->value,val,sizeof val,SET_MENU_COLS);
 int lh=17*scale,block=lh+4+17,y=t->y+(t->h-block)/2,x=t->x+SET_MENU_TEXT_X;
 set_draw(p,x,y,t->label,n,scale,HH_TEXT,(int)n*9*scale>SET_MENU_TEXT_W);
 if(val[0])set_draw(p,x,y+lh+4,val,strlen(val),1,HH_MUTED,false);
 set_draw(p,t->x+t->w-14-18,t->y+(t->h-34)/2,">",1,2,theme_c(TA_TEXT),false);
}
/* A menu's title: the top menu is Settings, a sub-menu its service (with the '<' of set_title: a tap there goes back). */
static inline const char*settings_menu_title(int tab){
 return tab==SETTINGS_DEVICE?"Device":(tab==SETTINGS_ASK?"Ask":(tab==SETTINGS_ACCOUNTS?"Accounts":"Settings"));
}
static inline void settings_menu_render(const home_ui*s,uint16_t*p,const settings_buttons*b){
 set_title(p,settings_menu_title(s->settings_tab));
 for(int k=0;k<b->count;k++)set_menu_row(p,&b->t[k]);
}
