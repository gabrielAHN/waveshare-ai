#pragma once
/* Settings menus: a short top menu with one row per service that has a tile, and a sub-menu per service. Each row has an
 * icon, a name and the current value (at most 22 small characters):
 *
 *   top menu   Device  <No Wi-Fi> or <Wi-Fi, screen, battery>     Sparkles  <Hermes sessions>   (with the Sparkles tile)
 *              Ask  <Kotaro, Helper> or <3 bots>   (with Ask)      Accounts  <Signed in>   (once Wi-Fi is up)
 *   Device     Wi-Fi  <network>   Display  <Light, Orange>   Sound  <Click on> (with Ask)   Battery  <64%>
 *   Ask        one row per bot of the bridge's list (2 or 3): <name>  <Thinking high, Opus> or <Hidden> or <Thinking not accepted>
 *   Accounts   Hermes  <Signed in>   Home Assistant  <Not signed in>   (two separate sign-ins)
 *
 * A group that holds just one page has no sub-menu: its top row opens that page (Sparkles always; Ask with one bot, or the
 * Bots page that waits for the list; Accounts with a shared sign-in or one provider). So a menu never has more than 4 rows,
 * and 4 rows of SET_MENU_ROW_H (72) px fit whole between the title and the Home band: no headings, nothing to scroll.
 * Pure (built from home_ui, no drawing): home_ui.h includes it, settings_menu_render.h draws it, tests/host/settings_tree_test.c
 * checks every menu of every build and state inside set_safe_px.
 *
 * ADDING A ROW: a line in home_menu_items() below, plus settings_icon and home_menu_value_*; its page needs a settings_page id
 * (settings_ui.h), home_settings_tab_enabled() and home_settings_parent() (home_ui.h), a title and a render branch in
 * settings_render() (home_render.h). A menu must stay at 4 rows or fewer. */
#define SET_MENU_X 24
#define SET_MENU_W 312        /* rows end at x 336, inside the rounded corners */
#define SET_MENU_TOP 68       /* below the title strip */
#define SET_MENU_ROW_H 72
#define SET_MENU_GAP 12       /* 4 rows end at y 392, clear of the Home band */
#define SET_MENU_MAX 4
#define SET_MENU_ICON 44      /* icon tile edge */
#define SET_MENU_TEXT_X 70    /* name / value start, from the row's left edge */
#define SET_MENU_CHEV_W 38    /* room for the ">" at the right (18 px wide, 14 px from the edge, 6 px clear of the text) */
#define SET_MENU_TEXT_W (SET_MENU_W-SET_MENU_TEXT_X-SET_MENU_CHEV_W)  /* 204 px: 11 big / 22 small characters */
#define SET_MENU_COLS (SET_MENU_TEXT_W/9)
typedef enum {SET_ICON_NONE,SET_ICON_WIFI,SET_ICON_DISPLAY,SET_ICON_SOUND,SET_ICON_BATTERY,SET_ICON_BOTS,SET_ICON_HERMES,SET_ICON_HOME,SET_ICON_ACCOUNT,
 SET_ICON_DEVICE,SET_ICON_SPARKLES} settings_icon;
typedef struct {signed char page;unsigned char icon;const char*name;char value[SET_VALUE_LEN];} settings_item;  /* name: a constant; the list lives on small task stacks */
typedef struct {int n;settings_item it[SET_MENU_MAX];} settings_list;

static inline void home_menu_add(settings_list*l,int page,int icon,const char*name,const char*value){
 if(l->n>=SET_MENU_MAX)return;
 settings_item*i=&l->it[l->n++];memset(i,0,sizeof *i);
 i->page=(signed char)page;i->icon=(unsigned char)icon;i->name=name;
 snprintf(i->value,sizeof i->value,"%s",value?value:"");
}
/* ---- the value of each row (plain words; the full text is on the row's own page) ---- */
static inline void home_menu_value_wifi(const home_ui*s,char*o,size_t n){
 if(s->connected)snprintf(o,n,"%s",s->on_hotspot&&s->hotspot_ssid[0]?s->hotspot_ssid:(s->credentials.ssid[0]?s->credentials.ssid:"Connected"));
 else if(s->saved||s->hotspot_saved)snprintf(o,n,"Joining...");
 else snprintf(o,n,"Not set up");
}
static inline void home_menu_value_display(const home_ui*s,char*o,size_t n){snprintf(o,n,"%s, %s",theme_mode_name(s->theme_mode),theme_accent_name(s->accent));}
static inline void home_menu_value_sound(const home_ui*s,char*o,size_t n){snprintf(o,n,"Click %s",s->sound_off?"off":"on");}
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
 if((int)strlen(o)>SET_MENU_COLS){   /* the row is 22 small characters wide: the words that can go, go */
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
/* ---- the top menu's rows: what is inside, or what is wrong ---- */
/* Device: the problem when there is one (no Wi-Fi, still joining, a low battery), else what is inside. */
static inline void home_menu_value_device(const home_ui*s,char*o,size_t n){
 const battery_view*b=&s->battery;
 if(!s->connected)snprintf(o,n,"%s",s->saved||s->hotspot_saved?"Joining Wi-Fi...":"No Wi-Fi");
 else if(b->low&&!b->vbus&&b->percent>=0&&battery_state_of(b)!=BATT_MISSING)snprintf(o,n,"Battery low, %d%%",b->percent>100?100:b->percent);
 else snprintf(o,n,"Wi-Fi, screen, battery");
}
/* Ask: the bots' names when they fit, else how many. */
static inline void home_menu_value_ask(const home_ui*s,char*o,size_t n){
 int k=home_bots_rows(s);
 if(!k){home_menu_value_bots(s,o,n);return;}
 o[0]=0;
 for(int i=0;i<k&&i<BOTS_MAX;i++){size_t u=strlen(o);snprintf(o+u,n-u,"%s%s",i?", ":"",s->bots.data.b[i].name);}
 if((int)strlen(o)>SET_MENU_COLS)snprintf(o,n,"%d bots",k);
}
/* Accounts with two sign-ins: both, neither or one of them. */
static inline void home_menu_value_accounts(const home_ui*s,char*o,size_t n){
 int in=0,known=0,all=0;
 for(int k=SETTINGS_HERMES;k<=SETTINGS_HOME_ASSISTANT;k++){
  const phone_view*v=home_tab_phone_c(s,k);
  if(!v||!home_settings_tab_reachable(s,k))continue;
  all++;if(v->st.valid||v->absent)known++;if(phone_signed_in(v))in++;
 }
 if(in==all)snprintf(o,n,"Signed in");
 else if(known<all&&!in)snprintf(o,n,"Checking...");
 else if(!in)snprintf(o,n,"Not signed in");
 else snprintf(o,n,"%d of %d signed in",in,all);
}
/* The one provider page of the Accounts group (shared sign-in, or one provider built), or -1 (two: the sub-menu; none: no Wi-Fi). */
static inline int home_accounts_page(const home_ui*s){
 int one=-1,count=0;
 for(int k=SETTINGS_HERMES;k<=SETTINGS_HOME_ASSISTANT;k++)if(home_settings_tab_reachable(s,k)){one=k;count++;}
 return count==1?one:-1;
}
/* The rows of the menu that is open (s->settings_tab; none on a page). Pages that are not in this build, or need Wi-Fi that is
 * down, are not listed (home_settings_tab_reachable). */
static inline void home_menu_items(const home_ui*s,settings_list*l){
 char v[SET_VALUE_LEN];
 memset(l,0,sizeof *l);
 switch((int)s->settings_tab){
  case SETTINGS_MENU:{
   home_menu_value_device(s,v,sizeof v);home_menu_add(l,SETTINGS_DEVICE,SET_ICON_DEVICE,"Device",v);
   if(home_settings_tab_enabled(SETTINGS_SPARKLES))home_menu_add(l,SETTINGS_SPARKLES,SET_ICON_SPARKLES,"Sparkles",sparkle_mode_label(home_sparkle_mode(s)));
   if(home_settings_tab_enabled(SETTINGS_ASK)||home_settings_tab_enabled(SETTINGS_BOTS)){
    int k=home_bots_rows(s);
    home_menu_value_ask(s,v,sizeof v);
    home_menu_add(l,k>=2?SETTINGS_ASK:(k==1?SETTINGS_BOT0:SETTINGS_BOTS),SET_ICON_BOTS,"Ask",v);
   }
   int one=home_accounts_page(s);
   if(one>=0){home_menu_value_account(s,one,v,sizeof v);home_menu_add(l,one,SET_ICON_ACCOUNT,"Accounts",v);}
   else if(home_settings_tab_reachable(s,SETTINGS_ACCOUNTS)){home_menu_value_accounts(s,v,sizeof v);home_menu_add(l,SETTINGS_ACCOUNTS,SET_ICON_ACCOUNT,"Accounts",v);}
   break;}
  case SETTINGS_DEVICE:
   home_menu_value_wifi(s,v,sizeof v);home_menu_add(l,SETTINGS_WIFI,SET_ICON_WIFI,"Wi-Fi",v);
   home_menu_value_display(s,v,sizeof v);home_menu_add(l,SETTINGS_DISPLAY,SET_ICON_DISPLAY,"Display",v);
   if(home_settings_tab_enabled(SETTINGS_SOUND)){home_menu_value_sound(s,v,sizeof v);home_menu_add(l,SETTINGS_SOUND,SET_ICON_SOUND,"Sound",v);}
   home_menu_value_battery(s,v,sizeof v);home_menu_add(l,SETTINGS_BATTERY,SET_ICON_BATTERY,"Battery",v);
   break;
  case SETTINGS_ASK:   /* the name points into s: the list is used while s is */
   for(int i=0;i<home_bots_rows(s)&&i<BOTS_MAX;i++){home_menu_value_bot(s,i,v,sizeof v);home_menu_add(l,SETTINGS_BOT0+i,SET_ICON_BOTS,s->bots.data.b[i].name,v);}
   break;
  case SETTINGS_ACCOUNTS:
   for(int k=SETTINGS_HERMES;k<=SETTINGS_HOME_ASSISTANT;k++){
    if(!home_settings_tab_reachable(s,k))continue;
    home_menu_value_account(s,k,v,sizeof v);home_menu_add(l,k,k==SETTINGS_HOME_ASSISTANT?SET_ICON_HOME:SET_ICON_HERMES,home_provider_label(k),v);
   }
   break;
  default:break;
 }
}
/* Where row i of a menu sits: whole rows from the title down, SET_MENU_GAP apart. */
static inline int home_menu_row_y(int i){return SET_MENU_TOP+i*(SET_MENU_ROW_H+SET_MENU_GAP);}
/* The open menu would be longer than the screen (its last row past the Home band), so its rows would keep an upward drag
 * (home_ui.h home_pull_need). No menu is: with at most SET_MENU_MAX rows every one fits (tests/host/settings_tree_test.c),
 * so the whole lowest quarter stays the way Home. */
static inline bool home_menu_scrolls(const home_ui*s){
 if(s->page!=SETTINGS||!home_settings_menu(s->settings_tab))return false;
 settings_list l;home_menu_items(s,&l);
 return l.n>0&&home_menu_row_y(l.n-1)+SET_MENU_ROW_H>SET_BOTTOM_Y;
}
