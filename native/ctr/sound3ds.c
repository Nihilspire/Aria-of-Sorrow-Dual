/* sound3ds.c - see app3ds.h. The game's side is Fusion Dual 3DS's (Fire Emblem Dual 3DS's before it). */
#include <string.h>
#include "app3ds.h"
#define NBUF 8
#define BUFSAMP 1024
#define SOUND_RATE (32768.0 * 59.83 / 59.7275)         /* the game runs a frame a refresh, a little fast, and its sound with it */
static ndspWaveBuf wb[NBUF], mb;
static int16_t *sbuf, *mus; static size_t musN;
static int fill, cur, have, held, musOn, musWait;
static float rateNow;
int snd_queued;
void snd_init(void) {
    if (R_FAILED(ndspInit())) { logp("no sound: ndspInit failed (dspfirm.cdc?)"); return; }
    ndspSetOutputMode(NDSP_OUTPUT_STEREO);
    ndspChnSetInterp(0, NDSP_INTERP_LINEAR); rateNow = (float)SOUND_RATE; ndspChnSetRate(0, rateNow); ndspChnSetFormat(0, NDSP_FORMAT_STEREO_PCM16);
    ndspChnSetInterp(1, NDSP_INTERP_LINEAR); ndspChnSetRate(1, 22050); ndspChnSetFormat(1, NDSP_FORMAT_MONO_PCM16);
    float mix[12] = { .6f, .6f }; ndspChnSetMix(1, mix);
    sbuf = (int16_t *)linearAlloc(NBUF * BUFSAMP * 4);
    if (!sbuf) { ndspExit(); return; }
    memset(wb, 0, sizeof wb);
    for (int i = 0; i < NBUF; i++) { wb[i].data_vaddr = sbuf + i * BUFSAMP * 2; wb[i].nsamples = BUFSAMP; wb[i].status = NDSP_WBUF_DONE; }
    have = 1; held = 1; ndspChnSetPaused(0, true);
}
void snd_exit(void) { if (!have) return; ndspChnWaveBufClear(0); ndspChnWaveBufClear(1); ndspExit(); have = 0; }
static int queued(int i) { return wb[i].status != NDSP_WBUF_DONE && wb[i].status != NDSP_WBUF_FREE; }
void snd_flush(void) {
    if (!have) return;
    ndspChnWaveBufClear(0);
    for (int i = 0; i < NBUF; i++) wb[i].status = NDSP_WBUF_DONE;
    cur = fill = 0; held = 1; ndspChnSetPaused(0, true);
}
static void one(int l, int r) {
    if (queued(cur)) return;
    int16_t *d = (int16_t *)wb[cur].data_vaddr; d[fill * 2] = (int16_t)l; d[fill * 2 + 1] = (int16_t)r;
    if (++fill < BUFSAMP) return;
    DSP_FlushDataCache(d, BUFSAMP * 4); ndspChnWaveBufAdd(0, &wb[cur]); cur = (cur + 1) % NBUF; fill = 0;
    int q = 0; for (int k = 0; k < NBUF; k++) q += queued(k);
    snd_queued = q;
    if (held && q >= 3) { held = 0; ndspChnSetPaused(0, false); }
    float want = (float)SOUND_RATE * (q > 4 ? 1.003f : q < 2 ? 0.997f : 1.0f);
    if (want != rateNow) { rateNow = want; ndspChnSetRate(0, want); }
}
/* the core makes 65536 a second: every two are one here */
void snd_push(const int16_t *s, int n) {
    static int l, r, odd; if (!have) return;
    for (int i = 0; i + 1 < n; i += 2) { if (odd) { one((l + s[i]) >> 1, (r + s[i + 1]) >> 1); odd = 0; } else { l = s[i]; r = s[i + 1]; odd = 1; } }
}

/* ---- the menu's music (TitleMusic.java: 2 s between its end and its start) */
int16_t *snd_music_buffer(size_t n) {
    if (!have) return NULL;
    if (mus) { ndspChnWaveBufClear(1); linearFree(mus); mus = NULL; musN = 0; }
    return mus = linearAlloc(n * 2);
}
void snd_music_ready(size_t n) { DSP_FlushDataCache(mus, n * 2); musN = n; mb.status = NDSP_WBUF_FREE; musWait = 0; }
void snd_music(int on) {
    if (!have) return;
    on = on && musN; if (on == musOn) return;
    musOn = on; ndspChnSetPaused(1, !on);
}
void snd_music_tick(void) {                            /* a frame of the launcher */
    if (!have || !musOn || mb.status == NDSP_WBUF_PLAYING || mb.status == NDSP_WBUF_QUEUED) return;
    if (mb.status == NDSP_WBUF_DONE && ++musWait < 120) return;
    musWait = 0; memset(&mb, 0, sizeof mb); mb.data_vaddr = mus; mb.nsamples = musN; ndspChnWaveBufAdd(1, &mb);
}
