/* aosmenu.c - assets/menu/menu.js in C: the launcher, the pause menu and the settings on the bottom screen, at 320 x 240. The same names and the same order as the script where
 * it can be; tests/ctr/menu_parity.py holds the two together. The scene behind is aosscene.c, the title and its logo aoskit.c.
 * Left out, for want of the thing on a 3DS: Change ROM (the app finds it on the card), the touch pad, the two-screen options, the panel's on and off, the crash card. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include "aosmenu_int.h"

#define W LINK_W
#define H LINK_H
#define LH AG_LH
#define GL AG_GH
#ifndef TEXT_LOG
#define TEXT_LOG(s, x, y, w)                                            /* tests/ctr/menuhost.c measures every line with this */
#endif

/* GRAPHICS' rows, in their order: 0 hides the row of an effect this version doesn't have */
enum { FX_LIGHT, FX_DEPTH, FX_SOULS, FX_WATER, FX_SCREEN, FX_VIEW3, FX_COLORS, FX_BLEND, FX_N };
static const uint8_t HAVE[FX_N] = { 1, 1, 1, 1, 1, 1, 1, 1 };

/* ------------------------------------------------------------------ what's on */
enum { P_MAIN, P_STATES, P_CARDS, P_SETTINGS, P_PICTURE, P_LOOKS, P_OVER, P_GAMEPLAY, P_DEV, P_PANEL, P_BUTTONS, P_RA, P_ACH, P_N };
static const struct { const char *name; int up; } PAGES[P_N] = { { "", 0 }, { "Save states", 0 }, { "Signed cards", 0 }, { "Settings", 0 }, { "Picture", P_SETTINGS }, { "Graphics", P_PICTURE },
    { "Over the game", P_PICTURE }, { "Gameplay", P_SETTINGS }, { "Playtest codes", P_GAMEPLAY }, { "Link panel", P_SETTINGS }, { "Controller buttons", P_SETTINGS }, { "RetroAchievements", P_SETTINGS }, { "Achievements", 0 } };
enum { A_RESUME, A_GO, A_CARDS, A_BACK, A_QUIT, A_CONTINUE, A_START, A_EXIT, A_SET, A_RESET, A_TOUR, A_IMPORT, A_KIT, A_DEV, A_KEY, A_KEYS_RESET, A_LINKTOUR, A_RAON, A_RALOGIN, A_RALOGOUT, A_ACH };
typedef struct {
    const char *label, *ask, *help;                                     /* ask: what a second press does. All of these stay good after the page is made again */
    char value[40]; uint8_t act, dim, head; int arg;
    uint8_t *v, first, n, link;                                         /* a setting: where it's kept, its first value and how many; link: the Link page's */
} Row;
#define ROWS 40
static Row rows[ROWS]; static int nRows;
static int isPause, page, sel, scroll, tick, dirty = 1, dragged;
static char toastMsg[64]; static int toastT;
static struct { int page, sel; const char *label; } stack[8]; static int nStack;
static int waiting = -1, waitN; static double waitT0; static char waitLine[80];     /* the CONTROLLER BUTTONS row waiting for its button, and the line under the page meanwhile */
static int seenKit = -1, seenMusic = -1, haveSave, haveImport; static char importHelp[80];

/* asking first: the button turns red and reads Sure?, the line under the column says what a second press does. A second press on it acts; a move, Back, another button, 5 s or the
 * menu shown again lets it go, and a double tap is no answer */
#define ARM_MS 5000
#define DOUBLE_MS 350
static struct { const char *label, *line; double at; } armed;
static void disarm(void) { armed.label = NULL; }
static int isArmed(void) { if (armed.label && app_ms() - armed.at > ARM_MS) disarm(); return armed.label != NULL; }
static int isLauncher(void) { return page == P_MAIN && !isPause; }

static struct { int sel, armN, armAct, armUntil, msgT; char msg[32]; } st;
static void stOpen(void);
static int stArmed(void) { return st.armN && st.armUntil > tick; }
static struct { int at, del, armOn, msgT; uint32_t armT; double armAt; const char *msg; } cd;
static int tourAsked, tourStep = -1;

/* the files on the card are only asked about as a page opens, not at every draw */
static void refreshInfo(void) {
    char name[48] = "";
    haveSave = app_have_save(); haveImport = !isPause && app_import_name(name, sizeof name);
    snprintf(importHelp, sizeof importHelp, "%s, in the app's folder", name);
}

/* ------------------------------------------------------------------ rows */
static Row *row(const char *label, int act, int arg) { Row *r = &rows[nRows < ROWS - 1 ? nRows++ : nRows]; memset(r, 0, sizeof *r); r->label = label; r->act = (uint8_t)act; r->arg = arg; r->help = ""; return r; }
static Row *sub(const char *label, int p, const char *help) { Row *r = row(label, A_GO, p); r->help = help; return r; }
static Row *opt(const char *label, uint8_t *v, int first, int n, const char *const *names, const char *help) {
    Row *r = row(label, A_SET, 0); int k = *v - first; if (k < 0 || k >= n) k = 0;
    r->v = v; r->first = (uint8_t)first; r->n = (uint8_t)n; r->help = help; snprintf(r->value, sizeof r->value, "%s", names[k]);
    return r;
}
static const char *const ONOFF[2] = { "Off", "On" };
static Row *flag(const char *label, uint8_t *v, const char *help) { return opt(label, v, 0, 2, ONOFF, help); }
static void link(Row *r) { r->link = 1; }
static int waitLeft(void) { int s = 3 - (int)((app_ms() - waitT0) / 1000); return s < 1 ? 1 : s; }

static int raSet(void) { const RaInfo *r = ra_info(); return r->on && r->game == RAG_IN; }

static void build(void) {
    static const char *const WIDE[] = { "Off", "Fill 1.5x", "Full width", "1:1" }, *const SHAPE[] = { "Square", "Fill" }, *const LIGHT[] = { "Off", "Soft", "Full" }, *const SCREEN[] = { "Off", "LCD grid", "CRT curved", "CRT flat" },
        *const MUSIC[] = { "Off", "Title theme" }, *const TABS[] = { "Normal", "Large", "Larger" }, *const FRAMES[] = { "Chain", "Scrolls", "Bats", "Pewter" }, *const ZOOM[] = { "X1", "X2" };
    static const char *const WIDE_HELP[] = { "The game's own 240 x 160", "266 x 160, the whole screen", "284 x 160, a little smaller", "320 x 160, small and sharp" };
    nRows = 0;
    switch (page) {
    case P_MAIN:
        if (isPause) {
            row("Resume", A_RESUME, 0); row("Save states", A_GO, P_STATES);
            if (raSet()) row("Achievements", A_ACH, 0);
            if (cards_n()) row("Signed cards", A_CARDS, 0);
            row("Settings", A_GO, P_SETTINGS); row("Quit to title", A_QUIT, 0);
        } else {
            int au = app_have_auto();
            if (au) row("Continue", A_CONTINUE, 0);
            row("Start game", A_START, 0)->ask = au ? "Press again. Your saves stay" : NULL;
            row("Save states", A_GO, P_STATES); row("Settings", A_GO, P_SETTINGS); row("Exit", A_EXIT, 0);
        }
        return;
    case P_STATES: case P_CARDS: case P_ACH: break;                                 /* drawn and driven by their own pages; Back only keeps sel and the list sane */
    case P_SETTINGS:
        sub("Picture", P_PICTURE, "Wide picture, shape, borders"); sub("Gameplay", P_GAMEPLAY, "Speed, rewind, sound, your save"); sub("Link panel", P_PANEL, "Tabs, the guide, the map");
        sub("Controller buttons", P_BUTTONS, "Which button does what");
        if (ra_info()->there) strcpy(sub("RetroAchievements", P_RA, "From retroachievements.org")->value, ONOFF[ra_info()->on != 0]);
        if (!isPause && cards_n()) row("Signed cards", A_CARDS, 0)->help = "The end cards you signed";      /* the pause menu has it on its first page */
        break;
    case P_RA: {                                                        /* softcore, off at first (Dual Playbook 13). raLines go under the rows */
        const RaInfo *r = ra_info(); strcpy(row("RetroAchievements", A_RAON, 0)->value, ONOFF[r->on != 0]);
        if (r->user == RA_IN) row("Log out", A_RALOGOUT, 0); else row(r->user == RA_LOGGING_IN ? "Logging in..." : "Log in", A_RALOGIN, 0)->dim = r->user == RA_LOGGING_IN;
        if (raSet()) row("Achievements", A_ACH, 0);
        break; }
    case P_PICTURE:
        opt("Wide picture", &pf.wide, 0, WIDE_N, WIDE, WIDE_HELP[pf.wide < WIDE_N ? pf.wide : 0]);
        opt("Picture shape", &pf.stretch, 0, 2, SHAPE, "Square pixels, or fill the screen");
        flag("Smooth scaling", &pf.smooth, "Even letters. Off: hard pixels"); flag("Integer scale", &pf.integer, "Even pixels, smaller picture"); flag("Borders", &pf.bezels, "A stone frame round the picture");
        sub("Graphics", P_LOOKS, "Light, water, LCD or CRT"); sub("Over the game", P_OVER, "Boss HP, the drop you track, FPS");
        break;
    case P_LOOKS: {
        const uint8_t on[] = { pf.light, pf.depth, pf.souls, pf.water, pf.screen, pf.view3 }; int any = 0;
        for (int i = FX_LIGHT; i <= FX_VIEW3; i++) if (HAVE[i] && on[i]) any = 1;
        if (HAVE[FX_LIGHT]) opt("Light and mood", &pf.light, 0, 3, LIGHT, "Flames and spells light rooms");
        if (HAVE[FX_DEPTH]) flag("Layered depth", &pf.depth, "Walls set back, with shadows");
        if (HAVE[FX_SOULS]) flag("Souls and hits", &pf.souls, "Sparks, rings and glows");
        if (HAVE[FX_WATER]) flag("Water and shine", &pf.water, "Water moves, floors reflect");
        if (HAVE[FX_SCREEN]) opt("Screen look", &pf.screen, 0, 4, SCREEN, "The game as on an LCD or a CRT");
        if (HAVE[FX_VIEW3]) flag("3D slider (experimental)", &pf.view3, "Rooms get depth on a New 3DS");
        if (HAVE[FX_COLORS]) flag("GBA LCD colors", &pf.colorfix, "Colors as the GBA showed them");
        if (HAVE[FX_BLEND] && !any) flag("Frame blend", &pf.blend, "Mixes frames, as the GBA did");        /* the effects draw each frame whole */
        break; }
    case P_OVER:
        flag("Boss HP", &pf.bossBars, "A bar for the boss you fight"); flag("Tracked drop", &pf.trackPin, "Your kills for it, at the top right"); flag("Show FPS", &pf.stats, "The frame rate, in the corner");
        break;
    case P_GAMEPLAY: {
        int kit = app_kit_state(), mu = app_music_state(), busy = kit == 1 || mu == 1;
        flag("No slowdown", &pf.overclock, "Extra speed in busy rooms"); flag("Rewind", &pf.rewind, "Hold Rewind to go back"); flag("Game sound", &pf.audio, "The game's music and sound");
        opt("Menu music", &pf.music, 0, 2, MUSIC, mu == 1 ? "Being recorded from your ROM" : mu == 3 ? (isPause ? "Not recorded" : "Not recorded. Capture again below") : "The title theme, on the launcher");
        flag("Skip launcher", &pf.skipLauncher, "Straight into your last game");
        if (isPause) { Row *r = row("Reset game", A_RESET, 0); r->ask = "Unsaved play will be lost"; r->help = "As the GBA off and on"; }
        else {
            row("App tour", A_TOUR, 0)->help = "A short tour of the launcher";
            if (haveImport) { Row *r = row("Import save", A_IMPORT, 0); r->ask = haveSave ? "Replaces the save in the app" : NULL; r->help = importHelp; }
            Row *r = row(kit == 1 ? "Capturing the title..." : busy ? "Recording the music..." : "Capture title again", A_KIT, 0);       /* the picture, then the music */
            r->dim = (uint8_t)busy; r->ask = "Press again. It takes a moment"; r->help = "The logo and the music, from the ROM";
        }
        if (pf.devUnlock) sub("Playtest codes", P_DEV, "Cheats for testing");
        break; }
    case P_DEV:
        flag("Infinite HP", &pf.codeHealth, "Your HP stays full"); row("Refill", A_DEV, 0)->help = "HP and MP, full"; row("All souls", A_DEV, 1)->help = "One of each, all 120";
        row("Nine of each item", A_DEV, 2)->help = "Potions and food"; row("More gold", A_DEV, 3)->help = "50000 more";
        break;
    case P_PANEL:                                                       /* the Link page's own settings */
        link(opt("Tab size", &pf.tabSize, 0, 3, TABS, "How tall the Link's tabs are")); link(opt("Map border", &pf.frame, 0, FRAME_N, FRAMES, "The frame round the map"));
        link(flag("Guide", &pf.guide, "Where to go next, on the map")); link(flag("Map marks", &pf.marks, "Items, bosses, secrets")); link(flag("All rooms", &pf.reveal, "The whole map, unseen too"));
        link(opt("Map zoom", &pf.zoom, 1, 2, ZOOM, "X2: map squares twice as big"));
        if (isPause) row("Link tour", A_LINKTOUR, 0)->help = "The Link's tour, again";                       /* in play only: the Link's page is quiet otherwise */
        break;
    case P_BUTTONS:                                                     /* every function, then the combos: the combo key and what each button does with it held */
        for (int i = 0; i < KEYS_ROWS; i++) {
            if (i == ACT_N) row("Combos", A_BACK, 0)->head = 1;
            Row *r = row(keys_row(i), A_KEY, i); const char *k = keys_of(i);
            if (waiting == i) snprintf(r->value, sizeof r->value, "Press a button %d", waitLeft()); else snprintf(r->value, sizeof r->value, "%s", k[0] ? k : "None");
        }
        row("Back to defaults", A_KEYS_RESET, 0);
        break;
    }
    row("Back", A_BACK, 0);
}
/* past the dim rows and the headings */
static int firstSelectable(void) { for (int i = 0; i < nRows; i++) if (!rows[i].head && !rows[i].dim) return i; return 0; }
static void rebuild(void) { build(); if (sel < 0 || sel >= nRows || rows[sel].head) sel = firstSelectable(); }
static int pickRow(const char *label) { for (int i = 0; label && i < nRows; i++) if (!strcmp(rows[i].label, label)) { sel = i; return 1; } return 0; }
/* window.refresh: rows come and go under a page that stays open, and the cursor stays on its own */
static void keepRow(void) { const char *was = sel >= 0 && sel < nRows ? rows[sel].label : NULL; rebuild(); if (was && strcmp(rows[sel].label, was)) pickRow(was); }

static void go(int p) {
    disarm();
    if (nStack < 8) { stack[nStack].page = page; stack[nStack].sel = sel; stack[nStack++].label = sel >= 0 && sel < nRows ? rows[sel].label : NULL; }
    page = p; sel = 0; scroll = 0; refreshInfo(); rebuild();
    if (p == P_STATES) stOpen();
}
static void back(void) {
    if (waiting >= 0) { waiting = -1; app_rebind(-1); menu_toast("Not changed"); rebuild(); return; }
    if (isArmed()) { disarm(); return; }
    if (page == P_STATES && stArmed()) { st.armN = 0; return; }        /* Back clears an armed button first */
    st.armN = 0;
    if (!nStack) { if (isPause) app_resume(); return; }
    /* on the row that opened the page, by its name: rows come and go, and then it's the row now in its place */
    nStack--; page = stack[nStack].page; sel = 0; scroll = 0; refreshInfo(); rebuild();
    if (!pickRow(stack[nStack].label)) sel = stack[nStack].sel >= nRows ? nRows - 1 : stack[nStack].sel < 0 ? 0 : stack[nStack].sel;
    if (rows[sel].head) sel = firstSelectable();
}
void menu_toast(const char *m) { snprintf(toastMsg, sizeof toastMsg, "%s", ag_fit(m, W - 30)); toastT = tick + 40; dirty = 1; }
void menu_show(void) {
    isPause = app_running(); page = P_MAIN; sel = -1; scroll = 0; nStack = 0; disarm(); st.armN = 0; cd.armOn = 0; waiting = -1; dirty = 1;
    refreshInfo(); rebuild();
}
void menu_rebound(int how) {
    waiting = -1; rebuild(); dirty = 1;
    if (how == -1) menu_toast("Not changed"); else if (how == -2) menu_toast("Not changed: that is the combo key"); else if (how == -3) menu_toast("Cleared: no button");
}

static int sigMade;
static void openAch(void);
static void openCards(void) { go(P_CARDS); cd.at = 0; cd.del = cd.armOn = cd.msgT = sigMade = 0; }
static void doRow(const Row *r, int dir) {
    static const char *const DEV[4] = { "refill", "souls", "potions", "gold" };
    switch (r->act) {
    case A_RESUME: app_resume(); break;
    case A_GO: go(r->arg); break;
    case A_CARDS: openCards(); break;
    case A_BACK: back(); break;
    case A_QUIT: app_quit(); break;
    case A_CONTINUE: if (!app_start(1)) menu_toast("Load failed"); break;
    case A_START: app_start(0); break;
    case A_EXIT: app_exit(); break;
    case A_SET: {
        int k = *r->v - r->first + (dir < 0 ? -1 : 1); if (k < 0) k = r->n - 1; if (k >= r->n) k = 0;
        *r->v = (uint8_t)(r->first + k); app_settings_changed(); if (r->link) link_opts_changed();
        break; }
    case A_RESET: app_reset(); break;
    case A_TOUR: nStack = 0; page = P_MAIN; sel = 0; scroll = 0; tourAsked = 1; tourStep = 0; break;        /* back to the launcher, at the first step */
    case A_IMPORT: menu_toast(app_import() ? "Save imported: pick Start game" : "Import failed"); refreshInfo(); break;
    case A_KIT: if (!r->dim) { app_rebuild_kit(); menu_toast("Capturing from the ROM"); } break;
    case A_DEV: menu_toast(app_dev(DEV[r->arg & 3])); break;
    case A_KEY: {
        const char *ck = pf.comboKey >= 0 && pf.comboKey < KEY3_N ? KEY3_NAME[pf.comboKey] : NULL;
        if (r->arg > ACT_N && !ck) { menu_toast("Set the combo key first"); break; }
        if (waiting == r->arg) { back(); break; }                       /* touched again: every button could be the new one, so the stylus is what leaves it as it is */
        waiting = r->arg; waitT0 = app_ms(); waitN = 3; app_rebind(r->arg);
        /* on the line, not a toast: here a toast would lie over the row */
        if (r->arg > ACT_N) snprintf(waitLine, sizeof waitLine, "Button to use with %s. Tap to keep the old one", ck); else strcpy(waitLine, r->arg == ACT_N ? "Press the new combo key. Tap to keep the old one" : "Press it, or wait to clear it. Tap to keep the old one");
        break; }
    case A_KEYS_RESET: keys_defaults(); app_settings_changed(); menu_toast("Defaults restored"); break;
    case A_LINKTOUR: link_tour(); app_resume(); break;
    case A_RAON: app_ra_on(!ra_info()->on); break;
    case A_RALOGIN: if (!r->dim) app_ra_login(); break;
    case A_RALOGOUT: app_ra_logout(); break;
    case A_ACH: openAch(); break;
    }
}
static void pick(int i, int dir) {
    if (i < 0 || i >= nRows || rows[i].head) return;
    const Row r = rows[i];                                              /* a copy: doing it may make the rows again */
    if (isArmed() && strcmp(armed.label, r.label)) disarm();
    if (armed.label) { if (app_ms() - armed.at < DOUBLE_MS) return; disarm(); doRow(&r, dir); return; }
    if (r.ask && !r.dim) { armed.label = r.label; armed.line = r.ask; armed.at = app_ms(); return; }
    doRow(&r, dir);
}

/* ------------------------------------------------------------------ drawing: letters by their top, in a colour; cx2 is twice the middle, as the page's x + w / 2 */
static uint16_t *fbNow;
static void txt(const char *s, int x, int y, uint32_t col) { TEXT_LOG(s, x, y, ag_width(s)); ag_text(s, x, y, col, 1); }
static void txtC(const char *s, int cx2, int y, uint32_t col) { txt(s, (cx2 - ag_width(s) + 1) >> 1, y, col); }
static void txtR(const char *s, int rx, int y, uint32_t col) { txt(s, rx - ag_width(s), y, col); }
#define GOLD C.yellow
#define GRAY C.pale2
#define BLUE C.cyan
#define WHITE C.white
/* a see-through fill, cut to the GBA's colours: a table a channel, for the few colours there are */
static void rectMix(int x, int y, int w, int h, uint32_t rgb, unsigned a) {
    uint16_t R[32], G[32], B[32];
    if (x < 0) { w += x; x = 0; }
    if (y < 0) { h += y; y = 0; }
    if (x + w > W) w = W - x;
    if (y + h > H) h = H - y;
    if (w <= 0 || h <= 0) return;
    for (unsigned v = 0; v < 32; v++) {
        unsigned g = q5(mix8(w8(v), rgb >> 8 & 255, a));
        R[v] = (uint16_t)(q5(mix8(w8(v), rgb >> 16 & 255, a)) << 11); G[v] = (uint16_t)((g << 1 | g >> 4) << 5); B[v] = (uint16_t)q5(mix8(w8(v), rgb & 255, a));
    }
    for (; h > 0; h--, y++) { uint16_t *d = fbNow + y * W + x; for (int i = w; i > 0; i--, d++) *d = R[*d >> 11] | G[*d >> 6 & 31] | B[*d & 31]; }
}
/* deep blue glass with a silver-blue edge, after the game's own menus */
static void panel(int x, int y, int w, int h) {
    rect(x, y, w, h, C.navy); frame(x, y, w, h, C.cyan4);
    rect(x, y, 4, 1, C.cyan); rect(x, y, 1, 4, C.cyan); rect(x + w - 4, y + h - 1, 4, 1, C.cyan); rect(x + w - 1, y + h - 4, 1, 4, C.cyan);
}

enum { H_ROW, H_ST, H_CARD, H_TOUR, H_ACH, H_BLOCK };
typedef struct { int x, y, w, h, kind, arg; } Hit;
static Hit hit[ROWS + 8]; static int nHit;
static void addHit(int x, int y, int w, int h, int kind, int arg) { if (nHit < ROWS + 8) hit[nHit++] = (Hit){ x, y, w, h, kind, arg }; }

/* ------------------------------------------------------------------ the standard layout (Dual Playbook 05): one centred column of buttons, all the same width; above it the logo with DUAL
 * under it, or the page's name; under it a line; at the foot the version. A page fits in steps: the buttons closer together, then the logo at half its size, then DUAL given up, then two
 * columns (down past a column's foot goes on at the next one's top), last one column that scrolls */
#define COLGAP 4
static const uint8_t STEPS[5][2] = { { 18, 15 }, { 16, 14 }, { 14, 12 }, { 13, 11 }, { 12, 10 } };           /* a row's step, a button's height */
enum { HEAD_PAGE, HEAD_LOGO, HEAD_HALF, HEAD_NAME };
typedef struct { int kind, w, h, dual, from, to; } Head;               /* from, to: which of STEPS it may go with */
typedef struct { int cols, pitch, bh, colW, deep, x0, y0, blockW, blockH, headY, dualY, lineY, footY, lines, scroll, visible; Head head; short at[ROWS][2]; Box box; } Plan;
static int imin(int a, int b) { return a < b ? a : b; }
static int imax(int a, int b) { return a > b ? a : b; }

static int heads(int main, Head *o) {
    const Img *big = kit_logo(), *half = kit_half();
    if (!main) { o[0] = (Head){ HEAD_PAGE, 0, 9, 0, 0, 4 }; return 1; }
    if (big) {
        o[0] = (Head){ HEAD_LOGO, big->w, big->h, 1, 0, 2 }; o[1] = (Head){ HEAD_HALF, half->w, half->h, 1, 0, 4 }; o[2] = (Head){ HEAD_HALF, half->w, half->h, 0, 2, 4 };
        return 3;
    }
    int nw = ag_width(LOGO_NAME) * 2;
    o[0] = (Head){ HEAD_NAME, nw, 16, 1, 0, 4 }; o[1] = (Head){ HEAD_NAME, nw, 16, 0, 2, 4 };
    return 2;
}
/* each item's column and row; 0 if they need more than cols */
static int flow(Plan *p, const Row *it, int n, int cols, int per) {
    int c = 0, r = 0, deep = 0;
    for (int i = 0; i < n; i++) {
        if (r >= per || (cols > 1 && it && it[i].head && r > 0)) { c++; r = 0; }
        p->at[i][0] = (short)c; p->at[i][1] = (short)r; r++; deep = imax(deep, r);
    }
    p->cols = c + 1; p->deep = deep;
    return c < cols;
}
/* where a page's parts go: n rows (it: NULL when none is a heading), labW the widest button's words, its headers, lines held under the column, most columns allowed */
static void plan(Plan *p, const Row *it, int n, int labW, const Head *hs, int nh, int lines, int most) {
    const int footY = H - 10, main = hs[0].kind != HEAD_PAGE, one = imin(W - 8, imax(main ? 108 : 148, labW + 20)) & ~1, under = lines ? 4 + lines * LH : 2;
    const uint8_t *step = STEPS[2]; const Head *h = &hs[nh - 1]; int colW = one, found = 0;
    if (n < 1) n = 1;
    #define OVER(h) (2 + (h)->h + ((h)->dual ? LH : 0) + 4)
    p->scroll = p->visible = 0;
    for (int cols = 1; cols <= most && !found; cols++) for (int k = 0; k < nh && !found; k++) for (int s = hs[k].from; s <= hs[k].to && !found; s++) {
        colW = cols == 1 ? one : imin(one, (W - 8 - (cols - 1) * COLGAP) / cols) & ~1;
        if (cols > 1 && colW < labW + 8) continue;
        h = &hs[k]; step = STEPS[s];
        int room = footY - 2 - OVER(h) - under + step[0] - step[1], most1 = room < 0 ? 0 : room / step[0];
        for (int per = (n + cols - 1) / cols; per <= most1 && !found; per++) found = flow(p, it, n, cols, per);
    }
    if (!found) {
        h = &hs[nh - 1]; step = STEPS[2]; colW = imin(one, W - 24) & ~1;                    /* room at its right for the arrows */
        p->scroll = 1; p->visible = imax(1, (footY - 2 - OVER(h) - under + step[0] - step[1]) / step[0]);
        p->cols = 1; p->deep = imin(n, p->visible);
        for (int i = 0; i < n; i++) { p->at[i][0] = 0; p->at[i][1] = (short)i; }
    }
    p->pitch = step[0]; p->bh = step[1]; p->head = *h; p->colW = colW; p->lines = lines; p->footY = footY;
    p->blockW = p->cols * colW + (p->cols - 1) * COLGAP; p->blockH = p->deep * step[0] - (step[0] - step[1]);
    int spare = imax(0, footY - 2 - (OVER(h) + p->blockH + under));
    p->headY = 2 + imin(spare >> 2, 16); p->y0 = p->headY - 2 + OVER(h);
    if (main) p->y0 += imin(spare >> 3, 6);                            /* a roomy screen: the column a little under its logo */
    p->x0 = (W - p->blockW) >> 1; p->dualY = p->headY + h->h + 2; p->lineY = p->y0 + p->blockH + 4;
}
/* The launcher's plan, held for its most rows and widest labels, so nothing moves as rows come and go. The scene's box goes beside the logo and column or under them, whichever is squarer */
#define LAUNCH_ROWS 5
static const char *const LAUNCH_LABELS[LAUNCH_ROWS] = { "Continue", "Start game", "Save states", "Settings", "Exit" };
static const Plan *layout(void) {
    static Plan P; static int key = -1; const Img *lg = kit_logo(); int k = lg ? lg->w << 8 | lg->h : 0;
    if (key == k) return &P;
    Head hs[3]; int nh = heads(1, hs), labW = 0, best = 0; key = k;
    for (int i = 0; i < LAUNCH_ROWS; i++) labW = imax(labW, ag_width(LAUNCH_LABELS[i]));
    plan(&P, NULL, LAUNCH_ROWS, labW, hs, nh, 1, 2);
    int bx = P.x0 + P.blockW + 6, hx = imax(bx, ((W + P.head.w) >> 1) + 4), by = P.lineY + LH + 2;
    const Box b[3] = { { bx, P.y0, W - bx - 4, P.footY - 3 - P.y0 }, { hx, 4, W - hx - 4, P.footY - 7 }, { 4, by, W - 8, P.footY - 3 - by } };      /* beside the column; beside the logo too; under the line */
    #define SQ(b) imin((b).w, (b).h)
    for (int i = 1; i < 3; i++) if (SQ(b[i]) > SQ(b[best])) best = i;
    P.box = b[best];
    if (SQ(P.box) < 40) P.box = (Box){ W >> 1, 4, (W >> 1) - 4, imax(40, P.footY - 7) };                      /* no room: behind the right half */
    return &P;
}
/* the launcher's rows in its fixed plan: the fewest of its columns that hold them, balanced; the column's top where the plan has it */
static void arrange(Plan *p, const Plan *L, int n) {
    int cols = 1; *p = *L;
    while (cols < L->cols && (n + cols - 1) / cols > L->deep) cols++;
    int per = (n + cols - 1) / cols;
    for (int i = 0; i < n; i++) { p->at[i][0] = (short)(i / per); p->at[i][1] = (short)(i % per); }
    p->cols = (n + per - 1) / per; p->deep = per; p->blockW = p->cols * L->colW + (p->cols - 1) * COLGAP; p->x0 = (W - p->blockW) >> 1;
    p->blockH = per * L->pitch - (L->pitch - L->bh); p->lineY = L->y0 + p->blockH + 4;
}

/* "Settings - Picture": the way to a page, as much of it as fits */
static const char *heading(int p) {
    static char way[96]; char t[96];
    snprintf(way, sizeof way, "%s", PAGES[p].name);
    for (p = PAGES[p].up; p; p = PAGES[p].up) { snprintf(t, sizeof t, "%s - %.60s", PAGES[p].name, way); if (ag_width(t) > W - 8) break; memcpy(way, t, sizeof way); }
    return way;
}
static const char *footText(void) {
    if (page == P_RA) return "v" VERSION_3DS " - rcheevos, MIT - New 3DS";
    static const char *const T[] = { "v" VERSION_3DS " - mGBA core, MPL 2.0 - New 3DS", "v" VERSION_3DS " - mGBA, MPL 2.0 - New 3DS", "v" VERSION_3DS " - mGBA - New 3DS", "v" VERSION_3DS " - New 3DS" };
    for (int i = 0; i < 4; i++) if (ag_width(T[i]) <= W - 8) return T[i];
    return "v" VERSION_3DS;
}
/* how wide a row's button needs to be: "Name: value" for a setting, the name alone for a page or an action, the key at the right on CONTROLLER BUTTONS */
static int buttonW(const Row *r) { return ag_width(r->label) + (!r->head && r->value[0] ? (page == P_BUTTONS ? 10 : ag_width(":") + 4) + ag_width(r->value) : 0); }
static uint32_t valueInk(const Row *r, const char *v) { return page == P_BUTTONS && waiting >= 0 && waiting == r->arg ? (tick >> 3 & 1 ? GOLD : WHITE) : !strcmp(v, "Off") ? GRAY : !strcmp(v, "On") ? C.green : BLUE; }
enum { B_PLAIN, B_DIM, B_ARMED };
/* a button's glass: navy with a silver-blue edge, bright round the cursor's, red when a press asks first, dark when there's nothing to do */
static void box(int x, int y, int w, int h, int on, int state) {
    rect(x, y, w, h, state == B_ARMED ? C.pink : on ? C.cyan : state == B_DIM ? C.blue3 : C.cyan4);
    rect(x + 1, y + 1, w - 2, h - 2, state == B_ARMED ? C.plum : C.navy);
    if (on && state != B_ARMED) { rect(x + 1, y + 1, 2, h - 2, C.gold); rect(x + w - 3, y + 1, 2, h - 2, C.gold); rect(x + 3, y + 1, w - 6, h - 2, mix(C.navy, C.gold, 51)); }      /* the cursor's gold, at both ends */
}
static void drawButton(int x, int y, int w, int h, const Row *r, int on, int state) {
    box(x, y, w, h, on, state);
    int ty = y + ((h - GL) >> 1), lw = ag_width(r->label), cw = ag_width(":"); uint32_t ink = state == B_DIM ? GRAY : on ? GOLD : WHITE;
    if (state == B_ARMED) { txtC("Sure?", 2 * x + w, ty, WHITE); return; }
    if (!r->value[0]) { txtC(ag_fit(r->label, w - 8), 2 * x + w, ty, ink); return; }
    if (page == P_BUTTONS) {                                            /* the function at the left, its key at the right */
        const char *v = ag_fit(r->value, w - 16 - lw);
        txt(r->label, x + 5, ty, ink); txtR(v, x + w - 5, ty, valueInk(r, v));
        return;
    }
    const char *v = ag_fit(r->value, w - 8 - lw - cw - 4); int tw = lw + 1 + cw + 4 + ag_width(v), tx = (2 * x + w - tw + 1) >> 1;
    txt(r->label, tx, ty, ink); txt(":", tx + lw + 1, ty, ink); txt(v, tx + lw + 1 + cw + 4, ty, state == B_DIM ? GRAY : valueInk(r, v));
}
/* the logo, or the game's name at twice its letters' size, with DUAL under it; or the page's name */
static void drawHead(const Plan *p) {
    const Head *h = &p->head; int x = (W - h->w) >> 1;
    if (h->kind == HEAD_PAGE) { txtC(heading(page), W, p->headY + 1, GOLD); return; }
    if (h->kind == HEAD_NAME) { ag_text(LOGO_NAME, x + 1, p->headY + 1, C.navy, 2); ag_text(LOGO_NAME, x, p->headY, C.yellow, 2); }
    else blit(h->kind == HEAD_HALF ? kit_half() : kit_logo(), x, p->headY);
    if (h->dual) { txtC("D U A L", W + 2, p->dualY + 1, C.navy); txtC("D U A L", W, p->dualY, BLUE); }
}

/* ------------------------------------------------------------------ the launcher's app tour (Dual Playbook 14): once by itself the first time the launcher shows, then from App tour under
 * Settings, Gameplay. Each step frames a row or line in gold, dims the rest and says what it does; the pad works it too */
enum { T_NONE = -1, T_LINE = -2, T_FOOT = -3 };                         /* what a step frames, or a row's place */
typedef struct { const char *title, *words; int frame; } Step;
static Box rowBox[ROWS], lineBox, footBox;
static int tourOn(void) { return tourStep >= 0 && isLauncher() && !isArmed() && waiting < 0; }
static int findRow(const char *l) { for (int i = 0; i < nRows; i++) if (!strcmp(rows[i].label, l)) return i; return T_NONE; }
static int tourSteps(Step *s) {
    int n = 0, au = findRow("Continue");
    s[n++] = (Step){ "Welcome", "Aria of Sorrow Dual plays the game on the top screen, wide if you like, with the Link screen on this one: the castle map, enemy drops, bosses and souls.", T_NONE };
    s[n++] = (Step){ "Your ROM", "This line says which ROM is in. The app finds it on the SD card by itself.", T_LINE };
    if (au >= 0) s[n++] = (Step){ "Continue", "Carries on from where you last left the game. The app keeps your place each time you leave.", au };
    s[n++] = (Step){ "Start game", au >= 0 ? "Starts from the game's title screen. It asks first: Continue's old place is lost when you next leave." : "Starts the game from its title screen, where you pick a save file.", findRow("Start game") };
    s[n++] = (Step){ "Save states", "Your four slots, each with a picture. Pick Load twice on one to start from it.", findRow("Save states") };
    s[n++] = (Step){ "Settings", "The wide picture, the Link panel, the buttons, your save file and more. App tour, under Gameplay, shows this tour again.", findRow("Settings") };
    s[n++] = (Step){ "Exit", "Closes the app.", findRow("Exit") };
    s[n++] = (Step){ "Version", "The app's version, its emulator, and the console it's made for.", T_FOOT };
    s[n++] = (Step){ "In play", "In play, press SELECT and START together, or ZR, to open the pause menu. In menus the pad moves, A picks and B goes back, or tap with the stylus.", T_NONE };
    s[n++] = (Step){ "The Link screen", "The Link screen has its own tour. It starts by itself the first time you play, and Settings, Link panel in the pause menu shows it again.", T_NONE };
    return n;
}
#define STEPS_MAX 12
static void tourMark(void) { if (!pf.menuTour) { pf.menuTour = 1; app_settings_changed(); } }
static void tourMaybeStart(void) { if (tourAsked || tourStep >= 0 || isArmed() || app_kit_state() == 1 || pf.menuTour) return; tourAsked = 1; tourStep = 0; }
static void tourNext(void) { Step s[STEPS_MAX]; if (++tourStep >= tourSteps(s)) { tourStep = -1; tourMark(); } }
static void tourBack(void) { if (--tourStep < 0) tourMark(); }
/* before the rows are drawn: the cursor on the row the step is about */
static void tourCursor(void) { Step s[STEPS_MAX]; if (tourOn() && tourStep < tourSteps(s) && s[tourStep].frame >= 0) sel = s[tourStep].frame; }
/* last in the draw: the dim, the gold frame, the catch-all, the card where it fits, then its two buttons */
static void drawTour(void) {
    Step steps[STEPS_MAX]; int n = tourSteps(steps); char L[12][AG_LINE];
    if (tourStep >= n) { tourStep = -1; return; }
    const Step *s = &steps[tourStep]; const uint32_t edge = gba(0xffd23c); Box p = { 0, 0, 0, 0 };
    if (s->frame != T_NONE) {
        const Box f = s->frame == T_LINE ? lineBox : s->frame == T_FOOT ? footBox : rowBox[s->frame];
        if (f.w) { p.x = imax(3, f.x); p.y = imax(3, f.y); p.w = imin(W - 3, f.x + f.w) - p.x; p.h = imin(H - 3, f.y + f.h) - p.y; }
    }
    if (p.w) {
        int hx = p.x - 3, hy = p.y - 3, hw = p.w + 6, hh = p.h + 6;
        rectMix(0, 0, W, hy, 0, 153); rectMix(0, hy + hh, W, H - hy - hh, 0, 153); rectMix(0, hy, hx, hh, 0, 153); rectMix(hx + hw, hy, W - hx - hw, hh, 0, 153);
        rect(p.x - 3, p.y - 3, p.w + 6, 2, edge); rect(p.x - 3, p.y + p.h + 1, p.w + 6, 2, edge); rect(p.x - 3, p.y - 1, 2, p.h + 2, edge); rect(p.x + p.w + 1, p.y - 1, 2, p.h + 2, edge);
    } else rectMix(0, 0, W, H, 0, 153);
    addHit(0, 0, W, H, H_BLOCK, 0);                                     /* taps reach only the card's buttons */
    const int bh = 11; int cw = imin(W - 16, 240), nl = ag_wrap(s->words, cw - 20, 12, L), ch = 28 + bh + nl * LH, cx = (W - cw) >> 1, cy;
    if (!p.w) cy = (H - ch) >> 1;
    else {
        int above = p.y - 6, below = H - (p.y + p.h + 4) - 2, fitA = above >= ch + 2, fitB = below >= ch + 2;
        if (fitA && (above >= below || !fitB)) { cy = (p.y - 4 - ch + 1) >> 1; cy = imax(2, imin(cy, p.y - 6 - ch)); }
        else if (fitB) { int top = p.y + p.h + 4; cy = top + ((H - top - ch + 1) >> 1); cy = imax(top + 2, imin(cy, H - 2 - ch)); }
        else {                                                          /* beside, the wider side first, level with the part's middle */
            int left = p.x - 6, right = W - (p.x + p.w + 4) - 2, atR = right >= left, room = imin(240, (atR ? right : left) - 2);
            if (room < 120) cy = above >= below ? 2 : imax(2, H - 2 - ch);           /* no room beside the column either: at the edge, never off the screen */
            else {
                cw = room; nl = ag_wrap(s->words, cw - 20, 12, L); ch = 28 + bh + nl * LH;
                cx = atR ? p.x + p.w + 6 : p.x - 6 - cw; cy = imax(2, imin(H - 2 - ch, (2 * p.y + p.h - ch + 1) >> 1));
            }
        }
    }
    char no[24]; snprintf(no, sizeof no, "%d/%d", tourStep + 1, n);
    panel(cx, cy, cw, ch);
    txt(s->title, cx + 10, cy + 6, GOLD); txtR(no, cx + cw - 10, cy + 6, GRAY);
    for (int i = 0; i < nl; i++) txt(L[i], cx + 10, cy + 18 + i * LH, WHITE);
    int bw = imax(44, ag_width("Back") + 16), by = cy + ch - 7 - bh;
    for (int i = 0; i < 2; i++) {
        int x = i ? cx + cw - 7 - bw : cx + 7;
        rect(x, by, bw, bh, i ? edge : C.cyan4); rect(x + 1, by + 1, bw - 2, bh - 2, i ? C.green3 : C.navy);
        txtC(i ? (tourStep == n - 1 ? "Done" : "Next") : tourStep ? "Back" : "Skip", 2 * x + bw, by + 2, i ? GOLD : WHITE);
        addHit(x, by, bw, bh, H_TOUR, i);
    }
}

/* ------------------------------------------------------------------ RetroAchievements */
/* wrapPx: lines at most w wide (a longer word is cut), at most max of them, the last ending "..." if cut. How many */
static int wrapPx(const char *s, int w, int max, char out[][AG_LINE]) {
    char line[AG_LINE] = "", wd[AG_LINE], t[2 * AG_LINE + 2]; int n = 0, more = 0;
    #define PUSH(l) do { if (n < max) snprintf(out[n++], AG_LINE, "%s", l); else more = 1; } while (0)
    while (!more) {
        while (*s == ' ') s++;
        if (!*s) break;
        size_t k = 0; while (*s && *s != ' ') { if (k + 1 < sizeof wd) wd[k++] = *s; s++; }
        wd[k] = 0; char *p = wd;
        while (ag_width(p) > w) {
            if (line[0]) { PUSH(line); line[0] = 0; }
            size_t m = 1, len = strlen(p);
            while (m < len) { memcpy(t, p, m + 1); t[m + 1] = 0; if (ag_width(t) > w) break; m++; }
            memcpy(t, p, m); t[m] = 0; PUSH(t); p += m;
        }
        snprintf(t, sizeof t, "%s%s%s", line, line[0] ? " " : "", p);
        if (ag_width(t) <= w && strlen(t) < AG_LINE) strcpy(line, t); else { PUSH(line); snprintf(line, sizeof line, "%s", p); }
    }
    if (line[0]) PUSH(line);
    if (more && max) {
        char *l = out[max - 1], *sp;
        #define DOTS(l) (snprintf(t, sizeof t, "%s...", l), ag_width(t))
        while (DOTS(l) > w && (sp = strrchr(l, ' ')) && sp > l) *sp = 0;                          /* at a word */
        while (l[0] && DOTS(l) > w) l[strlen(l) - 1] = 0;
        while (l[0] && strchr(" ,.:;-", l[strlen(l) - 1])) l[strlen(l) - 1] = 0;
        if (strlen(l) + 4 > AG_LINE) l[AG_LINE - 4] = 0;
        strcat(l, "...");
    }
    return n;
}
/* the RETROACHIEVEMENTS page's lines under its column: who's logged in, the set, what's sent */
#define RA_LINES 10
static int raLines(int w, char out[][AG_LINE], uint32_t *ink) {
    const RaInfo *r = ra_info(); char t[320]; int n = 0;
    #define ADD(col, most) do { int k_ = wrapPx(t, w, most, out + n); while (k_-- > 0) ink[n++] = col; } while (0)
    if (r->user == RA_IN) { snprintf(t, sizeof t, "Logged in as %s - %d points", r->name, r->points); ADD(C.green, 2); }
    else if (r->user == RA_LOGGING_IN) { snprintf(t, sizeof t, "Logging in%s%s...", r->name[0] ? " as " : "", r->name); ADD(WHITE, 1); }
    else if (r->user == RA_FAILED) { snprintf(t, sizeof t, "Could not log in: %s.", r->err); ADD(C.red, 2); }
    else if (r->err[0]) { snprintf(t, sizeof t, "%s%s.", strstr(r->err, "og in again") ? "" : "Log in again: ", r->err); ADD(C.red, 2); }
    else { strcpy(t, "Not logged in"); ADD(GRAY, 1); }
    if (!r->on) { strcpy(t, "Off: nothing is sent to retroachievements.org."); ADD(GRAY, 2); return n; }
    if (r->game == RAG_IN) { snprintf(t, sizeof t, "%s: %d of %d unlocked", r->title, r->unlocked, r->total); ADD(GOLD, 2); }
    else if (r->game == RAG_LOADING) { strcpy(t, "Fetching the achievements..."); ADD(WHITE, 1); }
    else if (r->game == RAG_NO_SET) { snprintf(t, sizeof t, "%s", r->noSet); ADD(C.red, 3); }
    else if (r->gameErr[0]) { snprintf(t, sizeof t, "No achievements this game: %s. Tried again when you go back to the game.", r->gameErr); ADD(C.red, 3); }
    strcpy(t, "Softcore only. Your name, unlocks and the game you play go to retroachievements.org."); ADD(GRAY, 3);
    return n;
}

/* ACHIEVEMENTS: the loaded set's every one, grouped as rc_client groups it for a player, in a window that scrolls (pad or stylus). Up and down move a row (Back after the last), left and
 * right a group. Each: RA's badge (dark and grey while locked, a gold edge once won), the title and its points, the description, when it was won or how far along, its kind, and how many
 * players have it (only once it's won), and a bar for one that counts */
#define BADGE 24
#define ACH_TX (BADGE + 7)
typedef struct { uint8_t head; short i, h; int y; } AchRow;
static RaSet *ach; static AchRow *achRows; static int nAch, achIw, achTotal, achSel, achTop, achWant, achStale;
static void loadAch(void) { achStale = 0; free(ach); free(achRows); achRows = NULL; nAch = achIw = achTotal = 0; ach = ra_set(); }
static int achN(void) { return ach ? ach->n : 0; }
static void openAch(void) { go(P_ACH); loadAch(); achSel = achTop = 0; achWant = 1; }
static int achFirst(int i) { return !i || ach->list[i].b != ach->list[i - 1].b; }
static void achPad(int k) {
    int n = achN(), i;
    if (k == MP_BACK || (k == MP_OK && achSel >= n)) { back(); return; }
    if (k == MP_OK) return;
    if (k == MP_UP) achSel = (achSel + n) % (n + 1);
    else if (k == MP_DOWN) achSel = (achSel + 1) % (n + 1);
    else if (k == MP_RIGHT) { for (i = achSel + 1; i < n && !achFirst(i); i++) {} achSel = i > n ? n : i; }
    else { for (i = achSel - 1; i > 0 && !(i < n && achFirst(i)); i--) {} achSel = i < 0 ? 0 : i; }
    achWant = 1;
}
/* its status parts, the points first where they don't fit beside the title */
static int achParts(const RaAch *a, const char *pts, char p[4][48]) {
    static const char MON[12][4] = { "Jan", "Feb", "Mar", "Apr", "May", "Jun", "Jul", "Aug", "Sep", "Oct", "Nov", "Dec" }, *const KIND[4] = { NULL, "Missable", "Progression", "Win condition" }; int n = 0;
    if (pts) snprintf(p[n++], 48, "%s", pts);
    if (a->time) { time_t t = (time_t)a->time; struct tm g; gmtime_r(&t, &g); snprintf(p[n++], 48, "Unlocked %d %s %d", g.tm_mday, MON[g.tm_mon % 12], g.tm_year + 1900); }
    else if (a->b == 3) strcpy(p[n++], "This app can't check it");
    else if (a->prog[0]) snprintf(p[n++], 48, "Progress %s", a->prog);
    else strcpy(p[n++], "Locked");
    if (a->type >= 1 && a->type <= 3) strcpy(p[n++], KIND[a->type]);
    if (a->time && a->rarity > 0 && n < 4) { if (a->rarity >= 10) snprintf(p[n++], 48, "%d%% of players have it", (int)(a->rarity + .5f)); else snprintf(p[n++], 48, "%.1f%% of players have it", a->rarity); }
    return n;
}
/* a line broken only between the parts where each fits */
static int wrapParts(char p[4][48], int n, int w, int max, char out[][AG_LINE]) {
    char all[200] = "", line[200] = "", t[260]; int k = 0, bad = 0;
    for (int i = 0; i < n; i++) {
        char piece[52]; snprintf(piece, sizeof piece, "%s%s", p[i], i < n - 1 ? "," : ""); snprintf(t, sizeof t, "%s%s%s", all, i ? " " : "", piece); snprintf(all, sizeof all, "%s", t);
        snprintf(t, sizeof t, "%s%s%s", line, line[0] ? " " : "", piece);
        if (!line[0] || ag_width(t) <= w) snprintf(line, sizeof line, "%s", t); else { if (ag_width(line) > w) bad = 1; if (k < max) snprintf(out[k], AG_LINE, "%s", line); k++; snprintf(line, sizeof line, "%s", piece); }
    }
    if (line[0]) { if (ag_width(line) > w) bad = 1; if (k < max) snprintf(out[k], AG_LINE, "%s", line); k++; }
    return bad || k > max ? wrapPx(all, w, max, out) : k;
}
/* one row's words in a list tw wide: title, description, status, one after another in L; pts "" when they went to the status */
typedef struct { char L[7][AG_LINE], pts[24]; int t, d, s; } AchText;
static void achText(const RaAch *a, int tw, AchText *o) {
    char p[4][48]; snprintf(o->pts, sizeof o->pts, "%d %s", a->pts, a->pts == 1 ? "point" : "points"); int pw = ag_width(o->pts), side = tw - pw - 6 >= 60;
    o->t = wrapPx(a->title, side ? tw - pw - 6 : tw, 2, o->L); o->d = wrapPx(a->desc, tw, 3, o->L + o->t);
    o->s = wrapParts(p, achParts(a, side ? NULL : o->pts, p), tw, 2, o->L + o->t + o->d); if (!side) o->pts[0] = 0;
}
static int achBar(const RaAch *a) { return a->prog[0] && !a->time ? 5 : 0; }
static void achLayout(int iw) {
    static AchText x; if (achIw == iw || !ach) return;
    achIw = iw; nAch = 0; int y = 0, tw = iw - ACH_TX - 3; free(achRows); achRows = malloc((size_t)(2 * ach->n + 1) * sizeof *achRows); if (!achRows) { ach->n = 0; return; }
    for (int i = 0; i < ach->n; i++) {
        if (achFirst(i)) { achRows[nAch++] = (AchRow){ 1, (short)i, 13, y }; y += 13; }
        achText(&ach->list[i], tw, &x); int h = imax(2 + BADGE + 2 + 2, 3 + LH * (x.t + x.d + x.s) - 2 + achBar(&ach->list[i]) + 3);
        achRows[nAch++] = (AchRow){ 0, (short)i, (short)h, y }; y += h + 2;
    }
    achTotal = y;
}
/* a picture's square: a 1 pixel edge (gold once won) round a dark well */
static int picMore;
static void achPic(int isIcon, const char *name, int x, int y, int s, int won, int grey) {
    rect(x, y, s + 2, s + 2, won ? 0xffd64a : 0x4a63ce); rect(x + 1, y + 1, s, s, 0x080810);
    const Img *im = name[0] ? ra_pic(isIcon, name, s, grey, &picMore) : NULL; if (im) blit(im, x + 1, y + 1);
}
static void achPage(void) {
    static const char *const GROUP[9] = { "Other", "Locked", "Unlocked", "Not checked by this app", "Unofficial", "Recently unlocked", "Active challenges", "Almost there", "Unlocked, not sent yet" };
    static AchText T; if (achStale) { int at = achTop; loadAch(); achTop = at; }
    const int n = achN(), icon = ach && ach->icon[0], hw = ag_width("Achievements") + (icon ? 15 : 0), hx = (W - hw + 1) >> 1; int ns = 0; char s[2][160]; picMore = 0;
    if (icon) achPic(1, ach->icon, hx, 0, 9, 1, 0);
    txt("Achievements", hx + (icon ? 15 : 0), 2, GOLD);
    if (ach) {                                                          /* the set's title, its counts and Softcore on one line where it fits, else on two */
        const int w = W - 12; char c0[48], c1[48]; snprintf(c0, sizeof c0, "%d of %d unlocked", ach->unlocked, ach->total); snprintf(c1, sizeof c1, "%d of %d points", ach->points, ach->pointsTotal);
        snprintf(s[0], sizeof s[0], "%s%s%s - %s - Softcore", ach->title, ach->title[0] ? " - " : "", c0, c1); ns = 1;
        if (ag_width(s[0]) > w) {
            char l[1][AG_LINE] = { "" }; if (ach->title[0]) wrapPx(ach->title, w - ag_width(" - Softcore"), 1, l);
            snprintf(s[0], sizeof s[0], "%s%sSoftcore", l[0], l[0][0] ? " - " : ""); snprintf(s[1], sizeof s[1], "%s - %s", c0, c1); ns = 2;
            if (ag_width(s[1]) > w) snprintf(s[1], sizeof s[1], "%d/%d unlocked - %d/%d points", ach->unlocked, ach->total, ach->points, ach->pointsTotal);
        }
        for (int k = 0; k < ns; k++) txtC(s[k], W, 14 + k * LH, k || ns == 1 ? GRAY : WHITE);
    }
    const int backH = 11, backY = H - 2 - backH, bw = imin(W - 4, 400) & ~7, bx = (W - bw + 1) >> 1, by = 14 + imax(1, ns) * LH + 1, bh = imax(24, backY - 2 - by), vx = bx + 4, vy = by + 3, vw = bw - 8, vh = bh - 6;
    panel(bx, by, bw, bh);
    if (!n) { char l[3][AG_LINE]; int k = wrapPx("No achievements loaded: start a game with RetroAchievements on.", vw - 8, 3, l); for (int i = 0; i < k; i++) txtC(l[i], W, vy + 4 + LH * i, GRAY); }
    else {
        achLayout(vw - 6);
        if (achWant && achSel < n) for (int k = 0; k < nAch; k++) if (!achRows[k].head && achRows[k].i == achSel) {       /* the picked row, and its group's heading, in view */
            int top = k && achRows[k - 1].head ? achRows[k - 1].y : achRows[k].y, bot = achRows[k].y + achRows[k].h;
            if (top < achTop) achTop = top; else if (bot > achTop + vh) achTop = imin(top, bot - vh);
        }
        achWant = 0; achTop = imax(0, imin(achTop, imax(0, achTotal - vh)));
        cv_clip(vx, vy, vw, vh);
        for (int k = 0; k < nAch; k++) {
            const AchRow *r = &achRows[k]; const RaAch *a = &ach->list[r->i]; int y = vy + r->y - achTop, x0 = vx + 3 + ACH_TX, tw = vw - 6 - ACH_TX - 3, m0 = imax(vy, y), m1 = imin(vy + vh, y + r->h);
            if (y + r->h < vy || y > vy + vh) continue;
            if (r->head) {
                int c = 0; char t[48]; for (int i = 0; i < n; i++) c += ach->list[i].b == a->b;
                snprintf(t, sizeof t, "%s: %d", GROUP[a->b < 9 ? a->b : 0], c); txt(t, vx + 2, y + 2, GOLD); if (y + 10 >= vy && y + 10 < vy + vh) rectMix(vx + 2, y + 10, vw - 4, 1, 0xf8d838, 115);
                continue;
            }
            int on = r->i == achSel, won = a->time > 0;
            if (m1 > m0) rectMix(vx + 2, m0, vw - 4, m1 - m0, on ? 0xe7a521 : 0x080820, on ? 61 : 77);
            if (on) rect(vx + 2, y, 2, r->h, C.gold);
            achPic(0, a->badge, vx + 5, y + 2, BADGE, won, !won);
            achText(a, tw, &T); int yy = y + 3;
            for (int i = 0; i < T.t + T.d + T.s; i++, yy += LH) {
                if (yy + GL <= vy || yy >= vy + vh) continue;
                const char *l = T.L[i]; char *m;
                if (i < T.t) { txt(l, x0, yy, won ? GOLD : a->b == 3 ? GRAY : WHITE); if (!i && T.pts[0]) txtR(T.pts, x0 + tw, yy, BLUE); }
                else if (i < T.t + T.d) txt(l, x0, yy, GRAY);
                else if (!(m = strstr(l, "Missable"))) txt(l, x0, yy, won ? C.green : BLUE);
                else {                                                  /* Missable in red, the rest round it */
                    char head[AG_LINE]; int xx = x0; snprintf(head, sizeof head, "%.*s", (int)(m - l), l); if (head[0]) { txt(head, xx, yy, won ? C.green : BLUE); xx += ag_width(head) + 1; }
                    txt("Missable", xx, yy, C.red); if (m[8]) txt(m + 8, xx + ag_width("Missable") + 1, yy, won ? C.green : BLUE);
                }
            }
            if (achBar(a)) { float pct = a->pct < 0 ? 0 : a->pct > 100 ? 100 : a->pct; rect(x0, yy - 1, tw - 2, 3, 0x182058); rect(x0, yy - 1, (int)((tw - 2) * pct / 100 + .5f), 3, 0xf8d838); }
            if (m1 > m0) addHit(vx, m0, vw, m1 - m0, H_ACH, r->i);
        }
        cv_noclip();
        if (achTop > 0) txtC("^", W, by - 1, GOLD);
        if (achTop < achTotal - vh) txtR("_", bx + bw - 6, backY + 3, GOLD);
    }
    int bon = achSel >= n; rect((W - 44) >> 1, backY, 44, backH, bon ? C.cyan : C.cyan4); rect(((W - 44) >> 1) + 1, backY + 1, 42, backH - 2, C.navy); txtC("Back", W, backY + 2, bon ? GOLD : WHITE);
    addHit((W - 44) >> 1, backY, 44, backH, H_ACH, -1);
    if (picMore >= 3) dirty = 1;                                        /* pictures still to read: again at the next tick */
}
void menu_say(const char *m) { char t[96]; snprintf(t, sizeof t, "%s", m); if (ag_width(t) > W - 40) { char *c = strchr(t, ':'); if (strstr(t, "og in again")) strcpy(t, "RetroAchievements: log in again"); else if (c) *c = 0; } keepRow(); if (page != P_RA) menu_toast(t); dirty = 1; }
void menu_refresh(void) { achStale = page == P_ACH; keepRow(); dirty = 1; }

/* ------------------------------------------------------------------ every page but SAVE STATES, SIGNED CARDS and ACHIEVEMENTS: the header, the column of buttons, the lines under it, the foot */
static Plan P;                                                          /* the page on screen, as it was last drawn; sideways() goes by it */
static void columnPage(void) {
    const int launcher = isLauncher(), lineW = imin(W - 12, 320); int labW = 0, hold = 0, nl = 0; char L[RA_LINES][AG_LINE]; uint32_t ink = GRAY, inks[RA_LINES] = { 0 };
    if (launcher) {
        static const char *const DOTS[4] = { "", ".", "..", "..." }; hold = nl = 1;
        if (app_kit_state() == 1) { snprintf(L[0], AG_LINE, "Preparing the title%s", DOTS[tick >> 3 & 3]); ink = WHITE; } else strcpy(L[0], "ROM: Aria of Sorrow, USA");
        arrange(&P, layout(), nRows);
    } else {
        Head hs[3]; int nh = heads(page == P_MAIN, hs);
        if (page == P_BUTTONS) { hold = nl = 1; strcpy(L[0], waiting >= 0 ? waitLine : "Pick one, press its new button"); }
        else if (page == P_RA) hold = nl = raLines(lineW, L, inks);
        else {                                                          /* what the picked row does; as many lines as the page's longest words need, so nothing moves */
            for (int i = 0; i < nRows; i++) hold = imax(hold, imax(rows[i].help[0] ? ag_wrap(rows[i].help, lineW, 2, L) : 0, rows[i].ask != NULL));
            nl = rows[sel].help[0] ? ag_wrap(rows[sel].help, lineW, 2, L) : 0;
        }
        for (int i = 0; i < nRows; i++) if (!(page == P_BUTTONS && rows[i].act == A_KEY && rows[i].arg == waiting)) labW = imax(labW, buttonW(&rows[i]));
        do plan(&P, rows, nRows, labW, hs, nh, hold, page == P_BUTTONS ? 3 : 2); while (P.scroll && page == P_RA && --hold > 0);      /* a long RetroAchievements text gives up lines before the rows scroll */
    }
    if (isArmed()) { nl = 1; snprintf(L[0], AG_LINE, "%s", armed.line); ink = GOLD; }
    if (nl > P.lines && P.lines) { char t[AG_LINE]; snprintf(t, sizeof t, "%s", ag_fit(L[P.lines - 1], lineW - ag_width("..."))); while (t[0] && strchr(" ,.:;-", t[strlen(t) - 1])) t[strlen(t) - 1] = 0; snprintf(L[P.lines - 1], AG_LINE, "%.90s...", t); }
    nl = imin(nl, P.lines);
    drawHead(&P);
    if (launcher) tourCursor();
    int first = 0;
    if (P.scroll) {
        if (!dragged) { if (sel < scroll) scroll = sel; if (sel >= scroll + P.visible) scroll = sel - P.visible + 1; if (scroll > 0 && rows[scroll - 1].head && sel == scroll) scroll--; }
        first = scroll = imax(0, imin(scroll, imax(0, nRows - P.visible)));
        if (dragged) {                                                  /* the cursor comes along, so the next draw doesn't scroll back to it */
            sel = imax(first, imin(first + P.visible - 1, sel));
            if (rows[sel].head) sel += sel + 1 < first + P.visible ? 1 : -1;
        }
    }
    dragged = 0;
    for (int i = 0; i < nRows; i++) {
        const Row *r = &rows[i]; int ro = P.at[i][1] - first, x = P.x0 + P.at[i][0] * (P.colW + COLGAP), y = P.y0 + ro * P.pitch;
        if (P.scroll && (ro < 0 || ro >= P.visible)) continue;
        if (r->head) { txtC(r->label, 2 * x + P.colW, y + ((P.bh - GL) >> 1), GOLD); continue; }
        drawButton(x, y, P.colW, P.bh, r, i == sel, r->dim ? B_DIM : armed.label && !strcmp(armed.label, r->label) ? B_ARMED : B_PLAIN);
        rowBox[i] = (Box){ x, y, P.colW, P.bh };
        addHit(x, y - ((P.pitch - P.bh) >> 1), P.colW, P.pitch, H_ROW, i);
    }
    if (P.scroll) {                                                     /* more above or below: arrows at the column's right */
        if (first > 0) txt("^", P.x0 + P.colW + 4, P.y0 + 3, GOLD);
        if (first + P.visible < nRows) txt("_", P.x0 + P.colW + 4, P.y0 + (P.visible - 1) * P.pitch + 4, GOLD);
    }
    lineBox.w = 0;
    for (int k = 0; k < nl; k++) {
        const char *s = ag_fit(L[k], lineW); int w = ag_width(s), x = (W - w + 1) >> 1, y = P.lineY + k * LH;
        txt(s, x, y, page == P_RA && inks[k] ? inks[k] : ink);
        if (!k) lineBox = (Box){ x - 2, y - 2, w + 4, 11 };
    }
    const char *ft = footText(); int fw = ag_width(ft), fx = (W - fw + 1) >> 1;
    txt(ft, fx, P.footY + 1, GRAY); footBox = (Box){ fx - 2, P.footY - 1, fw + 4, 10 };
}
/* left or right where there are columns: the same row in the next column over, or its last */
static void sideways(int d) {
    if (P.cols < 2 || page == P_STATES || page == P_CARDS || page == P_ACH) return;
    int c = P.at[sel][0] + d, r = P.at[sel][1], best = -1;
    if (c < 0 || c >= P.cols) return;
    for (int j = 0; j < nRows; j++) if (P.at[j][0] == c && !rows[j].head && (best < 0 || P.at[j][1] <= r)) best = j;
    if (best >= 0) sel = best;
}

/* ------------------------------------------------------------------ SAVE STATES (Dual Playbook 12). Four cards, each with the slot's picture, Slot n, its date and Save and Load. Save on an
 * empty slot saves at once; Save on a used slot and every Load first turn into Sure? for 3 seconds, and the same button again acts. Only one is armed at a time: any other tap clears it and
 * counts as a first tap; Back clears it. On the launcher Save is dim and a load starts the game from that slot. Buttons: 2i Save and 2i + 1 Load of slot i + 1, 8 Back */
#define ST_ARM 60                                                       /* 3 s of 50 ms ticks */
static Box stB[9];
static int stDim(int i) { return i == 8 ? 0 : i & 1 ? !app_slot((i >> 1) + 1)->time : !isPause; }
static const char *stLabel(int i) { return i == 8 ? "Back" : stArmed() && st.armN == (i >> 1) + 1 && st.armAct == (i & 1) ? "Sure?" : i & 1 ? "Load" : "Save"; }
static void stOpen(void) { st.armN = 0; st.msg[0] = 0; st.msgT = 0; st.sel = 0; while (st.sel < 8 && stDim(st.sel)) st.sel++; }
static void stSay(const char *m, int n) { snprintf(st.msg, sizeof st.msg, m, n); st.msgT = tick + 80; }
static void stPress(int i) {
    int was = stArmed(), n = (i >> 1) + 1, load = i & 1, again = was && st.armN == n && st.armAct == load;
    st.armN = 0;
    if (i == 8) { if (!was) back(); return; }
    if (stDim(i)) return;
    if ((load || app_slot(n)->time) && !again) { st.armN = n; st.armAct = load; st.armUntil = tick + ST_ARM; st.msgT = 0; return; }
    if (!load) stSay(app_save_slot(n) ? "Saved to slot %d" : "Save failed", n);
    else if (!app_load_slot(n)) stSay("Load failed", n);                /* a load closes the menu; the game says "Loaded slot n" */
}
/* the d-pad: the nearest button that way. Twice the middles, to keep to whole numbers */
static void stMove(int k) {
    const Box *c = &stB[st.sel]; int hz = k == MP_LEFT || k == MP_RIGHT, best = -1, bs = 1 << 30;
    for (int i = 0; i < 9; i++) {
        const Box *b = &stB[i]; int dx = 2 * b->x + b->w - 2 * c->x - c->w, dy = 2 * b->y + b->h - 2 * c->y - c->h;
        int along = k == MP_LEFT ? -dx : k == MP_RIGHT ? dx : k == MP_UP ? -dy : dy, across = hz ? dy : dx; if (across < 0) across = -across;
        if (i == st.sel || along <= 0 || (hz && across > 2 * imax(b->h, c->h))) continue;
        if (along + across * 2 < bs) { bs = along + across * 2; best = i; }
    }
    if (best >= 0) st.sel = best;
}
/* Today, Yesterday or Nov 3, and 14:05. The clock and the slots' times are already local time, so no time zone comes into it */
static void slotWhen(uint32_t t, char *day, char *clock) {
    static const char MON[12][4] = { "Jan", "Feb", "Mar", "Apr", "May", "Jun", "Jul", "Aug", "Sep", "Oct", "Nov", "Dec" };
    uint32_t now = app_time() / 86400, d = t / 86400; time_t tt = (time_t)t; struct tm g; gmtime_r(&tt, &g);
    if (d == now) strcpy(day, "Today"); else if (d + 1 == now) strcpy(day, "Yesterday"); else snprintf(day, 16, "%s %d", MON[g.tm_mon % 12], g.tm_mday);
    snprintf(clock, 16, "%d:%02d", g.tm_hour, g.tm_min);
}
/* a picture drawn smaller, as a canvas does it with smoothing off (the pixel under each one's centre, the first of two when it's between them), cut to the GBA's
 * colours. canvas.c's blitCentre divides at every pixel, and takes the second */
static void picture(const uint16_t *src, int sw, int sh, int x, int y, int w, int h) {
    static uint16_t green[64]; static short col[W];
    if (w <= 0 || w > W || h <= 0) return;
    if (!green[63]) for (unsigned v = 0; v < 64; v++) { unsigned g = q5(v << 2 | v >> 4); green[v] = (uint16_t)((g << 1 | g >> 4) << 5); }
    for (int i = 0; i < w; i++) col[i] = (short)(((2 * i + 1) * sw - 1) / (2 * w));
    for (int j = 0; j < h; j++) {
        const uint16_t *s = src + ((2 * j + 1) * sh - 1) / (2 * h) * sw; uint16_t *d = fbNow + (y + j) * W + x;
        for (int i = 0; i < w; i++) { uint16_t c = s[col[i]]; d[i] = (c & 0xF81F) | green[c >> 5 & 63]; }
    }
}
static void stPicture(const AppSlot *sl, int x, int y, int w, int h) {
    if (!sl->time) { rect(x, y, w, h, gba(0x181c30)); txtC("Empty", 2 * x + w, y + ((h - GL) >> 1), GRAY); return; }
    rect(x, y, w, h, 0);
    if (sl->thumb) {                                                    /* whole, at its own shape */
        int ih = imin(h, (2 * w * THUMB_H + THUMB_W) / (2 * THUMB_W)), iw = imin(w, (2 * ih * THUMB_W + THUMB_H) / (2 * THUMB_H));
        picture(sl->thumb, THUMB_W, THUMB_H, x + ((w - iw) >> 1), y + ((h - ih) >> 1), iw, ih);
        return;
    }
    const Img *t = kit_pic();                                           /* no picture: the game's title screen, dimmed */
    if (t) { picture(t->px, t->w, t->h, x, y, w, h); rectMix(x, y, w, h, 0x080820, 153); }
    else txtC("No picture", 2 * x + w, y + ((h - GL) >> 1), GRAY);
}
static void stButton(int i, int x, int y, int w, int h) {
    const char *lab = stLabel(i); int on = st.sel == i, dim = stDim(i), hot = !strcmp(lab, "Sure?");
    stB[i] = (Box){ x, y, w, h };
    rect(x, y, w, h, on ? C.cyan : hot ? C.pink : dim ? C.blue3 : C.cyan4); rect(x + 1, y + 1, w - 2, h - 2, hot ? C.plum : C.navy);
    txtC(lab, 2 * x + w, y + ((h - GL) >> 1), on ? GOLD : dim ? GRAY : WHITE);
    addHit(x, y, w, h, H_ST, i);
}
/* 2 x 2. A card puts its words and buttons beside the picture or under it, whichever leaves the bigger picture; here that's always under it, with the slot and its date on one line */
static void statesPage(void) {
    const int m = 4, gap = 3, top = 12, bh = 11, backW = 40, lineW = W - 2 * m - backW - 6; char L[3][AG_LINE], line[72] = "";
    int foot = imax(18, ag_wrap("Tap again to load slot 4. Play since then is lost.", lineW, 3, L) * LH + 3);          /* room for the longest line under the cards */
    int cw = (W - 2 * m - gap) / 2, ch = (H - top - foot - 2 - gap) / 2, ph = imax(8, imin(ch - 4 - LH - bh - 3, (cw - 4) * 2 / 3)), pw = (ph * 3 + 1) / 2, x0 = (W - 2 * cw - gap) >> 1;
    txtC("Save states", W, 3, GOLD);
    for (int i = 0; i < 4; i++) {
        const AppSlot *sl = app_slot(i + 1); int x = x0 + (i & 1) * (cw + gap), y = top + (i >> 1) * (ch + gap), ly = y + 2 + ph + 2, bw = (cw - 6) >> 1, by = y + ch - 2 - bh;
        char nm[16], day[16], clock[16], both[40]; snprintf(nm, sizeof nm, "Slot %d", i + 1);
        rect(x, y, cw, ch, st.sel >> 1 == i ? C.cyan : C.cyan4); rect(x + 1, y + 1, cw - 2, ch - 2, C.navy);
        stPicture(sl, x + ((cw - pw) >> 1), y + 2, pw, ph);
        txt(nm, x + 3, ly, WHITE);
        if (sl->time) { slotWhen(sl->time, day, clock); snprintf(both, sizeof both, "%s %s", day, clock); txtR(ag_fit(both, cw - 10 - ag_width(nm)), x + cw - 3, ly, BLUE); }
        else txtR("Empty", x + cw - 3, ly, GRAY);
        stButton(2 * i, x + 2, by, bw, bh); stButton(2 * i + 1, x + cw - 2 - bw, by, bw, bh);
    }
    /* under the cards: what the second tap will do, or what just happened; Back at the bottom right */
    if (stArmed()) snprintf(line, sizeof line, st.armAct ? "Tap again to load slot %d.%s" : "Tap again to save over slot %d.", st.armN, isPause ? " Play since then is lost." : "");
    else if (st.msgT > tick) snprintf(line, sizeof line, "%s", st.msg);
    int nl = ag_wrap(line, lineW, 3, L); uint32_t ink = stArmed() || strstr(st.msg, "failed") ? C.red : C.green;
    for (int j = 0; j < nl; j++) if (L[j][0]) txt(L[j], m + 2, H - foot + 3 + j * LH, ink);
    stButton(8, W - m - backW, H - foot + 3, backW, 13);
}

/* ------------------------------------------------------------------ SIGNED CARDS: the end cards signed on the Link screen, one at a time, newest first, to look at and to delete. Left and
 * right: the card before or after; up picks Delete, down picks Back. Delete asks first, by the same rules as every Sure? here */
static const Card *cardOf(int i) { return card_at(cards_n() - 1 - i); }
static int cardArmed(void) { if (cd.armOn && app_ms() - cd.armAt >= ARM_MS) cd.armOn = 0; return cd.armOn; }
static void cardStep(int d) { cd.armOn = 0; cd.msgT = 0; cd.at = imax(0, imin(cards_n() - 1, cd.at + d)); }
static void deleteCard(void) {
    if (cd.at >= cards_n()) return;
    uint32_t t = cardOf(cd.at)->t; cd.del = 1;
    if (!cardArmed() || cd.armT != t) { cd.armOn = 1; cd.armT = t; cd.armAt = app_ms(); cd.msgT = 0; return; }
    if (app_ms() - cd.armAt < DOUBLE_MS) return;
    cd.armOn = 0; cd.del = 0;                                           /* Back picked again: a third press mustn't start on the next card */
    cd.msg = card_delete(t) ? "Card deleted" : "Could not delete it"; cd.msgT = tick + 40; cd.at = imax(0, imin(cd.at, cards_n() - 1));
}
enum { CB_NEWER, CB_BACK, CB_OLDER, CB_DELETE };
static void cardPress(int b) {
    if (b == CB_BACK) { cd.armOn = 0; back(); }
    else if (b == CB_DELETE) deleteCard();
    else { cd.del = 0; cardStep(b == CB_NEWER ? -1 : 1); }
}
static void cardsPad(int k) {
    if (k == MP_LEFT || k == MP_RIGHT) cardStep(k == MP_LEFT ? -1 : 1);
    else if (k == MP_UP || k == MP_DOWN) { cd.del = k == MP_UP && cards_n() > 0; cd.armOn = 0; }
    else if (k == MP_OK) { if (cd.del) deleteCard(); else back(); }
    else if (cardArmed()) cd.armOn = 0; else back();
}
static void cardButton(int b, const char *label, int x, int y, int w, int on, int dim, int hot) {
    box(x, y, w, 13, on, dim ? B_DIM : hot ? B_ARMED : B_PLAIN);
    txtC(hot ? "Sure?" : label, 2 * x + w, y + ((13 - GL) >> 1), dim ? GRAY : on && !hot ? GOLD : WHITE);
    addHit(x, y, w, 13, dim ? H_BLOCK : H_CARD, b);
}
/* The signature is a bit a pixel, 320 x 160. Android draws it over the page at the screen's own pixels; here it's drawn into the page at w x h, each pixel as white as the part of it
 * that's ink, over the field and its signing line (row line, w0 to w1). Made once a card, and again after the page is opened: a card signed again keeps its t */
static const Img *signature(const Card *c, int w, int h, int line, int w0, int w1) {
    static Img *im; static uint32_t t;
    if (sigMade && t == c->t && im->w == w && im->h == h) return im;
    if (!im || im->w != w || im->h != h) { img_free(im); im = img_new(w, h, 1); }
    sigMade = 1; t = c->t;
    for (int y = 0; y < h; y++) for (int x = 0; x < w; x++) {
        /* in 1/w of a pixel across and 1/h of one down */
        int ax = x * SIG_W, bx = ax + SIG_W, ay = y * SIG_H, by = ay + SIG_H; long ink = 0;
        for (int sy = ay / h; sy * h < by; sy++) for (int sx = ax / w; sx * w < bx; sx++) {
            int k = sy * SIG_W + sx;
            if (c->sig[k >> 3] >> (k & 7) & 1) ink += (long)(imin(bx, (sx + 1) * w) - imax(ax, sx * w)) * (imin(by, (sy + 1) * h) - imax(ay, sy * h));
        }
        unsigned a = (unsigned)((ink * 255 + SIG_W * SIG_H / 2) / (SIG_W * SIG_H)); int o = y * w + x;
        im->a[o] = a ? 255 : 0; im->px[o] = rgb565(mix(y == line && x >= w0 && x < w1 ? C.blue3 : 0x080818, 0xffffff, a));
    }
    return im;
}
static void cardsPage(void) {
    const int n = cards_n(), bh = 13, by = H - 3 - bh, my = by - 10, top = 14, bb = 52, gap = 5, bx = (W - bb + 1) >> 1; char s[48];
    cd.at = imax(0, imin(cd.at, n - 1));
    if (n) snprintf(s, sizeof s, "Signed card %d of %d", cd.at + 1, n); else strcpy(s, "Signed cards");
    txtC(s, W, 4, GOLD);
    txtC(cardArmed() ? "Press again to delete for good" : cd.msgT > tick ? cd.msg : !n ? "No signed cards" : n > 1 ? "Up: delete - Left, right: more" : "Up: delete", W, my, cardArmed() ? GOLD : GRAY);
    if (n > 1) cardButton(CB_NEWER, "Newer", bx - bb - gap, by, bb, 0, cd.at == 0, 0);
    cardButton(CB_BACK, "Back", bx, by, bb, !cd.del, 0, 0);
    if (n > 1) cardButton(CB_OLDER, "Older", bx + bb + gap, by, bb, 0, cd.at == n - 1, 0);
    if (!n) return;
    const Card *c = cardOf(cd.at); int w = imin(W - 8, 340), x = (W - w) >> 1, h = imin(my - 4 - top, (w * 8 + 5) / 10), y = top + ((my - 4 - top - h) >> 1), colW = (w - 22) >> 1;
    panel(x, y, w, h);
    static const char *const NAME[6] = { "Time", "Mode", "Level", "Map", "Souls", "Items" }; char v[6][24];
    snprintf(v[0], 24, "%.11s", c->time); snprintf(v[1], 24, "%.15s", c->mode); snprintf(v[2], 24, "%d", c->level); snprintf(v[3], 24, "%d.%d%%", c->map10 / 10, c->map10 % 10);
    snprintf(v[4], 24, "%d/%d", c->souls, c->soulsAll); snprintf(v[5], 24, "%d/%d", c->items, c->itemsAll);
    for (int i = 0; i < 6; i++) { int sx = x + 6 + (i & 1) * (colW + 10), sy = y + 6 + (i >> 1) * LH; txt(NAME[i], sx, sy, GRAY); txtR(v[i], sx + colW, sy, WHITE); }
    char date[16], clock[16]; snprintf(date, sizeof date, "%.11s", c->date); snprintf(clock, sizeof clock, "%.7s", c->clock);
    int side = imax(imax(ag_width(date), ag_width("Delete") + 12), 48) + 2, fx = x + 6, fy = y + 6 + 3 * LH + 2, fw = w - 12 - side - 5, fh = y + h - 6 - fy, rx = x + w - 6 - side;
    rect(fx, fy, fw, fh, C.cyan4); rect(fx + 1, fy + 1, fw - 2, fh - 2, 0x080818);
    rect(fx + 8, fy + fh - 10, fw - 16, 1, C.blue3);                    /* the signing line */
    txtC(date, 2 * rx + side, fy + 1, WHITE); txtC(clock, 2 * rx + side, fy + 1 + LH, WHITE);
    if (c->dev) { char L[2][AG_LINE]; int nl = ag_wrap("Playtest codes used", side, 2, L); for (int k = 0; k < nl; k++) txtC(L[k], 2 * rx + side, fy + 1 + LH * (2 + k), C.red); }
    /* the ink, whole, as big as it was written or smaller, on the line */
    int iw = imin(SIG_W, fw - 4), ih = iw * SIG_H / SIG_W; if (ih > fh - 4) { ih = fh - 4; iw = ih * SIG_W / SIG_H; }
    int ix = fx + ((fw - iw) >> 1), iy = fy + fh - 2 - ih;
    blit(signature(c, iw, ih, fy + fh - 10 - iy, fx + 8 - ix, fx + fw - 8 - ix), ix, iy);
    cardButton(CB_DELETE, "Delete", rx, fy + fh - bh, side, cd.del, 0, cardArmed());
}

/* ------------------------------------------------------------------ input */
/* up up down down left right left right B A on the launcher's main screen shows or hides the playtest codes */
static int konami(int k) {
    static const uint8_t CODE[10] = { MP_UP, MP_UP, MP_DOWN, MP_DOWN, MP_LEFT, MP_RIGHT, MP_LEFT, MP_RIGHT, MP_BACK, MP_OK }; static int kon;
    if (!isLauncher() || isArmed()) { kon = 0; return 0; }
    if (k == CODE[kon]) kon++; else kon = k == MP_UP ? (kon == 2 ? 2 : 1) : 0;
    if (kon < 10) return 0;
    kon = 0; pf.devUnlock = !pf.devUnlock;
    if (!pf.devUnlock) pf.codeHealth = 0;
    app_settings_changed(); menu_toast(pf.devUnlock ? "Playtest codes unlocked" : "Playtest codes hidden");
    return 1;
}
static void padTo(int k) {
    if (tourOn()) { if (k == MP_OK || k == MP_RIGHT) tourNext(); else if (k == MP_LEFT || k == MP_BACK) tourBack(); return; }      /* the tour takes the pad while it's up */
    if (konami(k)) return;                                              /* the final A doesn't also pick a row */
    if (isArmed() && !(k == MP_OK && !strcmp(rows[sel].label, armed.label))) { disarm(); if (k == MP_BACK) return; }                /* anything but A on it lets it go */
    if (waiting >= 0) { if (k == MP_BACK) back(); return; }
    if (page == P_CARDS) { cardsPad(k); return; }
    if (page == P_ACH) { achPad(k); return; }
    if (page == P_STATES) { if (k == MP_OK) stPress(st.sel); else if (k == MP_BACK) back(); else stMove(k); return; }
    if (k == MP_UP || k == MP_DOWN) { int i = sel; do { i += k == MP_UP ? -1 : 1; if (i < 0) i = nRows - 1; if (i >= nRows) i = 0; } while (rows[i].head && i != sel); sel = i; }
    else if (k == MP_OK) pick(sel, 1);
    else if (k == MP_BACK) back();
    else if (rows[sel].act == A_SET) doRow(&(Row){ .act = A_SET, .v = rows[sel].v, .first = rows[sel].first, .n = rows[sel].n, .link = rows[sel].link }, k == MP_LEFT ? -1 : 1);
    else if (rows[sel].act == A_RAON) app_ra_on(!ra_info()->on);
    else sideways(k == MP_LEFT ? -1 : 1);
}
void menu_pad(int k) { padTo(k); rebuild(); dirty = 1; }

/* The stylus acts as it lifts, on what was under it as it landed, and not at all once it has moved: a drag scrolls a long page */
void menu_touch(int down, int x, int y) {
    static struct { int on, none, x, y, kind, arg, dir, page; const char *label; } held; static int was, startY;
    if (down && !was) {
        was = 1; startY = y; held.on = 0; held.none = 1; held.x = x; held.y = y;
        for (int i = nHit - 1; i >= 0; i--) {
            const Hit *b = &hit[i];
            if (x < b->x || x >= b->x + b->w || y < b->y || y >= b->y + b->h) continue;
            held.on = 1; held.none = 0; held.kind = b->kind; held.arg = b->arg; held.page = page; held.dir = (x - b->x) * 3 < b->w ? -1 : 1;
            held.label = b->kind == H_ROW && b->arg < nRows ? rows[b->arg].label : NULL;
            break;
        }
    } else if (down) {
        int dx = x - held.x, dy = y - held.y;
        if ((dx < 0 ? -dx : dx) + (dy < 0 ? -dy : dy) > 10) held.on = held.none = 0;
        dy = y - startY;
        if (page == P_ACH) { if (dy) { achTop = imax(0, achTop - dy); startY = y; dirty = 1; } }
        else if ((dy > 12 || dy < -12) && P.scroll && page != P_STATES && page != P_CARDS && !tourOn()) { scroll = imax(0, scroll - (dy > 0 ? 1 : -1)); dragged = 1; startY = y; dirty = 1; }
    } else if (was) {
        was = 0;
        if (held.none && waiting >= 0) { back(); return; }              /* beside the buttons: the row keeps its old one */
        if (!held.on || held.page != page) return;
        held.on = 0;
        if (held.kind == H_ROW) {
            /* the row may have moved while the stylus was down */
            if (held.arg >= nRows || !held.label || strcmp(rows[held.arg].label, held.label)) return;
            sel = held.arg; pick(sel, held.dir);
        } else if (held.kind == H_ST) { st.sel = held.arg; stPress(held.arg); }
        else if (held.kind == H_CARD) cardPress(held.arg);
        else if (held.kind == H_ACH) { if (held.arg < 0) back(); else achSel = held.arg; }
        else if (held.kind == H_TOUR && tourOn()) { if (held.arg) tourNext(); else tourBack(); }
        rebuild(); dirty = 1;
    }
}

int menu_tick(void) {
    int kit = app_kit_state(), mu = app_music_state(), d;
    tick++;
    if (kit != seenKit || mu != seenMusic) { seenKit = kit; seenMusic = mu; keepRow(); dirty = 1; }
    if (waiting >= 0 && waitLeft() != waitN) { waitN = waitLeft(); rebuild(); dirty = 1; }
    if (!(tick & 1) || toastT >= tick) dirty = 1;                       /* the scene's pace */
    d = dirty; dirty = 0;
    return d;
}
void menu_draw(uint16_t *fb) {
    static uint16_t plain[SCENE_COLORS], dim[SCENE_COLORS]; static Scene scene;
    if (!plain[1]) { scene_lut(plain, 0, 0); scene_lut(dim, 0x060614, 159); }                                /* 10/16 of a dark layer, a GBA blend */
    fbNow = fb; nHit = 0;
    keepRow();
    if (isLauncher()) tourMaybeStart();
    scene_draw(&scene, W, H, &layout()->box, fb, tick, isLauncher() ? plain : dim);
    cv_target(fb, W, H);
    if (page == P_STATES) statesPage(); else if (page == P_CARDS) cardsPage(); else if (page == P_ACH) achPage(); else columnPage();
    if (tourOn()) drawTour();
    if (toastT > tick) {
        int tw = (ag_width(toastMsg) + 22) & ~7, tx = (W - tw) >> 1;
        rect(tx, H - 34, tw, 24, C.cyan4); rect(tx + 1, H - 33, tw - 2, 22, C.navy); txtC(toastMsg, W, H - 25, WHITE);
    }
}
