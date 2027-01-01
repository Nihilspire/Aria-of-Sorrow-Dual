/* top.h - the top screen on the GPU (top.c): the game's picture as one quad between its borders, and what lies over it. */
#pragma once
#include <stdint.h>
#include <stddef.h>
#include "looks3ds.h"
#define TG_STRIDE 512                                  /* the game's picture: this many pixels a row, 160 rows, linear memory */
#define TG_TEXT_W 256
#define TG_TEXT_H 256
#define TG_CLEAR 0xF81F                                /* in the text picture: nothing here */
#define TG_PIECES 8
enum { TG_B_240, TG_B_WIDE, TG_B_PAGE, TG_BORDERS };   /* round the GBA's own picture, round the wide one, and the launcher's page */
typedef struct { short x, y, w, h, v; uint8_t dark; } TgPiece;      /* rows v to v + h of the text picture, w wide, at x, y, on black this dark (0-255) */
typedef struct { int game, w, x, y, dw, dh, border, n; TgPiece p[TG_PIECES]; const Looks *looks; int screen; float deep; int soft; } TgFrame;     /* looks: the picture is the cut-outs last given, drawn so; screen: SCREEN LOOK, 0-3; deep: the 3D slider, 0 flat; soft: every one of the game's pixels as wide as the next */
int tg_init(void);
void tg_fini(void);
void tg_border(int which, const uint16_t *b400);       /* 400 x 240 RGB565 */
void tg_game(const void *lin);                         /* flushed already */
void tg_planes(const void *lin, const Looks *k);        /* the cut-outs, flushed already, and their light */
void tg_text(const uint16_t *px);                      /* TG_TEXT_W x TG_TEXT_H */
unsigned tg_vram(void);                                /* video memory left, bytes */
float tg_gpu_ms(void);                                 /* the GPU's time on the last frame */
int tg_present(const TgFrame *f);                      /* 0 when the GPU is still busy with the last frame */
