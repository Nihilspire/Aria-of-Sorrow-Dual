/* aoswide.h - WIDE, the wider picture (aoswide.c). */
#ifndef AOSWIDE_H
#define AOSWIDE_H
#include <stdint.h>
#define WIDE_MAX 320
typedef struct { const uint8_t *io, *vram, *oam, *ewram, *rom; const uint16_t *pal; int check;
  int32_t bg2x, bg2y;                       /* a rotating BG2: where this line starts in its picture, 24.8 */
#ifdef WIDE_FAST
  const uint16_t *pal565;                   /* pal as RGB565 */
#endif
} WideSrc;
void wide_set(int w);                       /* the picture's width in pixels (284 = 16:9); 0 = the GBA's own 240 */
int wide_get(void);
void wide_line(const WideSrc *g, int y);    /* before mGBA draws line y */
#ifdef WIDE_FAST
int wide_line_first(const WideSrc *g, int y);
void wide_line_fast(const WideSrc *g, int y, const uint16_t *mid);   /* the same line (ctr/widefast.inc), after mGBA drew its own: mid */
/* LOOKS there (ctr/wideplanes.inc): the picture as four cut-outs, RGBA5551: far, wall | front, flat, two beside two, each WP_STRIDE / 2 apart and 160 rows down, from column WP_M on */
enum { WP_ON = 1, WP_WATER = 2, WP_CALM = 4 };   /* cut-outs; water and shine in them; the save rooms' blinking stone held still, for the light */
#define WP_STRIDE 1024
#define WP_M 8
#define WP_LW 40
#define WP_LH 20
typedef struct { int w, x, y, area, room, mean; uint16_t lit[WP_LH][WP_LW][3]; } WidePlanes;   /* x, y: the picture's corner in the room; lit: the light its 8 x 8 px squares give, 7905 the most */
void wide_planes(int on);
void wide_planes_to(uint16_t *o, const uint16_t *lut);   /* where the next frame's go; lut: other colours, or NULL */
int wide_planes_info(WidePlanes *o);        /* 1: the frame just finished is made of them */
#endif
const uint16_t *wide_frame(int *w);         /* the frame just finished, RGB565, 160 lines; NULL: show the GBA's own */
uint32_t wide_stone(int d, int x, int y);   /* the border: 0xRRGGBB, d pixels out from the picture (0 touches it), at x, y of the screen */
/* The soul's name plate (0.22): when Soma takes one in, the game puts it on the HUD's layer, at the right of rows 0-3, with nothing between it and the health bar. m: BG0's map (VRAM 0xE000).
 * The column it begins at (it goes on to column 29), or 0. A box or a message reaches further left or down */
static inline int wide_plate(const uint8_t *m) {
#define AT_(x, y) (m[((y) * 32 + (x)) * 2] | m[((y) * 32 + (x)) * 2 + 1])
  int l = 14; if (!AT_(0, 0)) return 0;
  while (l < 30 && !AT_(l, 1)) l++;
  if (l == 30) return 0;
  for (int y = 0; y < 5; y++) for (int x = 13; x < 30; x++) if ((x < l || y == 4) && AT_(x, y)) return 0;
  for (int x = l; x < 30; x++) if (!AT_(x, 1) || !AT_(x, 2)) return 0;
  return l;
#undef AT_
}
void wide_debug(int *o);                    /* tests */
/* LOOKS (0.5): what a pixel of the picture is */
enum { LK_FAR, LK_WALL, LK_FRONT, LK_NEAR, LK_GLOW, LK_VEIL, LK_FLAT };   /* sky; the wall behind; stone that stands in front; sprites; see-through sprites; mist, water over the room; HUD, names, borders */
/* cl: the class << 5, and below it (0.6) in the picture 1 water, 2 the border beside a narrow room, 4 a number or other sprite over all, 8 (0.12) a sprite that gives no light, whatever its colours;
 * in the far picture the class is LK_FRONT where the sky's sea is, LK_WALL where nothing is drawn, and 0-15: how far under a floor's top or the water's surface the pixel lies (0: neither, or further). */
enum { LF_WATER = 1, LF_BORDER = 2, LF_OVER = 4, LF_DULL = 8 };
#define V3_X 96                             /* 3D (0.6): what is drawn past the picture's sides, below it, and above it (0.18: Low looks up, and saw past 40 rows) */
#define V3_Y 40
#define V3_T 72
#define V3_QUADS 6000
typedef struct { int w, pad, plane, x, y, area, room, mean; const uint16_t *px; const uint8_t *cl;   /* 3 planes of w x 160: the picture, the wall alone, the far picture alone */
  int box, sea, soma_x, soma_y;             /* a box of text is up; the row of the picture the sea in the sky begins at, or -1; Soma's feet, in the room */
  int w3, h3, veil, hung, saves, rigid, back, nq, nw; const uint32_t *v3[4]; const int16_t *q; } LookInfo;   /* 3D: stone, wall, sprites, veil of w3 x h3 (565 | coverage << 16, premultiplied later; veil: any there; a sprite's coverage is odd, or even for a lamp that hangs on the wall, hung: any there; saves: a save point's statue is; the stone's coverage is even where it stands back from the front, behind Soma, back: any does; rigid: the far picture moves with the room, so it is on the wall); the stone's edges, 4 shorts each, and after them nw surfaces of water */
void look_set(int mode);                    /* 0 off, 1 the layers, 2 with 3D's */
int look_frame(LookInfo *o);                /* 1: the frame just finished is a room */
#endif
