/* store.h - the SD card's worker (store.c), for main.c */
#pragma once
#include <stddef.h>
#define BASE_DIR "sdmc:/3ds/aos-dual"
void store_start(void);
void store_stop(void);                                              /* everything given is written first */
void store_job(void (*fn)(void *), void *arg);
void store_wait(void);                                              /* until all of it is on the card */
void store_put(const char *path, void *d, size_t n, void (*failed)(void));     /* takes d (malloc's) over */
int store_get(const char *path, void *buf, size_t n);
