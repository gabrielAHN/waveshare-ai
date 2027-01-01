#include <assert.h>
#include "home_render.h"
#include "panel_ui.h"
int main(void){
 static home_ui s;
 s.page=HELPER;helper_press(&s.helper,1);s.helper.want_record=false;
 assert(s.helper.state==HV_LISTENING);
 panel_ui_suppress(&s,100000);
 assert(s.helper.state==HV_IDLE && s.helper.want_cancel && !s.helper.holding);
 assert(!s.helper.want_send && !s.helper.want_stop);
 s=(home_ui){.page=HELPER};s.helper.state=HV_RUNNING;
 strcpy(s.helper.id,"0123456789abcdef0123456789abcdef");
 panel_ui_suppress(&s,100000);
 assert(s.helper.state==HV_RUNNING&&!s.helper.want_stop&&!s.helper.want_cancel);
 voice_command c={.status=VOICE_DONE};strcpy(c.id,s.helper.id);strcpy(c.text,"Preserved reply");
 helper_apply(&s.helper,&c);panel_ui_suppress(&s,200000);
 assert(s.helper.state==HV_DONE&&!strcmp(s.helper.reply,"Preserved reply"));
 home_sample(&s,300000,false,0,0);
 assert(s.helper.state==HV_DONE&&!strcmp(s.helper.reply,"Preserved reply"));
 /* A sleep press or a wake key just as a swiped tile lands: the landing ends too, so Home does not repaint until
  * the key is let go. */
 {home_ui h={.page=HOME};int64_t t=1000000;home_sample(&h,t,false,0,0);
  for(int k=0;k<=12;k++)home_sample(&h,t+=10000,true,300-k*18,220);
  for(int k=0;k<200&&!h.land_us;k++)home_sample(&h,t+=10000,false,0,0);
  assert(h.land_us&&h.tile==1&&home_motion_moving(&h));
  home_sample(&h,t+=10000,false,0,0);assert(h.tile_pop!=0);
  panel_ui_suppress(&h,t+=10000);
  assert(!home_motion_moving(&h)&&h.tile_pop==0&&h.press==0&&h.tile==1);
  home_ui b=h;panel_ui_suppress(&h,t+=10000);assert(home_visual_equal(&h,&b));}
 /* The same while a Settings level slides in by itself, or is held half way by a finger: no picture of two levels stays. */
 home_settings_slides(true);
 for(int held=0;held<2;held++){home_ui h={.page=SETTINGS,.settings_tab=held?SETTINGS_BATTERY:SETTINGS_MENU};int64_t t=1000000;
  home_sample(&h,t,false,0,0);
  if(held)for(int k=0;k<=8;k++)home_sample(&h,t+=10000,true,100+12*k,220);
  else{const settings_buttons b=home_settings_buttons(&h,t);home_sample(&h,t+=10000,true,b.t[0].x+b.t[0].w/2,b.t[0].y+b.t[0].h/2);home_sample(&h,t+=40000,false,0,0);}
  const settings_page on=h.settings_tab;assert(home_settings_slide_x(&h)!=0&&!home_layer_rest(&h));
  panel_ui_suppress(&h,t+=10000);
  assert(home_settings_slide_x(&h)==0&&home_layer_rest(&h)&&h.settings_tab==on);
  home_ui b=h;panel_ui_suppress(&h,t+=10000);assert(home_visual_equal(&h,&b));}
 return 0;
}
