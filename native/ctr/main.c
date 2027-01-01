/* main.c - Aria of Sorrow Dual 3DS (alpha): the patched mGBA core on the top screen, wide (gbacore3ds.c, ../aoswide.c), and the Link page (aoslink.c) or the menus (aosmenu.c) on the
 * touch screen. From Fusion Dual 3DS's main.c (Fire Emblem Dual 3DS's before it).
 *
 * The player's ROM (Castlevania: Aria of Sorrow, USA, A2CE, CRC32 35536183) goes in the same folder as the .3dsx, or in sdmc:/3ds/aos-dual (a .cia looks there, then in sdmc:/3ds):
 * any .gba name. The battery save, the states, the settings and what is taken from the title go in sdmc:/3ds/aos-dual. Nothing from the game ships in the .3dsx or the .cia. Sound needs
 * sdmc:/3ds/dspfirm.cdc. New 3DS and New 2DS.
 *
 * Who does what: this thread runs the game, the menus and the top screen; mGBA's drawing and the wide picture are on the third core; the Link page has a thread under this one's priority,
 * so it draws while this one waits for the screen; the SD card has another (store.c), and REWIND's history one more (rewind3ds.c). */
#include <3ds.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <stdarg.h>
#include <dirent.h>
#include <time.h>
#include <sys/stat.h>
#include <unistd.h>
#include <malloc.h>
#include <math.h>
#include "app3ds.h"
#include "gbacore.h"
#include "gbacore3ds.h"
#include "rewind3ds.h"
#include "../aoswatch.h"
#include "../aoswide.h"
#include "looks3ds.h"
#include "ra3ds.h"
#include "top.h"
#include "pace.h"
#ifdef CTR_TEST
#include "test_script.h"     /* written by tests/ctr/build_test.sh: #define TEST_SCRIPT {...}, {...} and maybe TEST_STATE, TEST_QUIT, TEST_PREFS */
#endif

#define SCREEN_HZ 59.83
#define BTN(x) (1u << (x))
enum { J_B = 0, J_SELECT = 2, J_START = 3, J_UP = 4, J_DOWN = 5, J_LEFT = 6, J_RIGHT = 7, J_A = 8, J_L = 10, J_R = 11 };
static const u32 KEY3[KEY3_N] = { KEY_DUP, KEY_DDOWN, KEY_DLEFT, KEY_DRIGHT, KEY_A, KEY_B, KEY_X, KEY_Y, KEY_L, KEY_R, KEY_ZL, KEY_ZR, KEY_START, KEY_SELECT, KEY_CSTICK_UP, KEY_CSTICK_DOWN, KEY_CSTICK_LEFT, KEY_CSTICK_RIGHT };
static const unsigned PAD[ACT_N] = { [ACT_UP] = BTN(J_UP), [ACT_DOWN] = BTN(J_DOWN), [ACT_LEFT] = BTN(J_LEFT), [ACT_RIGHT] = BTN(J_RIGHT), [ACT_B] = BTN(J_B), [ACT_A] = BTN(J_A), [ACT_SELECT] = BTN(J_SELECT), [ACT_START] = BTN(J_START), [ACT_L] = BTN(J_L), [ACT_R] = BTN(J_R) };

Prefs pf;
u8 *rom; size_t romLen; char romPath[320];
static char romDir[256];
static bool n3ds; static int onEmulator, core2ok, threadedNow, noPic;
enum { ST_LAUNCHER, ST_GAME, ST_PAUSE };
static volatile int state = ST_LAUNCHER;
static int canDeep;                                    /* a New 3DS, not a New 2DS: it has a 3D slider */
static int started, exitFlag, touchBlock, devUsed; static volatile int prefsDirty, settingsNew;
void gba_log(const char *m) { (void)m; }
FS_Archive sdmcArchive;      /* mGBA's config code expects it, and never reads a file here */

/* ------------------------------------------------------------------ the log: read it after a run on the real machine */
static FILE *logFile; static int logLines;
void logp(const char *fmt, ...) {
    if (!logFile || logLines > 4000) return;
    va_list ap; va_start(ap, fmt); vfprintf(logFile, fmt, ap); va_end(ap); fputc('\n', logFile); fflush(logFile); logLines++;
}
static void logMemory(const char *when) { struct mallinfo mi = mallinfo(); logp("%s: linear memory free %u KB, heap in use %u KB", when, (unsigned)(linearSpaceFree() / 1024), (unsigned)(mi.uordblks / 1024)); }

/* ------------------------------------------------------------------ settings (Android's defaults) */
#define CFG BASE_DIR "/aos-dual.cfg"
#define CFG_MAGIC 0x31534F41u                          /* "AOS1" */
void prefs_defaults(void) {
    memset(&pf, 0, sizeof pf);
    pf.wide = WIDE_FILL; pf.bezels = pf.smooth = pf.newFrames = 1; pf.bossBars = pf.trackPin = 1; pf.overclock = pf.rewind = pf.audio = pf.music = 1; pf.marks = pf.guide = 1; pf.zoom = 1;
    keys_defaults();
}
static void prefsLoad(void) {
    struct { uint32_t h[2]; Prefs p; } t;
    int n = store_get(CFG, &t, sizeof t);
    if (n > 8 && t.h[0] == CFG_MAGIC && t.h[1] <= sizeof pf && n >= (int)(8 + t.h[1]) && t.h[1] >= offsetof(Prefs, smooth)) { memcpy(&pf, &t.p, t.h[1]); if (t.h[1] <= offsetof(Prefs, newFrames)) pf.frame = FRAME_CHAIN; }
}
static void prefsSave(void) {
    struct { uint32_t h[2]; Prefs p; } *t = malloc(sizeof *t); if (!t) return;
    prefsDirty = 0; t->h[0] = CFG_MAGIC; t->h[1] = sizeof pf; t->p = pf; store_put(CFG, t, sizeof *t, NULL);
}
static const short WIDTH[WIDE_N] = { 0, 266, 284, 320 };
static const uint16_t *lastPic; static int lastW = 240, bordersNew = 1;
static uint16_t *gamePl[3]; static const Looks *looksNow; static int gx0, gy0;       /* LOOKS: the cut-outs' memory, what the picture on screen is drawn with, and where the GBA's screen is in the room */
static int deepOn(void) { return pf.view3 && canDeep; }
#define RW_EVERY 4                                     /* a state every so many frames, and so many MB of them */
#define RW_MB 16
void core_settings(void) {
    if (pf.wide >= WIDE_N) pf.wide = WIDE_FILL;
    gba_set_overclock(pf.overclock ? 1 : 0); gba_set_color_correction(pf.colorfix); gba_set_frame_blend(pf.blend); gba_set_wide(WIDTH[pf.wide]);
    gba_want_planes(gamePl[2] && (pf.light || pf.depth || pf.souls || pf.water || deepOn()) ? WP_ON | (pf.water ? WP_WATER : 0) | (pf.light ? WP_CALM : 0) : 0); rw_set(pf.rewind, RW_MB, RW_EVERY);
}
static void applySettings(void) { settingsNew = 0; if (!cap_running()) core_settings(); bordersNew = 1; }
void app_settings_changed(void) { prefsDirty = 1; settingsNew = 1; }       /* from the Link page's thread too: the main loop does the rest */

/* ------------------------------------------------------------------ the top screen */
static uint16_t *gameLin[3], border[400 * 240];
typedef struct { int x, y, w, h; } Place;
/* GameView.layoutGame: the picture as big as fits. The GBA's own at 1.5x; 266 wide at 1.5x is the whole screen; 284 and 320 to the screen's width, unless 320 (or INTEGER SCALE) is 1:1 */
static Place place(int w) {
    Place p;
    if (pf.stretch) { p.w = 400; p.h = 240; }
    else if (pf.integer || w >= 320) { p.w = w; p.h = 160; }
    else if (w == 240) { p.w = 360; p.h = 240; }
    else { p.w = 400; p.h = (160 * 400 + w / 2) / w; if (p.h > 236) p.h = 240; }
    p.x = (400 - p.w) / 2; p.y = (240 - p.h) / 2;
    return p;
}
/* GameView.drawBezels: the stone with its gold line, at the picture's own pixel size */
static void buildBorder(int which, int w) {
    Place p = place(w); float px = p.h / 160.0f, qx = (float)p.w / w;
    memset(border, 0, sizeof border);
    if (pf.bezels && (p.x > 2 * px || p.y > 2 * px)) for (int y = 0; y < 240; y++) for (int x = 0; x < 400; x++) {
        int gx = (int)floorf((x + 0.5f - p.x) / qx), gy = (int)floorf((y + 0.5f - p.y) / px), dx = gx < 0 ? -gx : gx >= w ? gx - w + 1 : 0, dy = gy < 0 ? -gy : gy >= 160 ? gy - 159 : 0, d = dx > dy ? dx : dy;
        if (d) border[y * 400 + x] = rgb565(wide_stone(d - 1, gx, gy));
    }
    tg_border(which, border);
}
static void borders(void) { bordersNew = 0; buildBorder(TG_B_240, 240); if (WIDTH[pf.wide]) buildBorder(TG_B_WIDE, WIDTH[pf.wide]); }

static char osd[64]; static u64 osdEnd;
static volatile int saveBad;
static void showOsd(const char *m) { snprintf(osd, sizeof osd, "%s", m); osdEnd = osGetTime() + 1500; }
/* RetroAchievements' cards (GameView.drawCard): one at a time, 4.5 s each, at the foot of the picture */
static RaCard raCard; static u64 raCardEnd; static int raCardN;
int ra_in_play(void) { return state == ST_GAME; }
static int cardLines(const char *s, int w, int max, char out[][AG_LINE]) {
    char all[4][AG_LINE]; int n = s[0] ? ag_wrap(s, w, max + 1, all) : 0;
    for (int i = 0; i < n && i < max; i++) strcpy(out[i], all[i]);
    if (n > max) { char *l = out[max - 1]; while (l[0] && ag_width(l) + ag_width("...") + 1 > w) l[strlen(l) - 1] = 0; while (l[0] && strchr(" ,.:;-", l[strlen(l) - 1])) l[strlen(l) - 1] = 0; if (strlen(l) + 4 <= AG_LINE) strcat(l, "..."); n = max; }
    return n;
}
#define CARD_V 128                                     /* its rows of the text picture */
/* drawn at CARD_V; its height */
static int drawCard(int w) {
    char L[6][AG_LINE]; const Img *im = raCard.pic[0] ? ra_pic(raCard.icon, raCard.pic, 32, 0, NULL) : NULL; int is = im ? 37 : 0, tw = w - 10 - is, a = cardLines(raCard.head, tw, 1, L), b = cardLines(raCard.title, tw, 2, L + a), c = cardLines(raCard.desc, tw, 3, L + a + b), n = a + b + c;
    int h = 10 + (n * 9 - 2 > (im ? 32 : 0) ? n * 9 - 2 : 32);
    frame(0, CARD_V, w, h, 0xF8C848); if (im) blit(im, 5, CARD_V + 5);
    for (int i = 0; i < n; i++) ag_text(L[i], 5 + is, CARD_V + 5 + i * 9, i < a ? 0x9CB5FF : i < a + b ? 0xF8E038 : 0xF8F8F8, 1);
    return h;
}
static int over[17], overPlate, overBosses, overGot = -1, fpsGame, fpsShown;
/* Emu.readOver: the tracked drop and the bosses' HP, a few times a second */
static void readOver(void) {
    int was = over[1]; aw_lock(); aw_target_get(over); overBosses = aw_bosses(over + 5, 4); overPlate = aw_plate(); aw_unlock();
    if (over[1] > 0 && over[4] >= 0 && overGot < 0 && was == over[1]) { char m[64]; snprintf(m, sizeof m, "Got one: %s, after %d %s", ag_item(over[1]), over[4], over[4] == 1 ? "kill" : "kills"); showOsd(m); }
    overGot = over[1] > 0 ? over[4] : -1;
}
/* What lies over the game (GameView's drawStats, drawOver, drawOsd): drawn into its texture only when it changes, and shown as pieces of it */
static void overlays(TgFrame *f, const Place *p) {
    static uint16_t t[TG_TEXT_W * TG_TEXT_H]; static struct { char stat[24], osd[64], pin[80]; int boss[12], n, got, card, pics; } now, was; static int cardH;
    memset(&now, 0, sizeof now);
    if (pf.stats) snprintf(now.stat, sizeof now.stat, fpsShown < fpsGame ? "%d FPS  %d shown" : "%d FPS", fpsGame, fpsShown);
    if (osGetTime() < osdEnd) snprintf(now.osd, sizeof now.osd, "%s", osd);
    now.got = over[4] >= 0;
    if (pf.trackPin && over[1] > 0) { if (now.got) snprintf(now.pin, sizeof now.pin, "%s: got one", ag_item(over[1])); else snprintf(now.pin, sizeof now.pin, "%s: %d %s", ag_item(over[1]), over[2], over[2] == 1 ? "kill" : "kills"); }
    if (pf.bossBars) for (int i = 0; i < overBosses && i < 4; i++) if (over[6 + i * 3] > 0) { memcpy(now.boss + now.n * 3, over + 5 + i * 3, 3 * sizeof(int)); now.n++; }
    if (osGetTime() >= raCardEnd && ra_card(&raCard)) { raCardEnd = osGetTime() + 4500; raCardN++; }
    if (osGetTime() < raCardEnd) { now.card = raCardN; now.pics = ra_pics; }
    int oz = ag_width(now.osd) * 2 + 8 <= TG_TEXT_W ? 2 : 1, ow = ag_width(now.osd) * oz + 4 * oz, pw = ag_width(now.pin) + 6, sw = ag_width(now.stat) + 4;
    if (pw > TG_TEXT_W) pw = TG_TEXT_W;
    if (ow > TG_TEXT_W) ow = TG_TEXT_W;
    if (memcmp(&now, &was, sizeof now)) {
        memcpy(&was, &now, sizeof now);
        cv_target(t, TG_TEXT_W, TG_TEXT_H); for (int i = 0; i < TG_TEXT_W * TG_TEXT_H; i++) t[i] = TG_CLEAR;
        ag_text(now.osd, 2 * oz, 2 * oz, 0xF8E038, oz); ag_text(now.pin, 3, 26, now.got ? 0xFFD64A : 0xFFFFFF, 1); ag_text(now.stat, 2, 38, 0x58F898, 1);
        for (int i = 0; i < now.n; i++) {
            int y = 48 + i * 17, *b = now.boss + i * 3, full = b[2] > 0 ? b[2] : 1, len = 180 * b[1] / full; char num[24]; snprintf(num, sizeof num, "%d/%d", b[1], full);
            ag_text(ag_bossName(b[0]), 2, y + 2, 0xFFFFFF, 1); ag_textR(num, 182, y + 2, 0xADB5DE, 1); rect(2, y + 11, 180, 3, 0x29314A); rect(2, y + 11, len < 1 ? 1 : len > 180 ? 180 : len, 3, 0xE73131);
        }
        if (now.card) cardH = drawCard(232);
        tg_text(t);
    }
#define PIECE(X, Y, W, H, V, D) if (f->n < TG_PIECES) f->p[f->n++] = (TgPiece){ (short)(X), (short)(Y), (short)(W), (short)(H), (short)(V), D }
    if (now.stat[0]) PIECE(0, 0, sw, 11, 36, 0xB0);
    int topY = p->y + (overPlate ? 28 * p->h / 160 : 4);                      /* under a soul's name plate, as GameView.topLine */
    if (now.pin[0]) PIECE(p->x + p->w - pw - 4, topY, pw, 11, 24, 0x90);
    for (int i = 0; i < now.n; i++) PIECE(p->x + p->w / 2 - 92, p->y + p->h - 18 - i * 17, 184, 16, 48 + i * 17, 0x90);
    if (now.card) PIECE((400 - 232) / 2, p->y + p->h - 4 - cardH - now.n * 17, 232, cardH, CARD_V, 0xE0);
    if (now.osd[0]) PIECE((400 - ow) / 2, now.pin[0] ? topY + 14 : overPlate ? topY : p->y + 18, ow, 12 * oz, 0, 0xC0);
}
/* The newest picture (or the last again: pic NULL) with its border and what lies over it. 0: the GPU is still busy */
static u64 lookTicks; static int nLook;
static int present(const uint16_t *pic, int w) {
    if (settingsNew) applySettings();
    if (bordersNew) borders();
    if (pic) {
        static WidePlanes k; const uint16_t *pl = gba_shown_planes(&k); lastPic = pic; lastW = w;
        if (pl) { int d[8]; wide_debug(d); gx0 = k.x + (w - 240) / 2 - d[2]; gy0 = k.y; u64 t = svcGetSystemTick(); looksNow = lk_frame(&k, pf.light, pf.depth, pf.souls); lookTicks += svcGetSystemTick() - t; nLook++; tg_planes(pl, looksNow); }
        else { looksNow = NULL; tg_game(pic); }
    }
    TgFrame f; memset(&f, 0, sizeof f); Place p = place(lastW);
    f.game = lastPic != NULL; f.w = lastW; f.x = p.x; f.y = p.y; f.dw = p.w; f.dh = p.h; f.border = p.w == 400 && p.h == 240 ? -1 : lastW == 240 ? TG_B_240 : TG_B_WIDE;
    f.looks = looksNow; f.screen = pf.screen; f.soft = pf.smooth; f.deep = looksNow && deepOn() && state == ST_GAME ? osGet3DSliderState() : 0;
#ifdef TEST_DEEP
    if (looksNow) f.deep = TEST_DEEP;
#endif
    overlays(&f, &p);
    return tg_present(&f);
}
static void presentWait(void) { for (int i = 0; i < 100 && !present(NULL, 0); i++) svcSleepThread(1000000); }
static void launcherTop(int tick) {
    menu_top(border, tick); tg_border(TG_B_PAGE, border);
    TgFrame f; memset(&f, 0, sizeof f); f.border = TG_B_PAGE; tg_present(&f);
}

/* ------------------------------------------------------------------ the touch screen, and the Link page's thread */
static uint16_t pageBuf[LINK_W * LINK_H], menuBuf[LINK_W * LINK_H];
/* SCREEN LOOK down here, where a pixel is a pixel: every other line (and column) a little darker; behind curved glass the corners are cut round */
static void bottomLook(uint16_t *fb, int look) {
    for (int x = 0; x < 320; x++) {
        uint16_t *d = fb + x * 240;
        if (look == 1) for (int i = 0; i < 240; i++) { if (i & 1) d[i] -= d[i] >> 3 & 0x18E3; if (x & 1) d[i] -= d[i] >> 3 & 0x18E3; }
        else for (int i = 0; i < 240; i += 2) d[i] -= d[i] >> 2 & 0x39E7;
        if (look == 2) {
            float cx = (x + .5f) / 160 - 1; int cut = (int)ceilf(120 * (1 - 1 / (1 + .045f * cx * cx)) - .5f);
            for (int i = 0; i < 240; i++) { float cy = (i + .5f) / 120 - 1; if (i < cut || i >= 240 - cut || fabsf(cx * (1 + .028f * cy * cy)) > 1) d[i] = 0; if (i == 8 && x > 8 && x < 311) i = 231; }
        }
    }
}
static void drawBottom(const uint16_t *b) {
    static uint16_t dim[320 * 240]; uint16_t *scr = (uint16_t *)gfxGetFramebuffer(GFX_BOTTOM, GFX_LEFT, NULL, NULL), *fb = pf.screen ? dim : scr;       /* one buffer, on show: only ever written once a picture */
    for (int x0 = 0; x0 < LINK_W; x0 += 8) for (int y = 0; y < LINK_H; y++) { const uint16_t *s = b + y * LINK_W + x0; uint16_t *d = fb + x0 * 240 + 239 - y; for (int x = 0; x < 8; x++) d[x * 240] = s[x]; }
    if (fb == dim) { bottomLook(dim, pf.screen); memcpy(scr, dim, sizeof dim); }
    GSPGPU_FlushDataCache(scr, 320 * 240 * 2);
}
static struct { LightLock in, busy; LightEvent go; Thread th; volatile int quit; struct { short down, x, y; } t[16]; int tHead, tN, cancel, drawer, fresh; LinkIn next; u64 ticks, draws; int nTick, nDraw; u64 longest; volatile u64 since; } page;
/* what the main loop asks of it; done in order by its own thread */
static void pageTouch(int down, int x, int y) {
    static int d0, x0, y0; if (down == d0 && (!down || (x == x0 && y == y0))) return;
    d0 = down; x0 = x; y0 = y;
    LightLock_Lock(&page.in);
    if (page.tN < 16) { int i = (page.tHead + page.tN++) % 16; page.t[i].down = (short)down; page.t[i].x = (short)x; page.t[i].y = (short)y; }
    else { int i = (page.tHead + 15) % 16; page.t[i].down = (short)down; page.t[i].x = (short)x; page.t[i].y = (short)y; }
    LightLock_Unlock(&page.in);
}
static void pageRun(void *a) {
    (void)a; static LinkIn in; int down = 0, x = 0, y = 0;
    for (;;) {
        LightEvent_Wait(&page.go); if (page.quit) return;
        LightLock_Lock(&page.busy);
        if (state == ST_GAME) {
            int draw = 0, tick = 0, any = 0; u64 t0 = svcGetSystemTick(); page.since = t0;
            LightLock_Lock(&page.in);
            if (page.cancel) { page.cancel = 0; page.tN = 0; down = 0; LightLock_Unlock(&page.in); link_touch_cancel(); LightLock_Lock(&page.in); }
            if (page.drawer) { page.drawer = 0; LightLock_Unlock(&page.in); link_drawer(); draw = 1; LightLock_Lock(&page.in); }
            while (page.tN) { down = page.t[page.tHead].down; x = page.t[page.tHead].x; y = page.t[page.tHead].y; page.tHead = (page.tHead + 1) % 16; page.tN--; any = 1; LightLock_Unlock(&page.in); draw |= link_touch(down, x, y); LightLock_Lock(&page.in); }
            if (page.fresh) { page.fresh = 0; in = page.next; tick = 1; }
            LightLock_Unlock(&page.in);
            if (!any) draw |= link_touch(down, x, y);
            if (tick) { link_tick(&in); draw = 1; page.nTick++; }
            u64 t1 = svcGetSystemTick(); page.ticks += t1 - t0;
            if ((draw || link_moving()) && state == ST_GAME) { link_draw(pageBuf); drawBottom(pageBuf); page.nDraw++; }
            u64 t2 = svcGetSystemTick(); page.draws += t2 - t1; if (t2 - t0 > page.longest) page.longest = t2 - t0;
            page.since = 0;
        }
        LightLock_Unlock(&page.busy);
    }
}
static void pagePoll(void) { static LinkIn in; memset(&in, 0, sizeof in); in.running = 1; in.devUsed = (uint8_t)devUsed; link_poll(&in); LightLock_Lock(&page.in); page.next = in; page.fresh = 1; LightLock_Unlock(&page.in); }
static void changeScreen(int st) {
    LightLock_Lock(&page.busy);                        /* the page isn't in the middle of a picture */
    state = st; touchBlock = 1; LightLock_Lock(&page.in); page.cancel = 1; page.tN = 0; LightLock_Unlock(&page.in);
    LightLock_Unlock(&page.busy);
}
static void noThread(void *a) { (void)a; }
static int canUseCore2(void) {
    Thread t = threadCreate(noThread, NULL, 0x1000, 0x18, 2, false);
    if (!t) return 0;
    threadJoin(t, U64_MAX); threadFree(t);
    return 1;
}

/* ------------------------------------------------------------------ states: plain mGBA states, as on Android, each slot with a picture of the GBA's own middle of the screen, half its size */
static AppSlot slots[APP_SLOTS]; static uint16_t thumbs[APP_SLOTS][THUMB_W * THUMB_H];
#define TH_MAGIC 0x31544D53u
typedef struct { uint32_t magic, time; uint16_t px[THUMB_W * THUMB_H]; } Thumb;
static int saveStateFile(const char *p, void (*failed)(void)) {
    size_t n = gba_state_size(); void *b = n ? malloc(n) : NULL; if (!b) return 0;
    gba_save_settle();                                 /* gbajni.c's stateSave does the same */
    if (!gba_state_save(b, n)) { free(b); return 0; }
    store_put(p, b, n, failed); aos_ra_state_saved(p); return 1;
}
static int loadStateFile(const char *p) {
    store_wait();
    FILE *f = fopen(p, "rb"); if (!f) { char t[128]; snprintf(t, sizeof t, "%s.tmp", p); f = fopen(t, "rb"); }
    if (!f) return 0;
    fseek(f, 0, SEEK_END); long n = ftell(f); fseek(f, 0, SEEK_SET);
    uint8_t *b = n > 0 ? malloc((size_t)n) : NULL; int ok = b && fread(b, 1, (size_t)n, f) == (size_t)n && gba_state_load(b, (size_t)n);
    free(b); fclose(f); if (ok) aos_ra_state_loaded(p);
    return ok;
}
static void slotPath(char *p, size_t n, const char *ext, int slot) { snprintf(p, n, BASE_DIR "/slot%d.%s", slot, ext); }
static void readSlots(void) {
    Thumb *t = malloc(sizeof *t); if (!t) return;
    for (int i = 0; i < APP_SLOTS; i++) {
        char p[96]; slotPath(p, sizeof p, "th", i + 1); slots[i].time = 0; slots[i].thumb = NULL;
        if (store_get(p, t, sizeof *t) == (int)sizeof *t && t->magic == TH_MAGIC) { memcpy(thumbs[i], t->px, sizeof t->px); slots[i].time = t->time ? t->time : 1; slots[i].thumb = thumbs[i]; continue; }
        struct stat st; slotPath(p, sizeof p, "st", i + 1); if (!stat(p, &st)) slots[i].time = st.st_mtime > 0 ? (uint32_t)st.st_mtime : 1;      /* a state copied over from Android */
    }
    free(t);
}
const AppSlot *app_slot(int n) { return &slots[n < 1 ? 0 : n > APP_SLOTS ? APP_SLOTS - 1 : n - 1]; }
static void saveFailed(void) { saveBad = 1; }
int app_save_slot(int n) {
    if (!started || n < 1 || n > APP_SLOTS) return 0;
    char p[96]; slotPath(p, sizeof p, "st", n); if (!saveStateFile(p, saveFailed)) return 0;
    Thumb *t = calloc(1, sizeof *t); if (!t) return 1;
    int w = 0; const uint16_t *s = gba_shown_frame(&w); int x0 = (w - 240) / 2;
    for (int y = 0; y < THUMB_H; y++) for (int x = 0; x < THUMB_W; x++) {        /* the mean of four */
        const uint16_t *q = s + y * 2 * GBA3_STRIDE + x0 + x * 2; unsigned r = 0, g = 0, b = 0;
        for (int k = 0; k < 4; k++) { unsigned c = q[(k >> 1) * GBA3_STRIDE + (k & 1)]; r += c >> 11; g += c >> 5 & 63; b += c & 31; }
        t->px[y * THUMB_W + x] = (uint16_t)(r >> 2 << 11 | g >> 2 << 5 | b >> 2);
    }
    t->magic = TH_MAGIC; t->time = app_time(); memcpy(thumbs[n - 1], t->px, sizeof t->px); slots[n - 1].thumb = thumbs[n - 1]; slots[n - 1].time = t->time;
    slotPath(p, sizeof p, "th", n); store_put(p, t, sizeof *t, NULL);
    return 1;
}
static void afterLoad(void) { snd_flush(); memset(over, 0, sizeof over); overBosses = overPlate = 0; overGot = -1; noPic = 0; lk_clear(); }
static int startCore(void);
int app_load_slot(int n) {
    char p[96], m[24]; slotPath(p, sizeof p, "st", n);
    int was = started; if (!startCore()) return 0;
    if (!loadStateFile(p)) { if (!was) { ra_game_over(); gba_unload(); started = 0; } return 0; }
    afterLoad(); if (!was) ra_game_start(0); changeScreen(ST_GAME); snprintf(m, sizeof m, "Loaded slot %d", n); showOsd(m);       /* the menu has closed: the game says it */
    return 1;
}
#define AUTO BASE_DIR "/auto.st"
static int there(const char *p) { struct stat st; char t[128]; snprintf(t, sizeof t, "%s.tmp", p); return !stat(p, &st) || !stat(t, &st); }
static int haveAuto = -1;
int app_have_auto(void) { if (haveAuto < 0) haveAuto = there(AUTO); return haveAuto; }
int app_have_save(void) { return there(BASE_DIR "/game.sav"); }
static void watchSave(void) {
    aw_lock(); uint8_t *b = NULL; size_t n = 0; if (aw_dirty() && (b = malloc(4096))) n = aw_image(b, 4096); aw_unlock();
    if (n) store_put(BASE_DIR "/watch.bin", b, n, NULL); else free(b);
}
/* MainActivity.saveSession: the game's own save, the kills, and where the player is. All of it is on the card when this comes back */
static int saveSession(void) {
    gba_save_settle(); watchSave(); int bad = gba_save_flush() < 0; saveBad = 0;
    if (saveStateFile(AUTO, saveFailed)) haveAuto = 1; else bad = 1;
    store_wait(); if (saveBad) bad = 1;
    saveBad = 0; if (bad) logp("saving on the way out failed");
    return !bad;
}

/* ------------------------------------------------------------------ the playtest codes (MainActivity.devAction): hidden, behind the Konami code on the launcher */
static int r16(u32 a) { return gba_peek(a) | gba_peek(a + 1) << 8; }
static void copy16(u32 to, u32 from) { gba_poke(to, (unsigned)gba_peek(from)); gba_poke(to + 1, (unsigned)gba_peek(from + 1)); }
enum { G_STATE = 0x02000010, G_HP = 0x0201327A, G_MP = 0x0201327C, G_HP_MAX = 0x0201327E, G_MP_MAX = 0x02013280, G_GOLD = 0x02013290, G_USED = 0x02013294 };
static int inGame(void) { int s = gba_peek(G_STATE); return (s == 4 || s == 8) && r16(G_HP_MAX) > 0; }
int app_dev_used(void) { return devUsed; }
const char *app_dev(const char *what) {
    static const u32 SOULS[4] = { 0x0201331C, 0x02013354, 0x0201336E, 0x02013392 }; static const uint8_t N[4] = { 55, 24, 35, 6 };
    if (!started || !inGame()) return "Start a game first";
    devUsed = 1;
    if (!strcmp(what, "refill")) { copy16(G_HP, G_HP_MAX); copy16(G_MP, G_MP_MAX); return "Refilled"; }
    if (!strcmp(what, "souls")) {
        for (int k = 0; k < 4; k++) for (int i = 0; i < N[k]; i++) { u32 a = SOULS[k] + (u32)(i >> 1); int v = gba_peek(a), sh = (i & 1) * 4; if (!(v >> sh & 15)) gba_poke(a, (unsigned)(v | 1 << sh)); }
        return "All souls";
    }
    if (!strcmp(what, "potions")) { for (int i = 0; i < 25; i++) if (gba_peek(G_USED + (u32)i) < 9) gba_poke(G_USED + (u32)i, 9); return "Nine of each"; }
    if (!strcmp(what, "gold")) { int g = (r16(G_GOLD) | r16(G_GOLD + 2) << 16) + 50000; if (g > 999999) g = 999999; for (int i = 0; i < 4; i++) gba_poke(G_GOLD + (u32)i, (unsigned)(g >> 8 * i & 255)); return "50000 more gold"; }
    return "Done";
}

/* ------------------------------------------------------------------ a save from elsewhere (MainActivity.saveIoDone and cartSave): import.sav, .srm, .sps or .xps in the app's folder */
int app_import_name(char *out, size_t n) {
    static const char *const X[] = { "import.sav", "import.srm", "import.sps", "import.xps" }; struct stat st;
    for (int i = 0; i < 4; i++) { char p[96]; snprintf(p, sizeof p, BASE_DIR "/%s", X[i]); if (!stat(p, &st)) { snprintf(out, n, "%s", X[i]); return 1; } }
    return 0;
}
static const uint8_t *cartSave(const uint8_t *b, size_t n) {
    size_t o = 0;
    if (n > 0x80 && b[0] == 0x0D && !memcmp(b + 4, "SharkPortSave", 13)) {
        o = 17 + 4;                                    /* its type, then three texts, each with its length first */
        for (int i = 0; i < 3; i++) { uint32_t l; if (o + 4 > n) return NULL; memcpy(&l, b + o, 4); if (l > n - o - 4) return NULL; o += 4 + l; }
        o += 4 + 0x1C;                                 /* the data's length, and its own header */
    }
    return o <= n && n - o >= 0x8000 && !memcmp(b + o, "CASTLEVANIA2-010", 16) ? b + o : NULL;
}
int app_import(void) {
    char name[24], p[96], q[96]; if (started || !app_import_name(name, sizeof name)) return 0;
    uint8_t *b = malloc(0x100000); if (!b) return 0;
    snprintf(p, sizeof p, BASE_DIR "/%s", name); int n = store_get(p, b, 0x100000); const uint8_t *s = n > 0 ? cartSave(b, (size_t)n) : NULL; int ok = 0;
    if (s) {
        store_wait();
        remove(BASE_DIR "/game.sav.old"); if (!there(BASE_DIR "/game.sav") || !rename(BASE_DIR "/game.sav", BASE_DIR "/game.sav.old")) ok = save_replace3(BASE_DIR "/game.sav", s, 0x8000);
        if (ok) {                                      /* CONTINUE's state carries its own copy of the save: put aside */
            remove(BASE_DIR "/before-import.st"); rename(AUTO, BASE_DIR "/before-import.st"); haveAuto = -1;
            snprintf(q, sizeof q, "%s.done", p); remove(q); rename(p, q);
        } else if (!there(BASE_DIR "/game.sav")) rename(BASE_DIR "/game.sav.old", BASE_DIR "/game.sav");
    }
    free(b); logp("import of %s: %s", name, ok ? "done" : s ? "could not write" : "not this game's save");
    return ok;
}

/* ------------------------------------------------------------------ the app's states */
int app_running(void) { return started; }
double app_ms(void) { return (double)svcGetSystemTick() / (SYSCLOCK_ARM11 / 1000.0); }
uint32_t app_time(void) { return (uint32_t)time(NULL); }
void app_target(int enemy, int item) { aw_lock(); aw_target(enemy, item); aw_unlock(); }
void app_rebuild_kit(void) { if (!started) cap_begin(1); }
static int startCore(void) {
    if (started) return 1;
    cap_stop(); snd_music(0);
    gba_set_savedir(BASE_DIR); threadedNow = core2ok; gba_set_threaded(threadedNow);
    logp("drawing on %s", threadedNow ? "the third core" : "the main core");
    if (gba_load_mem(rom, romLen, romPath)) { logp("core could not load the ROM"); exitFlag = 1; return 0; }
    applySettings();
    /* one frame now: the core's first reset is what starts its drawing thread, and it doesn't say if that failed */
    gba_set_pad(0); gba_run();
    if (threadedNow) {
        int ok = gba_draw_thread_ok(); logp("drawing thread %s", ok > 0 ? "running" : "would not start");
        if (ok <= 0) { gba_unload(); threadedNow = 0; gba_set_threaded(0); if (gba_load_mem(rom, romLen, romPath)) { logp("core could not reload the ROM"); exitFlag = 1; return 0; } gba_set_pad(0); gba_run(); }
    }
    started = 1; aos_ra_live(1); devUsed = pf.codeHealth; afterLoad(); logMemory("after starting");
    return 1;
}
/* Pictures have stopped coming from the third core, whatever the reason: the game goes on, drawing on the main core. Slower, but it can be seen (Fire Emblem Dual 3DS). */
static void drawOnMainCore(void) {
    logp("no picture from the third core for %d frames: moving the drawing to the main core", noPic);
    size_t n = gba_state_size(); void *b = n ? malloc(n) : NULL; int have = b && gba_state_save(b, n);
    gba_unload(); threadedNow = 0; gba_set_threaded(0);
    if (gba_load_mem(rom, romLen, romPath)) { logp("core could not reload the ROM"); exitFlag = 1; free(b); return; }
    gba_set_pad(0); gba_run();
    if (have && !gba_state_load(b, n)) logp("the state would not come back");
    free(b); afterLoad(); showOsd("Drawing on the main core");
}
int app_start(int cont) {
    if (!startCore()) return 0;
    if (cont && !loadStateFile(AUTO)) { ra_game_over(); gba_unload(); started = 0; return 0; }
    afterLoad(); ra_game_start(!cont); changeScreen(ST_GAME);
    return 1;
}
static void letGo(void);
static void pauseGame(void) {
    changeScreen(ST_PAUSE); letGo(); snd_flush(); menu_show(); presentWait();
    size_t n; void *s = gba_save_changed(&n); if (s) store_put(BASE_DIR "/game.sav", s, n, gba_save_failed);
    if (prefsDirty) prefsSave();
}
void app_resume(void) { changeScreen(ST_GAME); snd_flush(); ra_resumed(); }
void app_reset(void) { gba_reset(); aos_ra_reset(); afterLoad(); changeScreen(ST_GAME); }
void app_quit(void) {
    if (started) {
        if (!saveSession()) { menu_toast("Save failed. Game still paused. Check storage and retry."); return; }
        ra_game_over(); raCardEnd = 0; gba_unload(); started = 0; lastPic = NULL; looksNow = NULL;
    }
    changeScreen(ST_LAUNCHER); snd_flush(); menu_show(); launcherTop(0); cap_begin(0);
}
void app_exit(void) { exitFlag = 1; }

/* ------------------------------------------------------------------ buttons (MainActivity's comboKey, act and combo) */
static u32 comboDown; static int comboHeld, comboUsed, rwKey, rwCombo, ffOn, rebindRow = -1; static u64 rebindAt;
static void letGo(void) { comboHeld = rwKey = rwCombo = 0; comboDown = 0; }
void app_rebind(int row) { rebindRow = row; rebindAt = osGetTime(); }
static int gameAct(int a) { return a >= 0 && PAD[a] != 0; }
static void setFast(int on) { if (on == ffOn) return; ffOn = on; showOsd(on ? "Fast forward" : "Normal speed"); snd_flush(); }
static void rewindStart(void) { showOsd(pf.rewind ? "Rewind" : "Rewind is off"); }
static void quick(int load) {
    if (!load) { showOsd(saveStateFile(BASE_DIR "/quick.st", saveFailed) ? "Quick saved" : "Save failed"); return; }
    if (!there(BASE_DIR "/quick.st")) { showOsd("No quick save yet"); return; }
    if (loadStateFile(BASE_DIR "/quick.st")) { afterLoad(); showOsd("Quick loaded"); } else showOsd("Load failed");
}
static void combo(int c) {
    if (c == COMBO_REWIND) { rwCombo = 1; rewindStart(); }
    else if (c == COMBO_FAST) setFast(!ffOn);
    else if (c == COMBO_SAVE1) showOsd(app_save_slot(1) ? "Saved to slot 1" : "Save failed");
    else if (!app_slot(1)->time) showOsd("Slot 1 is empty");
    else if (!app_load_slot(1)) showOsd("Load failed");
}
static void act(int a, int down) {
    if (a == ACT_REWIND) { rwKey = down; if (down) rewindStart(); return; }
    if (!down) return;
    if (a == ACT_MENU) pauseGame(); else if (a == ACT_FAST) setFast(!ffOn); else if (a == ACT_SAVE) quick(0); else if (a == ACT_LOAD) quick(1);
    else if (a == ACT_PANEL) { LightLock_Lock(&page.in); page.drawer = 1; LightLock_Unlock(&page.in); }
}
/* The game's pad from the 3DS's buttons as they are set, and everything the others do. *turbo: bit 0 B, 1 A */
static unsigned buttons(u32 held, u32 down, u32 up, int *turbo) {
    unsigned bits = 0; *turbo = 0;
    for (int k = 0; k < KEY3_N && state == ST_GAME; k++) {
        int a = pf.key[k];
        if (up & KEY3[k]) {
            if (comboDown & BTN(k)) { comboDown &= ~BTN(k); if (pf.combo[k] == COMBO_REWIND) rwCombo = 0; }
            else if (k == pf.comboKey) { int tap = comboHeld && !comboUsed; comboHeld = rwCombo = 0; if (tap && a >= 0 && !gameAct(a) && a != ACT_REWIND) { act(a, 1); act(a, 0); } }
            else if (a == ACT_REWIND) act(a, 0);
        }
        if (down & KEY3[k]) {
            if (k == pf.comboKey) { comboHeld = 1; comboUsed = 0; }
            else if (comboHeld && pf.combo[k] >= 0) { comboUsed = 1; comboDown |= BTN(k); combo(pf.combo[k]); }
            else if (a >= 0 && !gameAct(a)) act(a, 1);
        }
        if ((held & KEY3[k]) && !(comboDown & BTN(k)) && a >= 0) { if (gameAct(a)) bits |= PAD[a]; else if (k != pf.comboKey && (a == ACT_TURBO_B || a == ACT_TURBO_A)) *turbo |= a == ACT_TURBO_B ? 1 : 2; }
    }
    if (held & KEY_CPAD_UP) bits |= BTN(J_UP);
    if (held & KEY_CPAD_DOWN) bits |= BTN(J_DOWN);
    if (held & KEY_CPAD_LEFT) bits |= BTN(J_LEFT);
    if (held & KEY_CPAD_RIGHT) bits |= BTN(J_RIGHT);
    return bits;
}
/* a row of BUTTONS waits: the next button is its own, three seconds with none clear it, a touch leaves it. 1: it took this frame's buttons */
static int rebinding(u32 down, int touch) {
    if (rebindRow < 0) return 0;
    for (int k = 0; k < KEY3_N; k++) if (down & KEY3[k]) { int ok = keys_assign(k, rebindRow); rebindRow = -1; if (ok) prefsDirty = 1; menu_rebound(ok ? 0 : -2); return 1; }
    if (touch && osGetTime() - rebindAt > 300) { rebindRow = -1; touchBlock = 1; menu_rebound(-1); }
    else if (osGetTime() - rebindAt >= 3000) { keys_clear(rebindRow); rebindRow = -1; prefsDirty = 1; menu_rebound(-3); }
    return 1;
}

/* RetroAchievements looks at every frame the game runs, rewound ones too, as on Android */
static u64 raTicks, raMost; static int nRa;
static void raFrame(void) { if (!ra_active()) return; u64 t = svcGetSystemTick(); aos_ra_frame(); t = svcGetSystemTick() - t; raTicks += t; nRa++; if (t > raMost) raMost = t; }

/* ------------------------------------------------------------------ finding the ROM */
static uint32_t crc32of(const uint8_t *d, size_t n) {
    static uint32_t T[256]; static int ready;
    if (!ready) { for (uint32_t i = 0; i < 256; i++) { uint32_t c = i; for (int k = 0; k < 8; k++) c = c & 1 ? 0xEDB88320u ^ (c >> 1) : c >> 1; T[i] = c; } ready = 1; }
    uint32_t c = 0xFFFFFFFFu;
    for (size_t i = 0; i < n; i++) c = T[(c ^ d[i]) & 255] ^ (c >> 8);
    return c ^ 0xFFFFFFFFu;
}
static int wrongRom;
static int findIn(const char *dir) {
    DIR *d = opendir(dir); struct dirent *e; if (!d) return 0;
    while ((e = readdir(d))) {
        size_t n = strlen(e->d_name); if (n < 5 || strcasecmp(e->d_name + n - 4, ".gba")) continue;
        char p[320]; snprintf(p, sizeof p, "%s/%s", dir, e->d_name);
        FILE *f = fopen(p, "rb"); if (!f) continue;
        char code[4]; fseek(f, 0, SEEK_END); size_t len = (size_t)ftell(f); fseek(f, 0xAC, SEEK_SET);
        if (fread(code, 1, 4, f) != 4 || memcmp(code, "A2C", 3)) { fclose(f); continue; }
        u8 *b = malloc(len); if (!b) { fclose(f); logp("no memory for the ROM: %u bytes", (unsigned)len); continue; }
        fseek(f, 0, SEEK_SET); size_t r = fread(b, 1, len, f); fclose(f); if (r != len) { free(b); continue; }
        uint32_t c = crc32of(b, len);
        if (c == CRC_AOS) { rom = b; romLen = len; snprintf(romPath, sizeof romPath, "%s", p); closedir(d); return 1; }
        logp("%s: %.4s but CRC32 %08lX", p, code, (unsigned long)c); wrongRom = 1; free(b);
    }
    closedir(d);
    return 0;
}
static int findRom(int argc, char **argv) {
    char dir[256] = "";
    if (argc > 0 && argv && argv[0] && strchr(argv[0], '/')) {
        snprintf(dir, sizeof dir - 1, "%s", argv[0]); *strrchr(dir, '/') = 0;
        if (!strchr(dir, '/')) strcat(dir, "/");
        if (findIn(dir)) return 1;
    }
    static const char *const PLACES[] = { BASE_DIR, "sdmc:/3ds", "sdmc:/roms/gba", "sdmc:/roms", "sdmc:/gba" };
    for (size_t i = 0; i < sizeof PLACES / sizeof PLACES[0]; i++) if (findIn(PLACES[i])) return 1;
    snprintf(romDir, sizeof romDir, "%s", dir[0] ? dir : BASE_DIR);
    return 0;
}
static void waitExit(const char *msg) {
    gfxSetScreenFormat(GFX_BOTTOM, GSP_RGB565_OES); consoleInit(GFX_BOTTOM, NULL);
    printf("\n  ARIA OF SORROW DUAL 3DS\n  %s\n\n%s\n\n  Press START to quit.\n", VERSION_3DS, msg);
    while (aptMainLoop()) { hidScanInput(); if (hidKeysDown() & KEY_START) break; gfxFlushBuffers(); gspWaitForVBlank(); }
}

/* ------------------------------------------------------------------ HOME and the lid: everything is on the card before the 3DS takes the app away */
static aptHookCookie cookie; static int hooked;
static void aptEvent(APT_HookType hook, void *param) {
    (void)param;
    if (hook == APTHOOK_ONSUSPEND || hook == APTHOOK_ONSLEEP) { if (hooked && started) saveSession(); if (prefsDirty) prefsSave(); store_wait(); }
    if (hook == APTHOOK_ONRESTORE || hook == APTHOOK_ONWAKEUP) snd_flush();
}

#ifdef CTR_TEST
/* the screens as they are, for tests/ctr: both framebuffers as pictures on the card */
static void shot1(int k, int eye) {
    char p[96]; snprintf(p, sizeof p, BASE_DIR "/shot_%02d%s.ppm", k, eye ? "r" : ""); FILE *f = fopen(p, "wb"); if (!f) return;
    const uint8_t *t = gfxGetFramebuffer(GFX_TOP, eye ? GFX_RIGHT : GFX_LEFT, NULL, NULL); const uint16_t *b = (const uint16_t *)gfxGetFramebuffer(GFX_BOTTOM, GFX_LEFT, NULL, NULL); static uint8_t o[400 * 480 * 3]; memset(o, 0, sizeof o);
    GSPGPU_InvalidateDataCache(t, 400 * 240 * 3);
    for (int y = 0; y < 240; y++) for (int x = 0; x < 400; x++) { const uint8_t *q = t + (x * 240 + 239 - y) * 3; uint8_t *d = o + (y * 400 + x) * 3; d[0] = q[2]; d[1] = q[1]; d[2] = q[0]; }
    for (int y = 0; y < 240; y++) for (int x = 0; x < 320; x++) { unsigned c = b[x * 240 + 239 - y]; uint8_t *d = o + ((y + 240) * 400 + x + 40) * 3; d[0] = (uint8_t)((c >> 11) * 255 / 31); d[1] = (uint8_t)((c >> 5 & 63) * 255 / 63); d[2] = (uint8_t)((c & 31) * 255 / 31); }
    fprintf(f, "P6\n400 480\n255\n"); fwrite(o, 1, sizeof o, f); fclose(f); logp("shot %d, %d sparks and lights, the first at %.0f, %.0f", k, looksNow ? looksNow->nq : 0, looksNow && looksNow->nq ? looksNow->q[0].x[0] : 0.0f, looksNow && looksNow->nq ? looksNow->q[0].y[0] : 0.0f);
}
static void shot(int k) { shot1(k, 0); if (gfxIs3D()) shot1(k, 1); }
#endif

int main(int argc, char **argv) {
    gfxInitDefault();
    osSetSpeedupEnable(true);
    APT_CheckNew3DS(&n3ds);
    s64 emu = 0; onEmulator = R_SUCCEEDED(svcGetSystemInfo(&emu, 0x20000, 0)) && emu == 2;
    mkdir("sdmc:/3ds", 0777); mkdir(BASE_DIR, 0777);
    logFile = fopen(BASE_DIR "/aos-3ds.log", "w");
    logp("Aria of Sorrow Dual 3DS %s, %s 3DS%s", VERSION_3DS, n3ds ? "New" : "old", onEmulator ? " (emulator)" : "");
    { extern u32 __ctru_heap_size, __ctru_linear_heap_size;     /* what the 3DS gave this launch: a .3dsx gets its host's memory, a .cia its own */
      logp("memory: heap %u KB, linear %u KB (%u KB free)", (unsigned)(__ctru_heap_size / 1024), (unsigned)(__ctru_linear_heap_size / 1024), (unsigned)(linearSpaceFree() / 1024)); }
    if (!n3ds) { waitExit("  This needs a New 3DS or New 2DS:\n  the older ones are too slow for it."); if (logFile) fclose(logFile); gfxExit(); return 0; }
    LightLock_Init(&page.in); LightLock_Init(&page.busy); LightEvent_Init(&page.go, RESET_ONESHOT);
    prefs_defaults(); prefsLoad();
#ifdef TEST_PREFS
    TEST_PREFS
#endif
    if (!findRom(argc, argv)) {
        char msg[640];
        snprintf(msg, sizeof msg, "  Put your ROM of\n  Castlevania: Aria of Sorrow (USA)\n  (A2CE, CRC32 35536183) in:\n  %s\n  or %s\n  as any .gba name.\n  (no game data ships with this app)%s", romDir, BASE_DIR,
                 wrongRom ? "\n\n  An Aria of Sorrow ROM was found, but\n  not that one: see aos-3ds.log" : "");
        logp("no ROM"); waitExit(msg); if (logFile) fclose(logFile); gfxExit(); return 0;
    }
    logp("ROM %s", romPath);
    core2ok = canUseCore2(); logp("third core %s", core2ok ? "available" : "refused");
    if (!ag_init(rom, romLen)) logp("the game's names and letters would not read");
    gfxSetScreenFormat(GFX_TOP, GSP_BGR8_OES); gfxSetScreenFormat(GFX_BOTTOM, GSP_RGB565_OES); gfxSetDoubleBuffering(GFX_TOP, true); gfxSetDoubleBuffering(GFX_BOTTOM, false);
    hidSetRepeatParameters(24, 6);
    for (int i = 0; i < 3; i++) { gameLin[i] = linearAlloc(GBA3_STRIDE * 160 * 2); if (gameLin[i]) memset(gameLin[i], 0, GBA3_STRIDE * 160 * 2); }
    if (!gameLin[0] || !gameLin[1] || !gameLin[2] || !tg_init()) { logp("the GPU would not start"); waitExit("  The GPU would not start."); if (logFile) fclose(logFile); gfxExit(); return 0; }
    logp("video memory free: %u KB", tg_vram() / 1024); gba_set_frames(gameLin[0], gameLin[1], gameLin[2]);
    if (lk_init()) for (int i = 0; i < 3; i++) { gamePl[i] = linearAlloc(WP_STRIDE * 320 * 2); if (!gamePl[i]) break; memset(gamePl[i], 0, WP_STRIDE * 320 * 2); }
    if (gamePl[2]) gba_set_planes(gamePl[0], gamePl[1], gamePl[2]); else logp("no memory for the Graphics effects");
    { u8 m = 0; if (R_SUCCEEDED(cfguInit())) { CFGU_GetSystemModel(&m); cfguExit(); } canDeep = m != CFG_MODEL_N2DSXL && m != CFG_MODEL_2DS; logp("model %d, %s 3D slider", m, canDeep ? "a" : "no"); }
    gfxScreenSwapBuffers(GFX_BOTTOM, false);
    logp("GPU started; storage, core, sound");
    s32 prio = 0x30; svcGetThreadPriority(&prio, CUR_THREAD_HANDLE);
    store_start(); gba_init(BASE_DIR, BASE_DIR); snd_init(); rw_start(prio + 1); cap_init(); cards_load(); readSlots();
    aw_lock(); aw_load(BASE_DIR "/watch.bin"); aw_unlock();
    aptHook(&cookie, aptEvent, NULL); hooked = 1;
    applySettings();
    logp("the castle and the Link page");
    { u64 t = svcGetSystemTick(); ag_world(); link_init(); logp("made in %u ms", (unsigned)((svcGetSystemTick() - t) / (SYSCLOCK_ARM11 / 1000))); }
    page.th = threadCreate(pageRun, NULL, 0x10000, prio + 1, 0, false); if (!page.th) logp("the Link page's thread would not start");
    logMemory("before the launcher"); logp("title capture %s; the launcher", app_kit_state() >= 2 ? "on the card" : "not made yet");
    ra_start(); menu_show();

    int cont = 0;
#if defined(CTR_TEST) && !defined(TEST_LAUNCHER)
    cont = -1;
#endif
    if (pf.skipLauncher && app_have_auto()) cont = 1;
    if (!cont || !app_start(cont > 0)) { launcherTop(0); cap_begin(0); }

    static int16_t snd[16384];
    u64 secAt = osGetTime(), bootAt = secAt, due = 0; int frames = 0, shown = 0, frame = 0, pauseHeld = 0, tick = 0, logN = 0, rewound = 0, rwFast = 0, skipped = 0, nSkip = 0; u32 heldWas = 0; const char *rwMsg = NULL;
    struct { u64 gba, top, wait, max; int nGba, n; } tm; memset(&tm, 0, sizeof tm);
    while (aptMainLoop() && !exitFlag) {
        hidScanInput();
        u32 held = hidKeysHeld(), rep = hidKeysDownRepeat(); int tDown = (held & KEY_TOUCH) != 0, tx = 0, ty = 0;
        if (tDown) { touchPosition t; hidTouchRead(&t); tx = t.px; ty = t.py; }
#ifdef CTR_TEST
        {   /* test build only (tests/ctr): buttons and taps by frame, because an emulator's input can't be driven headless. TEST_SCRIPT entries: { frame, frames, 3DS buttons (KEY_), tap x, tap y, act, a } */
            static const struct { int at, len; u32 keys; int tx, ty, act, a; } S[] = { TEST_SCRIPT }; static u32 was; u32 k = 0; int tapX = -1, tapY = 0;
            for (size_t i = 0; i < sizeof S / sizeof S[0]; i++) {
                if (frame < S[i].at || frame >= S[i].at + S[i].len) continue;
                k |= S[i].keys; if (S[i].tx >= 0) { tapX = S[i].tx; tapY = S[i].ty; }
                if (frame != S[i].at) continue;
                if (S[i].act == 1) shot(S[i].a); else if (S[i].act == 2) { pf.wide = (uint8_t)S[i].a; app_settings_changed(); } else if (S[i].act == 3) logp("test: slot %d saved %d", S[i].a, app_save_slot(S[i].a)); else if (S[i].act == 4) logp("test: slot %d loaded %d", S[i].a, app_load_slot(S[i].a));
                else if (S[i].act == 5) logp("test: start %d", app_start(S[i].a)); else if (S[i].act == 6) app_quit(); else if (S[i].act == 7) app_target(S[i].a >> 16, S[i].a & 0xFFFF); else if (S[i].act == 8) logp("test: import %d", app_import()); else if (S[i].act == 10) { char pw[] = "not-a-password"; if (S[i].a == 1) ra_login("Tester", pw); else if (S[i].a == 2) app_ra_logout(); else if (S[i].a >= 3) app_ra_on(S[i].a - 3); else app_ra_login(); } else if (S[i].act == 9) logp("test: dev %s", app_dev(S[i].a == 0 ? "refill" : S[i].a == 1 ? "souls" : S[i].a == 2 ? "potions" : "gold"));
            }
            held |= k; rep |= k & ~was; was = k; if (tapX >= 0) { tDown = 1; tx = tapX; ty = tapY; }
        }
#ifdef TEST_STATE
        if (frame == 2) { if (loadStateFile(TEST_STATE)) afterLoad(); else logp("test state failed: " TEST_STATE); }
#endif
#ifdef TEST_QUIT
        if (frame == TEST_QUIT) break;
#endif
#endif
        u32 down = held & ~heldWas, up = heldWas & ~held; heldWas = held;
        if (!tDown) touchBlock = 0;
        if (saveBad) { saveBad = 0; showOsd("Save failed"); if (state != ST_GAME) menu_toast("Save failed"); }
        if (state != ST_GAME) {
            int st = state;
            if (!rebinding(down, tDown && !touchBlock)) {
                if (touchBlock) tDown = 0;
                if (rep & (KEY_DUP | KEY_CPAD_UP)) menu_pad(MP_UP);
                if (rep & (KEY_DDOWN | KEY_CPAD_DOWN)) menu_pad(MP_DOWN);
                if (rep & (KEY_DLEFT | KEY_CPAD_LEFT)) menu_pad(MP_LEFT);
                if (rep & (KEY_DRIGHT | KEY_CPAD_RIGHT)) menu_pad(MP_RIGHT);
                if ((down & KEY_A) && state == st) menu_pad(MP_OK);
                if ((down & KEY_B) && state == st) menu_pad(MP_BACK);
                if ((down & KEY_START) && state == ST_PAUSE) app_resume();
                if (state == st) menu_touch(tDown, tx, ty);
            }
            if (state == ST_LAUNCHER) { cap_step(8); snd_music(pf.music && pf.audio); snd_music_tick(); if (settingsNew) applySettings(); }
            if (state == ST_PAUSE && settingsNew) presentWait();
            if (state != ST_GAME && ++tick % 3 == 0) { if (menu_tick() && state != ST_GAME) { menu_draw(menuBuf); drawBottom(menuBuf); } if (state == ST_LAUNCHER && tick % 6 == 0) launcherTop(tick / 3); }
            if (tick % 6 == 0) ra_pump();
            if (tick % 60 == 0) ra_idle();
            if (prefsDirty && tick % 60 == 0) prefsSave();
            frame++; if (state == ST_GAME) { due = 0; pauseHeld = 1; heldWas = held; continue; }
            gspWaitForVBlank(); continue;
        }

        /* in the game */
        int turbo; unsigned bits = buttons(held, down, up, &turbo);
        if (state != ST_GAME) { frame++; continue; }
        int both = (bits & (BTN(J_SELECT) | BTN(J_START))) == (BTN(J_SELECT) | BTN(J_START));      /* SELECT and START: the pause menu, once a press */
        if (both && !pauseHeld) { pauseHeld = 1; pauseGame(); frame++; continue; }
        if (!both) pauseHeld = 0; else bits &= ~(BTN(J_SELECT) | BTN(J_START));
        if (!touchBlock) pageTouch(tDown, tx, ty);
        if (settingsNew) applySettings();

        u64 t0 = svcGetSystemTick(); int rew = (rwKey || rwCombo) && pf.rewind, fast = ffOn && !rew, runs = fast ? 3 : 1, drawn = 1;
        if (fast != rwFast) { rwFast = fast; rw_every(RW_EVERY); }
        for (int r = 0; r < runs; r++) {
            if (rew && !rewound) {                     /* a step back (rewind.c), drawn by a frame with no buttons. Each is RW_EVERY frames, so one every other refresh is twice as fast as it went */
                if (frame & 1) { drawn = 0; break; }
                int s = rw_step(); if (s < 0) { drawn = 0; break; }
                const char *m = s ? "Rewind" : "No further back"; if (m != rwMsg || osGetTime() + 300 > osdEnd) { rwMsg = m; showOsd(m); }
                gba_set_pad(0); gba_run(); frames++; raFrame(); gba_audio(snd, 16384); continue;
            }
            unsigned b = bits; if ((frame + r) & 2) b |= (turbo & 1 ? BTN(J_B) : 0) | (turbo & 2 ? BTN(J_A) : 0);
            gba_set_pad(b);
            skipped = r + 1 < runs;
            if (skipped) gba_skip_next_render();
            gba_run(); frames++; raFrame(); if (pf.souls) lk_game(1, gx0, gy0); if (r + 1 == runs && gba_left_out()) { skipped = 1; nSkip++; }
            if (pf.codeHealth && pf.devUnlock && (frame + r) % 30 == 0 && inGame()) { copy16(G_HP, G_HP_MAX); devUsed = 1; }
            int n = gba_audio(snd, 16384); if (!fast && pf.audio) snd_push(snd, n);
        }
        if (!rew) rwMsg = NULL;
        u64 t1 = svcGetSystemTick(); int w = 0; const uint16_t *pic = gba_take_frame(&w);
        if (!pic && drawn && !skipped && gba_frames_async()) {
            u64 until = t0 + (u64)(SYSCLOCK_ARM11 / SCREEN_HZ) - (u64)(SYSCLOCK_ARM11 / 666);
            while (!pic && svcGetSystemTick() < until) { gba_nudge(); svcSleepThread(200000); pic = gba_take_frame(&w); }
        }
        u64 t2 = svcGetSystemTick();
        if (pic) noPic = 0;                                               /* a late one may come during a frame left out */
        if (threadedNow && drawn && !skipped) { if (!pic && ++noPic >= 150) { drawOnMainCore(); if (exitFlag) break; frame++; continue; } }
        if (frame % 6 == 0) readOver(); else if (frame % 6 == 3) ra_pump();
        if (present(pic, w) && pic) shown++;
        u64 t3 = svcGetSystemTick();
        ++frame;
        if (frame % 4 == 0) pagePoll();
        LightEvent_Signal(&page.go);
        /* The page has the time this thread leaves over. When that's none (a heavy scene), it gets a little anyway: a map that stands still is worse than a frame come late */
        { u64 since = page.since; if (since && svcGetSystemTick() - since > (u64)(SYSCLOCK_ARM11 / 10)) svcSleepThread(3000000); }
        if (frame % 60 == 0) { size_t n; void *s = gba_save_changed(&n); if (s) store_put(BASE_DIR "/game.sav", s, n, gba_save_failed); if (prefsDirty) prefsSave(); }
        if (frame % 1800 == 0) watchSave();
        tm.gba += t1 - t0; tm.nGba += runs; tm.wait += t2 - t1; tm.top += t3 - t2; tm.n++;
        u64 t4 = svcGetSystemTick(); if (t4 - t0 > tm.max) tm.max = t4 - t0;
        if (osGetTime() - secAt >= 1000) {
            u64 now = osGetTime(); int ms = (int)(now - secAt); secAt = now; fpsGame = (frames * 1000 + ms / 2) / ms; fpsShown = (shown * 1000 + ms / 2) / ms; frames = shown = 0;
            static struct { u64 gba, top, wait, stall, wide, line, span, rw, pt, pd, max, plong; int nGba, n, nt, nd, sec; } s5;
            s5.gba += tm.gba; s5.top += tm.top; s5.wait += tm.wait; s5.nGba += tm.nGba; s5.n += tm.n; if (tm.max > s5.max) s5.max = tm.max;
            s5.stall += gba_wait_ticks(); s5.wide += gba_wide_ticks(); s5.line += gba_line_ticks(); s5.span += gba_span_ticks(); s5.rw += rw_ticks(); s5.pt += page.ticks; s5.pd += page.draws; s5.nt += page.nTick; s5.nd += page.nDraw; if (page.longest > s5.plong) s5.plong = page.longest;
            page.ticks = page.draws = page.longest = 0; page.nTick = page.nDraw = 0; memset(&tm, 0, sizeof tm);
            if (++s5.sec == 5) {
                const double M = SYSCLOCK_ARM11 / 1000.0; int g = s5.nGba ? s5.nGba : 1, n = s5.n ? s5.n : 1;
                logp("%ds: %d fps, %d shown, %d left out | game %.1f ms (stalled %.1f, rewind %.2f), picture wait %.1f, top %.1f, longest %.1f | drawing core %.1f a picture, %.1f of it the wide part, %.1f from start to end | page think %.1f draw %.1f longest %.1f | sound queue %d", (int)((now - bootAt) / 1000), fpsGame, fpsShown, nSkip,
                     s5.gba / M / g, s5.stall / M / g, s5.rw / M / g, s5.wait / M / n, s5.top / M / n, s5.max / M, s5.line / M / (n > nSkip ? n - nSkip : 1), s5.wide / M / (n > nSkip ? n - nSkip : 1), s5.span / M / (n > nSkip ? n - nSkip : 1), s5.nt ? s5.pt / M / s5.nt : 0.0, s5.nd ? s5.pd / M / s5.nd : 0.0, s5.plong / M, snd_queued);
                if (nLook) { logp("  looks: light %d depth %d souls %d water %d screen %d 3D %d, %.2f ms a picture for the light and sparks; GPU %.1f ms", pf.light, pf.depth, pf.souls, pf.water, pf.screen, deepOn(), lookTicks / M / nLook, tg_gpu_ms()); lookTicks = 0; nLook = 0; }
                if (nRa) { logp("  achievements: %.2f ms a frame, the longest %.1f", raTicks / M / nRa, raMost / M); raTicks = raMost = 0; nRa = 0; }
                memset(&s5, 0, sizeof s5); nSkip = 0; if (++logN % 12 == 0) { int o[10]; rw_info(o); logp("  rewind holds %d states, %d KB", o[0], o[1]); logMemory("  memory"); }
            }
        }
        { const u64 refresh = (u64)(SYSCLOCK_ARM11 / SCREEN_HZ);
          if (fast) due = t0 + refresh;
          if (pace_wait(svcGetSystemTick(), &due, refresh)) { gspWaitForVBlank(); pace_waited(svcGetSystemTick(), &due, refresh); } }
    }
    logp("closing");
    hooked = 0; if (page.th) { page.quit = 1; LightEvent_Signal(&page.go); threadJoin(page.th, U64_MAX); threadFree(page.th); }
    cap_stop();
    if (started) { saveSession(); ra_game_over(); gba_unload(); }
    ra_stop();
    if (prefsDirty) prefsSave();
    rw_stop(); store_stop(); snd_exit(); aptUnhook(&cookie);
    logp("closed"); if (logFile) fclose(logFile);
    tg_fini(); gfxExit();
    return 0;
}
