/* drive.c - desktop test driver (Aria of Sorrow Dual). Usage: drive rom script
 * script lines:  run N [buttons]   (buttons: U D L R A B T(start) E(select) Q(L) W(R))
 *                tap buttons (6 frames down, 6 up) | shot out.ppm | dump out.bin (see DUMP layout) | save f | load f
 *                poke addr val | peek addr [n] | oc 0/1 | lag (prints lag frames so far) | find hexbytes (searches RAM)
 * REWIND (0.12, rewind.c; tests/rewind/rewind.sh): rw ON MB EVERY | walk N SEED [START] (N frames of a made-up walk, its
 * buttons from SEED and the frame's number, each state's hash kept) | back K (K steps back as the app takes them: a step,
 * then a frame with no buttons; each rebuilt state checked against the hash kept) | step1 (one step back, no frame) |
 * ramhash TAG (a hash of the memory and the picture) | rwinfo */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "gbacore.h"
#include "titlemusic.h"
#include <pthread.h>
#include <unistd.h>
#include "aoswide.h"
#include "aoswatch.h"
#include "libretro.h"
void gba_log(const char *m) { fputs(m, stderr); }
/* DUMP layout: IWRAM 0x8000 | EWRAM 0x40000 | IO 0x400 | PAL 0x400 | VRAM 0x18000 | OAM 0x400 */
static const struct { uint32_t a, n; } DUMP[] = { {0x03000000,0x8000},{0x02000000,0x40000},{0x04000000,0x400},
  {0x05000000,0x400},{0x06000000,0x18000},{0x07000000,0x400} };
static unsigned parse(const char *s) {
  unsigned b = 0;
  for (; s && *s; s++) switch (*s) {
    case 'U': b |= 1 << RETRO_DEVICE_ID_JOYPAD_UP; break;   case 'D': b |= 1 << RETRO_DEVICE_ID_JOYPAD_DOWN; break;
    case 'L': b |= 1 << RETRO_DEVICE_ID_JOYPAD_LEFT; break; case 'R': b |= 1 << RETRO_DEVICE_ID_JOYPAD_RIGHT; break;
    case 'A': b |= 1 << RETRO_DEVICE_ID_JOYPAD_A; break;    case 'B': b |= 1 << RETRO_DEVICE_ID_JOYPAD_B; break;
    case 'T': b |= 1 << RETRO_DEVICE_ID_JOYPAD_START; break; case 'E': b |= 1 << RETRO_DEVICE_ID_JOYPAD_SELECT; break;
    case 'Q': b |= 1 << RETRO_DEVICE_ID_JOYPAD_L; break;    case 'W': b |= 1 << RETRO_DEVICE_ID_JOYPAD_R; break; }
  return b;
}
static long frames; static int16_t tmp[16384];
/* trace lo hi max file: log every CPU write in [lo,hi) (frame, addr, size, value, pc, lr). "trace off" stops. */
extern void (*gbx_trace_hook)(uint32_t, uint32_t, int, uint32_t, uint32_t);
static FILE *tf; static uint32_t tlo, thi; static long tmax, tn;
extern void (*gbx_read_hook)(uint32_t, int, uint32_t, uint32_t);
static FILE *rf; static uint32_t rlo, rhi; static long rmax, rn;
static void rhook(uint32_t a, int s, uint32_t pc, uint32_t lr) {
  if (a + s <= rlo || a >= rhi || rn >= rmax) return;
  fprintf(rf, "%ld %08X %d %08X %08X\n", frames, a, s, pc, lr); rn++;
}
static void thook(uint32_t a, uint32_t v, int s, uint32_t pc, uint32_t lr) {
  if (a + s <= tlo || a >= thi || tn >= tmax) return;
  fprintf(tf, "%ld %08X %d %08X %08X %08X\n", frames, a, s, s == 1 ? v & 0xFF : s == 2 ? v & 0xFFFF : v, pc, lr); tn++;
}
static void step(int n) { for (int i = 0; i < n; i++) { gba_run(); gba_audio(tmp, 16384); frames++; } }

/* ---- REWIND checks */
const uint8_t *rw_newest(size_t *n);
static uint64_t fnv(uint64_t h, const uint8_t *p, size_t n) { for (size_t i = 0; i < n; i++) { h ^= p[i]; h *= 1099511628211ULL; } return h; }
static uint64_t raw_hash(void) {
  static uint8_t *b; static size_t bn; size_t n = gba_raw_state_size();
  if (bn < n) { free(b); b = calloc(1, n); bn = n; }
  gba_raw_state_save(b); return fnv(1469598103934665603ULL, b, n);
}
static uint64_t ram_hash(void) {
  uint8_t *buf = malloc(0x40000); uint64_t h = 1469598103934665603ULL;
  for (int k = 0; k < 6; k++) { gba_read(DUMP[k].a, buf, DUMP[k].n); h = fnv(h, buf, DUMP[k].n); }
  int w, hh, f; const uint16_t *p = gba_frame(&w, &hh, &f); h = fnv(h, (const uint8_t *)p, (size_t)w * hh * 2);
  free(buf); return h;
}
static uint64_t hstack[40000]; static int hn;      /* the hash of each state REWIND took, newest last */
static unsigned walk_pad(int seed, int a) {        /* a made-up walk: a move every 12 frames */
  static const char *moves[] = { "R", "R", "RA", "L", "LA", "B", "RB", "D", "U", "", "LB", "RW" };
  unsigned x = (unsigned)seed * 2654435761u ^ (unsigned)(a / 12) * 40503u; x ^= x >> 13; x *= 1274126177u; x ^= x >> 16;
  return parse(moves[x % 12]);
}
static int bad_rebuilt, bad_roundtrip, steps_back, at_oldest, just_stepped;   /* just_stepped: REWIND takes no state after a step */
static void back1(int frame_after) {
  int r = rw_step();
  if (r < 0) { printf("rw_step -1\n"); return; }
  if (r == 1 && hn > 1) hn--;
  if (r == 0) at_oldest++;
  steps_back++;
  size_t n; const uint8_t *cur = rw_newest(&n);
  uint64_t hc = fnv(1469598103934665603ULL, cur, n);
  if (hc != hstack[hn - 1]) bad_rebuilt++;
  if (raw_hash() != hc) bad_roundtrip++;
  if (frame_after) { gba_set_pad(0); step(1); } else just_stepped = 1;
}
static void *music_stopper(void *ms) { usleep(*(int *)ms * 1000); title_music_stop = 1; return 0; }
int main(int argc, char **argv) {
  gba_init(".", argc > 3 ? argv[3] : ".");
  if (gba_load(argv[1])) { fprintf(stderr, "load failed\n"); return 1; }
  gba_set_overclock(1);   /* as the app runs by default; "oc 0" for real speed, "oc 2" forces it on everywhere */
  fprintf(stderr, "fps %.4f rate %.0f state %zu\n", gba_fps(), gba_rate(), gba_state_size());
  FILE *sc = fopen(argv[2], "r"); char line[512];
  while (fgets(line, sizeof line, sc)) {
    char cmd[32] = "", a[400] = "", b[64] = ""; if (sscanf(line, "%31s %399s %63s", cmd, a, b) < 1 || cmd[0] == '#') continue;
    if (!strcmp(cmd, "run")) { gba_set_pad(parse(b)); step(atoi(a)); }
    else if (!strcmp(cmd, "tap")) { gba_set_pad(parse(a)); step(6); gba_set_pad(0); step(6); }
    else if (!strcmp(cmd, "shot")) { int w, h, f; const uint16_t *p = gba_frame(&w, &h, &f); FILE *o = fopen(a, "wb");
      fprintf(o, "P6 %d %d 255\n", w, h);
      for (int i = 0; i < w * h; i++) { uint16_t c = p[i]; fputc((c >> 11) << 3, o); fputc(((c >> 5) & 63) << 2, o); fputc((c & 31) << 3, o); }
      fclose(o); }
    else if (!strcmp(cmd, "dump")) { FILE *o = fopen(a, "wb"); uint8_t *buf = malloc(0x40000);
      for (int k = 0; k < 6; k++) { gba_read(DUMP[k].a, buf, DUMP[k].n); fwrite(buf, 1, DUMP[k].n, o); }
      free(buf); fclose(o); }
    else if (!strcmp(cmd, "save")) { size_t n = gba_state_size(); void *buf = malloc(n); gba_state_save(buf, n); FILE *o = fopen(a, "wb"); fwrite(buf, 1, n, o); fclose(o); free(buf); }
    else if (!strcmp(cmd, "load")) { FILE *i = fopen(a, "rb"); fseek(i, 0, SEEK_END); size_t n = ftell(i); rewind(i); void *buf = malloc(n); fread(buf, 1, n, i); fclose(i); printf("load %d\n", gba_state_load(buf, n)); free(buf); }
    else if (!strcmp(cmd, "poke")) { gba_poke(strtoul(a, 0, 16), strtoul(b, 0, 16)); }
    else if (!strcmp(cmd, "peek")) { uint32_t ad = strtoul(a, 0, 16); int n = b[0] ? atoi(b) : 1; printf("%08X:", ad); for (int i = 0; i < n; i++) printf(" %02X", gba_peek(ad + i)); printf("\n"); }
    else if (!strcmp(cmd, "trace")) {
      if (!strcmp(a, "off")) { gbx_trace_hook = NULL; if (tf) fclose(tf); tf = NULL; }
      else { char c[64], lo[32], hi[32], mx[32], fn[256]; sscanf(line, "%63s %31s %31s %31s %255s", c, lo, hi, mx, fn);
        tlo = strtoul(lo, 0, 16); thi = strtoul(hi, 0, 16); tmax = atol(mx); tn = 0; tf = fopen(fn, "w"); gbx_trace_hook = thook; } }
    else if (!strcmp(cmd, "rec")) {   /* rec N buttons file: run N frames, append IWRAM (32 KB) after each */
      char c[16], n[16], bt[64], fn[256]; sscanf(line, "%15s %15s %63s %255s", c, n, bt, fn);
      FILE *o = fopen(fn, "ab"); uint8_t *buf = malloc(0x8000); gba_set_pad(parse(bt[0] == '-' ? "" : bt));
      for (int i = 0; i < atoi(n); i++) { step(1); gba_read(0x03000000, buf, 0x8000); fwrite(buf, 1, 0x8000, o); }
      free(buf); fclose(o); }
    else if (!strcmp(cmd, "rtrace")) {   /* rtrace lo hi max file: log every CPU read in [lo,hi) */
      if (!strcmp(a, "off")) { gbx_read_hook = NULL; if (rf) fclose(rf); rf = NULL; }
      else { char c[64], lo[32], hi[32], mx[32], fn[256]; sscanf(line, "%63s %31s %31s %31s %255s", c, lo, hi, mx, fn);
        rlo = strtoul(lo, 0, 16); rhi = strtoul(hi, 0, 16); rmax = atol(mx); rn = 0; rf = fopen(fn, "w"); gbx_read_hook = rhook; } }
    else if (!strcmp(cmd, "rpoke")) { extern void gba_rom_poke(uint32_t, unsigned); gba_rom_poke(strtoul(a, 0, 16), strtoul(b, 0, 16)); }
    else if (!strcmp(cmd, "wide")) gba_set_wide(atoi(a));
    else if (!strcmp(cmd, "look")) gba_set_look(atoi(a));
    else if (!strcmp(cmd, "lookshot")) {   /* the last frame as LookRenderer gets it */
      static uint8_t lb[LOOK_MAX]; int n = gba_look(lb, sizeof lb); FILE *o = fopen(a, "wb"); fwrite(lb, 1, n, o); fclose(o); }
    else if (!strcmp(cmd, "lbench")) {   /* lbench N : N frames, each packed */
      static uint8_t lb[LOOK_MAX]; for (int i = 0; i < atoi(a); i++) { step(1); gba_look(lb, sizeof lb); } }
    else if (!strcmp(cmd, "lcheck")) {   /* lcheck [tag] : LOOKS' pictures against each other: the picture's middle is WIDE's own; where the wall or the sky is on top, the pictures without sprites
                                            show the same; with "look 2", 3D's pictures laid over each other are the picture, but for what it leaves out on purpose */
      static uint8_t lb[LOOK_MAX]; int n0 = gba_look(lb, sizeof lb), fw, fh, f, m0 = 0, m1 = 0, m3 = 0, x3 = -1, y3 = -1, k3 = 0, n[8] = { 0 }, water = 0; const uint16_t *p = gba_frame(&fw, &fh, &f); const int32_t *t = (const int32_t *)lb; const uint32_t *q = (const uint32_t *)(lb + LOOK_HEAD); int w = t[1], pad = t[2];
      if (!n0 || !t[8]) { printf("lcheck %s flat\n", a); continue; }
      const uint32_t *v3 = q + 480 * w; int W = t[9], P3 = t[9] * t[10];
      for (int y = 0; y < 160; y++) for (int x = 0; x < w; x++) { uint32_t v = q[y * w + x], b = q[160 * w + y * w + x], s = q[320 * w + y * w + x]; int k = v >> 29; n[k]++; water += v >> 24 & 1;
        if (x >= pad && x < w - pad) { unsigned c = p[y * fw + x - pad], r = c >> 11, g = c >> 5 & 63, l = c & 31; m0 += (v & 0xFFFFFF) != (r << 3 | r >> 2 | (g << 2 | g >> 4) << 8 | (l << 3 | l >> 2) << 16); }
        if (k == 0) m1 += ((b >> 29) != 0) || ((v ^ s) & 0xFFFFFF) || ((v ^ b) & 0xFFFFFF); else if (k == 1) m1 += (b >> 29) != 1 || ((v ^ b) & 0xFFFFFF);
        if (W && k < 6 && x >= pad && x < w - pad) {
          int at = (y + V3_T) * W + x - pad + 96, c[3] = { s & 255, s >> 8 & 255, s >> 16 & 255 }, bad = 0;
          for (int z = 1; z < t[11] + 1; z++) { int pl = z == 1 ? 1 : z == 2 ? 0 : z - 1; uint32_t u = v3[pl * P3 + at]; int al = u >> 24; for (int j = 0; j < 3; j++) { c[j] = (u >> (8 * j) & 255) + c[j] * (255 - al) / 255; if (c[j] > 255) c[j] = 255; } }
          for (int j = 0; j < 3; j++) bad |= abs(c[j] - (int)(v >> (8 * j) & 255)) > 24;
          if (bad && !(v & 0xFFFFFF)) { uint32_t u = v3[at]; if (u >> 24 == 255 && (u & 255) < 64 && (u >> 8 & 255) < 64 && (u >> 16 & 255) < 64) bad = 0; }     /* solid black is masonry in 3D (0.18) */
          if (bad) { if (!m3++) x3 = x, y3 = y, k3 = k; } } }
      printf("lcheck %s w %d at %d,%d room %d/%d mean %d picture %d plates %d far %d wall %d front %d near %d glow %d veil %d flat %d 3d %d first %d,%d of %d quads %d water %d box %d ev %d\n", a, w, t[3], t[4], t[5], t[6], t[7], m0, m1, n[0], n[1], n[2], n[3], n[4], n[5], n[6], m3, x3, y3, k3, t[12], water, t[13], t[18]); }
    else if (!strcmp(cmd, "stone")) {   /* stone file w h px py pw ph : the border round a picture, as gbajni's stone draws it */
      int w, h, px, py, pw, ph; if (sscanf(line, "%*s %399s %d %d %d %d %d %d", a, &w, &h, &px, &py, &pw, &ph) != 7) continue;
      FILE *o = fopen(a, "wb"); fprintf(o, "P6 %d %d 255\n", w, h);
      for (int y = 0; y < h; y++) for (int x = 0; x < w; x++) { int dx = x < px ? px - x : x >= px + pw ? x - px - pw + 1 : 0, dy = y < py ? py - y : y >= py + ph ? y - py - ph + 1 : 0, d = dx > dy ? dx : dy;
        uint32_t s = d ? wide_stone(d - 1, x - px, y - py) : 0; fputc(s >> 16, o); fputc(s >> 8 & 255, o); fputc(s & 255, o); }
      fclose(o); }
    else if (!strcmp(cmd, "watch")) { static char j[8192]; aw_json(j, sizeof j); printf("watch %s\n", j); }
    else if (!strcmp(cmd, "plate")) printf("plate %d\n", aw_plate());
    else if (!strcmp(cmd, "target")) aw_target(atoi(a), atoi(b));
    else if (!strcmp(cmd, "wsave")) printf("wsave %d\n", aw_save(a));
    else if (!strcmp(cmd, "wload")) printf("wload %d\n", aw_load(a));
    else if (!strcmp(cmd, "wcheck")) {   /* wcheck [tag] [buttons=none] : one frame, the middle of WIDE against mGBA's own picture */
      extern void wide_debug(int *); int d[8], w, h, f, st, bad = 0, x0 = -1, y0 = -1; gba_wide_check(1); step(1); gba_wide_check(0); wide_debug(d);
      const uint16_t *p = gba_frame(&w, &h, &f), *q = gba_native_frame(&st);
      if (w > 240) { int off = (w - 240) / 2 - d[2];
        for (int y = 0; y < 160; y++) for (int x = 0; x < 240; x++) { int c = x + off; if (c < 0 || c >= w) continue;
          if ((y < 40 || y >= 136) && 1) { } if (p[y * w + c] != q[y * st + x]) { if (!bad) { x0 = x; y0 = y; } bad++; } } }
      printf("wcheck %s w %d s %d room %d main %d bad %d at %d,%d blk %d/%d ls %d %d %d\n", a, w, d[2], d[3], d[4], bad, x0, y0, d[0], d[1], d[5], d[6], d[7]); }
    else if (!strcmp(cmd, "oc")) gba_set_overclock(atoi(a));
#ifdef FAST_CORE
    else if (!strcmp(cmd, "core")) { extern int fast_core; fast_core = atoi(a); }   /* the 3DS's quick ways (ctr/armfast.c), off: mGBA's own */
#endif
    else if (!strcmp(cmd, "lag")) printf("frame %ld lag %u\n", frames, gba_lag_frames());
    else if (!strcmp(cmd, "flush")) printf("flush %d\n", gba_save_flush());
    else if (!strcmp(cmd, "quit")) { gba_unload(); return 0; }   /* as Quit to title does */
    else if (!strcmp(cmd, "reset")) gba_reset();
    else if (!strcmp(cmd, "home")) {   /* home file : what saveSession does on HOME (the state into file), and then Android closes the app */
      gba_save_settle(); gba_save_flush(); size_t n = gba_state_size(); void *buf = malloc(n); gba_state_save(buf, n); FILE *o = fopen(a, "wb"); fwrite(buf, 1, n, o); fclose(o); fflush(stdout); _Exit(0); }
    else if (!strcmp(cmd, "music")) { gba_set_overclock(0); title_music_stop = 0;                                   /* music out.wav [ms]: from power-on; ms: stopped by another thread after that long, then done afresh with an empty save, as the app does */
      if (atoi(b)) { pthread_t th; int ms = atoi(b); pthread_create(&th, 0, music_stopper, &ms); printf("music stopped %d\n", title_music_record(a)); pthread_join(th, 0); title_music_stop = 0; gba_unload();
        char sv[600]; snprintf(sv, sizeof sv, "%s/game.sav", argc > 3 ? argv[3] : "."); remove(sv); if (gba_load(argv[1])) return 1; }
      printf("music %d\n", title_music_record(a)); }
    else if (!strcmp(cmd, "extract")) { size_t n = aos_extract_size(); uint8_t *buf = malloc(n); int r = aos_extract(buf, n);
      printf("extract %d\n", r); if (r > 0) { FILE *o = fopen(a, "wb"); fwrite(buf, 1, r, o); fclose(o); } free(buf); }
    else if (!strcmp(cmd, "rw")) { rw_set(atoi(a), atoi(b), 1); hn = 0; }
    else if (!strcmp(cmd, "walk")) { char c[16], n[16], sd[16], st[16] = "0"; sscanf(line, "%15s %15s %15s %15s", c, n, sd, st);
      int N = atoi(n), S = atoi(sd), A0 = atoi(st);
      for (int i = 0; i < N; i++) { gba_set_pad(walk_pad(S, A0 + i)); step(1); if (just_stepped) just_stepped = 0; else if (hn < 40000) hstack[hn++] = raw_hash(); } }
    else if (!strcmp(cmd, "back")) { int K = atoi(a); bad_rebuilt = bad_roundtrip = steps_back = at_oldest = 0;
      for (int i = 0; i < K; i++) back1(1);
      printf("back %d: rebuilt wrong %d, load-save differs %d, at oldest %d\n", steps_back, bad_rebuilt, bad_roundtrip, at_oldest); }
    else if (!strcmp(cmd, "load1")) { rw_step(); just_stepped = 1; }   /* a step, nothing checked (rwdiff after it) */
    else if (!strcmp(cmd, "step1")) { bad_rebuilt = bad_roundtrip = steps_back = at_oldest = 0; back1(0);
      printf("step1: rebuilt wrong %d, load-save differs %d\n", bad_rebuilt, bad_roundtrip); }
    else if (!strcmp(cmd, "ramhash")) printf("ramhash %s %016llx\n", a, (unsigned long long)ram_hash());
    else if (!strcmp(cmd, "rwdiff")) {   /* where the newest state REWIND kept and a fresh one differ */
      size_t n; const uint8_t *cur = rw_newest(&n); uint8_t *b2 = calloc(1, n); gba_raw_state_save(b2); int k = 0;
      printf("rwdiff:"); for (size_t i = 0; i < n; i++) if (cur[i] != b2[i]) { if (k++ < 24) printf(" %zx:%02x/%02x", i, cur[i], b2[i]); }
      printf(" (%d bytes)\n", k); free(b2); }
    else if (!strcmp(cmd, "rwinfo")) { int o[10]; rw_info(o);
      printf("rwinfo states %d history %d KB state %d B take %d us mean %d us step %d B budget %d MB on %d\n", o[0], o[1], o[2], o[3], o[4], o[5], o[6], o[7]); }
    else if (!strcmp(cmd, "echo")) printf("%s", line + 5);
  }
  gba_save_flush();
  fprintf(stderr, "frames %ld lag %u\n", frames, gba_lag_frames());
  return 0;
}
