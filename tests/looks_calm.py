"""looks_calm.py - LOOKS: in the 20 save rooms the stone the game turns orange and teal every 3 frames stands still (0.11), and nothing else is touched.
With "look 1", 24 frames in a row: scenery that the game itself blinks must keep one colour, between the game's two; pixels the game leaves alone must be the game's. With
"look 0" the picture is the game's. The palette in memory is the game's either way. And a save made there: every frame's scenery is the game's or between its two colours.
OLD=driver tries another driver (0.10's must fail)."""
import os, re, sys, tempfile, shutil
import numpy as np
from concurrent.futures import ThreadPoolExecutor
import am, rooms, looks_draw as LD
am.DRIVE = os.environ.get('OLD') or am.DRIVE; W = tempfile.mkdtemp(prefix='calm_', dir=am.W); N = 24
SAVES = [(0, 14), (0, 31), (0, 36), (1, 14), (2, 12), (3, 21), (3, 22), (4, 20), (5, 11), (5, 12), (6, 15), (6, 31), (7, 39), (7, 41), (7, 48), (8, 21), (9, 22), (11, 1), (11, 18), (11, 30)]
def ppm(f): from PIL import Image; return np.asarray(Image.open(f).convert('RGB')).astype(int)
def film(name, start, steps):
    """the same frames twice, look 1 and look 0: the look's picture and classes, the plain picture, the palettes"""
    out = []
    for on in (1, 0):
        f = '%s/%s_%d_' % (W, name, on); L = start + ['wide 284', 'look %d' % on, 'run 40']
        for k, s in enumerate(steps): L += [s, 'peek 05000000 1024', 'peek 0200009E 2'] + (['lookshot %s%d' % (f, k)] if on else ['shot %s%d' % (f, k)])
        t = am.run(L); out.append((t, [f + str(k) for k in range(len(steps))]))
    a = [LD.look(f) for f in out[0][1]]; p = int(a[0][1][2]); ok = all(int(h[8]) for _, h in a)
    return re.findall(r'05000000: .*', out[0][0]) == re.findall(r'05000000: .*', out[1][0]), ok, [tuple(int(x) for x in a[0][1][5:7])], np.stack([v[0, :, p:v.shape[2] - p, :3].astype(int) for v, _ in a]) if ok else None, np.stack([v[0, :, p:v.shape[2] - p, 3] >> 5 for v, _ in a]) if ok else None, np.stack([ppm(f) for f in out[1][1]])
bad = []; blink = 0
def one(aq):
    same, ok, at, v, c, g = film('%d_%d' % aq, rooms.enter(*aq, pos=(60, 120))[:-1], ['run 1'] * N); e = []
    if not ok or at[0] != aq: return aq, ['not in the room: %s' % at], 0
    st = ((c > 0) & (c < 3)).all(0); mv = st & (abs(g - g[0]).max((0, 3)) > 0); still = st & ~mv; lo, hi = g.min(0) - 9, g.max(0) + 9       # 9: a step of the GBA's 32 shades
    if not same: e.append('the palette in memory differs')
    if mv.sum() and abs(v - v[0])[:, mv].max(): e.append('stone still blinks: %d pixels' % (abs(v - v[0]).max((0, 3)) > 0)[mv].sum())
    if ((v < lo) | (v > hi))[:, mv].any(): e.append('a colour outside the two')
    if abs(v - g)[c == 6].max() > 8: e.append('the HUD differs')
    if abs(v - g)[:, still].max() > 8: e.append('scenery the game leaves alone differs: %d' % abs(v - g)[:, still].max())
    return aq, e, int(mv.sum())
try:
    with ThreadPoolExecutor(6) as ex:
        for aq, e, n in ex.map(one, SAVES): blink += n > 1500; bad += ['%d/%d: %s' % (*aq, x) for x in e]
    same, ok, at, v, c, g = film('save', ['load %s/st/2725.st' % am.W], ['run 1'] * 10 + ['run 12 U'] + ['run 1'] * 30 + ['run 6 A'] + ['run 1'] * 90); far = 0
    if not same or not ok: bad.append('the save: palette or room')
    else:
        for k in range(6, len(v)): s = (c[k] > 0) & (c[k] < 3); a, b = g[max(0, k - 6):k + 1].min(0) - 9, g[max(0, k - 6):k + 1].max(0) + 9; far = max(far, int((((v[k] < a) | (v[k] > b)).any(2) & s).sum()))
        if far: bad.append('while saving: %d pixels neither the game\'s colour nor between its last ones' % far)
finally: shutil.rmtree(W, ignore_errors=True)
ok = not bad and blink >= 18
print('looks_calm rooms', len(SAVES), 'whose stone blinks in the game', blink, 'faults', len(bad), bad[:5], 'PASS' if ok else 'FAILED'); sys.exit(not ok)
