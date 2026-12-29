#pragma once
/* Pure Settings UI vocabulary. State transitions stay in home_ui.h; rendering stays in
 * home_render.h. There is deliberately no keyboard or editable credential field. */
#define SET_EDGE 16
#define SET_PANEL_R 56
/* The bottom SET_HOME_BAND rows stay empty on every Settings screen (the panel's rounded bottom; the
 * lowest rows of the Home pull zone, home_ui.h HOME_PULL_ZONE_Y). */
#define SET_HOME_BAND 28
#define SET_BOTTOM_Y (448-SET_HOME_BAND)
#define SET_X 24
#define SET_W 320
#define SET_PAD 16
#define SET_BTN_MIN_H 72
#define SET_BTN_MIN_W 140
#define SET_BTN_H 72
#define SET_ROW_H 88
#define SET_QR_BACK_W 140
#define SET_QR_CODE_W (SET_W-SET_QR_BACK_W-12)
/* Fixed bottom slots: B is where Back (or the flow's own last button: Cancel, Keep signed in, Try again) sits on every
 * page, 72 px tall so the Battery page's power line (power_ui.h) fits right under it; A is the button above it. */
/* Theme and Accent change when tapped: the caption says so (the swatch on the right shows the choice). */
#define SET_THEME_CAPTION "Theme - tap to switch"
#define SET_ACCENT_CAPTION "Accent - tap for next"
#define SET_NOTE_Y 266   /* the one short note under a page's controls (2 lines at most, clear of Back at 316) */
#define SET_SLOT_A 232
#define SET_SLOT_B 316
#define SET_BACK_Y SET_SLOT_B
#define SET_BACK_NARROW_W 140   /* Back beside Sign out (still the 140 px minimum) */
#define SET_SIGNOUT_W (SET_W-SET_BACK_NARROW_W-12)  /* 168: "Sign out" in the big font */
#define SET_TITLE_X 30   /* page titles start clear of the rounded corner (at y 26 the arc leaves x >= 30) and end 4 px before the low power icon (x 286) */
#define SET_TITLE_W 252  /* = "Home Assistant" (14 characters) in the big font */
#define SET_TITLE_Y 26
/* The Sound page's Sparkles row: what drives them (Hermes sessions / Home Assistant / Off, sparkle_source.h); a tap
 * picks the next one and the caption says so. */
#define SET_SPARKLE_CAPTION "Sparkles - tap to change"
#define SETTINGS_SWIPE_PX 56
#define SETTINGS_CANCEL_PX 14

/* Settings opens on ONE menu (SETTINGS_MENU): grouped rows with an icon, a name and the current value (settings_menu.h);
 * a tap opens that page and each page has a Back. Swiping sideways between the pages stays as a shortcut.
 * Swipe order of the pages: the device core (Wi-Fi; Display, the colour theme (theme.h): Light / Dark and the accent;
 * Sound when a Hermes tile is built; Battery, which shows the charge and, while charging, the time to
 * full), then with Ask built one page per bot of the bridge's list (up to 3: Show on Ask, Thinking, Model; Thinking and
 * Model open a picker, one step down: Back goes up one step) or, until that list has come, the one Bots page that waits for
 * it, then one tab per provider built (plugins.h), each that provider's own phone sign-in, reachable once Wi-Fi is up. */
/* SETTINGS_MENU comes after the page count on purpose: it is not one of the swiped pages. home_ui.h
 * resets the open page to the menu whenever Settings is not on screen. */
typedef enum {SETTINGS_WIFI,SETTINGS_DISPLAY,SETTINGS_SOUND,SETTINGS_BATTERY,SETTINGS_BOTS,SETTINGS_BOT0,SETTINGS_BOT1,SETTINGS_BOT2,SETTINGS_HERMES,SETTINGS_HOME_ASSISTANT,SETTINGS_TABS,SETTINGS_MENU=SETTINGS_TABS} settings_page;
typedef enum {SS_NO_WIFI,SS_JOINING,SS_FIND,SS_CODE,SS_QR,SS_STATUS,SS_SIGNOUT,SS_MENU,
 SS_BOT,    /* a bot's page: Show on Ask, Thinking, Model */
 SS_PICK    /* Thinking or Model: the grid of choices */} settings_screen;
typedef enum {SA_NONE,SA_SCAN,SA_PICK0,SA_PICK1,SA_CANCEL,SA_RETRY,SA_BACK,SA_SIGNIN,
 SA_SIGNOUT_ASK,SA_SIGNOUT_YES,SA_SIGNOUT_NO,SA_SOUND,SA_SPARKLE,SA_THEME,SA_ACCENT,
 SA_MENU,   /* Back: from a page to the menu */
 SA_OPEN,   /* a menu row: open its page (target.page) */
 SA_BOT0,SA_BOT1,SA_BOT2, /* a bot's page: show or hide that bot (once the Bots page) */
 SA_BOT_THINK,SA_BOT_MODEL,   /* a bot's page: open the Thinking / Model choices */
 SA_UP,                       /* Back from a picker to the bot's page */
 SA_CELL0,SA_CELL1,SA_CELL2,SA_CELL3,SA_CELL4,SA_CELL5 /* a picker: choose that cell */} settings_action;
/* What a row draws in the switch slot instead of a switch (Settings > Display). */
typedef enum {SET_SWATCH_NONE,SET_SWATCH_THEME,SET_SWATCH_ACCENT} settings_swatch;

/* Up to three large targets per page screen; the menu lists up to SETTINGS_MAX_BUTTONS rows that fit the screen. */
#define SETTINGS_MAX_BUTTONS 8
#define SET_LABEL_LEN 36
#define SET_VALUE_LEN 44
typedef struct {
 int x,y,w,h,action;
 bool primary,toggle,on,danger;   /* danger = Sign out (red); on also marks the chosen cell of a picker */
 bool chev;             /* a ">" at the right: it opens a choice */
 unsigned char swatch;  /* settings_swatch */
 unsigned char icon;    /* menu rows: settings_icon (settings_menu.h) */
 signed char page;      /* SA_OPEN: the page it opens */
 const char*caption;
 char label[SET_LABEL_LEN];
 char value[SET_VALUE_LEN];  /* menu rows: the current value ("Home network", "64%") */
} settings_target;
typedef struct {int count;settings_target t[SETTINGS_MAX_BUTTONS];} settings_buttons;

static inline bool set_safe_px(int x,int y){
 if(x<SET_EDGE||x>=368-SET_EDGE||y<SET_EDGE||y>=SET_BOTTOM_Y)return false;
 int cx=x<SET_PANEL_R?SET_PANEL_R:(x>=368-SET_PANEL_R?368-SET_PANEL_R-1:x);
 int cy=y<SET_PANEL_R?SET_PANEL_R:(y>=448-SET_PANEL_R?448-SET_PANEL_R-1:y);
 int dx=x-cx,dy=y-cy,r=SET_PANEL_R-SET_EDGE;return dx*dx+dy*dy<=r*r;
}
/* Tab names; a provider tab's name is also its X-Provider header value on the bridge's sign-in routes. */
static inline const char*settings_tab_name(int p){
 static const char*n[]={"wifi","display","sound","battery","bots","bot0","bot1","bot2","hermes","home_assistant"};return p>=SETTINGS_WIFI&&p<SETTINGS_TABS?n[p]:(p==SETTINGS_MENU?"menu":"?");
}
