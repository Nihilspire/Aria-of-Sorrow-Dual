/* gbacore3ds.c - minimal libretro frontend around the statically linked mGBA core, for Aria of Sorrow Dual 3DS (native/gbacore.c is Android's).
 * mGBA's libretro.c is compiled into this file (its `core` object is static), so we can read the GBA's memory directly. From Fusion Dual 3DS (Fire Emblem Dual 3DS and
 * Super Mario Advance Dual 3DS before it), with Aria's own: NO SLOWDOWN's rule, the wide picture, the battery save that is let finish, kills and rewind.
 *
 * WIDE: mGBA draws on the third core from a queue, a little behind the game, so that is where aoswide.c runs too: after each line mGBA has drawn, from the drawing core's own copies of
 * the registers, tiles, sprites and colours. The work RAM it reads (the room's records and block table) is copied as the game reaches line 0 (snap), so both belong to the same frame. */
#include "libretro.c"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdarg.h>
#include <sys/stat.h>
#include "gbacore.h"
#include "gbacore3ds.h"
#include "aoswide.h"
#include "aoswatch.h"
#include <mgba/internal/gba/renderers/video-software.h>
#include <mgba/internal/gba/renderers/proxy.h>
#ifdef SMA_CTR
#include <mgba/feature/video-logger.h>
#endif

/* from mgba-dual.patch */
extern int gbx_overclock;
extern unsigned gbx_vblank_waits;
extern void (*gbx_line_hook)(int y, int32_t bg2x, int32_t bg2y);

static char fe_sysdir[512] = ".", fe_savedir[512] = ".", fe_savepath[600];
static int16_t abuf[16384 * 2];
static volatile int alen;
static uint16_t pad;
static int loaded;
static int fe_var_update, fe_cc, fe_blend; static const void *fe_rom;
static unsigned lag_frames;
static uint8_t *last_save; static size_t last_save_n;
static size_t save_mapped; static int save_mapped_set;       /* as gbacore.c: the save's size at a game's first frame, which is what RetroAchievements reads of it */
#ifdef SMA_CTR
static int fe_threaded;
void gba_set_threaded(int on) { fe_threaded = on; }
#endif
#ifdef __3DS__
/* how long the main core sat waiting for the drawing core at the end of a frame, for the timing line */
#include <3ds.h>
#include <mgba/internal/gba/renderers/proxy.h>
#include <mgba/feature/thread-proxy.h>
/* mGBA starts its drawing thread at the core's first reset and never checks that it started. With no thread nothing is ever drawn and the game runs on as if all was well. 1 it's running, -1 there's meant to be none,
   0 it failed: this leaves a finished thread in its place, so unloading the core can still join it. */
static void fe_noop(void *a) { (void)a; }
int gba_draw_thread_ok(void) {
  if (!core || !core->videoLogger) return -1;
  struct mVideoThreadProxy *p = (struct mVideoThreadProxy *)core->videoLogger;
  if (p->thread) return 1;
  p->thread = threadCreate(fe_noop, NULL, 0x1000, 0x30, -1, false);
  return 0;
}
static uint64_t fe_wait_ticks;
void gba_nudge(void);
static void (*fe_real_wait)(struct mVideoLogger *);
static void fe_timed_wait(struct mVideoLogger *l) { uint64_t t = svcGetSystemTick(); fe_real_wait(l); fe_wait_ticks += svcGetSystemTick() - t; }
uint64_t gba_wait_ticks(void) { uint64_t t = fe_wait_ticks; fe_wait_ticks = 0; return t; }
/* The main core never waits for a picture: the drawing core hands each finished frame over itself, into one of three buffers that go round between the two (it always has one to write,
   the main core always has one to show, and the third is the newest finished frame). */
#endif
#define ST GBA3_STRIDE
static uint64_t wide_ticks, line_ticks, span_ticks, span_at; static volatile int line_now = 160;   /* the drawing's time on ours, on all of it; the line it is at, 160: done */
static uint16_t *fe_lin[3]; static int fe_lw[3] = { 240, 240, 240 }, fe_w, fe_s = 1, fe_async; static volatile int fe_mid = 2;
static void (*fe_real_finish)(struct GBAVideoRenderer *);
static uint16_t *fe_pl[3]; static WidePlanes fe_info[3]; static uint8_t fe_haspl[3]; static volatile int planes_want;     /* LOOKS: the frame as cut-outs (aoswide.h), beside the plain one */
static uint16_t *prev1, *prev2; static int prev_w;           /* FRAME BLEND: the last two pictures */
/* The finished frame into one of the three buffers, on whichever core draws. GBA LCD COLORS and FRAME BLEND are done here (libretro.c's own would make the main core wait): blend is its
   "smart" one's idea, a pixel that goes back and forth between two colours is shown as the middle of them, so what the game flickers to look see-through does. */
static void fe_finish(struct GBAVideoRenderer *r) {
  fe_real_finish(r);
  line_now = 160; if (!fe_lin[0]) return;
  int w = 240, st = 256; const uint16_t *p = wide_frame(&w); if (p) st = w; else { w = 240; p = outputBuffer; }
  uint16_t *o = fe_lin[fe_w]; fe_haspl[fe_w] = p != outputBuffer && fe_pl[fe_w] && wide_planes_info(&fe_info[fe_w]);
  if (!fe_haspl[fe_w]) for (int y = 0; y < 160; y++) memcpy(o + y * ST, p + y * st, (size_t)w * 2);
  if (fe_blend && !fe_haspl[fe_w]) {
    if (!prev1) { prev1 = calloc(ST * 160, 2); prev2 = calloc(ST * 160, 2); }
    if (prev1 && prev2) {
      if (prev_w == w) for (int y = 0; y < 160; y++) { uint16_t *d = o + y * ST, *a = prev1 + y * ST, *b = prev2 + y * ST; for (int x = 0; x < w; x++) { unsigned c = d[x], q = a[x]; a[x] = c; if (c != q && c == b[x]) d[x] = (uint16_t)(((c ^ q) & 0xF7DE) >> 1) + (c & q); b[x] = q; } }
      else { memcpy(prev1, o, ST * 160 * 2); memcpy(prev2, o, ST * 160 * 2); prev_w = w; }
    }
  }
  const uint16_t *lut = fe_cc && !fe_haspl[fe_w] ? ccLUT : NULL;
  if (lut) for (int y = 0; y < 160; y++) { uint16_t *d = o + y * ST; for (int x = 0; x < w; x++) d[x] = lut[d[x]]; }
  fe_lw[fe_w] = w;
#ifdef __3DS__
  if (fe_haspl[fe_w]) GSPGPU_FlushDataCache(fe_pl[fe_w], WP_STRIDE * 320 * 2); else GSPGPU_FlushDataCache(o, ST * 160 * 2); span_ticks += svcGetSystemTick() - span_at;
#endif
  fe_w = __atomic_exchange_n(&fe_mid, fe_w | 4, __ATOMIC_ACQ_REL) & 3;
}
void gba_set_frames(uint16_t *a, uint16_t *b, uint16_t *c) { fe_lin[0] = a; fe_lin[1] = b; fe_lin[2] = c; }
/* the newest picture not yet taken, or NULL: GBA3_STRIDE x 160, *w of it used */
const uint16_t *gba_take_frame(int *w) {
  if (!(__atomic_load_n(&fe_mid, __ATOMIC_ACQUIRE) & 4)) return NULL;
  fe_s = __atomic_exchange_n(&fe_mid, fe_s, __ATOMIC_ACQ_REL) & 3;
  *w = fe_lw[fe_s];
  return fe_lin[fe_s];
}
/* with LOOKS on the picture comes as cut-outs only: stacked here when somebody asks for it plain (a save slot's little picture) */
const uint16_t *gba_shown_frame(int *w) {
  int n = *w = fe_lw[fe_s];
  if (fe_haspl[fe_s] == 1) {
    fe_haspl[fe_s] = 2;
    for (int y = 0; y < 160; y++) for (int x = 0; x < n; x++) {
      const uint16_t *q = fe_pl[fe_s] + y * WP_STRIDE + WP_M + x, v[4] = { q[0], q[WP_STRIDE / 2], q[160 * WP_STRIDE], q[160 * WP_STRIDE + WP_STRIDE / 2] }; int i = 3; while (i > 0 && !(v[i] & 1)) i--;
      fe_lin[fe_s][y * ST + x] = v[i] & 1 ? (v[i] & 0xFFC0) | (v[i] >> 1 & 31) : 0xF81F;       /* that colour: a hole, which there are none of */
    }
  }
  return fe_lin[fe_s];
}
/* the same frame's cut-outs, WP_STRIDE x 320, and what is known of it; NULL: it has none */
const uint16_t *gba_shown_planes(WidePlanes *o) { if (!fe_haspl[fe_s]) return NULL; *o = fe_info[fe_s]; return fe_pl[fe_s]; }
void gba_set_planes(uint16_t *a, uint16_t *b, uint16_t *c) { fe_pl[0] = a; fe_pl[1] = b; fe_pl[2] = c; }
void gba_want_planes(int on) { planes_want = on; }
int gba_frames_async(void) { return fe_async; }

/* ---- WIDE on the drawing core */
#define SNAP_END 0xE0C8u                                     /* to the end of the block table (0200A108, 510 blocks of 32 bytes) */
#define SNAPS 4
static uint8_t *snaps[SNAPS]; static volatile unsigned snap_in, snap_out; static int snap_sync = 1;
static volatile int wide_want; static int wide_mode;
static int32_t line_x, line_y;
static void (*fe_real_line)(struct GBAVideoRenderer *, int), (*fe_game_line)(struct GBAVideoRenderer *, int);
static void take_snap(void) {
  const uint8_t *e = (const uint8_t *)((struct GBA *)core->board)->memory.wram; uint8_t *o = snaps[snap_in % SNAPS];
  if (!o) return;
  memcpy(o, e, 0xC0); memcpy(o + 0xA090, e + 0xA090, SNAP_END - 0xA090);
  if (gba_snap_objects) memcpy(o + 0x4E4, e + 0x4E4, 0xE0 * 0x84);
}
int gba_snap_objects;
static void line_at(int y, int32_t x, int32_t yy) { (void)y; line_x = x; line_y = yy; }
/* the drawing side: mGBA's own line, then ours from the same state */
static void fe_line_(struct GBAVideoRenderer *r, int y) {
  struct GBAVideoSoftwareRenderer *s = (struct GBAVideoSoftwareRenderer *)r;
  if (y == 0) {
    int want = planes_want && fe_pl[fe_w] ? planes_want : 0, w = wide_want ? wide_want : want ? 240 : 0;      /* LOOKS need our own drawing, even at the GBA's own width */
    snap_out++; if (wide_mode != w) { wide_mode = w; wide_set(wide_mode); }
    wide_planes(want); wide_planes_to(fe_pl[fe_w], fe_cc ? ccLUT : NULL);
  }
  if (!wide_mode || !snap_out || !snaps[(snap_out - 1) % SNAPS]) { fe_real_line(r, y); return; }
#ifdef __3DS__
  uint64_t t = svcGetSystemTick();
#endif
  WideSrc g = { (const uint8_t *)s->nextIo, (const uint8_t *)r->vram, (const uint8_t *)r->oam->raw, snaps[(snap_out - 1) % SNAPS], (const uint8_t *)fe_rom, r->palette, 0, 0, 0, s->normalPalette };
  int ours = wide_line_first(&g, y);
#ifdef __3DS__
  wide_ticks += svcGetSystemTick() - t;
#endif
  if (ours) {                                                  /* all of this line is ours: mGBA only keeps its own state going, and draws it afresh the next time it's asked */
    bool bg[4], ob = r->disableOBJ; memcpy(bg, r->disableBG, sizeof bg); memset(r->disableBG, 1, sizeof bg); r->disableOBJ = true;
    fe_real_line(r, y); memcpy(r->disableBG, bg, sizeof bg); r->disableOBJ = ob; s->scanlineDirty[y >> 5] |= 1u << (y & 31);
  } else fe_real_line(r, y);
#ifdef __3DS__
  t = svcGetSystemTick();
#endif
  g.bg2x = line_x; g.bg2y = line_y;
  wide_line_fast(&g, y, s->outputBuffer + s->outputBufferStride * y);
#ifdef __3DS__
  wide_ticks += svcGetSystemTick() - t;
#endif
}
static void fe_line(struct GBAVideoRenderer *r, int y) {
  line_now = y;
#ifdef __3DS__
  uint64_t t = svcGetSystemTick(); if (!y) span_at = t;
#endif
  fe_line_(r, y);
#ifdef __3DS__
  line_ticks += svcGetSystemTick() - t;
#endif
}
/* how many lines the drawing still has to do */
int gba_draw_behind(void) { int n = (int)(snap_in - snap_out); return n * 160 + 159 - (line_now < 160 ? line_now : 159); }
uint64_t gba_span_ticks(void) { uint64_t t = span_ticks; span_ticks = 0; return t; }
uint64_t gba_line_ticks(void) { uint64_t t = line_ticks; line_ticks = 0; return t; }
uint64_t gba_wide_ticks(void) { uint64_t t = wide_ticks; wide_ticks = 0; return t; }
/* The drawing core still has much of the last picture to do: this one isn't drawn, so the game keeps its speed and not its every picture. Decided at line 0, not where the game's
   frame begins: that is at the vertical blank, when the drawing has only just been given its lines. Three in a row at most */
#define LATE 100
static int late_row, late;
int gba_left_out(void) { int l = late; late = 0; return l; }
/* the game's side, as it reaches line 0. Never more than two frames ahead of the drawing: the queue would hold several, and the picture would come late */
static void fe_game(struct GBAVideoRenderer *r, int y) {
  if (y == 0) {
#ifdef __3DS__
    if (core->videoLogger && late_row < 3 && gba_draw_behind() > LATE) { late_row++; late = 1; ((struct GBA *)core->board)->video.frameskipCounter = 1; gba_nudge(); return; }
    late_row = 0;
    if (core->videoLogger) for (int i = 0; snap_in - snap_out >= 2 && i < 400; i++) { uint64_t t = svcGetSystemTick(); gba_nudge(); svcSleepThread(100000); fe_wait_ticks += svcGetSystemTick() - t; }
#endif
    take_snap(); __atomic_thread_fence(__ATOMIC_SEQ_CST); snap_in++;
  }
  fe_game_line(r, y);
}
void gba_set_wide(int w) { wide_want = w; }
/* mGBA makes its renderers anew at a load, so this looks every frame */
static void hook_renderer(void) {
  struct GBA *g = core->board; struct GBAVideoRenderer *front = g->video.renderer, *back = front;
  for (int i = 0; i < SNAPS; i++) if (!snaps[i]) snaps[i] = calloc(1, SNAP_END + 64);
  fe_rom = g->memory.rom; gbx_line_hook = line_at;
#ifdef __3DS__
  if (core->videoLogger) back = ((struct GBAVideoProxyRenderer *)front)->backend;
  if (back != front && back->drawScanline == fe_game) back->drawScanline = fe_line;      /* the first frame after a load ran without the queue */
#endif
  static struct GBAVideoRenderer *front_was; if (front != front_was) { front_was = front; snap_sync = 1; }
  if (snap_sync) {
#ifdef __3DS__
    if (core->videoLogger) core->videoLogger->wait(core->videoLogger);
#endif
    snap_in = snap_out = 0; snap_sync = 0;
  }
  if (back->drawScanline != fe_line && back->drawScanline != fe_game) { fe_real_line = back->drawScanline; back->drawScanline = fe_line; }
  if (back->finishFrame != fe_finish) { fe_real_finish = back->finishFrame; back->finishFrame = fe_finish; }
  if (front->drawScanline != fe_game) { fe_game_line = front->drawScanline; front->drawScanline = fe_game; }
}
#ifdef __3DS__
/* The drawing thread is only woken every 16 scanlines, and the frame's last packets come after the last of those. */
void gba_nudge(void) {
  struct mVideoLogger *l = core ? core->videoLogger : NULL;
  if (!l || !l->wake) return;
  l->lock(l); l->wake(l, 15); l->unlock(l);
}
#endif

static void fe_log(enum retro_log_level l, const char *fmt, ...) {
  char b[512]; va_list ap; va_start(ap, fmt); vsnprintf(b, sizeof b, fmt, ap); va_end(ap);
  if (l >= RETRO_LOG_WARN) gba_log(b);
}
static bool fe_env(unsigned cmd, void *d) {
  switch (cmd) {
  case RETRO_ENVIRONMENT_GET_LOG_INTERFACE: ((struct retro_log_callback *)d)->log = fe_log; return true;
  case RETRO_ENVIRONMENT_GET_SYSTEM_DIRECTORY: *(const char **)d = fe_sysdir; return true;
  case RETRO_ENVIRONMENT_GET_SAVE_DIRECTORY: *(const char **)d = fe_savedir; return true;
  case RETRO_ENVIRONMENT_SET_PIXEL_FORMAT: return *(enum retro_pixel_format *)d == RETRO_PIXEL_FORMAT_RGB565;
  case RETRO_ENVIRONMENT_GET_INPUT_BITMASKS: return true;
  case RETRO_ENVIRONMENT_GET_VARIABLE: {
    struct retro_variable *v = d; v->value = NULL;
    if (!strcmp(v->key, "mgba_use_bios")) v->value = "OFF";             /* built-in HLE BIOS, no file needed */
    else if (!strcmp(v->key, "mgba_skip_bios")) v->value = "ON";
    else if (!strcmp(v->key, "mgba_idle_optimization")) v->value = "Remove Known";
    else if (!strcmp(v->key, "mgba_frameskip")) v->value = "disabled";
    else if (!strcmp(v->key, "mgba_color_correction")) v->value = "OFF";                          /* ours: fe_finish */
    else if (!strcmp(v->key, "mgba_interframe_blending")) v->value = "OFF";                       /* ours: fe_finish */
    else if (!strcmp(v->key, "mgba_audio_low_pass_filter")) v->value = "disabled";
    else if (!strcmp(v->key, "mgba_allow_opposing_directions")) v->value = "no";
    else if (!strcmp(v->key, "mgba_force_gbp")) v->value = "OFF";
    return v->value != NULL;
  }
  case RETRO_ENVIRONMENT_GET_VARIABLE_UPDATE: *(bool *)d = fe_var_update; fe_var_update = 0; return true;
  case RETRO_ENVIRONMENT_GET_CAN_DUPE: *(bool *)d = true; return true;
  case RETRO_ENVIRONMENT_GET_CORE_OPTIONS_VERSION: *(unsigned *)d = 0; return true;
  case RETRO_ENVIRONMENT_SET_SYSTEM_AV_INFO: return true;
  default: return false;
  }
}
static void fe_video(const void *d, unsigned w, unsigned h, size_t pitch) { (void)d; (void)w; (void)h; (void)pitch; }       /* fe_finish has it already */
static size_t fe_audio_batch(const int16_t *d, size_t frames) {
  int n = (int)frames * 2;
  if (alen + n > (int)(sizeof abuf / 2)) n = (int)(sizeof abuf / 2) - alen;
  if (n > 0) { memcpy(abuf + alen, d, n * 2); alen += n; }
  return frames;
}
static void fe_audio(int16_t l, int16_t r) { int16_t s[2] = {l, r}; fe_audio_batch(s, 1); }
static void fe_poll(void) {}
static int16_t fe_input(unsigned port, unsigned dev, unsigned idx, unsigned id) {
  if (port || dev != RETRO_DEVICE_JOYPAD) return 0;
  if (id == RETRO_DEVICE_ID_JOYPAD_MASK) return pad;
  return (pad >> id) & 1;
}

/* NO SLOWDOWN, as on Android: 1 = in play only; titles, menus and loading keep the real clock. 2 = always (tests). */
static int fe_oc;
void gba_set_overclock(int on) { fe_oc = on; gbx_overclock = on == 2; }
/* mGBA's own table, made at the first use (a moment's work, so not before) */
void gba_set_color_correction(int on) {
  if (on && !ccLUT && loaded) { ccType = 1; _initColorCorrection(); ccType = 0; colorCorrectionEnabled = false; }
  fe_cc = on;
}
void gba_set_frame_blend(int on) { fe_blend = on; prev_w = 0; }
unsigned gba_lag_frames(void) { return lag_frames; }
/* The next frame isn't drawn (the 3DS's FRAME SKIP): the scanlines aren't rendered, everything else runs. */
void gba_skip_next_render(void) { if (loaded) ((struct GBA *)core->board)->video.frameskipCounter = 1; }
/* A layer left out of the picture (0-3 BG0-BG3, 4 sprites). The game doesn't know. */
void gba_enable_layer(int id, int on) { if (loaded) core->enableVideoLayer(core, (size_t)id, on != 0); }

void gba_set_savedir(const char *save) {
  snprintf(fe_savedir, sizeof fe_savedir, "%s", save);
  snprintf(fe_savepath, sizeof fe_savepath, "%s/game.sav", fe_savedir);
}
int gba_init(const char *sys, const char *save) {
  snprintf(fe_sysdir, sizeof fe_sysdir, "%s", sys); snprintf(fe_savedir, sizeof fe_savedir, "%s", save);
  snprintf(fe_savepath, sizeof fe_savepath, "%s/game.sav", fe_savedir);
  retro_set_environment(fe_env);
  retro_set_video_refresh(fe_video);
  retro_set_audio_sample(fe_audio);
  retro_set_audio_sample_batch(fe_audio_batch);
  retro_set_input_poll(fe_poll);
  retro_set_input_state(fe_input);
  retro_init();
  return 0;
}
static void remember_save(const uint8_t *s, size_t n) {
  free(last_save); last_save = malloc(n); last_save_n = last_save ? n : 0;
  if (last_save) memcpy(last_save, s, n);
}
static uint8_t *save_now(size_t *n) { if (!loaded) return NULL; uint8_t *s = retro_get_memory_data(RETRO_MEMORY_SAVE_RAM); *n = retro_get_memory_size(RETRO_MEMORY_SAVE_RAM); return s && *n ? s : NULL; }
/* The SD card won't rename over a file, so save_replace3 takes the old one away first: with the power gone just then, the new one is there as .tmp, whole */
static void save_load(void) {
  free(last_save); last_save = NULL; last_save_n = 0;
  size_t n; uint8_t *s = save_now(&n); if (!s) return;
  FILE *f = fopen(fe_savepath, "rb");
  if (!f) { char tmp[640]; snprintf(tmp, sizeof tmp, "%s.tmp", fe_savepath); f = fopen(tmp, "rb"); if (f) { fseek(f, 0, SEEK_END); if (ftell(f) < 0x2000) { fclose(f); f = NULL; } else fseek(f, 0, SEEK_SET); } }
  if (f) { fread(s, 1, n, f); fclose(f); }
  remember_save(s, n);
}
int save_replace3(const char *path, const void *d, size_t n) {
  char tmp[640]; snprintf(tmp, sizeof tmp, "%s.tmp", path);
  FILE *f = fopen(tmp, "wb"); if (!f) return 0;
  int ok = fwrite(d, 1, n, f) == n; if (fflush(f) || fsync(fileno(f))) ok = 0; if (fclose(f)) ok = 0;
  if (!ok) { remove(tmp); return 0; }
  remove(path);
  return rename(tmp, path) == 0;
}
int gba_save_flush(void) {
  size_t n; uint8_t *s = save_now(&n); if (!s) return 0;
  if (last_save && last_save_n == n && !memcmp(last_save, s, n)) return 0;
  if (!save_replace3(fe_savepath, s, n)) return -1;
  remember_save(s, n);
  return 1;
}
/* The same for the running game, which mustn't wait for the card: a copy to write (free it), or NULL when nothing has changed since the last one. */
void *gba_save_changed(size_t *n) {
  static int waits; uint8_t *s = save_now(n); if (!s) return NULL;
  if (((struct GBA *)core->board)->memory.savedata.dirty && ++waits < 10) return NULL;      /* the game is still writing it: the next look will do */
  waits = 0; if (last_save && last_save_n == *n && !memcmp(last_save, s, *n)) return NULL;
  void *c = malloc(*n); if (!c) return NULL;
  memcpy(c, s, *n); remember_save(s, *n);
  return c;
}
void gba_save_failed(void) { last_save_n = 0; }                 /* that copy was not written: try again */
/* As on Android (gbacore.c): a state brings its own copy of the save, so the game first gets the frames it needs to finish writing the one it has just made. */
void gba_save_settle(void) {
  if (!loaded) return;
  struct GBASavedata *sv = &((struct GBA *)core->board)->memory.savedata;
  unsigned held = pad; pad = 0;
  for (int i = 0; i < 240 && sv->dirty; i++) { gba_run(); alen = 0; }
  pad = held; sv->dirty = 0;
}
int gba_load_mem(const void *buf, size_t n, const char *path) {
  struct retro_game_info gi = { path, buf, n, NULL };
  gba_unload();
  loaded = retro_load_game(&gi);     /* mGBA copies the ROM */
#ifdef SMA_CTR
  /* mGBA's threaded video: the renderer on another core, fed from a queue. Read at the core's first reset, inside the first retro_run. */
  if (loaded) {
    mCoreConfigSetDefaultIntValue(&core->config, "threadedVideo", fe_threaded ? 1 : 0);
    if (!fe_threaded) core->videoLogger = NULL;        /* or the next reset goes on using the old thread */
  }
#endif
  if (loaded) { retro_set_controller_port_device(0, RETRO_DEVICE_JOYPAD); save_load(); }
  lag_frames = 0; snap_sync = 1; prev_w = 0; save_mapped = 0; save_mapped_set = 0;
  rw_clear(); aw_begin();
  return loaded ? 0 : -3;
}
int gba_load(const char *path) {
  FILE *f = fopen(path, "rb"); if (!f) return -1;
  fseek(f, 0, SEEK_END); long n = ftell(f); fseek(f, 0, SEEK_SET);
  void *buf = malloc(n);
  if (fread(buf, 1, n, f) != (size_t)n) { fclose(f); free(buf); return -2; }
  fclose(f);
  int r = gba_load_mem(buf, (size_t)n, path);
  free(buf);
  return r;
}
void gba_unload(void) { if (loaded) { gba_save_settle(); gba_save_flush(); retro_unload_game(); } loaded = 0; snap_sync = 1; rw_clear(); }
void gba_reset(void) { if (loaded) { gba_save_settle(); retro_reset(); } snap_sync = 1; rw_clear(); aw_begin(); }
void gba_set_pad(unsigned bits) { pad = bits; }
void gba_run(void) {
  if (!loaded) return;
#ifdef __3DS__
  if (core->videoLogger) {
    struct mVideoLogger *vl = core->videoLogger;
    if (vl->wait != fe_timed_wait) { fe_real_wait = vl->wait; vl->wait = fe_timed_wait; }
    fe_async = 1; vl->waitOnFlush = 0;              /* the drawing core hands its frames over itself (fe_finish) */
  } else fe_async = 0;
#endif
  hook_renderer();
  unsigned w0 = gbx_vblank_waits;
  if (fe_oc == 1) gbx_overclock = gba_peek(0x02000010) == 4;   /* in play (RAM-MAP.md) */
  retro_run();
  if (gbx_vblank_waits == w0) lag_frames++;
  if (!save_mapped_set) { save_mapped = retro_get_memory_size(RETRO_MEMORY_SAVE_RAM); save_mapped_set = 1; }
#ifdef __3DS__
  if (fe_async) gba_nudge();
#endif
  aw_frame();                         /* kills, the tracked drop, bosses (aoswatch.c) */
  rw_take();                          /* REWIND (rewind.c) */
}
const uint8_t *gba_work_ram(int iwram) { struct GBA *g = core->board; return iwram ? (const uint8_t *)g->memory.iwram : (const uint8_t *)g->memory.wram; }
const uint8_t *gba_save_ram(size_t *n) {
  *n = loaded && save_mapped_set && savedata ? (save_mapped < GBA_SIZE_FLASH1M ? save_mapped : GBA_SIZE_FLASH1M) : 0;
  return *n ? (const uint8_t *)savedata : NULL;
}
int gba_audio(int16_t *out, int max) { int n = alen < max ? alen : max; memcpy(out, abuf, n * 2);
  memmove(abuf, abuf + n, (alen - n) * 2); alen -= n; return n; }
double gba_fps(void) { struct retro_system_av_info av; retro_get_system_av_info(&av); return av.timing.fps; }
double gba_rate(void) { struct retro_system_av_info av; retro_get_system_av_info(&av); return av.timing.sample_rate; }

static uint8_t *region(uint32_t a, uint32_t *mask) {
  if (!loaded) return NULL;
  struct GBA *g = core->board;
  switch (a >> 24) {
  case 0x02: *mask = 0x3FFFF; return (uint8_t *)g->memory.wram;
  case 0x03: *mask = 0x7FFF;  return (uint8_t *)g->memory.iwram;
  case 0x04: if ((a & 0xFFFFFF) >= 0x400) return NULL; *mask = 0x3FF; return (uint8_t *)g->memory.io;
  case 0x05: *mask = 0x3FF;   return (uint8_t *)g->video.palette;
  case 0x06: { uint32_t o = a & 0x1FFFF; if (o >= 0x18000) return NULL; *mask = 0x1FFFF; return (uint8_t *)g->video.vram; }
  case 0x07: *mask = 0x3FF;   return (uint8_t *)g->video.oam.raw;
  case 0x08: case 0x09: { uint32_t o = a & 0x1FFFFFF; if (o >= g->memory.romSize) return NULL; *mask = 0x1FFFFFF; return (uint8_t *)g->memory.rom; }
  default: return NULL;
  }
}
int gba_peek(uint32_t a) { uint32_t m; uint8_t *p = region(a, &m); return p ? p[a & m] : 0; }
void gba_read(uint32_t a, uint8_t *out, size_t n) {
  uint32_t m; uint8_t *p = region(a, &m);
  if (!p) { memset(out, 0, n); return; }
  uint32_t o = a & m;
  if (o + n <= m + 1) { memcpy(out, p + o, n); return; }
  for (size_t i = 0; i < n; i++) out[i] = gba_peek(a + i);
}
void gba_poke(uint32_t a, unsigned v) {
  uint32_t m; uint8_t *p = region(a, &m);
  if (p && (a >> 24) >= 2 && (a >> 24) <= 3) p[a & m] = v;
}
size_t gba_state_size(void) { return loaded ? retro_serialize_size() : 0; }
int gba_state_save(void *buf, size_t n) { return loaded && retro_serialize(buf, n); }
int gba_state_load(const void *buf, size_t n) { if (!loaded) return 0; gba_save_settle(); rw_clear(); aw_loaded(); return retro_unserialize(buf, n); }
/* REWIND's states: mGBA's own, raw (no screenshot, no battery save, no extra data). */
size_t gba_raw_state_size(void) { return loaded ? core->stateSize(core) : 0; }
int gba_raw_state_save(void *buf) { return loaded && core->saveState(core, buf); }
int gba_raw_state_load(const void *buf) { aw_loaded(); return loaded && core->loadState(core, buf); }

#ifdef GBX_TRACE
/* the desktop driver (native/drive.c) on this core, so the two can be held together: tests/ctr/wide_same.py */
static uint16_t host_out[320 * 160]; static int host_w = 240;
static uint16_t host_pl[3][WP_STRIDE * 320]; static int host_planes, host_n, host_bad;
__attribute__((constructor)) static void host_frames(void) {
  static uint16_t lin[3][GBA3_STRIDE * 160]; gba_set_frames(lin[0], lin[1], lin[2]); const char *p = getenv("PLANES");
  if (p) { host_planes = atoi(p); gba_set_planes(host_pl[0], host_pl[1], host_pl[2]); gba_want_planes(host_planes); }
}
__attribute__((destructor)) static void host_said(void) { if (host_planes) fprintf(stderr, "planes %d holes %d\n", host_n, host_bad); }
/* the cut-outs, one on top of the other: the picture again (tests/ctr/planes_same.py). Its green has 5 bits, so both sides are held to that */
static void host_stack(int w) {
  WidePlanes k; if (getenv("PLANES")) for (int i = 0; i < w * 160; i++) host_out[i] &= 0xFFDF;
  if (!gba_shown_planes(&k)) return;
  int n; const uint16_t *b = gba_shown_frame(&n); host_n++; for (int y = 0; y < 160; y++) for (int x = 0; x < w; x++) { host_bad += b[y * GBA3_STRIDE + x] == 0xF81F; host_out[y * w + x] = b[y * GBA3_STRIDE + x]; }
}
const uint16_t *gba_frame(int *w, int *h, int *fresh) {
  int n; const uint16_t *p = gba_take_frame(&n); if (p) { host_w = n; for (int y = 0; y < 160; y++) memcpy(host_out + y * n, p + y * GBA3_STRIDE, (size_t)n * 2); host_stack(n); }
  *w = host_w; *h = 160; *fresh = 1; return host_out;
}
const uint16_t *gba_native_frame(int *stride) { *stride = VIDEO_WIDTH_MAX; return outputBuffer; }
void gba_wide_check(int on) { (void)on; }
void gba_set_look(int m) { (void)m; }
int gba_look(uint8_t *d, size_t n) { (void)d; (void)n; return 0; }
void gba_rom_poke(uint32_t a, unsigned v) { uint32_t m; uint8_t *p = region(a, &m); if (p && a >> 24 == 8) p[a & m] = v; }
#endif
