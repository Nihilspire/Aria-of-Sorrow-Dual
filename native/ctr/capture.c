/* capture.c - the title screen's video memory and its music, taken from the player's own ROM the first time the launcher is up (native/extract.c and titlemusic.c do the same on Android, one after
 * the other on a thread). Here both come from one run of the game, a few frames at a time so the launcher stays live, with a throwaway save folder: the real game.sav is never opened. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>
#include "app3ds.h"
#include "gbacore.h"
#include "gbacore3ds.h"
#define title_music_record title_music_record_whole
#include "../titlemusic.c"                             /* its WAV writer and its numbers */

#define KIT_SIZE (8 + 0x60 + 0x400 + 0x18000 + 0x400)
#define TMP BASE_DIR "/kit-tmp"
#define HOLD 1100                                      /* frames into the title: extract.c's */
static uint8_t *kit; static int kitGen, running, wantKit, wantMusic;
static volatile int music;                             /* app_music_state */
static char kitPath[96], musPath[96];
static int at, title, seen, quiet; static int16_t *rec; static size_t cap, n, end; static double rate;

const uint8_t *app_kit(void) { return kitGen ? kit : NULL; }
int app_kit_state(void) { return running && wantKit ? 1 : kitGen ? 1 + kitGen : 0; }
int app_music_state(void) { return music; }
int cap_running(void) { return running; }

/* on store.c's worker: the file into the memory it plays from */
static volatile size_t musGot; static int16_t *musBuf; static size_t musWant;
static void readMusic(void *a) {
    (void)a; FILE *f = fopen(musPath, "rb"); size_t r = 0;
    if (f) { fseek(f, 44, SEEK_SET); r = fread(musBuf, 2, musWant, f); fclose(f); }
    __dmb(); musGot = r ? r : (size_t)-1;
}
static int findMusic(void) {
    struct stat st; if (stat(musPath, &st) || st.st_size < 44 + 22050 * 2 * 8) return 0;
    musWant = ((size_t)st.st_size - 44) / 2; musBuf = snd_music_buffer(musWant); musGot = 0;
    if (!musBuf) { logp("no room for the menu's music: %u KB", (unsigned)(musWant / 512)); music = 3; return 1; }
    music = 1; store_job(readMusic, NULL); return 1;
}
static volatile int wrote; static size_t recN;
static void writeMusic(void *a) {
    (void)a; remove(musPath);
    wrote = put_wav(musPath, rec, recN, rate, title_music.fade); if (!wrote) wrote = -1;
}
/* what the worker has finished, looked at each frame of the launcher */
static void poll(void) {
    if (musGot) { size_t g = musGot; musGot = 0; if (g == (size_t)-1) music = 3; else { snd_music_ready(g); music = 2; } }
    if (wrote) { int w = wrote; wrote = 0; free(rec); rec = NULL; logp("menu music: %d ms", w); if (w < 0 || !findMusic()) music = 3; }
}
void cap_init(void) {
    snprintf(kitPath, sizeof kitPath, BASE_DIR "/kit-1-%08lx.bin", (unsigned long)CRC_AOS); snprintf(musPath, sizeof musPath, BASE_DIR "/music-1-%08lx.wav", (unsigned long)CRC_AOS);
    kit = malloc(KIT_SIZE); if (!kit) return;
    if (store_get(kitPath, kit, KIT_SIZE) == KIT_SIZE && !memcmp(kit, "AOSK\1", 5)) kitGen = 1;
    findMusic();
}
void cap_begin(int again) {
    if (running || !kit) return;
    wantKit = again || !kitGen; wantMusic = (again || music == 0) && music != 1;
    if (!wantKit && !wantMusic) return;
    mkdir(TMP, 0777); remove(TMP "/game.sav");
    gba_set_savedir(TMP); gba_set_threaded(0); gba_set_wide(0); rw_set(0, 16, 4);
    if (gba_load_mem(rom, romLen, romPath)) { logp("title capture: the core would not load"); gba_set_savedir(BASE_DIR); return; }
    gba_set_overclock(0);
    rate = gba_rate(); cap = (size_t)(rate * LONGEST); n = end = 0; at = title = seen = quiet = 0;
    if (wantMusic) { rec = malloc(cap * 2); if (!rec) { logp("no memory to record the menu's music"); wantMusic = 0; music = 3; } else music = 1; }
    running = 1; logp("title capture started: picture %d, music %d", wantKit, wantMusic);
}
static void finish(void) {
    gba_unload(); remove(TMP "/game.sav"); rmdir(TMP); gba_set_savedir(BASE_DIR); core_settings(); running = 0;
}
void cap_stop(void) {
    if (!running) return;
    finish(); if (wantMusic) { free(rec); rec = NULL; music = 0; } logp("title capture stopped at frame %d", at);
}
static void takePicture(void) {
    uint8_t *o = kit; memcpy(o, "AOSK", 4); o[4] = 1; o[5] = o[6] = o[7] = 0; o += 8;
    gba_read(0x04000000, o, 0x60); o += 0x60; gba_read(0x05000000, o, 0x400); o += 0x400; gba_read(0x06000000, o, 0x18000); o += 0x18000; gba_read(0x07000000, o, 0x400);
    void *c = malloc(KIT_SIZE); if (c) { memcpy(c, kit, KIT_SIZE); store_put(kitPath, c, KIT_SIZE, NULL); }
    wantKit = 0; kitGen++; logp("title picture taken at frame %d", at);
}
static void endMusic(int good) {
    size_t tail = end + (size_t)(rate * .25); if (n > tail) n = tail;
    wantMusic = 0;
    if (!good || n < rate * 8) { logp("no title music heard: %u ms", (unsigned)(n * 1000.0 / rate)); free(rec); rec = NULL; music = 3; return; }
    recN = n; logp("title music heard: %u ms, at frame %d", (unsigned)(n * 1000.0 / rate), at); store_job(writeMusic, NULL);
}
/* one frame, by title_music_record's rules (no silence to wait for but the theme's own end) and aos_extract's */
static void frame1(void) {
    static int16_t snd[16384];
    int on = gba_peek(0x02000010) == 1;
    if (on) seen = 1;
    if (wantKit) { if (on) { if (++title == HOLD) takePicture(); } else { if (title) logp("title capture: the title went after %d frames", title); title = 0; } if (at >= FIRST + HOLD) { logp("title capture: no title screen"); wantKit = 0; } }
    if (wantMusic && !on && (seen || at >= FIRST)) endMusic(seen);
    if (!wantKit && !wantMusic) { finish(); return; }
    gba_set_pad(0); gba_skip_next_render(); gba_run(); at++;
    int k, peak = 0;
    while ((k = gba_audio(snd, 16384)) > 0) for (int i = 0; i + 1 < k; i += 2) { int m = (snd[i] + snd[i + 1]) / 2, a = abs(m); if (a > peak) peak = a; if (wantMusic && n < cap) rec[n++] = (int16_t)m; }
    if (!wantMusic) return;
    if (peak >= QUIET) { quiet = 0; end = n; } else if (++quiet >= 8 && !seen) n = end = 0;
    if (!end) n = 0;
    if ((seen && end && quiet >= 30) || n >= cap) endMusic(1);
}
void cap_step(int ms) {
    poll();
    u64 t = svcGetSystemTick(), len = (u64)ms * (SYSCLOCK_ARM11 / 1000);
    while (running && svcGetSystemTick() - t < len) frame1();
}
