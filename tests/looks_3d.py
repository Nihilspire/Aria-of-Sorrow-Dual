"""looks_3d.py - what 0.18 put right in the 3D view's layers (native/aoswide.c line3): lamps and the save statue hang on the wall, stone the game draws in the wall's
layer stands in front, solid tiles that are black all over are masonry, and the rows the game never shows go on with stone and wall. And 0.19: crates and brackets
stand out whole behind Soma, a rope stays on the wall, a far picture that moves with the room is a wall, 10/5's ship is solid, the dome of 4/0 has no second one on top, and
specks under stairs have no edges. OLD=driver: 0.18's core must fail all of those, 0.17's the others."""
import os, shutil, sys, tempfile
import numpy as np
from concurrent.futures import ThreadPoolExecutor
import am, rooms, looks_draw as LD
am.DRIVE = os.environ.get('OLD') or am.DRIVE; W = tempfile.mkdtemp(prefix='l3d_', dir=am.W); bad = []; Q = {}
def look(aq, pos):
    f = '%s/%d_%d.look' % (W, *aq); am.run((rooms.enter(*aq, pos=pos)[:-1] if pos else rooms.enter(*aq, pos=(120, 100))[:-1][:-8]) + ['wide 284', 'look 2', 'run 60', 'lookshot ' + f]); b = open(f, 'rb').read(); t = np.frombuffer(b, '<i4', 32); w, h, n = int(t[9]), int(t[10]), int(t[11])
    if not t[8] or (t[5], t[6]) != aq or n < 3: return t, None
    Q[aq] = np.frombuffer(b, '<i2', int(t[12]) * 4, 512 + (3 * 160 * int(t[1]) + n * w * h) * 4).reshape(-1, 4)
    L = np.frombuffer(b, np.uint8, n * w * h * 4, 512 + 3 * 160 * int(t[1]) * 4).reshape(n, h, w, 4).copy(); a = L[..., 3]
    if not os.environ.get('OLD'):                              # 0.20's marks (gbacore.c cover_out), read as 254 and even like the older cores'
        assert np.isin(a[a > 1] % 16, (15, 7)).all(), 'a mark a phone could misread'; L[..., 3] = np.where(a < 4, a, np.where(a % 16 == 7, a + 7, a))
    return t, L
JOBS = {'statue': ((0, 14), (120, 140)), 'statue 2': ((9, 22), (120, 140)), 'lamp': ((3, 20), (100, 140)), 'lamp 2': ((0, 3), (120, 140)), 'stone': ((6, 1), (120, 140)), 'black': ((2, 12), (120, 140)), 'below': ((1, 2), (384, 120)),
    'crates': ((6, 3), (120, 100)), 'bracket': ((4, 11), (300, 180)), 'rope': ((8, 14), (200, 150)), 'hedge': ((5, 1), (176, 175)), 'ship': ((10, 5), (250, 260)), 'dome': ((4, 0), (240, 180)), 'specks': ((4, 4), (120, 340))}
def one(k):
    aq, pos = JOBS[k]; er = []
    for p in (pos, (60, 100), (120, 100), (200, 140), (128, 60), (40, 180), None, *sorted({e[:2] for e in rooms.entities(rooms.RS[aq[0]][aq[1]]) if 16 < e[0] < 240 and 40 < e[1] < 240})):        # until he stands in the room
        t, L = look(aq, p)
        if L is not None: break
    if L is None: return k, ['not there']
    top = L.shape[1] - 200; st, wl, sp = L[0], L[1], L[2]; hung = int(((sp[..., 3] > 0) & (sp[..., 3] % 2 == 0)).sum()); flags = int(t[13]); x0 = 96 - int(t[3])      # x0: the column of the room's first
    if top != 72: er.append('%d rows above' % top)
    if k.startswith('statue') and not (hung > 700 and flags & 4): er.append('stands: %d %d' % (hung, flags))
    if k.startswith('lamp') and not (hung > 60 and flags & 2 and not flags & 4): er.append('stands: %d %d' % (hung, flags))
    if k == 'stone' and (st[top + 2:top + 12, x0 + 60:x0 + 240, 3] > 0).mean() < .8: er.append('its ceiling is wall')
    if k == 'black':                                                           # no 8x8 tile of the stone is all black
        a = st[top:top + 160, x0:x0 + 256]; b = a.reshape(20, 8, 32, 8, 4).swapaxes(1, 2).reshape(640, 64, 4); n = int(((b[..., 3] > 0).all(1) & (b[..., :3].max((1, 2)) < 9)).sum())
        if n: er.append('%d black tiles' % n)
    if k == 'below':                                                           # under the floor the wall goes on (some of it is black itself; 0.17: none)
        a = wl[top + 162:top + 184, x0 + 16:x0 + 240]; o = (st[top + 162:top + 184, x0 + 16:x0 + 240, 3] == 0); n = float((a[..., :3].max(2)[o] > 8).mean()) if o.any() else 0
        if n < .15: er.append('dark: %.2f' % n)
    def part(l, xa, xb, ya, yb): y = top - int(t[4]); return L[l][y + ya:y + yb, x0 + xa:x0 + xb, 3].astype(int)
    if k == 'crates' and not (flags & 16 and (part(0, 66, 200, 164, 188) == 254).mean() > .95): er.append('not whole')
    if k == 'bracket' and not (flags & 16 and (part(0, 260, 292, 146, 150) == 254).mean() + (part(0, 306, 334, 146, 150) == 254).mean() > .8): er.append('not whole')
    if k == 'rope' and (part(0, 114, 126, 34, 62) > 0).any(): er.append('a piece of it stands in front')
    if k == 'hedge': n = float((wl[..., 3] == 254).mean()); er += ['not on the wall: camera %d,%d flags %d %.2f' % (t[3], t[4], flags, n)] * (not flags & 8 or n < .1)
    if k == 'ship' and not (int(t[12]) > 40 and (part(0, 400, 440, 262, 300) > 0).mean() > .9): er.append('flat: %d edges' % t[12])
    if k == 'dome' and (part(0, 200, 312, 0, 30) > 0).any(): er.append('one more on top')
    if k == 'specks': q = Q[aq]; n = int(((q[:, 3] & 7 == 0) & (q[:, 3] >> 3 & 15 == 1) & (q[:, 2] == 1)).sum()); er += ['%d lit specks' % n] * (n > 0)
    return k, er
try:
    with ThreadPoolExecutor(7) as ex:
        for k, er in ex.map(one, JOBS): print(k, '%d/%d' % JOBS[k][0], *(er or ['ok'])); bad += [k + ': ' + e for e in er]
finally: shutil.rmtree(W, ignore_errors=True)
print('looks_3d', bad[:8], 'PASS' if not bad else 'FAILED'); sys.exit(bool(bad))
