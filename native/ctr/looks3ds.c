/* looks3ds.c - see looks3ds.h. Android's LookRenderer blurs what shines at the picture's own size; here the drawing core sums it up in 8 x 8 squares (wideplanes.inc) and those are blurred, which
 * for light this soft is the same thing, and little work. MOODS, the level and the sums are LookRenderer's, the sparks LookFx's. */
#ifndef LOOKS_HOST
#include <3ds.h>
#else
#include <stdlib.h>
#define linearAlloc malloc
#define GSPGPU_FlushDataCache(a, b)
#endif
#include <math.h>
#include <string.h>
#include "looks3ds.h"
#include "aoswatch.h"

/* ------------------------------------------------------------------ souls and hits */
enum { SPARK, RING, GLOW };
typedef struct { float x, y, vx, vy, age, life, s0, s1, r, g, b, pull; int kind; } P;
static P p[LK_MAX]; static int n; static uint32_t seed = 0x5EED; static LkQuad quads[LK_MAX];
static float rnd(float a, float b) { seed = seed * 1664525u + 1013904223u; return a + (b - a) * (float)(seed >> 16) / 65536.0f; }
static void add(int k, float x, float y, float vx, float vy, float life, float a, float z, float r, float g, float b, float pull) { if (n < LK_MAX) p[n++] = (P){ x, y, vx, vy, 0, life, a, z, r, g, b, pull, k }; }
static void sparks(int many, float x, float y, float fast, float t, float r, float g, float b) {
    for (int i = 0; i < many; i++) { float a = rnd(0, 6.2831853f), v = rnd(.35f, 1) * fast; add(SPARK, x, y, cosf(a) * v, sinf(a) * v - .5f, t * rnd(.6f, 1.2f), rnd(1.6f, 3.4f), .4f, r, g, b, 0); }
}
static void event(int k, float ex, float ey, int v, float sx) {
    static const float SOUL[4][3] = { { 1, .30f, .16f }, { .30f, .62f, 1 }, { 1, .78f, .22f }, { .82f, .86f, 1 } };
    if (k == 1) {                                                       /* the blow lands on the side Soma stands on */
        float d = sx - ex, px = ex + (d < -9 ? -9 : d > 9 ? 9 : d), py = ey - 24;
        sparks(9, px, py, 2.6f, 15, 1, .80f, .42f); add(GLOW, px, py, 0, 0, 7, 15, 9, 1, .72f, .40f, 0); add(RING, px, py, 0, 0, 9, 3, 15, .55f, .50f, .42f, 0);
    } else if (k == 2) { sparks(16, ex, ey - 20, 2.2f, 26, 1, .52f, .20f); add(GLOW, ex, ey - 20, 0, -.2f, 16, 26, 14, .85f, .42f, .20f, 0); add(RING, ex, ey - 20, 0, 0, 17, 5, 36, .60f, .36f, .22f, 0); }
    else if (k == 3) { sparks(9, ex, ey - 26, 2, 16, 1, .20f, .16f); add(GLOW, ex, ey - 24, 0, 0, 12, 24, 16, .75f, .10f, .08f, 0); }
    else if (k == 4) {                                                  /* motes that close in on him, then the soul goes out through him as two rings */
        const float *c = SOUL[v < 0 ? 0 : v > 3 ? 3 : v]; float py = ey - 24;
        for (int i = 0; i < 26; i++) { float a = i * 6.2831853f / 26 + rnd(-.1f, .1f), d = rnd(26, 46), t = rnd(18, 26); add(SPARK, ex + cosf(a) * d, py + sinf(a) * d, -sinf(a) * 1.5f, cosf(a) * 1.5f, t, 2.8f, .8f, c[0], c[1], c[2], .05f); }
        add(RING, ex, py, 0, 0, 16, 46, 5, c[0] * .6f, c[1] * .6f, c[2] * .6f, 0); add(RING, ex, py, 0, 0, 34, 4, 74, c[0] * .8f, c[1] * .8f, c[2] * .8f, 0); add(GLOW, ex, py, 0, 0, 40, 20, 44, c[0] * .8f, c[1] * .8f, c[2] * .8f, 0);
    } else if (k == 5) { add(RING, ex, ey - 24, 0, 0, 13, 7, 27, .34f, .42f, .85f, 0); add(GLOW, ex, ey - 24, 0, 0, 13, 22, 26, .24f, .30f, .70f, 0); }
}
void lk_game(int fx, int gx, int gy) {
    int ev[24][4], many = aw_events(ev, 24), x, y; if (!fx) { n = 0; return; }
    aw_soma(&x, &y); float sx = x + gx, sy = y + gy;
    for (int i = 0; i < many; i++) event(ev[i][0], ev[i][1] + gx, ev[i][2] + gy, ev[i][3], sx);
    int k = 0;
    for (int i = 0; i < n; i++) {
        P q = p[i]; if (++q.age >= q.life) continue;
        if (q.pull > 0) { q.vx = (q.vx + (sx - q.x) * q.pull * .12f) * .96f; q.vy = (q.vy + (sy - 24 - q.y) * q.pull * .12f) * .96f; }
        else if (q.kind == SPARK) { q.vy = (q.vy + .09f) * .97f; q.vx *= .95f; }
        q.x += q.vx; q.y += q.vy; p[k++] = q;
    }
    n = k;
}
static int fill(float ox, float oy) {
    for (int i = 0; i < n; i++) {
        const P *q = &p[i]; LkQuad *o = &quads[i]; float t = q->age / q->life, s = q->s0 + (q->s1 - q->s0) * (q->kind == RING ? 1 - (1 - t) * (1 - t) : t), f = q->kind == GLOW ? (1 - t) * (1 - t) : 1 - t * t, ax = 1, ay = 0, l = s, w = s;
        if (q->kind == SPARK) { float v = sqrtf(q->vx * q->vx + q->vy * q->vy); if (v > .05f) { ax = q->vx / v; ay = q->vy / v; } l = s + v * 1.6f; w = s * .55f; if (w < .8f) w = .8f; }       /* a streak along the way it goes */
        for (int c = 0; c < 4; c++) { float u = (c & 1) * 2 - 1, z = (c >> 1) * 2 - 1; o->x[c] = q->x - ox + ax * l * u - ay * w * z; o->y[c] = q->y - oy + ay * l * u + ax * w * z; }
        o->r = q->r * f; o->g = q->g * f; o->b = q->b * f; o->kind = q->kind;
    }
    return n;
}

/* ------------------------------------------------------------------ the room's light */
static const float MOODS[12][3] = { { .82f, .88f, 1.34f }, { 1.02f, .86f, 1.18f }, { 1.14f, .98f, .84f }, { .92f, .90f, 1.22f }, { 1.12f, .88f, 1.02f }, { .84f, 1.02f, 1.18f }, { 1.08f, .98f, .92f }, { .76f, 1.02f, 1.22f }, { 1.16f, .90f, .90f },
    { .88f, .86f, 1.30f }, { 1.10f, .84f, 1.08f }, { .98f, .82f, 1.26f } };
static Looks out; static uint32_t *tex; static int area = -1, room = -1; static float level = .6f, tint[3] = { 1, 1, 1 }, mean;
static float field[WP_LH][WP_LW][3];                   /* the light, eased from picture to picture */
int lk_init(void) { tex = linearAlloc(LK_LW * LK_LH * 4); if (!tex) return 0; memset(tex, 0, LK_LW * LK_LH * 4); return 1; }
void lk_clear(void) { n = 0; area = room = -1; }
/* one way of a blur over a w x h field of threes; the ends are held */
static void blur1(const float *in, float *o, int w, int h, int along, const float *g, int r) {
    int step = along ? 3 : w * 3, len = along ? w : h, others = along ? h : w, across = along ? w * 3 : 3;
    for (int j = 0; j < others; j++) for (int i = 0; i < len; i++) {
        const float *s = in + j * across; float a = s[i * step] * g[0], b = s[i * step + 1] * g[0], c = s[i * step + 2] * g[0];
        for (int k = 1; k <= r; k++) { const float *u = s + (i - k < 0 ? 0 : i - k) * step, *v = s + (i + k >= len ? len - 1 : i + k) * step; a += (u[0] + v[0]) * g[k]; b += (u[1] + v[1]) * g[k]; c += (u[2] + v[2]) * g[k]; }
        float *d = o + j * across + i * step; d[0] = a; d[1] = b; d[2] = c;
    }
}
static void gauss(float *g, int r, float sigma) { float s = 0; for (int i = 0; i <= r; i++) { g[i] = expf(-i * i / (2 * sigma * sigma)); s += i ? 2 * g[i] : g[i]; } for (int i = 0; i <= r; i++) g[i] /= s; }
static float cap1(float v) { return v > 1 ? 1 : v; }
static void light(const WidePlanes *k, int same) {
    static float a[WP_LH][WP_LW][3], t[WP_LH][WP_LW][3], h[WP_LH / 2][WP_LW / 2][3], h2[WP_LH / 2][WP_LW / 2][3], u[WP_LH / 2][WP_LW / 2][3], g1[4], g2[4], g3[6]; static int made; const int W = WP_LW, H = WP_LH;
    if (!made) { made = 1; gauss(g1, 3, 1.15f); gauss(g2, 3, 1.0f); gauss(g3, 5, 2.0f); }
    const float z = 1.0f / 7905; for (int y = 0; y < H; y++) for (int x = 0; x < W; x++) for (int c = 0; c < 3; c++) a[y][x][c] = k->lit[y][x][c] * z;
    for (int i = 0; i < out.nq; i++) {                                   /* sparks and glows light the room too */
        const LkQuad *q = &quads[i]; if (q->kind == RING) continue;
        int x = (int)((q->x[0] + q->x[3]) / 16), y = (int)((q->y[0] + q->y[3]) / 16); if (x < 0 || y < 0 || x >= W || y >= H) continue;
        float f = q->kind == GLOW ? .10f : .03f; a[y][x][0] += q->r * f; a[y][x][1] += q->g * f; a[y][x][2] += q->b * f;
    }
    blur1(a[0][0], t[0][0], W, H, 1, g1, 3); blur1(t[0][0], a[0][0], W, H, 0, g1, 3);
    for (int y = 0; y < H / 2; y++) for (int x = 0; x < W / 2; x++) for (int c = 0; c < 3; c++) h[y][x][c] = (a[y * 2][x * 2][c] + a[y * 2][x * 2 + 1][c] + a[y * 2 + 1][x * 2][c] + a[y * 2 + 1][x * 2 + 1][c]) * .25f;
    blur1(h[0][0], u[0][0], W / 2, H / 2, 1, g2, 3); blur1(u[0][0], h[0][0], W / 2, H / 2, 0, g2, 3);
    blur1(h[0][0], u[0][0], W / 2, H / 2, 1, g3, 5); blur1(u[0][0], h2[0][0], W / 2, H / 2, 0, g3, 5);
    for (int y = 0; y < H; y++) for (int x = 0; x < W; x++) {
        float e[3], mx = 0; int hx = x >> 1, hy = y >> 1, ox = x & 1 ? (hx + 1 < W / 2 ? hx + 1 : hx) : hx ? hx - 1 : 0, oy = y & 1 ? (hy + 1 < H / 2 ? hy + 1 : hy) : hy ? hy - 1 : 0;
        for (int c = 0; c < 3; c++) {
            float v3 = h[hy][hx][c] * .5625f + (h[hy][ox][c] + h[oy][hx][c]) * .1875f + h[oy][ox][c] * .0625f, v4 = h2[hy][hx][c] * .5625f + (h2[hy][ox][c] + h2[oy][hx][c]) * .1875f + h2[oy][ox][c] * .0625f;
            e[c] = cap1(a[y][x][c] * 8.5f) * .55f + cap1(v3 * 17) * .85f + cap1(v4 * 37.4f) * .9f; if (e[c] > mx) mx = e[c];
        }
        float d = 1 / (1 + 1.5f * mx); for (int c = 0; c < 3; c++) { float w = e[c] * d; field[y][x][c] = same ? field[y][x][c] + (w - field[y][x][c]) * .10f : w; }
    }
}
static uint32_t b8(float v) { int i = (int)(v * 255 + .5f); return (uint32_t)(i < 0 ? 0 : i > 255 ? 255 : i); }
const Looks *lk_frame(const WidePlanes *k, int lt, int depth, int fx) {
    float on = lt == 2 ? 1 : lt ? .55f : 0; int first = area < 0, same = k->area == area && k->room == room; if (!same) { area = k->area; room = k->room; mean = 0; }
    out.nq = fx ? fill(k->x, k->y) : 0; out.q = quads; out.slide = depth ? 1.035f : 1; out.shadow = depth ? .43f : 0; out.lit = lt > 0; out.light = tex; out.glow = .25f * on;
    float m = k->mean / 255.0f, ease = first ? 1 : .08f, want; if (m > mean) mean = m;       /* the brightest the stone has been since coming in, or a fade to black would be lit up again */
    want = .44f / (mean > .05f ? mean : .05f); want = want < .88f ? .88f : want > 1 ? 1 : want; level += (want - level) * ease;
    const float *to = MOODS[area >= 0 && area < 12 ? area : 0];
    for (int c = 0; c < 3; c++) {
        tint[c] += (1 + (to[c] - 1) * .5f - tint[c]) * ease; float a = tint[c] * level;
        float v[3] = { .84f + .10f * tint[c], .86f * a, .5f * (1.12f * a + a + (1 - a) * .42f) };
        for (int i = 0; i < 3; i++) out.amb[i][c] = (1 + (v[i] - 1) * on) * (i == 1 && depth ? .88f : 1);
    }
    if (lt) {
        light(k, same);
        for (int y = 0; y < WP_LH; y++) for (int x = 0; x < WP_LW; x++) { const float *f = field[y][x]; tex[y * LK_LW + x] = b8(f[0] * .75f * on) << 24 | b8(f[1] * .75f * on) << 16 | b8(f[2] * .75f * on) << 8 | 255; }
        for (int y = 0; y < WP_LH; y++) for (int x = WP_LW; x < WP_LW + 2; x++) tex[y * LK_LW + x] = tex[y * LK_LW + WP_LW - 1];
        for (int x = 0; x < WP_LW + 2; x++) tex[WP_LH * LK_LW + x] = tex[(WP_LH - 1) * LK_LW + x];
        GSPGPU_FlushDataCache(tex, LK_LW * LK_LH * 4);
    }
    return &out;
}
