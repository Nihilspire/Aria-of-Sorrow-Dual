"""wide_flash.py - no flash of the stone border at a door: every frame of the way through a door into every room, WIDE on. The game shows black between two rooms, and for some of
those frames there is no room to draw: the picture fell to 240 wide and the border showed at the sides (up to 0.24; Circle of the Moon Dual had it first). A frame at 240 between two wide
ones fails. Room 11/40 is left out: it has no layers and no door leads there. DRIVE= tries another driver."""
import os, re, shutil, sys, tempfile
from concurrent.futures import ThreadPoolExecutor
import am, rooms
am.DRIVE = os.environ.get('DRIVE') or am.DRIVE; T = tempfile.mkdtemp(prefix='wflash_', dir='/dev/shm' if os.path.isdir('/dev/shm') else None)
def one(x):
    name, E = x; f = '%s/%s_' % (T, name); L = [E[0], 'wide 284']; n = 0
    for l in E[1:]:
        g = re.match(r'run (\d+)(.*)', l)
        if not g: L.append(l); continue
        for _ in range(int(g[1])): L += ['run 1' + g[2], 'shot %s%d' % (f, n)]; n += 1
    am.run(L); w = []
    for i in range(n):
        with open(f + str(i), 'rb') as h: w.append(int(h.read(12).split()[1]))
        os.remove(f + str(i))
    return name, [i for i in range(1, n) if w[i] == 240 and max(w[:i]) > 240 and max(w[i:]) > 240], max(w)
todo = [('%d_%d' % (a, q), rooms.enter(a, q, settle=60)) for a, l in enumerate(rooms.RS) for q in range(len(l)) if (a, q) != (11, 40)]
try:
    with ThreadPoolExecutor(int(os.environ.get('JOBS', 10))) as ex: R = list(ex.map(one, todo))
finally: shutil.rmtree(T)
bad = [r for r in R if r[1]]; never = [r[0] for r in R if r[2] <= 240]
for r in bad[:12]: print('FAIL %s: %d frames at 240 between two rooms, from frame %d' % (r[0], len(r[1]), r[1][0]))
print('wide_flash:', len(R), 'rooms,', len(bad), 'with a flash of the border,', len(never), 'never wide', 'FAILED' if bad or never or not R else 'PASS'); sys.exit(bool(bad or never or not R))
