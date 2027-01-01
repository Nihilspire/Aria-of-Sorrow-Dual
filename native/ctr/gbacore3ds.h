/* gbacore3ds.h - what the 3DS's core has beside native/gbacore.h: the picture comes from the drawing core, three buffers going round (gbacore3ds.c). */
#pragma once
#include <stdint.h>
#include <stddef.h>
#include "aoswide.h"
#define GBA3_STRIDE 512
int gba_load_mem(const void *buf, size_t n, const char *path);
void gba_set_threaded(int on);                          /* mGBA draws on the third core; before a load */
int gba_draw_thread_ok(void);                           /* 1 it's running, -1 there's none, 0 it wouldn't start */
void gba_set_frames(uint16_t *a, uint16_t *b, uint16_t *c);   /* GBA3_STRIDE x 160 each */
const uint16_t *gba_take_frame(int *w);                 /* the newest picture not yet taken, or NULL */
const uint16_t *gba_shown_frame(int *w);                /* the one taken last */
int gba_frames_async(void);
int gba_draw_behind(void);                              /* how many lines the drawing core still has to do */
int gba_left_out(void);                               /* was the last frame left undrawn because the drawing core was late? */
void gba_nudge(void);
uint64_t gba_wait_ticks(void);
uint64_t gba_wide_ticks(void);                          /* the drawing core's time on the wide picture since the last call */
uint64_t gba_line_ticks(void);               /* the same for all it draws */
uint64_t gba_span_ticks(void);               /* from each picture's first line to its end, waits included */
void gba_skip_next_render(void);
void *gba_save_changed(size_t *n);
void gba_save_failed(void);
int save_replace3(const char *path, const void *d, size_t n);
/* LOOKS: the picture as cut-outs (WidePlanes, aoswide.h) in place of the plain one */
void gba_set_planes(uint16_t *a, uint16_t *b, uint16_t *c);   /* WP_STRIDE x 320 each, linear memory */
const uint16_t *gba_shown_planes(WidePlanes *o);        /* of the picture taken last; NULL when it's a plain one */
void gba_want_planes(int bits);                         /* WP_ON, WP_WATER, WP_CALM, or 0 */
extern int gba_snap_objects;                            /* the 3D view reads the object pool too */
