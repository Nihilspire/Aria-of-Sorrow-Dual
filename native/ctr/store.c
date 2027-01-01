/* store.c - everything that is written to the SD card while something is running goes through one worker here: a write takes a third of a second at times, and the game mustn't wait for it.
 * Jobs run in the order they were given. Also the end cards that were signed, and the Link page's small files. */
#include <3ds.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "dual3ds.h"
#include "store.h"
#include "gbacore3ds.h"

#define JOBS 16
static struct { void (*fn)(void *); void *arg; } q[JOBS]; static int qHead, qN, busy, quit;
static LightLock lock; static CondVar more, done; static Thread worker;
static void run(void *a) {
    (void)a; LightLock_Lock(&lock);
    for (;;) {
        while (!qN && !quit) CondVar_Wait(&more, &lock);
        if (!qN) break;
        void (*fn)(void *) = q[qHead].fn; void *arg = q[qHead].arg; qHead = (qHead + 1) % JOBS; qN--; busy = 1;
        LightLock_Unlock(&lock); fn(arg); LightLock_Lock(&lock);
        busy = 0; CondVar_Broadcast(&done);
    }
    LightLock_Unlock(&lock);
}
/* under the main thread's priority, on its core: it runs while the game waits for the screen, and the card itself does most of the waiting */
void store_start(void) {
    LightLock_Init(&lock); CondVar_Init(&more); CondVar_Init(&done);
    s32 p = 0x30; svcGetThreadPriority(&p, CUR_THREAD_HANDLE);
    worker = threadCreate(run, NULL, 0x8000, p + 2 > 0x3F ? 0x3F : p + 2, 0, false);
}
void store_job(void (*fn)(void *), void *arg) {
    if (!worker) { fn(arg); return; }
    LightLock_Lock(&lock);
    while (qN == JOBS) CondVar_Wait(&done, &lock);
    q[(qHead + qN) % JOBS].fn = fn; q[(qHead + qN) % JOBS].arg = arg; qN++; CondVar_Signal(&more);
    LightLock_Unlock(&lock);
}
void store_wait(void) { if (!worker) return; LightLock_Lock(&lock); while (qN || busy) CondVar_Wait(&done, &lock); LightLock_Unlock(&lock); }
void store_stop(void) {
    if (!worker) return;
    store_wait(); LightLock_Lock(&lock); quit = 1; CondVar_Signal(&more); LightLock_Unlock(&lock);
    threadJoin(worker, U64_MAX); threadFree(worker); worker = NULL;
}

typedef struct { char path[96]; size_t n; void *d; void (*failed)(void); } Put;
static void put(void *a) { Put *p = a; if (!save_replace3(p->path, p->d, p->n) && p->failed) p->failed(); free(p->d); free(p); }
void store_put(const char *path, void *d, size_t n, void (*failed)(void)) {
    Put *p = malloc(sizeof *p); if (!p) { free(d); if (failed) failed(); return; }
    snprintf(p->path, sizeof p->path, "%s", path); p->d = d; p->n = n; p->failed = failed; store_job(put, p);
}
/* a file as save_replace3 leaves it: the .tmp is the whole new one when the power went between taking the old one away and naming it */
int store_get(const char *path, void *buf, size_t n) {
    char t[128]; FILE *f = fopen(path, "rb"); if (!f) { snprintf(t, sizeof t, "%s.tmp", path); f = fopen(t, "rb"); }
    if (!f) return 0;
    int r = (int)fread(buf, 1, n, f); fclose(f); return r;
}
int store_read(const char *name, void *buf, size_t n) { char p[96]; snprintf(p, sizeof p, BASE_DIR "/%s", name); return store_get(p, buf, n); }
void store_write(const char *name, const void *buf, size_t n) { char p[96]; void *d = malloc(n ? n : 1); if (!d) return; memcpy(d, buf, n); snprintf(p, sizeof p, BASE_DIR "/%s", name); store_put(p, d, n, NULL); }

/* ---- the cards */
#define CARDS_MAGIC 0x31434F41u                        /* "AOC1" */
static Card *cards; static int nCards;
void cards_load(void) {
    if (!cards) cards = calloc(CARDS_MAX, sizeof(Card));
    nCards = 0; if (!cards) return;
    size_t n = 8 + CARDS_MAX * sizeof(Card); uint8_t *b = malloc(n); if (!b) return;
    int r = store_read("cards.bin", b, n); uint32_t h[2] = { 0, 0 }; if (r >= 8) memcpy(h, b, 8);
    if (h[0] == CARDS_MAGIC && h[1] <= CARDS_MAX && (size_t)r == 8 + h[1] * sizeof(Card)) { nCards = (int)h[1]; memcpy(cards, b + 8, h[1] * sizeof(Card)); }
    free(b);
}
static void cards_save(void) {
    size_t n = 8 + (size_t)nCards * sizeof(Card); uint8_t *b = malloc(n); if (!b) return;
    uint32_t h[2] = { CARDS_MAGIC, (uint32_t)nCards }; memcpy(b, h, 8); memcpy(b + 8, cards, (size_t)nCards * sizeof(Card)); store_put(BASE_DIR "/cards.bin", b, n, NULL);
}
int cards_n(void) { return nCards; }
const Card *card_at(int i) { return i >= 0 && i < nCards ? &cards[i] : NULL; }
int card_put(const Card *c) {
    int i = 0; if (!cards) return 0;
    while (i < nCards && cards[i].t != c->t) i++;
    if (i == nCards) { if (nCards == CARDS_MAX) { memmove(cards, cards + 1, (CARDS_MAX - 1) * sizeof(Card)); i = CARDS_MAX - 1; } else nCards++; }
    cards[i] = *c; cards_save(); return 1;
}
int card_delete(uint32_t t) {
    for (int i = 0; i < nCards; i++) if (cards[i].t == t) { memmove(cards + i, cards + i + 1, (size_t)(nCards - i - 1) * sizeof(Card)); nCards--; cards_save(); return 1; }
    return 0;
}
