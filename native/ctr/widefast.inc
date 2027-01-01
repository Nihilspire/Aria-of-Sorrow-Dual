/* widefast.inc - the wide picture at the 3DS's pace. Part of native/aoswide.c (at its end, with WIDE_FAST): its setup() decides everything, this only draws the same line with less
 * work. mGBA has drawn the GBA's own 240 columns already (mid), so where every layer keeps the room's shift those are copied, and only the new columns at the sides are made, and the
 * places the HUD and the names move from and to. Tiles are drawn eight pixels at a time, and a line with no windows is painted back to front, two layers deep where it blends.
 * tests/ctr/wide_same.py holds it against wide_line, picture for picture. No divide here: this CPU has none. */
#define FAST_HUD 112                     /* the HUD's frame and hearts: 14 map columns (setup looks that the rest is empty) */
static uint16_t stone_tab[160][2][(WIDE_MAX - 240) / 2 + 2]; static int stone_for = -1;
static void stone_make(void) {
  if (stone_for == (wide_w << 16 | room_w)) return;
  stone_for = wide_w << 16 | room_w; int d = (wide_w - room_w) / 2; if (d > (WIDE_MAX - 240) / 2 + 2) d = (WIDE_MAX - 240) / 2 + 2;
  for (int y = 0; y < 160; y++) for (int i = 0; i < d; i++) for (int k = 0; k < 2; k++) {
    uint32_t s = k ? wide_stone(i, wide_w - d + i, y) : wide_stone(d - i - 1, i, y);
    stone_tab[y][k][i] = (s >> 8 & 0xF800) | (s >> 5 & 0x7E0) | (s >> 3 & 0x1F);
  }
}

/* Where a layer's pixels go: 0 straight onto the line, over what is there; 1 the same, but remembering what lay under it (top2, bot2), for lines that blend; 2 into the layer's own buffer (bgl),
 * see-through ones too, for comp() to pick from: windows */
static uint32_t top2[WIDE_MAX], bot2[WIDE_MAX];                          /* what is on top of each column and what is under it: colour | which << 16 | see-through << 24 */
static uint16_t *to; static uint32_t to_id; static int to_51;             /* to_51: the cut-outs' colours, RGBA5551 (wideplanes.inc) */
static unsigned as51(unsigned v);
#define INLINE static inline __attribute__((always_inline))
INLINE void put(int way, uint32_t *o, int c, unsigned v) { if (!way) to[c] = v; else if (way == 1) { bot2[c] = top2[c]; top2[c] = v | to_id; } else o[c] = v | SOLID; }
/* columns c to end - 1 of a layer, from its pixel wx, wy on and rightwards. L NULL: out of the map in video memory, else out of the room's */
INLINE void run_(int way, const WideSrc *g, unsigned cnt, const Lay *L, uint32_t *o, int c, int end, int wx, int wy) {
  const uint8_t *vr = g->vram; unsigned cb = (cnt >> 2 & 3) * 0x4000;
  while (c < end) {
    int px = wx & 7, n = 8 - px, py = wy & 7; if (n > end - c) n = end - c;
    unsigned en = L ? entry(L, wx >> 3, wy >> 3) : vram_entry(vr, cnt, wx, wy); if (en & 0x800) py = 7 - py;
    int st = 1; if (en & 0x400) { px = 7 - px; st = -1; }
    wx += n;
    if (cnt & 0x80) { unsigned at = cb + (en & 1023) * 64 + py * 8; for (; n > 0; n--, c++, px += st) { unsigned v = at < 0x10000 ? vr[at + px] : 0; if (v) put(way, o, c, g->pal565[v]); else if (way == 2) o[c] = 0; } continue; }
    unsigned at = cb + (en & 1023) * 32 + py * 4; uint32_t bits = at < 0x10000 ? *(const uint32_t *)(vr + at) : 0;
    if (!bits) { if (way == 2) memset(o + c, 0, (size_t)n * 4); c += n; continue; }
    const uint16_t *pal = g->pal565 + (en >> 12) * 16;
    if (st > 0) { bits >>= px * 4; do { unsigned v = bits & 15; bits >>= 4; if (v) put(way, o, c, pal[v]); else if (way == 2) o[c] = 0; c++; } while (--n > 0); }
    else { bits <<= (7 - px) * 4; do { unsigned v = bits >> 28; bits <<= 4; if (v) put(way, o, c, pal[v]); else if (way == 2) o[c] = 0; c++; } while (--n > 0); }
  }
}
/* a layer drawn into its buffer by the picture's own code, put where the others go */
static void from_buffer(int way, int n, int a, int b) { const uint32_t *o = bgl[n] + PAD; if (way < 2) for (int c = a; c < b; c++) if (o[c]) put(way, NULL, c, to_51 ? as51(o[c] & 0xFFFF) : o[c] & 0xFFFF); }
/* one layer's columns a to b - 1, as draw_bg draws them. Mosaic goes to draw_bg itself (the game leaves its bit on and its size at none) */
INLINE void bg_(int way, const WideSrc *g, int n, int y, int e, int a, int b) {
  unsigned cnt = r16(g->io + 8 + n * 2); Lay *L = &lay[n];
  if ((cnt & 0x40) && (g->io[0x4C])) { lo_c = a; hi_c = b; draw_bg(g, n, y, e); from_buffer(way, n, a, b); return; }
  int x0 = near512(r16(g->io + 0x10 + n * 4) & 511, L->x0), wy = near512(r16(g->io + 0x12 + n * 4) & 511, L->y0) + y; uint32_t *o = bgl[n] + PAD;
#define PIECE(A, B, S) do { int a_ = (A) > a ? (A) : a, b_ = (B) < b ? (B) : b; if (b_ > a_) run_(way, g, cnt, NULL, o, a_, b_, x0 + a_ + (S), wy); } while (0)
  if (!n && !L->world) {                                                /* the HUD and the names: 240 columns, moved */
    if (way == 2) memset(o + a, 0, (size_t)(b - a) * 4);
    if ((name_l || name_r) && wy >= 18 * 8) { PIECE(0, name_l, 0); PIECE(wide_w - name_r, wide_w, -2 * e); return; }
    if (hud_spread && plate_r && (wy & 255) < 40) { PIECE(0, 240 - plate_r, 0); PIECE(wide_w - plate_r, wide_w, -2 * e); return; }
    int s = hud_spread && (wy & 255) < 40 ? 0 : main_s - e; PIECE(-s > 0 ? -s : 0, 240 - s < wide_w ? 240 - s : wide_w, s); return;
  }
  if (!L->world) { run_(way, g, cnt, NULL, o, a, b, x0 + a + L->s - e, wy); return; }
  int turn = L->bw * 32, loop = L->loop || ((x0 < 0 || x0 + 240 > turn) && n != main_n), w = n == main_n || room_w < wide_w ? room_w : L->lim;
  int wm = L->bh == 8 && (wy < 0 || wy >= 256) ? wy & 255 : wy;
  for (int c = a; c < b;) {
    int sx = c + L->s - e, run = b - c, x = x0 + sx;
    if (loop) {
      if (sx < 0 || sx >= 240) {                                         /* round the sky's own end */
        if (sx < 0 && run > -sx) run = -sx;
        while (x < 0) x += turn;
        while (x >= turn) x -= turn;
        if (run > turn - x) run = turn - x;
        sx = x - x0;
      }
    } else if (x < 0 || x >= w) {                                        /* past the room's end: mirrored */
      int m = x < 0 ? -1 - x - x0 : 2 * w - 1 - x - x0; if (x < 0 && run > -x) run = -x;
      for (int i = 0; i < run; i++, m--) {
        int live = m >= 0 && m < 240, yy = live ? wy : wm; unsigned v = tile_px(g->vram, g->pal, cnt, live ? vram_entry(g->vram, cnt, x0 + m, wy) : entry(L, (x0 + m) >> 3, wm >> 3), x0 + m, yy);
        if (v) put(way, o, c + i, to_51 ? as51(v & 0xFFFF) : v & 0xFFFF); else if (way == 2) o[c + i] = 0;
      }
      c += run; continue;
    } else if (run > w - x) run = w - x;
    if (sx < 0 && run > -sx) run = -sx; else if (sx >= 0 && sx < 240 && run > 240 - sx) run = 240 - sx;
    int live = sx >= 0 && sx < 240; run_(way, g, cnt, live ? NULL : L, o, c, c + run, x0 + sx, live ? wy : wm); c += run;
  }
}
static __attribute__((noinline)) void bg0(const WideSrc *g, int n, int y, int e, int a, int b) { bg_(0, g, n, y, e, a, b); }
static __attribute__((noinline)) void bg1(const WideSrc *g, int n, int y, int e, int a, int b) { bg_(1, g, n, y, e, a, b); }
static __attribute__((noinline)) void bg2(const WideSrc *g, int n, int y, int e, int a, int b) { bg_(2, g, n, y, e, a, b); }

/* the sprites that reach the columns a to b - 1 or p to q - 1. As draw_obj; whether any is see-through or a window comes back */
static struct { short i, y0, y1; } spr[128]; static int nspr;
static void list_obj(const WideSrc *g) {                                /* once a frame: the game writes its sprites in the vertical blank */
  nspr = 0;
  for (int i = 0; i < 128; i++) {
    unsigned a0 = r16(g->oam + i * 8), a1 = r16(g->oam + i * 8 + 2); int sh = a0 >> 14; if ((a0 & 0x300) == 0x200 || sh == 3 || (a0 >> 10 & 3) == 3) continue;
    int bh = OBH[sh][a1 >> 14] << ((a0 & 0x300) == 0x300), oy = a0 & 255; if (oy + bh > 256) oy -= 256;
    if (oy >= 160 || oy + bh <= 0 || (!a0 && a1 == 0x1E0 && !r16(g->oam + i * 8 + 4))) continue;
    spr[nspr].i = i; spr[nspr].y0 = oy; spr[nspr++].y1 = oy + bh;
  }
}
static int f_planes; static int ob_prio, ob_lo, ob_hi;                                       /* the priorities on this line, and its columns with sprites */
static int fast_obj(const WideSrc *g, int y, int e, int a, int b, int p, int q) {
  const uint8_t *oam = g->oam; unsigned dc = r16(g->io); int odd = 0, off = e - main_s;
  if (ob_hi > ob_lo) memset(obl + PAD + ob_lo, 0, (size_t)(ob_hi - ob_lo) * 4);
  if (dc & 0x8000) memset(objw + PAD, 0, wide_w);
  ob_prio = 0; ob_lo = wide_w; ob_hi = 0;
  if (!(dc & 0x1000)) return 0;
  int one_d = dc & 0x40;
  for (int k = 0; k < nspr; k++) {
    if (y < spr[k].y0 || y >= spr[k].y1) continue;
    int i = spr[k].i; unsigned a0 = r16(oam + i * 8);
    unsigned a1 = r16(oam + i * 8 + 2); int sh = a0 >> 14, sz = a1 >> 14, mode = a0 >> 10 & 3; if (sh == 3 || mode == 3) continue;
    int w = OBW[sh][sz], h = OBH[sh][sz], bw = w, bh = h, oy = a0 & 255;
    if ((a0 & 0x300) == 0x300) { bw *= 2; bh *= 2; }
    if (oy + bh > 256) oy -= 256;
    int ly = y - oy; if (ly < 0 || ly >= bh) continue;
    unsigned a2 = r16(oam + i * 8 + 4); if (!a0 && a1 == 0x1E0 && !a2) continue;
    int ox = a1 & 511; if (ox >= 340) ox -= 512;
    int pr = a2 >> 10 & 3, hp = hud_spread && HP_DIGIT(i, a2) && !pr && !(a0 & 0x100) && w == 8 && h == 8 && oy == 6 && ox < 40, x0 = ox + (hp ? 0 : off), x1 = x0 + bw;
    if (!((x0 < b && x1 > a) || (x0 < q && x1 > p))) continue;
    if (mode) odd = 1;
    ob_prio |= 1 << pr; if (x0 < ob_lo) ob_lo = x0 > 0 ? x0 : 0; if (x1 > ob_hi) ob_hi = x1 < wide_w ? x1 : wide_w;
    if ((a0 & 0x3100) || mode == 2) {                                   /* turned, mosaic, 256 colours, a window: pixel by pixel, as draw_obj has it */
      const uint8_t *vr = g->vram; unsigned mos = r16(g->io + 0x4C); int tile = a2 & 1023, c8 = a0 & 0x2000, aff = a0 & 0x100;
      int mh = a0 & 0x1000 ? (mos >> 8 & 15) + 1 : 1, mv = a0 & 0x1000 ? (mos >> 12 & 15) + 1 : 1; if (mv > 1) { ly = (y - y % mv) - oy; if (ly < 0) ly = 0; }
      int pa = 256, pb = 0, pc = 0, pd = 256; if (aff) { const uint8_t *m = oam + (a1 >> 9 & 31) * 32; pa = (int16_t)r16(m + 6); pb = (int16_t)r16(m + 14); pc = (int16_t)r16(m + 22); pd = (int16_t)r16(m + 30); }
      for (int x = x0 < 0 ? -x0 : 0; x < bw; x++) {
        int c = x0 + x; if (c >= wide_w) break; c += PAD;
        int px = x, py = ly; if (mh > 1) { int scr = ox + x; px = scr >= 0 ? (scr - scr % mh) - ox : x; if (px < 0) px = 0; }
        if (aff) { int dx = px - bw / 2, dy = ly - bh / 2; px = ((pa * dx + pb * dy) >> 8) + w / 2; py = ((pc * dx + pd * dy) >> 8) + h / 2; if (px < 0 || py < 0 || px >= w || py >= h) continue; }
        else { if (a1 & 0x1000) px = w - 1 - px; if (a1 & 0x2000) py = h - 1 - py; }
        unsigned t = tile, v;
        if (c8) { t = (one_d ? t + (py >> 3) * (w >> 3) * 2 : (t & ~1) + (py >> 3) * 32) + (px >> 3) * 2; v = vr[0x10000 + ((t * 32 + (py & 7) * 8 + (px & 7)) & 0x7FFF)]; }
        else { t += (one_d ? (py >> 3) * (w >> 3) : (py >> 3) * 32) + (px >> 3); v = vr[0x10000 + ((t * 32 + (py & 7) * 4 + ((px & 7) >> 1)) & 0x7FFF)] >> ((px & 1) * 4) & 15; }
        if (!v) continue;
        if (mode == 2) { objw[c] = 1; continue; }
        if (obl[c] && (int)(obl[c] >> 20 & 3) <= pr) continue;
        obl[c] = c565(g->pal[256 + (c8 ? v : (a2 >> 12) * 16 + v)]) | SOLID | (unsigned)pr << 20 | (mode == 1) << 24 | (unsigned)hp << 25;
      }
      continue;
    }
    if (a1 & 0x2000) ly = h - 1 - ly;
    unsigned t = (a2 & 1023) + (one_d ? (ly >> 3) * (w >> 3) : (ly >> 3) * 32), flags = SOLID | (unsigned)pr << 20 | (mode == 1) << 24 | (unsigned)hp << 25; const uint16_t *pal = g->pal565 + 256 + (a2 >> 12) * 16; int flip = a1 & 0x1000;
    if ((dull_rows >> (a2 >> 12) & 1) && !((spit_rows >> (a2 >> 12) & 1) && w == 16 && h == 8)) flags |= 1u << 26;
    for (int k = 0; k < w; k += 8) {
      int c = x0 + (flip ? w - 8 - k : k); if (c <= -8 || c >= wide_w) continue;
      uint32_t bits = *(const uint32_t *)(g->vram + 0x10000 + (((t + (k >> 3)) * 32 + (ly & 7) * 4) & 0x7FFF)); if (!bits) continue;
      for (int j = 0; j < 8; j++) {
        unsigned v = bits >> ((flip ? 7 - j : j) * 4) & 15; int cc = c + j; if (!v || cc < 0 || cc >= wide_w) continue;
        uint32_t *d = &obl[cc + PAD]; if (*d && (int)(*d >> 20 & 3) <= pr) continue;
        *d = pal[v] | flags;
      }
    }
  }
  return odd;
}

/* ctl: what may be drawn there, as col_ctl has it (0x3F: everything); ways 0 and 1 only, way 2 asks for each column */
static void fast_span(const WideSrc *g, int y, int e, int a, int b, const int *on, uint16_t *row, int way, unsigned ctl) {
  if (a >= b) return;
  int turned = (r16(g->io) & 7) == 1;
  if (way == 2) {
    for (int n = 0; n < 4; n++) if (on[n]) { if (turned && n == 2) { lo_c = a; hi_c = b; draw_affine(g, y, e); } else bg2(g, n, y, e, a, b); }
    int hud, cl; for (int c = a; c < b; c++) { unsigned v = comp(c + PAD, col_ctl(g, c, e), 0, &hud, &cl); row[c] = v; top2[c] = v | (hud ? 0 : f_planes ? cx.tl == 4 ? 4 | ((obl[c + PAD] >> 16 & 0x730) & ~7u) : cx.tl ? cx.tl : lay[0].world ? 6 : 5 : 5) << 16; }
    return;
  }
  int k = cx.no - 1; const uint32_t *os = obl + PAD; unsigned bc = ctl & 32 ? cx.bc : cx.bc & ~63u, bd = cx.backdrop; to = row;
  if (!way) { if (cx.fx == 2 && (bc & 32)) bd = lighter(bd, cx.ey); else if (cx.fx == 3 && (bc & 32)) bd = darker(bd, cx.ey); for (int c = a; c < b; c++) row[c] = bd; }
  else for (int c = a; c < b; c++) { top2[c] = bd | 5 << 16; bot2[c] = 0; }
  int oa = a > ob_lo ? a : ob_lo, oz = b < ob_hi ? b : ob_hi;
  for (int p = 3; p >= 0; p--) {
    for (; k >= 0 && cx.prio[k] == p; k--) {
      int n = cx.order[k]; to_id = (uint32_t)n << 16; if (!(ctl >> n & 1)) continue;
      if (turned && n == 2) { lo_c = a; hi_c = b; draw_affine(g, y, e); from_buffer(way, n, a, b); } else if (way) bg1(g, n, y, e, a, b); else bg0(g, n, y, e, a, b);
    }
    if (!(ob_prio >> p & 1) || !(ctl & 16)) continue;
    if (!way) { for (int c = oa; c < oz; c++) if (os[c] && (int)(os[c] >> 20 & 3) == p) row[c] = os[c]; }
    else for (int c = oa; c < oz; c++) { uint32_t v = os[c]; if (v && (int)(v >> 20 & 3) == p) { bot2[c] = top2[c]; top2[c] = (v & 0x730FFFF) | 4 << 16; } }
  }
  if (!way) return;
  uint32_t at = ~0u, bt = ~0u, was = 0;                                  /* runs of one colour are common: skies, mist */
  for (int c = a; c < b; c++) {
    uint32_t t = top2[c], u = bot2[c]; unsigned tl = t >> 16 & 7, v = t & 0xFFFF; int semi = t >> 24 & 1;
    if (!semi && !(bc >> tl & 1)) { row[c] = v; continue; }
    if (t == at && u == bt) { row[c] = was; continue; }
    int t2 = tl != 5 && (bc >> (8 + (u >> 16 & 7)) & 1);
    if (semi && t2) v = mix(cx.ea, v, cx.eb, u & 0xFFFF);
    else if (bc >> tl & 1) { if (cx.fx == 1) { if (t2) v = mix(cx.ea, v, cx.eb, u & 0xFFFF); } else if (cx.fx == 2) v = lighter(v, cx.ey); else if (cx.fx == 3) v = darker(v, cx.ey); }
    at = t; bt = u; row[c] = was = v;
  }
}

/* A line with windows (every box of text, and the first fight): between the windows' sides the rules are the same, so each stretch is painted as a line of its own.
 * Windows made of sprites still ask for each column. */
static void win_spans(const WideSrc *g, int y, int e, int a, int b, const int *on, uint16_t *row, unsigned blends) {
  if (a >= b) return;
  int at[6], n = 0, move = e - main_s; at[n++] = a;
  for (int w = 0; w < 2; w++) if (w ? win.w1 : win.w0) { unsigned r = r16(g->io + 0x40 + w * 2); at[n++] = (int)(r >> 8) + move; at[n++] = (int)(r & 255) + move; }
  for (int i = 1; i < n; i++) for (int j = i; j > 1 && at[j - 1] > at[j]; j--) { int t = at[j]; at[j] = at[j - 1]; at[j - 1] = t; }
  at[n] = b;
  for (int i = 0; i < n;) {
    int c = at[i] > a ? at[i] : a, j = i + 1; if (c >= b) break;
    unsigned ctl = col_ctl(g, c, e); int z = 0;
    for (;; j++) { z = j < n && at[j] < b ? at[j] : b; if (z >= b || (z > c && col_ctl(g, z, e) != ctl)) break; }
    fast_span(g, y, e, c, z, on, row, (blends & 1) || (ctl & 32 && blends & 2), ctl); i = j;
  }
}

#include "wideplanes.inc"
static unsigned as51(unsigned v) { return to51(plane_lut ? plane_lut[v] : v); }
/* the save rooms' colours, held still (calm_look), in both of the line's palettes */
static const WideSrc *calmed5(const WideSrc *g) {
  static WideSrc s; static uint16_t pal[512]; if (!calm_n) return g;
  s = *g; memcpy(pal, g->pal565, sizeof pal); for (int i = 0; i < 256; i++) if (calm[i].back > 2 && g->pal[i] == calm[i].now) pal[i] = c565(calm[i].mid);
  s.pal565 = pal; return &s;
}

/* Before mGBA draws line y: 1 when none of its 240 pixels will be used, so that it needn't draw them. Then wide_line_fast, after it. */
static int f_l, f_r, f_on[4], f_go;
int wide_line_first(const WideSrc *g, int y) {
  f_go = 0; if (!wide_w) return 0;
  if (look_on) return 0;
  if (y == 0) {
    out_ok = wp_ok = 0; setup(g); if (frame_ok) { list_obj(g); if (room_w < wide_w) stone_make(); }
    f_planes = planes && plane_to && frame_ok; dull_too = f_planes; calm_too = f_planes && (planes & WP_CALM); calm_look(g); dull_look(g); if (f_planes) planes_setup(g);
  }
  if (!frame_ok) return 0;
  const uint8_t *io = g->io; unsigned dc = r16(io); int e = (wide_w - 240) / 2, W = wide_w, *on = f_on;
  if ((dc & 7) > 1) { frame_ok = 0; return 0; }
  lines_ok++; if (y == 159 && lines_ok == 160) out_ok = 1;
  f_go = 1; if (dc & 0x80) return f_planes;
  if (f_planes) { for (int n = 0; n < 4; n++) on[n] = (dc >> (8 + n) & 1) && !((dc & 7) == 1 && n == 3); f_l = f_r = W; return 1; }
  int same = 1, m0 = e - main_s;
  for (int n = 0; n < 4; n++) {
    on[n] = dc >> (8 + n) & 1; if ((dc & 7) == 1 && n == 3) on[n] = 0;
    if (!on[n]) continue;
    const Lay *L = &lay[n]; if (L->s != main_s) same = 0;
    if (L->world) { int x0 = near512(r16(io + 0x10 + n * 4) & 511, L->x0), w = n == main_n || room_w < W ? room_w : L->lim; if (!L->loop && (x0 < 0 || x0 + 240 > w) && !(n != main_n && (x0 < 0 || x0 + 240 > L->bw * 32))) same = 0; }
  }
  /* what has to be drawn: 0 to l, r to W; between them mGBA's columns are right */
  int l = m0, r = m0 + 240;
  if (!same || l < 0) { l = same && l < 0 ? 0 : W; if (!same) r = W; }
  if (r > W) r = W;
  if (same && on[0] && !lay[0].world) {
    int hx = r16(io + 0x10) & 511, row0 = near512(r16(io + 0x12) & 511, lay[0].y0) + y;
    if (hud_spread && ((row0 & 255) < 40 || (y >= 6 && y < 14))) { int k = hx ? W : FAST_HUD; if (main_s != e) { if (l < k) l = k; if (l < m0 + k) l = m0 + k; } }
    if (hud_spread && plate_r && (row0 & 255) < 40) { int k = m0 + 240 - plate_r < W - plate_r ? m0 + 240 - plate_r : W - plate_r; if (r > k) r = k; }
    if ((name_l || name_r) && row0 >= 18 * 8) { int k = m0 > 0 ? m0 + name_l : name_l; if (name_l && l < k) l = k; k = m0 + 240 - name_r < W - name_r ? m0 + 240 - name_r : W - name_r; if (name_r && r > k) r = k; }
  }
  if (l > W) l = W; if (r < 0) r = 0; if (l > r) { l = W; r = W; }
  f_l = l; f_r = r; return l >= r;
}
/* mid: mGBA's own 240 pixels of the line, finished */
void wide_line_fast(const WideSrc *g, int y, const uint16_t *mid) {
  if (look_on) { wide_line(g, y); return; }                             /* the looks and the 3D view want every column, and what each pixel is */
  if (!f_go) return;
  const uint8_t *io = g->io; unsigned dc = r16(io); uint16_t *row = out + y * wide_w; int e = (wide_w - 240) / 2, W = wide_w, l = f_l, r = f_r, m0 = e - main_s; const int *on = f_on;
  if (dc & 0x80) { memset(row, 0xFF, (size_t)W * 2); if (f_planes) { planes_blank(y); if (y == 159 && out_ok) planes_end(); } return; }
  if (f_planes) g = calmed5(g);
  unsigned bc = r16(io + 0x50), al = r16(io + 0x52); int ey = r16(io + 0x54) & 31, ea = al & 31, eb = al >> 8 & 31;
  if (ey > 16) ey = 16; if (ea > 16) ea = 16; if (eb > 16) eb = 16;
  int fx = bc >> 6 & 3, wins = dc & 0xE000, odd = fast_obj(g, y, e, 0, l, r, W);
  win.w0 = win.w1 = 0; if (dc & 0x2000) win.w0 = in_range(r16(io + 0x44), y, 228); if (dc & 0x4000) win.w1 = in_range(r16(io + 0x46), y, 228);
  win.on = wins != 0; win.wi = r16(io + 0x48); win.wo = r16(io + 0x4A);
  cx.no = 0; unsigned used = 0x10;
  for (int p = 0; p < 4; p++) for (int n = 0; n < 4; n++) if (on[n] && (int)(r16(io + 8 + n * 2) & 3) == p) { cx.prio[cx.no] = p; cx.order[cx.no++] = n; used |= 1u << n; }
  cx.bc = bc; cx.ea = ea; cx.eb = eb; cx.ey = ey; cx.fx = fx; cx.backdrop = c565(g->pal[0]); cx.hud_far = on[0] && !lay[0].world; thin_play = 0;
  int way = wins ? 2 : f_planes || odd || (fx && (bc & used)) || room_w < W;        /* 0 nothing blends. (Beside a one-screen room it matters what is on top: the HUD goes over the stone) */
  int d = room_w < W ? (W - room_w) / 2 : 0; if (l < d) l = d; if (r > W - d) r = W - d; if (l > r) l = r;
  if (f_planes && !wins && !odd && !(fx && (bc & used))) { planes_plain(g, y, e, d); if (y == 159 && out_ok) planes_end(); return; }
  if (wins && !(dc & 0x8000)) {
    unsigned blends = (f_planes || odd || room_w < W) | (fx && (bc & used) ? 2 : 0); way = 1;
    win_spans(g, y, e, 0, l, on, row, blends); win_spans(g, y, e, r, W, on, row, blends);
  }
  else { fast_span(g, y, e, 0, l, on, row, way, 0x3F); fast_span(g, y, e, r, W, on, row, way, 0x3F); }
  if (r > l) memcpy(row + l, mid + l - m0, (size_t)(r - l) * 2);
  if (d) {                                                              /* the stone beside a one-screen room, but not over the HUD */
    int dark = fx == 3 && (bc >> main_n & 1);
    for (int k = 0; k < 2; k++) for (int i = 0; i < d; i++) {
      int c = k ? W - d + i : i; uint32_t t = top2[c]; unsigned id = t >> 16 & 7;
      if (id == 4 ? !(t >> 25 & 1) : id || (way < 2 && !cx.hud_far)) row[c] = dark ? darker(stone_tab[y][k][i], ey) : stone_tab[y][k][i];
    }
  }
  if (f_planes) {
    planes_mixed(y, e, row, way, d, lay[play_n].world && fx == 1 && (bc >> play_n & 1) && ea < 16);
    if (y == 159 && out_ok) planes_end();
  }
}
