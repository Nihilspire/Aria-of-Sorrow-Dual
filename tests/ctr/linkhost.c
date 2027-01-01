/* linkhost rom dump.bin steps.txt outprefix [logo.bin] - (LAZY=1: a touch isn't drawn until the next tick or shot, as when the stylus is quicker than the page) the 3DS's Link screen (aoslink.c, aosart.c) on the desktop, driven by the same steps as the Android page (link_parity.py
 * has the list of them), from one of drive.c's dumps: IWRAM | EWRAM | IO | PAL | VRAM | OAM. Each shot is written as outprefix_name.565, a signed card as outprefix.card.
 * Pictures hold game art: they stay on this computer. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "dual3ds.h"

static uint8_t *dump; static double now = 1000; static const char *pre; static uint16_t fb[LINK_W * LINK_H]; static int lazy, owed;
Prefs pf;
static LinkIn in; static int watchLast[2] = { -1, 0 }, watchT[5] = { 0, 0, 0, 0, -1 }, killsOn; static Img *logo;

/* the app and the game, as far as the page asks */
void gba_read(uint32_t a, uint8_t *o, size_t n) { for (size_t i = 0; i < n; i++, a++) o[i] = a >> 24 == 2 ? dump[0x8000 + (a & 0x3FFFF)] : a >> 24 == 3 ? dump[a & 0x7FFF] : 0; }
void aw_target_get(int o[5]) { memcpy(o, watchT, sizeof watchT); }
void aw_last(int o[2]) { memcpy(o, watchLast, sizeof watchLast); }
void aw_kills(uint32_t o[AG_FOES]) { for (uint32_t i = 0; i < AG_FOES; i++) o[i] = killsOn ? i * 7 % 23 : 0; }
void app_target(int e, int i) { int t[5] = { e, i, 0, 0, -1 }; memcpy(watchT, t, sizeof t); }
void app_settings_changed(void) {}
double app_ms(void) { return now; }
uint32_t app_time(void) { return 1798549500u; }                          /* 2026-12-29 13:05, as the page's stand-in clock */
int app_kit_state(void) { return logo ? 2 : 0; }
const Img *kit_logo(void) { return logo; }
const Img *kit_pic(void) { return NULL; }
static uint8_t file[4096]; static size_t fileN;
int store_read(const char *name, void *b, size_t n) { (void)name; if (n > fileN) n = fileN; memcpy(b, file, n); return (int)n; }
void store_write(const char *name, const void *b, size_t n) { (void)name; if (n <= sizeof file) { memcpy(file, b, n); fileN = n; } }
int card_put(const Card *c) { char p[600]; snprintf(p, sizeof p, "%s.card", pre); FILE *f = fopen(p, "wb"); if (!f) exit(2); fwrite(c, 1, sizeof *c, f); fclose(f); return 1; }

static void *readAll(const char *p, size_t *n) { FILE *f = fopen(p, "rb"); if (!f) { perror(p); exit(2); } fseek(f, 0, SEEK_END); *n = (size_t)ftell(f); fseek(f, 0, SEEK_SET); void *b = malloc(*n + 1); if (fread(b, 1, *n, f) != *n) exit(2); fclose(f); return b; }
static void draw(void) { memset(fb, 0x55, sizeof fb); link_draw(fb); owed = 0; }      /* a page that leaves a pixel out shows */
static void touch(int down, int x, int y) { if (link_touch(down, x, y)) { if (lazy) owed = 1; else draw(); } }
/* anything at all in the game's memory and under the stylus: nothing may be read or written out of place */
static uint32_t rs; static int any(int n) { rs = rs * 1103515245u + 12345u; return (int)((rs >> 8) % (uint32_t)n); }
static void fuzz(int seed, int n) {
    static const uint32_t AT[] = { 0x10, 0x64, 0x8C, 0x8D, 0x9E, 0x9F, 0xA1, 0xAF, 0x526, 0x527, 0x52A, 0x52B, 0xA09A, 0xA09B, 0xA09E, 0xA09F, 0x13266, 0x13268, 0x13269, 0x1326C, 0x1326D, 0x13279, 0x1327E }; rs = (uint32_t)seed;
    for (int k = 0, down = 0, x = 0, y = 0; k < n; k++) {
        if (!any(6)) dump[0x8000 + AT[any((int)(sizeof AT / 4))]] = (uint8_t)any(256);
        if (!any(4)) dump[0x8000 + 0x10] = (uint8_t)(any(8) ? 4 : 6);
        if (!any(40)) for (int i = 0; i < 0x12F; i++) dump[0x8000 + 0x13266 + i] = (uint8_t)any(256);
        if (!any(40)) for (int i = 0; i < 0x280; i++) dump[0x8000 + 0xB4 + i] = (uint8_t)any(256);
        if (!any(30)) { watchLast[0] = any(114) - 1; watchLast[1]++; watchT[0] = any(113); watchT[1] = any(456); watchT[2] = any(99999); watchT[4] = any(9) - 1; }
        if (!any(60)) { pf.reveal = (uint8_t)any(2); pf.marks = (uint8_t)any(2); pf.guide = (uint8_t)any(2); pf.zoom = (uint8_t)(1 + any(2)); pf.tabSize = (uint8_t)any(4); pf.missing = (uint8_t)any(2); link_opts_changed(); }
        if (!any(400)) pf.frame = (uint8_t)any(6);
        if (!any(200)) link_tour();
        if (!any(50)) link_drawer();
        in.paused = !any(30); in.running = any(200) != 0; now += any(40);
        if (!any(3)) down = !down;
        x = any(3) ? x + any(21) - 10 : any(360) - 20; y = any(3) ? y + any(21) - 10 : any(280) - 20;
        touch(down, x, y);
        if (any(3)) { link_poll(&in); link_tick(&in); }
        if (any(3)) draw();
    }
}
static void opt(const char *k, int v) {
    if (!strcmp(k, "reveal")) pf.reveal = (uint8_t)v; else if (!strcmp(k, "marks")) pf.marks = (uint8_t)v; else if (!strcmp(k, "guide")) pf.guide = (uint8_t)v; else if (!strcmp(k, "zoom")) pf.zoom = (uint8_t)v;
    else if (!strcmp(k, "tabSize")) pf.tabSize = (uint8_t)v; else if (!strcmp(k, "frame")) pf.frame = (uint8_t)v; else if (!strcmp(k, "filter")) pf.missing = (uint8_t)v; else { fprintf(stderr, "option %s\n", k); exit(2); }
    link_opts_changed(); draw();
}
int main(int argc, char **argv) {
    if (argc < 5) { fprintf(stderr, "linkhost rom dump steps outprefix [logo]\n"); return 2; }
    size_t rn, n; uint8_t *rom = readAll(argv[1], &rn); dump = readAll(argv[2], &n); FILE *s = fopen(argv[3], "r"); if (!s) return 2;
    pre = argv[4];
    if (argc > 5) {                                                      /* w, h as 16 bits, then RGBA */
        uint8_t *b = readAll(argv[5], &n); int w = b[0] | b[1] << 8, h = b[2] | b[3] << 8; logo = img_new(w, h, 1);
        for (int i = 0; i < w * h; i++) { const uint8_t *q = b + 4 + i * 4; logo->px[i] = rgb565((uint32_t)(q[0] << 16 | q[1] << 8 | q[2])); logo->a[i] = q[3]; }
        free(b);
    }
    if (!ag_init(rom, rn)) { fprintf(stderr, "ag_init failed\n"); return 1; }
    memset(&pf, 0, sizeof pf); pf.marks = pf.guide = pf.zoom = pf.linkTour = 1;
    memset(&in, 0, sizeof in); in.running = 1; lazy = getenv("LAZY") != NULL;
    char line[200], k[40]; int a, b, begun = 0;
    while (fgets(line, sizeof line, s)) {
        char c = line[0]; const char *r = line + 1;
        if (c == 'F') { pf.linkTour = 0; continue; }                     /* before anything: a first start, the tour unseen */
        if (!begun) { begun = 1; link_init(); draw(); }
        if (c == 'T') { for (a = atoi(r); a > 0; a--) { now += 66; link_poll(&in); link_tick(&in); draw(); } }
        else if (c == 'A') { now += atoi(r); draw(); }
        else if (c == 'D' && sscanf(r, "%d %d", &a, &b) == 2) touch(1, a, b);
        else if (c == 'V' && sscanf(r, "%d %d", &a, &b) == 2) touch(1, a, b);
        else if (c == 'U') touch(0, 0, 0);
        else if (c == 'P' && sscanf(r, "%x %d", (unsigned *)&a, &b) == 2) dump[0x8000 + (a & 0x3FFFF)] = (uint8_t)b;
        else if (c == 'W') { if (sscanf(r, "%d %d %d %d %d %d %d", &watchLast[0], &watchLast[1], &watchT[0], &watchT[1], &watchT[2], &watchT[3], &watchT[4]) != 7) return 2; }
        else if (c == 'K') killsOn = atoi(r);
        else if (c == 'O' && sscanf(r, "%39s %d", k, &a) == 2) opt(k, a);
        else if (c == 'G') { link_drawer(); draw(); }
        else if (c == 'Y') { link_tour(); draw(); }
        else if (c == 'Z') in.paused = (uint8_t)atoi(r);
        else if (c == 'N') in.running = (uint8_t)atoi(r);
        else if (c == 'E') in.devUsed = (uint8_t)atoi(r);
        else if (c == 'X' && sscanf(r, "%d %d", &a, &b) == 2) fuzz(a, b);
        else if (c == 'S' && sscanf(r, "%39s", k) == 1) { if (owed) draw(); char p[600]; snprintf(p, sizeof p, "%s_%s.565", pre, k); FILE *f = fopen(p, "wb"); if (!f) return 2; fwrite(fb, 2, LINK_W * LINK_H, f); fclose(f); }
        else if (c != '\n') { fprintf(stderr, "step %s", line); return 2; }
    }
    fclose(s);
    return 0;
}
