/* dual3ds.h - shared by Aria of Sorrow Dual 3DS's screens. Only main.c and top3d.cpp know about the 3DS: the rest also builds on the desktop (tests/ctr).
 *
 * canvas.c    drawing onto an RGB565 buffer
 * aosgfx.c    what the pages read from the player's ROM (assets/link/aosgfx.js): the small letters, names and texts, the enemies' pictures, the castle
 * aosart.c    the map screen's cloth, frames and pull tab (assets/link/mapart.js)
 * aoslink.c   the Link screen (assets/link/link.js) at 320 x 240
 * aosmenu.c   the launcher, pause menu and settings (assets/menu/menu.js), with the scene (scene.js) and the logo (aoskit.js)
 * keys3ds.c   which button does what (Keymap.java)
 * store.c     the end cards, and small files kept between runs */
#pragma once
#include <stdint.h>
#include <stddef.h>
#ifdef __cplusplus
extern "C" {
#endif

#define LINK_W 320
#define LINK_H 240
#ifndef VERSION_3DS                     /* the Makefile passes its VERSION; this is for the desktop test builds (tests/ctr) */
#define VERSION_3DS "0.3-alpha"
#endif

/* ------------------------------------------------------------------ canvas.c */
typedef struct { short w, h; uint16_t *px; uint8_t *a; } Img;   /* a: 0-255 per pixel, or NULL when opaque */
static inline uint16_t rgb565(uint32_t c) { return (uint16_t)(((c >> 8) & 0xF800) | ((c >> 5) & 0x07E0) | ((c >> 3) & 0x001F)); }
void cv_target(uint16_t *buf, int w, int h);
void cv_clip(int x, int y, int w, int h);
void cv_noclip(void);
void rect(int x, int y, int w, int h, uint32_t rgb);
void rectA(int x, int y, int w, int h, uint32_t rgb, int alpha);        /* alpha 0-255 */
void frame(int x, int y, int w, int h, uint32_t rgb);                   /* a 1 px outline */
void blit(const Img *im, int x, int y);
void blitA(const Img *im, int x, int y, int alpha);
void blitSub(const Img *im, int sx, int sy, int sw, int sh, int dx, int dy);
void blitSubFlipV(const Img *im, int sx, int sy, int sw, int sh, int dx, int dy);   /* upside down, as ctx.scale(1, -1) */
void blitZoom(const Img *im, int x, int y, int w, int h);               /* nearest neighbour, alpha kept */
void blitRaw(const uint16_t *src, int stride, int w, int h, int x, int y);
void blitScaled(const uint16_t *src, int sw, int sh, int x, int y, int w, int h);
void blitScaledSub(const uint16_t *src, int sstride, int sw, int sh, int x, int y, int w, int h);
void blitCentre(const uint16_t *src, int sw, int sh, int x, int y, int w, int h);   /* as a canvas's drawImage with smoothing off */
void pattern(const Img *im, int x, int y, int w, int h);                /* ctx.createPattern(im, 'repeat'), anchored at the canvas's corner */
void cv_plot(int x, int y, uint16_t c);
Img *img_new(int w, int h, int alpha);                                  /* NULL without the memory */
void img_free(Img *im);

/* ------------------------------------------------------------------ aosgfx.c (assets/link/aosgfx.js; the same names, ag_ for FG.) */
typedef struct { uint32_t ink, navy, blue, blue2, blue3, cyan, cyan4, white, pale2, yellow, gold, red, pink, plum, green, green3, teal, dgrey, grey, silver; } AgColors;
extern const AgColors C;
extern const uint32_t AG_SOULC[4];                                      /* red, blue, yellow, ability */
extern int ag_ok;
#define AG_LH 9
#define AG_GH 7
int ag_init(const uint8_t *rom, size_t len);                            /* 1 when the ROM reads as the right one; the letters work without it */
int ag_width(const char *s);
int ag_text(const char *s, int x, int y, uint32_t col, int scale);      /* returns the end */
void ag_textR(const char *s, int rx, int y, uint32_t col, int scale);
void ag_textC(const char *s, float cx, int y, uint32_t col, int scale); /* cx may end in .5, as the page's x + w / 2 */
const char *ag_fit(const char *s, int w);                               /* one of eight static buffers in turn */
#define AG_LINE 96
int ag_wrap(const char *s, int w, int max, char out[][AG_LINE]);        /* FG.wrap; how many lines. max is out's rows and must be at least 1 */
/* the game's text. Names are kept: the pointers stay good */
const char *ag_str(int n);
const char *ag_soul(int kind, int place);
const char *ag_item(int id);                                            /* "Skeleton soul" for a soul */
const char *ag_about(int id);
const char *ag_area(int a);
const char *ag_bossName(int id);                                        /* any enemy's name */
extern const char *const AG_KIND[4];
extern const int AG_SOULS[4];                                           /* 56 24 35 6 */
#define AG_SOUL 200
static inline int ag_soulId(int kind, int place) { return AG_SOUL + 64 * kind + place; }
static inline int ag_isSoul(int id) { return id > AG_SOUL; }
static inline int ag_soulKind(int id) { return (id - AG_SOUL) >> 6; }
static inline int ag_soulPlace(int id) { return (id - AG_SOUL) & 63; }
/* the castle (FG.world()) */
#define AG_MW 64
#define AG_MH 47
#define AG_REALM 35
#define AG_FOES 113
#define AG_ROOMS 343
typedef struct { short id; uint8_t rar, how; } AgDrop;                  /* how: 0 the soul, 1 the first item, 2 the rarer */
typedef struct { short id; uint16_t hp, xp; uint8_t atk, def, nDrops, boss; AgDrop drops[3]; short nRooms; short *rooms; const char *name; } AgEnemy;
typedef struct { short id; uint8_t a, q; short x, y; short nCells, nEnemies; short *cells; uint8_t enemies[24]; } AgRoom;      /* cells: x, y pairs */
typedef struct { short id, f, x, y, r; uint8_t a, hard, all; } AgItem;
typedef struct { short id, f, x, y, r; uint8_t a; } AgBoss;
typedef struct { short soul; short enemy, item; } AgSource;             /* where a soul comes from, in the page's order (w.souls[id]): an enemy's row, or -1 and an index of items */
typedef struct {
    uint8_t kind[AG_MW * AG_MH], left[AG_MW * AG_MH], top[AG_MW * AG_MH], hidden[AG_MW * AG_MH]; int8_t area[AG_MW * AG_MH]; short room[AG_MW * AG_MH];
    AgEnemy enemies[AG_FOES]; AgRoom rooms[AG_ROOMS]; int nRooms;
    AgItem *items; int nItems; AgBoss bosses[16]; int nBosses;
    struct { uint8_t x, y, left; } secrets[32]; int nSecrets;
    AgSource *sources; int nSources; int total;
} AgWorld;
const AgWorld *ag_world(void);                                          /* made at the first call; NULL without a ROM */
int ag_sources(int soul, const AgSource **first);                       /* how many ways to get a soul; they stand together */
const Img *ag_enemy(int id);                                            /* cut to its ink; NULL when there's none. Up to 24 are kept */
const Img *ag_sky(void);                                                /* 240 x 160 */

/* ------------------------------------------------------------------ the settings (main.c keeps the file) */
enum { KEY3_UP, KEY3_DOWN, KEY3_LEFT, KEY3_RIGHT, KEY3_A, KEY3_B, KEY3_X, KEY3_Y, KEY3_L, KEY3_R, KEY3_ZL, KEY3_ZR, KEY3_START, KEY3_SELECT, KEY3_CUP, KEY3_CDOWN, KEY3_CLEFT, KEY3_CRIGHT, KEY3_N };
enum { ACT_UP, ACT_DOWN, ACT_LEFT, ACT_RIGHT, ACT_B, ACT_A, ACT_SELECT, ACT_START, ACT_TURBO_B, ACT_TURBO_A, ACT_MENU, ACT_FAST, ACT_SAVE, ACT_LOAD, ACT_L, ACT_R, ACT_REWIND, ACT_PANEL, ACT_N };
enum { COMBO_SAVE1, COMBO_LOAD1, COMBO_REWIND, COMBO_FAST, COMBO_N };
enum { WIDE_OFF, WIDE_FILL, WIDE_FULL, WIDE_ONE, WIDE_N };              /* 240; 266 at 1.5x (the whole screen); 284 at the screen's width; 320 at 1:1 */
enum { FRAME_CHAIN, FRAME_SCROLL, FRAME_BAT, FRAME_PEWTER, FRAME_N };       /* the first as it comes, and for whoever had one of the five before 0.3 */
typedef struct {
    uint8_t wide, stretch, integer, bezels;                              /* PICTURE */
    uint8_t light, depth, souls, water, screen, view3, colorfix, blend;  /* GRAPHICS: light 0 off 1 soft 2 full; screen 0 off 1 LCD grid 2 CRT curved 3 CRT flat; view3: depth on the 3D slider */
    uint8_t bossBars, trackPin, stats;                                   /* OVER THE GAME */
    uint8_t overclock, rewind, audio, music, skipLauncher;               /* GAMEPLAY */
    uint8_t reveal, marks, guide, zoom, tabSize, frame, missing, tab;    /* the Link page's own (as.opts, as.tab): zoom 1 or 2, frame FRAME_*, missing: DROPS' filter, tab 0-3 */
    uint8_t devUnlock, codeHealth, menuTour, linkTour;                   /* the tours: 1 seen */
    int8_t key[KEY3_N], comboKey, combo[KEY3_N];                         /* keys3ds.c: a button's ACT_ and COMBO_, or -1 */
    uint8_t smooth;                                                      /* PICTURE, since 0.2. New ones go at the end: main.c reads a shorter file from an older version, and what it lacks stays as it comes */
    uint8_t newFrames;                                                   /* since 0.3, always 1: frame is one of the four; a file without it has one of the older five */
} Prefs;
extern Prefs pf;
void prefs_defaults(void);

/* ------------------------------------------------------------------ keys3ds.c (Keymap.java). A row: ACT_N functions, the combo key, then COMBO_N combos */
#define KEYS_ROWS (ACT_N + 1 + COMBO_N)
extern const char *const KEY3_NAME[KEY3_N];
void keys_defaults(void);
int keys_assign(int key, int row);                                      /* 0 when refused: a combo's key the same as the combo key */
void keys_clear(int row);
const char *keys_row(int row);                                          /* its name */
const char *keys_of(int row);                                           /* "X / Y", "ZL & X", or "" for none; a static buffer */

/* ------------------------------------------------------------------ store.c: the end cards signed (as.hall) */
#define SIG_W 320
#define SIG_H 160
typedef struct { uint32_t t; char date[12], clock[8], time[12], mode[16]; short level, map10, souls, soulsAll, items, itemsAll; uint8_t dev, pad[3]; uint8_t sig[SIG_W * SIG_H / 8]; } Card;   /* t: seconds since 1970, the card's own name; sig: a bit a pixel, the first the lowest */
#define CARDS_MAX 20
int cards_n(void);
const Card *card_at(int i);                                             /* 0 the oldest */
int card_put(const Card *c);                                            /* added, or in place of the one with its t; the oldest goes when full */
int card_delete(uint32_t t);
void cards_load(void);
/* a small file in the app's folder. Written by a thread of its own, so the game never waits for the card */
int store_read(const char *name, void *buf, size_t n);                  /* the bytes read */
void store_write(const char *name, const void *buf, size_t n);

/* ------------------------------------------------------------------ what the screens ask of the app (main.c) */
typedef struct { uint32_t time; const uint16_t *thumb; } AppSlot;      /* thumb: THUMB_W x THUMB_H RGB565, NULL when there's no picture; time: seconds since 1970, 0 empty */
#define APP_SLOTS 4
#define THUMB_W 120
#define THUMB_H 80
const AppSlot *app_slot(int n);                                         /* 1-4 */
int app_save_slot(int n);
int app_load_slot(int n);                                               /* closes the menu; on the launcher it starts the game first */
int app_running(void);                                                  /* 1: the menus are the pause menu */
int app_have_auto(void);
int app_start(int cont);                                                /* 0 when the state couldn't be read */
void app_resume(void);
void app_reset(void);
void app_quit(void);
void app_exit(void);
void app_settings_changed(void);                                        /* after any change to pf */
const char *app_dev(const char *what);                                  /* the playtest codes refill, souls, potions, gold: a short message */
int app_dev_used(void);
int app_have_save(void);
int app_import_name(char *out, size_t n);                               /* the save waiting in the app's folder to be imported (import.sav, .srm, .sps or .xps), 0 none */
int app_import(void);                                                   /* 1 done */
const uint8_t *app_kit(void);                                           /* the title captured on first start (extract.c's layout, with its 8 byte head), or NULL */
int app_kit_state(void);                                                /* 0 none, 1 working, 2 and up ready (up by one each time it's made again) */
int app_music_state(void);                                              /* 0 none, 1 being recorded, 2 ready, 3 failed */
void app_rebuild_kit(void);
void app_rebind(int row);                                               /* the next button pressed goes to this row, or it's cleared after 3 s; menu_rebound says how it went. -1: never mind */
void app_target(int enemy, int item);                                   /* track an item or a soul; 0, 0 nothing */
double app_ms(void);                                                    /* a clock that only goes on, in milliseconds */
uint32_t app_time(void);                                                /* seconds since 1970, local time */

/* ------------------------------------------------------------------ RetroAchievements (ra3ds.c), as the menus see it. The words are in the letters the font draws */
enum { RA_OUT, RA_LOGGING_IN, RA_IN, RA_FAILED };                       /* the player */
enum { RAG_NONE, RAG_LOADING, RAG_IN, RAG_NO_SET, RAG_FAILED };         /* the game's set */
typedef struct { uint8_t there, on, user, game; const char *name, *err, *title, *noSet, *gameErr; int points, unlocked, total; } RaInfo;
typedef struct { uint8_t b, type; int pts; float pct, rarity; uint32_t time; char title[96], desc[256], prog[24], badge[24]; } RaAch;     /* b: rc_client's bucket; time: when it was won, 0 locked */
typedef struct { char title[96], icon[24]; int unlocked, total, points, pointsTotal, n; RaAch list[]; } RaSet;
const RaInfo *ra_info(void);
RaSet *ra_set(void);                                                    /* free()d by the caller; NULL without a set */
const Img *ra_pic(int isIcon, const char *name, int size, int grey, int *more);      /* a kept picture; NULL not here. *more counts what was read from the card in this draw, 3: come again */
void app_ra_on(int on);
void app_ra_login(void);                                                /* asks for the name and the password on the 3DS's own keyboard */
void app_ra_logout(void);

/* ------------------------------------------------------------------ aoslink.c. link_poll on the game's thread between frames, the rest on the page's own */
#define LINK_RAM 1040
typedef struct { uint8_t running, paused, devUsed; uint8_t ram[LINK_RAM]; int last[2], t[5]; uint32_t kills[AG_FOES]; } LinkIn;   /* ram: link.js's FIELDS end to end; last, t, kills: aw_json's */
void link_poll(LinkIn *in);
void link_init(void);
void link_tick(const LinkIn *in);                                       /* 15 times a second, as link.js's setInterval(66). Draws nothing */
void link_draw(uint16_t *fb);                                           /* the page, whole; row-major LINK_W x LINK_H */
int link_moving(void);                                                  /* the panel is sliding: draw again soon */
int link_touch(int down, int x, int y);                                 /* every frame or so with the stylus's state; 1 when the page should be drawn again */
void link_touch_cancel(void);
void link_drawer(void);                                                 /* the LINK PANEL button (window.onDrawer) */
void link_tour(void);                                                   /* LINK TOUR (onMenu's tour) */
void link_opts_changed(void);                                           /* pf's Link settings changed in the menu */

/* ------------------------------------------------------------------ aosmenu.c */
void menu_show(void);                                                   /* the launcher, or the pause menu when a game is running */
void menu_draw(uint16_t *fb);
int menu_tick(void);                                                    /* 20 times a second; 1 when it should be drawn (menu.js draws every other tick) */
enum { MP_UP, MP_DOWN, MP_LEFT, MP_RIGHT, MP_OK, MP_BACK };
void menu_pad(int key);
void menu_touch(int down, int x, int y);                                /* every frame with the stylus's state */
void menu_toast(const char *msg);
void menu_say(const char *msg);                                         /* window.say: a toast, but not on the page that says it anyway */
void menu_refresh(void);                                                /* window.refresh: what the rows go by has changed */
void menu_rebound(int how);                                             /* window.onRebind: the row changed (0), -1 cancelled, -2 refused, -3 cleared */
void menu_top(uint16_t *fb400, int tick);                               /* the launcher's top screen, 400 x 240: the scene and the game's logo */
const Img *kit_logo(void);                                              /* the logo cut from the title (aoskit.js K.logo), with alpha, or NULL */
const Img *kit_pic(void);                                               /* the title, 240 x 160 (K.pic), or NULL */
#ifdef __cplusplus
}
#endif
