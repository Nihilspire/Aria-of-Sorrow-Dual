"""scene.py - the chosen moment as separate layers (numpy), checked against the app's own wide picture"""
import sys, os, struct; sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', 'tests'))
import am, rooms as R, numpy as np
from PIL import Image
W = am.W; S = W + '/art'; ST = S + '/k40_24_02.st'; P = S + '/'
def grab():
    L = ['wide 284', 'load ' + ST]
    for k in range(4): L += ['run 1', 'shot %s/f%d.ppm' % (S, k), 'dump %s/f%d.bin' % (S, k)]
    am.run(L)
def lz(a):
    n = R.H(a + 1) | R.B(a + 3) << 16; o = bytearray(); a += 4
    while len(o) < n:
        f = R.B(a); a += 1
        for k in range(8):
            if len(o) >= n: break
            if f & 0x80 >> k:
                v = R.B(a) << 8 | R.B(a + 1); a += 2; d = (v & 0xFFF) + 1
                for _ in range((v >> 12) + 3): o.append(o[-d])
            else: o.append(R.B(a)); a += 1
    return bytes(o[:n])
class Scene:
    def __init__(s, k):
        D = s.D = am.Dump('%s/f%d.bin' % (S, k)); s.vr = np.frombuffer(D.mem(0x6000000, 0x18000), np.uint8)
        p = np.frombuffer(D.mem(0x5000000, 0x400), '<u2').astype(int); s.pal = np.stack([(p & 31) * 255 // 31, (p >> 5 & 31) * 255 // 31, (p >> 10 & 31) * 255 // 31], 1).astype(np.uint8)
        io = lambda a: D.u16(0x4000000 + a); s.dc = io(0); s.cnt = [io(8 + 2 * n) for n in range(4)]; s.ofs = [(io(0x10 + 4 * n) & 511, io(0x12 + 4 * n) & 511) for n in range(4)]; s.bld = (io(0x50), io(0x52), io(0x54))
        s.a, s.q = D.u8(0x200009E), D.u8(0x200009F); s.lay = R.layers(R.RS[s.a][s.q]); s.tab = 0x0200A108
        s.cam = [(D.s16(0x0200A094 + (n - 1) * 0x1C + 6), D.s16(0x0200A094 + (n - 1) * 0x1C + 10)) if n else (0, 0) for n in range(4)]
    def tile(s, cb, en, c8=False):
        t = en & 1023; o = cb * 0x4000 + t * 32; b = s.vr[o:o + 32]; px = np.stack([b & 15, b >> 4], 1).reshape(8, 8).astype(int)
        if en & 0x400: px = px[:, ::-1]
        if en & 0x800: px = px[::-1]
        im = np.zeros((8, 8, 4), np.uint8); im[..., :3] = s.pal[(en >> 12) * 16 + px]; im[..., 3] = (px > 0) * 255; return im
    def room(s, n):
        """the whole room's layer n (1-3) from its block map"""
        l = s.lay[n - 1]; bw, bh = l['w'] * 8, l['h'] * 8; im = np.zeros((bh * 32, bw * 32, 4), np.uint8); cb = s.cnt[n] >> 2 & 3; cache = {}
        for by in range(bh):
            for bx in range(bw):
                b = R.H(l['data'] + (by * bw + bx) * 2); k = b & 0x3FFF
                if not k or k > 510: continue
                for iy in range(4):
                    for ix in range(4):
                        jx, jy = (3 - ix if b & 0x4000 else ix), (3 - iy if b & 0x8000 else iy)
                        en = s.D.u16(s.tab + (k - 1) * 32 + (jy * 4 + jx) * 2) ^ (b >> 14 & 1) << 10 ^ (b >> 15) << 11
                        if en not in cache: cache[en] = s.tile(cb, en)
                        y, x = by * 32 + iy * 8, bx * 32 + ix * 8; im[y:y + 8, x:x + 8] = cache[en]
        return im
    def solid(s, n=1):
        l = s.lay[n - 1]; bw, bh = l['w'] * 8, l['h'] * 8; m = np.zeros((bh * 4, bw * 4), np.uint8); sol = lz(l['coll'])[4:] + bytes(9999)
        for by in range(bh):
            for bx in range(bw):
                b = R.H(l['data'] + (by * bw + bx) * 2); k = b & 0x3FFF
                if not k or k > 510: continue
                for iy in range(4):
                    for ix in range(4):
                        jx, jy = (3 - ix if b & 0x4000 else ix), (3 - iy if b & 0x8000 else iy); m[by * 4 + iy, bx * 4 + ix] = sol[(k - 1) * 16 + jy * 4 + jx]
        return m
    def sprites(s):
        D = s.D; SZ = {(0, 0): (8, 8), (0, 1): (16, 16), (0, 2): (32, 32), (0, 3): (64, 64), (1, 0): (16, 8), (1, 1): (32, 8), (1, 2): (32, 16), (1, 3): (64, 32), (2, 0): (8, 16), (2, 1): (8, 32), (2, 2): (16, 32), (2, 3): (32, 64)}; out = []
        for i in range(128):
            a0, a1, a2 = (D.u16(0x7000000 + i * 8 + j) for j in (0, 2, 4)); aff = a0 & 0x100
            if (not aff and a0 & 0x200) or a0 >> 14 == 3 or (not a0 and a1 == 0x1E0 and not a2): continue
            w, h = SZ[(a0 >> 14, a1 >> 14)]; bw, bh = (w * 2, h * 2) if aff and a0 & 0x200 else (w, h); y = a0 & 255; x = a1 & 511
            if y + bh > 256: y -= 256
            if x >= 340: x -= 512
            src = np.zeros((h, w, 4), np.uint8)
            for ty in range(h // 8):
                for tx in range(w // 8):
                    if a0 & 0x2000:                    # 256 colours, two tile numbers to a tile
                        t = (a2 & 1023) + (ty * (w // 8) * 2 if s.dc & 0x40 else ty * 32) + tx * 2; o = 0x10000 + t * 32 % 0x8000; px = s.vr[o:o + 64].reshape(8, 8).astype(int); c = np.zeros((8, 8, 4), np.uint8); c[..., :3] = s.pal[256 + px]; c[..., 3] = (px > 0) * 255; src[ty * 8:ty * 8 + 8, tx * 8:tx * 8 + 8] = c; continue
                    t = (a2 & 1023) + (ty * (w // 8) if s.dc & 0x40 else ty * 32) + tx; o = 0x10000 + t * 32 % 0x8000; b = s.vr[o:o + 32]; px = np.stack([b & 15, b >> 4], 1).reshape(8, 8).astype(int)
                    c = np.zeros((8, 8, 4), np.uint8); c[..., :3] = s.pal[256 + (a2 >> 12) * 16 + px]; c[..., 3] = (px > 0) * 255; src[ty * 8:ty * 8 + 8, tx * 8:tx * 8 + 8] = c
            if aff:
                m = 0x7000000 + (a1 >> 9 & 31) * 32; pa, pb, pc, pd = (D.s16(m + k) for k in (6, 14, 22, 30)); yy, xx = np.mgrid[0:bh, 0:bw]; dx, dy = xx - bw // 2, yy - bh // 2
                sx, sy = ((pa * dx + pb * dy) >> 8) + w // 2, ((pc * dx + pd * dy) >> 8) + h // 2; ok = (sx >= 0) & (sy >= 0) & (sx < w) & (sy < h); im = np.zeros((bh, bw, 4), np.uint8); im[ok] = src[sy[ok], sx[ok]]
            else: im = src[::-1] if a1 & 0x2000 else src; im = im[:, ::-1] if a1 & 0x1000 else im
            if im[..., 3].any(): out.append(dict(i=i, x=x, y=y, im=im, pr=a2 >> 10 & 3, semi=(a0 >> 10 & 3) == 1, mode=a0 >> 10 & 3, pal=a2 >> 12, tile=a2 & 1023))
        return out
    pass
def over(d, s, a=None):
    """s (RGBA) over d (float RGB)"""
    m = (s[..., 3:] / 255.) * (1 if a is None else a); return d * (1 - m) + s[..., :3] * m
def parts(k=0):
    """the 284 x 160 view as its parts: sky, back (BG2), wall (BG1), sprites far / near / hud, hud (BG0)"""
    s = Scene(k); X0, Y0 = s.cam[1][0] - 22, s.cam[1][1]; o = dict(s=s, X0=X0, Y0=Y0); b3 = s.room(3)
    xs = np.arange(284) - 14; xs = np.where(xs < 0, -1 - xs, np.where(xs > 255, 511 - xs, xs)); ys = (np.arange(160) + s.cam[3][1]) & 255
    o['sky'] = b3[ys][:, xs]; o['skyfull'] = b3
    o['wallroom'], o['backroom'] = s.room(1), s.room(2); o['solidroom'] = s.solid()
    o['back'] = o['backroom'][Y0:Y0 + 160, X0:X0 + 284]; o['wall'] = o['wallroom'][Y0:Y0 + 160, X0:X0 + 284]
    def lay(f, dx=22):
        im = np.zeros((160, 284, 4), np.uint8)
        for q in sorted((q for q in s.sprites() if f(q)), key=lambda q: -q['i']):
            for y in range(q['im'].shape[0]):
                yy = q['y'] + y
                if 0 <= yy < 160:
                    for x in range(q['im'].shape[1]):
                        xx = q['x'] + x + (0 if q['pr'] == 0 else dx)
                        if 0 <= xx < 284 and q['im'][y, x, 3]: im[yy, xx] = q['im'][y, x]
        return im
    o['lay'] = lay; o['far'] = lay(lambda q: q['pr'] == 3 and not q['semi']); o['clouds'] = lay(lambda q: q['pr'] == 3 and q['semi']); dmg = lambda q: q['pr'] == 1 and q['pal'] == 6 and q['im'].shape[:2] == (8, 8); o['near'] = lay(lambda q: q['pr'] in (1, 2) and not dmg(q)); o['dmg'] = lay(dmg); o['num'] = lay(lambda q: q['pr'] == 0)
    m = np.zeros((160, 284, 4), np.uint8)
    for ty in range(21):
        for tx in range(30):
            en = s.D.u16(0x600E000 + (ty * 32 + tx) * 2)
            if en:
                t = s.tile(s.cnt[0] >> 2 & 3, en); y = ty * 8 - 6; x = tx * 8 + (44 if ty >= 18 else 0)
                for j in range(8):
                    if 0 <= y + j < 160: m[y + j, x:x + 8] = t[j]
    o['hud'] = m; o['pal0'] = s.pal[0]; return o
def flat(o, hud=True):
    d = np.zeros((160, 284, 3)) + o['pal0']; d = over(d, o['sky']); d = over(d, o['far'])
    c = o['clouds']; a = (c[..., 3:] > 0); d = np.where(a, np.minimum(255, c[..., :3].astype(float) * 10 / 16. + d * 11 / 16.), d)
    for k in ('back', 'wall', 'near', 'dmg') + (('hud', 'num') if hud else ()): d = over(d, o[k])
    return d
if __name__ == '__main__':
    grab()
    for k in range(3):
        o = parts(k); f = flat(o)
        for j in range(k, 4):
            pic = np.array(Image.open('%s/f%d.ppm' % (S, j)).convert('RGB')).astype(float); e = np.abs(f - pic).max(2) > 14; print('dump', k, 'picture', j, 'pixels that differ', int(e.sum()), 'of', e.size, 'rows', np.nonzero(e.any(1))[0][[0, -1]] if e.any() else '')
    o = parts(0); f = flat(o); pic = np.array(Image.open(S + '/f1.ppm').convert('RGB'))
    t = np.concatenate([f.astype(np.uint8), pic, (np.abs(f - pic).clip(0, 255)).astype(np.uint8)], 0); Image.fromarray(t).resize((852, 1440), 0).save(P + 'cmp.png')
    c = o['solidroom'][o['Y0'] // 8:o['Y0'] // 8 + 21, o['X0'] // 8:o['X0'] // 8 + 37]; print(np.unique(c, return_counts=True)); print('\n'.join(''.join('%2X' % v if v else ' .' for v in r) for r in c))
    x0 = 0; Image.fromarray(np.concatenate([np.where(o[k][..., 3:] > 0, o[k][..., :3], np.array([255, 0, 255], np.uint8)).astype(np.uint8) for k in ('sky', 'back', 'wall', 'near')], 0)).resize((852, 1920), 0).save(P + 'lays.png')