"""wide_spots.py [p1of8] - wide_rooms.py counts any frame, also when Soma has left the room or it is still loading. This one counts only wide checks made with
him in play IN the room; where the usual spot gives fewer than 3, other spots are tried. Lists the rooms never seen that way (46 of 343 on Dec 23)."""
import sys, re, collections
import am, rooms
from concurrent.futures import ThreadPoolExecutor
MOVES = ['R', 'RA', 'R', 'L', 'LA', 'L', 'L', 'RA', 'D', 'LA']; HP = ['poke 0201327A E7', 'poke 0201327B 03']
PK = ['peek 02000064 1', 'peek 0200009E 2']
pat = re.compile(r'02000064: (\w+)\s+0200009E: (\w+) (\w+)\s+wcheck \S+ w (\d+) s (-?\d+) room (\d+) main (\d+) bad (\d+) at (\S+) blk (\d+)/(\d+)[^\n]*\n02000064: (\w+)\s+0200009E: (\w+) (\w+)')
def go(aq, pos, still):
    E = rooms.enter(*aq, pos=pos if pos else (120, 100))[:-1]
    if pos is None: E = E[:-8]                       # where the door puts him
    L = E + HP + ['wide 284', 'run %d' % (30 if still else 80)] + PK + ['wcheck x'] + PK
    for k in range(10): L += HP + ['run %d %s' % ((6, '') if still else (17 + k % 3, MOVES[(k + aq[1]) % 10]))] + PK + ['wcheck x'] + PK
    o = am.run(L); n = bad = blk = nar = 0; f = pat.findall(o); st = collections.Counter(m[0] for m in f)
    if len(f) != 11: raise SystemExit('parse %s %d %s' % (aq, len(f), o[:400]))
    for m in f:
        if m[0] != '01' or m[11] != '01' or (int(m[1], 16), int(m[2], 16)) != aq or (int(m[12], 16), int(m[13], 16)) != aq: continue
        n += 1; bad += int(m[7]) > 0; blk += int(m[9]) > 8; nar += int(m[3]) <= 240
    return n, bad, blk, nar, dict(st)
def one(aq):
    r = rooms.RS[aq[0]][aq[1]]; ls = [l for l in rooms.layers(r) if l]
    if not ls: return aq, 0, (0, 0, 0, 0), 'no layers'
    es = [e[:2] for e in rooms.entities(r) if 24 < e[0] < ls[0]['cw'] - 24 and e[1] > 40]; es = sorted(set(es)); cw, ch = ls[0]['cw'], ls[0]['ch']
    P = [(None, 0)] + [(e, 0) for e in es[::max(1, len(es) // 4)][:4]] + [((cw // 2, max(80, ch // 2)), 0), (None, 1), ((cw // 2, max(80, ch // 2)), 1)]
    std = rooms.enter(*aq)[-9:-1]; tot = [0] * 4; first = 0; last = ''
    v = [int(x.split()[2], 16) for x in std]; p0 = (v[2] | v[3] << 8, (v[6] | v[7] << 8) + 8)
    for i, (p, s) in enumerate([(p0, 0)] + P):
        n, b, k, w, st = go(aq, p, s); tot = [x + y for x, y in zip(tot, (n, b, k, w))]; last = st
        if i == 0: first = n
        if tot[0] >= 3: break
    return aq, first, tuple(tot), last
todo = [(a, q) for a, l in enumerate(rooms.RS) for q in range(len(l))]
if sys.argv[1:]: k, n = map(int, sys.argv[1][1:].split('of')); todo = todo[k - 1::n]
with ThreadPoolExecutor(2) as ex: R = list(ex.map(one, todo))
tail = ' '.join(map(str, ('rooms', len(R), 'usual spot gave none', sum(r[1] == 0 for r in R), 'now none', sum(r[2][0] == 0 for r in R), 'checks', sum(r[2][0] for r in R), 'picture differs', sum(r[2][1] for r in R), 'map differs', sum(r[2][2] for r in R), 'narrow', sum(r[2][3] for r in R))))
for r in R:
    if r[2][0] == 0 or r[2][1] or r[2][2] or r[2][3]: print(r)
print(tail); sys.exit(any(sum(r[2][i] for r in R) for i in (1, 2, 3)) or not sum(r[2][0] for r in R))
