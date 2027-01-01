/* aoslink.c - assets/link/link.js in C, on the 3DS's bottom screen: the MAP (the whole castle), and in the panel DROPS, QUEST, SOULS and STATUS, the quiet screen, the end card
 * with its signature, and the Link tour. The same names in the same order, at the layout link.js picks for 320 x 240 with a screen of its own (DUAL).
 * tests/ctr/link_parity.py compares the two pixel by pixel from the same dumps. A change to link.js needs making here too.
 * Left out, as nothing on a 3DS reaches them: BACK over the game, the panel over a single screen (onPanelKey, onLinkOut), the small signed box, layouts for other sizes.
 *
 * link_poll runs on the game's thread and only copies memory. Everything else is the page's thread's, and knows the game only by the LinkIn it was handed. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdarg.h>
#include <math.h>
#include <time.h>
#include "aosart.h"

#define W LINK_W
#define H LINK_H
#define LEN(a) ((int)(sizeof(a) / sizeof *(a)))
void gba_read(uint32_t a, uint8_t *out, size_t n);
void aw_target_get(int out[5]);
void aw_last(int out[2]);
void aw_kills(uint32_t out[AG_FOES]);

/* ------------------------------------------------------------------ RAM: link.js's FIELDS, end to end. Every address is in RAM-MAP.md */
enum { F_STATE = 0, F_SUB = F_STATE + 1, F_PLACE = F_SUB + 1, F_ROOMB = F_PLACE + 2, F_TIME = F_ROOMB + 4, F_VIS = F_TIME + 4, F_OPENED = F_VIS + 0x280, F_GOT = F_OPENED + 4, F_RUSH = F_GOT + 32,
       F_POS = F_RUSH + 1, F_CAM = F_POS + 8, F_SUM = F_CAM + 12, F_NUM = F_SUM + 12, F_KNOWN = F_NUM + 0x12F, F_END = F_KNOWN + 16 };
_Static_assert(F_END == 1040, "link.js's FIELDS come to 1040 bytes");
_Static_assert(F_END <= LINK_RAM, "LinkIn.ram must hold them all");
void link_poll(LinkIn *in) {
    static const struct { uint32_t a; uint16_t o, n; } F[] = {
        { 0x2000010, F_STATE, 1 }, { 0x2000064, F_SUB, 1 }, { 0x200008C, F_PLACE, 2 }, { 0x200009E, F_ROOMB, 4 }, { 0x20000AC, F_TIME, 4 }, { 0x20000B4, F_VIS, 0x280 }, { 0x200033C, F_OPENED, 4 },
        { 0x2000360, F_GOT, 32 }, { 0x20004CC, F_RUSH, 1 }, { 0x2000524, F_POS, 8 }, { 0x200A094, F_CAM, 12 }, { 0x20131EE, F_SUM, 12 }, { 0x2013266, F_NUM, 0x12F }, { 0x20133A0, F_KNOWN, 16 } };
    for (int i = 0; i < LEN(F); i++) gba_read(F[i].a, in->ram + F[i].o, F[i].n);
    aw_last(in->last); aw_target_get(in->t); aw_kills(in->kills);
}

typedef struct {
    uint8_t b[F_END];
    int game, inPlay, area, room, hard, x, y, julius, wear[6], level, hp, mp, maxHp, maxMp, atk, def, str, con, intl, lck;
    uint32_t frames, exp, gold;
} Ram;
static Ram ramS, lastS; static Ram *ram, *lastRam;
static int last[2] = { -1, 0 }, tg[5] = { 0, 0, 0, 0, -1 }; static uint32_t kills[AG_FOES]; static int pausedNow, devUsed;      /* the watch's part; good while there's a ram */
static int s16(const uint8_t *b, int i) { return (int16_t)(b[i] | b[i + 1] << 8); }
static int u16(const uint8_t *b, int i) { return b[i] | b[i + 1] << 8; }
static void parse(Ram *r, const uint8_t *src) {
    memcpy(r->b, src, F_END);
    const uint8_t *b = r->b, *n = b + F_NUM - 0x66, *c = b + F_CAM, *p = b + F_POS, *s = b + F_SUM, *t = b + F_TIME;
    r->game = b[F_STATE]; r->inPlay = r->game == 4 || r->game == 8;      /* 8: the boss rush */
    r->area = b[F_ROOMB]; r->room = b[F_ROOMB + 1]; r->hard = (b[F_ROOMB + 3] & 0xF0) != 0;
    r->frames = t[0] | t[1] << 8 | t[2] << 16 | (uint32_t)t[3] << 24;
    r->x = s16(c, 6) + s16(p, 2); r->y = s16(c, 10) + s16(p, 6);         /* Soma in the room: the camera's corner, and where he is on the screen */
    r->julius = n[0x66] == 1; for (int i = 0; i < 6; i++) r->wear[i] = n[0x68 + i];                        /* weapon, red, blue, yellow, body, the other thing worn; FF: none */
    r->level = n[0x79]; r->hp = u16(n, 0x7A); r->mp = u16(n, 0x7C); r->maxHp = u16(n, 0x7E); r->maxMp = u16(n, 0x80);
    r->exp = (uint32_t)u16(n, 0x8C) | (uint32_t)u16(n, 0x8E) << 16; r->gold = (uint32_t)u16(n, 0x90) | (uint32_t)u16(n, 0x92) << 16;
    r->atk = s16(s, 0); r->def = s16(s, 2); r->str = s16(s, 4); r->con = s16(s, 6); r->intl = s16(s, 8); r->lck = s16(s, 10);
}

/* ------------------------------------------------------------------ the page's state */
enum { DROPS, QUEST, SOULS, STATUS, NTABS };
static const char *const TAB_NAMES[NTABS] = { "Drops", "Quest", "Souls", "Status" };
static const AgWorld *world; static int romOk, tickN, tab, tabH = 14, tabY = H - 14;
static uint16_t *fbp;                                                    /* what's drawn on; NULL while only the buttons are worked out */
static int stale;                                                        /* a tap changed something that hasn't been drawn yet */

static int rnd(double v) { return (int)floor(v + 0.5); }                 /* Math.round */
static int imax(int a, int b) { return a > b ? a : b; }
static int imin(int a, int b) { return a < b ? a : b; }
static double fmaxd(double a, double b) { return a > b ? a : b; }
static double fmind(double a, double b) { return a < b ? a : b; }
/* words put together: one of twelve buffers in turn */
static __attribute__((format(printf, 1, 2))) const char *F(const char *fmt, ...) {
    static char buf[12][400]; static int k; char *o = buf[k = k == 11 ? 0 : k + 1]; va_list a;
    va_start(a, fmt); vsnprintf(o, sizeof buf[0], fmt, a); va_end(a);
    return o;
}
/* Number.toFixed for 1 or 2 places: printf's, but for a half exactly, which JS takes up (only eighths, or quarters with one place, are exact) */
static const char *fixed(double v, int d) { double e = v * (d == 1 ? 4 : 8); if (e == floor(e) && fmod(e, 2) != 0) v += 1e-7; return F("%.*f", d, v); }
static const char *clockOf(uint32_t f) { unsigned s = f / 60; return F("%u:%02u:%02u", s / 3600, s / 60 % 60, s % 60); }

static void target(void) { cv_target(fbp, fbp ? W : 0, fbp ? H : 0); }
static void text(const char *s, int x, int y, uint32_t c) { ag_text(s, x, y, c, 1); }
static void textR(const char *s, int x, int y, uint32_t c) { ag_textR(s, x, y, c, 1); }
static void textC(const char *s, double x, int y, uint32_t c) { ag_textC(s, (float)x, y, c, 1); }

/* ------------------------------------------------------------------ what's held, taken, beaten */
static int got(int f) { return f >= 0 && f < 256 && ram->b[F_GOT + (f >> 3)] >> (f & 7) & 1; }                 /* a pickup taken */
static int beaten(int f) { return u16(ram->b, F_GOT + 0x1E) >> f & 1; }
/* The map's cells, two words a row for each half: walked in, then revealed (which the game's map draws grey, and its RATE counts) */
static int visBit(int x, int y, int w) { return ram->b[F_VIS + y * 8 + w * 4 + (x >> 5) * 0x140 + ((x & 31) >> 3)] >> (x & 7) & 1; }
static int nib(int a, int k) { return ram->b[F_NUM + a - 0x66 + (k >> 1)] >> (k & 1) * 4 & 15; }
/* How many are held: items from their counts, souls from their half bytes (two sets, which the game adds up) */
static int held(int id) {
    static const short A[3][2] = { { 0x11C, 0x138 }, { 0x154, 0x161 }, { 0x16E, 0x180 } };
    if (!ag_isSoul(id)) return id < 1 ? 0 : ram->b[F_NUM + (id <= 136 ? 0x94 : 0) - 0x66 + id - 1];
    int s = ag_soulKind(id), k = ag_soulPlace(id) - 1; if (k < 0) return 0;
    return s >= 3 ? k < 6 && nib(0x192, k) : nib(A[s][0], k) + nib(A[s][1], k);
}
static int have(int id) { return held(id) > 0; }
static const AgRoom *roomNow(void) { for (int i = 0; i < world->nRooms; i++) if (world->rooms[i].a == ram->area && world->rooms[i].q == ram->room) return &world->rooms[i]; return NULL; }
static int cellNow(int *cx, int *cy) {
    if (ram->game != 4) return 0;
    int p = u16(ram->b, F_PLACE), x = (p & 127) + (ram->x >> 8), y = (p >> 7 & 127) + (ram->y >> 8);
    if (x < 0 || y < 0 || x >= AG_MW || y >= AG_MH || !world->kind[y * AG_MW + x]) return 0;
    *cx = x; *cy = y; return 1;
}

/* ------------------------------------------------------------------ the Chaotic Realm: the game shows no map there and keeps no record of its rooms, so the page keeps its own, for the game it saw them in */
#define REALM_CELLS ((AG_MH - AG_REALM) * AG_MW)
static struct { uint32_t magic, t; uint8_t c[REALM_CELLS / 8]; } realm; static int realmN, realmVer;
#define REALM_MAGIC 0x314D4C52u                                          /* "RLM1" */
static int realmBit(int k) { k -= AG_REALM * AG_MW; return realm.c[k >> 3] >> (k & 7) & 1; }
static void realmLoad(void) {
    if (store_read("realm.bin", &realm, sizeof realm) != (int)sizeof realm || realm.magic != REALM_MAGIC) { memset(&realm, 0, sizeof realm); realm.magic = REALM_MAGIC; }
    realmN = 0; for (int i = 0; i < REALM_CELLS; i++) realmN += realm.c[i >> 3] >> (i & 7) & 1;
}
static void realmTick(void) {
    if (ram->game != 4 || ram->b[F_SUB] != 1 || !world) return;
    int x, y, here = cellNow(&x, &y);
    if ((int64_t)ram->frames < (int64_t)realm.t - 36000 && realmN) { memset(realm.c, 0, sizeof realm.c); realm.t = ram->frames; realmN = 0; realmVer++; store_write("realm.bin", &realm, sizeof realm); }      /* another game, ten minutes and more behind */
    if (!here || y < AG_REALM) return;
    int k = y * AG_MW + x; if (realmBit(k)) return;
    k -= AG_REALM * AG_MW; realm.c[k >> 3] |= (uint8_t)(1 << (k & 7)); realmN++; realmVer++;
    if (ram->frames > realm.t) realm.t = ram->frames;
    store_write("realm.bin", &realm, sizeof realm);
}
static int inRealm(void) { return ram->area == 11; }

/* ------------------------------------------------------------------ buttons: what a tap at a place does */
enum { B_NOTHING, B_ENDCARD, B_NEXT, B_STOP, B_FILTER, B_TRACK, B_RESET, B_KIND, B_TAB, B_PULL, B_SIGN, B_SAVE, B_CLOSE, B_CLEAR, B_PADBACK, B_TOURPREV, B_TOURNEXT };
typedef struct { short x, y, w, h; uint8_t kind; short a, b, c; const char *label; } Button;      /* label: a constant */
static Button buttons[40]; static int nButtons;
static void addButton(int x, int y, int w, int h, const char *label, int kind, int a, int b, int c) {
    if (nButtons < LEN(buttons)) buttons[nButtons++] = (Button){ (short)x, (short)y, (short)w, (short)h, (uint8_t)kind, (short)a, (short)b, (short)c, label };
}
typedef struct { int x, y, w, h; } Box;
static int inBox(const Box *b, int x, int y) { return b->w > 0 && x >= b->x && x < b->x + b->w && y >= b->y && y < b->y + b->h; }
/* the tour's parts: where each was last drawn */
enum { P_MAP, P_AREA, P_NEXT, P_PULL, P_TABS, P_CARD, P_TRACK, P_FILTER, P_QUEST, P_SOUL, P_FOUND, P_TAB, P_N = P_TAB + NTABS };
static Box part[P_N]; static uint8_t partOn[P_N];
static void mark(int k, int x, int y, int w, int h) { part[k] = (Box){ x, y, w, h }; partOn[k] = 1; }

/* the panel, the tour and the end card, used before they're reached below */
static int drawer; static double panelT, slideFrom, slideAt = -1;
static int endPad; static double endAt = -999;
static int tourStep = -1, tourAsked, tourCalm, tourShown;
static int listDrag, mapDrag, downOn, strokeOn;
static void setDrawer(int on, int now) {
    drawer = on;
    if (now) { panelT = on ? 1 : 0; slideAt = -1; return; }
    listDrag = mapDrag = 0; slideFrom = panelT; slideAt = app_ms();
}
static void setFull(int on) { strokeOn = downOn = 0; if (endPad == on) return; endPad = on; endAt = app_ms(); }      /* its own screen: the field needs nobody's leave */

/* ------------------------------------------------------------------ drawing */
static void tabBox(int x, int y, int w, int h, int on) {
    uint32_t e = on ? C.cyan : C.cyan4;
    rect(x + 1, y + 1, w - 2, h - 1, on ? C.blue : C.navy);
    rect(x + 1, y + 1, w - 2, 1, e); rect(x + 1, y + 1, 1, h - 1, e); rect(x + w - 2, y + 1, 1, h - 1, e);
}
/* A window in the game's menus' style: deep blue, a silver-blue edge with cut corners */
static void panel(int x, int y, int w, int h) {
    rect(x + 1, y + 1, w - 2, h - 2, C.navy);
    rect(x + 2, y, w - 4, 1, C.cyan4); rect(x + 2, y + h - 1, w - 4, 1, C.cyan4); rect(x, y + 2, 1, h - 4, C.cyan4); rect(x + w - 1, y + 2, 1, h - 4, C.cyan4);
    rect(x + 1, y + 1, 1, 1, C.cyan); rect(x + w - 2, y + 1, 1, 1, C.cyan); rect(x + 1, y + h - 2, 1, 1, C.cyan); rect(x + w - 2, y + h - 2, 1, 1, C.cyan); rect(x + 2, y, 8, 1, C.cyan); rect(x + w - 10, y + h - 1, 8, 1, C.cyan);
}
static void headBar(int x, int y, int w, const char *left, const char *right) {
    rect(x, y, w, 11, C.blue3); rect(x, y + 10, w, 1, C.cyan4);
    textR(right, x + w - 4, y + 2, C.white);
    text(ag_fit(left, w - 12 - ag_width(right)), x + 4, y + 2, C.yellow);
}
static void small(const char *label, int x, int y, int w, int on, int kind, int a, int b, int c) {
    rect(x, y, w, 11, on ? C.gold : C.cyan4); rect(x + 1, y + 1, w - 2, 9, on ? C.plum : C.navy);
    textC(label, x + w / 2.0, y + 2, on ? C.yellow : C.white);
    addButton(x, y - 1, w, 13, label, kind, a, b, c);
}
static uint32_t mix(uint32_t under, uint32_t over, double a) {
    uint32_t o = 0; for (int s = 0; s < 24; s += 8) o |= (uint32_t)rnd((over >> s & 255) * a + (under >> s & 255) * (1 - a)) << s;
    return o;
}
/* dim: at 40% over the end card's navy, one layer after another as the canvas's globalAlpha has it */
static void bigButton(const char *label, int x, int y, int w, int h, int hot, int dim, int kind) {
    uint32_t in = hot ? C.plum : C.blue3, edge = hot ? C.pink : C.cyan, ink = C.white;
    if (dim) { in = mix(C.navy, in, 0.4); edge = mix(in, edge, 0.4); ink = mix(in, ink, 0.4); }
    rect(x, y, w, h, in); rect(x, y, w, 1, edge); rect(x, y + h - 1, w, 1, edge);
    textC(label, x + w / 2.0, y + (h - 7) / 2, ink);
    addButton(x, y, w, h, label, dim ? B_NOTHING : kind, 0, 0, 0);
}
/* Rows that scroll by a drag: n rows of rh pixels in a box; row(i, y) draws one. The list keeps its place in at[]. There's one on a page at most */
static int at[NTABS];
static struct { int on, key, x, y, w, h, n, rh, top; } lst;
static int listTap(int x, int y);
static void list(int key, int x, int y, int w, int h, int n, int rh, void (*row)(int i, int y)) {
    int all = n * rh, top = at[key] = imax(0, imin(at[key], imax(0, all - h)));
    cv_clip(x, y, w, h);
    for (int i = top / rh; i < n && i * rh < top + h; i++) row(i, y + i * rh - top);
    cv_noclip();
    if (all > h) { rect(x + w - 2, y, 2, h, C.blue3); rect(x + w - 2, y + rnd((double)top / all * h), 2, imax(6, rnd((double)h * h / all)), C.cyan4); }
    lst.on = 1; lst.key = key; lst.x = x; lst.y = y; lst.w = w; lst.h = h; lst.n = n; lst.rh = rh; lst.top = top;
}

/* ------------------------------------------------------------------ MAP: the whole castle, as the game's own map screen draws it */
static struct { int on; Box b; int pan; } mapBox; static int panX, panY;
static uint8_t cell[AG_MW * AG_MH]; static int cellVer;                  /* 0 not on the map, 1 only revealed, 2 been there; worked out again when what says so changes */
static struct { uint8_t vis[0x280 + 4]; int reveal, m30, m31, m32, realm, done10; } cellKey;
/* Cells a map from Hammer's shop fills in: 1 the first two areas, 2 the Dance Hall, 3 the Floating Garden; five it leaves out */
static int bought(int k) { int a = world->area[k]; return a >= 0 && (a < 2 ? cellKey.m30 : a == 3 ? cellKey.m31 : a == 5 ? cellKey.m32 : 0) && !world->hidden[k]; }
static void cellsNow(void) {
    int m30 = have(30), m31 = have(31), m32 = have(32);
    if (cellVer && !memcmp(cellKey.vis, ram->b + F_VIS, sizeof cellKey.vis) && cellKey.reveal == pf.reveal && cellKey.m30 == m30 && cellKey.m31 == m31 && cellKey.m32 == m32 && cellKey.realm == realmVer) return;
    memcpy(cellKey.vis, ram->b + F_VIS, sizeof cellKey.vis); cellKey.reveal = pf.reveal; cellKey.m30 = m30; cellKey.m31 = m31; cellKey.m32 = m32; cellKey.realm = realmVer; cellVer++;
    int n = 0;
    for (int y = 0, k = 0; y < AG_MH; y++) for (int x = 0; x < AG_MW; x++, k++) {
        int rev = y < 40 && visBit(x, y, 1), was = y >= AG_REALM ? realmBit(k) : visBit(x, y, 0); n += rev;
        cell[k] = !world->kind[k] ? 0 : was ? 2 : pf.reveal || (y < AG_REALM && rev) || bought(k);
    }
    cellKey.done10 = world->total ? (int)((int64_t)n * 1000 / world->total) : 0;      /* the game's own RATE: every revealed bit there is, of 848 (an edited save can say more than 100) */
}
static int shown(int x, int y) { return x >= 0 && y >= 0 && x < AG_MW && y < AG_MH && cell[y * AG_MW + x]; }
/* Items to find, for an area or the castle (-1). Money isn't counted; what only Hard has counts on Hard */
static int itemsDone(int a, int *all) {
    int n = 0, t = 0;
    for (int i = 0; i < world->nItems; i++) { const AgItem *u = &world->items[i]; if (!u->id || (u->hard && !ram->hard) || (a >= 0 && u->a != a)) continue; t++; n += got(u->f); }
    *all = t; return n;
}
/* The cells there are, of the castle or of the Realm */
static Box ext(void) {
    static Box E[2]; int z = inRealm(); if (E[z].w) return E[z];
    int x0 = 64, y0 = 64, x1 = 0, y1 = 0;
    for (int y = z ? AG_REALM : 0; y < (z ? AG_MH : AG_REALM); y++) for (int x = 0; x < AG_MW; x++) if (world->kind[y * AG_MW + x]) { x0 = imin(x0, x); x1 = imax(x1, x); y0 = imin(y0, y); y1 = imax(y1, y); }
    return E[z] = (Box){ x0, y0, x1 - x0 + 1, y1 - y0 + 1 };
}
static int openedAt(int x, int y, int left) {
    for (int i = 0; i < world->nSecrets; i++) if (world->secrets[i].x == x && world->secrets[i].y == y && world->secrets[i].left == left && ram->b[F_OPENED + (i >> 3)] >> (i & 7) & 1) return 1;
    return 0;
}
static struct { int n, t, d0; } ln;
/* from the corner, over its whole side; a door is a gap in it; a wall that opens is a wall until it has */
static void mapLine(int e, int x, int y, int bx, int by, int vert) {
    if (e == 1) e = openedAt(x, y, vert) ? 2 : 3;
    int n = ln.n, t = ln.t, a = e == 2 ? t + ln.d0 : n + t;
    if (vert) { rect(bx, by, t, a, MA_WALL); if (e == 2) rect(bx, by + n + t - a, t, a, MA_WALL); }
    else { rect(bx, by, a, t, MA_WALL); if (e == 2) rect(bx + n + t - a, by, a, t, MA_WALL); }
}
/* The cloth with the still map on it, n pixels a cell from ox, oy: kept, and made again only when what's on it changes or moves. A cell's lines are its left and top; the next cell's close it */
static const uint16_t *mapStill(const Box *box, const Box *E, int n, int t, int ox, int oy) {
    static uint16_t *back; static struct { int ver, n, ox, oy, z, h, dress; const Img *cloth; const uint8_t *sky; } k;
    const Img *cl = ma_cloth(pf.frame); int z = inRealm();
    if (back && k.ver == cellVer && k.n == n && k.ox == ox && k.oy == oy && k.z == z && k.h == box->h && k.dress == pf.frame && k.cloth == cl) return back;
    if (!back && !(back = malloc(W * H * 2))) return cl->px;
    k.ver = cellVer; k.n = n; k.ox = ox; k.oy = oy; k.z = z; k.h = box->h; k.dress = pf.frame; k.cloth = cl;
    memcpy(back, cl->px, W * H * 2);
    cv_target(back, W, H); cv_clip(box->x, box->y, box->w, box->h);
    ln.n = n; ln.t = t; ln.d0 = imax(1, rnd((n - t) * 0.3));
    /* only the cells in sight */
    int xa = E->x, xb = E->x + E->w, ya = E->y, yb = E->y + E->h;
    while (xa < xb && ox + (xa - E->x + 1) * n + t <= box->x) xa++;
    while (xb > xa && ox + (xb - E->x) * n >= box->x + box->w) xb--;
    while (ya < yb && oy + (ya - E->y + 1) * n + t <= box->y) ya++;
    while (yb > ya && oy + (yb - E->y) * n >= box->y + box->h) yb--;
    for (int y = ya; y <= yb && y < E->y + E->h; y++) for (int x = xa; x <= xb && x < E->x + E->w; x++) if (shown(x, y)) {
        int kind = world->kind[y * AG_MW + x]; const MaCells *P = cell[y * AG_MW + x] == 2 ? &MA_MAP : &MA_DARK;
        rect(ox + (x - E->x) * n + t, oy + (y - E->y) * n + t, n, n, kind == 2 ? P->save : kind == 3 ? P->warp : P->room);
    }
    for (int y = ya; y <= yb; y++) for (int x = xa; x <= xb; x++) {
        int me = shown(x, y), in = x < AG_MW && y < AG_MH, i = y * AG_MW + x, px = ox + (x - E->x) * n, py = oy + (y - E->y) * n, L = in ? world->left[i] : 3, T = in ? world->top[i] : 3;
        if (L && (me || shown(x - 1, y))) mapLine(L, x, y, px, py, 1);
        if (T && (me || shown(x, y - 1))) mapLine(T, x, y, px, py, 0);
    }
    target();
    return back;
}
static uint32_t markOf(int id) { return !id ? 0x6bde84 : id <= 32 ? 0xff9cad : 0x63c6ff; }              /* money, used, weapons and what's worn */

/* ------------------------------------------------------------------ QUEST: the bosses and the souls that open the way, in the order the game leads to them */
/* b: a boss, by its row; i: a soul that stands in a room, by its flag; s: one to hold for the true ending, by its enemy. A soul behind a boss comes after it: its doors stay shut till it's beaten (tests/next_order.py) */
static const struct { char k; uint8_t v; const char *who; } ORDER[] = {
    { 'b', 0x21, 0 }, { 'i', 2, 0 }, { 'b', 0x36, 0 }, { 'b', 0x3C, 0 }, { 'i', 3, 0 }, { 'b', 0x45, 0 }, { 'i', 4, 0 }, { 'b', 0x6A, 0 }, { 'i', 6, 0 }, { 'i', 1, 0 }, { 'b', 0x6B, 0 }, { 'i', 7, 0 }, { 'b', 0x6C, 0 },
    { 'i', 9, 0 }, { 'b', 0x6D, 0 }, { 'i', 8, 0 }, { 'i', 5, 0 }, { 's', 0, "Flame Demon" }, { 's', 0, "Succubus" }, { 'b', 0x6F, 0 }, { 'i', 10, 0 }, { 'b', 0x6E, 0 }, { 'b', 0x70, 0 } };
#define NSTEPS LEN(ORDER)
typedef struct { const char *name; short a, x, y, v; char k; } Step;      /* a, x: -1 none; v: its flag, or the soul to hold */
static Step stepsC[LEN(ORDER)];
static void stepsMake(void) {
    for (int k = 0; k < NSTEPS; k++) {
        Step s = { "", -1, -1, -1, -1, ORDER[k].k };
        if (s.k == 'b') { for (int i = 0; i < world->nBosses; i++) if (world->bosses[i].id == ORDER[k].v) { const AgBoss *b = &world->bosses[i]; s = (Step){ world->enemies[b->id].name, b->a, b->x, b->y, b->f, 'b' }; break; } }
        else if (s.k == 'i') { for (int i = 0; i < world->nItems; i++) if (world->items[i].f == ORDER[k].v) { const AgItem *u = &world->items[i]; s = (Step){ ag_item(u->id), u->a, u->x, u->y, u->f, 'i' }; break; } }
        else for (int i = 0; i < AG_FOES; i++) if (!strcmp(world->enemies[i].name, ORDER[k].who) && world->enemies[i].nDrops) { const AgEnemy *e = &world->enemies[i]; s = (Step){ ag_item(e->drops[0].id), e->nRooms ? world->rooms[e->rooms[0]].a : -1, -1, -1, e->drops[0].id, 's' }; break; }
        stepsC[k] = s;
    }
}
static int stepDone(int k) { const Step *s = &stepsC[k]; return s->v < 0 ? 0 : s->k == 'b' ? beaten(s->v) : s->k == 'i' ? got(s->v) : have(s->v); }
static int nextStep(void) { for (int i = 0; i < NSTEPS; i++) if (!stepDone(i)) return i; return -1; }
static int nextShown = -1;

static int soulsOwned(int k[4]); static int soulAll;
/* A line over the cloth: a dark edge round the letters */
static int over(const char *s, int x, int y, uint32_t col) {
    static const int8_t D[5][2] = { { -1, 0 }, { 1, 0 }, { 0, -1 }, { 0, 1 }, { 1, 1 } };
    for (int i = 0; i < 5; i++) ag_text(s, x + D[i][0], y + D[i][1], 0x040810, 1);
    return ag_text(s, x, y, col, 1);
}
/* What's still to get, on the cells the map shows: items by colour, souls as gold diamonds, bosses as red skulls */
static void drawMarks(int X0, int Y0, int n, int u, int q, int blink, int z) {      /* X0, Y0: where cell 0, 0 would be */
    int i2 = u - 2 * q;
    for (int i = 0; i < world->nItems; i++) {
        const AgItem *v = &world->items[i]; if (v->all || (v->hard && !ram->hard) || (v->y >= AG_REALM) != z || !shown(v->x, v->y) || got(v->f)) continue;
        int x = X0 + v->x * n, y = Y0 + v->y * n;
        if (v->id > AG_SOUL) { rect(x, y, u, u, C.ink); rect(x + q, y, i2, u, C.yellow); rect(x, y + q, u, i2, C.yellow); rect(x + q, y + q, i2, i2, blink ? C.white : C.yellow); }
        else if (u <= 3) { rect(x, y, u, u, C.ink); rect(x, y, 2, 2, markOf(v->id)); }
        else { rect(x + q - 1, y + q - 1, i2 + 2, i2 + 2, C.ink); rect(x + q, y + q, i2, i2, markOf(v->id)); }
    }
    for (int i = 0; i < world->nBosses; i++) {                           /* a skull */
        const AgBoss *b = &world->bosses[i]; if ((b->y >= AG_REALM) != z || !shown(b->x, b->y)) continue;
        int x = X0 + b->x * n, y = Y0 + b->y * n, o = q > 1; uint32_t c = beaten(b->f) ? C.grey : C.red;
        rect(x, y, u, u, C.ink); rect(x, y, u, u - q, c); rect(x + q, y + u - q, i2, q, c); rect(x + q - o, y + q, q, q, C.ink); rect(x + u - 2 * q + o, y + q, q, q, C.ink);
    }
}
static int pullW(void);
/* Where the map's next target lies off the map's edge or under a corner of the frame: a spot in the clear as near as can be, and the way from there to it. 0: it can be seen */
typedef struct { int x, y; double a; } Far;
static int inCorner(double x, double y, int m) { enum { K = MA_CORNER }; return (x < K + m || x > W - K - m) && (y < K + m || y > H - K - m); }
static int outOfSight(double mx, double my, const Box *box, Far *f) {
    enum { K = MA_CORNER };
    if (mx > box->x + 1 && mx < box->x + box->w - 1 && my > box->y + 1 && my < box->y + box->h - 1 && !inCorner(mx, my, -6)) return 0;
    double ax = fmax(box->x + 8, fmin(box->x + box->w - 9, mx)), ay = fmax(box->y + 8, fmin(box->y + box->h - 9, my)); int tw = pullW(), th = rnd(54 * tabH / 14.0);
    if (inCorner(ax, ay, 6)) {
        double bx = ax < W / 2.0 ? K + 6 : W - K - 6, by = ay < H / 2.0 ? K + 6 : H - K - 6;
        if (hypot(bx - mx, ay - my) <= hypot(ax - mx, by - my)) ax = bx; else ay = by;
    }
    if (ax > W - tw - 9 && fabs(ay - H / 2.0) < th / 2.0 + 8) ax = W - tw - 9;      /* beside the pull tab */
    *f = (Far){ rnd(ax), rnd(ay), atan2(my - ay, mx - ax) }; return 1;
}
static void arrow(const Far *p) {
    const double c = cos(p->a), s = sin(p->a), Q[2][2] = { { 8.2, -5.6 }, { 5.6, -4 } };
    for (int i = 0; i < 2; i++) for (int y = -9; y <= 9; y++) for (int x = -9; x <= 9; x++) { double f = x * c + y * s, v = fabs(y * c - x * s); if (f <= Q[i][0] && f >= Q[i][1] && v <= (Q[i][0] - f) * 0.58) rect(p->x + x, p->y + y, 1, 1, i ? C.yellow : C.ink); }
}
/* The whole screen, as the DS Castlevanias' map screens are: cloth, frame, map; what it says stands inside the frame between the corners */
static void drawMap(void) {
    cellsNow();
    enum { I = MA_INSET, K = MA_CORNER };
    int hx = 0, hy = 0, here = cellNow(&hx, &hy), z = inRealm(), fh = tabH; Box E = ext(); const char *pc = F("%d.%d%%", cellKey.done10 / 10, cellKey.done10 % 10);
    if (here && (hy >= AG_REALM) != z) here = 0;
    int top = I + 11, foot = I + fh + 1; Box box = { I, top, W - 2 * I, H - top - foot };
    int n = imax(3, imin(imin((box.w - 1) / E.w, (box.h - 1) / E.h), 24)); if (pf.zoom == 2) n *= 2;
    int t = n >= 10 ? 2 : 1, mw = E.w * n + t, mh = E.h * n + t, ox = box.x + ((box.w - mw) >> 1), oy = box.y + ((box.h - mh) >> 1), pan = mw > box.w || mh > box.h;
    if (pan) {                                                           /* follows Soma, as far as the map goes; a drag looks round */
        if (mw > box.w) ox = imax(box.x + box.w - mw, imin(box.x, (here ? rnd(box.w / 2.0 - (hx - E.x + 0.5) * n) : ox) + panX));
        if (mh > box.h) oy = imax(box.y + box.h - mh, imin(box.y, (here ? rnd(box.y + box.h / 2.0 - (hy - E.y + 0.5) * n) : oy) + panY));
    }
    blitRaw(mapStill(&box, &E, n, t, ox, oy), W, W, H, 0, 0);
    cv_clip(box.x, box.y, box.w, box.h);
    int X0 = ox - E.x * n + t, Y0 = oy - E.y * n + t, blink = tickN >> 2 & 1, u = n - t, q = imax(1, rnd(u / 4.0));
    if (tg[1] && pf.marks && tg[0] >= 0 && tg[0] < AG_FOES) {            /* the rooms the tracked enemy lives in */
        const AgEnemy *e = &world->enemies[tg[0]]; uint32_t c = tickN >> 3 & 1 ? 0x48c878 : 0x2c8c60;
        for (int r = 0; r < e->nRooms; r++) { const AgRoom *rm = &world->rooms[e->rooms[r]]; for (int i = 0; i < rm->nCells; i++) { int x = rm->cells[i * 2], y = rm->cells[i * 2 + 1]; if ((y >= AG_REALM) == z && shown(x, y)) rect(X0 + x * n, Y0 + y * n, u, u, c); } }
    }
    if (pf.marks) drawMarks(X0, Y0, n, u, q, blink, z);
    /* what's next, once it's tapped open */
    int nx = pf.guide ? nextStep() : -1, open = nx >= 0 && nextShown == nx; const Step *s = nx >= 0 ? &stepsC[nx] : NULL;
    Far away = { 0, 0, 0 }; int onIt = open && s->x >= 0 && (s->y >= AG_REALM) == z, far = onIt && outOfSight(X0 + s->x * n + u / 2.0, Y0 + s->y * n + u / 2.0, &box, &away);
    if (onIt && !far && blink) frame(X0 + s->x * n - 3, Y0 + s->y * n - 3, u + 5, u + 5, C.yellow);
    if (here) {                                                          /* the DS's white burst */
        int x = X0 + hx * n, y = Y0 + hy * n;
        if (blink) { rect(x - 2, y, u + 4, u, C.white); rect(x, y - 2, u, u + 4, C.white); rect(x - 1, y - 1, u + 2, u + 2, C.white); }
        else { rect(x - 1, y - 1, u + 2, u + 2, C.ink); rect(x, y, u, u, C.white); }
    }
    cv_noclip();
    mapBox.on = 1; mapBox.b = box; mapBox.pan = pan; mark(P_MAP, box.x, box.y, box.w, box.h);
    ma_frame_draw(pf.frame);
    if (far && blink) arrow(&away);
    int tx = K + 6, by = H - I - 1 - fh, bx = W - K - 5, fy = by + ((fh - 7) >> 1), room = bx - 5 - tx;
    over(ag_fit(ag_area(ram->area), W - 2 * K - 46), tx, I + 2, C.yellow); over(pc, W - K - 6 - ag_width(pc), I + 2, C.white);
    mark(P_AREA, tx - 2, I, W - 2 * K - 8, 11);
    if (nx >= 0) {
        int ax = over("Next:", tx, fy, C.cyan) + 4;
        over(ag_fit(!open ? "tap to show" : s->a >= 0 ? F("%s - %s", s->name, ag_area(s->a)) : s->name, bx - 5 - ax), ax, fy, open ? C.yellow : C.white);
        addButton(tx - 4, by - 2, room + 4, fh + 4, "NEXT", B_NEXT, nx, 0, 0);
        mark(P_NEXT, tx - 2, by, room + 2, fh);
    } else { int k[4], all, sn = soulsOwned(k), in = itemsDone(-1, &all); over(ag_fit(F("Souls %d/%d  Items %d/%d", sn, soulAll, in, all), room), tx, fy, C.white); }
}

/* ------------------------------------------------------------------ QUEST */
static struct { int nx, x, w; } qs;
static void questRow(int k, int y) {
    const Step *r = &stepsC[k]; int d = stepDone(k), isNext = qs.nx == k, open = d || (isNext && nextShown == k), x = qs.x, w = qs.w;
    rect(x + 1, y, w - 5, 9, isNext ? C.blue3 : k & 1 ? 0x0a0f38 : 0x0d1444);
    text(d ? "\x01" : r->k == 'b' ? "*" : "-", x + 4, y + 1, d ? C.green : r->k == 'b' ? C.red : C.cyan4);
    const char *nm = open ? r->name : isNext ? "Next: tap to show" : "- - -";
    text(nm, x + 15, y + 1, d ? C.white : isNext ? C.yellow : C.grey);
    if (open) textR(ag_fit(r->k == 's' && !d ? "For the true ending" : r->a >= 0 ? ag_area(r->a) : "", w - 30 - ag_width(nm)), x + w - 8, y + 1, C.pale2);
}
static void drawQuest(const Box *p) {
    int done = 0, all, u = itemsDone(-1, &all), areas[12][3], na = 0; for (int i = 0; i < NSTEPS; i++) done += stepDone(i);
    qs.nx = nextStep(); qs.x = p->x; qs.w = p->w;
    headBar(p->x, p->y, p->w, "Bosses and key souls", F("%d/%d", done, NSTEPS));
    for (int a = 0; a < 12; a++) { int t, n = itemsDone(a, &t); if (t) { areas[na][0] = a; areas[na][1] = n; areas[na++][2] = t; } }
    int per = (na + 1) / 2, upH = 14 + per * 10, ly = p->y + 13, lh = imax(40, p->h - 13 - upH - 3), uy = p->y + p->h - upH;
    mark(P_QUEST, p->x, ly, p->w, lh);
    list(QUEST, p->x, ly, p->w, lh, NSTEPS, 10, questRow);
    panel(p->x, uy, p->w, upH);
    text("Items found", p->x + 5, uy + 3, C.yellow);
    textR(F("%d/%d", u, all), p->x + p->w - 5, uy + 3, C.white);
    int aw = (p->w - 8) / 2;
    for (int i = 0; i < na; i++) {
        int c = i >= per, x = p->x + 5 + c * aw, y = uy + 13 + (i - c * per) * 10; const char *n = F("%d/%d", areas[i][1], areas[i][2]), *nm = ag_area(areas[i][0]), *cut = strstr(nm, "Underground");
        if (cut) nm = F("%.*sU.%s", (int)(cut - nm), nm, cut + 11);
        text(ag_fit(nm, aw - 10 - ag_width(n)), x, y, areas[i][0] == ram->area ? C.yellow : C.pale2);
        textR(n, x + aw - 6, y, areas[i][1] == areas[i][2] ? C.green : C.white);
    }
}

/* ------------------------------------------------------------------ DROPS: the area's enemies, one large, the rest in rows (the DS Duals' layout) */
#define NOWHERE -1000
static int placeKey = NOWHERE, killedAt = NOWHERE, pickedEnemy = -1, lastSeq = -1;
/* The chance of each thing an enemy leaves, in percent, worked out as the game does as it dies (080683BC): first the soul, then, if it didn't come, the rarer
 * item a quarter of the time or else the first. Luck counts by sixteens. Owned souls come half as often; the Soul Eater Ring and the Rare Ring help */
static void chances(const AgEnemy *e, double out[3]) {
    int L = ram->lck >> 4, ring = ram->wear[5], n = ring == 0x27 ? 8 : 4; double ps = 0, w = (ring == 0x27 ? 0x60 : 0x40) / 256.0;
    for (int i = 0; i < e->nDrops; i++) { const AgDrop *d = &e->drops[i]; if (!d->how && d->rar) ps = fmind(1, (double)((have(d->id) ? 3 : ram->hard ? 7 : 6) + (ring == 0x28 ? 8 : 0)) / imax(16, d->rar * 8 + 32 - L)); }
    for (int i = 0; i < e->nDrops; i++) { const AgDrop *d = &e->drops[i]; out[d->how] = 100 * (!d->how ? ps : (1 - ps) * (d->how == 2 ? w : 1 - w) * fmind(1, (double)n / imax(16, d->rar * 4 + 16 - L))); }
}
static const char *pct(double v) { return F("%s%%", fixed(v, v >= 10 ? 1 : 2)); }
static uint32_t dropCol(int id) { return ag_isSoul(id) ? AG_SOULC[ag_soulKind(id) & 3] : C.white; }
static int noSoul(const AgEnemy *e) { for (int i = 0; i < e->nDrops; i++) if (!e->drops[i].how && e->drops[i].rar && !have(e->drops[i].id)) return 1; return 0; }
static int hereKey(void) { return ram && world ? ram->area : -1; }        /* the area you're in; -1: none known */
/* The enemies of the area that leave something, and the one just beaten here whatever it leaves. A boss only once you've met it: beaten, or in this room */
static int dropList(int any, short *out) {
    int key = hereKey(), lastId = killedAt == key ? last[0] : -1, n = 0; const AgRoom *rm = roomNow();
    for (int id = 0; id < AG_FOES; id++) {
        const AgEnemy *e = &world->enemies[id];
        if (id != lastId) {
            int near = 0, lives = 0; if (!e->nDrops) continue;
            if (rm) for (int i = 0; i < rm->nEnemies; i++) near |= rm->enemies[i] == id;
            for (int i = 0; i < e->nRooms && !lives; i++) lives = world->rooms[e->rooms[i]].a == key;
            if (!near && !lives) continue;
            if (e->boss && !near && !kills[id]) { int down = 0; for (int i = 0; i < world->nBosses; i++) down |= world->bosses[i].id == id && beaten(world->bosses[i].f); if (!down) continue; }
        }
        if (any || !pf.missing || noSoul(e)) out[n++] = (short)id;
    }
    return n;
}
static int has(const short *a, int n, int v) { for (int i = 0; i < n; i++) if (a[i] == v) return 1; return 0; }
/* A row's picture: the enemy's head and shoulders, or all of a small one. Made once and kept: a list shows more enemies than aosgfx.c keeps pictures */
#define MINI 22
static const uint16_t *miniOf(int id) {
    static uint16_t *kept[AG_FOES]; if (kept[id]) return kept[id];
    uint16_t *o = calloc(MINI * MINI, 2); const Img *im = ag_enemy(id); if (!o || !im) return kept[id] = o;
    double k = fmind(1, (double)MINI / imin(im->w, im->h));
    int w = imin(im->w, rnd(MINI / k)), h = imin(im->h, rnd(MINI / k)), dw = imin(MINI, rnd(w * k)), dh = imin(MINI, rnd(h * k)), sx = (im->w - w) >> 1, x0 = (MINI - dw) >> 1, y0 = (MINI - dh) >> 1;
    for (int y = 0; y < dh; y++) for (int x = 0; x < dw; x++) {
        /* a smaller picture is smoothed, between the four pixels round each place, over black */
        double fx = k < 1 ? (x + 0.5) * w / dw - 0.5 : x, fy = k < 1 ? (y + 0.5) * h / dh - 0.5 : y, c[3] = { 0, 0, 0 }; int ix = (int)floor(fx), iy = (int)floor(fy);
        for (int q = 0; q < 4; q++) {
            int X = ix + (q & 1), Y = iy + (q >> 1); double a = (q & 1 ? fx - ix : 1 - (fx - ix)) * (q >> 1 ? fy - iy : 1 - (fy - iy));
            X = sx + imax(0, imin(w - 1, X)); Y = imax(0, imin(h - 1, Y)); int i = Y * im->w + X; if (im->a && !im->a[i]) continue;
            int p = im->px[i], r = p >> 11, g = p >> 5 & 63, b = p & 31; c[0] += a * (r << 3 | r >> 2); c[1] += a * (g << 2 | g >> 4); c[2] += a * (b << 3 | b >> 2);
        }
        o[(y + y0) * MINI + x + x0] = rgb565((uint32_t)(rnd(c[0]) << 16 | rnd(c[1]) << 8 | rnd(c[2])));
    }
    return kept[id] = o;
}
static const char *areasOf(const AgEnemy *e) {
    char o[320] = ""; int have_ = 0; size_t n = 0;
    for (int i = 0; i < e->nRooms; i++) have_ |= 1 << world->rooms[e->rooms[i]].a;
    for (int a = 0; a < 12; a++) if (have_ >> a & 1 && n < sizeof o - 40) n += (size_t)snprintf(o + n, sizeof o - n, "%s%s", n ? ", " : "", ag_area(a));
    return F("%s", o);
}
static int tracking(int e, int id) { return tg[1] == id && tg[0] == e; }
/* An enemy's picture in the middle of a box: doubled when it fits, halved when it's a giant. The last one is kept as it's drawn */
enum { PW = 66, PH = 106 };
static void portrait(int id, int x, int y) {
    static uint16_t pic[PW * PH]; static int is = -1, any;
    if (is != id) {
        const Img *im = ag_enemy(id); is = id; any = im != NULL; memset(pic, 0, sizeof pic);
        if (im) {
            double s = fmind((PW - 4.0) / im->w, (PH - 4.0) / im->h); s = s >= 2 ? 2 : s >= 1 ? 1 : 0.5;
            int sw = imin(im->w, (int)floor(PW / s)), sh = imin(im->h, (int)floor(PH / s)), dw = (int)floor(sw * s), dh = (int)floor(sh * s), dx = (int)floor((PW - sw * s) / 2), dy = (int)floor((PH - sh * s) / 2), sx = (im->w - sw) >> 1, sy = (im->h - sh) >> 1;
            /* each pixel takes the one under its middle; between two, as when it's halved, the first */
            for (int j = 0; j < dh; j++) for (int i = 0; i < dw; i++) { int q = (sy + ((2 * j + 1) * sh - 1) / (2 * dh)) * im->w + sx + ((2 * i + 1) * sw - 1) / (2 * dw); if (!im->a || im->a[q]) pic[(j + dy) * PW + i + dx] = im->px[q]; }
        }
    }
    blitRaw(pic, PW, PW, PH, x, y);
    if (!any) textC("No picture", x + PW / 2.0, y + (PH >> 1) - 3, C.grey);
}
static short restIds[AG_FOES]; static struct { int x, w, mx, end; } dr;
static const char *kill_s(int n) { return n == 1 ? " kill" : " kills"; }
static void dropLine(int e, int it, const char *pc, int y) { textR(pc, dr.end, y, C.pale2); text(ag_fit(ag_item(it), dr.end - dr.mx - ag_width(pc) - 5), dr.mx, y, tracking(e, it) ? C.green : have(it) ? C.grey : C.cyan); }
static void dropRow(int i, int y) {
    const AgEnemy *q = &world->enemies[restIds[i]]; const AgDrop *soul = NULL, *items[3]; int n = 0; double c[3];
    rect(dr.x, y, dr.w - 3, 22, i & 1 ? 0x0a0f38 : 0x0d1444); const uint16_t *m = miniOf(q->id); if (m) blitRaw(m, MINI, MINI, MINI, dr.x, y);
    for (int k = 0; k < q->nDrops; k++) if (q->drops[k].how) items[n++] = &q->drops[k]; else if (!soul) soul = &q->drops[k];
    chances(q, c); int own = soul && have(soul->id), x = dr.x + 27;
    text(ag_fit(q->name, dr.mx - dr.x - 32), x, y + (soul ? 2 : 7), q->boss ? C.yellow : C.white);
    if (soul) { int sx = ag_text(F("Soul %s", soul->rar ? pct(c[0]) : "always"), x, y + 12, tracking(q->id, soul->id) ? C.green : own ? C.grey : dropCol(soul->id), 1); if (own) text("\x01", sx + 3, y + 12, C.green); }
    for (int j = 0; j < n; j++) dropLine(q->id, items[j]->id, pct(c[items[j]->how]), y + (n > 1 ? j ? 12 : 2 : 7));
}
static void filterBar(const Box *p, int y, int n) {
    const char *lab = pf.missing ? "No soul yet" : "Filter"; int w = ag_width(lab) + 12, x = p->x + p->w - 3 - w;
    small(lab, x, y, w, pf.missing, B_FILTER, !pf.missing, 0, 0);
    text(F("%d%s in this area", n, n == 1 ? " enemy" : " enemies"), p->x + 3, y + 2, C.pale2); mark(P_FILTER, x, y, w, 11);
}
static void drawDrops(const Box *p) {
    int key = hereKey(); if (key != placeKey) { if (placeKey != NOWHERE) { pickedEnemy = -1; at[DROPS] = 0; } placeKey = key; }      /* a new area: from the top */
    short ids[AG_FOES]; int n = dropList(0, ids), y = p->y + 12, id = -1, first[3] = { pickedEnemy, tg[1] ? tg[0] : -1, last[0] }, late = tg[4] >= 0;
    for (int i = 0; i < 3 && id < 0; i++) if (has(ids, n, first[i])) id = first[i];
    if (id < 0 && n) id = ids[0];
    headBar(p->x, p->y, p->w, ag_area(ram->area), F("Luck %d", ram->lck));
    if (tg[1] && tg[0] >= 0 && tg[0] < AG_FOES && !has(ids, n, tg[0])) {      /* the drop you're after comes from an enemy that isn't listed: what it is, and STOP */
        int k = late ? tg[4] : tg[2];
        rect(p->x, y, p->w, 13, C.plum); text(ag_fit(F("%s%s, %s, %d%s", late ? "Got one: " : "Tracking: ", ag_item(tg[1]), world->enemies[tg[0]].name, k, kill_s(k)), p->w - 48), p->x + 4, y + 3, late ? C.yellow : C.green);
        small("Stop", p->x + p->w - 38, y + 1, 36, 0, B_STOP, 0, 0, 0); y += 14;
    }
    if (id < 0) {
        short all[AG_FOES];
        filterBar(p, y + 3, n); textC(pf.missing && dropList(1, all) ? "You have every soul here" : "No enemies in this area", p->x + p->w / 2.0, y + 34, C.grey); return;
    }
    const AgEnemy *e = &world->enemies[id]; enum { CH = 114 }; int x = p->x + PW + 9, w = p->w - PW - 13; double ce[3]; chances(e, ce);
    panel(p->x, y, p->w, CH); mark(P_CARD, p->x, y, p->w, CH);
    portrait(id, p->x + 4, y + 4);
    text(ag_fit(e->name, w - 2), x, y + 4, e->boss ? C.yellow : C.white);
    if (last[0] == id && killedAt == key && w > ag_width(e->name) + 46) textR("Last kill", x + w - 1, y + 4, C.yellow);
    text(F("HP %d", e->hp), x, y + 14, C.pink); text(F("EXP %d", e->xp), x + (w >> 1), y + 14, C.cyan);
    text(F("Killed %u", (unsigned)kills[id]), x, y + 23, C.white);
    for (int i = 0; i < e->nDrops; i++) {
        const AgDrop *d = &e->drops[i]; int yy = y + 32 + i * 20, on = tracking(id, d->id), h = held(d->id), sure = !d->how && !d->rar;      /* four bosses give theirs as they fall */
        rect(x, yy, w, 19, on ? C.plum : C.blue3); rect(x, yy, w, 1, on ? C.gold : C.cyan4);
        text(ag_fit(ag_item(d->id), w - 46), x + 3, yy + 2, dropCol(d->id));
        text(sure ? "Always" : pct(ce[d->how]), x + 3, yy + 11, C.green);
        text(!d->how && !h ? "Missing" : F("Have %d", h), x + 42, yy + 11, h ? C.pale2 : C.pink);
        if (!sure) small(on ? "Stop" : "Track", x + w - 38, yy + 4, 36, on, B_TRACK, id, d->id, on);
        if (!i) mark(P_TRACK, x, yy, w, 19);
    }
    int on = tg[1] && tg[0] == id, ly0 = y + 32 + imax(1, e->nDrops) * 20 + 1; const char *line = !e->nDrops ? "Drops nothing" : !on ? "" : late ? F("Got one after %d%s", tg[4], kill_s(tg[4])) : F("Tracking: %d%s", tg[2], kill_s(tg[2])), *ar = areasOf(e);
    if (on) small("Reset", x + w - 38, ly0, 36, 0, B_RESET, tg[0], tg[1], 0);
    char ls[4][AG_LINE]; int nl = ag_wrap(*line ? line : *ar ? F("In %s", ar) : "", w - (on ? 42 : 0), imax(1, imin(4, (y + CH - 3 - ly0) / 9)), ls);
    for (int i = 0; i < nl; i++) text(ls[i], x, ly0 + 2 + i * 9, *line && late ? C.yellow : *line ? C.green : C.pale2);
    /* every other enemy here: its picture, its name and what it leaves */
    int fy = y + CH + 3, ly = fy + 14, nr = 0; for (int i = 0; i < n; i++) if (ids[i] != id) restIds[nr++] = ids[i];
    dr.x = p->x; dr.w = p->w; dr.mx = p->x + p->w * 45 / 100; dr.end = p->x + p->w - 6;
    filterBar(p, fy, n);
    list(DROPS, p->x, ly, p->w, p->y + p->h - ly, nr, 23, dropRow);
}

/* ------------------------------------------------------------------ SOULS: every one by its kind, what it does and where it comes from */
static int kindAt, pickedSoul[4] = { -1, -1, -1, -1 }; static short soulLists[4][64]; static int soulN[4];
/* A kind's souls the game can give: from an enemy, a boss or a room. One in the list, Cagnazzo's, has nobody who gives it */
static void soulsMake(void) {
    const AgSource *s; soulAll = 0;
    for (int k = 0; k < 4; k++) { soulN[k] = 0; for (int i = 1; i <= AG_SOULS[k]; i++) if (ag_sources(ag_soulId(k, i), &s)) soulLists[k][soulN[k]++] = (short)ag_soulId(k, i); soulAll += soulN[k]; }
}
static int soulsOwned(int k[4]) { int n = 0; for (int i = 0; i < 4; i++) { k[i] = 0; for (int j = 0; j < soulN[i]; j++) k[i] += have(soulLists[i][j]); n += k[i]; } return n; }
static struct { int x, sel, n, cw; } sl;
static void soulRow(int r, int y) {
    const short *ls = soulLists[kindAt]; int len = soulN[kindAt], cw = sl.cw;
    for (int c = 0; c < 2; c++) {
        int k = r + c * sl.n; if (k >= len) return;
        int x = sl.x + c * cw, h = held(ls[k]), pl = ag_soulPlace(ls[k]), worn = kindAt < 3 && ram->wear[1 + kindAt] == pl;
        rect(x, y, cw - 2, 10, k == sl.sel ? C.blue : r & 1 ? 0x0a0f38 : 0x0d1444);
        text(ag_fit(ag_soul(kindAt, pl), cw - 26), x + 3, y + 1, h ? (k == sl.sel ? C.yellow : C.white) : C.grey);
        textR(worn ? "Set" : h > 1 ? F("x%d", h) : h ? "\x01" : "-", x + cw - 5, y + 1, worn ? C.yellow : h ? C.green : C.pink);
    }
}
static void drawSouls(const Box *p) {
    int k[4], own = soulsOwned(k), len = soulN[kindAt], y = p->y + 13, bw = (p->w - 6) / 4; const short *ls = soulLists[kindAt];
    headBar(p->x, p->y, p->w, "Souls", F("%d/%d", own, soulAll));
    for (int i = 0; i < 4; i++) {
        static const char *const KINDS[4] = { "KIND 0", "KIND 1", "KIND 2", "KIND 3" }; int x = p->x + i * (bw + 2), on = i == kindAt;
        rect(x, y, bw, 20, on ? C.gold : C.cyan4); rect(x + 1, y + 1, bw - 2, 18, on ? C.plum : C.navy);
        textC(AG_KIND[i], x + bw / 2.0, y + 3, AG_SOULC[i]); textC(F("%d/%d", k[i], soulN[i]), x + bw / 2.0, y + 11, k[i] == soulN[i] ? C.green : C.white);
        addButton(x, y, bw, 20, KINDS[i], B_KIND, i, 0, 0);
    }
    int sel = pickedSoul[kindAt]; if (sel < 0 || sel >= len) { sel = 0; for (int i = 0; i < len; i++) if (!have(ls[i])) { sel = i; break; } }
    enum { PLATE = 60 }; int ly = y + 23, lh = p->h - (ly - p->y) - PLATE - 3; if (!len) return;
    sl.x = p->x; sl.sel = sel; sl.n = (len + 1) / 2; sl.cw = (p->w - 3) / 2;
    list(SOULS, p->x, ly, p->w, lh, sl.n, 11, soulRow);
    int id = ls[sel], py = p->y + p->h - PLATE, h = held(id), who = -1; const char *line = ""; const AgSource *src = NULL; char w[2][AG_LINE];
    panel(p->x, py, p->w, PLATE); mark(P_SOUL, p->x, py, p->w, PLATE);
    text(ag_soul(kindAt, ag_soulPlace(id)), p->x + 6, py + 5, AG_SOULC[kindAt]); textR(h ? F("Have %d", h) : "Missing", p->x + p->w - 6, py + 5, h ? C.pale2 : C.pink);
    for (int j = 0, n = ag_wrap(ag_about(id), p->w - 12, 2, w); j < n; j++) text(w[j], p->x + 6, py + 15 + j * 9, C.white);
    for (int j = 0, n = ag_sources(id, &src); j < n; j++) {
        if (src[j].enemy < 0) { if (!*line) line = F("In the %s", ag_area(world->items[src[j].item].a)); continue; }
        const AgEnemy *e = &world->enemies[src[j].enemy];
        if (e->boss && !e->drops[0].rar) line = F("From beating %s", e->name);
        else { double c[3]; const char *ar = areasOf(e); chances(e, c); who = e->id; line = F("From %s, %s%s%s", e->name, pct(c[0]), *ar ? ": " : "", ar); }
    }
    int on = who >= 0 && tracking(who, id);
    if (who >= 0) small(on ? "Stop" : "Track", p->x + p->w - 42, py + PLATE - 14, 36, on, B_TRACK, who, id, on);
    for (int j = 0, n = ag_wrap(line, p->w - (who >= 0 ? 58 : 12), 2, w); j < n; j++) text(w[j], p->x + 6, py + 38 + j * 9, C.cyan);
}

/* ------------------------------------------------------------------ STATUS */
static const char *modeName(void) { return F("%s%s", ram->julius ? "Julius" : "Soma", ram->hard ? ", Hard" : ""); }
typedef struct { int souls, items, itemsAll, bosses, map10, level; } Progress;
static Progress progress(void) {
    Progress p; int k[4]; cellsNow();
    p.items = itemsDone(-1, &p.itemsAll); p.souls = soulsOwned(k); p.map10 = cellKey.done10; p.level = ram->level; p.bosses = 0;
    for (int i = 0; i < world->nBosses; i++) p.bosses += beaten(world->bosses[i].f);
    return p;
}
static void bar(int x, int y, int w, double v, double m, uint32_t c) { rect(x, y, w, 5, C.ink); rect(x + 1, y + 1, imax(0, rnd((w - 2) * fmind(1, m != 0 ? v / m : 0))), 3, c); }
static const char *thing(int v, int base) { return v == 0xFF ? "-" : ag_item(base + v); }
static const char *worn(int k) { int v = ram->wear[1 + k]; return v == 0xFF || !v ? "-" : ag_soul(k, v); }
static void drawStatus(const Box *p) {
    Progress pr = progress(); int low = ram->hp * 4 <= ram->maxHp, lv = ram->level, n = lv + 1, need = n * (n + 1) * (2 * n + lv + 9), x = p->x, y = p->y + 13, w = p->w;
    headBar(p->x, p->y, p->w, F("%s  Level %d", modeName(), lv), clockOf(ram->frames));
    panel(x, y, w, 46);
    text("HP", x + 6, y + 6, C.pale2); textR(F("%d/%d", ram->hp, ram->maxHp), x + 92, y + 6, C.white); bar(x + 98, y + 7, w - 106, ram->hp, ram->maxHp, low && (tickN & 4) ? C.white : C.red);
    text("MP", x + 6, y + 19, C.pale2); textR(F("%d/%d", ram->mp, ram->maxMp), x + 92, y + 19, C.white); bar(x + 98, y + 20, w - 106, ram->mp, ram->maxMp, C.cyan);
    text("Next", x + 6, y + 32, C.pale2);
    if (lv >= 99) textR("Max level", x + 92, y + 32, C.green);
    else { double exp = ram->exp, was = lv <= 1 ? 0 : lv * n * (2 * lv + lv - 1 + 9); textR(F("%.0f EXP", fmaxd(0, need - exp)), x + 92, y + 32, C.white); bar(x + 98, y + 33, w - 106, exp - was, need - was, C.gold); }
    y += 48; int hw = (w - 2) * 36 / 100; enum { SH = 73 };
    panel(x, y, hw, SH); panel(x + hw + 2, y, w - hw - 2, SH);
    static const char *const ST[6] = { "ATT", "DEF", "STR", "CON", "INT", "LCK" }, *const WR[6] = { "Weapon", "Body", "Other", "Red", "Blue", "Yellow" };
    const int sv[6] = { ram->atk, ram->def, ram->str, ram->con, ram->intl, ram->lck }; const char *wv[6] = { thing(ram->wear[0], 33), thing(ram->wear[4], 92), thing(ram->wear[5], 92), worn(0), worn(1), worn(2) };
    int gx = x + hw + 8, gw = w - hw - 14;
    for (int i = 0; i < 6; i++) {
        int yy = y + 6 + i * 11;
        text(ST[i], x + 6, yy, C.pale2); textR(F("%d", sv[i]), x + hw - 6, yy, C.white);
        text(WR[i], gx, yy, C.pale2); textR(ag_fit(wv[i], gw - 40), gx + gw, yy, i < 3 ? C.white : AG_SOULC[i - 3]);
    }
    y += SH + 2; int h = p->y + p->h - y, rh = imin(20, (h - 8) / 5);
    const char *lab[5] = { "Map", "Souls", "Items", "Bosses", "Gold" }, *val[5] = { F("%d.%d%%", pr.map10 / 10, pr.map10 % 10), F("%d/%d", pr.souls, soulAll), F("%d/%d", pr.items, pr.itemsAll), F("%d/%d", pr.bosses, world->nBosses), F("%u", (unsigned)ram->gold) };
    double part_[5] = { pr.map10 / 10.0 / 100, (double)pr.souls / soulAll, (double)pr.items / pr.itemsAll, (double)pr.bosses / world->nBosses, -1 };
    panel(x, y, w, h); mark(P_FOUND, x, y, w, h);
    for (int i = 0; i < 5; i++) { int yy = y + 6 + i * rh, full = part_[i] >= 1; text(lab[i], x + 6, yy, C.pale2); textR(val[i], x + 92, yy, full ? C.green : C.white); if (part_[i] >= 0) bar(x + 98, yy + 1, w - 106, part_[i], 1, full ? C.green : C.gold); }
}

/* ------------------------------------------------------------------ the end card */
/* Comes up as the credits begin, whichever ending it is. Tap to sign (Dual Playbook 05): the field on the card is a button; the big field covers the whole screen.
 * The ink is kept as places in the big field, a stroke after another; INK_MAX places are several signatures' worth, and past them the pen is dry */
#define INK_MAX 6000
#define STROKES_MAX 400
static struct { int on, saved, dev; char date[12], clock[8], time[12], mode[16]; uint32_t t; Progress p; } report; static int reportClosed;
static int16_t inkX[INK_MAX], inkY[INK_MAX]; static uint16_t inkAt[STROKES_MAX + 1]; static int nInk, nStrokes;      /* stroke i is inkAt[i] to inkAt[i + 1] */
static Box sigBox; static int sigU = 1; static uint8_t *sigBits;                                                     /* sigBits: lines go to the card's 1-bit picture */
static int settled(void) { return app_ms() - endAt >= 250; }             /* after a swap nothing counts for a moment: a double tap's second lands on what came up */
static void penAt(int x, int y, int pen) {
    if (!sigBits) { rect(x, y, pen, pen, C.white); return; }
    for (int j = y; j < y + pen; j++) for (int i = x; i < x + pen; i++) if (i >= 0 && j >= 0 && i < SIG_W && j < SIG_H) { int k = j * SIG_W + i; sigBits[k >> 3] |= (uint8_t)(1 << (k & 7)); }
}
static void line(double ax, double ay, double bx, double by, int pen) {
    int x0 = rnd(ax), y0 = rnd(ay), x1 = rnd(bx), y1 = rnd(by), dx = abs(x1 - x0), dy = -abs(y1 - y0), sx = x0 < x1 ? 1 : -1, sy = y0 < y1 ? 1 : -1, err = dx + dy, o = pen >> 1;
    for (int n = 0; n < 4000; n++) {
        penAt(x0 - o, y0 - o, pen);
        if (x0 == x1 && y0 == y1) break;
        int e2 = 2 * err;
        if (e2 >= dy) { err += dy; x0 += sx; }
        if (e2 <= dx) { err += dx; y0 += sy; }
    }
}
/* the places as shares of the big field's shorter side, drawn with one share as u from (x, y) */
static void drawStrokes(double x, double y, double u, int pen) {
    double s = sigU;
    for (int k = 0; k < nStrokes; k++) for (int i = inkAt[k]; i < inkAt[k + 1]; i++) { int j = i > inkAt[k] ? i - 1 : i; line(x + inkX[j] / s * u, y + inkY[j] / s * u, x + inkX[i] / s * u, y + inkY[i] / s * u, pen); }
}
/* The ink whole in a box, in its own proportions, in the middle; never so big that a dot isn't one */
static void fitInk(int x, int y, int w, int h, int pen) {
    if (!nInk) return;
    double a = 1e9, b = 1e9, p = -1e9, q = -1e9, s = sigU;
    for (int i = 0; i < nInk; i++) { a = fmind(a, inkX[i] / s); p = fmaxd(p, inkX[i] / s); b = fmind(b, inkY[i] / s); q = fmaxd(q, inkY[i] / s); }
    double u = fmind(1.6 * w, fmind((w - 8) / fmaxd(0.001, p - a), (h - 8) / fmaxd(0.001, q - b)));
    drawStrokes(x + w / 2.0 - (a + p) / 2 * u, y + h / 2.0 - (b + q) / 2 * u, u, pen);
}
static void endSave(void) {
    if (!report.on || !nStrokes) return;
    static Card c; memset(&c, 0, sizeof c);
    sigBits = c.sig; fitInk(0, 0, SIG_W, SIG_H, 2); sigBits = NULL;
    c.t = report.t; memcpy(c.date, report.date, sizeof c.date); memcpy(c.clock, report.clock, sizeof c.clock); memcpy(c.time, report.time, sizeof c.time); memcpy(c.mode, report.mode, sizeof c.mode);
    c.level = (short)report.p.level; c.map10 = (short)report.p.map10; c.souls = (short)report.p.souls; c.soulsAll = (short)soulAll; c.items = (short)report.p.items; c.itemsAll = (short)report.p.itemsAll; c.dev = (uint8_t)report.dev;
    card_put(&c);                                                        /* signed again: the same card, by its t */
    report.saved = 1; endAt = app_ms(); setFull(0);
}
/* The big field: a gold frame, a line to write along with an X at its start, and its buttons under it. Sizes as link.js has them at 640 x 480 (a page pixel is two of its) */
static void drawPad(void) {
    enum { M = 4, BH = 24, FH = H - BH - 3 * M, FW = W - 2 * M, PEN = 2 };
    int inked = nStrokes > 0, ly = M + rnd(FH * 0.7), ty = M + rnd(FH * 0.3), bw = (FW - 2 * M) / 3, y = H - BH - M;
    sigBox = (Box){ M, M, FW, FH }; sigU = FW < FH ? FW : FH;
    rect(M, M, FW, FH, C.yellow); rect(M + 2, M + 2, FW - 4, FH - 4, 0x04082c);
    rect(M + 14 + 8, ly, FW - 28 - 8, 1, C.cyan4); text("x", M + 10, ly - 7, C.cyan4);
    if (inked) { cv_clip(M + 2, M + 2, FW - 4, FH - 4); drawStrokes(M, M, sigU, PEN); cv_noclip(); }
    else { textC("Sign your card", W / 2, ty, C.yellow); textC("Write anywhere in the box", W / 2, ty + 11, C.pale2); }
    bigButton("Clear", M, y, bw, BH, 0, !inked, B_CLEAR); bigButton("Back", M + bw + M, y, bw, BH, 0, 0, B_PADBACK); bigButton("Save", M + 2 * (bw + M), y, bw, BH, 1, !inked, B_SAVE);
}
static void missionReport(void) {
    if (!report.on) {
        Ram *live = ram; if (lastRam) ram = lastRam;
        time_t now = (time_t)app_time(); struct tm d = *gmtime(&now);    /* app_time is local already */
        memset(&report, 0, sizeof report); report.on = 1; report.t = app_time(); nInk = nStrokes = 0;
        report.p = progress(); snprintf(report.mode, sizeof report.mode, "%s", modeName()); snprintf(report.time, sizeof report.time, "%s", clockOf(ram->frames)); ram = live;
        strftime(report.date, sizeof report.date, "%Y-%m-%d", &d); strftime(report.clock, sizeof report.clock, "%H:%M", &d);
    }
    if (devUsed) report.dev = 1;
    rect(0, 0, W, H, C.navy);
    if (endPad) { drawPad(); return; }
    const Progress *p = &report.p; int y = 26;
    ag_textC("The eclipse ends", W / 2, 6, C.yellow, 2);
    const char *lab[6] = { "Time", "Mode", "Level", "Map", "Souls", "Items" }, *val[6] = { report.time, report.mode, F("%d", p->level), F("%d.%d%%", p->map10 / 10, p->map10 % 10), F("%d/%d", p->souls, soulAll), F("%d/%d", p->items, p->itemsAll) };
    const int colW = (W - 22) / 2;
    for (int i = 0; i < 6; i++) { int c = i >= 3, x0 = 8 + c * (colW + 6), yy = y + (i - c * 3) * 11; text(lab[i], x0, yy, C.pale2); textR(val[i], x0 + colW, yy, C.white); }
    y += 37;
    if (report.dev) { textC("Playtest codes used", W / 2, y, C.red); y += 11; }
    int cw = imax(56, imax(ag_width(report.date) + 6, ag_width("Sign again") + 10)), bx = 8, bw = W - 16 - cw - 4, by = y, bh = imin(rnd(bw * 0.9), imax(64, tabY - 4 - y)), colX = W - 8 - cw, ty = by + 24;
    panel(bx, by, bw, bh);
    if (nStrokes) fitInk(bx, by, bw, bh, 1); else textC("Tap to sign", bx + bw / 2.0, by + (bh >> 1) - 4, C.yellow);
    addButton(bx, by, bw, bh, "Signature", B_SIGN, 0, 0, 0);
    textC(report.date, colX + cw / 2.0, by + 2, C.white); textC(report.clock, colX + cw / 2.0, by + 12, C.white);
    bigButton(report.saved ? "Sign again" : nStrokes ? "Save" : "Sign", colX, ty, cw, 16, !report.saved, 0, report.saved || !nStrokes ? B_SIGN : B_SAVE); ty += 19;
    bigButton("Close", colX, ty, cw, 16, 0, 0, B_CLOSE); ty += 19;
    if (report.saved) textC("Signed", colX + cw / 2.0, ty + 2, C.green);
}

/* ------------------------------------------------------------------ the quiet screen (Dual Playbook 05) */
/* Outside play the page is the title's logo, dimmed, and nothing else: no game, the title, file select, the story, a game over, the credits.
 * The game's own menus and its talks aren't: the page stays as it was */
static int quiet = 1, quietRun = 99, played, endSeen;
static void stepQuiet(void) {
    int k = !ram ? 2 : !ram->inPlay || !ram->maxHp;
    quietRun = k ? quietRun + 1 : 0;
    quiet = k && (k == 2 || quietRun >= 4 || (quiet && quietRun > 0));
}
/* a picture made s times as big, kept while it's the same one */
static const Img *grown(const Img *im, int s) {
    static Img *big; static const Img *of; static int at_, state; int st = app_kit_state();
    if (s == 1) return im;
    if (big && of == im && at_ == s && state == st && big->w == im->w * s && big->h == im->h * s) return big;
    img_free(big); big = img_new(im->w * s, im->h * s, 1); of = im; at_ = s; state = st;
    for (int y = 0; y < big->h; y++) for (int x = 0; x < big->w; x++) { int q = y / s * im->w + x / s, o = y * big->w + x; big->px[o] = im->px[q]; big->a[o] = im->a ? im->a[q] : 255; }
    return big;
}
static void quietScreen(void) {
    /* the wall: night, a little lighter toward the ground; here at 55% (the map's own cloth covers it everywhere else) */
    static Img *wall;
    if (!wall) {
        wall = img_new(8, H, 0);
        for (int y = 0; y < H; y++) { double t = (double)y / H * 6; int i = (int)t, d = t - i > 0.75; for (int k = 0; k < 8; k++) { int v = i + (d && (k + y) & 1); wall->px[y * 8 + k] = rgb565(mix((uint32_t)(v * 2 << 16 | v * 2 << 8 | (16 + v * 8)), 0, 0.45)); } }
    }
    pattern(wall, 0, 0, W, H);
    const Img *L = kit_logo();
    if (L) {
        int s = imax(1, imin(3, imin((W - 16) / L->w, (H - 16) / L->h)));
        blitA(grown(L, s), rnd((W - L->w * s) / 2.0), rnd((H - L->h * s) / 2.0), 128);
    } else {                                                             /* the name in the page's letters, at half strength over the wall: drawn, then mixed with what was there */
        static uint16_t kept[W * 14]; const int y0 = H / 2 - 7;
        if (fbp) memcpy(kept, fbp + y0 * W, sizeof kept);
        ag_textC("Aria of Sorrow", W / 2, y0, C.cyan, 2);
        if (fbp) for (int i = 0; i < W * 14; i++) { uint16_t *d = fbp + y0 * W + i; if (*d != kept[i]) *d = (uint16_t)(((*d & 0xF7DE) >> 1) + ((kept[i] & 0xF7DE) >> 1)); }
    }
    if (endSeen && report.on && reportClosed) { int w = ag_width("End card") + 14; bigButton("End card", (W - w) >> 1, tabY - 22, w, 16, 0, 0, B_ENDCARD); }
}

/* ------------------------------------------------------------------ the LINK panel */
/* As the DS Castlevania Duals have it: the map is the screen, and a pull tab on its right edge (or the LINK PANEL button) slides everything else in
 * over it, 260 ms, slowing down. It starts shut */
static const char *const TAB_PICS[NTABS][9] = {                          /* drawn for this app */
    { "..#####..", "...###...", "..#####..", ".#..#..#.", "#...##..#", "#..##...#", "#...##..#", ".#..#..#.", "..#####.." },
    { "##.......", "#######..", "########.", "########.", "#######..", "##.......", "##.......", "##.......", "##......." },
    { "....#....", "...##....", "..###..#.", ".####.##.", ".#######.", "###.#####", "##...####", ".##..###.", "..#####.." },
    { ".##...##.", "####.####", "#########", "#########", "#########", ".#######.", "..#####..", "...###...", "....#...." } };
static int pullW(void) { return rnd(15 * sqrt(tabH / 14.0)); }
static int panelW(void) { return imin(W - pullW(), imax(240, imin(360, rnd(W * 0.86)))); }
static void slideNow(void) {
    if (slideAt < 0) return;
    double k = fmind(1, (app_ms() - slideAt) / 260);
    panelT = slideFrom + (drawer - slideFrom) * (1 - (1 - k) * (1 - k));
    if (k >= 1) { panelT = drawer; slideAt = -1; }
}
static void drawTabs(int x0, int y, int wAll) {
    int w = wAll / NTABS, h = tabH, ty = y + 2 + ((h - 8) >> 1), pic = 1; for (int i = 0; i < NTABS; i++) pic &= w >= ag_width(TAB_NAMES[i]) + 15;      /* a narrow panel: the words alone, on every tab */
    for (int i = 0; i < NTABS; i++) {
        int sel = i == tab, x = x0 + i * w, nw = ag_width(TAB_NAMES[i]);
        tabBox(x, y, w, h, sel);
        if (sel) { rect(x + 1, y + 1, w - 2, 1, C.gold); rect(x + 1, y + 1, 1, h - 1, C.gold); rect(x + w - 2, y + 1, 1, h - 1, C.gold); }
        if (pic) for (int j = 0; j < 9; j++) for (int k = 0; k < 9; k++) if (TAB_PICS[i][j][k] == '#') cv_plot(x + ((w - nw - 11) >> 1) + k, y + 1 + ((h - 9) >> 1) + j, rgb565(sel ? C.yellow : C.cyan));
        text(TAB_NAMES[i], x + ((w - nw + (pic ? 11 : 0)) >> 1), ty, sel ? C.yellow : C.pale2);
        addButton(x, y - 3, w, h + 4, TAB_NAMES[i], B_TAB, i, 0, 0);
        mark(P_TAB + i, x, y, w, h);
    }
    mark(P_TABS, x0, y, w * NTABS, h);
}
static void drawPanel(void) {
    slideNow();
    int pw = panelW(), x = rnd(W - pw * panelT), tw = pullW(), th = rnd(54 * tabH / 14.0), ty = (H - th) >> 1;
    if (panelT > 0) {
        /* what the panel covers takes no taps */
        int n = 0; for (int i = 0; i < nButtons; i++) if (buttons[i].x + buttons[i].w / 2.0 < x - tw) buttons[n++] = buttons[i];
        nButtons = n; mapBox.b.w = imax(0, imin(mapBox.b.w, x - mapBox.b.x));
        rectA(0, 0, x, H, 0, rnd(0.35 * panelT * 255));
        rect(x, 0, W - x, H, 0x0a0d22); rect(x, 0, 1, H, 0xe2b95a); rect(x + 1, 0, 1, H, 0x2a140a); rect(x + 2, 0, 1, H, 0x9a7428);
        int fx = x + 5, fy = tabH + 5, fw = pw - 7, fh = H - fy - 2;
        drawTabs(x + 5, 3, pw - 7);
        frame(fx, fy, fw, fh, C.cyan4);
        for (int k = 0; k < 4; k++) for (int i = -2; i <= 2; i++) rect(fx + (k & 1 ? fw - 1 : 0) - (2 - abs(i)), fy + (k >> 1 ? fh - 1 : 0) + i, 5 - 2 * abs(i), 1, C.gold);
        static void (*const DRAW[NTABS])(const Box *) = { drawDrops, drawQuest, drawSouls, drawStatus }; Box p = { fx + 3, fy + 3, fw - 6, fh - 6 };
        DRAW[tab](&p);
    }
    blit(ma_tab(tw, th, drawer), x - tw, ty);
    enum { PAD = 10 }; int hx = imax(0, x - tw - PAD); addButton(hx, ty - PAD, x + (panelT > 0 ? 4 : 0) - hx, th + 2 * PAD, "PULL", B_PULL, 0, 0, 0);
    mark(P_PULL, x - tw, ty, tw, th);
}

/* ------------------------------------------------------------------ the Link screen's app tour (DUAL PLAYBOOK 14) */
/* Starts by itself once a game has played calmly for 3 s (in a room, not paused, no scene, no report), the first time; LINK TOUR in the menu shows it again. Each step
 * shows its tab, frames the part it's about in gold (recorded by mark() as the page draws it), dims the rest and says what the part does. The game keeps running: a scene,
 * the pause menu or the ending hides the tour, which comes back at the same step. At the end the player's tab comes back */
enum { TOUR_CALM = 45, NOPART = -1, ONMAP = -1 };
static struct { int on, tab, open; } tourSaved;
typedef struct { const char *title, *words; int8_t tab, guide, part[2]; } Tour;
static const Tour TOUR[] = {
    { "The castle", "The whole castle, filled in as you explore. The flashing white square is you. Red rooms save, orange rooms warp. Small squares are items you left behind, gold diamonds are souls. Tap the map to zoom, and drag it to look around. The game keeps running during the tour.", ONMAP, 0, { P_MAP, P_AREA } },
    { "Next", "The next boss or key soul in the game's order. It stays hidden until you tap it.", ONMAP, 1, { P_NEXT, NOPART } },
    { "The Link panel", "Tap this tab to slide the Link panel in over the map, and again to put it away. It has your drops, quest, souls and status.", ONMAP, 0, { P_PULL, NOPART } },
    { "Its pages", "Tap a name at the top to change the page.", DROPS, 0, { P_TABS, NOPART } },
    { "Drops", "The enemies of the area you are in. The large card is the last one you beat: its soul and items, and the chance of each at your luck. Tap a row to see that enemy instead.", DROPS, 0, { P_CARD, P_TAB + DROPS } },
    { "Track a drop", "Tap Track and the app counts your kills until you get one. The map lights the rooms where that enemy lives.", DROPS, 0, { P_TRACK, P_TAB + DROPS } },
    { "Filter", "Tap Filter for only the enemies here whose soul you still need.", DROPS, 0, { P_FILTER, P_TAB + DROPS } },
    { "Quest", "Bosses and the souls that open the way, ticked off as you go, and the items found in each area.", QUEST, 0, { P_QUEST, P_TAB + QUEST } },
    { "Souls", "Every soul by its kind. Tap one to read what it does and who gives it.", SOULS, 0, { P_SOUL, P_TAB + SOULS } },
    { "Status", "Your stats, what you wear and how much you have found.", STATUS, 0, { P_FOUND, P_TAB + STATUS } },
    { "The pause menu", "Save states and settings are in the pause menu: press Select and Start together, or ZR. Settings, then Link panel, shows this tour again.", ONMAP, 0, { NOPART, NOPART } } };
static int tourN(void) { return LEN(TOUR) - !pf.guide; }
static const Tour *tourAt(int n) { if (!pf.guide && n >= 1) n++; return n >= 0 && n < LEN(TOUR) ? &TOUR[n] : NULL; }      /* no NEXT on the map: no step for it */
static int tourLive(void) { return tourStep >= 0 && ram && !quiet && !(report.on && !reportClosed) && !pausedNow; }
static void tourBegin(void) { if (!tourSaved.on) { tourSaved.on = 1; tourSaved.tab = tab; tourSaved.open = drawer; } tourStep = 0; }
static void tourEnd(int seen) {
    tourStep = -1;
    if (tourSaved.on) { tab = tourSaved.tab; setDrawer(tourSaved.open, 1); tourSaved.on = 0; }
    if (seen && !pf.linkTour) { pf.linkTour = 1; app_settings_changed(); }
}
static void tourTick(void) {
    tourCalm = ram && !quiet && !report.on && !pausedNow ? tourCalm + 1 : 0;
    if (tourStep < 0 && !tourAsked && tourCalm >= TOUR_CALM && !pf.linkTour) { tourAsked = 1; tourBegin(); }
}
/* Before anything is drawn: the step's tab (not saved) */
static void tourApply(void) {
    if (!tourLive()) return;
    const Tour *st = tourAt(tourStep); if (!st) { tourEnd(1); return; }
    if (st->tab >= 0) { tab = st->tab; setDrawer(1, 1); } else setDrawer(0, 1);
}
#define TOUR_LINES 24
static char tourLines[TOUR_LINES][AG_LINE]; static int nTourLines;
static int tourHigh(const char *words, int w) { nTourLines = ag_wrap(words, w - 20, TOUR_LINES, tourLines); return 29 + nTourLines * 9 + 13; }
/* Where the card goes round part p (NULL: the middle): the bigger space above or below, else the other, else beside, the wider side first. 0: nowhere */
static int tourPlace(const Box *p, const char *words, Box *o) {
    int cw = imin(W - 16, 240), ch = tourHigh(words, cw), cx = (W - cw) >> 1;
    if (!p) { *o = (Box){ cx, (H - ch) >> 1, cw, ch }; return 1; }
    int above = p->y - 4 - 2, below = H - (p->y + p->h + 4) - 2, fa = above >= ch + 2, fb = below >= ch + 2;
    if (fa && (above >= below || !fb)) { *o = (Box){ cx, imax(2, imin(rnd((p->y - 4 - ch) / 2.0), p->y - 6 - ch)), cw, ch }; return 1; }
    if (fb) { int top = p->y + p->h + 4; *o = (Box){ cx, imax(top + 2, imin(top + rnd((H - top - ch) / 2.0), H - 2 - ch)), cw, ch }; return 1; }
    int left = p->x - 6, right = W - (p->x + p->w + 4) - 2, onRight = right >= left, room = imin(240, (onRight ? right : left) - 2);
    if (room < 120) return 0;
    ch = tourHigh(words, room); if (ch > H - 4) return 0;
    *o = (Box){ onRight ? p->x + p->w + 6 : p->x - 6 - room, imax(2, imin(H - 2 - ch, rnd(p->y + p->h / 2.0 - ch / 2.0))), room, ch };
    return 1;
}
static int tourPart(int k, Box *o) {
    if (k < 0 || !partOn[k]) return 0;
    const Box *b = &part[k]; int x0 = imax(3, b->x), y0 = imax(3, b->y), x1 = imin(W - 3, b->x + b->w), y1 = imin(H - 3, b->y + b->h);
    *o = (Box){ x0, y0, x1 - x0, y1 - y0 }; return x1 > x0 && y1 > y0;
}
/* Last in the draw: the dim, the frame, the catch-all, the card, its buttons */
static void drawTour(void) {
    const Tour *st = tourAt(tourStep); if (!st) return;
    Box p, c; int on = 0; const uint32_t GOLD_ = 0xffd23c; const int DIM = 153;
    for (int i = 0; i < 2 && !on; i++) on = tourPart(st->part[i], &p) && tourPlace(&p, st->words, &c);
    if (!on) tourPlace(NULL, st->words, &c);                             /* a part not drawn yet: the card in the middle */
    if (on) {
        int hx = p.x - 3, hy = p.y - 3, hw = p.w + 6, hh = p.h + 6;
        rectA(0, 0, W, hy, 0, DIM); rectA(0, hy + hh, W, H - hy - hh, 0, DIM); rectA(0, hy, hx, hh, 0, DIM); rectA(hx + hw, hy, W - hx - hw, hh, 0, DIM);
        rect(hx, hy, hw, 2, GOLD_); rect(hx, p.y + p.h + 1, hw, 2, GOLD_);      /* 2 px of gold just outside the part, inside the 3 px clamp */
        rect(hx, p.y - 1, 2, p.h + 2, GOLD_); rect(p.x + p.w + 1, p.y - 1, 2, p.h + 2, GOLD_);
    } else rectA(0, 0, W, H, 0, DIM);
    addButton(0, 0, W, H, "TOUR", B_NOTHING, 0, 0, 0);                   /* the catch-all, before the card's buttons */
    panel(c.x, c.y, c.w, c.h);
    text(st->title, c.x + 10, c.y + 6, C.yellow);
    textR(F("%d/%d", tourStep + 1, tourN()), c.x + c.w - 10, c.y + 6, C.pale2);
    for (int i = 0; i < nTourLines; i++) text(tourLines[i], c.x + 10, c.y + 18 + i * 9, C.white);
    enum { BW = 44, BH = 13 }; int by = c.y + c.h - 7 - BH;
    for (int j = 0; j < 2; j++) {
        int x = j ? c.x + c.w - 7 - BW : c.x + 7; const char *label = j ? (tourStep == tourN() - 1 ? "Done" : "Next") : tourStep ? "Back" : "Skip";
        rect(x, by, BW, BH, j ? GOLD_ : C.teal); rect(x + 1, by + 1, BW - 2, BH - 2, j ? C.plum : C.navy);
        textC(label, x + BW / 2, by + 3, j ? C.yellow : C.white);
        addButton(x, by, BW, BH, label, j ? B_TOURNEXT : B_TOURPREV, 0, 0, 0);
    }
    tourShown = 1;
}

/* ------------------------------------------------------------------ the page, whole */
static void drawPage(void) {
    target(); nButtons = 0; lst.on = 0; mapBox.on = 0; sigBox.w = 0; tourShown = 0; memset(partOn, 0, sizeof partOn); stale = 0;
    if (!romOk) { rect(0, 0, W, H, 0); return; }
    if (!endSeen) { report.on = 0; reportClosed = 0; if (endPad) setFull(0); }
    if (endSeen && ram && (quiet || report.on) && !reportClosed) missionReport();
    else if (quiet) quietScreen();
    else { tourApply(); drawMap(); drawPanel(); }
    if (tourLive()) drawTour();
    /* the pause menu is up: the game isn't answering, so the last view stays at 40% */
    if (pausedNow) rectA(0, 0, W, H, 0, 153);
}
void link_draw(uint16_t *fb) { fbp = fb; drawPage(); }
int link_moving(void) { return slideAt >= 0 && !quiet && !endPad; }      /* a slide cut short by a scene ends when the map is drawn again */

/* ------------------------------------------------------------------ touch, as link.js's pointer handlers */
static int cardUp(void) { return report.on && !reportClosed && endSeen; }
static void saveOpts(void) { app_settings_changed(); }
static int press(const Button *b) {
    int a = b->a;
    switch (b->kind) {
    case B_ENDCARD: reportClosed = 0; endAt = app_ms(); break;
    case B_NEXT: nextShown = nextShown == a ? -1 : a; break;
    case B_STOP: app_target(0, 0); break;
    case B_FILTER: pf.missing = (uint8_t)a; at[DROPS] = 0; saveOpts(); break;
    case B_TRACK: if (b->c) app_target(0, 0); else { app_target(a, b->b); pickedEnemy = a; } break;
    case B_RESET: app_target(a, b->b); break;
    case B_KIND: kindAt = a; at[SOULS] = 0; break;
    case B_TAB: tab = a; pf.tab = (uint8_t)a; saveOpts(); break;
    case B_PULL: setDrawer(!drawer, 0); break;
    case B_SIGN: setFull(1); break;
    case B_SAVE: endSave(); break;
    case B_CLOSE: reportClosed = 1; setFull(0); endAt = app_ms(); break;
    case B_CLEAR: nInk = nStrokes = 0; report.saved = 0; break;
    case B_PADBACK: setFull(0); break;
    case B_TOURPREV: if (tourStep) tourStep--; else tourEnd(1); break;
    case B_TOURNEXT: if (tourStep + 1 >= tourN()) tourEnd(1); else tourStep++; break;
    }
    return stale = 1;
}
static const Button *buttonAt(int x, int y) { for (int i = nButtons - 1; i >= 0; i--) { const Button *b = &buttons[i]; if (x >= b->x && x < b->x + b->w && y >= b->y && y < b->y + b->h) return b; } return NULL; }
/* what a tap at a place of the list would pick, settled as the finger comes down: an enemy, a step, a soul's place; -1 nothing */
static int listTap(int x, int y) {
    int k = (y - lst.y + lst.top) / lst.rh; if (k < 0 || k >= lst.n) return -1;
    if (lst.key == DROPS) return restIds[k];
    if (lst.key == QUEST) return qs.nx;
    k += imin(1, imax(0, (x - sl.x) / sl.cw)) * sl.n; return k < soulN[kindAt] ? k : -1;
}
static struct { int key, y, top, moved, tap; } ld; static struct { int x, y, px, py, moved; } md; static const char *downLabel;
static void inkPut(int x, int y) { if (nInk < INK_MAX) { inkX[nInk] = (int16_t)(x - sigBox.x); inkY[nInk++] = (int16_t)(y - sigBox.y); inkAt[nStrokes] = (uint16_t)nInk; } }
static int pointerDown(int x, int y) {
    const Button *b;
    if (cardUp()) {                                                      /* the card and the field take every touch while up: buttons act as the finger lifts */
        if (!settled()) return 0;
        if ((b = buttonAt(x, y))) { downOn = 1; downLabel = b->label; return 0; }
        if (endPad && inBox(&sigBox, x, y) && nStrokes < STROKES_MAX && nInk < INK_MAX) { strokeOn = 1; inkAt[nStrokes++] = (uint16_t)nInk; inkPut(x, y); report.saved = 0; return stale = 1; }
        return 0;
    }
    b = buttonAt(x, y);
    if (tourShown) return b ? press(b) : 0;                              /* the tour's card takes every tap: no drags under it */
    if (b) return press(b);
    if (lst.on && x >= lst.x && x < lst.x + lst.w && y >= lst.y && y < lst.y + lst.h) { listDrag = 1; ld.key = lst.key; ld.y = y; ld.top = at[lst.key]; ld.moved = 0; ld.tap = listTap(x, y); return 0; }
    if (mapBox.on && inBox(&mapBox.b, x, y)) { mapDrag = 1; md.x = x; md.y = y; md.px = panX; md.py = panY; md.moved = 0; }
    return 0;
}
static int pointerMove(int x, int y) {
    if (strokeOn) { if (!endPad || !sigBox.w) return 0; inkPut(x, y); return stale = 1; }
    if (listDrag) { int d = y - ld.y; if (abs(d) > 5) ld.moved = 1; if (!ld.moved) return 0; at[ld.key] = ld.top - d; return stale = 1; }
    if (!mapDrag) return 0;
    int dx = x - md.x, dy = y - md.y; if (abs(dx) + abs(dy) > 5) md.moved = 1;
    if (!md.moved || !mapBox.on || !mapBox.pan) return 0;
    panX = md.px + dx; panY = md.py + dy; return stale = 1;
}
static int pointerUp(int x, int y) {
    if (strokeOn) { strokeOn = 0; return 0; }
    if (downOn) { downOn = 0; const Button *b = buttonAt(x, y); return cardUp() && b && !strcmp(b->label, downLabel) ? press(b) : 0; }
    if (listDrag) {
        listDrag = 0; if (ld.moved || ld.tap < 0) return 0;
        if (ld.key == DROPS) pickedEnemy = ld.tap; else if (ld.key == QUEST) nextShown = nextShown == ld.tap ? -1 : ld.tap; else pickedSoul[kindAt] = ld.tap;
        return stale = 1;
    }
    if (mapDrag) { mapDrag = 0; if (md.moved) return 0; pf.zoom = pf.zoom == 2 ? 1 : 2; panX = panY = 0; saveOpts(); return stale = 1; }
    return 0;
}
static int downWas, lastX, lastY;
int link_touch(int down, int x, int y) {
    if (down && !downWas) {
        downWas = 1; lastX = x; lastY = y;
        /* a tap right behind another, before the page was drawn again: work out where the buttons are now, drawing nowhere */
        if (stale) { fbp = NULL; drawPage(); }
        return pointerDown(x, y);
    }
    if (down) { if (x == lastX && y == lastY) return 0; lastX = x; lastY = y; return pointerMove(x, y); }
    if (downWas) { downWas = 0; return pointerUp(lastX, lastY); }        /* as it lifts there's no place to read: the last one */
    return 0;
}
void link_touch_cancel(void) { downWas = strokeOn = downOn = listDrag = mapDrag = 0; }

/* ------------------------------------------------------------------ from the app */
static void resize(void) { static const uint8_t TH[3] = { 14, 20, 25 }; tabH = TH[pf.tabSize < 3 ? pf.tabSize : 0]; tabY = H - tabH; }      /* TAB SIZE: 14 by 1, 1.4, 1.8 */
static void loadRom(void) { if (!ag_ok || !(world = ag_world())) return; stepsMake(); soulsMake(); romOk = 1; }
void link_init(void) { tab = pf.tab < NTABS ? pf.tab : DROPS; resize(); realmLoad(); loadRom(); }
void link_opts_changed(void) { panX = panY = 0; resize(); stale = 1; }
void link_drawer(void) { if (romOk && ram && !quiet && !cardUp() && !tourShown) { setDrawer(!drawer, 0); stale = 1; } }
void link_tour(void) { tourAsked = 1; tourBegin(); stale = 1; }
void link_tick(const LinkIn *in) {
    tickN++;
    if (!romOk && tickN % 15 == 1) loadRom();
    pausedNow = in->paused; devUsed = in->devUsed;
    if (in->running) { parse(&ramS, in->ram); ram = &ramS; memcpy(last, in->last, sizeof last); memcpy(tg, in->t, sizeof tg); memcpy(kills, in->kills, sizeof kills); } else ram = NULL;
    /* an ending: the game goes from play to its credits (state 6). The card shows how things stood in the last of the play */
    if (!ram) { played = endSeen = 0; lastRam = NULL; }
    else if (ram->inPlay) { played = ram->game == 4; endSeen = 0; if (ram->maxHp) { lastS = ramS; lastRam = &lastS; } realmTick(); }
    else if (ram->game == 6) { if (played && lastRam) endSeen = 1; }
    else if (ram->game == 1 || ram->game == 2) played = 0;
    stepQuiet();
    if (ram && last[1] != lastSeq) { killedAt = lastSeq >= 0 ? hereKey() : NOWHERE; lastSeq = last[1]; if (last[0] >= 0 && !tg[1]) pickedEnemy = -1; }
    tourTick();
}
