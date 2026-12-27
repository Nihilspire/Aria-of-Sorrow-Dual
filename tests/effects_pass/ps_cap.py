"""Capture every screen of every room with Soma in play in it. ~/aos-work/pass24/look/<a>_<q>_<screen>.look, index in cap.json"""
import sys, os, re, json, shutil, collections
sys.path.insert(0, os.path.dirname(os.path.dirname(os.path.abspath(__file__)))); sys.dont_write_bytecode = True
import am, rooms, numpy as np
from concurrent.futures import ThreadPoolExecutor
D = am.W + '/pass24/'; HP = ['poke 0201327A E7', 'poke 0201327B 03']; PK = ['peek 02000064 1', 'peek 0200009E 2']
pat = re.compile(r'02000064: (\w+)\s+0200009E: (\w+) (\w+)')
def head(f): return np.fromfile(f, '<i4', 128)
def shot(aq, pos, name, still):
    """two looks (settled; a little later after a step), those with him in play in the room and a whole picture"""
    a, q = aq; E = rooms.enter(a, q, pos=pos or (120, 100))[:-1]
    if pos is None: E = E[:-8]
    L = E + HP + ['wide 284', 'look 1', 'run %d' % (24 if still else 60)]; F = []
    for k, mv in enumerate(('run 4', 'run 30 ' + 'LR'[q & 1], 'run 14')):
        f = '%slook/%s_%d.look' % (D, name, k); F.append(f); L += HP + [mv] + PK + ['lookshot ' + f] + PK
    f = pat.findall(am.run(L)); ok = []
    for k, p in enumerate(F):
        good = len(f) == 6 and all((int(x[0], 16), int(x[1], 16), int(x[2], 16)) == (1, a, q) for x in f[2 * k:2 * k + 2]) and os.path.exists(p)
        if good:
            t = head(p); v = np.fromfile(p, np.uint8, 160 * t[1] * 4, offset=512).reshape(160, t[1], 4); good = t[8] == 1 and (t[5], t[6]) == (a, q) and v[..., :3].max(2).mean() > 3
            if good: ok.append((p, int(t[3]), int(t[4]), int(t[1] - 2 * t[2])))
        if not good and os.path.exists(p): os.remove(p)
    return ok
def room(aq):
    a, q = aq; r = rooms.RS[a][q]; ls = [l for l in rooms.layers(r) if l]
    if not ls: return aq, 0, []
    cw, ch = ls[0]['cw'], ls[0]['ch']; es = sorted({e[:2] for e in rooms.entities(r) if 16 < e[0] < cw - 16 and 40 < e[1] < ch}); sc = [(x, y) for y in range(max(1, ch // 256)) for x in range(max(1, cw // 256))]; got = []; seen = set()
    def keep(o):
        for p, cx, cy, w in o:
            k = (cx // 64, cy // 64)
            if k in seen: os.remove(p)
            else: seen.add(k); got.append((p, cx, cy, w))
    for i, (sx, sy) in enumerate(sc):
        here = [e for e in es if e[0] // 256 == sx and e[1] // 256 == sy]; pos = here[len(here) // 2] if here else (sx * 256 + 128, sy * 256 + 120)
        keep(shot(aq, pos, '%d_%d_s%d' % (a, q, i), False))
    if not got:
        P = [(None, False), (None, True)] + [(e, False) for e in es[::max(1, len(es) // 5)][:6]] + [((cw // 2, max(80, ch // 2)), True)]
        for i, (p, s) in enumerate(P):
            keep(shot(aq, p, '%d_%d_x%d' % (a, q, i), s))
            if got: break
    return aq, len(sc), got
if __name__ == '__main__':
    shutil.rmtree(D, ignore_errors=True); os.makedirs(D + 'look'); T = [(a, q) for a, l in enumerate(rooms.RS) for q in range(len(l))]
    T.sort(key=lambda t: -sum(l['cw'] * l['ch'] for l in rooms.layers(rooms.RS[t[0]][t[1]])[:1] if l))
    with ThreadPoolExecutor(8) as ex: R = list(ex.map(room, T))
    json.dump([(aq, n, g) for aq, n, g in R], open(D + 'cap.json', 'w'))
    print('rooms', len(R), 'screens', sum(r[1] for r in R), 'looks', sum(len(r[2]) for r in R), 'rooms with none', sorted(r[0] for r in R if not r[2]), 'narrow', sum(g[3] <= 240 for r in R for g in r[2]))
