"""looks.py - the mock-ups: one moment of the game drawn once for each idea. Pictures hold game art: they stay on this computer."""
import sys, numpy as np
from concurrent.futures import ProcessPoolExecutor
from PIL import Image
from scipy.ndimage import gaussian_filter, map_coordinates, distance_transform_edt, zoom
import scene as SC
K = 7; GW, GH = 284, 160; OW, OH = GW * K, GH * K; OUT = SC.P + 'looks/'
o = SC.parts(0); X0, Y0 = o['X0'], o['Y0']
yy, xx = np.mgrid[0:OH, 0:OW].astype(np.float32); gx, gy = (xx + .5) / K, (yy + .5) / K          # where each picture pixel is, in game pixels
C = lambda *c: np.array(c, np.float32)
def up(a): return np.repeat(np.repeat(a, K, 0), K, 1)
def F(a): return a[..., :3].astype(np.float32) / 255
def A(a): return (a[..., 3] > 0).astype(np.float32)
def blur(a, s):                                     # s in game pixels; worked out small, then smoothly enlarged
    f = 1 if s < 1.2 else 2 if s < 4 else 4; b = a.reshape(OH // f, f, OW // f, f, -1).mean((1, 3)); b = np.stack([gaussian_filter(b[..., i], s * K / f, mode='nearest') for i in range(b.shape[2])], 2)
    if f > 1: b = np.stack([map_coordinates(b[..., i], [(yy + .5) / f - .5, (xx + .5) / f - .5], order=1, mode='nearest') for i in range(b.shape[2])], 2)
    return b if a.ndim == 3 else b[..., 0]
def noise(x, y, seed=0, oct=4):
    r = np.random.RandomState(seed); v = np.zeros_like(x); amp = .5
    for k in range(oct): g = r.rand(64, 64).astype(np.float32); v += amp * map_coordinates(g, [(y * 2 ** k) % 64, (x * 2 ** k) % 64], order=1, mode='grid-wrap'); amp /= 2
    return v
def sky_img(water=False, px=0.):
    """the sky, its birds and clouds, at the picture's own fineness; px: how far it has slid"""
    gx, gy = globals()['gx'], globals()['gy']
    if water: gx, gy = np.where(gy > 121, np.floor(gx) + .5, gx), np.where(gy > 121, np.floor(gy) + .5, gy)
    s = np.zeros((GH, GW, 3)) + o['pal0']; s = SC.over(s, o['sky']); s = SC.over(s, o['far']); c = o['clouds']; a = c[..., 3:] > 0; s = np.where(a, np.minimum(255, c[..., :3].astype(float) * 10 / 16. + s * 11 / 16.), s).astype(np.float32) / 255
    ix = np.clip(np.floor(gx + px), 0, GW - 1).astype(int); iy = np.floor(gy).astype(int); out = s[iy, ix]
    if water:
        hz = 121.; t = np.clip((gy - hz) / 39, 0, 1); w = gy > hz; rip = np.sin(gx * .13 + gy * 2.1 + 5 * noise(gx / 16, gy / 4, 5)) * (0.8 + 4.5 * t) + np.sin(gx * .07 - gy * 1.3) * 2.6 * t
        ry = np.clip(hz - (gy - hz) * 1.7 - 9 + rip * .5, 0, GH - 1); refl = np.stack([map_coordinates(s[..., i], [ry, np.clip(gx + px + rip, 0, GW - 1)], order=0) for i in range(3)], 2)
        deep = C(.10, .16, .42) * (1 - t[..., None]) + C(.05, .40, .55) * t[..., None]; wave = (noise(gx / 11, gy / 2.2, 9) > .56)[..., None] * .5 - (noise(gx / 12, gy / 2.4, 12) < .38)[..., None] * .28
        m = deep * .62 + refl * (.66 - .12 * t[..., None]) + wave * C(.30, .5, .6) * (.4 + .6 * t[..., None])
        gl = (noise(gx / 5, gy / 1.1, 21, 3) > .60 - .05 * t) * np.exp(-((gx + px - 142) / (22 + 34 * t)) ** 2); m = m + gl[..., None] * C(1, .86, .78) * .55
        line = (gy < hz + 1)[..., None] * C(.9, .7, .7) * .35; out = np.where(w[..., None], np.clip(m + line, 0, 1), out)
    return out
solid = np.repeat(np.repeat(o['solidroom'], 8, 0), 8, 1); SOL = solid == 3; ART = o['wallroom']
def view(px=0.):
    """layers of the picture: sky, inner wall (drawn on behind the solid parts), solid parts. px: the camera a little to one side"""
    a = ART.copy(); idx = distance_transform_edt(SOL, return_distances=False, return_indices=True, sampling=(4, 1)); inner = a[idx[0], idx[1]]
    ry = np.floor(gy).astype(int) + Y0; wx = np.clip(np.floor(gx + px * .30).astype(int) + X0, 0, 511); sx = np.floor(gx).astype(int) + X0
    return inner[ry, wx], ART[ry, sx] * SOL[ry, sx][..., None].astype(np.uint8)
def normals(rgb, k=2.2):
    l = gaussian_filter(rgb.mean(2), .55); dy, dx = np.gradient(l); return up(np.stack([-dx * k, -dy * k, np.ones_like(l)], 2) / np.sqrt((dx * k) ** 2 + (dy * k) ** 2 + 1)[..., None]).astype(np.float32)
def lamp(n, x, y, z, R, wrap=.25):
    dx, dy = x - gx, y - gy; d2 = dx * dx + dy * dy + z * z; d = np.sqrt(d2); nl = np.clip((n[..., 0] * dx + n[..., 1] * dy + n[..., 2] * z) / d, -wrap, 1); return ((nl + wrap) / (1 + wrap)) / (1 + d2 / (R * R)) ** 2
def halo(x, y, R, p=2.): return 1 / (1 + ((gx - x) ** 2 + (gy - y) ** 2) / (R * R)) ** p
DM = up(o['dmg']); near = up(o['near']); NA, NC = A(near), F(near); r, g, b = (o['near'][..., i].astype(int) for i in range(3)); hot = up(((r > 190) & (g > 60) & (b < 120) & (r - b > 110) & (o['near'][..., 3] > 0)).astype(np.float32))
hudA = np.maximum(A(up(o['hud'])), A(up(o['num']))); hudC = np.where(A(up(o['num']))[..., None] > 0, F(up(o['num'])), F(up(o['hud'])))
SOUL, FIRE = (242., 90.), (171., 92.); GOLD, RED, MOON = C(1, .62, .20), C(1, .34, .10), C(1, .80, .76)
def fin(d, name, bloom=.0, hud=True):
    assert np.isfinite(d).all(), name + ': not a number'
    if bloom: h = np.clip(d - .72, 0, 1.5); d = d + bloom * (blur(h, 1.5) * .6 + blur(h, 5) * .9)
    if bloom >= .5: m = d.max(2, keepdims=True); f = np.where(m > .80, (.80 + .20 * np.tanh((m - .80) / .45)) / np.maximum(m, 1e-4), 1); d = d * f; d = d + (1 - d) * np.clip((m - 1.7) / 3.0, 0, .55)      # the bright parts roll off in their own colour
    if hud: d = put(d, F(DM), A(DM))
    if hud: d = d * (1 - hudA[..., None]) + hudC * hudA[..., None]
    im = Image.fromarray((np.clip(d, 0, 1) * 255 + .5).astype(np.uint8)); im.save(OUT + name + '.png'); return name
def put(d, c, a): return d * (1 - a[..., None]) + c * a[..., None]
def base(water=False, px=0.):
    inn, sol = view(px); s = sky_img(water, px * .75); return s, F(inn), A(inn) * 1., F(sol), A(sol)
def edges(sa, off=(1.6, 2.6), s=2.2): m = blur(sa, s); sh = map_coordinates(m, [np.clip(yy - off[1] * K, 0, OH - 1), np.clip(xx - off[0] * K, 0, OW - 1)], order=1); return sh * (1 - sa)
def compose(light=False, depth=False, soul=False, water=False, px=0., name='', wet=False):
    s, ic, ia, sc, sa = base(water, px); cover = np.maximum(ia, sa); sky = 1 - cover
    if depth:                                       # the far sky a little soft and hazy, a shadow from what stands in front
        soft = blur(s, .55); hz = np.clip(1 - np.abs(gy - 118) / 60, 0, 1)[..., None]; s = soft * (1 - .20 * hz) + C(.62, .50, .62) * .20 * hz
        sh = edges(sa); ic = ic * (1 - .62 * sh[..., None]) * .84 + C(.10, .10, .20) * .10; rim = np.clip(sa - blur(sa, .7), 0, 1)[..., None]; sc = np.clip(sc * 1.05 + rim * .20 * sc, 0, 1)
    d = put(put(s, ic, ia), sc, sa); al = d.copy(); em = hot * NA; litbits = None
    small = d[K // 2::K, K // 2::K]; n = normals(small); nn = normals(np.where(o['near'][..., 3:] > 0, F(o['near']), .3), 1.2)
    if light:
        amb = put(np.ones((OH, OW, 3), np.float32) * C(1.0, .98, 1.02), np.zeros((OH, OW, 3), np.float32) + C(.25, .27, .46), ia * (1 - sa)); amb = put(amb, np.zeros((OH, OW, 3), np.float32) + C(.31, .33, .53), sa)
        s = s * (C(.80, .80, .90) - .22 * (s.max(2, keepdims=True) < .45)); d = put(put(s, ic, ia), sc, sa); ms = (s.mean(2) * sky); glow = blur(ms, 9) * 1.15 + blur(ms, 24) * .9; L = amb + cover[..., None] * glow[..., None] * MOON * .78
        L += cover[..., None] * (lamp(n, SOUL[0], SOUL[1], 13, 40)[..., None] * GOLD * 2.3 + lamp(n, FIRE[0], FIRE[1], 16, 40)[..., None] * RED * 1.7 + halo(18, 152, 11)[..., None] * C(.3, .9, 1.) * .9)
        d = al * L; sp = NC * (C(.50, .52, .74) + (lamp(nn, SOUL[0], SOUL[1], 14, 46)[..., None] * GOLD * 1.6 + lamp(nn, FIRE[0], FIRE[1], 12, 34)[..., None] * C(1, .55, .22) * .9) + .22 * MOON)
        rim = np.clip(NA - blur(NA, .5), 0, 1) * 1.1; sp = sp + rim[..., None] * MOON * .42 * (1 - em[..., None])
    else:
        sp = NC
        if soul:
            d = al * put(np.ones((OH, OW, 3), np.float32), np.zeros((OH, OW, 3), np.float32) + .74, cover); d += al * cover[..., None] * (lamp(n, SOUL[0], SOUL[1], 13, 44)[..., None] * GOLD * 2.0 + lamp(n, FIRE[0], FIRE[1], 14, 34)[..., None] * C(1, .7, .5) * 1.5)
            sp = NC * (.86 + lamp(nn, SOUL[0], SOUL[1], 14, 46)[..., None] * GOLD * 1.3 + lamp(nn, FIRE[0], FIRE[1], 12, 30)[..., None] * C(1, .7, .5) * 1.0)
    if depth: d = d * (1 - .45 * (edges(NA, (1.5, 2.), 1.4) * cover)[..., None])
    if water:                                       # light off the water on the stone beside and above it
        fx, fy = np.floor(gx), np.floor(gy); ca = np.abs(np.sin(3.2 * noise(fx / 22, fy / 9, 3, 2) * np.pi)); ca = gaussian_filter(np.clip(1 - ca * 1.7, 0, 1), 3); below = sa * np.clip((gy - 122) / 6, 0, 1) * np.clip(1 - np.maximum(np.abs(gx - 162) - 64, 0) / 30, 0, 1)
        d = d + (below * (ca * .24 + .05))[..., None] * C(.30, .85, 1.) * (.10 + al)
    if wet:                                         # the walk's stone, wet: what stands on it shows in it
        top = 112.; ry = np.floor(gy); my = np.clip((2 * top - 1 - ry + .5) * K, 0, OH - 1); wob = np.round(np.sin(ry * 1.9) * (.3 + (ry - top) * .09))
        sky_near = blur((cover[np.minimum(yy.astype(int) * 0 + int(100 * K), OH - 1), xx.astype(int)] < .5).astype(np.float32), 5); full = put(d, sp, NA); full = full + (em[..., None] * NC * .8); q = lambda a: map_coordinates(a, [my, np.clip(xx + wob * K, 0, OW - 1)], order=1)
        rf = np.stack([q(full[..., i]) for i in range(3)], 2); on = ((gy >= top) & (gy < 128)).astype(np.float32) * np.clip(1 - (ry - top) / 14, 0, 1) * (.20 + .42 * np.maximum(sky_near, 0)); d = put(d, rf * C(.86, .95, 1.05), on)
    d = put(d, sp, NA)
    if light or soul: d = d + em[..., None] * NC * .28
    if soul:                                        # a trail behind the soul, and a brighter blow
        t = np.linspace(0, 1, 60); bx = (1 - t) ** 2 * 176 + 2 * t * (1 - t) * 206 + t * t * SOUL[0]; by = (1 - t) ** 2 * 84 + 2 * t * (1 - t) * 116 + t * t * SOUL[1]; tr = np.zeros((OH, OW), np.float32); rs = np.random.RandomState(4)
        for k in range(60): tr = np.maximum(tr, np.exp(-((gx - bx[k]) ** 2 + (gy - by[k]) ** 2) / (2 * (.5 + 1.9 * t[k]) ** 2)) * t[k] ** 1.5)
        d = d + tr[..., None] * GOLD * 1.15 + (tr[..., None] ** 3) * .7
        for k in range(46):
            i = rs.randint(14, 60); px_, py_ = bx[i] + rs.normal(0, 3.4), by[i] + rs.normal(0, 3.4); d += (np.exp(-((gx - px_) ** 2 + (gy - py_) ** 2) / (2 * rs.uniform(.25, .55) ** 2)) * rs.uniform(.5, 1.2) * t[i])[..., None] * C(1, .8, .4)
        cx, cy = 158., 88.; ang = np.arctan2(gy - cy, gx - cx); rad = np.hypot(gx - cx, (gy - cy) * 1.25); sweep = np.clip((ang + 1.75) / 2.6, 0, 1); inside = ((ang > -1.75) & (ang < .85)); arc = np.exp(-((rad - 21) / (.3 + 2.2 * np.clip(np.sin(sweep * np.pi), 0, 1) ** .8)) ** 2) * inside * np.clip(np.sin(sweep * np.pi), 0, 1) ** 1.2
        d = d + arc[..., None] * C(.70, .85, 1.) * .95
        for k in range(26):
            a = rs.uniform(-2.2, 1.1); r0, r1 = rs.uniform(5, 10), rs.uniform(13, 30); dx, dy = np.cos(a), np.sin(a); u = (gx - 172) * dx + (gy - 86) * dy; v = -(gx - 172) * dy + (gy - 86) * dx; d += (np.exp(-(v / .32) ** 2) * ((u > r0) & (u < r1)) * np.clip((u - r0) / (r1 - r0), 0, 1))[..., None] * C(1, .75, .35) * .9
        d = d + halo(171, 87, 7)[..., None] * C(1, .8, .6) * .35
    if light or soul:
        d = d + ((halo(*SOUL, 9) * .55 * (1 - NA) + halo(*SOUL, 26) * .20))[..., None] * GOLD + (halo(*FIRE, 14) * .20)[..., None] * RED
    if light:
        v = np.zeros((OH // 4, OW // 4), np.float32); sm = (s.mean(2) * sky * (1 - NA) * (gy < 118))[2::4, 2::4]; hy, hx = np.mgrid[0:OH // 4, 0:OW // 4].astype(np.float32); mx, my = 142 * K / 4, 40 * K / 4
        for k in range(40): f = 1 - .72 * k / 40; v += map_coordinates(sm, [my + (hy - my) * f, mx + (hx - mx) * f], order=1) * (1 - k / 52)
        v = map_coordinates(gaussian_filter(v / 26, 3), [yy / 4, xx / 4], order=1, mode='nearest'); d = d + (v * (.05 + .26 * cover))[..., None] * MOON
        fg = np.clip(noise(gx / 26, gy / 11, 2) * 1.5 - .45, 0, 1) * np.exp(-np.clip(112 - gy, 0, 99) / 11) * (gy < 113) * .42; d = put(d, d * .4 + C(.34, .36, .54) + GOLD * (halo(*SOUL, 34) * .55)[..., None] + RED * (halo(*FIRE, 26) * .40)[..., None], fg)
        vg = 1 - .34 * np.clip(((gx - 142) / 150) ** 2 + ((gy - 80) / 92) ** 2 - .35, 0, 1); d = d * vg[..., None]
    return fin(d, name, .55 if light or soul else .25 if water else 0)
def screens(which):
    d = F(up(np.dstack([SC.flat(o), np.full((GH, GW), 255)]).clip(0, 255).astype(np.uint8)))
    if which == 'gba':                              # how the GBA's own screen mixed its colours (the usual correction matrix)
        l = d ** 3.2 * .94; m = np.array([[.82, .24, -.06], [.125, .665, .21], [.195, .075, .73]], np.float32); d = np.clip(l @ m.T, 0, 1) ** (1 / 2.2)
    if which == 'lcd':
        fx, fy = (xx % K) / K, (yy % K) / K; sub = np.stack([np.exp(-((fx - c) / .24) ** 2) for c in (.20, .50, .80)], 2); grid = (np.clip(np.minimum(fx, 1 - fx) * 9, 0, 1) * .3 + .7) * (np.clip(np.minimum(fy, 1 - fy + .02) * 7, 0, 1) * .42 + .58)
        d = np.clip(d ** 1.15 * (.60 + .62 * sub) * grid[..., None] * 1.12, 0, 1)
    if which == 'crt':
        u, v = (gx / GW - .5) * 2, (gy / GH - .5) * 2; r2 = u * u + v * v; u2, v2 = u * (1 + .028 * v * v), v * (1 + .045 * u * u); sx, sy = (u2 / 2 + .5) * OW - .5, (v2 / 2 + .5) * OH - .5; ins = (np.abs(u2) < 1) & (np.abs(v2) < 1); e = np.stack([gaussian_filter(d[..., i], (0, 2.3)) for i in range(3)], 2) ** 1.25
        d = np.stack([map_coordinates(e[..., i], [np.clip(np.floor(sy / K) * K + K / 2, 0, OH - 1), sx], order=1, cval=0) for i in range(3)], 2); ph = (sy / K) % 1 - .5; lum = d.mean(2); d = d * np.exp(-(ph / (.27 + .20 * lum)) ** 2)[..., None]
        mk = np.stack([.80 + .32 * ((xx.astype(int) // 2) % 3 == c) for c in range(3)], 2); d = d * mk * 1.45; d = d + .55 * blur(np.clip(d - .45, 0, 1), 1.6); d = d * (1 - .22 * np.clip(r2 - .5, 0, 1.5))[..., None] * ins[..., None]
    return fin(d, dict(gba='6a Screen look - GBA colours', lcd='6b Screen look - LCD grid', crt='6c Screen look - CRT')[which], hud=False)
def now(): Image.fromarray(up(np.array(Image.open(SC.S + '/f0.ppm').convert('RGB')))).save(OUT + '0 As it is now.png'); return '0 As it is now'      # the app's own picture
JOBS = {'now': now, 'light': lambda: compose(light=True, name='1 Light and mood'),
        'depth': lambda: compose(depth=True, name='2a Layered depth'), 'depth2': lambda: compose(depth=True, px=26, name='2b Layered depth - a few steps on'), 'souls': lambda: compose(soul=True, name='4 Souls and spells'),
        'water': lambda: compose(water=True, wet=True, name='5 Water and reflections'), 'all': lambda: compose(light=True, depth=True, soul=True, water=True, wet=True, name='7 Light, depth, souls and water together'),
        'gba': lambda: screens('gba'), 'lcd': lambda: screens('lcd'), 'crt': lambda: screens('crt')}
def job(k): return JOBS[k]()
if __name__ == '__main__':
    import os; os.makedirs(OUT, exist_ok=True)
    with ProcessPoolExecutor(5) as ex:
        for n in ex.map(job, sys.argv[1:] or list(JOBS)): print(n)
