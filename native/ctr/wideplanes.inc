/* wideplanes.inc - LOOKS on the 3DS. Part of native/aoswide.c with WIDE_FAST, taken in by widefast.inc.
 * Its GPU has no pixel shaders, so what LookRenderer works out for each pixel is split up: this cuts the finished line into four pictures one behind the other (the far sky, the wall, what
 * stands in front with the sprites, and the HUD), and top.c lights, moves and stacks them. Put back on top of each other they are the wide picture to the pixel (tests/ctr/planes_same.py),
 * as long as WP_WATER is off. A pixel is RGBA5551. What is known to lie under a sprite goes into the picture behind it; behind stone the wall goes on 8 px, mirrored, as on Android. */
static int planes; static uint16_t *plane_to; static const uint16_t *plane_lut; static WidePlanes wp, wp_done; static int wp_ok;
static uint64_t cell_was[32][64]; static uint32_t cell_tag[32][64]; static uint32_t cell_room; static uint8_t cell_beat;
static uint8_t sol[WIDE_MAX + 8], wet_[WIDE_MAX + 8];                   /* this line's solid columns and its water */
static uint64_t sol8[WIDE_MAX / 8 + 2]; static int sol_tx, sol_ty;      /* the solid cells along the line, looked up once in 8 lines */
static uint16_t pal51[512], pal_was[512], tmp5[WIDE_MAX + 8]; static int pal_new; static const uint16_t *pal_lut;
static uint32_t lit_sum[WP_LH][WP_LW][3]; static uint8_t emit[4][32768], emit_ok; static long mean_sum; static int mean_n; static unsigned wp_tick;
static uint8_t pfd[WIDE_MAX], pwd[WIDE_MAX];
static const uint8_t SHINE8[12] = { 4, 6, 3, 8, 8, 2, 3, 8, 5, 7, 2, 2 };                     /* how much a floor shines, by area (LookRenderer's SHINE), in eighths */
static const int8_t SINE[64] = { 0, 12, 25, 37, 49, 60, 71, 81, 90, 98, 106, 112, 117, 122, 125, 126, 127, 126, 125, 122, 117, 112, 106, 98, 90, 81, 71, 60, 49, 37, 25, 12,
  0, -12, -25, -37, -49, -60, -71, -81, -90, -98, -106, -112, -117, -122, -125, -126, -127, -126, -125, -122, -117, -112, -106, -98, -90, -81, -71, -60, -49, -37, -25, -12 };

void wide_planes(int on) { planes = on; }
void wide_planes_to(uint16_t *o, const uint16_t *lut) { plane_to = o; plane_lut = lut; }
int wide_planes_info(WidePlanes *o) { if (!wp_ok) return 0; *o = wp_done; return 1; }

static float sstep(float a, float b, float x) { x = (x - a) / (b - a); return x < 0 ? 0 : x > 1 ? 1 : x * x * (3 - 2 * x); }
/* LookRenderer's EMIT, a table: how much of its colour a pixel gives as light. 0 a sprite, 1 a see-through one, 2 stone (in quarters), 3 the far sky (in 32nds) */
static void emit_make(void) {
  if (emit_ok) return;
  emit_ok = 1;
  for (int i = 0; i < 32768; i++) {
    float r = (i >> 10) / 31.f, g = (i >> 5 & 31) / 31.f, b = (i & 31) / 31.f, mx = r > g ? r : g, mn = r < g ? r : g; if (b > mx) mx = b; if (b < mn) mn = b;
    float warm = sstep(.62f, .85f, r) * sstep(.30f, .50f, r - b) * sstep(.18f, .42f, g), cool = r >= .72f ? 0 : sstep(.65f, .9f, mx) * sstep(.5f, .7f, g) * sstep(.2f, .4f, mx - mn), l = .3f * r + .55f * g + .15f * b;
    float s = warm > cool ? warm : cool, v = sstep(.35f, .85f, mx) * (.25f + .55f * sstep(.55f, .8f, r)), w = warm * sstep(.75f, .95f, r); if (v < s) v = s; if (w < cool * .2f) w = cool * .2f;
    emit[0][i] = (uint8_t)(s * 255); emit[1][i] = (uint8_t)(v * 255); emit[2][i] = (uint8_t)(w * .22f * 4 * 255); emit[3][i] = (uint8_t)(sstep(.25f, .8f, l) * .022f * 32 * 255);
  }
}
/* what setup() works out for LOOKS on Android, as much of it as is used here */
static void planes_setup(const WideSrc *g) {
  const uint8_t *ew = g->ewram, *io = g->io; int mk = EW(LIVE(main_n))[0x18], pr[4]; for (int n = 0; n < 4; n++) pr[n] = r16(io + 8 + n * 2) & 3;
  play_n = main_n; emit_make(); wp_tick++;
  for (int n = 0; n < 4; n++) {
    int before = pr[n] < pr[play_n] || (pr[n] == pr[play_n] && n < play_n);
    if (!n) role[n] = lay[n].world ? R_VEIL : R_NONE; else if (n == play_n) role[n] = lay[n].world ? R_PLAY : R_FRONT;
    else if (n < 3 && ROOMY(n)) role[n] = before ? R_FRONT : R_WALL; else role[n] = before ? R_VEIL : R_FAR;
  }
  const Lay *P = &lay[play_n]; int e = (wide_w - 240) / 2;
  if (P->world) { uint32_t meta = r32(EW(LIVE(play_n))); unpack_coll(g->rom, r32(g->rom + (meta - 0x08000000) + 8)); }
  look_area = EW(0x0200009E)[0]; look_room = EW(0x0200009F)[0]; look_sea = -1;
  for (unsigned i = 0; i < sizeof SEA / sizeof *SEA; i++) if (SEA[i].area == look_area && SEA[i].room == look_room) look_sea = SEA[i].row - lay[SEA[i].bg].y0;
  wp.w = wide_w; wp.x = P->x0 - e + main_s; wp.y = P->y0; wp.area = look_area; wp.room = look_room;
  memset(lit_sum, 0, sizeof lit_sum); mean_sum = mean_n = 0; memset(pfd, 16, sizeof pfd); memset(pwd, 16, sizeof pwd); sol_ty = -99999; pal_new = 1;
  cell_beat++; uint32_t cr = (uint32_t)look_area << 16 | (uint32_t)look_room << 4 | (uint32_t)play_n | 1u << 31; if (cr != cell_room) { cell_room = cr; memset(cell_tag, 0, sizeof cell_tag); }
}
static void planes_blank(int y) {                                        /* the screen is off: all white, and flat */
  uint16_t *o = plane_to + y * WP_STRIDE; memset(o, 0, WP_STRIDE * 2); memset(o + WP_STRIDE / 2, 0, WP_STRIDE);
  o += 160 * WP_STRIDE; memset(o, 0, WP_STRIDE); memset(o + WP_STRIDE / 2 + WP_M, 0xFF, (size_t)wide_w * 2);
}
static inline unsigned to51(unsigned v) { return (v & 0xFFC0) | (v & 31) << 1 | 1; }
/* the columns of p that have nothing in them, up to 8 in from where something is: mirrored. The wall only goes on behind what stands in front (f, h), not over the sky */
INLINE void grow_(uint16_t *p, const uint16_t *f, const uint16_t *h, int n) {
  for (int c = 0; c < n;) {
    if (p[c]) { c++; continue; }
    int a = c; while (c < n && !p[c]) c++;
    int L = c - a, k = a < WP_M ? a : WP_M, q = n - c < WP_M ? n - c : WP_M, half = (L + 1) / 2; if (a && c < n) { if (k > half) k = half; if (q > half) q = half; } else { if (k > L) k = L; if (q > L) q = L; }
    for (int i = 0; i < k; i++) { if ((f && !f[a + i] && !h[a + i]) || !p[a - 1 - i]) break; p[a + i] = p[a - 1 - i]; }
    for (int i = 0; i < q; i++) { if ((f && !f[c - 1 - i] && !h[c - 1 - i]) || !p[c + i]) break; if (!p[c - 1 - i]) p[c - 1 - i] = p[c + i]; }
  }
}
static __attribute__((noinline)) void grow_wall(uint16_t *p, const uint16_t *f, const uint16_t *h, int n) { grow_(p, f, h, n); }
static __attribute__((noinline)) void grow_far(uint16_t *p, int n) { grow_(p, NULL, NULL, n); }
/* one of the light's samples: a pixel in 8 says enough */
static inline void lit_at(int y, int c, unsigned v51, const uint8_t *t, unsigned sh) {
  unsigned i = v51 >> 1, s = t[i]; if (!s) return;
  uint32_t *l = lit_sum[y >> 3][c >> 3]; l[0] += (i >> 10) * s >> sh; l[1] += (i >> 5 & 31) * s >> sh; l[2] += (i & 31) * s >> sh;
}
#define SAMPLED(y, c) (!((y) & 1) && ((c) & 3) == ((y) & 2) + 1)
static inline void mean_at(unsigned v51) { mean_sum += (v51 >> 11) * 2 + (v51 >> 6 & 31) * 6 + (v51 >> 1 & 31); mean_n++; }
/* the solid cells, kept from picture to picture: each is looked up anew one picture in eight (a broken wall changes them). It only says which cut-out a pixel goes to, never its colour */
static uint64_t cell_kept(const Lay *P, int tx, int ty) {
  int i = ty & 31, j = tx & 63; uint32_t t = (uint32_t)(tx & 0xFFF) << 12 | (uint32_t)(ty & 0xFFF) | 1u << 31;
  if (cell_tag[i][j] != t || ((tx + ty * 3 + cell_beat) & 7) == 0) { cell_tag[i][j] = t; cell_was[i][j] = cell_bits(P, tx, ty); }
  return cell_was[i][j];
}
static void solids(int y, int e) {
  const Lay *P = &lay[play_n]; int W = wide_w, W2 = planes & WP_WATER; if (!P->world) { memset(sol, 0, W); memset(wet_, 0, W); return; }
  int wx = P->x0 - e + P->s, wy = P->y0 + y, tx = wx >> 3, ty = wy >> 3, px = wx & 7;
  if (ty != sol_ty || tx != sol_tx) { sol_ty = ty; sol_tx = tx; for (int i = 0; i <= W / 8; i++) sol8[i] = cell_kept(P, tx + i, ty); }
  for (int c = 0, i = 0; c < W; i++) {
    int n = 8 - px; if (n > W - c) n = W - c; unsigned f = (unsigned)(sol8[i] >> ((wy & 7) * 8)) & 255; f >>= px; px = 0;
    if (W2) memset(wet_ + c, cell_water(P, wx + c, wy), n);
    if (!f) memset(sol + c, 0, n); else for (int k = 0; k < n; k++) sol[c + k] = f >> k & 1;
    c += n;
  }
}
static int kind_of(int n, int thin) { return !n && !lay[0].world ? 3 : role[n] == R_FAR ? 0 : role[n] == R_WALL ? thin ? 5 : 1 : role[n] == R_PLAY ? 4 : role[n] == R_FRONT ? 2 : 6; }     /* 0 far, 1 wall, 2 front, 3 flat, 4 wall or front as it is solid, 5 the same in the wall's layer, 6 mist */
/* what is seen at column o of a finished line, but for the HUD: 0 when that covers it */
static inline unsigned seen(int up, int o) {
  const uint16_t *f = plane_to + up * WP_STRIDE + WP_M + o; const uint16_t *h = f + 160 * WP_STRIDE;
  return h[WP_STRIDE / 2] ? 0 : h[0] ? h[0] : f[WP_STRIDE / 2] ? f[WP_STRIDE / 2] : f[0];
}
static inline unsigned blend51(unsigned a, unsigned b, unsigned k) {     /* k eighths of b */
  return ((((a & 0xF83E) * (8 - k) + (b & 0xF83E) * k) >> 3) & 0xF83E) | ((((a & 0x7C0) * (8 - k) + (b & 0x7C0) * k) >> 3) & 0x7C0) | 1;
}
/* a polished floor: what stands on it lies in it. stone: this column's pixel of front is the ground's own */
static inline unsigned shone(int y, int c, unsigned v, int dd, int shine) {
  int up = y - 2 * dd + 1; if (dd >= 16 || up < 0) return v;
  unsigned m = seen(up, c); if (!m) return v;
  unsigned q = shine * (16 - dd) * ((m >> 5 & 63) + 24) >> 11; return q ? blend51(v, m, q > 7 ? 7 : q) : v;
}
static void planes_sides(uint16_t *far_, uint16_t *wall, int W) { for (int i = 0; i < WP_M; i++) { far_[-1 - i] = far_[i]; wall[-1 - i] = wall[i]; far_[W + i] = far_[W - 1 - i]; wall[W + i] = wall[W - 1 - i]; } }
static void planes_sea(int y, uint16_t *far_, int W) {
  if (!(planes & WP_WATER) || look_sea < 0 || y < look_sea) return;
  int dy = y - look_sea, s = ((SINE[(dy * 19 - (int)(wp_tick >> 1)) & 63] + SINE[(dy * 8 + (int)(wp_tick / 3)) & 63]) * (13 + dy)) >> 12;
  if (s > 0) memmove(far_, far_ + s, (size_t)(W - s) * 2); else if (s < 0) memmove(far_ - s, far_, (size_t)(W + s) * 2);
}
#define PLANES(y) uint16_t *far_ = plane_to + (y) * WP_STRIDE + WP_M, *wall = far_ + WP_STRIDE / 2, *front = far_ + 160 * WP_STRIDE, *flat = front + WP_STRIDE / 2

/* A line where nothing blends: every layer goes straight into the picture it belongs to, and what is behind the others is there as well */
static void planes_plain(const WideSrc *g, int y, int e, int d) {
  PLANES(y); int W = wide_w, turned = (r16(g->io) & 7) == 1, high = 0; uint16_t *P[4] = { far_, wall, front, flat }; const uint32_t *os = obl + PAD;
  if (pal_new || pal_lut != plane_lut || memcmp(pal_was, g->pal565, sizeof pal_was)) {
    memcpy(pal_was, g->pal565, sizeof pal_was); pal_lut = plane_lut; pal_new = 0; for (int i = 0; i < 512; i++) pal51[i] = to51(plane_lut ? plane_lut[pal_was[i]] : pal_was[i]);
  }
  WideSrc s = *g; s.pal565 = pal51; solids(y, e); to_51 = 1;
  unsigned bd = pal51[0]; for (int c = 0; c < W; c++) far_[c] = bd;
  memset(wall, 0, W * 2); memset(front, 0, W * 2); memset(flat, 0, W * 2);
  int k = cx.no - 1, oa = ob_lo > 0 ? ob_lo : 0, oz = ob_hi < W ? ob_hi : W;
  for (int p = 3; p >= 0; p--) {
    for (; k >= 0 && cx.prio[k] == p; k--) {
      int n = cx.order[k], kd = kind_of(n, 0), q = kd == 4 ? 1 : kd == 6 ? 2 : kd;
#define PAINT(T, A, B) do { to = (T); if (turned && n == 2) { lo_c = (A); hi_c = (B); draw_affine(&s, y, e); from_buffer(0, n, A, B); } else bg0(&s, n, y, e, A, B); } while (0)
      if (high <= q && kd != 4) { PAINT(P[q], 0, W); if (q > high) high = q; continue; }
      if (high <= 1) {                                                    /* the ground's layer: the solid runs in front, the rest is wall */
        for (int c = 0; c < W;) { int a = c, f = sol[c]; while (c < W && sol[c] == f) c++; PAINT(P[1 + f], a, c); }
        high = 2; continue;
      }
      memset(tmp5, 0, W * 2); PAINT(tmp5, 0, W);                          /* a layer over something that stands nearer, such as a sprite behind the wall */
      for (int c = 0; c < W; c++) if (tmp5[c]) { int z = kd == 4 ? 1 + sol[c] : q; P[z][c] = tmp5[c]; while (++z < 4) P[z][c] = 0; }
      if (kd == 4 && high < 2) high = 2;
    }
    if (!(ob_prio >> p & 1)) continue;
    int q = p == 3 ? 0 : p ? 2 : 3;
    for (int c = oa; c < oz; c++) {
      unsigned v = os[c]; if (!v || (int)(v >> 20 & 3) != p) continue;
      unsigned x = v & 0xFFFF; int z = v >> 25 & 1 ? 3 : q; if (plane_lut) x = plane_lut[x]; P[z][c] = x = to51(x); while (++z < 4) P[z][c] = 0;
      if (SAMPLED(y, c) && q == 2 && !(v >> 26 & 1)) lit_at(y, c, x, emit[0], 0);
    }
    if (q > high) high = q;
  }
  to_51 = 0;
  if (d) for (int i = 0; i < 2; i++) for (int j = 0; j < d; j++) { int c = i ? W - d + j : j; if (!flat[c]) flat[c] = to51(stone_tab[y][i][j]); wall[c] = front[c] = 0; }
  if (!(y & 1)) for (int c = (y & 2) + 1; c < W; c += 4) {
    if (flat[c]) continue;
    unsigned v = front[c]; if (v ? !os[c] : (v = wall[c]) != 0) { mean_at(v); lit_at(y, c, v, emit[2], 2); } else if (!v) lit_at(y, c, far_[c], emit[3], 5);
  }
  if ((planes & WP_WATER) && look_area < 12) {
    int shine = SHINE8[look_area]; memset(pwd, 0, W);
    for (int c = 0; c < W; c++) { if (!sol[c] || !front[c]) { pfd[c] = 0; continue; } if (pfd[c] >= 16) continue; pfd[c]++; if (!os[c]) front[c] = shone(y, c, front[c], pfd[c], shine); }
  }
  planes_sea(y, far_, W); grow_wall(wall, front, flat, W); planes_sides(far_, wall, W);
}
/* The others: the line is drawn (row), and what is on top and under it (top2, bot2; bot2 not on a line with windows). d: the stone border's width beside a narrow room */
static void planes_mixed(int y, int e, const uint16_t *row, int way, int d, int thin) {
  PLANES(y); int W = wide_w, W2 = planes & WP_WATER, anywet = 0; unsigned bc = cx.bc; solids(y, e); memset(far_, 0, W * 2); memset(wall, 0, W * 2); memset(front, 0, W * 2); memset(flat, 0, W * 2);
  /* by what is on top, solid or not, and what is under it: its plane | the other's << 2 (3: not known) | the ground's stone 16 | the game mixed the two 32 */
  static uint8_t code[8][2][8]; static uint32_t code_for[2]; uint8_t uid[8]; int fade = cx.fx >= 2;
  uint32_t is = 1u << 31 | (uint32_t)(bc & 0x3FFF) | (uint32_t)(cx.fx & 3) << 14 | (uint32_t)way << 16 | (uint32_t)!!thin << 18 | (uint32_t)!!lay[0].world << 19, ro = role[0] | role[1] << 8 | role[2] << 16 | (uint32_t)role[3] << 24;
  if (is != code_for[0] || ro != code_for[1]) { code_for[0] = is; code_for[1] = ro;
  for (int t = 0; t < 8; t++) for (int s = 0; s < 2; s++) for (int u = 0; u < 8; u++) {
    int kt = t < 4 ? kind_of(t, thin) : t == 4 ? 2 : t == 5 ? 0 : 3, ku = way != 1 ? 9 : u < 4 ? kind_of(u, thin) : u == 5 ? 0 : 9, uk = ku < 2 ? ku : (ku == 4 || ku == 5) && !s ? 1 : 3, k = kt, st = 0;
    int mixed = t < 4 && cx.fx == 1 && (bc >> t & 1) && (way == 2 || (u < 6 && (bc >> (8 + u) & 1)));
    if (kt == 4 || kt == 5) { st = s; k = s ? 2 : 1; if (mixed && !s && u == 4 && way == 1) k = 2; } else if (kt == 6) { k = mixed ? way == 1 && u == 4 ? 2 : uk < 2 ? uk : 1 : 2; }
    if (uk >= k) uk = 3;
    code[t][s][u] = (uint8_t)(k | uk << 2 | st << 4 | mixed << 5);
  } }
  for (int u = 0; u < 8; u++) uid[u] = (uint8_t)(bc >> u & 1);
  int shine = W2 && look_area < 12 ? SHINE8[look_area] : 0; uint16_t *P[4] = { far_, wall, front, flat };
  for (int c = d; c < W - d; c++) {
    unsigned v = row[c], t = top2[c], u = bot2[c], id = t >> 16 & 7, ui = way == 1 ? u >> 16 & 7 : 0, k = code[id][sol[c]][ui], pl = k & 3, uk = k >> 2 & 3;
    if (plane_lut) v = plane_lut[v];
    v = to51(v);
    if (id == 4) {
      if ((t >> 25 & 1) || !(t & 0x300000)) pl = 3; else if ((t & 0x300000) == 0x300000) { pl = 0; uk = 3; }
      if (pl == 2 && SAMPLED(y, c) && !(t >> 26 & 1)) lit_at(y, c, v, emit[t >> 24 & 1], 0);
    }
    else if (pl < 3 && SAMPLED(y, c)) { if (pl) { mean_at(v); lit_at(y, c, v, emit[2], 2); } else lit_at(y, c, v, emit[3], 5); }
    if (W2) {
      int st = k & 16, wet = wet_[c] && (k & 32) && pl != 3; pfd[c] = st ? pfd[c] < 16 ? pfd[c] + 1 : 16 : 0; pwd[c] = wet_[c] ? pwd[c] < 16 ? pwd[c] + 1 : 16 : 0; wet_[c] = wet; anywet |= wet;
      if (st && pfd[c] < 16) v = shone(y, c, v, pfd[c], shine);
      else if (wet && pwd[c] < 16) {                                      /* what lies above the water, in it, and the bright line it begins with */
        int dd = pwd[c], up = y - 2 * dd + 1, o = c + ((SINE[(dd * 12 - (int)wp_tick + c + wp.x) & 63] * (6 + dd)) >> 11); if (o < 0) o = 0; if (o >= W) o = W - 1;
        unsigned m = up >= 0 ? seen(up, o) : 0; if (m) v = blend51(v, m, 5 * (16 - dd) >> 4);
        if (dd < 3) { unsigned a = dd == 1 ? 3 + ((SINE[(c * 5 + wp.x * 5 + (int)wp_tick * 2) & 63] + SINE[(c * 3 + wp.x * 3 - (int)wp_tick) & 63]) >> 7) : 1; v = blend51(v, 0xD77D, a); }
      }
    }
    P[pl][c] = v;
    if (uk < 2) { unsigned uv = u & 0xFFFF; if (fade && uid[ui]) uv = cx.fx == 2 ? lighter(uv, cx.ey) : darker(uv, cx.ey); if (plane_lut) uv = plane_lut[uv]; P[uk][c] = to51(uv); }
  }
  for (int c = 0; c < d; c++) { flat[c] = to51(plane_lut ? plane_lut[row[c]] : row[c]); int z = W - d + c; flat[z] = to51(plane_lut ? plane_lut[row[z]] : row[z]); }
  grow_wall(wall, front, flat, W); grow_far(far_, W);
  if (anywet) for (int c = 0; c < W;) {                                   /* under water it all sways, a line at a time */
    if (!wet_[c]) { c++; continue; }
    int a = c, dd = pwd[c]; while (c < W && wet_[c]) c++;
    int s = (SINE[(y * 3 + (int)wp_tick) & 63] + (SINE[(y - (int)(wp_tick >> 1)) & 63] >> 1)) * (dd > 6 ? 8 : 3 + dd) >> 10, n = c - a, m = s < 0 ? -s : s; if (!s || n < 8) continue;
    for (int i = 0; i < 3; i++) { if (s > 0) memmove(P[i] + a, P[i] + a + m, (size_t)(n - m) * 2); else memmove(P[i] + a + m, P[i] + a, (size_t)(n - m) * 2); }
  }
  planes_sea(y, far_, W); planes_sides(far_, wall, W);
}
static void planes_end(void) {
  wp.mean = mean_n ? (int)(mean_sum * 255 / ((long)mean_n * (31 * 2 + 63 * 3 + 31))) : 0;
  for (int y = 0; y < WP_LH; y++) for (int x = 0; x < WP_LW; x++) for (int k = 0; k < 3; k++) { uint32_t v = lit_sum[y][x][k] >> 3; wp.lit[y][x][k] = v > 65535 ? 65535 : v; }      /* 8 pixels a cell, each up to 31 * 255 */
  wp_done = wp; wp_ok = 1;
}
