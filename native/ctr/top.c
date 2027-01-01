/* top.c - see top.h. From Fusion Dual 3DS's flat picture (Fire Emblem Dual 3DS's, from Super Mario Advance Dual 3DS).
 * Traps kept in mind, all met on real machines by those: textures are copied inside a frame, after C3D_FrameBegin (outside one citro3d's copy returns early and the next frame start finds
 * the GPU busy); never C3D_TexBind(n, NULL) for n > 0; an RGB8 target is cleared with 0x00RRGGBB. */
#include <3ds.h>
#include <citro3d.h>
#include <string.h>
#include <math.h>
#include "top.h"
extern const u8 quad_shbin[], look_shbin[]; extern const u32 quad_shbin_size, look_shbin_size;

#define OUT_SCREEN (GX_TRANSFER_IN_FORMAT(GX_TRANSFER_FMT_RGB8) | GX_TRANSFER_OUT_FORMAT(GX_TRANSFER_FMT_RGB8))
#define TILED(F) (GX_TRANSFER_IN_FORMAT(F) | GX_TRANSFER_OUT_FORMAT(F) | GX_TRANSFER_OUT_TILED(1) | GX_TRANSFER_FLIP_VERT(1))
#define TEX_565 TILED(GX_TRANSFER_FMT_RGB565)
#define TEX_5551 TILED(GX_TRANSFER_FMT_RGB5A1)
#define TEX_8888 TILED(GX_TRANSFER_FMT_RGBA8)

static C3D_RenderTarget *target, *right, *big;         /* right: the other eye; big: the picture drawn beside first, twice its size to be brought down evenly, or for a CRT's glass to bend */
static DVLB_s *dvlb; static shaderProgram_s prog; static int uProj; static C3D_Mtx proj; static C3D_AttrInfo attr;
static C3D_Tex texGame, texBorder[TG_BORDERS], texText;
static uint16_t *linBorder[TG_BORDERS], *linText;
static DVLB_s *dvlb2; static shaderProgram_s prog2; static int uProj2; static C3D_Mtx projBig; static C3D_AttrInfo attr2, attr3;
static C3D_Tex texPl, texPlSoft, texLight, texDot, texBig, texLook; static uint16_t *linLook; static int lookFor[6]; static const void *plPending; static const Looks *plLooks;
typedef struct { float x, y, z, u, v, r, g, b, a; } Dot; static Dot *dots; static int is3d;
static uint8_t dirty[TG_BORDERS], have[TG_BORDERS], textDirty; static const void *pending;

#define BIG_W 1024                                     /* the widest picture, 320 x 160, twice */
#define BIG_H 512
/* What the sparks are made of: at the left a soft round dot, at the right a ring (LookRenderer's SPARK) */
static float step3(float a, float b, float x) { x = (x - a) / (b - a); x = x < 0 ? 0 : x > 1 ? 1 : x; return x * x * (3 - 2 * x); }
static int looks_init(void) {
    right = C3D_RenderTargetCreate(240, 400, GPU_RB_RGB8, -1); if (!right) return 0;
    C3D_RenderTargetSetOutput(right, GFX_TOP, GFX_RIGHT, OUT_SCREEN);
    if (!C3D_TexInitVRAM(&texPl, 1024, 512, GPU_RGBA5551) || !C3D_TexInit(&texLight, LK_LW, LK_LH, GPU_RGBA8) || !C3D_TexInit(&texDot, 128, 64, GPU_L8) || !C3D_TexInitVRAM(&texLook, 512, 256, GPU_RGB565)) return 0;
    big = C3D_RenderTargetCreateFromTex(&texBig, GPU_TEXFACE_2D, 0, -1); linLook = linearAlloc(512 * 256 * 2); dots = linearAlloc(LK_MAX * 6 * sizeof(Dot)); if (!big || !linLook || !dots) return 0;
    memset(linLook, 0, 512 * 256 * 2); memset(texLight.data, 0, texLight.size); C3D_TexFlush(&texLight);
    uint8_t *d = texDot.data;
    for (int y = 0; y < 64; y++) for (int x = 0; x < 128; x++) {
        float u = ((x & 63) - 31.5f) / 30.5f, v = (y - 31.5f) / 30.5f, r = u * u + v * v, f = 0; if (r < 1) { if (x < 64) f = (1 - r) * (1 - r); else { r = sqrtf(r); f = step3(.80f, .95f, r) * step3(1, .96f, r); } }
        int m = 0; for (int b = 0; b < 3; b++) m |= (x >> b & 1) << (2 * b) | (y >> b & 1) << (2 * b + 1);
        d[((y >> 3) * 16 + (x >> 3)) * 64 + m] = (uint8_t)(f * 255);
    }
    C3D_TexFlush(&texDot);
    C3D_TexSetFilter(&texPl, GPU_NEAREST, GPU_NEAREST); C3D_TexSetFilter(&texLight, GPU_LINEAR, GPU_LINEAR); C3D_TexSetFilter(&texDot, GPU_LINEAR, GPU_LINEAR); C3D_TexSetFilter(&texBig, GPU_LINEAR, GPU_LINEAR); C3D_TexSetFilter(&texLook, GPU_NEAREST, GPU_NEAREST);
    C3D_Tex *all[] = { &texPl, &texLight, &texDot, &texBig, &texLook }; for (int i = 0; i < 5; i++) C3D_TexSetWrap(all[i], GPU_CLAMP_TO_EDGE, GPU_CLAMP_TO_EDGE);
    texPlSoft = texPl; C3D_TexSetFilter(&texPlSoft, GPU_LINEAR, GPU_LINEAR);
    dvlb2 = DVLB_ParseFile((u32 *)look_shbin, look_shbin_size); shaderProgramInit(&prog2); shaderProgramSetVsh(&prog2, &dvlb2->DVLE[0]); uProj2 = shaderInstanceGetUniformLocation(prog2.vertexShader, "projection");
    AttrInfo_Init(&attr2); AttrInfo_AddLoader(&attr2, 0, GPU_FLOAT, 3); AttrInfo_AddLoader(&attr2, 1, GPU_FLOAT, 2); AttrInfo_AddLoader(&attr2, 2, GPU_FLOAT, 2); AttrInfo_AddLoader(&attr2, 3, GPU_FLOAT, 2); AttrInfo_AddLoader(&attr2, 4, GPU_FLOAT, 4);
    AttrInfo_Init(&attr3); AttrInfo_AddLoader(&attr3, 0, GPU_FLOAT, 3); AttrInfo_AddLoader(&attr3, 1, GPU_FLOAT, 2); AttrInfo_AddLoader(&attr3, 4, GPU_FLOAT, 4); AttrInfo_AddFixed(&attr3, 2); AttrInfo_AddFixed(&attr3, 3);
    Mtx_Ortho(&projBig, 0.0f, BIG_W, BIG_H, 0.0f, 0.0f, 1.0f, true);
    return 1;
}
static void looks_fini(void) {
    C3D_TexDelete(&texPl); C3D_TexDelete(&texLight); C3D_TexDelete(&texDot); C3D_TexDelete(&texBig); C3D_TexDelete(&texLook); linearFree(linLook); linearFree(dots);
    shaderProgramFree(&prog2); DVLB_Free(dvlb2); C3D_RenderTargetDelete(right); C3D_RenderTargetDelete(big);
}
int tg_init(void) {
    if (!C3D_Init(C3D_DEFAULT_CMDBUF_SIZE)) return 0;
    if (!C3D_TexInitVRAM(&texBig, BIG_W, BIG_H, GPU_RGBA8)) return 0;          /* first: two thirds of one of the two banks of 3 MB, which the small ones would break up */
    target = C3D_RenderTargetCreate(240, 400, GPU_RB_RGB8, GPU_RB_DEPTH24_STENCIL8);
    if (!target) return 0;
    C3D_RenderTargetSetOutput(target, GFX_TOP, GFX_LEFT, OUT_SCREEN);
    if (!C3D_TexInitVRAM(&texGame, 512, 256, GPU_RGB565) || !C3D_TexInit(&texText, TG_TEXT_W, TG_TEXT_H, GPU_RGBA5551)) return 0;
    for (int i = 0; i < TG_BORDERS; i++) {
        if (!C3D_TexInitVRAM(&texBorder[i], 512, 256, GPU_RGB565)) return 0;
        linBorder[i] = linearAlloc(512 * 256 * 2); if (!linBorder[i]) return 0;
        memset(linBorder[i], 0, 512 * 256 * 2);
        C3D_TexSetFilter(&texBorder[i], GPU_NEAREST, GPU_NEAREST); C3D_TexSetWrap(&texBorder[i], GPU_CLAMP_TO_EDGE, GPU_CLAMP_TO_EDGE);
    }
    linText = linearAlloc(TG_TEXT_W * TG_TEXT_H * 2); if (!linText) return 0;
    memset(linText, 0, TG_TEXT_W * TG_TEXT_H * 2); textDirty = 1;
    C3D_TexSetFilter(&texGame, GPU_NEAREST, GPU_NEAREST); C3D_TexSetWrap(&texGame, GPU_CLAMP_TO_EDGE, GPU_CLAMP_TO_EDGE);
    C3D_TexSetFilter(&texText, GPU_NEAREST, GPU_NEAREST); C3D_TexSetWrap(&texText, GPU_CLAMP_TO_EDGE, GPU_CLAMP_TO_EDGE);
    dvlb = DVLB_ParseFile((u32 *)quad_shbin, quad_shbin_size);
    shaderProgramInit(&prog); shaderProgramSetVsh(&prog, &dvlb->DVLE[0]);
    uProj = shaderInstanceGetUniformLocation(prog.vertexShader, "projection");
    AttrInfo_Init(&attr); AttrInfo_AddLoader(&attr, 0, GPU_FLOAT, 3); AttrInfo_AddLoader(&attr, 1, GPU_FLOAT, 2);
    if (!looks_init()) return 0;
    Mtx_OrthoTilt(&proj, 0.0f, 400.0f, 240.0f, 0.0f, 0.0f, 1.0f, true);
    return 1;
}
void tg_fini(void) {
    if (!target) return;
    C3D_TexDelete(&texGame); C3D_TexDelete(&texText); linearFree(linText);
    for (int i = 0; i < TG_BORDERS; i++) { C3D_TexDelete(&texBorder[i]); linearFree(linBorder[i]); }
    looks_fini(); shaderProgramFree(&prog); DVLB_Free(dvlb); C3D_RenderTargetDelete(target); C3D_Fini(); target = NULL;
}
void tg_border(int k, const uint16_t *b) { for (int y = 0; y < 240; y++) memcpy(linBorder[k] + y * 512, b + y * 400, 400 * 2); dirty[k] = 1; }
unsigned tg_vram(void) { return (unsigned)vramSpaceFree(); }
float tg_gpu_ms(void) { return C3D_GetDrawingTime(); }
void tg_game(const void *lin) { pending = lin; }
void tg_planes(const void *lin, const Looks *k) { plPending = lin; plLooks = k; }
void tg_text(const uint16_t *px) {
    for (int i = 0; i < TG_TEXT_W * TG_TEXT_H; i++) { unsigned c = px[i]; linText[i] = c == TG_CLEAR ? 0 : (uint16_t)((c & 0xFFC0) | (c & 31) << 1 | 1); }
    textDirty = 1;
}
static void upload(void) {
    if (textDirty) { GSPGPU_FlushDataCache(linText, TG_TEXT_W * TG_TEXT_H * 2); C3D_SyncDisplayTransfer((u32 *)linText, GX_BUFFER_DIM(TG_TEXT_W, TG_TEXT_H), (u32 *)texText.data, GX_BUFFER_DIM(TG_TEXT_W, TG_TEXT_H), TEX_5551); textDirty = 0; }
    for (int i = 0; i < TG_BORDERS; i++) if (dirty[i]) { GSPGPU_FlushDataCache(linBorder[i], 512 * 256 * 2); C3D_SyncDisplayTransfer((u32 *)linBorder[i], GX_BUFFER_DIM(512, 256), (u32 *)texBorder[i].data, GX_BUFFER_DIM(512, 256), TEX_565); dirty[i] = 0; have[i] = 1; }
    if (pending) { C3D_SyncDisplayTransfer((u32 *)pending, GX_BUFFER_DIM(TG_STRIDE, 160), (u32 *)texGame.data, GX_BUFFER_DIM(512, 256), TEX_565); pending = NULL; }
    if (plPending) {
        C3D_SyncDisplayTransfer((u32 *)plPending, GX_BUFFER_DIM(WP_STRIDE, 320), (u32 *)texPl.data, GX_BUFFER_DIM(1024, 512), TEX_5551); plPending = NULL;
        if (plLooks->lit) C3D_SyncDisplayTransfer((u32 *)plLooks->light, GX_BUFFER_DIM(LK_LW, LK_LH), (u32 *)texLight.data, GX_BUFFER_DIM(LK_LW, LK_LH), TEX_8888);
    }
}
static void env(int text) {                            /* the texture as it is, or a plain colour (set with C3D_TexEnvColor) */
    C3D_TexEnv *e = C3D_GetTexEnv(0); C3D_TexEnvInit(e);
    C3D_TexEnvSrc(e, C3D_Both, text ? GPU_TEXTURE0 : GPU_CONSTANT, GPU_PRIMARY_COLOR, GPU_PRIMARY_COLOR); C3D_TexEnvFunc(e, C3D_Both, GPU_REPLACE);
    for (int i = 1; i < 6; i++) C3D_TexEnvInit(C3D_GetTexEnv(i));
}
/* u, v in the texture's pixels, from the copied picture's top left */
static void quad(float x0, float y0, float x1, float y1, float tw, float th, float u0, float v0, float u1, float v1) {
    u0 /= tw; u1 /= tw; v0 /= th; v1 /= th;
    C3D_ImmDrawBegin(GPU_TRIANGLE_STRIP);
    C3D_ImmSendAttrib(x0, y0, 0.5f, 0.0f); C3D_ImmSendAttrib(u0, v0, 0.0f, 0.0f);
    C3D_ImmSendAttrib(x0, y1, 0.5f, 0.0f); C3D_ImmSendAttrib(u0, v1, 0.0f, 0.0f);
    C3D_ImmSendAttrib(x1, y0, 0.5f, 0.0f); C3D_ImmSendAttrib(u1, v0, 0.0f, 0.0f);
    C3D_ImmSendAttrib(x1, y1, 0.5f, 0.0f); C3D_ImmSendAttrib(u1, v1, 0.0f, 0.0f);
    C3D_ImmDrawEnd();
}
/* ------------------------------------------------------------------ SCREEN LOOK: one pattern over the picture, multiplied in (twice it, so half grey leaves things as they are). LookRenderer's SCREEN
 * works in light at any size; these are its sums for this screen, its strengths apart: at 1.5 to 1 Android leaves the pattern out, and here that is the usual size. */
static float dark(float e) { float m = fabsf(e); if (m > .16667f) m = .16667f; m -= 3 * m * m; return e < 0 ? -m : m; }
static float line(float g, float h) { float f = g - floorf(g), c = (h - .2f) * 10; c = c < 0 ? 0 : c > 1 ? 1 : c; f -= h * .5f * c; if (f >= .5f) f -= 1; return (dark(f + h * .5f) - dark(f - h * .5f)) / h; }
static int pattern(const TgFrame *f) {
    int now[6] = { f->screen, f->w, f->x, f->y, f->dw, f->dh }; if (!memcmp(now, lookFor, sizeof now)) return 0;
    memcpy(lookFor, now, sizeof now); float hx = (float)f->w / f->dw, hy = 160.0f / f->dh; int one = hy > .9f;
    for (int y = 0; y < f->dh; y++) for (int x = 0; x < f->dw; x++) {
        float cx = (x + .5f) / f->dw * 2 - 1, cy = (y + .5f) / f->dh * 2 - 1, m[3], gx = (x + .5f) * hx, gy = (y + .5f) * hy;
        if (f->screen == 1) { float d = one ? (x & 1 ? .84f : 1.06f) * (y & 1 ? .84f : 1.06f) : (1 - .55f * line(gx, hx)) * (1 - .75f * line(gy, hy)) * 1.12f; m[0] = m[1] = m[2] = d; }
        else {
            float p = gy - floorf(gy) - .5f, q = p < 0 ? p + 1 : p - 1, w = 1 / .2025f, t = one ? (y & 1 ? .68f : 1.18f) : (expf(-p * p * w) + expf(-q * q * w)) * 1.24f;
            for (int c = 0; c < 3; c++) m[c] = t * (x % 3 == c ? 1.22f : .92f);
            if (f->screen == 2) { float r = cx * cx + cy * cy - .6f, bx = cx * (1 + .028f * cy * cy), by = cy * (1 + .045f * cx * cx), v = fabsf(bx) > 1 || fabsf(by) > 1 ? 0 : 1 - .24f * (r < 0 ? 0 : r > 1 ? 1 : r); for (int c = 0; c < 3; c++) m[c] *= v; }
        }
        int v[3]; for (int c = 0; c < 3; c++) { v[c] = (int)(sqrtf(m[c]) * .5f * 255 + .5f); if (v[c] > 255) v[c] = 255; }
        linLook[y * 512 + x] = (uint16_t)((v[0] + 4 > 255 ? 255 : v[0] + 4) >> 3 << 11 | (v[1] + 2 > 255 ? 255 : v[1] + 2) >> 2 << 5 | (v[2] + 4 > 255 ? 255 : v[2] + 4) >> 3);
    }
    return 1;
}
static void stage(int i, int fn, int a, int b, int c, int scale, u32 k) {
    C3D_TexEnv *e = C3D_GetTexEnv(i); C3D_TexEnvInit(e); C3D_TexEnvSrc(e, C3D_RGB, a, b, c); C3D_TexEnvFunc(e, C3D_RGB, fn); C3D_TexEnvScale(e, C3D_RGB, scale); C3D_TexEnvColor(e, k);
    C3D_TexEnvSrc(e, C3D_Alpha, GPU_TEXTURE0, 0, 0); C3D_TexEnvFunc(e, C3D_Alpha, GPU_REPLACE);
}
static u32 grey(float v) { u32 g = (u32)(v * 255 + .5f); return 0xFF000000u | g << 16 | g << 8 | g; }
/* one cut-out: which it is, where in it the picture's left and right edges lie, and what falls on it */
static void layer(const TgFrame *f, int which, float slide, float shift) {
    static const float LIGHT[3] = { .15f, .80f, .62f }; const Looks *k = f->looks; const float *a = k->amb[which < 3 ? which : 0];
    float c = WP_M + (which & 1) * (WP_STRIDE / 2) + f->w * .5f + shift, h = f->w * .5f * slide, u0 = (c - h) / 1024, u1 = (c + h) / 1024, v0 = (which >> 1) * 160 / 512.0f, v1 = v0 + 160 / 512.0f, l1 = f->w / 8.0f / LK_LW, m1 = 20.0f / LK_LH;
    float s0 = (WP_M - 1.6f) / 1024, s1 = s0 + f->w / 1024.0f, t0 = 160 / 512.0f, t1 = 317 / 512.0f;     /* what stands in front, moved a little: its shadow */
    if (which == 3) { for (int i = 1; i < 5; i++) C3D_TexEnvInit(C3D_GetTexEnv(i)); stage(0, GPU_REPLACE, GPU_TEXTURE0, 0, 0, GPU_TEVSCALE_1, 0); }
    else {
        float d = which == 1 ? 1 - k->shadow : 1; u32 dk = 0xFF000000u; for (int i = 0; i < 3; i++) { int g = (int)(a[i] * d * 127.5f + .5f); dk |= (u32)(g > 255 ? 255 : g) << (8 * i); }
        stage(0, GPU_INTERPOLATE, GPU_CONSTANT, GPU_PRIMARY_COLOR, GPU_TEXTURE2, GPU_TEVSCALE_1, dk); C3D_TexEnvOpRgb(C3D_GetTexEnv(0), GPU_TEVOP_RGB_SRC_COLOR, GPU_TEVOP_RGB_SRC_COLOR, GPU_TEVOP_RGB_SRC_ALPHA);
        stage(1, GPU_MULTIPLY_ADD, GPU_TEXTURE1, GPU_CONSTANT, GPU_PREVIOUS, GPU_TEVSCALE_1, grey(k->lit ? LIGHT[which] : 0));
        stage(2, GPU_MODULATE, GPU_PREVIOUS, GPU_TEXTURE0, 0, GPU_TEVSCALE_2, 0);
        stage(3, GPU_MULTIPLY_ADD, GPU_TEXTURE1, GPU_CONSTANT, GPU_PREVIOUS, GPU_TEVSCALE_1, grey(k->lit ? k->glow * (which ? 1 : .6f) : 0));
        C3D_TexEnvInit(C3D_GetTexEnv(4));
    }
    C3D_TexEnvInit(C3D_GetTexEnv(5));
    C3D_ImmDrawBegin(GPU_TRIANGLE_STRIP);
    for (int i = 0; i < 4; i++) {
        int r = i >> 1, b = i & 1;
        C3D_ImmSendAttrib(f->x + r * f->dw, f->y + b * f->dh, .5f, 0); C3D_ImmSendAttrib(r ? u1 : u0, b ? v1 : v0, 0, 0); C3D_ImmSendAttrib(r * l1, b * m1, 0, 0); C3D_ImmSendAttrib(r ? s1 : s0, b ? t1 : t0, 0, 0);
        C3D_ImmSendAttrib(a[0] * .5f, a[1] * .5f, a[2] * .5f, 1);
    }
    C3D_ImmDrawEnd();
}
static int nDots;
static void makeDots(const TgFrame *f) {
    static const uint8_t O[6] = { 0, 1, 2, 2, 1, 3 }; static const float P[3] = { .75f, .31f, .13f }; const Looks *k = f->looks; float sx = (float)f->dw / f->w, sy = f->dh / 160.0f; Dot *d = dots; nDots = 0;
    for (int i = 0; i < k->nq; i++) {
        const LkQuad *q = &k->q[i]; float lo = q->x[0], hi = lo, tp = q->y[0], bt = tp; for (int c = 1; c < 4; c++) { if (q->x[c] < lo) lo = q->x[c]; if (q->x[c] > hi) hi = q->x[c]; if (q->y[c] < tp) tp = q->y[c]; if (q->y[c] > bt) bt = q->y[c]; }
        if (hi <= 0 || lo >= f->w || bt <= 0 || tp >= 160) continue;
        for (int j = 0; j < 6; j++) { int c = O[j]; float p = P[q->kind]; *d++ = (Dot){ f->x + q->x[c] * sx, f->y + q->y[c] * sy, .5f, (q->kind == 1 ? .5f : 0) + (c & 1) * .5f, (float)(c >> 1), q->r * p, q->g * p, q->b * p, 1 }; }
        nDots += 6;
    }
    if (nDots) GSPGPU_FlushDataCache(dots, nDots * sizeof(Dot));
}
static void lay(const TgFrame *f, const C3D_Mtx *m, int eye) {
    static const float BACK[4] = { 3.5f, 1.5f, 0, 0 }; const Looks *k = f->looks; float e = eye * f->deep * f->w / f->dw;       /* how far behind the screen, in its pixels, for each eye */
    C3D_BindProgram(&prog2); C3D_SetAttrInfo(&attr2); C3D_FVUnifMtx4x4(GPU_VERTEX_SHADER, uProj2, m);
    C3D_AlphaBlend(GPU_BLEND_ADD, GPU_BLEND_ADD, GPU_SRC_ALPHA, GPU_ONE_MINUS_SRC_ALPHA, GPU_ONE, GPU_ZERO);
    for (int i = 0; i < 4; i++) {
        if (i == 3 && nDots) {                          /* over all but what lies flat on the picture */
            C3D_TexBind(0, &texDot); C3D_SetAttrInfo(&attr3); C3D_FixedAttribSet(3, 0, 0, 0, 0); C3D_FixedAttribSet(4, 0, 0, 0, 0); C3D_BufInfo *b = C3D_GetBufInfo(); BufInfo_Init(b); BufInfo_Add(b, dots, sizeof(Dot), 3, 0x210);         /* numbered as attr3 lists them, not by the register */
            for (int j = 1; j < 6; j++) C3D_TexEnvInit(C3D_GetTexEnv(j));
            stage(0, GPU_MODULATE, GPU_TEXTURE0, GPU_PRIMARY_COLOR, 0, GPU_TEVSCALE_2, 0); C3D_AlphaBlend(GPU_BLEND_ADD, GPU_BLEND_ADD, GPU_ONE, GPU_ONE, GPU_ONE, GPU_ZERO);
            C3D_SetScissor(GPU_SCISSOR_DISABLE, 0, 0, 0, 0); C3D_DrawArrays(GPU_TRIANGLES, 0, nDots);
            C3D_SetAttrInfo(&attr2); C3D_AlphaBlend(GPU_BLEND_ADD, GPU_BLEND_ADD, GPU_SRC_ALPHA, GPU_ONE_MINUS_SRC_ALPHA, GPU_ONE, GPU_ZERO);
        }
        C3D_TexBind(0, &texPl); C3D_TexBind(1, &texLight); C3D_TexBind(2, &texPlSoft); layer(f, i, i == 1 ? k->slide : 1, -e * BACK[i]);
    }
}
static void one_eye(const TgFrame *f, C3D_RenderTarget *t, int eye);
static const TgFrame *aside;                            /* this frame's picture as it is drawn in big, or NULL: straight to the screen */
int tg_present(const TgFrame *f) {
    if (!C3D_FrameBegin(C3D_FRAME_NONBLOCK)) return 0;
    upload(); nDots = 0;
    /* A GBA pixel is 1.4 or 1.5 of this screen's: taken one for one, every other one came out twice as wide as the next, and letters with them. So the picture is drawn at twice its size,
     * where each is two whole ones, and brought down between its neighbours: at 1.5 that is each one's exact share. (There's no pixel shader to work that out in.) */
    int soft = f->soft && f->game && (f->dw != f->w || f->dh != 160), bend = f->game && f->screen == 2; TgFrame b = *f; aside = soft || bend ? &b : NULL;
    if (aside) { b.x = b.y = 0; if (soft) { b.dw = f->w * 2; b.dh = 320; } b.deep = f->deep * b.dw / f->dw; }
    if (f->game && f->looks) makeDots(aside ? aside : f);
    if (f->game && f->screen && pattern(f)) { GSPGPU_FlushDataCache(linLook, 512 * 256 * 2); C3D_SyncDisplayTransfer((u32 *)linLook, GX_BUFFER_DIM(512, 256), (u32 *)texLook.data, GX_BUFFER_DIM(512, 256), TEX_565); }
    int deep = f->deep > 0; if (deep != is3d) { is3d = deep; gfxSet3D(deep); }
    one_eye(f, target, deep ? -1 : 0); if (deep) one_eye(f, right, 1);
    C3D_FrameEnd(GX_CMDLIST_FLUSH);
    return 1;
}
static void flat(const C3D_Mtx *m, int text) {
    C3D_BindProgram(&prog); C3D_SetAttrInfo(&attr); C3D_FVUnifMtx4x4(GPU_VERTEX_SHADER, uProj, m); env(text); C3D_AlphaBlend(GPU_BLEND_ADD, GPU_BLEND_ADD, GPU_ONE, GPU_ZERO, GPU_ONE, GPU_ZERO);
}
static void game(const TgFrame *f, const C3D_Mtx *m, int eye) {
    if (f->looks) { lay(f, m, eye); flat(m, 1); return; }
    C3D_TexBind(0, &texGame); quad(f->x, f->y, f->x + f->dw, f->y + f->dh, 512, 256, 0, 0, f->w, 160);
}
/* the picture drawn beside, brought to its place */
static void settle(const TgFrame *f, const TgFrame *b) { C3D_TexBind(0, &texBig); quad(f->x, f->y, f->x + f->dw, f->y + f->dh, BIG_W, BIG_H, 0, BIG_H, b->dw, BIG_H - b->dh); }
/* a CRT's glass: the picture, drawn beside, on a grid that bends it (LookRenderer's c and b) */
static void bent(const TgFrame *f, const TgFrame *b) {
    enum { NX = 20, NY = 12 }; C3D_TexBind(0, &texBig);
    for (int j = 0; j < NY; j++) {
        C3D_ImmDrawBegin(GPU_TRIANGLE_STRIP);
        for (int i = 0; i <= NX; i++) for (int k = 0; k < 2; k++) {
            float x = (float)i / NX, y = (float)(j + k) / NY, cx = x * 2 - 1, cy = y * 2 - 1, u = (cx * (1 + .028f * cy * cy) * .5f + .5f) * b->dw, v = (cy * (1 + .045f * cx * cx) * .5f + .5f) * b->dh;
            C3D_ImmSendAttrib(f->x + x * f->dw, f->y + y * f->dh, .5f, 0); C3D_ImmSendAttrib(u / BIG_W, 1 - v / BIG_H, 0, 0);
        }
        C3D_ImmDrawEnd();
    }
}
static void one_eye(const TgFrame *f, C3D_RenderTarget *t, int eye) {
    C3D_DepthTest(false, GPU_ALWAYS, GPU_WRITE_COLOR); C3D_DepthMap(true, -1.0f, 0.0f); C3D_CullFace(GPU_CULL_NONE); C3D_AlphaTest(false, GPU_ALWAYS, 0);
    if (aside) { if (f->looks || f->screen == 2) C3D_RenderTargetClear(big, C3D_CLEAR_COLOR, 0, 0); C3D_FrameDrawOn(big); flat(&projBig, 1); game(aside, &projBig, eye); }
    C3D_RenderTargetClear(t, C3D_CLEAR_ALL, 0, 0);
    C3D_FrameDrawOn(t);
    flat(&proj, 1);
    if (f->border >= 0 && have[f->border]) { C3D_TexBind(0, &texBorder[f->border]); quad(0, 0, 400, 240, 512, 256, 0, 0, 400, 240); }
    if (f->game) { if (!aside) game(f, &proj, eye); else if (f->screen == 2) bent(f, aside); else settle(f, aside); }
    if (f->game && f->screen) { C3D_AlphaBlend(GPU_BLEND_ADD, GPU_BLEND_ADD, GPU_DST_COLOR, GPU_SRC_COLOR, GPU_ONE, GPU_ZERO); C3D_TexBind(0, &texLook); quad(f->x, f->y, f->x + f->dw, f->y + f->dh, 512, 256, 0, 0, f->dw, f->dh); }
    if (f->n) {
        C3D_AlphaBlend(GPU_BLEND_ADD, GPU_BLEND_ADD, GPU_SRC_ALPHA, GPU_ONE_MINUS_SRC_ALPHA, GPU_ONE, GPU_ZERO);
        for (int i = 0; i < f->n; i++) { const TgPiece *p = &f->p[i]; env(0); C3D_TexEnvColor(C3D_GetTexEnv(0), (u32)p->dark << 24); quad(p->x, p->y, p->x + p->w, p->y + p->h, 1, 1, 0, 0, 1, 1); }
        env(1); C3D_TexBind(0, &texText);
        for (int i = 0; i < f->n; i++) { const TgPiece *p = &f->p[i]; quad(p->x, p->y, p->x + p->w, p->y + p->h, TG_TEXT_W, TG_TEXT_H, 0, p->v, p->w, p->v + p->h); }
    }
}
