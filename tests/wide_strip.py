"""wide_strip.py - the right edge of every one-screen room. A GBA never shows its last 16 px (columns 240-255), and in some rooms they are solid black tiles: the room must then count as
240 wide (aoswide.c, plain_edge), or a black strip stands between the wall and the stone border, as up to 0.24. A strip black in more than 100 of the 160 rows beside a wall that isn't fails;
so does a room whose width changes while it can be seen. Lists the rooms it never saw lit. DRIVE= tries another driver."""
import os, re, shutil, sys, tempfile
from concurrent.futures import ThreadPoolExecutor
import numpy as np
from PIL import Image
import am, rooms
am.DRIVE = os.environ.get('DRIVE') or am.DRIVE; T = tempfile.mkdtemp(prefix='wstrip_', dir='/dev/shm' if os.path.isdir('/dev/shm') else None)
def look(name, L, held, want):
    """[(room's width, dark rows in the strip, dark rows beside it)] of the frames in that room that are lit"""
    f = '%s/%s_' % (T, name); N = 60; L = list(L)
    for i in range(N): L += ['run 1' + (held if i < 12 else ''), 'wcheck x'] + ID + ['shot %s%d' % (f, i)]
    g = re.findall(r'wcheck \S+ w (\d+) s -?\d+ room (\d+).*\n\w+: (\w+)\n\w+: ([\w ]+)', am.run(L)); out = []
    for i, (w, rw, play, at) in enumerate(g):
        if w == '284' and int(rw) <= 256 and play in ('01', '03') and at.strip() == want:
            a = np.asarray(Image.open(f + str(i)).convert('RGB')).max(2); x = (284 + int(rw)) // 2; dark = lambda p, q: int((a[:, p:q].max(1) < 20).sum())
            if (a[40:, 30:230] > 40).mean() > .15: out.append((int(rw), dark(x - 14, x - 2), dark(x - 30, x - 18)))
        os.remove(f + str(i))
    if len(g) != N: raise SystemExit('parse %s %d' % (name, len(g)))
    return out
def one(x):
    name, want, ways = x
    best = []                                         # in some rooms the hero walks straight out again: a lit frame or two is all there is
    for L, held in ways():
        o = look(name, L, held, want); best = max(best, o, key=len)
        if len(o) > 2: break
    return name, best
ID = ['peek 02000064 1', 'peek 0200009E 2']
def ways(a, q):
    E = rooms.enter(a, q); l = rooms.layers(rooms.RS[a][q])[0]; W = [E[0], 'wide 284']
    yield W + E[1:E.index('run 110')], ''
    for p in (None, (128, 100), (128, l['ch'] // 2), (60, 120)): yield W + rooms.enter(a, q, p)[1:-1], ''
    yield W + rooms.enter(a, q)[1:-1] + ['run 90'], ''
todo = [('%d_%d' % (a, q), '%02X %02X' % (a, q), lambda a=a, q=q: ways(a, q)) for a, l in enumerate(rooms.RS) for q in range(len(l)) if (rooms.layers(l[q])[0] or {'cw': 999})['cw'] <= 256]
try:
    with ThreadPoolExecutor(int(os.environ.get('JOBS', 10))) as ex: R = list(ex.map(one, todo))
finally: shutil.rmtree(T)
got = [r for r in R if r[1]]; unseen = [r[0] for r in R if not r[1]]; bad = 0
for name, o in got:
    k = sum(d > 100 and b < 60 for w, d, b in o); ws = sorted({w for w, d, b in o})
    if k * 2 > len(o) or len(ws) > 1: bad += 1; print('FAIL', name, 'black strip in %d of %d looks' % (k, len(o)), 'widths', ws)
if unseen: print('never seen lit:', *unseen)
print('wide_strip:', len(got), 'one-screen rooms of', len(R), 'seen,', sum(r[1][-1][0] == 240 for r in got), 'count as 240 wide,', bad, 'wrong', 'FAILED' if bad or len(got) < len(R) * .95 else 'PASS'); sys.exit(bool(bad or len(got) < len(R) * .95))
