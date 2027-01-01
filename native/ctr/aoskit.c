/* aoskit.c - assets/menu/aoskit.js in C: the title screen captured on first start (native/extract.c), put together, and the game's logo cut from it.
 * The capture: "AOSK" u32 version, then IO 0x60 | PAL 0x400 | VRAM 0x18000 | OAM 0x400. Backgrounds and sprites by priority. */
#include <stdlib.h>
#include <string.h>
#include "aosmenu_int.h"

enum { IO = 8, PAL = IO + 0x60, VRAM = PAL + 0x400, OAM = VRAM + 0x18000, KIT_LEN = OAM + 0x400 };
#define DRAWN 0x8000                                                    /* on a 15-bit colour: something was drawn here */

static Img *pic, *logo, *half; static int madeFor;
static const uint8_t *k;
static int k8(int o) { return o < KIT_LEN ? k[o] : 0; }
static int k16(int o) { return k8(o) | k8(o + 1) << 8; }
static uint16_t to565(int c) { return rgb555to565(c & 31, c >> 5 & 31, c >> 10 & 31); }
static int bright(int c) { return (int)(w8(c & 31) + w8(c >> 5 & 31) + w8(c >> 10 & 31)) > 48; }

static void bg(uint16_t *d, const uint16_t *col, int n) {
    int cnt = k16(IO + 8 + n * 2), sb = cnt >> 8 & 31, cb = cnt >> 2 & 3, hof = k16(IO + 0x10 + n * 4) & 511, vof = k16(IO + 0x12 + n * 4) & 511, wide = cnt & 0x4000, tall = cnt & 0x8000;
    for (int sy = 0; sy < 160; sy++) for (int sx = 0; sx < 240; sx++) {
        int lx = (sx + hof) & (wide ? 511 : 255), ly = (sy + vof) & (tall ? 511 : 255), tx = lx >> 3, ty = ly >> 3, blk = sb, v;
        if (tx >= 32) { blk++; tx -= 32; }
        if (ty >= 32) { blk += wide ? 2 : 1; ty -= 32; }
        int e = k16(VRAM + blk * 0x800 + (ty * 32 + tx) * 2), px = lx & 7, py = ly & 7;
        if (e & 0x400) px = 7 - px;
        if (e & 0x800) py = 7 - py;
        if (cnt & 0x80) v = k8(VRAM + cb * 0x4000 + (e & 0x3FF) * 64 + py * 8 + px);
        else { int by = k8(VRAM + cb * 0x4000 + (e & 0x3FF) * 32 + py * 4 + (px >> 1)); v = px & 1 ? by >> 4 : by & 15; if (v) v += (e >> 12) * 16; }
        if (v) d[sy * 240 + sx] = col[v] | DRAWN;
    }
}
static void obj(uint16_t *d, const uint16_t *col, int disp, int prio) {
    static const uint8_t SIZES[12][2] = { { 8, 8 }, { 16, 16 }, { 32, 32 }, { 64, 64 }, { 16, 8 }, { 32, 8 }, { 32, 16 }, { 64, 32 }, { 8, 16 }, { 8, 32 }, { 16, 32 }, { 32, 64 } };
    int map1d = disp & 0x40;
    for (int s = 127; s >= 0; s--) {
        int o = OAM + s * 8, a0 = k16(o), a1 = k16(o + 2), a2 = k16(o + 4);
        if ((a0 & 0x300) == 0x200 || a0 >> 14 == 3 || (a2 >> 10 & 3) != prio) continue;
        const uint8_t *sz = SIZES[(a0 >> 14) * 4 + (a1 >> 14)]; int y = a0 & 255, xx = a1 & 511, t0 = a2 & 0x3FF, pal = 16 + (a2 >> 12);
        int hf = !(a0 & 0x100) && (a1 & 0x1000), vf = !(a0 & 0x100) && (a1 & 0x2000), tw = sz[0] >> 3;
        if (y >= 160) y -= 256;
        if (xx >= 240) xx -= 512;
        for (int j = 0; j < sz[1]; j++) for (int i = 0; i < sz[0]; i++) {
            int px = hf ? sz[0] - 1 - i : i, py = vf ? sz[1] - 1 - j : j, X = xx + i, Y = y + j;
            int t = map1d ? t0 + (py >> 3) * tw + (px >> 3) : t0 + (py >> 3) * 32 + (px >> 3);
            int by = k8(VRAM + 0x10000 + (t & 0x3FF) * 32 + (py & 7) * 4 + ((px & 7) >> 1)), v = px & 1 ? by >> 4 : by & 15;
            if (v && X >= 0 && Y >= 0 && X < 240 && Y < 160) d[Y * 240 + X] = col[pal * 16 + v] | DRAWN;
        }
    }
}
static int inkRow(const uint16_t *d, int y) { for (int x = 0; x < 240; x++) { int c = d[y * 240 + x]; if (c & DRAWN && bright(c)) return 1; } return 0; }

static void build(void) {
    uint16_t col[512], *d = malloc(240 * 160 * 2), *best = malloc(240 * 160 * 2); int disp = k16(IO);
    img_free(logo); img_free(half); logo = half = NULL;
    if (!pic) pic = img_new(240, 160, 0);
    if (!d || !best) { free(d); free(best); return; }
    for (int i = 0; i < 512; i++) col[i] = (uint16_t)(k16(PAL + i * 2) & 0x7FFF);
    for (int i = 0; i < 240 * 160; i++) d[i] = col[0];
    for (int p = 3; p >= 0; p--) {
        for (int n = 3; n >= 0; n--) if (disp & 0x100 << n && (k16(IO + 8 + n * 2) & 3) == p) bg(d, col, n);
        if (disp & 0x1000) obj(d, col, disp, p);
    }
    for (int i = 0; i < 240 * 160; i++) pic->px[i] = to565(d[i]);
    /* The logo alone, for the launcher and the Link page's quiet screen. The title has it on the same layer as the copyright and PRESS START, so the layer is drawn on
     * its own over nothing and cut to its first block of ink: from its first row down to the first gap under its 60th. The layer with the least ink that still has 400 */
    int least = 0, bx = 0, by = 0, bw = 0, bh = 0;
    for (int n = 0; n < 4; n++) {
        if (!(disp & 0x100 << n)) continue;
        memset(d, 0, 240 * 160 * 2);
        bg(d, col, n);
        int cnt = 0, x0 = 240, y0 = 160, x1 = -1, y1 = -1, first = -1, stop = 160;
        for (int r = 0; r < 160; r++) { if (inkRow(d, r)) { if (first < 0) first = r; } else if (first >= 0 && r - first >= 60) { stop = r; break; } }
        for (int y = 0; y < stop; y++) for (int x = 0; x < 240; x++) {
            int c = d[y * 240 + x];
            if (!(c & DRAWN) || !bright(c)) continue;
            cnt++;
            if (x < x0) x0 = x;
            if (x > x1) x1 = x;
            if (y < y0) y0 = y;
            if (y > y1) y1 = y;
        }
        if (cnt >= 400 && cnt < 26880 && (!least || cnt < least)) { least = cnt; bx = x0; by = y0; bw = x1 - x0 + 1; bh = y1 - y0 + 1; memcpy(best, d, 240 * 160 * 2); }      /* 26880: seven tenths of the screen */
    }
    if (least) {
        logo = img_new(bw, bh, 1); half = img_new(bw >> 1, bh >> 1, 1);
        for (int y = 0; y < bh; y++) for (int x = 0; x < bw; x++) {
            int c = best[(y + by) * 240 + x + bx], o = y * bw + x;
            logo->px[o] = to565(c); logo->a[o] = bright(c) ? 255 : 0;
        }
        for (int y = 0; y < half->h; y++) for (int x = 0; x < half->w; x++) { int o = y * half->w + x, s = y * 2 * bw + x * 2; half->px[o] = logo->px[s]; half->a[o] = logo->a[s]; }
    }
    free(d); free(best);
}
/* made again when the capture is */
static int ready(void) {
    int st = app_kit_state();
    if (st < 2) return 0;
    if (madeFor != st) {
        k = app_kit();
        if (!k || memcmp(k, "AOSK", 4)) return 0;
        build(); madeFor = st;
    }
    return 1;
}
const Img *kit_pic(void) { return ready() ? pic : NULL; }
const Img *kit_logo(void) { return ready() ? logo : NULL; }
const Img *kit_half(void) { return ready() ? half : NULL; }
