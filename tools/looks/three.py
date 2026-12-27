"""three.py - the same moment as a room in 3D: rays walked through slabs made from the game's own tiles and solidity. x right, y down, z away from us (0 = the front of the stone)"""
import sys, os, time, numpy as np
from concurrent.futures import ProcessPoolExecutor
from PIL import Image
from scipy.ndimage import distance_transform_edt, gaussian_filter
import scene as SC
o = SC.parts(0); X0, Y0 = o['X0'], o['Y0']; K = 7; SS = 2; OW, OH = 284 * K, 160 * K; DEEP = 46.
sol = np.repeat(np.repeat(o['solidroom'], 8, 0), 8, 1); SOL = sol == 3; ART = o['wallroom'].astype(np.float32); AA = ART[..., 3] > 0
LEDGE = (sol == 1) & AA; idx = distance_transform_edt(SOL, return_distances=False, return_indices=True, sampling=(4, 1)); INN = ART[idx[0], idx[1]]; INA = INN[..., 3] > 0
sky = np.zeros((160, 284, 3)) + o['pal0']; sky = SC.over(sky, o['sky']); sky = SC.over(sky, o['far']); c = o['clouds']; sky = np.where(c[..., 3:] > 0, np.minimum(255, c[..., :3].astype(float) * 10 / 16. + sky * 11 / 16.), sky)
FULL = o['skyfull'].astype(np.float32)
near = o['near'].astype(np.float32); NA = near[..., 3] > 0; dmg = o['dmg']; NZ, NT = 15., 5.
bx, by = X0 + 66, Y0 + 0          # the light brick of the pillar, for the faces the game never drew
BR = ART[by:by + 64, bx:bx + 32, :3]
def shot(name, elev, yaw, dist, tx, ty, fov=None):
    cam = dict(e=np.radians(elev), w=np.radians(yaw), d=dist, t=(X0 + tx, Y0 + ty, 20.)); n = 16
    with ProcessPoolExecutor(10) as ex: rows = list(ex.map(strip, [(cam, k * OH * SS // n, (k + 1) * OH * SS // n) for k in range(n)]))
    im = np.concatenate(rows, 0).reshape(OH, SS, OW, SS, 3).mean((1, 3)); hud = lambda q: np.repeat(np.repeat(q, K, 0), K, 1)
    for q in ('hud', 'num'): h = hud(o[q]); m = h[..., 3:] > 0; im = np.where(m, h[..., :3], im)
    Image.fromarray(im.clip(0, 255).astype(np.uint8)).save(SC.P + 'looks/%s.png' % name); return name
def strip(j):
    cam, r0, r1 = j; sy, sx = np.mgrid[r0:r1, 0:OW * SS].astype(np.float32); u = (sx + .5) / (K * SS) - 142; v = (sy + .5) / (K * SS) - 80; e, w, D = cam['e'], cam['w'], cam['d']; T = np.array(cam['t'], np.float32)
    f = np.array([np.sin(w) * np.cos(e), np.sin(e), np.cos(w) * np.cos(e)], np.float32); r = np.array([np.cos(w), 0, -np.sin(w)], np.float32); dn = np.cross(f, r); dn = dn if dn[1] > 0 else -dn
    P = T - f * D; d = f * D + u[..., None] * r + v[..., None] * dn; d = d / d[..., 2:3]; H, W = u.shape
    out = np.zeros((H, W, 3), np.float32); done = np.zeros((H, W), bool); d2 = d.reshape(-1, 3); live = np.arange(H * W); of = out.reshape(-1, 3); step = .5; z = 0.
    X = lambda i, z: (P[0] + d2[i, 0] * (z - P[2]), P[1] + d2[i, 1] * (z - P[2]))
    def cl(x, y): return np.clip(np.floor(x).astype(int), 0, 511), np.clip(np.floor(y).astype(int), 0, 1023)
    def shade_z(z): return 1 - .0065 * z
    while z <= DEEP + 8 and live.size:
        x, y = X(live, z); ix, iy = cl(x, y); hit = np.zeros(live.size, bool); col = np.zeros((live.size, 3), np.float32); px, py = X(live, z - step); jx, jy = cl(px, py)
        if z < DEEP:                                          # the stone
            h = SOL[iy, ix]
            if h.any():
                i = np.nonzero(h)[0]; a, b, pa, pb = ix[i], iy[i], jx[i], jy[i]
                if z == 0: cc = ART[b, a, :3] * .97
                else:
                    top = (pb < b) & ~SOL[pb, a]; bot = (pb > b) & ~SOL[pb, a]; side = ~top & ~bot; zz = int(z)
                    cc = BR[(zz + 8) % 64, a % 32] * .98; cs = BR[b % 64, (zz + 3) % 32] * np.where(pa < a, .66, .80)[:, None]; cb = BR[(zz + 4) % 64, a % 32] * .34; cc = np.where(top[:, None], cc, np.where(side[:, None], cs, cb))
                    # darker into the corner with the wall behind; the figures' soft shadows on the walk
                    cc = cc * (1 - .50 * np.clip((z - DEEP + 14) / 14, 0, 1)) if z > DEEP - 14 else cc
                    fl = top & (b >= Y0 + 108) & (b <= Y0 + 116)
                    for qx, qw in ((X0 + 142, 11), (X0 + 172, 12)): cc = np.where(fl[:, None], cc * (1 - .55 * np.exp(-(((x[i] - qx - (z - NZ) * .25) / qw) ** 2 + ((z - NZ) / 7) ** 2)))[:, None], cc)
                    warm = np.exp(-(((x[i] - X0 - 172) / 22) ** 2 + ((z - NZ) / 16) ** 2)) * fl; cc = cc + warm[:, None] * np.array([70, 22, 0], np.float32)
                hit[i] = True; col[i] = cc
        if 30 <= z < DEEP:                                    # the thin ledges stand out from the wall
            h = LEDGE[iy, ix] & ~hit
            if h.any(): i = np.nonzero(h)[0]; t = ~LEDGE[jy[i], ix[i]] & (jy[i] < iy[i]); fr = z == 30; col[i] = ART[iy[i], ix[i], :3] * (1. if fr else np.where(t, 1.12, .6)[:, None]); hit[i] = True
        if z == NZ - 3:                                       # the damage number floats just in front
            kx, ky = np.floor(x - X0).astype(int), np.floor(y - Y0).astype(int); ok = (kx >= 0) & (ky >= 0) & (kx < 284) & (ky < 160); h = np.zeros(live.size, bool); h[ok] = dmg[ky[ok], kx[ok], 3] > 0; h &= ~hit
            if h.any(): i = np.nonzero(h)[0]; col[i] = dmg[ky[i], kx[i], :3]; hit[i] = True
        if NZ <= z < NZ + NT:                                 # Soma, the enemy, the soul: each of their pixels a little block
            kx, ky = np.floor(x - X0).astype(int), np.floor(y - Y0).astype(int); ok = (kx >= 0) & (ky >= 0) & (kx < 284) & (ky < 160); h = np.zeros(live.size, bool); h[ok] = NA[ky[ok], kx[ok]]; h &= ~hit
            if h.any(): i = np.nonzero(h)[0]; col[i] = near[ky[i], kx[i], :3] * (1.04 if z == NZ else .58); hit[i] = True
        if z >= DEEP:                                         # the wall behind, its windows and rails cut out
            h = INA[iy, ix] & ~hit
            if h.any():
                i = np.nonzero(h)[0]; b, a = iy[i], ix[i]; cc = INN[b, a, :3]
                if z == DEEP:
                    up_ = np.zeros(i.size, np.float32)
                    for k in range(2, 22, 2): up_ = np.maximum(up_, SOL[np.maximum(b - k, 0), a] * (1 - k / 22.))
                    dn_ = np.zeros(i.size, np.float32)
                    for k in range(1, 9): dn_ = np.maximum(dn_, SOL[np.minimum(b + k, 1023), a] * (1 - k / 9.))
                    cc = cc * (.84 - .46 * up_ - .20 * dn_)[:, None]
                    g = np.exp(-(((x[i] - X0 - 242) / 20) ** 2 + ((y[i] - Y0 - 90) / 18) ** 2))[:, None]; cc = cc + g * (cc * .9 + 18) * np.array([1.2, .72, .18], np.float32)
                else: cc = cc * .45
                hit[i] = True; col[i] = cc
        if hit.any(): of[live[hit]] = col[hit]; live = live[~hit]
        z += step
    if live.size:                                             # the sky, far off
        far = 300.; x, y = X(live, far); s = 1 + far * .72 / D; qx = (x - (X0 + 142)) / s + 142; qy = (y - (Y0 + 80)) / s + 80; ax = np.floor(qx - 14).astype(int); ax = np.abs(ax) % 512; ax = np.where(ax > 255, 511 - ax, ax); ay = np.clip(np.floor(qy).astype(int) + 48, 0, 9999); m = (ay - 207) % 36; ay = np.where(ay > 207, np.where(m < 18, 207 - m, 171 + m), ay)          # the sea goes on
        cc = FULL[ay, ax, :3].copy(); ii = np.floor(qx).astype(int); jj = np.floor(qy).astype(int); ok = (ii >= 0) & (jj >= 0) & (ii < 284) & (jj < 160); cc[ok] = sky[jj[ok], ii[ok]]; cc = np.where(FULL[ay, ax, 3:] > 0, cc, o['pal0'].astype(np.float32)); of[live] = cc
    return out
if __name__ == '__main__':
    t = time.time(); os.makedirs(SC.P + 'looks', exist_ok=True)
    print(shot('3a Full 3D view', 13, -20, 330, 146, 82)); print(shot('3b Full 3D view - from the other side', 9, 24, 290, 152, 84)); print('%.0f s' % (time.time() - t))
