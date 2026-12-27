"""watch.py kills|odds|save - native/aoswatch.c and the drop odds, on the desktop driver.
kills: beside enemies in every room that has any, with their HP at 1: what the watcher counts against the EXP the game gave (20 s).
odds:  one enemy beaten 2,880 times, six settings of luck, owned souls and rings: the rates against link.js's formula, chances() (30 s).
save:  counts and the tracked drop kept on disk: saved, loaded in a new run, a cut file refused; and a tracked soul's kills and "got one".
Needs ~/aos-work/rom.gba and st/2725.st. Exit code 1 on a failure."""
import json, math, os, random, sys
from concurrent.futures import ThreadPoolExecutor
import am, rooms as R
P, H, B, W = R.P, R.H, R.B, am.W
T = 0x080E9644                                                       # the enemy table, 0x24 a row
UPD = {P(T + 0x24 * i + 4): i for i in range(113)}
POOL = [0x020004E4 + i * 0x84 for i in range(0x1B, 0xE0)]
w16 = lambda a, v: ['poke %08X %02X' % (a, v & 255), 'poke %08X %02X' % (a + 1, v >> 8 & 255)]
J = lambda o: [json.loads(l[6:]) for l in o.splitlines() if l.startswith('watch ')]
foes = lambda d: [(o, d.u8(o + 0x36)) for o in POOL if d.u32(o) in UPD and d.s16(o + 0x34) > 0]
def setup(a, q, f):
    am.run(['wide 0'] + R.enter(a, q, settle=60) + ['save %s.st' % f, 'dump %s.bin' % f]); return am.Dump(f + '.bin')

def kills():
    def one(aq):
        a, q = aq; f = '%s/t/q%d_%d' % (W, a, q); d = setup(a, q, f)
        if (d.u8(0x0200009E), d.u8(0x0200009F), d.u8(0x02000064)) != (a, q, 1): return aq, None
        es = foes(d); L = ['load %s.st' % f, 'wload /nonexistent']; sx, sy = d.s16(0x2000526), d.s16(0x200052A)
        if not es: return aq, None
        for o, e in es[:4]:
            for k in range(8):
                L += w16(o + 0x42, sx + (22 if k % 2 else -22)) + w16(o + 0x46, sy) + w16(0x0201327A, 776) + ['tap B', 'run 10']
                if k == 2: L += w16(o + 0x34, 1)
        x = am.run(L + ['run 60', 'watch', 'peek 0201328C 4']); k = J(x)[-1]['kills']
        xp = int.from_bytes(bytes.fromhex([l for l in x.splitlines() if l.startswith('0201328C')][-1].split(':')[1].replace(' ', '')), 'little') - d.u32(0x0201328C)
        return aq, (xp, sum(n * H(T + 0x24 * i + 0x10) for i, n in enumerate(k)), sum(n * (H(T + 0x24 * i + 0x10) * 0x133 >> 8) for i, n in enumerate(k)), [i for i, n in enumerate(k) if n])
    rs = [(a, q) for a in range(12) for q in range(len(R.RS[a])) if any(e[3] == 1 for e in R.entities(R.RS[a][q]))]; bad = n = 0; kinds = set()
    with ThreadPoolExecutor(8) as ex:
        for aq, r in ex.map(one, rs):
            if not r: continue
            n += 1; kinds |= set(r[3])
            if r[0] not in r[1:3]: bad += 1; print('FAIL room', aq, 'EXP', r)
    print('kills: %d rooms, %d kinds of enemy, %d differ' % (n, len(kinds), bad)); return bad or n < 100

SET = ((47, 0, None, 1, 2, 4), (320, 0, None, 3, 6, 4), (320, 1, None, 3, 6, 4), (47, 0, 0x28, 6, 2, 4), (47, 0, 0x27, 200, 3, 8), (47, 0, None, 200, 3, 8))   # luck, owned, ring, rarities
def odds():
    e = 1; f = W + '/t/od'; d = setup(0, 3, f); o = [o for o, i in foes(d) if i == e][0]; sx, sy = d.s16(0x2000526), d.s16(0x200052A); row = T + 0x24 * e
    ty, ix = B(row + 0x17), B(row + 0x18) - 1; sa = (0x0201331C, 0x02013354, 0x0201336E)[ty] + (ix >> 1); hi = ix & 1; D1, D2, m = 0x020133B0 + (e >> 3), 0x020133C0 + (e >> 3), 1 << (e & 7); x0 = d.u32(0x0201328C)
    def job(c):
        lck, own, acc, rs, r1, r2 = SET[c[0]]; rnd = random.Random(c[0] * 100 + c[1]); L = []; r = [0, 0, 0, 0, 0]
        for k in range(60):
            L += ['load %s.st' % f] + ['rpoke %08X %02X' % (row + x, v) for x, v in ((0x12, rs), (0x15, r1), (0x16, r2))] + ['poke %08X %02X' % (sa, own * 16 if hi else own), 'poke %08X 00' % D1, 'poke %08X 00' % D2] + w16(0x02013288, lck)
            if acc is not None: L += ['poke 0201326D %02X' % acc]
            L += ['run 3'] + w16(o + 0x42, sx - 22) + w16(o + 0x46, sy) + w16(o + 0x34, 1) + ['poke %08X %02X' % (0x02000008 + b, rnd.randrange(256)) for b in range(4)] + ['tap B', 'run 100', 'peek 0201328C 4', 'peek 020131F8 2'] + ['peek %08X 1' % x for x in (sa, D1, D2)]
        v = [bytes.fromhex(l.split(':')[1].replace(' ', '')) for l in am.run(L).split('\n') if l[:2] == '02' and ':' in l]
        for k in range(0, len(v), 5):
            if int.from_bytes(v[k], 'little') == x0: continue
            n = v[k + 2][0]; r[0] += 1; r[1] += (n >> 4 if hi else n & 15) > own; r[2] += bool(v[k + 3][0] & m); r[3] += bool(v[k + 4][0] & m); r[4] = max(r[4], int.from_bytes(v[k + 1], 'little'))
        return r
    with ThreadPoolExecutor(10) as ex: rs = list(ex.map(job, [(i, j) for i in range(len(SET)) for j in range(8)]))
    bad = 0
    for i, (lck, own, acc, rar, r1, r2) in enumerate(SET):
        g = rs[i * 8:i * 8 + 8]; n, a, b, c = (sum(r[k] for r in g) for k in range(4)); L = max(r[4] for r in g) >> 4
        ps = ((3 if own else 6) + (8 if acc == 0x28 else 0)) / max(16, rar * 8 + 32 - L); nn = 8 if acc == 0x27 else 4; w2 = (0x60 if acc == 0x27 else 0x40) / 256
        want = [ps, (1 - ps) * (1 - w2) * nn / max(16, r1 * 4 + 16 - L), (1 - ps) * w2 * nn / max(16, r2 * 4 + 16 - L)]; z = [(k / n - p) / math.sqrt(p * (1 - p) / n) for k, p in zip((a, b, c), want)]
        bad += sum(abs(x) > 3 for x in z); print('luck %d owned %d ring %s: %d kills; ' % (lck, own, acc, n) + '; '.join('%s %.1f%% for %.1f%%' % (t, 100 * k / n, 100 * p) for t, k, p in zip(('soul', 'item 1', 'item 2'), (a, b, c), want)))
    print('odds: %d of %d rates beyond 3 standard errors' % (bad, 3 * len(SET))); return bad

def save():
    e = 1; f, g, h = (W + '/t/' + n for n in ('ws', 'ws.a', 'ws.b')); d = setup(0, 3, f); o = [o for o, i in foes(d) if i == e][0]; sx, sy = d.s16(0x2000526), d.s16(0x200052A); row = T + 0x24 * e; bad = 0
    ty, ix = B(row + 0x17), B(row + 0x18); soul = 200 + 64 * ty + ix
    def ck(what, ok, more=''):
        nonlocal bad
        if not ok: bad += 1
        print('PASS' if ok else 'FAIL', what, '' if ok else more)
    hit = w16(o + 0x42, sx - 22) + w16(o + 0x46, sy) + w16(o + 0x34, 1) + ['tap B', 'run 100']
    r = J(am.run(['wload /nonexistent', 'load %s.st' % f, 'target %d %d' % (e, soul), 'run 3', 'watch', 'rpoke %08X C8' % (row + 0x12)] + hit + ['watch', 'wsave ' + g]))
    ck('tracked, no kills yet', r[0]['t'] == [e, soul, 0, 0, -1] or r[0]['t'][:3] == [e, soul, 0] and r[0]['t'][4] == -1, r[0]['t']); ck('a kill without the soul', r[1]['t'][2] == 1 and r[1]['t'][4] == -1 and r[1]['kills'][e] == 1 and r[1]['last'][0] == e, r[1]['t'])
    s = J(am.run(['wload ' + g, 'load %s.st' % f, 'run 3', 'watch', 'wsave ' + h])); ck('the same after a new start', s[0]['t'] == r[1]['t'] and s[0]['kills'] == r[1]['kills'], (s[0]['t'], r[1]['t'])); ck('the same file', open(g, 'rb').read() == open(h, 'rb').read())
    got = None
    for seed in range(24):                                            # rarity 1 and the Soul Eater Ring: the soul comes three times in ten, owned or not
        v = J(am.run(['wload ' + g, 'load %s.st' % f, 'rpoke %08X 01' % (row + 0x12), 'poke 0201326D 28', 'run 3'] + ['poke %08X %02X' % (0x02000008 + b, seed * 37 + b * 91 & 255) for b in range(4)] + hit + ['watch']))[-1]
        if v['t'][4] >= 0: got = v['t']; break
    ck('the soul came: got one after 2 kills', got and got[2] == 2 and got[4] == 2, got)
    b = open(g, 'rb').read()
    for n in (0, 3, 100, len(b) // 2, len(b) - 1): open(h, 'wb').write(b[:n]); x = am.run(['wload ' + h, 'load %s.st' % f, 'run 3', 'watch']); ck('cut at %d refused' % n, sum(J(x)[-1]['kills']) == 0, x[:80])
    for x in (g, h, f + '.st', f + '.bin'): os.remove(x)
    return bad
if __name__ == '__main__': sys.exit(bool({'kills': kills, 'odds': odds, 'save': save}[sys.argv[1]]()))
