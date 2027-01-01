/* rewind3ds.c - REWIND with its work split: the game's core only copies the state (a third of a megabyte), and what has changed since the last one is worked out by a thread of its own in the
 * time the main loop spends waiting for the screen. Everything else is native/rewind.c. A state that would be due while the last one is still being worked on is left out. */
#include <3ds.h>
#define rw_take rw_take_whole
#define rw_clear rw_clear_now
#define rw_set rw_set_now
#define rw_step rw_step_now
#include "../rewind.c"
#undef rw_take
#undef rw_clear
#undef rw_set
#undef rw_step
#include "rewind3ds.h"

static Thread th; static LightEvent go, idle; static volatile int busy, quit;
static void pack(void) {
    if (rwHave) {
        size_t k = encode(rwNew, rwCur, rwSize); uint8_t *d;
        if (k == (size_t)-1 || !(d = malloc(k ? k : 1))) return;
        memcpy(d, rwScratch, k);
        if (!push_newest(d, k)) { free(d); return; }
        while (rwBytes > rwBudget && rwN) pop_oldest();
    }
    uint8_t *t = rwCur; rwCur = rwNew; rwNew = t; rwHave = 1;
}
static void run(void *a) { (void)a; for (;;) { LightEvent_Wait(&go); if (quit) break; pack(); __dmb(); busy = 0; LightEvent_Signal(&idle); } }
static void settle(void) { while (busy) LightEvent_Wait(&idle); }
void rw_start(int prio) { LightEvent_Init(&go, RESET_ONESHOT); LightEvent_Init(&idle, RESET_ONESHOT); th = threadCreate(run, NULL, 0x4000, prio, 0, false); }
void rw_stop(void) { if (!th) return; settle(); quit = 1; LightEvent_Signal(&go); threadJoin(th, U64_MAX); threadFree(th); th = NULL; }
void rw_clear(void) { settle(); rw_clear_now(); }
void rw_set(int on, int mb, int every) { settle(); rw_set_now(on, mb, every); }
int rw_step(void) { settle(); return rw_step_now(); }
static u64 took;
u64 rw_ticks(void) { u64 t = took; took = 0; return t; }
void rw_take(void) {
    if (!rwOn) return;
    if (!th) { rw_take_whole(); return; }
    if (rwStepped) { rwStepped = 0; rwCount = 0; return; }
    if (++rwCount < rwEvery || busy) return;
    rwCount = 0;
    u64 t = svcGetSystemTick();
    if (!rwSize) {
        size_t n = gba_raw_state_size(); if (!n) return;
        rwCur = calloc(1, n); rwNew = calloc(1, n);
        if (!rwCur || !rwNew) { free(rwCur); free(rwNew); rwCur = rwNew = NULL; return; }
        rwSize = n; rwHave = 0;
    }
    if (!gba_raw_state_save(rwNew)) return;
    busy = 1; __dmb(); LightEvent_Signal(&go);
    took += svcGetSystemTick() - t;
}
