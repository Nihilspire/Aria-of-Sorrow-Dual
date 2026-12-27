/* aoswide.h - WIDE, the wider picture (aoswide.c). */
#ifndef AOSWIDE_H
#define AOSWIDE_H
#include <stdint.h>
#define WIDE_MAX 320
typedef struct { const uint8_t *io, *vram, *oam, *ewram, *rom; const uint16_t *pal; int check;
  int32_t bg2x, bg2y;                       /* a rotating BG2: where this line starts in its picture, 24.8 */
} WideSrc;
void wide_set(int w);                       /* the picture's width in pixels (284 = 16:9); 0 = the GBA's own 240 */
int wide_get(void);
void wide_line(const WideSrc *g, int y);    /* before mGBA draws line y */
const uint16_t *wide_frame(int *w);         /* the frame just finished, RGB565, 160 lines; NULL: show the GBA's own */
uint32_t wide_stone(int d, int x, int y);   /* the border: 0xRRGGBB, d pixels out from the picture (0 touches it), at x, y of the screen */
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
