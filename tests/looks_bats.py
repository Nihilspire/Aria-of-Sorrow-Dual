"""looks_bats.py - LOOKS: a bat gives no light and leaves no glow (0.12): the lining of its wings has a flame's colours.
1. Its 16 colours stand in the ROM once. In the bat rooms every bat on the screen is marked (LF_DULL), and nothing is that isn't in its colours and by a bat.
2. Corridor 0/5, 40 frames of three bats flapping, drawn by the app's own code (LookRenderer) with all effects on: nothing round them glows; the same frames without the mark
   (0.11's picture) do. OLD=driver tries another core (0.11's must fail)."""
import os, re, shutil, sys, tempfile
import numpy as np
from concurrent.futures import ThreadPoolExecutor
import am, rooms, looks_draw as LD
am.DRIVE = os.environ.get('OLD') or am.DRIVE; W = tempfile.mkdtemp(prefix='bats_', dir=am.W); AT = 0x20BD50; N = 40; bad = []
PAL = np.frombuffer(rooms.rom, '<u2', 16, AT).astype(int); C5 = np.stack([PAL & 31, PAL >> 5 & 31, PAL >> 10 & 31], 1)[1:]; COL = {tuple(int(v) for v in c) for c in C5}
if len(re.findall(re.escape(PAL.astype('<u2').tobytes()), rooms.rom)) != 1: bad.append('its colours stand in the ROM more than once')
UP = rooms.P(0x080E9644 + 4); S = lambda b: int.from_bytes(b, 'little', signed=True)
def film(aq, e, n, step):
    """the looks, and where the bats are on the game's screen"""
    fs = ['%s/%d_%d_%d.look' % (W, *aq, k) for k in range(n)]; L = rooms.enter(*aq, pos=(max(24, e[0] - 60), e[1] + 24))[:-1] + ['wide 284', 'look 1', 'run 20']; A = [0x020012D0 + 1024 * i for i in range(4)]
    for f in fs: L += ['poke 0201327A E7', 'poke 0201327B 03', 'run %d' % step, 'lookshot ' + f] + ['peek %08X 1024' % a for a in A]
    t = am.run(L); p = [[bytes.fromhex(m.replace(' ', '')) for m in re.findall(r'%08X: ((?:[0-9A-Fa-f]{2} ?)+)' % a, t)] for a in A]; at = []
    for k in range(n): m = b''.join(q[k] for q in p); at.append([(S(m[s + 0x42:s + 0x44]), S(m[s + 0x46:s + 0x48])) for s in range(0, 31 * 0x84, 0x84) if S(m[s:s + 4]) == UP and m[s + 0x36] == 0])
    return fs, at
def one(j):
    aq, e = j; fs, at = film(aq, e, 25, 6); seen = marked = 0; er = set()
    for f, bs in zip(fs, at):
        v, h = LD.look(f); p = int(h[2])
        if not h[8]: continue
        a = v[0, :, p:v.shape[2] - p]; k = a[..., 3] >> 5; dull = ((k == 3) | (k == 4)) & (a[..., 3] & 8 > 0); off = (a.shape[1] - 240) // 2; ys, xs = np.nonzero(dull)
        if len(ys) and bs and np.min([np.maximum(abs(xs - off - x), abs(ys - y)) for x, y in bs], 0).max() > 48: er.add('marked away from any bat')
        if len(ys) and not bs: er.add('marked with no bat')
        c = {tuple(int(z) >> 3 for z in q) for q in a[dull][:, :3]}
        if any(min(max(abs(u - w) for u, w in zip(q, r)) for r in COL) > 1 for q in c): er.add('marked in other colours')
        for x, y in bs:
            if 12 < x + off < a.shape[1] - 12 and 24 < y < 140:
                b = (slice(y - 24, y + 24), slice(max(0, x + off - 24), x + off + 24)); s = (k[b] == 3) | (k[b] == 4); q = a[b][s][:, :3] >> 3; n = int((q == [29, 0, 0]).all(1).sum() + (q == [31, 18, 6]).all(1).sum()); seen += n; marked += int((dull[b] & ((a[b][..., :3] >> 3 == [29, 0, 0]).all(2) | (a[b][..., :3] >> 3 == [31, 18, 6]).all(2))).sum())
    return aq, seen, marked, er
def drawn(j): fs, opts, o = j; r, e = LD.draw(fs, (852, 480), 1, 1, opts, 1, o); return np.stack([np.array(i).astype(int)[1::3, 1::3] for _, i in r]), e
try:
    J = {}
    for a, l in enumerate(rooms.RS):
        for q, r in enumerate(l):
            for e in rooms.entities(r):
                if e[3] == 1 and e[4] == 0: J.setdefault((a, q), e)
    with ThreadPoolExecutor(5) as ex: R = list(ex.map(one, J.items()))
    seen = sum(r[1] for r in R); marked = sum(r[2] for r in R); bad += ['%d/%d: %s' % (*r[0], x) for r in R for x in r[3]]; print('bat rooms', len(R), 'red and orange pixels by a bat', seen, 'marked', marked)
    if seen < 3000 or marked < seen * .97: bad.append('bats not marked')
    fs, at = film((0, 5), J[0, 5], N, 1); plain = []
    for f in fs:                                          # the clock and the frame's number the same in both films
        b = bytearray(open(f, 'rb').read()); b[72:76] = bytes(4); open(f, 'wb').write(b); h = np.frombuffer(bytes(b[:512]), '<i4'); a = np.frombuffer(bytes(b[512:]), np.uint8).copy(); v = a[:3 * 160 * h[1] * 4].reshape(-1, 4); m = np.isin(v[:, 3] >> 5, (3, 4)); v[m, 3] &= 0xF7; g = f[:-5] + '_p.look'; open(g, 'wb').write(bytes(b[:512]) + a.tobytes()); plain.append(g)
    from multiprocessing import get_context
    import multiprocessing.pool
    o = [LD.build(), LD.build(), LD.build()]
    with get_context('fork').Pool(3) as p: (now, e1), (old, e2), (off, e3) = p.map(drawn, [(fs, ('fx', 'water', 'movie'), o[0]), (plain, ('fx', 'water', 'movie'), o[1]), (fs, ('water', 'movie'), o[2])])
    [shutil.rmtree(x) for x in o]; bad += e1 + e2 + e3
    def glow(v):                                          # how much Souls and hits adds round the bats, off their own pixels
        w = 0
        for k in range(4, N):
            a, h = LD.look(fs[k]); a = a[0, :, int(h[2]):a.shape[2] - int(h[2])]; free = (a[..., 3] >> 5) < 3; x0 = (free.shape[1] - 240) // 2
            for x, y in at[k]:
                b = (slice(max(0, y - 40), y + 40), slice(max(0, x + x0 - 30), max(0, x + x0 + 30))); m = free[b]
                if m.any(): w = max(w, float((v[k][b] - off[k][b]).max(2)[m].max()))
        return w
    a, b = glow(now), glow(old); print('round the bats of 0/5 the trail adds %.0f of 255; without the mark %.0f' % (a, b))
    if a > 12: bad.append('a bat leaves a glow')
    if b < 60: bad.append('the check saw no glow without the mark either')
finally: shutil.rmtree(W, ignore_errors=True)
print('looks_bats', bad[:6], 'PASS' if not bad else 'FAILED'); sys.exit(bool(bad))
