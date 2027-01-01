/* aosgfx.c - assets/link/aosgfx.js in C: the app's small letters, and what the pages read from the player's own ROM. Same names, same order, same rounding; the letters and
 * the enemies' picture table come from the script itself (gen_tables.py). tests/ctr/link_parity.py holds the two pages together. RAM-MAP.md has the addresses. */
#include <stdlib.h>
#include <string.h>
#include <stdio.h>
#include <math.h>
#include "dual3ds.h"
#include "aostables.h"

const AgColors C = { 0x000000, 0x081052, 0x2139b5, 0x3a4a94, 0x182973, 0x9cb5ff, 0x4a63ce, 0xffffff, 0xadb5de, 0xffd64a, 0xe7a521, 0xe73131, 0xff7b84, 0x631029, 0x6bde84, 0x184a39, 0x31529c, 0x29314a, 0x737b94, 0xbdc6de };
const uint32_t AG_SOULC[4] = { 0xff7b84, 0x73b5ff, 0xffd64a, 0xdee6f7 };
const char *const AG_KIND[4] = { "Red", "Blue", "Yellow", "Ability" };
const int AG_SOULS[4] = { 56, 24, 35, 6 };
int ag_ok;
static const uint8_t *rom; static size_t romLen;

enum { R_STR = 0x506B38, R_ENEMY = 0x0E9644, R_AREAS = 0x001990, R_MAP = 0x116650, R_LINES = 0x117DD0, R_SECRETS = 0x1183B0, R_HIDDEN = 0x4F1054,
       R_SKY1 = 0x4F60EC, R_SKY2 = 0x4F7620, R_SKYBLK = 0x50BE38, R_SKYMAP = 0x0E7444, R_SKYPAL = 0x0E5F68 };
static const uint8_t ZERO[256];
static const uint8_t *at(uint32_t off, size_t n) { return off < romLen && n <= romLen - off ? rom + off : n <= sizeof ZERO ? ZERO : NULL; }
static int u16(const uint8_t *b, int o) { return b[o] | b[o + 1] << 8; }
static int s16(const uint8_t *b, int o) { return (int16_t)u16(b, o); }
static uint32_t u32(const uint8_t *b, int o) { return (uint32_t)b[o] | (uint32_t)b[o + 1] << 8 | (uint32_t)b[o + 2] << 16 | (uint32_t)b[o + 3] << 24; }
static uint32_t ptr(uint32_t off) { return u32(at(off, 4), 0) - 0x08000000u; }

/* ---- letters */
static const Glyph *glyph(char ch) { unsigned c = (unsigned char)ch; return c < 128 && GLYPH[c].w ? &GLYPH[c] : NULL; }
int ag_width(const char *s) { int w = 0; for (; *s; s++) { const Glyph *g = glyph(*s); w += (g ? g->w : 3) + 1; } return w ? w - 1 : 0; }
int ag_text(const char *s, int x, int y, uint32_t col, int scale) {
    if (scale < 1) scale = 1;
    uint16_t c = rgb565(col);
    for (; *s; s++) {
        const Glyph *g = glyph(*s);
        if (!g) { x += 4 * scale; continue; }
        for (int r = 0; r < g->n; r++) for (unsigned b = g->rows[r], i = 0; b; b >>= 1, i++) if (b & 1) {
            if (scale == 1) cv_plot(x + (int)i, y + r, c); else rect(x + (int)i * scale, y + r * scale, scale, scale, col);
        }
        x += (g->w + 1) * scale;
    }
    return x;
}
void ag_textR(const char *s, int rx, int y, uint32_t col, int scale) { ag_text(s, rx - ag_width(s) * (scale < 1 ? 1 : scale), y, col, scale); }
void ag_textC(const char *s, float cx, int y, uint32_t col, int scale) { ag_text(s, (int)floorf(cx + .5f) - ag_width(s) * (scale < 1 ? 1 : scale) / 2, y, col, scale); }
const char *ag_fit(const char *s, int w) {
    static char buf[8][192]; static int k;
    char *o = buf[k = (k + 1) & 7];
    size_t n = strlen(s); if (n > 191) n = 191;
    memcpy(o, s, n); o[n] = 0;
    int full = ag_width(o);
    while (n && full > w) { const Glyph *g = glyph(o[--n]); full -= (g ? g->w : 3) + 1; o[n] = 0; }
    return o;
}
int ag_wrap(const char *s, int w, int max, char out[][AG_LINE]) {
    int n = 1; out[0][0] = 0;
    while (*s) {
        while (*s == ' ' || *s == '\n' || *s == '\t') s++;
        if (!*s) break;
        char wd[AG_LINE]; size_t k = 0;
        while (*s && *s != ' ' && *s != '\n' && *s != '\t') { if (k + 1 < sizeof wd) wd[k++] = *s; s++; }
        wd[k] = 0;
        const char *f = ag_fit(wd, w); char *t = out[n - 1]; size_t tl = strlen(t);
        if (tl && (ag_width(t) + 1 + 4 + ag_width(f) > w || tl + 2 + strlen(f) > AG_LINE)) { if (n == max) break; strcpy(out[n++], f); }
        else { if (tl) strcat(t, " "); strcat(t, f); }
    }
    return n;
}

/* ---- the game's text */
#define STRS 0x3D0
static char *strs[STRS];
const char *ag_str(int n) {
    static const char *const KEYS[] = { "B", "A", "L", "R", "Up", "Down" };
    if (n < 0 || n >= STRS || !rom) return "";
    if (strs[n]) return strs[n];
    const uint8_t *b = at(ptr(R_STR + (uint32_t)n * 4), 240); char s[260]; int k = 0, sp = 1;
    for (int i = b[0] == 1 && !b[1] ? 2 : 0; i < 240 && b[i] != 0x0A; i++) {
        int c = b[i];
        if (c >= 11 && c <= 16) { for (const char *q = KEYS[c - 11]; *q; q++) s[k++] = *q; sp = 0; }
        else if (c > 32 && c < 127) { s[k++] = (char)c; sp = 0; }
        else if (!sp) { s[k++] = ' '; sp = 1; }
        if (k > 250) break;
    }
    while (k && s[k - 1] == ' ') k--;
    s[k] = 0;
    return strs[n] = strdup(s);
}
static const short SOUL_NAME[4] = { 0xE3, 0x11B, 0x133, 0x156 }, SOUL_TEXT[4] = { 0x1E4, 0x21C, 0x234, 0x257 };
const char *ag_soul(int kind, int place) { return ag_str(SOUL_NAME[kind & 3] + place - 1); }
const char *ag_item(int id) {
    static char *names[256];
    if (!ag_isSoul(id)) return id >= 1 && id <= 136 ? ag_str(0x5A + id) : "";
    int k = (id - AG_SOUL) & 255;
    if (!names[k]) { const char *s = ag_soul(ag_soulKind(id), ag_soulPlace(id)); names[k] = malloc(strlen(s) + 6); sprintf(names[k], "%s soul", s); }
    return names[k];
}
const char *ag_about(int id) { return ag_isSoul(id) ? ag_str(SOUL_TEXT[ag_soulKind(id) & 3] + ag_soulPlace(id) - 1) : id >= 1 && id <= 136 ? ag_str(0x15B + id) : ""; }
const char *ag_area(int a) { return a >= 0 && a < 12 ? ag_str(0x3B7 + a) : ""; }
const char *ag_bossName(int id) { return id == 0x6E ? "Julius Belmont" : ag_str(0x25D + id); }

/* ---- the castle */
static const uint8_t BOSS[][2] = { { 0x21, 11 }, { 0x36, 10 }, { 0x3C, 15 }, { 0x45, 12 }, { 0x6A, 4 }, { 0x6B, 1 }, { 0x6C, 5 }, { 0x6D, 6 }, { 0x6E, 2 }, { 0x6F, 0 }, { 0x70, 7 } };
static int bossBit(int id) { for (size_t i = 0; i < sizeof BOSS / 2; i++) if (BOSS[i][0] == id) return BOSS[i][1]; return -1; }
static AgWorld *world;
static void addSource(AgWorld *w, int *cap, int soul, int enemy, int item) {
    if (w->nSources == *cap) w->sources = realloc(w->sources, (size_t)(*cap = *cap ? *cap * 2 : 128) * sizeof *w->sources);
    /* kept by soul, and in the order they were found */
    int i = w->nSources++;
    while (i > 0 && w->sources[i - 1].soul > soul) { w->sources[i] = w->sources[i - 1]; i--; }
    w->sources[i] = (AgSource){ (short)soul, (short)enemy, (short)item };
}
const AgWorld *ag_world(void) {
    static const uint8_t ROOMS[12] = { 45, 17, 22, 29, 22, 15, 35, 56, 23, 26, 12, 41 };
    if (world || !ag_ok) return world;
    AgWorld *w = calloc(1, sizeof *w); int cap = 0, icap = 0, base[13], n = 0;
    const uint8_t *m = at(R_MAP, AG_MW * AG_MH * 2), *l = at(R_LINES, 32 * AG_MH);
    memset(w->area, -1, sizeof w->area); memset(w->room, -1, sizeof w->room);
    for (int a = 0; a < 12; a++) { base[a] = n; for (int q = 0; q < ROOMS[a]; q++, n++) { w->rooms[n].id = (short)n; w->rooms[n].a = (uint8_t)a; w->rooms[n].q = (uint8_t)q; } }
    base[12] = w->nRooms = n;
    for (int k = 0; k < AG_MW * AG_MH; k++) {
        int c = u16(m, k * 2), h = k & 1 ? l[k >> 1] & 15 : l[k >> 1] >> 4;
        w->left[k] = h & 3; w->top[k] = (uint8_t)(h >> 2);
        if (c == 0xFFFF) continue;
        w->kind[k] = c & 0x8000 ? 2 : c & 0x4000 ? 3 : 1; w->area[k] = c >> 6 & 15;
        if (k < AG_REALM * AG_MW) w->total++;
        int a = c >> 6 & 15, q = c & 63;
        if (a < 12 && q < ROOMS[a]) { AgRoom *r = &w->rooms[base[a] + q]; w->room[k] = r->id; r->cells = realloc(r->cells, (size_t)(r->nCells + 1) * 2 * sizeof(short)); r->cells[r->nCells * 2] = (short)(k % AG_MW); r->cells[r->nCells * 2 + 1] = (short)(k / AG_MW); r->nCells++; }
    }
    const uint8_t *s = at(R_SECRETS, 64);
    for (int i = 0; i < 32 && s[i * 2] < 0x80; i++) { int sy = (int8_t)s[i * 2 + 1]; w->secrets[i].x = s[i * 2]; w->secrets[i].y = (uint8_t)abs(sy); w->secrets[i].left = sy < 0; w->nSecrets++; }
    s = at(R_HIDDEN, 32);
    for (int i = 0; i < 16 && s[i * 2]; i++) { int k = s[i * 2 + 1] * AG_MW + s[i * 2]; if (k < AG_MW * AG_MH) w->hidden[k] = 1; }
    const uint8_t *t = at(R_ENEMY, AG_FOES * 0x24);
    for (int i = 0; i < AG_FOES; i++) {
        int o = i * 0x24; AgEnemy *e = &w->enemies[i];
        if (t[o + 0x18]) { int id = ag_soulId(t[o + 0x17], t[o + 0x18]); e->drops[e->nDrops++] = (AgDrop){ (short)id, t[o + 0x12], 0 }; addSource(w, &cap, id, i, -1); }
        if (u16(t, o + 8)) e->drops[e->nDrops++] = (AgDrop){ (short)u16(t, o + 8), t[o + 0x15], 1 };
        if (u16(t, o + 10)) e->drops[e->nDrops++] = (AgDrop){ (short)u16(t, o + 10), t[o + 0x16], 2 };
        e->id = (short)i; e->name = ag_bossName(i); e->hp = (uint16_t)u16(t, o + 12); e->xp = (uint16_t)u16(t, o + 16); e->atk = t[o + 0x13]; e->def = t[o + 0x14]; e->boss = bossBit(i) >= 0;
    }
    uint32_t areas = ptr(R_AREAS);
    for (int ri = 0; ri < w->nRooms; ri++) {
        AgRoom *rm = &w->rooms[ri]; const uint8_t *rec = at(ptr(ptr(areas + rm->a * 4u) + rm->q * 4u), 0x24); int p = u16(rec, 0x22);
        uint32_t e = u32(rec, 0x14); if (e <= 0x08000000u) e = 0; else e -= 0x08000000u;
        rm->x = p & 127; rm->y = p >> 7 & 127;
        for (int i = 0; i < 100 && e; i++, e += 12) {
            const uint8_t *b = at(e, 12); if (u16(b, 0) == 0x7FFF) break;
            int x = rm->x + (s16(b, 0) >> 8), y = rm->y + (s16(b, 2) >> 8), ty = b[5], su = b[6], va = u16(b, 8), vb = u16(b, 10), k;
            if (ty == 1 && su < AG_FOES) {
                for (k = 0; k < rm->nEnemies; k++) if (rm->enemies[k] == su) break;
                if (k == rm->nEnemies && k < (int)sizeof rm->enemies) {
                    rm->enemies[rm->nEnemies++] = (uint8_t)su;
                    AgEnemy *en = &w->enemies[su]; en->rooms = realloc(en->rooms, (size_t)(en->nRooms + 1) * sizeof(short)); en->rooms[en->nRooms++] = rm->id;
                }
                int f = bossBit(su);
                for (k = 0; k < w->nBosses; k++) if (w->bosses[k].id == su) break;
                if (f >= 0 && k == w->nBosses && k < 16) w->bosses[w->nBosses++] = (AgBoss){ (short)su, (short)f, (short)x, (short)y, rm->id, rm->a };
            } else if (ty >= 4 && ty <= 6) {
                int id = su == 2 ? vb + 1 : su == 3 ? vb + 33 : su == 4 ? vb + 92 : su >= 5 && su <= 8 ? ag_soulId(su - 5, vb) : 0;
                if (w->nItems == icap) w->items = realloc(w->items, (size_t)(icap = icap ? icap * 2 : 128) * sizeof *w->items);
                w->items[w->nItems] = (AgItem){ (short)id, (short)va, (short)x, (short)y, rm->id, rm->a, ty == 5, ty == 6 };
                if (su >= 5) addSource(w, &cap, id, -1, w->nItems);
                w->nItems++;
            }
        }
    }
    return world = w;
}
int ag_sources(int soul, const AgSource **first) {
    const AgWorld *w = ag_world(); int i = 0, n = 0;
    if (!w) return 0;
    while (i < w->nSources && w->sources[i].soul != soul) i++;
    while (i + n < w->nSources && w->sources[i + n].soul == soul) n++;
    *first = w->sources + i;
    return n;
}

/* The BIOS's LZ77 */
static uint8_t *unlz(uint32_t off, int *len) {
    const uint8_t *h = at(off, 4); int n = h[1] | h[2] << 8 | h[3] << 16, o = 0; size_t p = off + 4;
    if (h[0] != 0x10 || n > 0x20000 || n <= 0) return NULL;
    uint8_t *out = calloc(1, (size_t)n); if (!out) return NULL;
    while (o < n && p < romLen) {
        unsigned f = rom[p++];
        for (int i = 0; i < 8 && o < n; i++, f <<= 1) {
            if (f & 0x80) { if (p + 2 > romLen) break; int c = rom[p] << 8 | rom[p + 1], k = (c >> 12) + 3, d = (c & 0xFFF) + 1; p += 2; while (k-- && o < n) { out[o] = o >= d ? out[o - d] : 0; o++; } }
            else { if (p >= romLen) break; out[o++] = rom[p++]; }
        }
    }
    *len = n;
    return out;
}
/* a GBA colour as the page shows it, in RGB565 */
static uint16_t gba565(int c) { int r = c & 31, g = c >> 5 & 31, b = c >> 10 & 31; return (uint16_t)(r << 11 | (g << 1 | g >> 4) << 5 | b); }

/* ---- enemies. A sheet is only kept while its picture is made; the pictures, 24 of them */
typedef struct { uint8_t *d; const uint8_t *p; int n; } Sheet;
static Sheet sheet(uint32_t off) {
    const uint8_t *h = at(off, 8); Sheet s = { NULL, NULL, 0 };
    if (h[0] == 0) { s.n = 0x200 * h[3]; if (off + 4 + (size_t)s.n <= romLen) s.p = rom + off + 4; else s.n = 0; return s; }
    s.d = unlz(u32(h, 4) - 0x08000000u, &s.n);
    if (s.d) { s.p = s.d + 4; s.n -= 4; }
    return s;
}
#define KEPT 24
static struct { int id; unsigned used; Img *im; } kept[KEPT]; static unsigned useN;
static Img *makeEnemy(int id) {
    static const uint8_t SHAPE[3][4][2] = { { { 8, 8 }, { 16, 16 }, { 32, 32 }, { 64, 64 } }, { { 16, 8 }, { 32, 8 }, { 32, 16 }, { 64, 32 } }, { { 8, 16 }, { 8, 32 }, { 16, 32 }, { 32, 64 } } };
    const uint32_t tiles = FOES[id].tiles; Sheet pg[16]; int np = 0; Img *im = NULL;
    const uint8_t *h = at(tiles, 8); uint32_t first = u32(h, 4) - 0x08000000u;
    if (h[0] != 0 && first > 0 && first < 0x7FFFF0 && at(first, 1)[0] != 0x10) { for (int i = 0; i < h[1] && np < 16; i++) pg[np++] = sheet(ptr(tiles + 4 + 4u * (uint32_t)i)); }
    else pg[np++] = sheet(tiles);
    /* parts reach 128 either side of the middle, and are at most 64 across */
    enum { S = 320, O = 128 };
    uint8_t *has = calloc(S, S); uint16_t *px = malloc(S * S * 2); const uint8_t *pal = at(FOES[id].pal + 4, 0x400);
    int x0 = 999, y0 = 999, x1 = -999, y1 = -999, frames[2] = { FOES[id].frame, 0x24 }, nf = id == 0x6D ? 2 : 1;      /* Balore's eye, a second frame behind the first */
    if (has && px && pal && np) for (int q = 0; q < nf; q++) {
        const uint8_t *f = at(ptr(FOES[id].sprite + 4) + 16u * (uint32_t)frames[q], 16); int n = f[5]; uint32_t list = u32(f, 12) - 0x08000000u;
        for (int i = 0; i < n; i++) {
            const uint8_t *b = at(list + 12u * (uint32_t)i, 12); if ((b[8] & 15) > 2) continue;
            const uint8_t *z = SHAPE[b[8] & 15][b[8] >> 4 & 3]; int sh = FOES[id].one ? 0 : b[9]; if (sh >= np) sh = np - 1;
            const Sheet *d = &pg[sh]; int row = (b[11] + FOES[id].row) * 16, dx = (int8_t)b[0], dy = (int8_t)b[1];
            if (!d->p) continue;
            for (int y = 0; y < z[1]; y++) for (int x = 0; x < z[0]; x++) {
                int X = b[4] + (b[10] & 2 ? z[0] - 1 - x : x), Y = b[5] + (b[10] & 1 ? z[1] - 1 - y : y), o = ((Y >> 3) * 16 + (X >> 3)) * 32 + (Y & 7) * 4 + ((X & 7) >> 1), v = o < d->n ? d->p[o] : 0;
                v = X & 1 ? v >> 4 : v & 15; if (!v) continue;
                int k = (dy + y + O) * S + dx + x + O; if (has[k]) continue;
                int c = (row + v) * 2; has[k] = 1; px[k] = gba565(c + 1 < 0x400 ? u16(pal, c) : 0);
                if (dx + x < x0) x0 = dx + x;
                if (dx + x > x1) x1 = dx + x;
                if (dy + y < y0) y0 = dy + y;
                if (dy + y > y1) y1 = dy + y;
            }
        }
    }
    if (x1 >= x0) {
        im = img_new(x1 - x0 + 1, y1 - y0 + 1, 1);
        for (int y = 0; y < im->h; y++) for (int x = 0; x < im->w; x++) { int k = (y + y0 + O) * S + x + x0 + O; if (has[k]) { im->px[y * im->w + x] = px[k]; im->a[y * im->w + x] = 255; } }
    }
    free(has); free(px);
    for (int i = 0; i < np; i++) free(pg[i].d);
    return im;
}
const Img *ag_enemy(int id) {
    if (!ag_ok || id < 0 || id >= AG_FOES) return NULL;
    int at0 = 0;
    for (int i = 0; i < KEPT; i++) {
        if (kept[i].used && kept[i].id == id) { kept[i].used = ++useN; return kept[i].im; }
        if (kept[i].used < kept[at0].used) at0 = i;
    }
    img_free(kept[at0].im);
    kept[at0].id = id; kept[at0].used = ++useN; kept[at0].im = makeEnemy(id);
    return kept[at0].im;
}

const Img *ag_sky(void) {
    static Img *sky; static int tried;
    if (tried || !ag_ok) return sky;
    tried = 1;
    int n1, n2, nb; uint8_t *t1 = unlz(R_SKY1, &n1), *t2 = unlz(R_SKY2, &n2), *blk = unlz(R_SKYBLK, &nb); const uint8_t *pal = at(R_SKYPAL, 0x200), *map = at(R_SKYMAP, 80);
    if (t1 && t2 && blk && pal) {
        sky = img_new(240, 160, 0);
        for (int ty = 0; ty < 20; ty++) for (int tx = 0; tx < 30; tx++) {
            int n = u16(map, ((ty >> 2) * 8 + (tx >> 2)) * 2) & 0x3FFF, eo = 4 + (n - 1) * 32 + ((ty & 3) * 4 + (tx & 3)) * 2, en = n && eo + 1 < nb ? u16(blk, eo) : 0, t = en & 0x3FF; const uint8_t *s = t < 256 ? t1 : t2; int sn = t < 256 ? n1 : n2;
            for (int py = 0; py < 8; py++) for (int px = 0; px < 8; px++) {
                int sx = en & 0x400 ? 7 - px : px, sy = en & 0x800 ? 7 - py : py, o = 4 + (t & 255) * 32 + sy * 4 + (sx >> 1), q = o < sn ? s[o] : 0, v = sx & 1 ? q >> 4 : q & 15;
                sky->px[(ty * 8 + py) * 240 + tx * 8 + px] = gba565(u16(pal, ((en >> 12) * 16 + v) * 2 & 0x1FF));
            }
        }
    }
    free(t1); free(t2); free(blk);
    return sky;
}

int ag_init(const uint8_t *r, size_t len) {
    rom = r; romLen = len; ag_ok = 0;
    if (!r || len < 0x800000) return 0;
    ag_ok = !strcmp(ag_str(0x5B), "Potion") && !strcmp(ag_str(0x25D + 0x6B), "Death");
    return ag_ok;
}
