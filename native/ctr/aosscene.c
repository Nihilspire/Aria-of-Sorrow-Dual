/* aosscene.c - assets/menu/scene.js in C: a total eclipse over a castle on its crag, clouds drifting between the two, bats now and then, pines along the foot; and the launcher's
 * top screen made of it. Drawn from scratch, nothing from the game. The numbers are the script's, with its rounding (doubles, Math.round), so the pixels are too.
 * The still layers and the clouds are made once a size and box (about 170,000 pixels of pow and exp for the two screens: a moment at the first launcher), a byte a pixel. */
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include "aosmenu_int.h"

/* 0-31 each; the numbers a pixel holds */
enum { P_SKY = 1, P_STAR = 11, P_SUN = 14, P_CLOUD = 16, P_CASTLE = 19, P_WINDOW = 23, P_BAT = 26 };
static const uint8_t PALETTE[SCENE_COLORS][3] = { { 0, 0, 0 },
    { 31, 31, 28 }, { 31, 28, 19 }, { 30, 21, 15 }, { 25, 13, 15 }, { 18, 9, 17 }, { 12, 6, 16 }, { 8, 4, 13 }, { 5, 3, 11 }, { 2, 2, 8 }, { 1, 1, 5 },      /* the sky, from the corona out */
    { 12, 13, 20 }, { 20, 21, 27 }, { 30, 30, 31 },                     /* stars */
    { 1, 1, 4 }, { 4, 2, 7 },                                           /* the moon before the sun, and its edge */
    { 7, 4, 13 }, { 11, 6, 15 }, { 16, 9, 16 },                         /* clouds */
    { 3, 3, 9 }, { 2, 2, 7 }, { 1, 1, 5 }, { 0, 0, 3 },                 /* far towers, near ones, the crag, the pines */
    { 31, 25, 9 }, { 26, 16, 5 }, { 14, 8, 5 }, { 1, 1, 4 } };          /* windows; bats */

void scene_lut(uint16_t *lut, uint32_t over, unsigned alpha) {
    for (int i = 0; i < SCENE_COLORS; i++) lut[i] = rgb565(mix(w8(PALETTE[i][0]) << 16 | w8(PALETTE[i][1]) << 8 | w8(PALETTE[i][2]), over, alpha));
}

static double bay(int x, int y) { static const uint8_t B[16] = { 0, 8, 2, 10, 12, 4, 14, 6, 3, 11, 1, 9, 15, 7, 13, 5 }; return B[(y & 3) * 4 + (x & 3)] / 16.0; }
/* the script's product goes past 53 bits, so it's rounded as a double before it's cut to 32 */
static double hash(int x, int y) {
    int32_t h = (int32_t)(uint32_t)((int64_t)x * 374761393 + (int64_t)y * 668265263);
    h = (int32_t)(uint32_t)(int64_t)((double)(int32_t)((uint32_t)h ^ (uint32_t)h >> 13) * 1274126177.0);
    return ((uint32_t)h ^ (uint32_t)h >> 16) / 4294967296.0;
}
static double noise(double x, double y) {
    int i = (int)floor(x), j = (int)floor(y); double f = x - i, g = y - j; f = f * f * (3 - 2 * f); g = g * g * (3 - 2 * g);
    return (hash(i, j) * (1 - f) + hash(i + 1, j) * f) * (1 - g) + (hash(i, j + 1) * (1 - f) + hash(i + 1, j + 1) * f) * g;
}
static int jround(double v) { return (int)floor(v + 0.5); }
static double dmin(double a, double b) { return a < b ? a : b; }
static double dmax(double a, double b) { return a > b ? a : b; }

/* the castle, in hundredths of its height: shade, x, half its width, its wall's height, its roof's top (0: battlements) */
static const int8_t PARTS[14][5] = {
    { 0, -34, 5, 44, 62 }, { 0, 30, 6, 50, 70 }, { 0, 10, 6, 66, 90 }, { 0, -13, 5, 58, 78 },
    { 1, 0, 7, 70, 100 }, { 1, -22, 13, 34, 0 }, { 1, 20, 15, 38, 0 }, { 1, -45, 6, 30, 48 }, { 1, 43, 7, 34, 54 }, { 1, -27, 4, 46, 64 }, { 1, 22, 4, 48, 66 },
    { 1, 0, 30, 24, 0 }, { 1, 54, 4, 20, 32 }, { 1, -56, 4, 18, 28 } };
static const int8_t LIT[15][2] = { { 0, 62 }, { 0, 52 }, { 1, 40 }, { -27, 40 }, { 22, 42 }, { 22, 34 }, { -45, 24 }, { 43, 28 }, { -14, 27 }, { 12, 28 }, { 30, 44 }, { -34, 38 }, { 10, 60 }, { -20, 16 }, { 18, 14 } };

static void column(Scene *s, int x, double top, int to, int c) {
    if (x < 0 || x >= s->W) return;
    int y = jround(top); if (y < 0) y = 0;
    if (to > s->H) to = s->H;
    for (; y < to; y++) s->front[y * s->W + x] = (uint8_t)c;
}
static void build(Scene *s) {
    const int W = s->W, H = s->H; const Box *box = &s->box;
    int r = s->r = jround(dmax(14, (box->w < box->h ? box->w : box->h) * 0.25)), mx = s->mx = jround(box->x + box->w / 2.0), my = s->my = jround(box->y + r * 1.5 + dmax(0, box->h - 2 * r) * 0.08);
    double u = s->u = dmax(30, dmin(dmin(box->h * 0.62, box->w * 0.80), 110));        /* the castle's height, then its foot */
    int base = s->base = (int)dmin(H - 10, jround(box->y + box->h - dmax(8, box->h * 0.13))), cx = s->cx = mx + jround(u * 0.04);
    memset(s->front, 0, (size_t)W * H);
    for (int q = 0; q < 14; q++) {
        const int8_t *p = PARTS[q]; int hw = jround(p[2] * u / 100), x0 = jround(cx + p[1] * u / 100), wall = jround(p[3] * u / 100), c = P_CASTLE + p[0]; if (hw < 1) hw = 1;
        for (int i = -hw; i <= hw; i++) column(s, x0 + i, base - wall - (p[4] ? 0 : (i + hw) % 4 < 2 ? 2 : 0), base + 3, c);
        if (!p[4]) continue;
        int roof = jround((p[4] - p[3]) * u / 100), rw = hw + 1;       /* a roof wider than its wall by a pixel, drawn in to a thin spire */
        for (int i = -rw; i <= rw; i++) column(s, x0 + i, base - wall - dmax(1, roof * pow(1 - abs(i) / (rw + 0.6), 1.7)), base - wall + 1, c);
    }
    for (int x = 0; x < W; x++) {
        double d = abs(x - cx) / u, h = d < 0.62 ? 0 : (d - 0.62) * u * 0.75;                                   /* how high the ground stands at x */
        column(s, x, base + dmin(H - 6 - base > 0 ? H - 6 - base : 0, h) + (noise(x / 7.0, 5) - 0.5) * 5 * dmin(1, dmax(0, d - 0.5) * 3), H, P_CASTLE + 2);
        int best = H - 4;                                               /* the pines along the foot */
        for (int k = x / 9 - 1; k <= x / 9 + 1; k++) {
            int tx = k * 9 + (int)floor(hash(k, 77) * 8), th = 7 + (int)floor(hash(k, 31) * dmin(12, H * 0.05)), a = abs(x - tx), top = H - 3 - th + a * 3 + (a & 1);
            if (a < th / 3.0 && top < best) best = top;
        }
        column(s, x, best, H, P_CASTLE + 3);
    }
    double far = dmax(60, hypot(W, H) * 0.62), bead = dmax(2, r * 0.11), bead2 = dmax(3, r * 0.2);
    s->nStars = 0;
    for (int y = 0; y < H; y++) for (int x = 0; x < W; x++) {
        double dx = x + 0.5 - mx, dy = y + 0.5 - my, d = hypot(dx, dy); int c, star = d > r * 2.6 && hash(x, y) > 0.9965 ? P_STAR + (int)(hash(y, x) * 3) : 0;
        if (star == P_STAR + 2 && s->nStars < 400) { s->stars[s->nStars].x = (short)x; s->stars[s->nStars++].y = (short)y; }     /* also one behind the castle: the twinkling goes by a star's place in the list */
        if (s->front[y * W + x]) continue;                             /* never seen */
        if (d < r) c = P_SUN + (d > r - 1.3);
        else if (star) c = star;
        else {
            /* the corona: bright at the rim, drawn out into streamers, then the dusk round it */
            double ax = dx / d, ay = dy / d, away = (d - r) / r, ray = noise(ax * 5 + 20, ay * 5 + 20) * 0.6 + noise(ax * 13 + 40, ay * 13 + 40) * 0.4;
            double t = dmin(8.999, pow((d - r) / far, 0.60) * 10.5 + (0.55 - ray) * 3.2 * dmin(1, away * 3) * exp(-away * 0.8)); t = dmax(d < r + 1.6 ? 0 : 0.4, t);
            int k = (int)t; double g = t - k;
            c = P_SKY + (g > 0.6 && bay(x, y) < (g - 0.6) * 2.5 ? k + 1 : k);
        }
        double bd = hypot(x + 0.5 - (mx + r * 0.72), y + 0.5 - (my - r * 0.70));                                /* the last of the sun, a bead on the rim */
        if (bd < bead) c = P_SKY; else if (bd < bead2) c = P_SKY + 1;
        s->back[y * W + x] = (uint8_t)c;
    }
    for (int i = 0; i < 15; i++) { s->win[i].x = (short)jround(cx + LIT[i][0] * u / 100); s->win[i].y = (short)jround(base - LIT[i][1] * u / 100); s->win[i].h = u > 70 ? 3 : 2; }
    /* the clouds: two strips twice the screen's width, their ends meeting */
    for (int n = 0; n < 2; n++) {
        const int CW = s->cloud[n].w, CH = s->cloud[n].h; uint8_t *px = s->cloud[n].px;
        memset(px, 0, (size_t)CW * CH);
        for (int y = 0; y < CH; y++) for (int x = 0; x < CW; x++) {
            double edge = dmin(1, (x < CW - 1 - x ? x : CW - 1 - x) / 40.0), mid = 1 - fabs(y - CH * 0.55) / (CH * 0.55);
            double v = noise(x / 34.0 + n * 50, y / 6.0 + n * 9) * 0.65 + noise(x / 11.0 + n * 20, y / 3.0) * 0.35, q = v * mid * edge;
            if (q > 0.40 || (q > 0.36 && bay(x, y) < 0.5)) px[y * CW + x] = (uint8_t)(P_CLOUD + (q > 0.52 ? 2 : q > 0.45 ? 1 : 0));
        }
        s->cloud[n].y = jround(my + (n ? r * 0.25 : -r * 0.45) - CH / 2.0); s->cloud[n].v = n ? 5 : 9;           /* v: ticks a pixel */
    }
}

/* n pixels of a layer over a line, the clear ones left. Most of a layer is clear: four at a time */
static void over(uint8_t *d, const uint8_t *s, int n) {
    while (n >= 4) {
        uint32_t v; memcpy(&v, s, 4);
        if (v) for (int i = 0; i < 4; i++) if (s[i]) d[i] = s[i];
        d += 4; s += 4; n -= 4;
    }
    for (; n > 0; n--, d++, s++) if (*s) *d = *s;
}
static void dot(const Scene *s, uint16_t *out, int x, int y, uint16_t c) { if (x >= 0 && y >= 0 && x < s->W && y < s->H) out[y * s->W + x] = c; }

void scene_draw(Scene *s, int W, int H, const Box *box, uint16_t *out, int t, const uint16_t *lut) {
    if (s->W != W || s->H != H) {
        free(s->back); free(s->front); free(s->stars); free(s->cloud[0].px); free(s->cloud[1].px);
        memset(s, 0, sizeof *s); s->W = W; s->H = H;
        s->back = malloc((size_t)W * H); s->front = malloc((size_t)W * H); s->stars = malloc(400 * sizeof *s->stars);
        for (int n = 0; n < 2; n++) { s->cloud[n].w = W * 2 < 256 ? 256 : W * 2; s->cloud[n].h = n ? 26 : 18; s->cloud[n].px = malloc((size_t)s->cloud[n].w * s->cloud[n].h); }
    }
    if (!s->back || !s->front || !s->stars || !s->cloud[0].px || !s->cloud[1].px) { s->W = 0; memset(out, 0, (size_t)W * H * 2); return; }      /* no memory: a black screen under the menu */
    if (memcmp(&s->box, box, sizeof *box)) { s->box = *box; build(s); }
    t &= ~1;
    /* a star that's dimmed this moment is changed in the layer itself, so the clouds and the castle still pass before it */
    int beat = t / 14 % 9;
    for (int i = 0; i < s->nStars; i++) if ((beat + i * 5) % 9 == 0) s->back[s->stars[i].y * W + s->stars[i].x] = P_STAR;
    int off[2] = { t / s->cloud[0].v % s->cloud[0].w, t / s->cloud[1].v % s->cloud[1].w };
    for (int y = 0; y < H; y++) {
        uint8_t line[400]; uint16_t *o = out + y * W;
        memcpy(line, s->back + y * W, (size_t)W);
        for (int n = 0; n < 2; n++) {
            int cy = y - s->cloud[n].y, first = s->cloud[n].w - off[n]; if (cy < 0 || cy >= s->cloud[n].h) continue;
            const uint8_t *c = s->cloud[n].px + cy * s->cloud[n].w; if (first > W) first = W;
            over(line, c + off[n], first); over(line + first, c, W - first);
        }
        over(line, s->front + y * W, W);
        for (int x = 0; x < W; x++) o[x] = lut[line[x]];
    }
    for (int i = 0; i < s->nStars; i++) if ((beat + i * 5) % 9 == 0 && !s->front[s->stars[i].y * W + s->stars[i].x]) s->back[s->stars[i].y * W + s->stars[i].x] = P_STAR + 2;
    for (int i = 0; i < 15; i++) {
        uint16_t c = lut[P_WINDOW + (hash(t / 10 * 13 + i * 7, i) > 0.93 ? 2 : hash(i, 5) > 0.5 ? 1 : 0)];
        for (int j = 0; j < s->win[i].h; j++) dot(s, out, s->win[i].x, s->win[i].y + j, c);
    }
    /* a flight of bats every 24 s, from the castle across the sun */
    static const uint8_t WINGS[2][5] = { { 0x41, 0x63, 0x3E, 0x1C, 0x08 }, { 0x00, 0x1C, 0x3E, 0x6B, 0x41 } };
    for (int i = 0, at = t % 480, dir = t / 480 & 1 ? -1 : 1; i < 5; i++) {
        int a = at - i * 11 - 20; if (a < 0 || a > 260) continue;
        int x = jround(s->cx + dir * (a * 0.7 - s->r * 0.9)), y = jround(s->my + s->r * 0.45 - a * 0.28 + sin(a / 9.0 + i * 2) * 4 + i * 3);
        const uint8_t *w = WINGS[(t / 4 + i) & 1];
        for (int j = 0; j < 5; j++) for (int q = 0; q < 7; q++) if (w[j] >> q & 1) dot(s, out, x + q, y + j, lut[P_BAT]);
    }
}

/* ------------------------------------------------------------------ the launcher's top screen: the scene with the game's logo at its middle, the name in letters before there's one */
#define TW 400
#define TH 240
void menu_top(uint16_t *fb, int tick) {
    static Scene scene; static uint16_t lut[SCENE_COLORS]; static const Box box = { 4, 4, TW - 8, TH - 8 }; const Img *lg = kit_logo();
    if (!lut[1]) scene_lut(lut, 0, 0);
    scene_draw(&scene, TW, TH, &box, fb, tick, lut);
    cv_target(fb, TW, TH);
    /* on the black of the sun, over the castle's spires. The logo at its own size: at twice it, it hides one or the other */
    int w = lg ? lg->w : ag_width(LOGO_NAME) * 2, h = lg ? lg->h : 7 * 2, y = 74 - h / 2, x = (TW - w) / 2;
    if (lg) blit(lg, x, y);
    else {                                                              /* its ends lie on the bright of the corona, so it has an edge all round */
        for (int i = 0; i < 9; i++) if (i != 4) ag_text(LOGO_NAME, x + (i % 3 - 1) * 2, y + (i / 3 - 1) * 2, C.navy, 2);
        ag_text(LOGO_NAME, x, y, C.yellow, 2);
    }
    ag_textC("D U A L", TW / 2 + 1, y + h + 5, C.navy, 1); ag_textC("D U A L", TW / 2, y + h + 4, C.cyan, 1);
}