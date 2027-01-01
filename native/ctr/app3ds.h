/* app3ds.h - between main.c, capture.c and sound3ds.c only */
#pragma once
#include <3ds.h>
#include "dual3ds.h"
#include "store.h"
void logp(const char *fmt, ...);
/* main.c */
extern u8 *rom; extern size_t romLen; extern char romPath[320];
#define CRC_AOS 0x35536183u
void core_settings(void);                              /* pf's settings to the core (after a load) */

/* sound3ds.c: NDSP; silent when the DSP firmware is missing. Channel 0 the game, 1 the menu's music */
void snd_init(void);
void snd_exit(void);
void snd_flush(void);
void snd_push(const int16_t *s, int n);                /* the core's samples, interleaved, n of them */
extern int snd_queued;
void snd_music(int on);                                /* once through, two seconds' rest, and again */
void snd_music_tick(void);
int16_t *snd_music_buffer(size_t samples);             /* room for the theme (22050 Hz, mono), or NULL */
void snd_music_ready(size_t samples);                  /* it's in there */

/* capture.c: the title's picture and its music, taken from the player's ROM on the launcher */
void cap_init(void);                                   /* reads what earlier runs left */
void cap_begin(int again);                             /* when something is missing, or again */
int cap_running(void);
void cap_step(int ms);                                 /* a few frames, for about this long */
void cap_stop(void);                                   /* gives the core up */
