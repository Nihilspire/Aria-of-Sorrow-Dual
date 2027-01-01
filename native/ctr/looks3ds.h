/* looks3ds.h - LOOKS on the 3DS: LookRenderer's room light and LookFx's sparks, worked out on the CPU for top.c to draw with. */
#pragma once
#include <stdint.h>
#include "aoswide.h"
#define LK_MAX 320                                     /* sparks, rings and glows at once (LookFx.MAX) */
#define LK_LW 64                                       /* the light's texture, RGBA8: a pixel for each 8 x 8 of the picture, WP_LW x WP_LH of it used */
#define LK_LH 32
typedef struct { float x[4], y[4], r, g, b; int kind; } LkQuad;       /* in the picture's pixels, its corners in LookFx's order; kind 0 spark, 1 ring, 2 glow */
typedef struct {
    float amb[3][3];                                   /* what the far picture, the wall and the front are multiplied by where no light falls */
    int lit; const uint32_t *light;                    /* light: LK_LW x LK_LH in linear memory, half of what is added to amb; lit 0: none */
    float glow, slide, shadow;                         /* the light laid over the picture; how much wider the wall is (depth); how dark its shadows, 0 none */
    int nq; const LkQuad *q;
} Looks;
int lk_init(void);
void lk_clear(void);                                   /* another game, a state loaded: nothing of before */
void lk_game(int fx, int gx, int gy);                  /* after a frame of the game: what it saw happen, and one step. gx, gy: the GBA's screen in the room */
const Looks *lk_frame(const WidePlanes *k, int light, int depth, int fx);     /* a new picture; light 0-2 */
