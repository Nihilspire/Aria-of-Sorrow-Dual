/* aosmenu_int.h - between aosmenu.c, aosscene.c and aoskit.c only. */
#pragma once
#include "dual3ds.h"

/* menu.js's gbaColours: every pixel a 15-bit colour, 5 bits a channel, widened v << 3 | v >> 2. Here each colour is cut before it's drawn, not the whole picture after. No ties, so the rounding is Math.round's */
static inline unsigned q5(unsigned v) { return (v * 31 + 127) / 255; }
static inline unsigned w8(unsigned q) { return q << 3 | q >> 2; }
static inline uint16_t rgb555to565(unsigned r, unsigned g, unsigned b) { return (uint16_t)(r << 11 | (g << 1 | g >> 4) << 5 | b); }
static inline uint32_t gba(uint32_t rgb) { return w8(q5(rgb >> 16 & 255)) << 16 | w8(q5(rgb >> 8 & 255)) << 8 | w8(q5(rgb & 255)); }
/* a colour at alpha (0-255) over another, with the roundings of Chromium's canvas, then cut */
static inline unsigned mix8(unsigned d, unsigned s, unsigned a) { unsigned v = (s * a + 127) / 255 + ((d * (255 - a) + 255) >> 8); return v > 255 ? 255 : v; }
static inline uint32_t mix(uint32_t d, uint32_t s, unsigned a) {
    return gba(mix8(d >> 16 & 255, s >> 16 & 255, a) << 16 | mix8(d >> 8 & 255, s >> 8 & 255, a) << 8 | mix8(d & 255, s & 255, a));
}

typedef struct { int x, y, w, h; } Box;

/* ---- aosscene.c. A pixel of the scene is one of its 26 colours by number, so the dim behind the pages costs nothing: another table */
#define SCENE_COLORS 27                                                 /* 0: clear */
typedef struct {
    int W, H; Box box; int r, mx, my, cx, base; double u;
    uint8_t *back, *front;                                              /* the sky and the sun; the crag and the castle */
    struct { uint8_t *px; int w, h, y, v; } cloud[2];
    struct { short x, y, h; } win[15];
    struct { short x, y; } *stars; int nStars;
} Scene;
void scene_draw(Scene *s, int W, int H, const Box *box, uint16_t *out, int t, const uint16_t *lut);     /* the still layers are made when the size or the box changes */
void scene_lut(uint16_t *lut, uint32_t over, unsigned alpha);           /* the scene's colours under a colour at an alpha */

/* ---- aoskit.c */
const Img *kit_half(void);                                              /* the logo at half its size: every other pixel, so each keeps the game's own colour */

/* ---- aosmenu.c */
#define LOGO_NAME "Aria of Sorrow"
