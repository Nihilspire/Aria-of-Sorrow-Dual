/* rewind3ds.h - REWIND on the 3DS (rewind3ds.c): gbacore.h's rw_ functions, and its thread */
#pragma once
#include <stdint.h>
void rw_start(int prio);
void rw_stop(void);
uint64_t rw_ticks(void);                               /* the game's core's time on it since the last call */
