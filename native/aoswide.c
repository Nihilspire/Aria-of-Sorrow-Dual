/* aoswide.c - WIDE: Aria of Sorrow at 284 x 160 (16:9) instead of 240 x 160.
 *
 * Nothing in the game changes. mGBA calls wide_line() for every scanline, just before it draws its own 240 pixels, and
 * this file draws the same line a second time, wider, from the same registers, tiles, sprites and colours. What lies
 * past the GBA's screen comes from the game's own room maps (block maps in the ROM, the unpacked block table in work RAM),
 * because the tile map in video memory only holds what the 240 pixels need.
 *
 * The view stays inside the room: near a room's end the picture stops where the room does (S below), as the game's own
 * camera does. A room only one screen (256 px) wide is centred between stone borders. The HUD (BG0) keeps to the picture's
 * corner. Screens that aren't a room (titles, menus, the map) are left at 240 x 160.
 *
 * "wide_check": the middle of the wide line is drawn by this file too, so it can be compared with mGBA's own picture
 * (drive.c "wcheck", tests/wide). RAM addresses: RAM-MAP.md. */
#include <stdint.h>
#include <string.h>
#include <stdlib.h>
#include "aoswide.h"

#define EW(a) (ew + ((a) & 0x3FFFF))
static inline unsigned r16(const uint8_t *p) { return p[0] | p[1] << 8; }
static inline uint32_t r32(const uint8_t *p) { return p[0] | p[1] << 8 | p[2] << 16 | (uint32_t)p[3] << 24; }

static int wide_w = 0;                  /* the width asked for; 0 = off */
static uint16_t out[160 * WIDE_MAX];
static int frame_ok, lines_ok, out_ok, hud_spread, name_l, name_r, plate_r;
static int dbg_mis, dbg_n, dbg_same;             /* block map against video memory, entries that differ / looked at */

typedef struct {
  int world;                           /* drawn from the room's block map */
  int x0, y0;                          /* world position of screen pixel 0,0 */
  int s;                               /* this layer's shift: column c shows screen x = c - e + s */
  int bw, bh;                          /* the layer's size in 32 px blocks */
  int lim;                             /* the columns of it that are meant to be seen */
  int loop;                            /* goes on past its own end (skies, clouds): it repeats */
  const uint8_t *map, *tab;            /* its block map (ROM; ids from 1, 0x4000 = mirrored, 0x8000 = upside down) and the block table */
} Lay;
static Lay lay[4];
static int main_s, room_w, main_n;
static struct { int x[4], sh[4]; } hist[4];   /* the layer positions of the last frames, to match a scroll register to */
static int hist_n;

/* ---- LOOKS (0.5): what each layer is to the room, so light and depth can treat it by what it stands for */
#define MG 8                             /* columns drawn past each side of the picture, for the wall's shift */
#define LOOK_PLANE (160 * (WIDE_MAX + 2 * MG))
#define PAD V3_X                         /* the line buffers' index of column 0 */
#define LINE (WIDE_MAX + 2 * PAD)
static int look_on, mg, play_n, role[4], look_x, look_y, look_area, look_room, look_n, look_box, look_sea, look3, room_h; static long look_sum;
static uint8_t fdist[LINE], wdist[LINE], wat[LINE];               /* how far under a floor's top, under the water's surface; this line's water */
enum { R_NONE, R_FAR, R_WALL, R_PLAY, R_FRONT, R_VEIL };          /* skies; the wall behind; the layer Soma stands on; in front of him; mist and water over the room */
static int role3[4], rigid3, back3;
static uint16_t look_px[3 * LOOK_PLANE]; static uint8_t look_cl[3 * LOOK_PLANE];
static uint8_t coll[512 * 16 + 64]; static uint32_t coll_at;      /* the room's solidity, unpacked: 16 cells a block */
static uint8_t frn[LINE];                            /* this line's pixels of the play layer that stand in front: solid cells, ledges, slopes */
static uint32_t und[LINE];                           /* the play layer with those taken out and the wall drawn on a little behind them */

static void unpack_coll(const uint8_t *rom, uint32_t a) {
  if (a == coll_at) return;
  coll_at = a; memset(coll, 0, sizeof coll);
  if (a < 0x08000000 || a >= 0x08800000 - 8) return;
  const uint8_t *p = rom + (a - 0x08000000), *end = rom + 0x800000; if (p[0] != 0x10) return;
  unsigned n = p[1] | p[2] << 8 | p[3] << 16, o = 0; static uint8_t b[512 * 16 + 64]; if (n > sizeof b) n = sizeof b;
  for (p += 4; o < n && p < end;) {
    unsigned f = *p++;
    for (int k = 0; k < 8 && o < n && p + 2 <= end; k++, f <<= 1) {
      if (!(f & 0x80)) { b[o++] = *p++; continue; }
      unsigned v = p[0] << 8 | p[1], d = (v & 0xFFF) + 1, l = (v >> 12) + 3; p += 2;
      if (d > o) return;
      while (l-- && o < n) { b[o] = b[o - d]; o++; }
    }
  }
  if (o > 4) memcpy(coll, b + 4, o - 4);
}

void wide_set(int w) { if (w > WIDE_MAX) w = WIDE_MAX; if (w && w < 240) w = 240; wide_w = w & ~1; if (!w) out_ok = 0; }
int wide_get(void) { return wide_w; }
const uint16_t *wide_frame(int *w) { if (!wide_w || !out_ok) return NULL; *w = wide_w; return out; }
void wide_debug(int *o) { o[0] = dbg_mis; o[1] = dbg_n; o[2] = main_s; o[3] = room_w; o[4] = main_n; o[5] = lay[1].s; o[6] = lay[2].s; o[7] = lay[3].s; }

static int near512(int reg, int want) { int d = (reg - want) & 511; if (d > 255) d -= 512; return want + d; }
static int clampi(int v, int a, int b) { return v < a ? a : v > b ? b : v; }
static int rnd16(uint32_t v) { return (int)(int32_t)(v + 0x8000) >> 16; }

/* The tile map entry of the layer's cell tx, ty (8 px cells). A block is 4 x 4 entries. */
static unsigned entry(const Lay *L, int tx, int ty) {
  if (tx < 0 || ty < 0 || tx >= L->bw * 4 || ty >= L->bh * 4) return 0;
  unsigned b = r16(L->map + ((ty >> 2) * L->bw + (tx >> 2)) * 2), k = b & 0x3FFF;
  if (!k || k > 510) return 0;
  int ix = tx & 3, iy = ty & 3;
  if (b & 0x4000) ix = 3 - ix;
  if (b & 0x8000) iy = 3 - iy;
  return r16(L->tab + (k - 1) * 32 + (iy * 4 + ix) * 2) ^ (b >> 14 & 1) << 10 ^ (b >> 15) << 11;
}
/* Does this point of the room stand in front of the wall? Bits of a cell's code: 1 stone to stand on, 2 a ceiling, 4 a slope's high side is
 * the right (floors) or the left (ceilings), 8 water; the top bits its shape: 0x40 a slope of one cell, 0x80 0xA0 of two, 0xC0-0xF0 of four. */
static int cell_raw(const Lay *L, int wx, int wy) {
  int bx = wx >> 5, by = wy >> 5;
  if (wx < 0 || wy < 0 || bx >= L->bw || by >= L->bh) return 0;
  unsigned b = r16(L->map + (by * L->bw + bx) * 2), k = b & 0x3FFF;
  if (!k || k > 510) return 0;
  int x = wx & 31, y = wy & 31;
  if (b & 0x4000) x = 31 - x;
  if (b & 0x8000) y = 31 - y;
  unsigned s = coll[(k - 1) * 16 + (y >> 3) * 4 + (x >> 3)];
  if (!(s & 1)) return (s & 3) != 0;
  if (s < 0x40) return 1;
  int n = s < 0x80 ? 1 : s < 0xC0 ? 2 : 4, at = n == 1 ? 0 : n == 2 ? s >> 5 & 1 : s >> 4 & 3, ceil = s >> 1 & 1, right = ceil ? !(s & 4) : (s & 4) != 0;
  x &= 7; y &= 7; if (right) x = 7 - x;                                  /* now the high (thick) side is the left */
  if (ceil) at = n - 1 - at;
  int h = (n * 8 - at * 8 - x + n - 1) / n;                              /* 8 at the high end down to 1 */
  return ceil ? y < h : y >= 8 - h;
}
/* The same, with the pockets left open inside the ground filled (nothing fits in 8 px). Worked out once a cell and kept for the room; a block that changes is done again. */
static int slope_at(const Lay *L, int wx, int wy) {
  int bx = wx >> 5, by = wy >> 5; if (wx < 0 || wy < 0 || bx >= L->bw || by >= L->bh) return 0;
  unsigned b = r16(L->map + (by * L->bw + bx) * 2), k = b & 0x3FFF; if (!k || k > 510) return 0;
  int x = wx & 31, y = wy & 31; if (b & 0x4000) x = 31 - x; if (b & 0x8000) y = 31 - y;
  unsigned s = coll[(k - 1) * 16 + (y >> 3) * 4 + (x >> 3)]; return s >= 0x40 && (s & 1) && cell_raw(L, wx, wy);
}
static uint64_t *cell_mask; static uint16_t *cell_of; static int cell_w, cell_h; static const uint8_t *cell_map; static uint32_t cell_coll;
static uint64_t cell_bits(const Lay *L, int tx, int ty) {
  int cw = L->bw * 4, ch = L->bh * 4;
  if (tx < 0 || ty < 0 || tx >= cw || ty >= ch) return 0;
  if (cell_map != L->map || cell_coll != coll_at || cell_w != cw || cell_h != ch) {
    free(cell_mask); free(cell_of); cell_mask = malloc((size_t)cw * ch * 8); cell_of = malloc((size_t)cw * ch * 2);
    if (!cell_mask || !cell_of) { free(cell_mask); free(cell_of); cell_mask = NULL; cell_of = NULL; cell_map = NULL; return 0; }
    memset(cell_of, 0xFF, (size_t)cw * ch * 2); cell_map = L->map; cell_coll = coll_at; cell_w = cw; cell_h = ch;
  }
  int i = ty * cw + tx; uint16_t b = r16(L->map + ((ty >> 2) * L->bw + (tx >> 2)) * 2);
  if (cell_of[i] != b || b == 0xFFFF) {
    uint64_t m = 0;
    for (int y = 0; y < 8; y++) for (int x = 0; x < 8; x++) {
      int px = tx * 8 + x, py = ty * 8 + y, f = cell_raw(L, px, py);
      for (int d = 1; d < 9 && !f; d++) f = (cell_raw(L, px, py - d) && cell_raw(L, px, py + 9 - d)) || (cell_raw(L, px - d, py) && cell_raw(L, px + 9 - d, py));
      for (int d = 1; d < 3 && !f; d++) f = slope_at(L, px, py + d) || slope_at(L, px, py - d);   /* the art's outline runs a little past the slope (0.6) */
      if (f) m |= 1ull << (y * 8 + x);
    }
    cell_mask[i] = m; cell_of[i] = b;
  }
  return cell_mask[i];
}
static int cell_front(const Lay *L, int wx, int wy) { return cell_bits(L, wx >> 3, wy >> 3) >> ((wy & 7) * 8 + (wx & 7)) & 1; }
/* Water (0.6): the solidity's bit 8 where the cell is open there */
static int cell_water(const Lay *L, int wx, int wy) {
  int bx = wx >> 5, by = wy >> 5; if (wx < 0 || wy < 0 || bx >= L->bw || by >= L->bh) return 0;
  unsigned b = r16(L->map + (by * L->bw + bx) * 2), k = b & 0x3FFF; if (!k || k > 510) return 0;
  int x = wx & 31, y = wy & 31; if (b & 0x4000) x = 31 - x; if (b & 0x8000) y = 31 - y;
  unsigned s = coll[(k - 1) * 16 + (y >> 3) * 4 + (x >> 3)]; return s & 8 && !((s & 1) && cell_raw(L, wx, wy));
}
/* The sea in the sky (0.6): the rooms that look out on one, the layer it is in, and the row of that layer it begins at. Read off the pictures (RAM-MAP.md). */
static const struct { uint8_t area, room, bg; int16_t row; } SEA[] = { {0, 0, 3, 169}, {0, 2, 3, 169}, {0, 8, 3, 169}, {0, 25, 3, 169} };
/* Does this 8 x 8 cell of the layer hold anything? */
static int cell_full(const WideSrc *g, const Lay *L, int n, int tx, int ty) {
  const uint8_t *t = g->vram + (r16(g->io + 8 + n * 2) >> 2 & 3) * 0x4000 + (entry(L, tx, ty) & 1023) * 32;
  for (int i = 0; i < 32; i++) if (t[i]) return 1;
  return 0;
}
/* What is seen in this 8 x 8 cell of the room, its layers laid over each other as the game has them (the HUD's left out)? 0 nothing, -1 something drawn, else one plain
 * colour: its number in the palette, not the colour, which a fade changes. A layer that isn't the room's own cells is read as video memory has it now. */
static int cell_seen(const WideSrc *g, int tx, int ty) {
  unsigned dc = r16(g->io);
  for (int p = 0; p < 4; p++) for (int n = 1; n < 4; n++) { const Lay *L = &lay[n]; unsigned c = r16(g->io + 8 + n * 2), en;
    if (!(dc >> (8 + n) & 1) || (int)(c & 3) != p) continue;
    if ((dc & 7) == 1 && n >= 2) return -1;                                  /* a turning picture */
    if (L->world) { if (tx >= L->bw * 4 || ty >= L->bh * 4) continue; en = entry(L, tx, ty); }
    else {
      int x = (L->x0 >> 3) + tx, y = (L->y0 >> 3) + ty - (lay[main_n].y0 >> 3), sc = (c >> 8 & 31) + (c >> 14 & 1 ? x >> 5 & 1 : 0) + (c >> 15 ? (y >> 5 & 1) << (c >> 14 & 1) : 0);
      if (sc > 31) return -1;
      en = r16(g->vram + sc * 0x800 + ((y & 31) * 32 + (x & 31)) * 2);
    }
    int big = c >> 7 & 1, sz = big ? 64 : 32, i = 1; uint32_t at = (c >> 2 & 3) * 0x4000 + (en & 1023) * sz; if (at + sz > 0x10000) return -1;
    const uint8_t *t = g->vram + at;
    if (!big && t[0] >> 4 != (t[0] & 15)) return -1;
    while (i < sz && t[i] == t[0]) i++;
    if (i < sz) return -1;
    if (t[0]) return big ? t[0] : (int)(en >> 12) * 16 + (t[0] & 15);
  }
  return 0;
}
/* 0.25: is the hidden strip (columns 30 and 31) nothing but plain colour, beside a wall in column 29, in more than half the rows where either holds something? The tiles
 * are there, solid black, so the test for bare ones passes them by, and a black strip stood between the wall and the border (tests/wide_strip.py). */
static int plain_edge(const WideSrc *g, int from, int to) {
  int plain = 0, drawn = 0;
  for (int ty = from; ty < to; ty++) {
    int a = cell_seen(g, 30, ty), b = cell_seen(g, 31, ty), w = cell_seen(g, 29, ty), strip = a < 0 || b < 0, wall = w && w != a;
    drawn += strip || wall; plain += wall && !strip;
  }
  return plain >= 8 && plain * 2 > drawn;
}
/* In a one-screen room the game never shows the last 16 px (its camera stays at 0), and in a few rooms the wall was not
 * drawn there. True when a layer stops at column 29 in 8 rows or more (the opening shaft: 20), or nothing is drawn in
 * those two columns at all: the room then counts as 240 wide. Looked at again when the room changes. */
static int blank_edge(const WideSrc *g, const uint8_t *ew) {
  static uint32_t key[4]; static int ans, settled;
  uint32_t k[4]; for (int n = 0; n < 4; n++) k[n] = lay[n].world ? (uint32_t)(lay[n].map - g->rom) * 31 + lay[n].bh * 7 : r32(EW(0x02000088));
  /* the room's records are there before its tiles are: looked at anew until it has been in play (sub-state 1) for 8 frames */
  if (memcmp(k, key, sizeof k) || EW(0x02000064)[0] != 1) settled = 0; else if (settled >= 8) return ans; else settled++;
  memcpy(key, k, sizeof k); int any = 0; ans = 0;
  for (int n = 0; n < 4; n++) { const Lay *L = &lay[n]; int stops = 0;
    if (!L->world || L->bw < 8 || !(r16(g->io) >> (8 + n) & 1)) continue;
    for (int ty = 0; ty < L->bh * 4; ty++) {
      if (cell_full(g, L, n, 30, ty) || cell_full(g, L, n, 31, ty)) any = 1;
      else if (L->bw == 8 && cell_full(g, L, n, 29, ty)) stops++;
    }
    if (stops >= 8) ans = 1;
  }
  if ((r16(g->io) & 0x407) == 0x401) any = 1;                               /* a turning sky (mode 1's BG2) fills them (0.2: 11/35, 11/39) */
  if (!any || plain_edge(g, 6, lay[main_n].bh * 4 - 6)) ans = 1;
  return ans;
}

/* The save rooms' stone (0.11): the game turns 23 of its colours from orange to teal and back every 3 frames, and with LOOKS' light on top the whole hall blinks.
 * With LOOKS on, a colour here that goes back and forth between two values, 4 frames or less at a time, is shown as the middle of the two; as soon as it does anything
 * else (a fade, a flash) it is the game's own again. These rooms only: elsewhere the same trick is torches and running water. The list: every room where all 23 do it
 * (RAM-MAP.md). The game's own palette isn't touched. */
static const uint8_t SAVES[][2] = { {0, 14}, {0, 31}, {0, 36}, {1, 14}, {2, 12}, {3, 21}, {3, 22}, {4, 20}, {5, 11}, {5, 12}, {6, 15}, {6, 31}, {7, 39}, {7, 41}, {7, 48}, {8, 21}, {9, 22}, {11, 1}, {11, 18}, {11, 30} };
static struct { uint16_t now, was, mid; uint8_t run, back; } calm[256]; static int calm_n, calm_at = -1, calm_too;   /* calm_too, dull_too: for the 3DS's looks */
static void calm_look(const WideSrc *g) {
  const uint8_t *ew = g->ewram; int at = EW(0x0200009E)[0] << 8 | EW(0x0200009F)[0], in = 0; calm_n = 0;
  for (unsigned i = 0; i < sizeof SAVES / sizeof *SAVES; i++) in |= at == (SAVES[i][0] << 8 | SAVES[i][1]);
  if (!in || (!look_on && !calm_too) || g->check) { calm_at = -1; return; }
  if (at != calm_at) { memset(calm, 0, sizeof calm); calm_at = at; for (int i = 0; i < 256; i++) calm[i].now = calm[i].was = g->pal[i]; }
  for (int i = 0; i < 256; i++) {
    unsigned v = g->pal[i];
    if (v == calm[i].now) { if (calm[i].run < 5) calm[i].run++; if (calm[i].run > 4) calm[i].back = 0; }
    else {
      if (v == calm[i].was && calm[i].run <= 4) { if (calm[i].back < 3) calm[i].back++; } else calm[i].back = 0;
      calm[i].was = calm[i].now; calm[i].now = v; calm[i].run = 1;
      unsigned a = calm[i].now, b = calm[i].was; calm[i].mid = ((a & 31) + (b & 31)) >> 1 | ((a >> 5 & 31) + (b >> 5 & 31)) >> 1 << 5 | ((a >> 10 & 31) + (b >> 10 & 31)) >> 1 << 10;
    }
    calm_n += calm[i].back > 2;
  }
}
/* the line's source with those colours in it */
static const WideSrc *calmed(const WideSrc *g) {
  static WideSrc s; static uint16_t pal[512]; if (!calm_n || g->check) return g;
  s = *g; memcpy(pal, g->pal, sizeof pal); s.pal = pal;
  for (int i = 0; i < 256; i++) if (calm[i].back > 2 && pal[i] == calm[i].now) pal[i] = calm[i].mid;
  return &s;
}

#define LIVE(n) (0x0200A094 + ((n) - 1) * 0x1C)   /* BG1-3 as the game scrolls them: size record, x, y (16.16), .., +14 limits w, h, +18 how it scrolls */
/* Once a frame, at line 0: is this a room, where is the camera, how far may the view move. */
static void setup(const WideSrc *g) {
  const uint8_t *ew = g->ewram, *io = g->io;
  frame_ok = 0; lines_ok = 0; dbg_mis = dbg_n = 0; mg = 0;
  int e = (wide_w - 240) / 2;
  unsigned dc = r16(io);
  if ((dc & 7) > 1 || !wide_w) return;                                      /* mode 1: a few rooms, with a turning BG2 */
  if (EW(0x02000010)[0] != 4) return;                                       /* not in play */
  hist_n = (hist_n + 1) & 3;
  for (int n = 0; n < 4; n++) {
    const uint8_t *l = EW(LIVE(n ? n : 1));
    hist[hist_n].x[n] = n ? (int32_t)r32(l + 4) >> 16 : 0; hist[hist_n].sh[n] = 0;
  }
  /* the layer the room is: BG1, but in the one room where BG1 is fog. (A layer a room doesn't have keeps the last room's record.) */
  main_n = 1; if (EW(LIVE(1))[0x18] > 1) for (int n = 2; n < 4; n++) if (EW(LIVE(n))[0x18] == 1) { main_n = n; break; }
  for (int n = 0; n < 4; n++) {
    const uint8_t *l = EW(LIVE(n ? n : 1)); Lay *L = &lay[n];
    unsigned io_cnt = r16(io + 8 + n * 2);
    int hofs = r16(io + 0x10 + n * 4) & 511, vofs = r16(io + 0x12 + n * 4) & 511;
    memset(L, 0, sizeof *L);
    if ((dc & 7) == 1 && n >= 2) continue;
    L->x0 = hofs; L->y0 = vofs;
    /* the part of BGxCNT that says where the picture is; priority and mosaic may move. A 256-colour layer is 512 px wide and
     * whole in video memory: it is drawn from there */
    if (!n || (io_cnt & 0xFF8C) != ((0x1Cu + n) << 8 | 8)) continue;
    uint32_t meta = r32(l);
    if (meta < 0x08000000 || meta >= 0x08800000 - 16 || (meta & 3)) continue;
    const uint8_t *m = g->rom + (meta - 0x08000000); uint32_t map = r32(m + 12);
    int bw = m[0] * 8, bh = m[1] * 8;
    if (bw < 8 || bh < 8 || map < 0x08000000 || map + bw * bh * 2 > 0x08800000) continue;
    int k, xs = hist[hist_n].x[n];
    for (k = 0; k < 4; k++) { int j = (hist_n - k) & 3; if ((hist[j].x[n] & 511) == hofs) { xs = hist[j].x[n]; break; } }
    L->x0 = near512(hofs, xs);
    L->y0 = near512(vofs, (int32_t)r32(l + 8) >> 16);
    L->bw = bw; L->bh = bh; L->lim = bw * 32; L->map = g->rom + (map - 0x08000000); L->tab = EW(0x0200A108); L->world = 1;
    L->loop = L->x0 < -40 || L->x0 + 240 > bw * 32 + 40;
  }
  Lay *M = &lay[main_n];
  if (!M->world && !((dc & 7) == 1 && main_n == 2)) return;
  if (!M->world) { M->bw = 8; M->x0 = clampi((int32_t)r32(EW(LIVE(2)) + 4) >> 16, -32, 32); }   /* the turning picture is the room */
  else {                                                                    /* a menu drawn over a room: what video memory shows isn't the room's */
    int same = 0, all = 0;
    for (int ty = 1; ty < 20; ty += 2) for (int tx = 0; tx < 30; tx += 2) {
      int cx = (M->x0 >> 3) + tx, cy = (M->y0 >> 3) + ty;
      all++; same += entry(M, cx, cy) == r16(g->vram + (0x1C + main_n) * 0x800 + ((cy & 31) * 32 + (cx & 31)) * 2);
    }
    dbg_same = same; if (same * 2 < all) return;
  }
  room_w = r16(EW(LIVE(main_n)) + 0x14);
  if (room_w < 256 || room_w > M->bw * 32) room_w = M->bw * 32;
  if (room_w == 256 && blank_edge(g, ew)) room_w = 240;
  int left = room_w >= wide_w ? clampi(M->x0 - e, 0, room_w - wide_w) : (room_w - wide_w) / 2;
  if (room_w < wide_w && abs(M->x0) > 32) return;                          /* a narrow room whose camera is somewhere else */
  main_s = left - (M->x0 - e);
  if (abs(main_s) > e + 16) return;                                        /* the camera is outside the room: a scene */
  for (int n = 0; n < 4; n++) {
    Lay *L = &lay[n];
    L->s = main_s;
    if (!n || n == main_n || room_w < wide_w || g->check) continue;
    const uint8_t *l = EW(LIVE(n)); int kind = l[0x18], lw = r16(l + 0x14), rt;
    if (kind == 1) continue;                                                /* moves with the room */
    /* the others: 2 = at half the pace, 0 = still, the rest so that both reach their ends together */
    rt = kind == 2 ? 0x8000 : !kind || lw <= 240 || room_w <= 240 ? 0 : (int)(((int64_t)(lw - 240) << 16) / (room_w - 240));
    if (rt > 0x10000) rt = 0x10000;
    /* a slower layer's block map can be wider than the game ever scrolls to (its limit, lw): past that lie placeholders, a green block by the door of 1/6 (0.9) */
    if (L->world && !L->loop && lw >= wide_w && lw < L->lim) L->lim = lw;
    int w = L->lim, f = L->x0 + (int)(((int64_t)main_s * rt) >> 16);
    if (L->world && !L->loop) { if (w >= wide_w) f = clampi(f, e, w - wide_w + e); else f = w / 2 - 120; }
    L->s = f - L->x0;
  }
  /* the HUD alone on BG0 (its frame in rows 0-4, columns 0-12; the rest empty): it keeps to the picture's corner. A scene's box or a message stays by the room */
  hud_spread = !g->check && !(dc & 0xE000);
  for (int ty = 0; ty < 5 && hud_spread; ty++) for (int tx = 14; tx < 30; tx++) if (r16(g->vram + 0xE000 + (ty * 32 + tx) * 2)) { hud_spread = 0; break; }
  if (!r16(g->vram + 0xE000)) hud_spread = 0;
  /* a soul's plate beside it (0.22): the HUD stays where it is and the plate goes to the right corner. Before, both went by the room, 22 px in, until it was gone */
  plate_r = 0; if (!g->check && !(dc & 0xE000)) { int l = wide_plate(g->vram + 0xE000); if (l) { hud_spread = 1; plate_r = 240 - l * 8; } }
  /* the names (0.4): an item's box from column 0, an enemy's up to column 29, both in rows 18-20 with nothing over them. They keep to the picture's
   * bottom corners, or they slide where the view stops at a room's end. The soul's box and talks fill the row: they stay by the room */
  name_l = name_r = 0;
  if (!g->check && !(dc & 0xE000)) {
    const uint8_t *m = g->vram + 0xE000; int l = 0, r = 0, n = 0, over = 0;
    for (int tx = 0; tx < 30; tx++) { over |= r16(m + (17 * 32 + tx) * 2); n += r16(m + (19 * 32 + tx) * 2) != 0; }
    while (l < 30 && r16(m + (19 * 32 + l) * 2)) l++;
    while (r < 30 - l && r16(m + (19 * 32 + 29 - r) * 2)) r++;
    if (!over && l < 30 && l + r == n) { name_l = l * 8; name_r = r * 8; }
  }
  frame_ok = 1;
  mg = look_on ? MG : 0; look3 = 0;
  if (mg) {
    int mk = EW(LIVE(main_n))[0x18], pr[4]; for (int n = 0; n < 4; n++) pr[n] = r16(io + 8 + n * 2) & 3;
#define ROOMY(n) (lay[n].world && ((n) == main_n || EW(LIVE(n))[0x18] == 1 || EW(LIVE(n))[0x18] == mk))
    play_n = main_n;                                                       /* the ground is in this layer in every room, whatever its place in the order */
    for (int n = 0; n < 4; n++) {
      if (!n) role[n] = lay[n].world ? R_VEIL : R_NONE;
      else if (n == play_n) role[n] = lay[n].world ? R_PLAY : R_FRONT;
      else if (n < 3 && ROOMY(n)) role[n] = pr[n] < pr[play_n] || (pr[n] == pr[play_n] && n < play_n) ? R_FRONT : R_WALL;
      else role[n] = pr[n] < pr[play_n] || (pr[n] == pr[play_n] && n < play_n) ? R_VEIL : R_FAR;
    }
    if (lay[play_n].world) { uint32_t meta = r32(EW(LIVE(play_n))); unpack_coll(g->rom, r32(g->rom + (meta - 0x08000000) + 8)); }
    look_x = M->x0 - e + main_s; look_y = M->y0; look_area = EW(0x0200009E)[0]; look_room = EW(0x0200009F)[0]; look_sum = look_n = 0;
    look_box = !hud_spread; look_sea = -1; room_h = lay[play_n].bh * 32;
    for (unsigned i = 0; i < sizeof SEA / sizeof *SEA; i++) if (SEA[i].area == look_area && SEA[i].room == look_room) look_sea = SEA[i].row - lay[SEA[i].bg].y0;
    memset(fdist, 0, sizeof fdist); memset(wdist, 0, sizeof wdist);
    look3 = look_on > 1 && lay[play_n].world;
    /* 3D (0.19): BG3 where it moves with the room is a wall like any other, seen through the holes of the one before it (rigid3); and 10/5's ship, which has a way of
     * scrolling to itself (31) that is the room's own, is what one stands on there */
    memcpy(role3, role, sizeof role3); rigid3 = role[3] == R_FAR && lay[3].world && !lay[3].loop && EW(LIVE(3))[0x18] == 1; back3 = 0;
    if (role[2] == R_FAR && lay[2].world && EW(LIVE(2))[0x18] == 31) role3[2] = R_WALL;
  }
}

/* The standard border (0.3), the same everywhere: beside rooms narrower than the picture here, round the whole picture in GameView. After the DS
 * Castlevania Duals' STONE (por-dual wide_border, style 1): a gold line against the picture, then dark stone; here laid in blocks. No game art. */
uint32_t wide_stone(int d, int x, int y) {
  static const uint32_t line[4] = { 0x4A3414, 0x8E6A2C, 0x8E6A2C, 0x2A1C0C };
  if (d >= 0 && d < 4) return line[d];
  int gy = y + 0x4000, row = gy >> 4, v = gy & 15, gx = x + 0x4000 + (row & 1) * 12, col = gx / 24, u = gx % 24;
  uint32_t h = (uint32_t)(row * 73856093) ^ (uint32_t)(col * 19349663); h ^= h >> 13; h *= 0x5BD1E995u; h ^= h >> 15;
  uint32_t n = (uint32_t)(gx * 374761393) ^ (uint32_t)(gy * 668265263); n ^= n >> 13; n *= 0x5BD1E995u; n ^= n >> 15;
  int l = 36 + (int)(h % 9) - 4 + (int)(n % 5) - 2;                          /* the block's own tone, a little grain */
  if (v == 15 || u == 23) l = 14;                                           /* the joints */
  else if (v == 0 || u == 0) l += 11;                                       /* lit from the top left */
  else if (v == 14 || u == 22) l -= 9;
  else if (n % 37 == 0) l -= 8;                                             /* a chip */
  return (uint32_t)(l + 1) << 16 | (uint32_t)l << 8 | (uint32_t)(l + 5);
}

static inline unsigned c565(unsigned v) { return (v & 0x1F) << 11 | (v & 0x3E0) << 1 | (v & 0x7C00) >> 10; }
/* mGBA's own sums, so the middle comes out the same to the bit */
static unsigned mix(int wa, unsigned ca, int wb, unsigned cb) {
  unsigned a = (ca & 0xF81F) | (ca & 0x7C0) << 16, b = (cb & 0xF81F) | (cb & 0x7C0) << 16, c = (a * wa + b * wb) / 16;
  if (c & 0x08000000) c = (c & ~0x0FC00000) | 0x07C00000;
  if (c & 0x0020) c = (c & ~0x003F) | 0x001F;
  if (c & 0x10000) c = (c & ~0x1F800) | 0xF800;
  return (c & 0xF81F) | ((c >> 16) & 0x07C0);
}
static unsigned lighter(unsigned c, int y) {
  unsigned a = c & 0x1F, o = (a + ((0x1F - a) * y) / 16) & 0x1F;
  a = c & 0x7C0; o |= (a + ((0x7C0 - a) * y) / 16) & 0x7C0;
  a = c & 0xF800; return o | ((a + ((0xF800 - a) * y) / 16) & 0xF800);
}
static unsigned darker(unsigned c, int y) {
  unsigned a = c & 0x1F, o = (a - (a * y) / 16) & 0x1F;
  a = c & 0x7C0; o |= (a - (a * y) / 16) & 0x7C0;
  a = c & 0xF800; return o | ((a - (a * y) / 16) & 0xF800);
}

#define SOLID 0x10000u
static int thin_play;                    /* the ground's own layer is see-through on this line: it is water, and the stone is in the wall's layer (0.6) */
static uint8_t frs[LINE];                /* solid, whatever is drawn there */
static int lo_c, hi_c;                   /* the columns to draw, lo_c to hi_c - 1 */
static uint32_t bgl[4][LINE], obl[LINE];   /* index: column + PAD. a layer's colour | SOLID; sprites: + priority << 20, semi << 24, HP number << 25, gives no light << 26, a lamp on the wall << 27 */
static uint8_t objw[LINE];

static unsigned vram_entry(const uint8_t *vr, unsigned cnt, int wx, int wy) {
  int size = cnt >> 14, tx = wx >> 3, ty = wy >> 3;
  unsigned base = (cnt >> 8 & 31) * 0x800, sc = 0;
  if (size & 1) sc += tx >> 5 & 1;
  if (size & 2) sc += (ty >> 5 & 1) * (size == 3 ? 2 : 1);
  return r16(vr + ((base + sc * 0x800 + (ty & 31) * 64 + (tx & 31) * 2) & 0xFFFF));
}
static inline unsigned tile_px(const uint8_t *vr, const uint16_t *pal, unsigned cnt, unsigned en, int wx, int wy) {
  int px = wx & 7, py = wy & 7; unsigned cb = (cnt >> 2 & 3) * 0x4000;
  if (en & 0x400) px = 7 - px;
  if (en & 0x800) py = 7 - py;
  if (cnt & 0x80) { unsigned a = cb + (en & 1023) * 64 + py * 8 + px; if (a >= 0x10000) return 0; unsigned v = vr[a]; return v ? c565(pal[v]) | SOLID : 0; }
  unsigned a = cb + (en & 1023) * 32 + py * 4 + (px >> 1); if (a >= 0x10000) return 0;
  unsigned v = vr[a] >> ((px & 1) * 4) & 15;
  return v ? c565(pal[(en >> 12) * 16 + v]) | SOLID : 0;
}

static void draw_bg(const WideSrc *g, int n, int y, int e) {
  const uint8_t *vr = g->vram; unsigned cnt = r16(g->io + 8 + n * 2); Lay *L = &lay[n];
  int hofs = r16(g->io + 0x10 + n * 4) & 511, vofs = r16(g->io + 0x12 + n * 4) & 511;
  unsigned mos = cnt & 0x40 ? r16(g->io + 0x4C) : 0; int mh = (mos & 15) + 1, mv = (mos >> 4 & 15) + 1;
  int yy = y - y % mv, x0 = near512(hofs, L->x0), y0 = near512(vofs, L->y0);
  uint32_t *o = bgl[n] + PAD; int fr = mg && n == play_n && L->world, in = y >= 0 && y < 160;
  int loop = L->loop || (L->world && (x0 < 0 || x0 + 240 > L->bw * 32) && n != main_n);      /* a sky that waves line by line goes round too */
  int hud = n == 0 && !L->world;
  for (int c = lo_c; c < hi_c; c++) {
    int sx, past = 0;
    if (hud) {
      sx = hud_spread && ((y0 + yy) & 255) < 40 ? !plate_r || c < 240 - plate_r ? c : c >= wide_w - plate_r ? c - 2 * e : -1 : c - e + main_s;          /* by the map's row, not the screen's: a save point's box scrolls the layer down, and its top lines came among the HUD's (0.8) */
      if ((name_l || name_r) && y0 + yy >= 18 * 8) sx = c < name_l ? c : c >= wide_w - name_r ? c - 2 * e : -1;
      if (sx < 0 || sx >= 240) { o[c] = 0; continue; }
    } else {
      sx = c - e + L->s;
      if (L->world) {
        int w = n == main_n || room_w < wide_w ? room_w : L->lim, x = x0 + sx;
        if (loop) { if (sx < 0 || sx >= 240) sx = (x % (L->bw * 32) + L->bw * 32) % (L->bw * 32) - x0; if (sx >= 0 && sx < 240) past = 1; }
        else if (x < 0) { sx = -1 - x - x0; past = 1; } else if (x >= w) { sx = 2 * w - 1 - x - x0; past = 1; }
      }
    }
    if (mh > 1 && sx >= 0) sx -= sx % mh;
    unsigned en; int wx = x0 + sx, wy = y0 + yy;
    if (!L->world || (in && sx >= 0 && sx < 240)) {
      en = vram_entry(vr, cnt, wx, wy);
    } else {
      if (L->bh == 8 && (wy < 0 || wy >= 256)) wy &= 255;                    /* a one-screen sky goes round */
      en = entry(L, wx >> 3, wy >> 3);
    }
    if (g->check && L->world && !past && sx >= 0 && sx < 240 && !(wx & 7) && !(wy & 7)) {
      dbg_n++; dbg_mis += entry(L, wx >> 3, wy >> 3) != en;
    }
    o[c] = tile_px(vr, g->pal, cnt, en, wx, wy);
    if (fr) { frs[c + PAD] = cell_front(L, wx, wy); frn[c + PAD] = o[c] && frs[c + PAD]; wat[c + PAD] = cell_water(L, wx, wy); }
  }
}

/* mode 1's BG2: turned and scaled as a whole, so the wider picture is simply more of the same line */
static void draw_affine(const WideSrc *g, int y, int e) {
  const uint8_t *vr = g->vram; unsigned cnt = r16(g->io + 0xC); int pa = (int16_t)r16(g->io + 0x20), pc = (int16_t)r16(g->io + 0x24);
  int size = 128 << (cnt >> 14), wrap = cnt & 0x2000; uint32_t mb = (cnt >> 8 & 31) * 0x800, cb = (cnt >> 2 & 3) * 0x4000;
  uint32_t *o = bgl[2] + PAD;
  for (int c = lo_c; c < hi_c; c++) {
    int sx = c - e + lay[2].s, tx = (g->bg2x + pa * sx) >> 8, ty = (g->bg2y + pc * sx) >> 8;
    o[c] = 0;
    if (wrap) { tx &= size - 1; ty &= size - 1; } else if (tx < 0 || ty < 0 || tx >= size || ty >= size) continue;
    uint32_t a = cb + vr[(mb + (ty >> 3) * (size >> 3) + (tx >> 3)) & 0xFFFF] * 64 + (ty & 7) * 8 + (tx & 7);
    unsigned v = a < 0x10000 ? vr[a] : 0;
    if (v) o[c] = c565(g->pal[v]) | SOLID;
  }
}

/* Sprites that give no light, whatever their colours (0.12): the lining of a bat's wings is the orange and red of a flame, so each flap lit the wall and left a
 * glow in the air. They are known by their 16 colours, which are the enemy's own in the ROM (RAM-MAP.md). dull_rows: the sprite colour rows that hold one now.
 * Seven more since 0.18. The Merman breathes fire in its own colours: its fireballs are 16x8 sprites and nothing else of it is, so those still shine (spit_rows). */
static const struct { uint32_t at; int spit; } DULL[] = {
  { 0x20BD50, 0 }, { 0x20A540, 0 }, { 0x20BF34, 0 }, { 0x20BF14, 0 },         /* the Bat, the Harpy, the Red Crow, the Blue Crow */
  { 0x20B7D4, 0 }, { 0x20B7B4, 0 }, { 0x20A760, 0 }, { 0x20A740, 0 }, { 0x20A48C, 1 } };       /* the Red Minotaur, the minotaurs' axe, the Flesh Golem, the Wooden Golem, the Merman */
static unsigned dull_rows, spit_rows; static int dull_too;
static void dull_look(const WideSrc *g) {
  dull_rows = spit_rows = 0; if (!mg && !dull_too) return;
  for (unsigned d = 0; d < sizeof DULL / sizeof *DULL; d++) for (int r = 0; r < 16; r++) {
    int i = 1; while (i < 16 && !((g->pal[256 + r * 16 + i] ^ r16(g->rom + DULL[d].at + i * 2)) & 0x7FFF)) i++;
    if (i == 16) { dull_rows |= 1u << r; if (DULL[d].spit) spit_rows |= 1u << r; }
  }
}
/* 3D (0.18): the lamps that hang on the wall, so that they stay on their holders and don't stand where the characters do. Each is an object of its own (LAMP, its
 * update code), two 16x16 sprites of colour row 7 at 8 left and 8 or 14 up from its place, by the last frame's camera at times. One over stone stays in front.
 * And the save point's statue with its fire (SAVE; colour rows 11 and 12), which is painted on the wall as well: standing in front of that it showed twice. */
#define LAMP 0x08045EE1u
#define SAVE 0x0805474Du
static int nlamp, hung3, statue, statue_x, statue_y; static int16_t lamps[24][2];
static void lamps_look(const WideSrc *g, int e) {
  nlamp = hung3 = statue = 0; if (!mg || !look3) return;
  for (int s = 1; s < 0xE0 && nlamp < 24; s++) {
    const uint8_t *o = g->ewram + 0x4E4 + s * 0x84; uint32_t is = r32(o); if (is != LAMP && is != SAVE) continue;
    int x = (int16_t)r16(o + 0x42), y = (int16_t)r16(o + 0x46); if (is == SAVE) { statue = 1; statue_x = x; statue_y = y; continue; } if (x < -130 || x > 370 || y < -90 || y > 220) continue;
    if (cell_front(&lay[play_n], look_x + x + e - main_s, look_y + y)) continue;
    lamps[nlamp][0] = x; lamps[nlamp++][1] = y;
  }
}
static int on_wall(int ox, int oy, int w, int h, int row) {
  if (statue && (row == 11 || row == 12) && ox >= statue_x - 17 && ox + w <= statue_x + 17 && oy >= statue_y - 80 && oy + h <= statue_y - 5) return 1;
  if (w != 16 || h != 16 || row != 7) return 0;
  for (int i = 0; i < nlamp; i++) { int dx = ox + 8 - lamps[i][0], dy = oy + 8 - lamps[i][1]; if (dx >= -12 && dx <= 12 && dy >= -14 && dy <= 8) return 1; }
  return 0;
}
static const uint8_t OBW[3][4] = {{8,16,32,64},{16,32,32,64},{8,8,16,32}}, OBH[3][4] = {{8,16,32,64},{8,8,16,32},{16,32,32,64}};
/* The HP number: 8x8 sprites on the HUD, tiles 0x80 to 0x89. Mostly the first ones in the list, but what is thrown (a skeleton's bones) comes before them: they
 * begin as late as the seventh sprite (0.22: with two bones in the air the last digit was the fifth sprite, and stood 22 px to the right, in the bar) */
#define HP_DIGIT(i, a2) ((i) < 4 || ((a2) & 1023) - 0x80u < 10)
static void draw_obj(const WideSrc *g, int y, int e) {
  const uint8_t *oam = g->oam, *vr = g->vram; unsigned dc = r16(g->io), mos = r16(g->io + 0x4C);
  memset(obl, 0, sizeof obl); memset(objw, 0, sizeof objw);
  if (!(dc & 0x1000)) return;
  int one_d = dc & 0x40, off = e - main_s;
  for (int i = 0; i < 128; i++) {
    unsigned a0 = r16(oam + i * 8), a1 = r16(oam + i * 8 + 2), a2 = r16(oam + i * 8 + 4);
    if (!a0 && a1 == 0x1E0 && !a2) continue;                                /* unused sprites wait at -32, 0: near a room's right end that is on the HUD (0.2) */
    int aff = a0 & 0x100, mode = a0 >> 10 & 3, sh = a0 >> 14, sz = a1 >> 14;
    if (!aff && (a0 & 0x200)) continue;
    if (sh == 3 || mode == 3) continue;
    int w = OBW[sh][sz], h = OBH[sh][sz], bw = w, bh = h;
    if (aff && (a0 & 0x200)) { bw *= 2; bh *= 2; }
    int oy = a0 & 255; if (oy + bh > 256) oy -= 256;
    int ly = y - oy; if (ly < 0 || ly >= bh) continue;
    if ((y < 0 || y >= 160) && (oy >= 160 || oy + bh <= 0)) continue;       /* 3D's rows past the screen: only what reaches it */
    int ox = a1 & 511; if (ox >= 340) ox -= 512;                            /* up to 284 is the wide picture's right side */
    int pr = a2 >> 10 & 3, tile = a2 & 1023, c8 = a0 & 0x2000;
    int mh = a0 & 0x1000 ? (mos >> 8 & 15) + 1 : 1, mv = a0 & 0x1000 ? (mos >> 12 & 15) + 1 : 1;
    if (mv > 1) { ly = (y - y % mv) - oy; if (ly < 0) ly = 0; }
    int hp = hud_spread && HP_DIGIT(i, a2) && !pr && !aff && w == 8 && h == 8 && oy == 6 && ox < 40, pin = hp ? 0 : off;     /* the HP number, on the HUD (marked as such at a room's left end too, where off is 0: 3D lost it there, 0.7) */
    int pa = 256, pb = 0, pc = 0, pd = 256, dull = !c8 && (dull_rows >> (a2 >> 12) & 1) && !((spit_rows >> (a2 >> 12) & 1) && w == 16 && h == 8), hung = (nlamp || statue) && !aff && on_wall(ox, oy, w, h, a2 >> 12);
    if (aff) { const uint8_t *m = oam + (a1 >> 9 & 31) * 32; pa = (int16_t)r16(m + 6); pb = (int16_t)r16(m + 14); pc = (int16_t)r16(m + 22); pd = (int16_t)r16(m + 30); }
    for (int x = 0; x < bw; x++) {
      int c = ox + x + pin; if (c < lo_c || c >= hi_c) continue;
      c += PAD;
      int px = x, py = ly;
      if (mh > 1) { int scr = ox + x; px = scr >= 0 ? (scr - scr % mh) - ox : x; if (px < 0) px = 0; }
      if (aff) {
        int dx = px - bw / 2, dy = ly - bh / 2;
        px = ((pa * dx + pb * dy) >> 8) + w / 2; py = ((pc * dx + pd * dy) >> 8) + h / 2;
        if (px < 0 || py < 0 || px >= w || py >= h) continue;
      } else { if (a1 & 0x1000) px = w - 1 - px; if (a1 & 0x2000) py = h - 1 - py; }
      unsigned t = tile, v;
      if (c8) { t = (one_d ? t + (py >> 3) * (w >> 3) * 2 : (t & ~1) + (py >> 3) * 32) + (px >> 3) * 2; v = vr[0x10000 + ((t * 32 + (py & 7) * 8 + (px & 7)) & 0x7FFF)]; }
      else { t += (one_d ? (py >> 3) * (w >> 3) : (py >> 3) * 32) + (px >> 3); v = vr[0x10000 + ((t * 32 + (py & 7) * 4 + ((px & 7) >> 1)) & 0x7FFF)] >> ((px & 1) * 4) & 15; }
      if (!v) continue;
      if (mode == 2) { objw[c] = 1; continue; }
      if (obl[c] && (int)(obl[c] >> 20 & 3) <= pr) continue;
      obl[c] = c565(g->pal[256 + (c8 ? v : (a2 >> 12) * 16 + v)]) | SOLID | (unsigned)pr << 20 | (mode == 1) << 24 | (unsigned)hp << 25 | (unsigned)dull << 26 | (unsigned)hung << 27;
    }
  }
}

static int in_range(unsigned r, int v, int max) { int a = r >> 8, b = r & 255; if (b > max || b < a) { if (b > max) b = max; if (a > b) return a > (int)(r & 255) ? v >= a || v < (int)(r & 255) : 0; } return v >= a && v < b; }

/* One pixel of the line, from the layers and sprites drawn: mGBA's own order and sums. way 0: the picture. LOOKS: 1 the wall alone (no sprites
 * but those behind the room, nothing that stands in front, no HUD); 2 the far picture alone. cl: what is on top. */
static struct { int order[4], prio[4], no, ea, eb, ey, fx, hud_far, bare, over, mixed, tl, dull; unsigned bc, backdrop; } cx;   /* bare: comp met nothing but the backdrop */
static unsigned comp(int c, unsigned ctl, int way, int *hud, int *cl) {
  unsigned top = cx.backdrop, tl = 5, bot = cx.backdrop, bl = 5, bc = cx.bc; int got = 0, semi = 0, k = 0, near_ob = 0;
  uint32_t ob = ctl & 16 ? obl[c] : 0; int op = ob >> 20 & 3, far_ob = mg && op == 3;                    /* bats, clouds: behind the room */
  *hud = 0; cx.dull = 0; if (way && !far_ob) ob = 0;
  while (got < 2) {
    unsigned col, id; uint32_t px = 0;
    for (; k < cx.no; k++) {
      int n = cx.order[k]; if (!(ctl >> n & 1)) continue;
      px = bgl[n][c];
      if (way) { int r = role[n]; if (r == R_NONE || r == R_VEIL || r == R_FRONT) px = 0; else if (r == R_PLAY) px = way == 2 ? 0 : und[c]; else if (r == R_WALL && (way == 2 || (thin_play && frn[c]))) px = 0; }
      if (px) break;
    }
    int bp = k < cx.no ? cx.prio[k] : 4;
    if (ob && op <= bp) { col = ob & 0xFFFF; id = 4; if (!got) { semi = ob >> 24 & 1; *hud = ob >> 25 & 1; cx.dull = ob >> 26 & 1; } near_ob |= !far_ob; ob = 0; }
    else if (k < cx.no) { col = px & 0xFFFF; id = cx.order[k]; if (!got && !id) *hud = cx.hud_far; k++; }
    else break;
    if (!got) { top = col; tl = id; } else { bot = col; bl = id; }
    got++;
  }
  unsigned v = top; int mixed = 0; cx.bare = tl == 5; cx.tl = tl; cx.over = 0;
  int t2 = bc >> (8 + bl) & 1; if (tl == 5) t2 = 0;
  if (semi && t2) { v = mix(cx.ea, top, cx.eb, bot); mixed = 1; }
  else if ((ctl & 32) && (bc >> tl & 1)) {
    if (cx.fx == 1) { if (t2) { v = mix(cx.ea, top, cx.eb, bot); mixed = 1; } }
    else if (cx.fx == 2) v = lighter(top, cx.ey);
    else if (cx.fx == 3) v = darker(top, cx.ey);
  }
  cx.mixed = mixed && tl < 4;
  if (mg) {
    int r = tl < 4 ? role[tl] : 0; cx.over = tl == 4 && !op && !*hud;
    *cl = *hud || (tl == 0 && r == R_NONE) || (tl == 4 && !op) ? LK_FLAT : tl == 5 || (tl == 4 && far_ob) || r == R_FAR ? LK_FAR : tl == 4 ? (semi && mixed ? LK_GLOW : LK_NEAR)
        : r == R_VEIL ? LK_VEIL : r == R_FRONT || ((r == R_PLAY || (thin_play && r == R_WALL)) && !way && frn[c]) ? LK_FRONT : LK_WALL;
    if (mixed && bl == 4 && near_ob && *cl < LK_VEIL) *cl = LK_VEIL;       /* a layer thinly over a sprite */
  }
  return v;
}
/* The wall behind what stands in front: the play layer without its solid cells, and the wall beside them mirrored 8 px in behind them. */
static void under_solids(void) {
  const uint32_t *p = bgl[play_n] + PAD - MG; const uint8_t *frn_ = frn; uint32_t *und_ = und; int n = wide_w + 2 * MG;
  if (role[play_n] != R_PLAY) { memset(und, 0, sizeof und); return; }
#define frn (frn_ + PAD - MG)
#define und (und_ + PAD - MG)
  for (int c = 0; c < n; c++) und[c] = frn[c] ? 0 : p[c];
  for (int c = 0; c < n;) {
    if (!frn[c]) { c++; continue; }
    int a = c; while (c < n && frn[c]) c++;
    for (int i = 0; i < MG && a + i < c; i++) if (a - 1 - i >= 0 && !frn[a - 1 - i]) und[a + i] = p[a - 1 - i]; else break;
    for (int i = 0; i < MG && c - 1 - i >= a; i++) if (c + i < n && !frn[c + i]) { if (!und[c - 1 - i]) und[c - 1 - i] = p[c + i]; } else break;
  }
#undef frn
#undef und
}
static void line3(const WideSrc *g, int y, int e);
static void edges3(void);

/* what may be drawn in column c of the line (WININ, WINOUT): bits 0-3 the layers, 4 the sprites, 5 the blend and fades */
static struct { int on, w0, w1; unsigned wi, wo; } win;
static unsigned col_ctl(const WideSrc *g, int c, int e) {
  const uint8_t *io = g->io; if (!win.on) return 0x3F;
  int sx = clampi(c - e + main_s, 0, 239);                                  /* a window's side pixels go on past the old edges */
  if (win.w0 && in_range(r16(io + 0x40), sx, 240)) return win.wi & 63;
  if (win.w1 && in_range(r16(io + 0x42), sx, 240)) return win.wi >> 8 & 63;
  if ((r16(io) & 0x8000) && objw[c + PAD]) return win.wo >> 8 & 63;
  return win.wo & 63;
}
void wide_line(const WideSrc *g, int y) {
  if (!wide_w) return;
  if (y == 0) { out_ok = 0; setup(g); calm_look(g); dull_look(g); lamps_look(g, (wide_w - 240) / 2); }
  if (!frame_ok) return;
  g = calmed(g);
  const uint8_t *io = g->io; unsigned dc = r16(io);
  uint16_t *row = out + y * wide_w;
  int e = (wide_w - 240) / 2;
  if ((dc & 7) > 1) { frame_ok = 0; return; }
  lines_ok++;
  if (y == 159 && lines_ok == 160) out_ok = 1;
  if (dc & 0x80) {
    memset(row, 0xFF, wide_w * 2);
    if (mg) for (int p = 0; p < 3; p++) { int at = p * LOOK_PLANE + y * (wide_w + 2 * MG); memset(look_px + at, 0xFF, (wide_w + 2 * MG) * 2); memset(look_cl + at, LK_FLAT << 5, wide_w + 2 * MG); }
    look3 = 0;
    return;
  }
  lo_c = -mg; hi_c = wide_w + mg;
  int on[4]; for (int n = 0; n < 4; n++) {
    on[n] = dc >> (8 + n) & 1;
    if ((dc & 7) == 1 && n == 3) on[n] = 0;
    if (on[n]) { if ((dc & 7) == 1 && n == 2) draw_affine(g, y, e); else draw_bg(g, n, y, e); }
  }
  if (look3) { lo_c = -V3_X; hi_c = wide_w + V3_X; }
  draw_obj(g, y, e);
  lo_c = -mg; hi_c = wide_w + mg;
  unsigned bc = r16(io + 0x50), al = r16(io + 0x52); int ey = r16(io + 0x54) & 31, ea = al & 31, eb = al >> 8 & 31;
  if (ey > 16) ey = 16; if (ea > 16) ea = 16; if (eb > 16) eb = 16;
  int fx = bc >> 6 & 3, wins = dc & 0xE000, w0 = 0, w1 = 0;
  if (dc & 0x2000) w0 = in_range(r16(io + 0x44), y, 228);
  if (dc & 0x4000) w1 = in_range(r16(io + 0x46), y, 228);
  unsigned backdrop = c565(g->pal[0]); win.on = wins != 0; win.w0 = w0; win.w1 = w1; win.wi = r16(io + 0x48); win.wo = r16(io + 0x4A);
  cx.no = 0;
  for (int p = 0; p < 4; p++) for (int n = 0; n < 4; n++) if (on[n] && (int)(r16(io + 8 + n * 2) & 3) == p) { cx.prio[cx.no] = p; cx.order[cx.no++] = n; }
  cx.bc = bc; cx.ea = ea; cx.eb = eb; cx.ey = ey; cx.fx = fx; cx.backdrop = backdrop; cx.hud_far = on[0] && !lay[0].world;
  thin_play = mg && lay[play_n].world && fx == 1 && (bc >> play_n & 1) && ea < 16;
  if (thin_play) for (int c = -mg + PAD; c < wide_w + mg + PAD; c++) { frn[c] = 0; if (frs[c]) for (int n = 1; n < 4; n++) if (on[n] && role[n] == R_WALL && bgl[n][c]) { frn[c] = 1; break; } }
  if (mg) {
    under_solids();
    if (y == 0 && lay[play_n].world) for (int c = -mg; c < wide_w + mg; c++) {                  /* what the picture's top row lies under */
      int wx = lay[play_n].x0 + c - e + lay[play_n].s, wy = lay[play_n].y0, k = 0; while (k < 16 && wat[c + PAD] && cell_water(&lay[play_n], wx, wy - 1 - k)) k++;
      wdist[c + PAD] = k; fdist[c + PAD] = 16;
    }
  }
  uint16_t *lk = look_px + y * (wide_w + 2 * MG); uint8_t *lc = look_cl + y * (wide_w + 2 * MG);
  for (int c = -mg; c < wide_w + mg; c++) {
    unsigned ctl = col_ctl(g, c, e);
    int hud, cl, edge = 0; unsigned v = comp(c + PAD, ctl, 0, &hud, &cl); int fl = cx.over ? LF_OVER : cx.dull && (cl == LK_NEAR || cl == LK_GLOW) ? LF_DULL : 0, wet = cx.mixed;
    if (room_w < wide_w && !hud) {                         /* past a one-screen room: the stone, fading to black with the room */
      int d = (wide_w - room_w) / 2, q = c < d ? d - c : c >= wide_w - d ? c - (wide_w - d) + 1 : 0;
      if (q) {
        uint32_t s = wide_stone(q - 1, c, y);
        v = (s >> 8 & 0xF800) | (s >> 5 & 0x7E0) | (s >> 3 & 0x1F); cl = LK_FLAT; edge = 1; fl = LF_BORDER;
        if (fx == 3 && (bc >> main_n & 1)) v = darker(v, ey);
      }
    }
    if (c >= 0 && c < wide_w) row[c] = v;
    if (mg) {                                              /* LOOKS: the picture and what each pixel is; the wall alone; the far picture alone */
      int k = c + MG, i = c + PAD, h2, c2; const int P = LOOK_PLANE; lk[k] = v;
      int stone = frn[i] && !edge, water = wat[i] && lay[play_n].world && !edge;
      fdist[i] = stone ? fdist[i] < 16 ? fdist[i] + 1 : 16 : 0; wdist[i] = water ? wdist[i] < 16 ? wdist[i] + 1 : 16 : 0;
      if (water && wet && cl != LK_FLAT) fl |= LF_WATER;
      lc[k] = cl << 5 | fl; int under = stone ? fdist[i] : wdist[i]; if (under > 15) under = 0;
      lk[P + k] = comp(i, ctl, 1, &h2, &c2); lc[P + k] = c2 << 5;
      lk[2 * P + k] = comp(i, ctl, 2, &h2, &c2); lc[2 * P + k] = (cx.bare ? LK_WALL : look_sea >= 0 && y >= look_sea && cx.tl == 3 ? LK_FRONT : LK_FAR) << 5 | under;   /* WALL: nothing drawn there, so the wall's shift mustn't uncover it */
      frn[i] = cl == LK_FRONT || edge;
      if (cl == LK_WALL || cl == LK_FRONT) { look_sum += (v >> 11) * 2 + (v >> 5 & 63) * 3 + (v & 31); look_n++; }
    }
  }
  if (mg) {                                                /* a wall of another layer can end behind the stone too: the finished wall goes on 8 px in behind it */
    int n = wide_w + 2 * MG; uint16_t *p = lk + LOOK_PLANE; uint8_t *q = lc + LOOK_PLANE; const uint8_t *fr = frn + PAD - MG;
    for (int c = 0; c < n;) {
      const int W_ = LK_WALL << 5; if (!fr[c]) { c++; continue; }
      int a = c; while (c < n && fr[c]) c++;
      for (int i = 0; i < MG && a + i < c && a - 1 - i >= 0 && !fr[a - 1 - i]; i++) if (q[a + i] != W_ && q[a - 1 - i] == W_) { p[a + i] = p[a - 1 - i]; q[a + i] = W_; }
      for (int i = 0; i < MG && c - 1 - i >= a && c + i < n && !fr[c + i]; i++) if (q[c - 1 - i] != W_ && q[c + i] == W_) { p[c - 1 - i] = p[c + i]; q[c - 1 - i] = W_; }
    }
  }
  if (look3) {
    if (y == 0) { for (int k = -V3_T; k < 0; k++) line3(g, k, e); lo_c = -V3_X; hi_c = wide_w + V3_X; draw_obj(g, 0, e); }
    line3(g, y, e);
    if (y == 159) { for (int k = 160; k < 160 + V3_Y; k++) line3(g, k, e); edges3(); }
  }
}

/* ---- 3D (0.6): the room as LookRenderer's 3D view wants it, 96 columns past the picture's sides, 72 rows above and 40 below it: the stone that stands
 * in front, the wall behind, the sprites, and what lies over them, each alone. A pixel: its colour | how solid it is (0-255) << 16, the colour already
 * thinned by the game's own blend where it has one. Past the room's ends stands plain masonry (wide_stone).
 * 0.18: solid stone the game draws in the wall's layer (the ground's own tile there is empty) stands in front too; solid tiles that are black all over are
 * masonry, not a hole; and the rows the game never shows go on with the stone above them. */
#define W3 (WIDE_MAX + 2 * V3_X)
#define H3 (160 + V3_T + V3_Y)
static uint32_t pl3[4][W3 * H3]; static int veil3, nq3, nw3; static int16_t wquads[600 * 4]; static uint8_t wat3[LINE]; static int16_t quads[V3_QUADS * 4];
static uint32_t row3[4][LINE]; static uint8_t fr3[LINE], fs3[LINE];          /* fs3: solid, whatever is drawn there */
static uint8_t of3[4][LINE]; static int lit3;                                /* of3: the tile there is 1 empty, 2 black all over; lit3: the room's colours aren't all dark */
static int tile_of(const uint8_t *vr, unsigned a, const uint16_t *pal) {
  if (a >= 0x10000) return 1;
  uint32_t w = r32(vr + a); if (w != (w & 15) * 0x11111111u) return 0;
  for (int i = 1; i < 8; i++) if (r32(vr + a + i * 4) != w) return 0;
  return !w ? 1 : !(pal[w & 15] & 0x7BDE) ? 2 : 0;
}
/* a line of a layer that moves with the room, eight pixels at a time; fr: its pixels that stand in front */
static void row_of(const WideSrc *g, int n, int y, int e, uint32_t *o, uint8_t *fr, uint8_t *of) {
  const uint8_t *vr = g->vram; unsigned cnt = r16(g->io + 8 + n * 2), cb = (cnt >> 2 & 3) * 0x4000; Lay *L = &lay[n];
  int x0 = near512(r16(g->io + 0x10 + n * 4) & 511, L->x0), wy = near512(r16(g->io + 0x12 + n * 4) & 511, L->y0) + y, first = x0 - V3_X - e + L->s, W = wide_w + 2 * V3_X, in = y >= 0 && y < 160;
  for (int tx = first >> 3; tx * 8 < first + W; tx++) {
    int at = tx * 8 - first, sx = tx * 8 - x0; unsigned en = in && sx > -8 && sx < 240 ? vram_entry(vr, cnt, tx * 8, wy) : entry(L, tx, wy >> 3);
    int py = wy & 7; if (en & 0x800) py = 7 - py;
    unsigned a = cb + (en & 1023) * 32 + py * 4; uint32_t bits = a < 0x10000 ? r32(vr + a) : 0; const uint16_t *pal = g->pal + (en >> 12) * 16; int kind = tile_of(vr, cb + (en & 1023) * 32, pal);
    unsigned f = fr ? cell_bits(L, tx, wy >> 3) >> ((wy & 7) * 8) & 255 : 0;
    for (int i = 0; i < 8; i++) {
      int k = at + i; if (k < 0 || k >= W) continue;
      of[k] = kind; unsigned v = bits >> ((en & 0x400 ? 7 - i : i) * 4) & 15; o[k] = v ? c565(pal[v]) | SOLID : 0; if (fr) { fs3[k] = f >> i & 1; fr[k] = v && fs3[k]; }
    }
  }
}
/* 0.19: things drawn whole in the ground's layer of which only a strip is solid: crates, brackets (a ledge 8 px high, the rest of the picture round it). They are found
 * as patches of cells of one colour row: OBJ_BACK if all their solid cells are such ledges, and the patch goes on past them. It then stands out from the wall as a whole, but
 * behind Soma, who jumps up through it. OBJ_WALL: a rope or chain that hangs through a solid ceiling: all of it stays on the wall, or a piece of it stood in front.
 * Worked out anew for a room's first frames, as its tiles come in, and then once a second. */
enum { OBJ_BACK = 1, OBJ_WALL = 2 };
static uint8_t *obj; static int obj_w, obj_h;
static int obj_at(int tx, int ty) { return obj && tx >= 0 && ty >= 0 && tx < obj_w && ty < obj_h ? obj[ty * obj_w + tx] : 0; }
static void objects3(const WideSrc *g) {
  static const uint8_t *map; static uint32_t at; static int n, room; static int32_t *q; static uint8_t *row; const Lay *L = &lay[play_n]; int cw = L->bw * 4, ch = L->bh * 4, key = look_area << 8 | look_room;
  if (map != L->map || at != coll_at || room != key || obj_w != cw || obj_h != ch) {
    free(obj); free(q); free(row); obj = calloc(cw * ch, 1); q = malloc((size_t)cw * ch * 4); row = malloc(cw * ch); map = L->map; at = coll_at; room = key; obj_w = cw; obj_h = ch; n = 0;
    if (!obj || !q || !row) { free(obj); free(q); free(row); obj = NULL; q = NULL; row = NULL; map = NULL; return; }
  }
  if (n++ >= 40 && n % 60) return;
  const uint8_t *vr = g->vram; unsigned cnt = r16(g->io + 8 + play_n * 2), cb = (cnt >> 2 & 3) * 0x4000;
  for (int i = 0; i < cw * ch; i++) { unsigned en = entry(L, i % cw, i / cw); row[i] = en && tile_of(vr, cb + (en & 1023) * 32, g->pal + (en >> 12) * 16) != 1 ? en >> 12 : 255; }
  memset(obj, 0, cw * ch);
#define STONE(x, y) (cell_raw(L, (x) * 8 + 4, (y) * 8 + 4) || cell_raw(L, (x) * 8 + 4, (y) * 8 + 7) || cell_raw(L, (x) * 8 + 4, (y) * 8))
  for (int i = 0; i < cw * ch; i++) {
    int c = row[i], a = 0, b = 0, x0 = cw, x1 = 0, y0 = ch, y1 = 0, ledge = 0, thick = 0, open = 0; if (c > 15) continue;
    for (q[b++] = i, row[i] = c | 16; a < b; a++) {
      int x = q[a] % cw, y = q[a] / cw; if (x < x0) x0 = x; if (x > x1) x1 = x; if (y < y0) y0 = y; if (y > y1) y1 = y;
      if (STONE(x, y)) { if (slope_at(L, x * 8 + 4, y * 8 + 7) || slope_at(L, x * 8 + 4, y * 8) || STONE(x, y - 1) || STONE(x, y + 1)) thick++; else ledge++; }
      unsigned en = entry(L, x, y); const uint8_t *t = vr + ((cb + (en & 1023) * 32) & 0xFFFF); int o = 0; for (int k = 0; k < 32; k++) o |= !(t[k] & 15) || !(t[k] >> 4); open += o;
      if (x && row[q[a] - 1] == c) row[q[a] - 1] |= 16, q[b++] = q[a] - 1;
      if (x < cw - 1 && row[q[a] + 1] == c) row[q[a] + 1] |= 16, q[b++] = q[a] + 1;
      if (y && row[q[a] - cw] == c) row[q[a] - cw] |= 16, q[b++] = q[a] - cw;
      if (y < ch - 1 && row[q[a] + cw] == c) row[q[a] + cw] |= 16, q[b++] = q[a] + cw;
    }
    int w = x1 - x0 + 1, h = y1 - y0 + 1, is = ledge > 1 && !thick && b * 2 >= ledge * 3 && w <= 30 && h > 1 && h <= 20 ? OBJ_BACK : thick && w <= 2 && h >= 8 && open == b ? OBJ_WALL : 0;
    if (is) while (b) obj[q[--b]] = is;
  }
#undef STONE
}
static unsigned thin(unsigned c, int a) { return ((c >> 11) * a / 16) << 11 | ((c >> 5 & 63) * a / 16) << 5 | ((c & 31) * a / 16); }
static unsigned ctl3;                    /* the column's col_ctl */
static uint32_t put3(unsigned col, int n, int blend) {                    /* with the game's fade or blend on layer n (4: the sprites) */
  col &= 0xFFFF; int on = (ctl3 & 32) && (cx.bc >> n & 1);
  if (blend) return thin(col, cx.ea) | (uint32_t)(255 - cx.eb * 255 / 16) << 16;
  if (on && cx.fx == 2) col = lighter(col, cx.ey); else if (on && cx.fx == 3) col = darker(col, cx.ey);
  return col | 0xFF0000;
}
/* How far back the game draws Soma (0-3): the priority of the first sprite over Soma's middle (Soma's own come before the room's in the list), kept while
 * there is none. What the ground's layer draws nearer than that without being solid is something Soma walks behind (the columns of the save rooms' halls,
 * 3/23): in 3D it stands in front (0.6). */
static int soma_op(const WideSrc *g) {
  static int last = 1; int sx = (int16_t)r16(g->ewram + 0x526), sy = (int16_t)r16(g->ewram + 0x52A) - 20;
  for (int i = 0; i < 128; i++) {
    unsigned a0 = r16(g->oam + i * 8), a1 = r16(g->oam + i * 8 + 2), a2 = r16(g->oam + i * 8 + 4); int sh = a0 >> 14; if (sh == 3 || (a0 >> 8 & 3) == 2 || (a0 >> 10 & 3) == 2) continue;
    int x = a1 & 511, y = a0 & 255, w = OBW[sh][a1 >> 14], h = OBH[sh][a1 >> 14]; if (x >= 256) x -= 512; if (y >= 192) y -= 256;
    if (sx >= x && sx < x + w && sy >= y && sy < y + h) return last = a2 >> 10 & 3;
  }
  return last;
}
static uint32_t stone3(int wx, int wy) {      /* masonry, dark with the game's own fade */
  uint32_t s = wide_stone(20, wx, wy); unsigned v = (s >> 8 & 0xF800) | (s >> 5 & 0x7E0) | (s >> 3 & 0x1F);
  return (cx.fx == 3 && (cx.bc >> play_n & 1) ? darker(v, cx.ey) : v) | 0xFF0000;
}
/* The stone d rows past row u, the last the game shows: what is drawn from there inward as far as it is solid, back and forth. 0: nothing is drawn there */
static int8_t deep3[2][LINE];
static uint32_t past3(const WideSrc *g, int c, int wx, int u, int d, int wy) {
  const Lay *P = &lay[play_n]; int up = wy > u ? -1 : 1; int8_t *t = &deep3[up > 0][c];
  if (!*t) { int k = 1; while (k < 32 && cell_front(P, wx, u + up * k)) k++; *t = k; }
  int j = (d - 1) % (2 * *t); if (j >= *t) j = 2 * *t - 1 - j;
  for (int k = 0; k < cx.no; k++) {
    int n = cx.order[k]; Lay *L = &lay[n]; if (!L->world || L->loop || (n != play_n && role3[n] != R_WALL)) continue;
    unsigned cnt = r16(g->io + 8 + n * 2); int x = wx + L->x0 - P->x0, y = u + up * j + L->y0 - P->y0; unsigned en = entry(L, x >> 3, y >> 3); uint32_t p = tile_px(g->vram, g->pal, cnt, en, x, y);
    if (p) return lit3 && tile_of(g->vram, (cnt >> 2 & 3) * 0x4000 + (en & 1023) * 32, g->pal + (en >> 12) * 16) == 2 ? stone3(wx, wy) : put3(p, n, 0);
  }
  return 0;
}
/* The same for the wall: the rows it has above (or below) the last seen one, turned over, where the game has none or black */
static int cx_play_thin;               /* the ground's layer is see-through on this line */
static uint32_t wall3(const WideSrc *g, int wx, int u, int wy) {
  const Lay *P = &lay[play_n]; int back = 2 * u - wy + (wy > u ? 1 : -1);
  { int u8 = wx >> 3, up = wy > u ? -1 : 1, j = abs(wy - u) - 1, t = 0; unsigned cnt = r16(g->io + 8 + play_n * 2); uint32_t p = 0;     /* the ground's own layer first, where it isn't solid: the wall of a pit (9/8) goes on, back and forth */
#define OPEN(k) (!cell_front(P, wx, u + up * (k)) && (p = tile_px(g->vram, g->pal, cnt, entry(P, u8, (u + up * (k)) >> 3), wx, u + up * (k))) & 0xFFFF)
    if (!cx_play_thin && OPEN(0)) { for (t = 1; t < 16 && OPEN(t); t++) ; j %= 2 * t; if (j >= t) j = 2 * t - 1 - j; if (OPEN(j)) return put3(p, play_n, 0); }
#undef OPEN
  }
  for (int k = 0; k < cx.no; k++) {
    int n = cx.order[k]; Lay *L = &lay[n]; if ((role3[n] != R_WALL && !(n == 3 && rigid3)) || !L->world || L->loop) continue;
    int x = wx + L->x0 - P->x0, y = back + L->y0 - P->y0; uint32_t p = tile_px(g->vram, g->pal, r16(g->io + 8 + n * 2), entry(L, x >> 3, y >> 3), x, y);
    if (p) return n == 3 && rigid3 ? put3(p, n, 0) & ~0x10000u : put3(p, n, 0);
  }
  return 0;
}
static void line3(const WideSrc *g, int y, int e) {
  static int sop; if (y == -V3_T) { sop = soma_op(g); objects3(g); memset(deep3, 0, sizeof deep3); lit3 = 0; for (int i = 1; i < 256; i++) lit3 += ((g->pal[i] & 31) + (g->pal[i] >> 5 & 31) + (g->pal[i] >> 10 & 31)) > 24; lit3 = lit3 > 8; }
  const uint8_t *io = g->io; int W = wide_w + 2 * V3_X, at = (y + V3_T) * W, rowed = 0; if (y == -V3_T) veil3 = nw3 = 0;
  uint32_t *st = pl3[0] + at, *wl = pl3[1] + at, *sp = pl3[2] + at, *ve = pl3[3] + at; int blend[4], has[4] = { 0 };
  for (int k = 0; k < cx.no; k++) {
    int n = cx.order[k], r = role3[n]; blend[n] = cx.fx == 1 && (cx.bc >> n & 1) && cx.ea + cx.eb && cx.ea < 16;
    if (n == 3 && rigid3) { row_of(g, n, y, e, row3[n], NULL, of3[n]); continue; }
    if (r == R_NONE || r == R_FAR) continue;
    has[n] = 1;
    if (r != R_VEIL && lay[n].world && !lay[n].loop) row_of(g, n, y, e, row3[n], n == play_n ? fr3 : NULL, of3[n]), rowed |= n == play_n;
    else { memset(of3[n], 0, sizeof of3[n]); lo_c = -V3_X; hi_c = wide_w + V3_X; if ((r16(io) & 7) == 1 && n == 2) { if (y >= 0 && y < 160) draw_affine(g, y, e); else memset(bgl[n], 0, sizeof bgl[n]); } else draw_bg(g, n, y, e); memcpy(row3[n], bgl[n], W * 4); }
  }
  if (y < 0 || y >= 160) { lo_c = -V3_X; hi_c = wide_w + V3_X; draw_obj(g, y, e); }
  { int thinly = 0; for (int n = 1; n < 4; n++) thinly |= has[n] && blend[n] && role3[n] != R_WALL; cx_play_thin = blend[play_n];     /* where water begins, as it is drawn: its top runs back to the wall */
    int run = -1; for (int c = 0; c <= W; c++) { int x = look_x - V3_X + c, w = thinly && c < W && x >= 0 && x < room_w && cell_water(&lay[play_n], x, look_y + y), top = w && !wat3[c] && y > -V3_T && !cell_front(&lay[play_n], x, look_y + y - 1);
      if (c < W) wat3[c] = w; if (top && run < 0) run = c; if (!top && run >= 0) { if (nw3 < 600) { int16_t *q = wquads + nw3++ * 4; q[0] = run; q[1] = y + V3_T; q[2] = c - run; q[3] = 0; } run = -1; } } }
  int open = look_area == 4 && look_room == 0;                             /* the dome under the sky: its thin roof and floor don't go on (0.19) */
  int wx = look_x - V3_X, wy = look_y + y, out_y = wy < 0 || wy >= room_h;
  /* The game never shows a room's top and bottom 48 rows, and often nothing is drawn there: stone that reaches the last row it shows goes on (past3) */
  const Lay *PL = &lay[play_n]; int unseen = wy < 48 ? 48 : wy >= room_h - 48 ? room_h - 49 : -1;
  for (int c = 0; c < W; c++, wx++) {
    st[c] = wl[c] = sp[c] = ve[c] = 0;
    if (out_y || wx < 0 || wx >= room_w) { st[c] = stone3(wx, wy); continue; }
    ctl3 = col_ctl(g, c - V3_X, e); int fxon = ctl3 >> 5 & 1;
    int ob3 = obj_at(wx >> 3, wy >> 3), front = fr3[c] && !ob3;
    uint32_t ob = ctl3 & 16 ? obl[c] : 0; int op = ob >> 20 & 3, vk = 9, hid = !ob || op == 3 || (ob >> 25 & 1) || (!op && look_box), w = 0; unsigned thinly = 0;
    for (int k = 0; k < cx.no; k++) {
      int n = cx.order[k], r = role3[n]; if (!has[n] || !(ctl3 >> n & 1)) continue;
      uint32_t p = row3[n][c]; if (!p) continue;
      int thinned = blend[n] && fxon;
      if (ob3 == OBJ_BACK && r == R_PLAY && !thinned) { if (!st[c]) { st[c] = put3(p, n, 0); if (cx.prio[k] >= sop) { st[c] &= ~0x10000u; back3 = 1; } } if (cx.prio[k] < op) hid = 1; continue; }
      if (ob3 && r == R_WALL && entry(PL, wx >> 3, wy >> 3) == entry(&lay[n], (wx + lay[n].x0 - PL->x0) >> 3, (wy + lay[n].y0 - PL->y0) >> 3)) continue;     /* the same picture again in the wall's layer (3/5) */
      if (r == R_FRONT || r == R_VEIL || (r == R_PLAY && !blend[n] && !front && cx.prio[k] < sop)) { if (!ve[c]) { ve[c] = put3(p, n, thinned); vk = cx.prio[k]; } }
      else {
        if (!thinned && cx.prio[k] < op) hid = 1;
        if (r == R_PLAY && blend[n]) { if (!ve[c]) ve[c] = put3(p, n, 1); continue; }     /* water over all */
        if (r == R_PLAY ? front : rowed && !ob3 && fs3[c] && (blend[play_n] || of3[play_n][c] == 1)) { if (!st[c]) st[c] = lit3 && of3[n][c] == 2 ? stone3(wx, wy) : put3(p, n, 0); }
        else if (!w) { wl[c] = put3(p, n, thinned); w = thinned ? 1 : 2; thinly = p & 0xFFFF; }
        else if (w == 1) { wl[c] = mix(cx.ea, thinly, cx.eb, p & 0xFFFF) | 0xFF0000; w = 2; }
      }
    }
    if (rigid3 && w < 2 && (y < 2 || y >= 158 || c < V3_X + 2 || c >= V3_X + wide_w - 2) && (ctl3 >> 3 & 1) && row3[3][c]) wl[c] = (w ? mix(cx.ea, thinly, cx.eb, row3[3][c] & 0xFFFF) | 0xFF0000 : put3(row3[3][c], 3, 0)) & ~0x10000u;     /* past the picture's sides the far picture goes on */
    if (unseen >= 0 && !open && !st[c] && cell_front(PL, wx, unseen) && !obj_at(wx >> 3, unseen >> 3)) { st[c] = past3(g, c, wx, unseen, wy < unseen ? unseen - wy : wy - unseen, wy); if (!st[c] && !wl[c] && (blend[play_n] || entry(PL, wx >> 3, unseen >> 3))) st[c] = stone3(wx, wy); }
    if (unseen >= 0 && !open && !st[c] && !(wl[c] & 0xFFFF)) { uint32_t p = wall3(g, wx, unseen, wy); if (p) wl[c] = p; }
    if (unseen >= 0 && !st[c] && !ve[c]) for (int k = 0; k < cx.no; k++) {     /* the trees in front (11/23), cut off where the game stops drawing them: turned over as well */
      int n = cx.order[k]; Lay *L = &lay[n]; if (!has[n] || role3[n] != R_FRONT || !L->world || L->loop || blend[n] || !(ctl3 >> n & 1)) continue;
      unsigned cnt = r16(g->io + 8 + n * 2); int x = wx + L->x0 - PL->x0, y1 = unseen + L->y0 - PL->y0, y2 = 2 * unseen - wy + (wy > unseen ? 1 : -1) + L->y0 - PL->y0; uint32_t p;
      if (tile_px(g->vram, g->pal, cnt, entry(L, x >> 3, y1 >> 3), x, y1) && (p = tile_px(g->vram, g->pal, cnt, entry(L, x >> 3, y2 >> 3), x, y2))) { ve[c] = put3(p, n, 0); break; }
    }
    if (!hid && vk < 9 && op <= vk) ve[c] = 0;                              /* the game draws him over it */
    if (ve[c]) veil3 = 1;
    if (!hid) { sp[c] = put3(ob, 4, (ob >> 24 & 1) && cx.ea < 16) | 0x10000; if (ob >> 27 & 1) { sp[c] &= ~0x10000u; hung3 = 1; } }
  }
}
/* The stone's edges as quads for the faces that run back to the wall: x, y, length, and kind | how thick the stone is there (to 15) << 3.
 * Kinds: 0 a top, 1 an underside, 2 a side that faces left, 3 right. A step of one or two pixels is a slope: its risers count as its top or underside. */
/* 0.19: done twice, for the front and for what stands back (its edges have bit 7 set, and none where the front is beside it). Drips up to 3 px wide and 16 long have no edges: they stood
 * under the green stairs of 1/4 as rods. Nor have single pixels that stick out: under the marble stairs of 4/3 their tops were lit, a bright line at every tile. */
static uint8_t mk3[W3 * H3]; static int mk_as;
static int solid3(int x, int y, int W) { return mk3[y * W + x] >= mk_as; }
static int body3(int x, int y, int W) { return pl3[0][y * W + x] != 0; }      /* for how thick it is: as drawn, specks and all */
static void quad3(int x, int y, int len, int kind, int thick) { if (nq3 < V3_QUADS) { int16_t *q = quads + nq3++ * 4; q[0] = x; q[1] = y; q[2] = len; q[3] = kind | thick << 3 | (mk_as == 1 ? 128 : 0); } }
static void edges3_of(int W);
static void edges3(void) {
  int W = wide_w + 2 * V3_X; nq3 = 0;
  for (int i = 0; i < W * H3; i++) mk3[i] = !pl3[0][i] ? 0 : pl3[0][i] >> 16 & 1 ? 2 : 1;
  for (int y = 0; y < H3; y++) { uint8_t *m = mk3 + y * W; for (int x = 1; x < W;) { if (m[x] != 2 || m[x - 1] == 2) { x++; continue; } int s = x; while (x < W && m[x] == 2) x++; if (x < W && x - s < 4) memset(m + s, 3, x - s); } }
  for (int x = 0; x < W; x++) for (int y = 0; y < H3;) { if (mk3[y * W + x] != 3) { y++; continue; } int s = y; while (y < H3 && mk3[y * W + x] == 3) y++; int hangs = y - s <= 16 && y < H3 && mk3[y * W + x] != 2; for (int j = s; j < y; j++) mk3[j * W + x] = hangs ? 0 : 2; }     /* a post (9/17's window) is longer and keeps them, and a stair's nosing (2/3) stands on something */
  for (int y = 1; y < H3 - 1; y++) for (int x = 1; x < W - 1; x++) { uint8_t *m = mk3 + y * W + x; if (*m == 2 && m[-W] != 2 && m[W] != 2 && (m[-1] != 2 || m[1] != 2)) *m = 0; }
  mk_as = 2; edges3_of(W); if (back3) { mk_as = 1; edges3_of(W); }
  if (nw3 > V3_QUADS - nq3) nw3 = V3_QUADS - nq3;
  memcpy(quads + nq3 * 4, wquads, nw3 * 8);
}
static void edges3_of(int W) {
  for (int y = 1; y < H3; y++) {
    const uint8_t *a = mk3 + (y - 1) * W, *b = a + W;
#define FLAT(x) ({ int u = a[x] >= mk_as, l = b[x] >= mk_as; u == l || (u ? a[x] : b[x]) != mk_as ? -1 : l ? 0 : 1; })
    for (int x = 0; x < W;) {
      int k = FLAT(x); if (k < 0) { x++; continue; }
      int s = x, t = 15; while (x < W && FLAT(x) == k) {
        if (!((x - s) & 3)) { int d = 1; while (d < t && (k ? y - 1 - d >= 0 && body3(x, y - 1 - d, W) : y + d < H3 && body3(x, y + d, W))) d++; if (d < t) t = d; }
        x++; }
      quad3(s, y, x - s, k, t);
    }
  }
  for (int x = 1; x < W; x++) for (int y = 0; y < H3;) {
#define SIDE(y) ({ int l = solid3(x - 1, y, W), r = solid3(x, y, W); l == r || mk3[(y) * W + x - !r] != mk_as ? -1 : r ? 2 : 3; })
    int k = SIDE(y); if (k < 0) { y++; continue; }
    int s = y, t = 15; while (y < H3 && SIDE(y) == k) {
      if (!((y - s) & 3)) { int d = 1; while (d < t && (k == 2 ? x + d < W && body3(x + d, y, W) : x - 1 - d >= 0 && body3(x - 1 - d, y, W))) d++; if (d < t) t = d; }
      y++; }
    int kind = k; if (y - s <= 2 && s > 0 && y < H3) { int in = k == 2 ? x : x - 1; if (!solid3(in, s - 1, W)) kind = 4 + (k == 3); else if (!solid3(in, y, W)) kind = 6 + (k == 3); }
    quad3(x, s, y - s, kind, t);
  }
}

/* LOOKS (0.5): the same frame as three pictures for the light, depth and 3D views (LookRenderer.java), 8 px wider on each side.
 * w, the margin, the camera, the room; mean: the stone's mean brightness, 0-255. 0: this frame isn't a room. */
void look_set(int mode) { look_on = mode; }
int look_frame(LookInfo *o) {
  if (!look_on || !mg || !wide_w || !out_ok) return 0;
  o->w = wide_w + 2 * MG; o->pad = MG; o->plane = LOOK_PLANE; o->px = look_px; o->cl = look_cl;
  o->x = look_x; o->y = look_y; o->area = look_area; o->room = look_room;
  o->box = look_box; o->sea = look_sea; o->w3 = look3 ? wide_w + 2 * V3_X : 0; o->h3 = H3; o->veil = veil3; o->hung = hung3; o->saves = statue; o->rigid = rigid3; o->back = back3; o->nq = nq3; o->nw = nw3; o->q = quads;
  for (int i = 0; i < 4; i++) o->v3[i] = pl3[i];
  o->mean = look_n ? (int)(look_sum * 255 / ((long)look_n * (31 * 2 + 63 * 3 + 31))) : 0;
  return 1;
}

#ifdef WIDE_FAST                        /* the 3DS's quicker way to the same line */
#include "ctr/widefast.inc"
#endif
