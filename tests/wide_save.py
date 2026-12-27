"""wide_save.py - WIDE: the save point's "Save the game?", Yes and No come up whole and over the save point, as in the GBA's own picture (0.8; after Harmony of
Dissonance Dual's). The game scrolls the text layer down by 6 for the box, so its top lines came where the HUD's are and were drawn 14 columns left of the rest.
Every look: rows 30 to 100 round the save point must be the plain picture's, all moved over by one and the same number of columns. DRIVE= tries another driver."""
import os, sys, tempfile, shutil
import numpy as np
from PIL import Image
from concurrent.futures import ThreadPoolExecutor
import am
am.DRIVE = os.environ.get('DRIVE') or am.DRIVE; W = tempfile.mkdtemp(prefix='wsave_', dir=am.W); WIDE = 284
STEPS = ['run 1'] * 4 + ['run 3'] * 6 + ['run 30', 'run 6 R', 'run 10', 'run 6 L', 'run 10'] + ['run 6 A'] + ['run 4'] * 8
def looks(job):
    st, wide = job; f = '%s/%s_%d_' % (W, st, wide); L = ['load %s/st/%s.st' % (am.W, st), 'wide %d' % wide, 'run 45', 'shot %sb' % f, 'run 12 U']
    for i, s in enumerate(STEPS): L += [s, 'shot %s%d' % (f, i)]
    am.run(L); return [np.asarray(Image.open(f + str(i)).convert('RGB')).astype(int) for i in ['b'] + list(range(len(STEPS)))]
bad = []; n = box = 0
try:
    S = sorted(x[:-3] for x in os.listdir(am.W + '/st') if x.endswith('.st') and x[:-3].isdigit()); J = [(s, w) for s in S for w in (0, WIDE)]      # every save here: each stands in a save room
    with ThreadPoolExecutor(6) as ex: R = dict(zip(J, ex.map(looks, J)))
    used = 0
    for s in S:
        if R[s, WIDE][0].shape[1] != WIDE: continue
        up = [bool((abs(a[34:50, 90:150] - R[s, 0][0][34:50, 90:150]).sum(2) > 0).mean() > .5) for a in R[s, 0]]                                      # the box is up
        if sum(up) < 8: continue
        used += 1
        for i, (a, b) in enumerate(zip(R[s, 0], R[s, WIDE])):
            n += 1; box += up[i]; p = a[30:100, 40:200]; off = min(((abs(b[30:100, 40 + d:200 + d] - p).sum(2) > 24).sum(), d) for d in range(0, 45))
            if off[0]: bad.append('%s look %d: %d pixels differ at best, %d columns over' % (s, i, off[0], off[1]))
finally: shutil.rmtree(W)
ok = not bad and box > 30
print('wide_save saves', used, 'of', len(S), 'looks', n, 'with the box', box, 'differ', len(bad), bad[:4], 'PASS' if ok else 'FAILED'); sys.exit(not ok)
