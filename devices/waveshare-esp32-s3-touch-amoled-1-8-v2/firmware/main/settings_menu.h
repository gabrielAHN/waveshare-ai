#pragma once
/* Settings menu: the first Settings screen. Grouped rows, each with an icon, a name and the current value:
 *
 *   Device     Wi-Fi  <network>      Display  <Light, Orange>     Sound  <Click on>     Battery  <64%>
 *   Ask page   one row per bot of the bridge's list (up to 3): <name>  <Thinking high, Opus>  or  <Hidden>  or
 *              <Thinking not accepted>; the one row Bots  <Who is on Ask> until that list has come   (with Ask built)
 *   Accounts   Hermes  <Signed in>   Home Assistant  <Not signed in>   (ONE row when the sign-in is shared)
 *
 * Pure (built from home_ui, no drawing): home_ui.h includes it, home_render.h draws it, tests/host/settings_menu_test.c
 * checks it. Rows are SET_MENU_ROW_H (72) px tall, whole rows only: when they do not all fit (the list has up to 12
 * items: Device 5, Ask page 4, Accounts 3) a vertical drag scrolls it one item per SET_MENU_STEP px of finger travel, and nothing is ever drawn cut.
 * The menu stays inside set_safe_px and above the bottom SET_HOME_BAND px, so the swipe-up Home gesture is untouched.
 *
 * ADDING A ROW: a line in home_menu_items() below, plus settings_icon and
 * home_menu_value_*; its page needs a settings_page id (settings_ui.h), home_settings_tab_enabled(), a title and a
 * render branch in settings_render() (home_render.h). Nothing else in this file changes. */
#define SET_MENU_X 24
#define SET_MENU_W 312        /* rows end at x 336, so the scroll bar fits at x 340..343 inside the rounded corners */
#define SET_MENU_TOP 68       /* the viewport: below the title ... */
#define SET_MENU_BOTTOM 412   /* ... down to the last row that is still inside the rounded bottom corners */
#define SET_MENU_ROW_H 72
#define SET_MENU_GAP 12
#define SET_MENU_HEAD_H 32
#define SET_MENU_HEAD_GAP 4
#define SET_MENU_STEP 56      /* finger travel per scrolled item */
#define SET_MENU_MAX 12
#define SET_MENU_ICON 44      /* icon tile edge */
#define SET_MENU_TEXT_X 70    /* name / value start, from the row's left edge */
#define SET_MENU_CHEV_W 38    /* room for the ">" at the right (18 px wide, 14 px from the edge, 6 px clear of the text) */
#define SET_MENU_TEXT_W (SET_MENU_W-SET_MENU_TEXT_X-SET_MENU_CHEV_W)  /* 204 px: 11 big / 22 small characters */
typedef enum {SET_ICON_NONE,SET_ICON_WIFI,SET_ICON_DISPLAY,SET_ICON_SOUND,SET_ICON_BATTERY,SET_ICON_BOTS,SET_ICON_HERMES,SET_ICON_HOME,SET_ICON_ACCOUNT} settings_icon;
typedef struct {bool head;signed char page;unsigned char icon;const char*name;char value[SET_VALUE_LEN];} settings_item;  /* name: a constant; the list lives on small task stacks */
typedef struct {int n;settings_item it[SET_MENU_MAX];} settings_list;

static inline void home_menu_add(settings_list*l,bool head,int page,int icon,const char*name,const char*value){
 if(l->n>=SET_MENU_MAX)return;
 settings_item*i=&l->it[l->n++];memset(i,0,sizeof *i);
 i->head=head;i->page=(signed char)page;i->icon=(unsigned char)icon;i->name=name;
 snprintf(i->value,sizeof i->value,"%s",value?value:"");
}
/* ---- the value of each row (plain words; the full text is on the row's own page) ---- */
static inline void home_menu_value_wifi(const home_ui*s,char*o,size_t n){
 if(s->connected)snprintf(o,n,"%s",s->on_hotspot&&s->hotspot_ssid[0]?s->hotspot_ssid:(s->credentials.ssid[0]?s->credentials.ssid:"Connected"));
 else if(s->saved||s->hotspot_saved)snprintf(o,n,"Joining...");
 else snprintf(o,n,"Not set up");
}
static inline void home_menu_value_display(const home_ui*s,char*o,size_t n){snprintf(o,n,"%s, %s",theme_mode_name(s->theme_mode),theme_accent_name(s->accent));}
static inline void home_menu_value_sound(const home_ui*s,char*o,size_t n){
#if WAVESHARE_AI_PLUGIN_AI
 snprintf(o,n,"Click %s",s->sound_off?"off":"on");
#else
 snprintf(o,n,"%s",sparkle_mode_summary(home_sparkle_mode(s)));
#endif
}
static inline void home_menu_value_battery(const home_ui*s,char*o,size_t n){
 const battery_view*b=&s->battery;battery_state st=battery_state_of(b);
 if(st==BATT_UNKNOWN)snprintf(o,n,"Checking...");
 else if(st==BATT_MISSING||b->percent<0)snprintf(o,n,"Not detected");
 else{
  int pct=b->percent>100?100:b->percent;
  if(st==BATT_CHARGING)snprintf(o,n,"%d%%, charging",pct);
  else if(b->low&&!b->vbus)snprintf(o,n,"%d%%, low power",pct);
  else snprintf(o,n,"%d%%",pct);
 }
}
/* The Bots row: the bridge's list has not come yet, so there is one row for the page that waits for it. */
static inline void home_menu_value_bots(const home_ui*s,char*o,size_t n){(void)s;snprintf(o,n,"Who is on Ask");}
/* A bot's row: what it is set to in a few plain words. Hidden, or a choice Hermes refused (the bot's page has Hermes' words),
 * or Thinking and the model when they are not Hermes' own, or that they are. */
static inline void home_menu_value_bot(const home_ui*s,int i,char*o,size_t n){
 const ask_pref*pf=&s->helper.pref[i];const ask_sess*ss=&s->helper.sess[i];
 if(!(bots_shown_mask(&s->bots_off,&s->bots)>>i&1u)){snprintf(o,n,"Hidden");return;}
 if(ss->think_note[0]||ss->model_note[0]){snprintf(o,n,"%s",ss->think_note[0]&&ss->model_note[0]?"Choices not accepted":(ss->think_note[0]?"Thinking not accepted":"Model not accepted"));return;}
 bool t=pf->think>0&&pf->think<ASK_THINK_N,m=pf->model[0]!=0;
 char b[ASK_NAME+4];
 const char*name=m?ask_model_label(pf,home_bot_models(s,i),b,sizeof b):"";
 if(!t&&!m)snprintf(o,n,"Hermes defaults");
 else if(!m)snprintf(o,n,"Thinking %s",ask_think_word[pf->think]);
 else if(!t)snprintf(o,n,"Model %s",name);
 else snprintf(o,n,"Thinking %s, %s",ask_think_word[pf->think],name);
 if((int)strlen(o)>SET_MENU_TEXT_W/9){   /* the row is 22 small characters wide: the words that can go, go */
  if(m&&!t)snprintf(o,n,"%s",name);
  else if(m)snprintf(o,n,"%s, %s",ask_think_label[pf->think],name);
 }
}
static inline void home_menu_value_account(const home_ui*s,int tab,char*o,size_t n){
 const phone_view*v=home_tab_phone_c(s,tab);
 if(!v||v->absent)snprintf(o,n,"Not set up");
 else if(!home_provider_signin(tab))snprintf(o,n,"No sign-in needed");
 else if(!v->st.valid)snprintf(o,n,"Checking...");
 else if(phone_signed_in(v))snprintf(o,n,"%s",home_signin_shared(s)&&tab==SETTINGS_HERMES?"Signed in, both":"Signed in");
 else if(v->st.state==PH_REFUSED)snprintf(o,n,"Not allowed");
 else snprintf(o,n,"%s",home_signin_shared(s)&&tab==SETTINGS_HERMES?"Not signed in, both":"Not signed in");
}
/* The whole list for the current state. Pages that are not in this build, or need Wi-Fi that is down, are not listed
 * (home_settings_tab_reachable: provider pages only with Wi-Fi up and the provider built; one row when shared). */
static inline void home_menu_items(const home_ui*s,settings_list*l){
 char v[SET_VALUE_LEN];
 memset(l,0,sizeof *l);
 home_menu_add(l,true,-1,SET_ICON_NONE,"Device","");
 home_menu_value_wifi(s,v,sizeof v);if(home_settings_tab_enabled(SETTINGS_WIFI))home_menu_add(l,false,SETTINGS_WIFI,SET_ICON_WIFI,"Wi-Fi",v);
 home_menu_value_display(s,v,sizeof v);if(home_settings_tab_enabled(SETTINGS_DISPLAY))home_menu_add(l,false,SETTINGS_DISPLAY,SET_ICON_DISPLAY,"Display",v);
 home_menu_value_sound(s,v,sizeof v);if(home_settings_tab_enabled(SETTINGS_SOUND))home_menu_add(l,false,SETTINGS_SOUND,SET_ICON_SOUND,"Sound",v);
 home_menu_value_battery(s,v,sizeof v);if(home_settings_tab_enabled(SETTINGS_BATTERY))home_menu_add(l,false,SETTINGS_BATTERY,SET_ICON_BATTERY,"Battery",v);
 if(home_settings_tab_enabled(SETTINGS_BOTS)){
  home_menu_add(l,true,-1,SET_ICON_NONE,"Ask page","");
  if(bots_listed(&s->bots))for(int i=0;i<s->bots.data.count&&i<BOTS_MAX;i++){   /* the name points into s: the list is used while s is */
   home_menu_value_bot(s,i,v,sizeof v);home_menu_add(l,false,SETTINGS_BOT0+i,SET_ICON_BOTS,s->bots.data.b[i].name,v);
  }
  else{home_menu_value_bots(s,v,sizeof v);home_menu_add(l,false,SETTINGS_BOTS,SET_ICON_BOTS,"Bots",v);}
 }
 bool accounts=false;
 for(int k=SETTINGS_HERMES;k<=SETTINGS_HOME_ASSISTANT;k++){
  if(!home_settings_tab_reachable(s,k))continue;
  if(!accounts){home_menu_add(l,true,-1,SET_ICON_NONE,"Accounts","");accounts=true;}
  home_menu_value_account(s,k,v,sizeof v);
  bool both=home_signin_shared(s)&&k==SETTINGS_HERMES;
  home_menu_add(l,false,k,both?SET_ICON_ACCOUNT:(k==SETTINGS_HOME_ASSISTANT?SET_ICON_HOME:SET_ICON_HERMES),home_provider_label(k),v);
 }
}
/* ---- scrolling: whole items only ---- */
static inline int home_menu_item_h(const settings_item*i){return i->head?SET_MENU_HEAD_H:SET_MENU_ROW_H;}
static inline int home_menu_item_gap(const settings_item*i){return i->head?SET_MENU_HEAD_GAP:SET_MENU_GAP;}
/* The items from `top` that fit whole in the viewport: ys[i] = the item's y, or -1 (not shown). Returns how many. */
static inline int home_menu_fit(const settings_list*l,int top,int ys[SET_MENU_MAX]){
 int y=SET_MENU_TOP,n=0;
 for(int i=0;i<SET_MENU_MAX;i++)ys[i]=-1;
 for(int i=top<0?0:top;i<l->n;i++){
  int h=home_menu_item_h(&l->it[i]);
  if(y+h>SET_MENU_BOTTOM)break;
  ys[i]=y;n++;y+=h+home_menu_item_gap(&l->it[i]);
 }
 return n;
}
/* The largest first item: the first top from which the rest of the list all fits. */
static inline int home_menu_max_top(const settings_list*l){
 for(int t=0;t<l->n;t++){int ys[SET_MENU_MAX];if(home_menu_fit(l,t,ys)==l->n-t)return t;}
 return l->n>0?l->n-1:0;
}
static inline int home_menu_clamp(const settings_list*l,int top){int m=home_menu_max_top(l);return top<0?0:(top>m?m:top);}
/* The list as the page shows it now (the stored scroll position, clamped to a list that may have changed). */
static inline int home_menu_top(const home_ui*s,const settings_list*l){return home_menu_clamp(l,s->menu_top);}
/* The menu is longer than the screen: a finger that goes up or down on its rows scrolls it (home_ui.h home_pull_need). */
static inline bool home_menu_scrolls(const home_ui*s){
 if(s->page!=SETTINGS||s->settings_tab!=SETTINGS_MENU)return false;
 settings_list l;home_menu_items(s,&l);
 return home_menu_max_top(&l)>0;
}
/* A finger dragged dy px (down is positive) since the touch began at scroll position `base`. */
static inline void home_menu_drag(home_ui*s,int base,int dx,int dy){
 if(abs(dy)<=SETTINGS_CANCEL_PX||abs(dy)<=abs(dx))return;
 settings_list l;home_menu_items(s,&l);
 s->menu_top=(unsigned char)home_menu_clamp(&l,base-dy/SET_MENU_STEP);
}
