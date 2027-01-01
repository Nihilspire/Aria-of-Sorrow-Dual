/* gbacore.c - minimal libretro frontend around the statically linked mGBA core.
 * mGBA's libretro.c is compiled into this file (its `core` object is static), so we can read the GBA's memory
 * directly. */
#include "libretro.c"
#include "savefile.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdarg.h>
#include <sys/stat.h>
#include "gbacore.h"
#include "aoswide.h"
#include "aoswatch.h"

/* from mgba-dual.patch */
extern int gbx_overclock;
extern unsigned gbx_vblank_waits;
extern void (*gbx_line_hook)(int y, int32_t bg2x, int32_t bg2y);

static char aos_sysdir[512] = ".", aos_savedir[512] = ".", aos_savepath[600];
static uint16_t fb[WIDE_MAX * 160];
static int fb_w = 240, fb_h = 160, fb_new;
static int16_t abuf[16384 * 2];
static volatile int alen;
static uint16_t pad;
static int loaded;
static int aos_var_update, aos_cc, aos_blend;
static unsigned lag_frames;
static uint8_t *last_save; static size_t last_save_n;
/* RETRO_MEMORY_SAVE_RAM's size at the first frame after a load: what libretro.c's _setupMaps, run inside that first
 * retro_run, maps for RetroArch, and so what RetroAchievements reads there (gba_save_ram, ra.c; 0.12) */
static size_t save_mapped; static int save_mapped_set;

static void aos_log(enum retro_log_level l, const char *fmt, ...) {
  char b[512]; va_list ap; va_start(ap, fmt); vsnprintf(b, sizeof b, fmt, ap); va_end(ap);
  if (l >= RETRO_LOG_WARN) gba_log(b);
}
static bool aos_env(unsigned cmd, void *d) {
  switch (cmd) {
  case RETRO_ENVIRONMENT_GET_LOG_INTERFACE: ((struct retro_log_callback *)d)->log = aos_log; return true;
  case RETRO_ENVIRONMENT_GET_SYSTEM_DIRECTORY: *(const char **)d = aos_sysdir; return true;
  case RETRO_ENVIRONMENT_GET_SAVE_DIRECTORY: *(const char **)d = aos_savedir; return true;
  case RETRO_ENVIRONMENT_SET_PIXEL_FORMAT: return *(enum retro_pixel_format *)d == RETRO_PIXEL_FORMAT_RGB565;
  case RETRO_ENVIRONMENT_GET_INPUT_BITMASKS: return true;
  case RETRO_ENVIRONMENT_GET_VARIABLE: {
    struct retro_variable *v = d; v->value = NULL;
    if (!strcmp(v->key, "mgba_use_bios")) v->value = "OFF";             /* built-in HLE BIOS, no file needed */
    else if (!strcmp(v->key, "mgba_skip_bios")) v->value = "ON";
    else if (!strcmp(v->key, "mgba_idle_optimization")) v->value = "Remove Known";
    else if (!strcmp(v->key, "mgba_frameskip")) v->value = "disabled";
    else if (!strcmp(v->key, "mgba_color_correction")) v->value = aos_cc ? "GBA" : "OFF";
    else if (!strcmp(v->key, "mgba_interframe_blending")) v->value = aos_blend ? "mix_smart" : "OFF";
    else if (!strcmp(v->key, "mgba_audio_low_pass_filter")) v->value = "disabled";
    else if (!strcmp(v->key, "mgba_allow_opposing_directions")) v->value = "no";
    else if (!strcmp(v->key, "mgba_force_gbp")) v->value = "OFF";
    return v->value != NULL;
  }
  case RETRO_ENVIRONMENT_GET_VARIABLE_UPDATE: *(bool *)d = aos_var_update; aos_var_update = 0; return true;
  case RETRO_ENVIRONMENT_GET_CAN_DUPE: *(bool *)d = true; return true;
  case RETRO_ENVIRONMENT_GET_CORE_OPTIONS_VERSION: *(unsigned *)d = 0; return true;
  case RETRO_ENVIRONMENT_SET_SYSTEM_AV_INFO: return true;
  default: return false;
  }
}
static int was_wide;                                                        /* the last frame's width while it was a room's, else 0 */
static void aos_video(const void *d, unsigned w, unsigned h, size_t pitch) {
  if (!d) return;
  if (w > 240) w = 240; if (h > 160) h = 160;
  int ww; const uint16_t *wf = wide_frame(&ww);
  if (wf && h == 160) {                                                     /* WIDE: this frame is a room */
    fb_w = ww; fb_h = 160;
    if (colorCorrectionEnabled && ccLUT) for (int i = 0; i < ww * 160; i++) fb[i] = ccLUT[wf[i]];
    else memcpy(fb, wf, (size_t)ww * 160 * 2);
    fb_new = 1; was_wide = ww; return;
  }
  /* 0.25: between two rooms the game shows black, and for some of those frames there is no room to draw. Black is black at any width: it keeps the room's, or the
   * stone border flashes up at the sides at the door (tests/wide_flash.py; Circle of the Moon Dual 0.22's). */
  if (was_wide && w == 240 && h == 160) {
    int black = 1;
    for (unsigned y = 0; y < h && black; y++) { const uint16_t *p = (const uint16_t *)((const uint8_t *)d + y * pitch); for (unsigned x = 0; x < w; x++) if (p[x]) { black = 0; break; } }
    if (black) { fb_w = was_wide; fb_h = 160; memset(fb, 0, (size_t)was_wide * 160 * 2); fb_new = 1; return; }
  }
  was_wide = 0;
  fb_w = w; fb_h = h;
  for (unsigned y = 0; y < h; y++) memcpy(fb + y * w, (const uint8_t *)d + y * pitch, w * 2);
  fb_new = 1;
}
/* WIDE (aoswide.c): the same line, drawn wider, before mGBA draws its own. */
static int wide_checking;
static void aos_line(int y, int32_t bg2x, int32_t bg2y) {
  struct GBA *g = core->board;
  WideSrc s = { (const uint8_t *)g->memory.io, (const uint8_t *)g->video.vram, (const uint8_t *)g->video.oam.raw,
    (const uint8_t *)g->memory.wram, (const uint8_t *)g->memory.rom, g->video.palette, wide_checking, bg2x, bg2y };
  wide_line(&s, y);
}
/* The game draws its objects from x = -64 to 304 (0803AC82) and makes them 48 px past the screen's sides as it scrolls (0800F750): WIDE shows
 * 44 at most, so its edges need no change to the game. */
void gba_set_wide(int w) { wide_set(w); was_wide = 0; gbx_line_hook = w ? aos_line : NULL; }
void gba_wide_check(int on) { wide_checking = on; }
void gba_set_look(int mode) { look_set(mode); }
/* A 3D layer's coverage as the shader gets it (0.20): sixteen steps, 15 to 255, and 8 less where it is marked (even in aoswide.c: a lamp on the wall, stone that stands back, the
 * far picture on the wall). One apart was lost on a phone: its graphics chip blends a trace of the next pixel in, and outlines went to the wall. */
static unsigned cover_out(unsigned a) { unsigned s = (a + 8) >> 4; if (!s) return 1; return s * 16 - 1 - (a & 1 ? 0 : 8); }
static uint32_t rgba[65536]; static const uint16_t *rgba_of; static int rgba_ok;
int gba_look(uint8_t *dst, size_t cap) {
  LookInfo k; int room = fb_h == 160 && look_frame(&k), w = room ? k.w : fb_w; if (w <= 0) return 0;
  int np = room ? 3 : 1, n3 = room && k.w3 ? 3 + (k.veil != 0) : 0; size_t bytes = LOOK_HEAD + (size_t)w * 160 * 4 * np + (n3 ? (size_t)k.w3 * k.h3 * 4 * n3 + (size_t)(k.nq + k.nw) * 8 : 0);
  if (cap < bytes) return 0;
  uint32_t *o = (uint32_t *)(dst + LOOK_HEAD); const uint16_t *lut = colorCorrectionEnabled ? ccLUT : NULL;
  if (!rgba_ok || rgba_of != lut) { rgba_ok = 1; rgba_of = lut; for (unsigned i = 0; i < 65536; i++) { unsigned c = lut ? lut[i] : i, r = c >> 11, g = c >> 5 & 63, b = c & 31; rgba[i] = (r << 3 | r >> 2) | (g << 2 | g >> 4) << 8 | (b << 3 | b >> 2) << 16; } }
  if (!room) k.x = k.y = k.area = k.room = k.mean = k.pad = k.box = k.hung = k.saves = k.rigid = k.back = k.w3 = k.h3 = k.nq = k.nw = 0, k.sea = -1;
  if (room) for (int p = 0; p < 3; p++) for (int i = 0; i < w * 160; i++) *o++ = rgba[k.px[p * k.plane + i]] | (uint32_t)k.cl[p * k.plane + i] << 24;
  else for (int i = 0; i < w * 160; i++) {                                    /* fb has the colours corrected already */
    unsigned c = i < w * fb_h ? fb[i] : 0, r = c >> 11, g = c >> 5 & 63, b = c & 31;
    *o++ = (r << 3 | r >> 2) | (g << 2 | g >> 4) << 8 | (b << 3 | b >> 2) << 16 | (uint32_t)LK_FLAT << 29;
  }
  for (int p = 0; p < n3; p++) for (int i = 0; i < k.w3 * k.h3; i++) { uint32_t v = k.v3[p][i]; *o++ = v >> 16 ? rgba[v & 0xFFFF] | cover_out(v >> 16) << 24 : 0; }
  if (n3) memcpy(o, k.q, (size_t)(k.nq + k.nw) * 8);
  int32_t t[LOOK_HEAD / 4] = { LOOK_MAGIC, w, k.pad, k.x, k.y, k.area, k.room, k.mean, room, k.w3, k.h3, n3, k.nq, k.box | k.hung << 1 | k.saves << 2 | k.rigid << 3 | k.back << 4, k.sea, (int32_t)bytes }; int ev[24][4], n = aw_events(ev, 24), sx = 0, sy = 0, off = 0;
  if (room) { aw_soma(&sx, &sy); int d[8]; wide_debug(d); off = k.x + (w - 2 * k.pad - 240) / 2 - d[2]; }     /* the GBA's own screen in the room */
  t[16] = sx + off; t[17] = sy + k.y; t[18] = n; t[19] = k.nw; for (int i = 0; i < n; i++) { t[20 + i * 4] = ev[i][0]; t[21 + i * 4] = ev[i][1] + off; t[22 + i * 4] = ev[i][2] + k.y; t[23 + i * 4] = ev[i][3]; }
  memcpy(dst, t, sizeof t);
  return (int)bytes;
}
/* tests: mGBA's own 240 x 160 of the last frame */
const uint16_t *gba_native_frame(int *stride) { *stride = VIDEO_WIDTH_MAX; return outputBuffer; }
static size_t aos_audio_batch(const int16_t *d, size_t frames) {
  int n = (int)frames * 2;
  if (alen + n > (int)(sizeof abuf / 2)) n = (int)(sizeof abuf / 2) - alen;
  if (n > 0) { memcpy(abuf + alen, d, n * 2); alen += n; }
  return frames;
}
static void aos_audio(int16_t l, int16_t r) { int16_t s[2] = {l, r}; aos_audio_batch(s, 1); }
static void aos_poll(void) {}
static int16_t aos_input(unsigned port, unsigned dev, unsigned idx, unsigned id) {
  if (port || dev != RETRO_DEVICE_JOYPAD) return 0;
  if (id == RETRO_DEVICE_ID_JOYPAD_MASK) return pad;
  return (pad >> id) & 1;
}

/* NO SLOWDOWN: 1 = in play only; titles, menus and loading keep the real clock. 2 = always (tests). */
static int aos_oc;
void gba_set_overclock(int on) { aos_oc = on; gbx_overclock = on == 2; }
void gba_set_color_correction(int on) { aos_cc = on; aos_var_update = 1; }
void gba_set_frame_blend(int on) { aos_blend = on; aos_var_update = 1; }
unsigned gba_lag_frames(void) { return lag_frames; }

void gba_set_savedir(const char *save) {
  snprintf(aos_savedir, sizeof aos_savedir, "%s", save);
  snprintf(aos_savepath, sizeof aos_savepath, "%s/game.sav", aos_savedir);
}
int gba_init(const char *sys, const char *save) {
  snprintf(aos_sysdir, sizeof aos_sysdir, "%s", sys); snprintf(aos_savedir, sizeof aos_savedir, "%s", save);
  snprintf(aos_savepath, sizeof aos_savepath, "%s/game.sav", aos_savedir);
  retro_set_environment(aos_env);
  retro_set_video_refresh(aos_video);
  retro_set_audio_sample(aos_audio);
  retro_set_audio_sample_batch(aos_audio_batch);
  retro_set_input_poll(aos_poll);
  retro_set_input_state(aos_input);
  retro_init();
  return 0;
}
static void remember_save(const uint8_t *s, size_t n) {
  free(last_save);
  last_save = malloc(n);
  last_save_n = last_save ? n : 0;
  if (last_save) memcpy(last_save, s, n);
}
static void save_load(void) {
  free(last_save); last_save = NULL; last_save_n = 0;
  uint8_t *s = retro_get_memory_data(RETRO_MEMORY_SAVE_RAM); size_t n = retro_get_memory_size(RETRO_MEMORY_SAVE_RAM);
  if (!s || !n) return;
  FILE *f = fopen(aos_savepath, "rb");
  if (f) { fread(s, 1, n, f); fclose(f); }
  remember_save(s, n);
}
int gba_save_flush(void) {
  if (!loaded) return 0;
  uint8_t *s = retro_get_memory_data(RETRO_MEMORY_SAVE_RAM); size_t n = retro_get_memory_size(RETRO_MEMORY_SAVE_RAM);
  if (!s || !n) return 0;
  if (last_save && last_save_n == n && !memcmp(last_save, s, n)) return 0;
  if (!save_replace(aos_savepath, s, n)) return -1;
  remember_save(s, n);
  return 1;
}
/* A state brings its own copy of the battery save, and mGBA puts that copy over the real one until the game next writes. It
 * writes a changed save out 15 frames after the game's last write, and that wait outlives a load: loaded in the meantime, the
 * state's save went into game.sav, or what the game had just saved was dropped, as it was on leaving, a reset, or HOME when
 * Android then closed the app (tests/savetest.py). So the game first gets the frames it needs to finish saving (0.7; Zero
 * Mission Dual 0.12's, by way of Circle of the Moon Dual 0.9). Nothing to do, nothing run. */
void gba_save_settle(void) {
  if (!loaded) return;
  struct GBASavedata *sv = &((struct GBA *)core->board)->memory.savedata;
  unsigned held = pad; pad = 0;
  for (int i = 0; i < 240 && sv->dirty; i++) { gba_run(); alen = 0; }
  pad = held; sv->dirty = 0;
}
int gba_load(const char *path) {
  FILE *f = fopen(path, "rb"); if (!f) return -1;
  fseek(f, 0, SEEK_END); long n = ftell(f); fseek(f, 0, SEEK_SET);
  if (n <= 0 || n > 0x2000000) { fclose(f); return -2; }
  void *buf = malloc(n);
  if (!buf || fread(buf, 1, n, f) != (size_t)n) { fclose(f); free(buf); return -2; }
  fclose(f);
  struct retro_game_info gi = { path, buf, (size_t)n, NULL };
  if (loaded) { gba_save_settle(); gba_save_flush(); retro_unload_game(); }
  loaded = retro_load_game(&gi);     /* mGBA copies the ROM */
  free(buf);
  if (loaded) { retro_set_controller_port_device(0, RETRO_DEVICE_JOYPAD); save_load(); }
  lag_frames = 0;
  save_mapped = 0; save_mapped_set = 0;
  rw_clear(); aw_begin();
  return loaded ? 0 : -3;
}
void gba_unload(void) { if (loaded) { gba_save_settle(); gba_save_flush(); retro_unload_game(); } loaded = 0; rw_clear(); }
void gba_reset(void) { if (loaded) { gba_save_settle(); retro_reset(); } rw_clear(); aw_begin(); }
void gba_set_pad(unsigned bits) { pad = bits; }
void gba_run(void) {
  if (!loaded) return;
  unsigned w0 = gbx_vblank_waits;
  if (aos_oc == 1) gbx_overclock = gba_peek(0x02000010) == 4;   /* in play (RAM-MAP.md) */
  retro_run();
  if (gbx_vblank_waits == w0) lag_frames++;
  if (!save_mapped_set) { save_mapped = retro_get_memory_size(RETRO_MEMORY_SAVE_RAM); save_mapped_set = 1; }
  aw_frame();                         /* kills, the tracked drop, bosses, pictures (aoswatch.c) */
  rw_take();                          /* REWIND (rewind.c): a state into the history, unless this frame drew a step back */
}
/* The battery save's buffer (libretro.c's, GBA_SIZE_FLASH1M long) and *n the part RetroArch is given as save RAM
 * (above); NULL before a game's first frame. */
const uint8_t *gba_save_ram(size_t *n) {
  *n = loaded && save_mapped_set && savedata ? (save_mapped < GBA_SIZE_FLASH1M ? save_mapped : GBA_SIZE_FLASH1M) : 0;
  return *n ? (const uint8_t *)savedata : NULL;
}
const uint16_t *gba_frame(int *w, int *h, int *fresh) { *w = fb_w; *h = fb_h; *fresh = fb_new; fb_new = 0; return fb; }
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
#ifdef GBX_TRACE
void gba_rom_poke(uint32_t a, unsigned v) { uint32_t m; uint8_t *p = region(a, &m); if (p && a >> 24 == 8) p[a & m] = v; }   /* tests only */
#endif
size_t gba_state_size(void) { return loaded ? retro_serialize_size() : 0; }
int gba_state_save(void *buf, size_t n) { return loaded && retro_serialize(buf, n); }
int gba_state_load(const void *buf, size_t n) { if (!loaded) return 0; gba_save_settle(); rw_clear(); aw_loaded(); return retro_unserialize(buf, n); }
/* REWIND's states: mGBA's own, raw (no screenshot, no battery save, no extra data). */
size_t gba_raw_state_size(void) { return loaded ? core->stateSize(core) : 0; }
int gba_raw_state_save(void *buf) { return loaded && core->saveState(core, buf); }
int gba_raw_state_load(const void *buf) { aw_loaded(); return loaded && core->loadState(core, buf); }
