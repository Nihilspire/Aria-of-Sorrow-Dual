"""The rooms ps_cap.py couldn't hold Soma in: look every 6 frames from the door on; keep the brightest look that says it is that room (and up to two more places). Adds to cap.json."""
import sys, os, json; sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import ps_cap as C; from ps_cap import *
def film(aq):
    a, q = aq; r = rooms.RS[a][q]; ls = [l for l in rooms.layers(r) if l]; note = []; best = {}
    if not ls: return aq, [], 'no layers'
    cw, ch = ls[0]['cw'], ls[0]['ch']; P = [None, (cw // 2, max(80, ch // 2)), (40, ch - 60), (cw - 40, ch - 60), (cw // 2, 60)]
    for i, pos in enumerate(P):
        E = rooms.enter(a, q, pos=pos or (120, 100))[:-1]; k = next(j for j, l in enumerate(E) if l == 'run 105 L'); L = E[:k] + HP + ['wide 284', 'look 1']; F = []
        def snap(n, tag):
            for z in range(n): f = '%slook/%d_%d_f%d%s%02d.look' % (D, a, q, i, tag, z); F.append(f); L.extend(HP + ['run 6' + (' L' if tag == 'a' and z < 12 else '')] + PK + ['lookshot ' + f])
        L.append('run 60 L'); snap(22, 'a')
        if pos: L += E[k + 2:]; snap(14, 'b')
        st = pat.findall(am.run(L))
        for f, s in zip(F, st):
            if not os.path.exists(f): continue
            t = head(f); v = np.fromfile(f, np.uint8, 160 * t[1] * 4, offset=512).reshape(160, t[1], 4) if t[8] else None; m = float(v[..., :3].max(2).mean()) if t[8] else 0
            if t[8] and (t[5], t[6]) == (a, q) and t[1] - 2 * t[2] == 284 and m > 3: note.append((s[0], round(m))); best.setdefault((int(t[3]) // 64, int(t[4]) // 64), []).append((m, f, int(t[3]), int(t[4])))
            else: os.remove(f)
        if best and i >= 1: break
    out = []
    for key, l in best.items():
        l.sort(); out.append((l[-1][1], l[-1][2], l[-1][3], 284)); [os.remove(x[1]) for x in l[:-1]]
    top = max((max(x[0] for x in l) for l in best.values()), default=0)
    return aq, out[:6], dict(states=sorted({n[0] for n in note}), frames=len(note), top=round(top))
if __name__ == '__main__':
    J = json.load(open(D + 'cap.json')); miss = [tuple(r[0]) for r in J if not r[2]]
    with ThreadPoolExecutor(8) as ex: R = {r[0]: r for r in ex.map(film, miss)}
    for r in J:
        if tuple(r[0]) in R: r[2] = R[tuple(r[0])][1]
    json.dump(J, open(D + 'cap.json', 'w')); [print(k, len(v[1]), v[2]) for k, v in sorted(R.items())]
    print('still none', [r[0] for r in J if not r[2]], 'looks', sum(len(r[2]) for r in J))
