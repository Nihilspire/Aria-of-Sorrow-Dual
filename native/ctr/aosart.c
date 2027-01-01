/* aosart.c - assets/link/mapart.js in C: the map screen's cloth, the four frames and the panel's pull tab. The same steps in the same order, in doubles as the script
 * has them, so the pictures come out the same (tests/ctr/link_parity.py). A change to mapart.js needs making here too.
 * It's slow (a frame is thousands of small dots), so each picture is made once: the last cloth, the last frame and the last tab are kept, nothing else. */
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include "aosart.h"

#define PI 3.141592653589793
static int rnd(double v) { return (int)floor(v + 0.5); }                /* Math.round */
static double maxd(double a, double b) { return a > b ? a : b; }
static double mind(double a, double b) { return a < b ? a : b; }

/* the DS map's own colours: plum rooms, white walls, red saves, orange warps */
const MaCells MA_MAP = { 0xa04080, 0xf80000, 0xf88000 }, MA_DARK = { 0x3c4860, 0x701820, 0x74481c };

/* ---- the frames (Android's 0.24): thin openwork. A pen draws tapering metal wire, lit from the top left, mirrored into the four corners */
#define RW LINK_W
#define RH LINK_H
enum { IVORY, STEEL, PEWTER, IRON, GOLD, WINE, RED, BLUE, YELLOW, SILVER, WEB, INKS };
static const uint32_t INK[INKS * 6 + 2] = {                             /* dark to light; then the dark line round everything, and white */
    0x10160e, 0x2e3624, 0x5c6040, 0x949468, 0xccc898, 0xf8f4d0,  0x081220, 0x1c3050, 0x34507c, 0x5474a4, 0x84a4cc, 0xcce0f4,
    0x101410, 0x30362f, 0x565e55, 0x889086, 0xb8beb2, 0xf0f2ea,  0x0c0c12, 0x24262e, 0x44464f, 0x6c6e78, 0x9c9ea8, 0xd8dae0,
    0x1c0e04, 0x4c2c0c, 0x8c5c1c, 0xc4902c, 0xecc860, 0xfff6c0,  0x14040a, 0x380a16, 0x6c1424, 0xa82438, 0xdc5060, 0xffc0b8,
    0x1c0408, 0x5c0810, 0xa81420, 0xe83830, 0xff8060, 0xffe0c8,  0x040c28, 0x0c2468, 0x1c4cb0, 0x3c88ec, 0x80c4ff, 0xe0f4ff,
    0x1c1004, 0x5c3c08, 0xa87810, 0xe8b828, 0xffe468, 0xfffbd0,  0x0c1018, 0x343c4c, 0x6c7888, 0xa4b0bc, 0xd4dce4, 0xffffff,
    0x060c18, 0x0c1a30, 0x14263f, 0x1c3452, 0x244064, 0x2c4c74,  0x04070c, 0xffffff };
#define OF(ink, tone) (uint8_t)((ink) * 6 + (tone) + 1)                 /* a pixel: its place in INK and one, 0 nothing */
#define OUT OF(INKS, 0)
#define WHITE OF(INKS, 1)
static uint8_t *pen, *tone, *touched; static float *best;               /* the picture; and for the wire being drawn, each pixel's tone, 1 beside it or 2 on it, and how deep in it */
typedef struct { double x, y; } Pt;
static int spots(double x, double y, Pt q[4]) { double X = RW - 1 - x, Y = RH - 1 - y; q[0] = (Pt){ x, y }; q[1] = (Pt){ X, y }; q[2] = (Pt){ x, Y }; q[3] = (Pt){ X, Y }; return 4; }
static void setAll(int x, int y, uint8_t v) { Pt q[4]; spots(x, y, q); for (int i = 0; i < 4; i++) pen[(int)q[i].y * RW + (int)q[i].x] = v; }

/* where a wire runs: a curve through four points, a curl, a straight piece, a strand of a braid, a link seen from its face, one spot. turn: x and y change places */
enum { BEZ, CURL, LINE, BRAID, LINK, SPOT };
typedef struct { int kind, turn; double p[8]; } Path;
static Pt walk(const Path *f, double t) {
    const double *p = f->p; Pt q = { p[0], p[1] };
    switch (f->kind) {
    case BEZ: { double u = 1 - t, a = u * u * u, b = 3 * u * u * t, c = 3 * u * t * t, d = t * t * t; q.x = p[0] * a + p[2] * b + p[4] * c + p[6] * d; q.y = p[1] * a + p[3] * b + p[5] * c + p[7] * d; break; }
    case CURL: { double a = p[3] + p[4] * 2 * PI * t, r = p[2] * (1 - 0.78 * t); q.x = p[0] + cos(a) * r; q.y = p[1] + sin(a) * r; break; }
    case LINE: q.x = p[0] + t * p[2]; break;
    case BRAID: q.x = p[0] + (p[1] + t) * p[2]; q.y = 4.6 + p[3] * 2.7 * sin(PI * t); break;
    case LINK: { double a = t * 2 * PI; q.x = p[0] + cos(a) * p[2] * 0.37; q.y = p[1] + sin(a) * 3.3; break; }
    }
    if (f->turn) { double x = q.x; q.x = q.y; q.y = x; }
    return q;
}
#define PATH(kind, ...) (Path){ kind, 0, { __VA_ARGS__ } }
#define BEZIER(...) PATH(BEZ, __VA_ARGS__)
static Path on(Path f, int turned) { f.turn = turned; return f; }
/* how thick it is on its way: one width, swelling in the middle, tapering, or a leaf widest at p */
typedef struct { enum { EVEN, SWELL, TAPER, SPEAR } kind; double a, b, p; } Wide;
static double wide(const Wide *w, double t) { return w->kind == EVEN ? w->a : w->kind == SWELL ? w->a + (w->b - w->a) * sin(PI * t) : w->kind == TAPER ? w->a + (w->b - w->a) * t : w->a + w->b * (t < w->p ? t / w->p : (1 - t) / (1 - w->p)); }
#define EVEN_(r) (Wide){ EVEN, r, 0, 0 }
#define SWELL_(a, b) (Wide){ SWELL, a, b, 0 }
#define TAPER_(a, b) (Wide){ TAPER, a, b, 0 }
#define SPEAR_(r) (Wide){ SPEAR, 0.3, r, 0.28 }
/* tone, sink and cut: how light it is, how much lighter where it's thick, how strongly it's lit. whole: what it crosses isn't parted by a dark line. n: the steps along it, 0 for 160 */
typedef struct { double tone, sink, cut; int n, whole; } How;
static void wire(Path f, Wide w, int ink, How o) {
    int N = o.n ? o.n : 160; double tn = o.tone > 0 ? o.tone : 2.1, sink = o.sink > 0 ? o.sink : 1.1, cut = o.cut > 0 ? o.cut : 1.8;
    for (int i = 0; i <= N; i++) {
        double t = i / (double)N, r = wide(&w, t), a = r + 1.3, reach = (r + 1.25) * (r + 1.25); if (r <= 0) continue;
        Pt p = walk(&f, t), q[4]; spots(p.x, p.y, q); int beside = !o.whole && t > 0.08 && t < 0.92; double base = tn + (mind(r, 1.9) - 0.9) * sink + 0.7, slope = cut / maxd(r, 0.9);
        for (int k = 0; k < 4; k++) for (int y = (int)floor(q[k].y - a); y <= q[k].y + a; y++) for (int x = (int)floor(q[k].x - a); x <= q[k].x + a; x++) {
            if (x < 0 || y < 0 || x >= RW || y >= RH) continue;
            double dx = x - q[k].x, dy = y - q[k].y, dd = dx * dx + dy * dy; if (dd >= reach) continue;
            float e = (float)(r - sqrt(dd)); int at = y * RW + x;
            if (e > -0.32f) { if (touched[at] != 2 || e > best[at]) { int v = rnd(base - (dx * 0.6 + dy * 0.8) * slope); touched[at] = 2; best[at] = e; tone[at] = (uint8_t)(v < 0 ? 0 : v > 5 ? 5 : v); } }
            else if (beside && e > -1.25f && !touched[at]) touched[at] = 1;
        }
        if (f.kind == SPOT) break;                                       /* every step the same */
    }
    for (int i = 0; i < RW * RH; i++) if (touched[i]) { if (touched[i] == 2) pen[i] = OF(ink, tone[i]); else if (pen[i]) pen[i] = OUT; touched[i] = 0; }
}
static void blob(double x, double y, double r, int ink, double tn, int turned) { wire(on(PATH(SPOT, x, y), turned), EVEN_(r), ink, (How){ .tone = tn, .whole = 1 }); }
/* fills a shape given as points, flat, where nothing is yet */
static void fill(const Pt *p, int n, uint8_t v) {
    double x0 = p[0].x, x1 = x0, y0 = p[0].y, y1 = y0; for (int i = 1; i < n; i++) { x0 = mind(x0, p[i].x); x1 = maxd(x1, p[i].x); y0 = mind(y0, p[i].y); y1 = maxd(y1, p[i].y); }
    for (int y = (int)floor(y0); y <= y1; y++) for (int x = (int)floor(x0); x <= x1; x++) {
        int in = 0; for (int i = 0, j = n - 1; i < n; j = i++) if ((p[i].y > y) != (p[j].y > y) && x < (p[j].x - p[i].x) * (y - p[i].y) / (p[j].y - p[i].y) + p[i].x) in = !in;
        if (!in || x < 0 || y < 0) continue;
        Pt q[4]; spots(x, y, q); for (int i = 0; i < 4; i++) { int at = (int)q[i].y * RW + (int)q[i].x; if (!pen[at]) pen[at] = v; }
    }
}
/* both sides that meet in a corner: t_ 1 for the one down the side; mid, its length to the middle */
#define SIDES for (int t_ = 0; t_ < 2; t_++) for (double mid = ((t_ ? RH : RW) - 1) / 2.0, *o_ = &mid; o_; o_ = NULL)

/* scrollwork: ivory tendrils that run out before the corners, a shell in the middle of each side */
static void dressScroll(void) {
    SIDES {
        const double a = 27, end = mid - 9; const int n = (int)maxd(1, rnd((end - a) / 40)); const double L = (end - a) / n, u = L / 40;
        for (int k = 0; k < n; k++) {
            double s = a + k * L;
            wire(on(BEZIER(s, 8.5, s + 13 * u, -1, s + 24 * u, 1.5, s + L, 8), t_), SWELL_(0.5, 1.5), IVORY, (How){ .tone = 2.4, .sink = 2.4 });
            wire(on(PATH(CURL, s + 25 * u, 8.6, 3.7, -1.9, 1.05), t_), TAPER_(1.35, 0.6), IVORY, (How){ .tone = 2.5, .sink = 2.2 });                       /* its curl, hanging in */
            wire(on(BEZIER(s + 14 * u, 3.6, s + 15 * u, 7, s + 11 * u, 9, s + 8 * u, 11), t_), TAPER_(1.3, 0.35), IVORY, (How){ .tone = 2.7, .sink = 2.4 });       /* a leaf */
            wire(on(BEZIER(s + 30 * u, 4.2, s + 33 * u, 1, s + 37 * u, 1, s + 39 * u, 2.8), t_), TAPER_(1.1, 0.4), IVORY, (How){ .tone = 2.6, .sink = 2.4 });
        }
        wire(on(PATH(CURL, a + 0.5, 5.2, 3.6, 1.4, 1.0), t_), TAPER_(1.3, 0.6), IVORY, (How){ .tone = 2.9, .sink = 2.4 });                                 /* the loose end by the corner */
        wire(on(BEZIER(a - 3, 4, a - 7, 2, a - 10, 4, a - 13, 2.5), t_), TAPER_(0.9, 0.3), IVORY, (How){ .tone = 0 });
        for (int q = -3; q <= 0; q++) { double v = q * 0.42; wire(on(BEZIER(mid + v * 2, 2, mid + sin(v) * 6, 5, mid + sin(v) * 10, 8, mid + sin(v) * 12, 3 + cos(v) * 9.4), t_), TAPER_(0.6, 1.35), IVORY, (How){ .tone = q ? 2.7 : 3.4, .sink = 2, .cut = 2.2 }); }
        wire(on(PATH(CURL, mid - 9.5, 3.8, 2.8, 0.4, -0.95), t_), TAPER_(1.2, 0.6), IVORY, (How){ .tone = 2.8, .sink = 2.4 });
        blob(mid, 2.2, 1.7, IVORY, 3.2, t_);
    }
}
/* braid: two wires wound round each other; in each corner a bat's wings spread round a crescent moon */
static void dressBat(void) {
    SIDES {
        const double a = 29; const int n = (int)maxd(2, rnd((mid - a) / 15)); const double L = (mid - a) / n;                                /* n crossings, the middle one shared with the far half */
        for (int k = 0; k < n; k++) wire(on(PATH(BRAID, a, k, L, k % 2 ? -1 : 1), t_), EVEN_(0.85), STEEL, (How){ .tone = 1.7, .n = 70 });
        for (int k = 0; k < n; k++) wire(on(PATH(BRAID, a, k, L, k % 2 ? 1 : -1), t_), EVEN_(0.95), STEEL, (How){ .tone = 2.9, .n = 70 });
        wire(on(PATH(LINE, 27.5, 4.6, 1.8), t_), EVEN_(2.4), STEEL, (How){ .n = 8 });                                                       /* the collar where the braid leaves the wing */
    }
    static const double RIB[3][4] = { { 42, 9, 24, -4 }, { 37.5, 17.5, 25, 1 }, { 28.5, 26.5, 22, 10 } };
    for (int s = 0; s < 2; s++) {
        Path arm[3]; for (int i = 0; i < 3; i++) arm[i] = BEZIER(5, 5, 12, 3 + i * 3, RIB[i][2], RIB[i][3] + 2, RIB[i][0], RIB[i][1]);
        for (int i = 0; i < 2; i++) {                                                                                                       /* the skin between two fingers, scalloped */
            Pt poly[40], A = walk(&arm[i], 1), B = walk(&arm[i + 1], 1), M = { (A.x + B.x) / 2 - 9, (A.y + B.y) / 2 - 3 }; int m = 0; double t;
            for (t = 0; t <= 1; t += 0.1) poly[m++] = walk(&arm[i], t);
            for (t = 0.1; t < 1; t += 0.1) poly[m++] = (Pt){ A.x * (1 - t) * (1 - t) + 2 * M.x * t * (1 - t) + B.x * t * t, A.y * (1 - t) * (1 - t) + 2 * M.y * t * (1 - t) + B.y * t * t };
            for (t = 1; t >= 0; t -= 0.1) poly[m++] = walk(&arm[i + 1], t);
            if (s) for (int k = 0; k < m; k++) poly[k] = (Pt){ poly[k].y, poly[k].x };
            fill(poly, m, OF(WEB, 5 - i));
        }
        for (int i = 0; i < 3; i++) wire(on(arm[i], s), TAPER_(1.35, 0.4), STEEL, (How){ .tone = 3 - i * 0.2, .sink = 1.6 });
    }
    for (int y = 5; y < 27; y++) for (int x = 5; x < 27; x++) {
        double r = hypot(x - 13.5, y - 13.5), q = hypot(x - 16, y - 16), e = mind(7.2 - r, q - 5.5);
        if (r <= 7.2 && q > 5.5) setAll(x, y, OF(IVORY, e < 0.7 ? 3 : e < 1.7 ? 4 : 5)); else if (r <= 8.3) setAll(x, y, OUT);
    }
    blob(4.6, 4.6, 3.2, STEEL, 2, 0); wire(PATH(SPOT, 4.6, 4.6), EVEN_(1.2), STEEL, (How){ .tone = 1e-9, .whole = 1 });
}
/* pewter: a spike of leaves out of each corner, a beaded rod in the middle of each side */
static void dressPewter(void) {
    static const double LEAF[5][4] = { { 20, 1, 11, 1.7 }, { 18, -1, 10, 1.4 }, { 11, 1, 13, 2.2 }, { 10, -1, 11, 1.7 }, { 4, 1, 13, 2.5 } };
    SIDES {
        wire(on(PATH(LINE, 30, 5, mid - 30), t_), EVEN_(0.42), PEWTER, (How){ .tone = 0.6, .n = 400 });
        wire(on(BEZIER(18, 5, 26, 5.6, 33, 4.6, 42, 5), t_), SPEAR_(1.7), PEWTER, (How){ .tone = 2.2, .cut = 2.3 });
        for (int i = 0; i < 5; i++) { const double *q = LEAF[i]; wire(on(BEZIER(q[0], 5 + q[1] * 0.4, q[0] + q[2] * 0.4, 5 + q[1] * 1.2, q[0] + q[2] * 0.7, 5 + q[1] * 2.6, q[0] + q[2], 5 + q[1] * (q[1] > 0 ? 5.2 : 4)), t_), SPEAR_(q[3]), PEWTER, (How){ .tone = 2.1, .cut = 2.4 }); }
        const double half = mind(34, (mid - 40) * 0.8); const int n = (int)floor(half / 4);
        for (int k = n; k >= 0; k--) blob(mid - k * 4, 5, k % 2 ? 0.9 : 1.1 + 1.15 * (1 - k / (double)(n + 1)), PEWTER, 2.2, t_);
        wire(on(PATH(LINE, mid - half - 5, 5, 5), t_), TAPER_(0.4, 1.1), PEWTER, (How){ .tone = 0 });
        blob(mid, 5, 3.4, PEWTER, 1.6, t_); blob(mid, 5, 1.9, WINE, 2.2, t_);
    }
    wire(BEZIER(4, 4, 10, 10, 15, 13, 23, 23), (Wide){ SPEAR, 0.3, 3.1, 0.35 }, PEWTER, (How){ .tone = 2.1, .cut = 2.6 });
    wire(BEZIER(8, 8, 12, 12, 15, 15, 20, 20), EVEN_(0.4), PEWTER, (How){ .tone = 4, .whole = 1 });
    blob(4.5, 4.5, 3.9, PEWTER, 2.2, 0); blob(4.5, 4.5, 1.9, WINE, 2.4, 0);
}
/* chain: iron links, face and edge by turns, and a soul in each corner */
static void dressChain(void) {
    SIDES {
        const double a = 27; const int n = (int)maxd(3, rnd((mid - a) / 14)); const double L = (mid - a) / n;
        for (int k = 0; k <= n; k++) wire(on(PATH(LINK, a + k * L, 5, L), t_), EVEN_(0.9), IRON, (How){ .tone = 2.5, .cut = 2.3, .whole = 1 });
        for (int k = 0; k < n; k++) wire(on(PATH(LINE, a + (k + 0.5) * L - L * 0.25, 5, L * 0.5), t_), EVEN_(1), IRON, (How){ .tone = 2.8 });
        wire(on(PATH(LINE, 20, 5, 5), t_), EVEN_(1.1), IRON, (How){ .tone = 2.4 });
    }
    /* the four kinds of soul, one to a corner, each burning in an iron ring: red, blue, yellow, ability */
    for (int c = 0; c < 4; c++) for (int y = -13; y <= 13; y++) for (int x = -13; x <= 13; x++) {
        const int S = RED + c, X = (c & 1 ? RW - 14 : 13) + x, Y = (c & 2 ? RH - 14 : 13) + y; const double r = hypot(x, y), lit = -(x * 0.6 + y * 0.8) / 11.5; int v = 0;
        if (r < 11.9 && r > 9.4) { int k = rnd(2.6 + (1.3 - fabs(r - 10.7)) * 0.9 + lit * 1.6); v = OF(IRON, k < 1 ? 1 : k > 5 ? 5 : k); }
        else if (r < 12.9) v = r > 8.4 ? OUT : OF(S, 0);
        const double t = (y + 8) / 13.0, half = t < 0 || t > 1 ? -1 : 5.4 * sqrt(maxd(0, sin(PI * pow(t, 1.7)))), u = fabs(x - sin(t * 5.2) * 1.6 * (1 - t)), core = hypot(x, y - 2.2);
        if (half > 0 && u <= half && r <= 9.2) { int k = rnd(2 + (half - u) * 0.8); v = core < 1.9 ? WHITE : core < 3.3 ? OF(S, 5) : OF(S, k < 2 ? 2 : k > 4 ? 4 : k); }
        if (v) pen[Y * RW + X] = (uint8_t)v;
    }
}

static int at(int x, int y) { return x >= 0 && y >= 0 && x < RW && y < RH && pen[y * RW + x] && pen[y * RW + x] != OUT; }
static Img *frameC; static int frameStyle = -1;
static short spans[RH][4];                                              /* where a row has ink: from and to in its left half, then in its right */
static void makeFrame(int style) {
    static void (*const DRESS[FRAME_N])(void) = { dressChain, dressScroll, dressBat, dressPewter };
    if (!frameC) frameC = img_new(RW, RH, 1);
    frameStyle = style; if (!frameC) return;
    memset(frameC->a, 0, RW * RH);
    pen = calloc(RW * RH, 1); tone = calloc(RW * RH, 1); touched = calloc(RW * RH, 1); best = calloc(RW * RH, sizeof *best);
    if (pen && tone && touched && best) {
        DRESS[style]();
        for (int y = 0; y < RH; y++) for (int x = 0; x < RW; x++) {
            int o = y * RW + x, v = pen[o], a = 255; if (!v) { v = OUT; a = at(x - 1, y) || at(x + 1, y) || at(x, y - 1) || at(x, y + 1) ? 255 : at(x - 1, y - 1) ? 153 : 0; }      /* its edge, and its shadow on the cloth */
            if (a) { frameC->px[o] = rgb565(INK[v - 1]); frameC->a[o] = (uint8_t)a; }
        }
    }
    free(pen); free(tone); free(touched); free(best); pen = tone = touched = NULL; best = NULL;
    /* the middle of the picture is empty: only the ink is gone over at each draw */
    for (int y = 0; y < RH; y++) for (int h = 0; h < 2; h++) {
        int a = h * RW / 2, b = a + RW / 2; const uint8_t *m = frameC->a + y * RW;
        while (a < b && !m[a]) a++;
        while (b > a && !m[b - 1]) b--;
        spans[y][h * 2] = (short)a; spans[y][h * 2 + 1] = (short)b;
    }
}
static int known(int style) { return style < 0 || style >= FRAME_N ? 0 : style; }
void ma_frame_draw(int style) {
    style = known(style); if (style != frameStyle) makeFrame(style);
    for (int y = 0; y < RH; y++) for (int h = 0; h < 4; h += 2) { int a = spans[y][h], n = spans[y][h + 1] - a; if (n > 0) blitSub(frameC, a, y, n, 1, a, y); }
}

/* ---- The cloth: slate blue weave, dark toward the edges, the castle in its eclipse worked into it; and the frame's dark bed on it: burnt away to black at the edge, round at the corners, or a dark strip */
static const struct { double burnt, a; uint8_t c[3]; } BED[FRAME_N] = { { 0, 0.6, { 6, 8, 14 } }, { 15, 0, { 4, 7, 9 } }, { 0, 0.72, { 8, 20, 36 } }, { 9, 0, { 6, 8, 14 } } };
/* the script's own generator: its product is a double, so its last bits are lost there and have to be lost here */
static uint32_t stir(uint32_t s) { volatile double p = s * 1103515245.0; double q = p + 12345.0; return (uint32_t)((uint64_t)q & 0x7fffffff); }
static uint32_t seed;
static double grain(void) { seed = stir(seed); return (seed >> 8 & 255) / 255.0; }
const Img *ma_cloth(int style) {
    static uint16_t px[LINK_W * LINK_H]; static Img cloth = { LINK_W, LINK_H, px, NULL }; static int withSky, bed = -1; const Img *sky = ag_sky(); style = known(style);
    if (bed == style && withSky == (sky != NULL)) return &cloth;
    withSky = sky != NULL; bed = style;
    static double col[LINK_W], lum[LINK_W], shade[LINK_H], wave[LINK_W]; static uint16_t steps[9][33];
    const double burnt = BED[style].burnt; uint32_t ash = 777;
    int s = 1, ox = 0, oy = 0, last = -1; seed = 12345;
    if (sky) {                                                          /* covering the screen in whole pixels, the castle in the middle */
        s = (int)ceil(maxd(LINK_W / (double)sky->w, LINK_H / (double)sky->h)); if (s < 1) s = 1;
        ox = rnd((LINK_W - sky->w * s) / 2.0); oy = rnd((LINK_H - sky->h * s) / 2.0);
    }
    for (int x = 0; x < LINK_W; x++) { col[x] = (grain() - 0.5) * 0.045; lum[x] = 0.42; wave[x] = sin(x * 0.21) * 1.2; }
    for (int e = 0; e < LINK_H; e++) { double v = mind(1, e / 46.0); shade[e] = 0.3 + 0.7 * v * (2 - v); }
    /* every colour it can have: the weave's steps under each depth of the bed (a strip's: none, one, and two where they cross) */
    for (int k = 0; k < 9; k++) for (int i = 0; i < 33; i++) {
        double l = i / 22.0, a = burnt > 0 ? k / 8.0 : k == 0 ? 0 : k == 1 ? BED[style].a : 1 - (1 - BED[style].a) * (1 - BED[style].a), v[3] = { 6 + 88 * l, 16 + 132 * l, 30 + 146 * l }; uint32_t c = 0;
        for (int j = 0; j < 3; j++) c = c << 8 | (uint32_t)rint(mind(255, v[j]) * (1 - a) + BED[style].c[j] * a);
        steps[k][i] = rgb565(c);
    }
    for (int y = 0; y < LINK_H; y++) {
        if (sky && (y - oy) / s != last) {                              /* the picture's rows come s times each */
            last = (y - oy) / s; const uint16_t *p = sky->px + last * sky->w; int was = -1;
            for (int x = 0; x < LINK_W; x++) {
                int sx = (x - ox) / s; if (sx == was) { lum[x] = lum[x - 1]; continue; }
                was = sx; int c = p[sx], r = c >> 11, g = c >> 6 & 31, b = c & 31;
                r = r << 3 | r >> 2; g = g << 3 | g >> 2; b = b << 3 | b >> 2;
                lum[x] = 0.14 + 0.62 * pow((r * 0.3 + g * 0.5 + b * 0.2) / 255, 0.8);
            }
        }
        const int Y = y < LINK_H - 1 - y ? y : LINK_H - 1 - y; const double wy = sin(y * 0.17) * 1.2;
        for (int x = 0; x < LINK_W; x++) {
            const int X = x < LINK_W - 1 - x ? x : LINK_W - 1 - x, e = X < Y ? X : Y; int k = 0;
            double l = lum[x] + (col[x] + (grain() - 0.5) * 0.06);      /* the weave */
            int q = rnd(maxd(0, l * shade[e]) * 22);                    /* a few flat steps, as on the DS */
            if (burnt > 0) {
                ash = stir(ash);
                if (e < burnt + 10 || (X < 34 && Y < 34)) {              /* further in there's none */
                    double in = X < 34 && Y < 34 ? 34 - sqrt((34 - X) * (34 - X) + (34 - Y) * (34 - Y)) : e, a = 1 - maxd(0, mind(1, (in - 5 + ((ash >> 9 & 255) / 255.0 - 0.5) * 5 + wave[x] + wy) / burnt));
                    k = rnd(a * a * (3 - 2 * a) * 8);
                }
            } else k = (X < 10) + (Y < 10);
            px[y * LINK_W + x] = steps[k][q > 32 ? 32 : q];
        }
    }
    return &cloth;
}

/* ---- The pull tab, after the DS Duals' own: brown leather, a gilded double edge, a gold arrow (left: shut, right: open) */
static Img *tabC; static int tabOpen;
static void ink(int x, int y, int w, uint32_t rgb) { uint16_t c = rgb565(rgb); if (y < 0 || y >= tabC->h) return; for (int i = x < 0 ? 0 : x; i < x + w && i < tabC->w; i++) { tabC->px[y * tabC->w + i] = c; tabC->a[y * tabC->w + i] = 255; } }
static int inside(int px, int py, int n) {
    const int w5 = 5; int h = tabC->h; if (px < n || py < n || py >= h - n) return 0;
    int back = n - 1 > 0 ? n - 1 : 0, q = w5 - (w5 < back ? w5 : back); double ax = n + q - px - 0.5, ay = maxd(n + q - py - 0.5, py + 0.5 - (h - n - q));
    return ax <= 0 || ay <= 0 || ax * ax + ay * ay <= q * q;
}
const Img *ma_tab(int w, int h, int open) {
    static const uint32_t LE[8] = { 0x2a140a, 0x44240f, 0x5a3218, 0x6a3c1e, 0x6e4020, 0x5e361a, 0x4a2812, 0x3a1e0e };
    if (tabC && tabC->w == w && tabC->h == h && tabOpen == open) return tabC;
    if (tabC && (tabC->w != w || tabC->h != h)) { img_free(tabC); tabC = NULL; }
    if (!tabC) tabC = img_new(w, h, 1);
    memset(tabC->a, 0, (size_t)w * h); tabOpen = open;
    for (int y = 0; y < h; y++) for (int x = 0; x < w; x++) if (inside(x, y, 0)) { int k = x * 8 / w; ink(x, y, 1, !inside(x, y, 1) ? 0xe2b95a : !inside(x, y, 2) ? 0x2a140a : !inside(x, y, 3) ? 0x9a7428 : LE[k > 7 ? 7 : k]); }
    int cx = (w >> 1) + 1, cy = h >> 1, k = rnd(w / 5.0), d = rnd(h * 0.22); if (k < 3) k = 3;
    for (int j = 0; j < 2; j++) for (int i = -2; i <= 2; i++) ink(cx - (2 - abs(i)), (j ? h - 1 - d : d) + i, 5 - 2 * abs(i), i < 0 ? 0xffe08a : 0xc8962e);
    for (int i = -k; i <= k; i++) { int n = k - abs(i) + 1, x0 = open ? cx - (k >> 1) : cx + (k >> 1) - n + 1; ink(x0 - 1, cy + i, n + 2, 0x2a140a); ink(x0, cy + i, n, i < 0 ? 0xffe08a : i ? 0xc8962e : 0xf0c860); }
    return tabC;
}
