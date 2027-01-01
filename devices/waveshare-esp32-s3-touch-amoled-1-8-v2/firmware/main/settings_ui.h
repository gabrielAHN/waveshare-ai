#pragma once
/* Pure Settings UI vocabulary. State transitions stay in home_ui.h; rendering stays in
 * home_render.h. There is deliberately no keyboard or editable credential field.
 * Levels (settings_page): the top menu, a sub-menu per service (Device, Ask, Accounts; settings_menu.h) and the pages
 * under them. Every level below the top menu goes back exactly one level by a tap on the title strip (SET_STRIP_H, where
 * a '<' stands before the title) or a sideways swipe, left or right (SETTINGS_SWIPE_PX, or a SETTINGS_FLICK_*), and a
 * page by its Back button as well (a sub-menu has none). From a picker, a QR or a sign-out question that one level is the page
 * under it. The top menu has no Back and ignores sideways swipes. The page follows the finger and slides
 * (home_ui.h home_settings_slide_*); the level itself changes at the release or the tap. */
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
#define SET_TITLE_W 252  /* = "Home Assistant" (14 characters) in the big font; after a '<' (SET_LT_W) 12 fit, longer ones go small */
#define SET_TITLE_Y 26
#define SETTINGS_SWIPE_PX 56     /* a sideways swipe this long (and more across than down) goes back one level ... */
#define SETTINGS_FLICK_PX 24      /* ... or a flick: this long ... */
#define SETTINGS_FLICK_SPEED .35f /* ... at this speed at the end (px/ms) */
#define SETTINGS_FOLLOW_PX SETTINGS_CANCEL_PX   /* the page follows the finger from where a touch is no tap any more: never both */
#define SETTINGS_SLIDE_MS 220     /* a level slides in over this long (cubic ease-out) */
#define SETTINGS_CANCEL_PX 14
#define SET_STRIP_H 68            /* the title strip (y 0..67, full width): a tap there goes back */
#define SET_LT_W 26               /* the '<' before a title (18 px glyph + 8 px gap) */

/* Settings opens on a short top menu (settings_menu.h): one row per service that has a tile, never more than 4,
 *   Device    -> a sub-menu: Wi-Fi, Display (Light / Dark and the accent, theme.h), Sound (the completion click, with Ask
 *                built), Battery (the charge and, while charging, the time to full)
 *   Sparkles  -> its own page: what drives them (Hermes sessions / Home Assistant / Off), with the Sparkles tile built
 *   Ask       -> a sub-menu with one row per bot of the bridge's list (Show on Ask, Thinking, Model; Thinking and Model
 *                open a picker), with Ask built; one bot, or the one Bots page that waits for the list: that page directly
 *   Accounts  -> a sub-menu with each provider's own phone sign-in (Hermes, Home Assistant), once Wi-Fi is up; a shared
 *                sign-in or one provider: that one account page directly.
 * Every level below the top menu goes back ONE level (home_settings_back): its Back button, a tap on the title strip
 * (where a '<' stands before the title) or a sideways swipe, left or right; the top menu ignores swipes. The level
 * changes at the release or the tap; the page slide (home_settings_slide_*, home_compose) only shows it. */
/* The pages come first, then the menu levels (home_settings_menu). home_ui.h resets Settings to the top menu whenever it is
 * not on screen. */
typedef enum {SETTINGS_WIFI,SETTINGS_DISPLAY,SETTINGS_SOUND,SETTINGS_BATTERY,SETTINGS_BOTS,SETTINGS_BOT0,SETTINGS_BOT1,SETTINGS_BOT2,
 SETTINGS_HERMES,SETTINGS_HOME_ASSISTANT,SETTINGS_SPARKLES,SETTINGS_TABS,
 SETTINGS_MENU=SETTINGS_TABS,SETTINGS_DEVICE,SETTINGS_ASK,SETTINGS_ACCOUNTS,SETTINGS_LEVELS} settings_page;
static inline bool home_settings_menu(int tab){return tab>=SETTINGS_MENU&&tab<SETTINGS_LEVELS;}
typedef enum {SS_NO_WIFI,SS_JOINING,SS_FIND,SS_CODE,SS_QR,SS_STATUS,SS_SIGNOUT,SS_MENU,
 SS_BOT,    /* a bot's page: Show on Ask, Thinking, Model */
 SS_PICK    /* Thinking or Model: the grid of choices */} settings_screen;
typedef enum {SA_NONE,SA_SCAN,SA_PICK0,SA_PICK1,SA_CANCEL,SA_RETRY,SA_BACK,SA_SIGNIN,
 SA_SIGNOUT_ASK,SA_SIGNOUT_YES,SA_SIGNOUT_NO,SA_SOUND,
 SA_THEME=SA_SOUND+2,SA_ACCENT,   /* 12 was the Sound page's Sparkles row (now the Sparkles page's cells): the numbers stay */
 SA_MENU,   /* Back: from a page up to its menu */
 SA_OPEN,   /* a menu row: open its sub-menu or page (target.page) */
 SA_BOT0,SA_BOT1,SA_BOT2, /* a bot's page: show or hide that bot (once the Bots page) */
 SA_BOT_THINK,SA_BOT_MODEL,   /* a bot's page: open the Thinking / Model choices */
 SA_UP,                       /* Back from a picker to the bot's page */
 SA_CELL0,SA_CELL1,SA_CELL2,SA_CELL3,SA_CELL4,SA_CELL5, /* a picker (or the Sparkles page): choose that cell */
 SA_TITLE   /* the title strip (home_settings_under only, never a listed target): Back */} settings_action;
/* What a row draws in the switch slot instead of a switch (Settings > Display). */
typedef enum {SET_SWATCH_NONE,SET_SWATCH_THEME,SET_SWATCH_ACCENT} settings_swatch;

/* Up to three large targets per page screen (a picker: its cells); a menu has up to 4 rows. */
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
/* Level names; a provider page's name is also its X-Provider header value on the bridge's sign-in routes. */
static inline const char*settings_tab_name(int p){
 static const char*n[]={"wifi","display","sound","battery","bots","bot0","bot1","bot2","hermes","home_assistant","sparkles","menu","device","ask","accounts"};
 return p>=SETTINGS_WIFI&&p<SETTINGS_LEVELS?n[p]:"?";
}
