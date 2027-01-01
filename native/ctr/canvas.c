/* canvas.c - what the 3DS port's screens draw with: rectangles and images with alpha, onto one RGB565 buffer at a time (the same few calls as the Android page's canvas). Row-major; main.c turns the buffers for the 3DS's framebuffers.
 * Fire Emblem Dual 3DS's, with an upside-down blit and a repeating pattern for Fusion's Link page. */
#include <stdlib.h>
#include <string.h>
#include "dual3ds.h"

/* a target for each thread: the Link page draws on its own while the main one makes what lies over the game */
static __thread struct { uint16_t *b; int w, h, x0, y0, x1, y1; } cv;
#define cvb cv.b
#define cvw cv.w
#define cvh cv.h
#define cx0 cv.x0
#define cy0 cv.y0
#define cx1 cv.x1
#define cy1 cv.y1

void cv_noclip(void) { cx0 = cy0 = 0; cx1 = cvw; cy1 = cvh; }
void cv_target(uint16_t *b, int w, int h) { cvb = b; cvw = w; cvh = h; cv_noclip(); }
void cv_clip(int x, int y, int w, int h) {
    cx0 = x < 0 ? 0 : x; cy0 = y < 0 ? 0 : y;
    cx1 = x + w > cvw ? cvw : x + w; cy1 = y + h > cvh ? cvh : y + h;
    if (cx1 < cx0) cx1 = cx0;
    if (cy1 < cy0) cy1 = cy0;
}
void cv_plot(int x, int y, uint16_t c) { if (x >= cx0 && x < cx1 && y >= cy0 && y < cy1) cvb[y * cvw + x] = c; }

/* a 0-32 */
static inline uint16_t blend(uint16_t d, uint16_t s, unsigned a) {
    uint32_t dd = (d | (uint32_t)d << 16) & 0x07E0F81Fu, ss = (s | (uint32_t)s << 16) & 0x07E0F81Fu;
    uint32_t r = ((((ss - dd) * a) >> 5) + dd) & 0x07E0F81Fu;
    return (uint16_t)(r | r >> 16);
}
static inline unsigned a32(int alpha) { return (unsigned)(alpha * 32 + 127) / 255; }

void rect(int x, int y, int w, int h, uint32_t rgb) {
    int x1 = x + w, y1 = y + h; uint16_t c = rgb565(rgb);
    if (x < cx0) x = cx0;
    if (y < cy0) y = cy0;
    if (x1 > cx1) x1 = cx1;
    if (y1 > cy1) y1 = cy1;
    if (x >= x1) return;
    for (; y < y1; y++) { uint16_t *d = cvb + y * cvw + x; for (int i = x1 - x; i > 0; i--) *d++ = c; }
}
void rectA(int x, int y, int w, int h, uint32_t rgb, int alpha) {
    int x1 = x + w, y1 = y + h; uint16_t c = rgb565(rgb); unsigned a = a32(alpha);
    if (x < cx0) x = cx0;
    if (y < cy0) y = cy0;
    if (x1 > cx1) x1 = cx1;
    if (y1 > cy1) y1 = cy1;
    if (x >= x1) return;
    for (; y < y1; y++) { uint16_t *d = cvb + y * cvw + x; for (int i = x1 - x; i > 0; i--, d++) *d = blend(*d, c, a); }
}
void frame(int x, int y, int w, int h, uint32_t rgb) { rect(x, y, w, 1, rgb); rect(x, y + h - 1, w, 1, rgb); rect(x, y, 1, h, rgb); rect(x + w - 1, y, 1, h, rgb); }

static void blitCore(const Img *im, int sx, int sy, int sw, int sh, int x, int y, int alpha) {
    if (!im) return;
    int x1 = x + sw, y1 = y + sh;
    if (x < cx0) { sx += cx0 - x; x = cx0; }
    if (y < cy0) { sy += cy0 - y; y = cy0; }
    if (x1 > cx1) x1 = cx1;
    if (y1 > cy1) y1 = cy1;
    if (x >= x1 || y >= y1) return;
    int n = x1 - x; unsigned ga = a32(alpha);
    for (; y < y1; y++, sy++) {
        const uint16_t *s = im->px + sy * im->w + sx; uint16_t *d = cvb + y * cvw + x;
        if (!im->a && alpha >= 255) { memcpy(d, s, n * 2); continue; }
        const uint8_t *m = im->a ? im->a + sy * im->w + sx : NULL;
        for (int i = 0; i < n; i++) {
            unsigned v = m ? m[i] : 255;
            if (!v) continue;
            if (v == 255 && alpha >= 255) d[i] = s[i];
            else d[i] = blend(d[i], s[i], alpha >= 255 ? a32(v) : (a32(v) * ga + 16) >> 5);
        }
    }
}
void blit(const Img *im, int x, int y) { if (im) blitCore(im, 0, 0, im->w, im->h, x, y, 255); }
void blitA(const Img *im, int x, int y, int alpha) { if (im) blitCore(im, 0, 0, im->w, im->h, x, y, alpha); }
void blitSub(const Img *im, int sx, int sy, int sw, int sh, int dx, int dy) { blitCore(im, sx, sy, sw, sh, dx, dy, 255); }
void blitSubFlipV(const Img *im, int sx, int sy, int sw, int sh, int dx, int dy) {
    if (!im) return;
    for (int j = 0; j < sh; j++) blitCore(im, sx, sy + sh - 1 - j, sw, 1, dx, dy + j, 255);
}
void pattern(const Img *im, int x, int y, int w, int h) {
    if (!im) return;
    int x1 = x + w, y1 = y + h;
    if (x < cx0) x = cx0;
    if (y < cy0) y = cy0;
    if (x1 > cx1) x1 = cx1;
    if (y1 > cy1) y1 = cy1;
    if (x >= x1) return;
    /* no divide on the ARM11: the modulo once per row, then stepped */
    int ky = y % im->h, k0 = x % im->w;
    for (int yy = y; yy < y1; yy++) {
        const uint16_t *s = im->px + ky * im->w; const uint8_t *m = im->a ? im->a + ky * im->w : NULL; uint16_t *d = cvb + yy * cvw;
        int k = k0;
        if (!m) for (int xx = x; xx < x1; xx++) { d[xx] = s[k]; if (++k == im->w) k = 0; }
        else for (int xx = x; xx < x1; xx++) { if (m[k] >= 128) d[xx] = s[k]; if (++k == im->w) k = 0; }
        if (++ky == im->h) ky = 0;
    }
}
void blitZoom(const Img *im, int x, int y, int w, int h) {
    if (!im || w <= 0 || h <= 0) return;
    uint32_t stepX = ((uint32_t)im->w << 16) / (uint32_t)w, stepY = ((uint32_t)im->h << 16) / (uint32_t)h;
    int ax = x < cx0 ? cx0 - x : 0, bx = x + w > cx1 ? cx1 - x : w;
    for (int yy = 0; yy < h; yy++) {
        int dy = y + yy; if (dy < cy0 || dy >= cy1) continue;
        int sy = (int)((stepY * (uint32_t)yy) >> 16);
        const uint16_t *s = im->px + sy * im->w; const uint8_t *m = im->a ? im->a + sy * im->w : NULL; uint16_t *d = cvb + dy * cvw + x;
        uint32_t f = stepX * (uint32_t)ax;
        for (int xx = ax; xx < bx; xx++, f += stepX) { int sx = (int)(f >> 16); if (!m || m[sx]) d[xx] = s[sx]; }
    }
}
void blitRaw(const uint16_t *src, int stride, int w, int h, int x, int y) {
    int sx = 0, sy = 0, x1 = x + w, y1 = y + h;
    if (x < cx0) { sx = cx0 - x; x = cx0; }
    if (y < cy0) { sy = cy0 - y; y = cy0; }
    if (x1 > cx1) x1 = cx1;
    if (y1 > cy1) y1 = cy1;
    if (x >= x1) return;
    for (; y < y1; y++, sy++) memcpy(cvb + y * cvw + x, src + sy * stride + sx, (size_t)(x1 - x) * 2);
}
/* nearest-neighbour */
void blitScaledSub(const uint16_t *src, int sstride, int sw, int sh, int x, int y, int w, int h) {
    if (w <= 0 || h <= 0) return;
    int ax = x < cx0 ? cx0 - x : 0, bx = x + w > cx1 ? cx1 - x : w, ay = y < cy0 ? cy0 - y : 0, by = y + h > cy1 ? cy1 - y : h;
    if (ax >= bx) return;
    uint32_t stepX = ((uint32_t)sw << 16) / (uint32_t)w;
    for (int yy = ay; yy < by; yy++) {
        const uint16_t *s = src + (yy * sh / h) * sstride; uint16_t *d = cvb + (y + yy) * cvw + x;
        uint32_t f = stepX * (uint32_t)ax;
        for (int xx = ax; xx < bx; xx++, f += stepX) d[xx] = s[f >> 16];
    }
}
void blitScaled(const uint16_t *src, int sw, int sh, int x, int y, int w, int h) { blitScaledSub(src, sw, sw, sh, x, y, w, h); }
/* a canvas's drawImage with smoothing off: each pixel takes the source pixel under its centre (blitScaled takes the one under its corner) */
void blitCentre(const uint16_t *src, int sw, int sh, int x, int y, int w, int h) {
    uint16_t row[400];
    if (w <= 0 || h <= 0 || w > 400) return;
    for (int j = 0; j < h; j++) {
        const uint16_t *s = src + (int)((2L * j + 1) * sh / (2L * h)) * sw;
        for (int i = 0; i < w; i++) row[i] = s[(2L * i + 1) * sw / (2L * w)];
        blitRaw(row, w, w, 1, x, y + j);
    }
}

Img *img_new(int w, int h, int alpha) {
    Img *im = malloc(sizeof *im); if (!im) return NULL;
    im->w = (short)w; im->h = (short)h;
    im->px = calloc((size_t)w * h, 2);
    im->a = alpha ? calloc((size_t)w, h) : NULL;
    if (!im->px || (alpha && !im->a)) { img_free(im); return NULL; }
    return im;
}
void img_free(Img *im) { if (im) { free(im->px); free(im->a); free(im); } }
