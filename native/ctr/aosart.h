/* aosart.h - the map screen's dress (assets/link/mapart.js) for the Link page at LINK_W x LINK_H. Everything is made once and kept: drawing is plain blits. */
#pragma once
#include "dual3ds.h"
#ifdef __cplusplus
extern "C" {
#endif
#define MA_INSET 13                                                     /* the frame's band */
#define MA_CORNER 38                                                    /* how far a corner's piece reaches along each side */
typedef struct { uint32_t room, save, warp; } MaCells;
extern const MaCells MA_MAP, MA_DARK;                                   /* cells walked in, and cells only revealed */
#define MA_WALL 0xf8f8f8
const Img *ma_cloth(int style);                                         /* the whole screen with the frame's dark bed on it; made again for another frame, and once the castle's picture can be read */
void ma_frame_draw(int style);                                          /* FRAME_*; the last one drawn is kept */
const Img *ma_tab(int w, int h, int open);                              /* the last one asked for is kept */
#ifdef __cplusplus
}
#endif
