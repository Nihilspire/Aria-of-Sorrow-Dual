"""wide_names.py - an enemy's name and an item's keep to the picture's bottom corners (0.4). They are boxes on the HUD's layer; before, they slid by up to
22 px where the wide view stops at a room's end. Hits or beats an enemy in the middle of two-screen rooms, walks to each end while the name
is up, and compares the box's inside (opaque) in every picture (a second item on the way: by the box's width). A one-screen room's item too, over the stone border."""
import os, re, sys
from concurrent.futures import ThreadPoolExecutor
from PIL import Image
import am, rooms as R, watch as X
W = am.W; T = W + '/t'; w16 = X.w16; HP = ['poke 0201327A E7', 'poke 0201327B 03']
def cells(N): return [tx for tx in range(30) if N.u16(0x0600E000 + (19 * 32 + tx) * 2)]
def look(ppm, v, kind):
    im = Image.open(ppm).convert('RGB'); n = len(v) * 8; x = im.width - n if kind == 'enemy' else 0
    return im.width, im.crop((x + 14, 145, x + n - 14, 154)).tobytes()
def scout(c):
    a, q, x, y = c; f = '%s/nq_%d_%d_%d_%d' % (T, a, q, x, y)
    o = am.run(['wide 284'] + R.enter(a, q, pos=(x, y), settle=40) + HP + ['run 3', 'dump %s.bin' % f, 'save %s.st' % f, 'wcheck x'])
    D = am.Dump(f + '.bin'); os.remove(f + '.bin'); fo = X.foes(D); s = int(re.search(r' s (-?\d+)', o)[1])
    return (f, D.s16(0x2000526), D.s16(0x200052A), fo[0]) if (D.u8(0x2000064), D.u8(0x200009E), D.u8(0x200009F)) == (1, a, q) and fo and not s else None
def walk(c):
    (f, sx, sy, (o, e)), kind, seed, d = c; row = X.T + 0x24 * e; n = '%s_%s%d%s' % (f, kind, seed, d)
    L = ['wide 284', 'load %s.st' % f] + ['rpoke %08X %02X' % (row + x, v) for x, v in ((0x12, 200), (0x15, 1), (0x16, 1))] + ['poke 0201326D 27'] + w16(0x02013288, 320) + ['tap R', 'run 3']
    L += w16(o + 0x42, sx + 20) + w16(o + 0x46, sy) + (w16(o + 0x34, 1) if kind == 'item' else []) + ['poke %08X %02X' % (0x02000008 + b, seed * 37 + b * 91 & 255) for b in range(4)] + ['tap B', 'run 16'] + (['run 26 R', 'run 6'] if kind == 'item' else [])
    for k in range(9): L += HP + ['run 12 ' + d, 'shot %s_%d.ppm' % (n, k), 'dump %s_%d.bin' % (n, k), 'wcheck x']       # the picture first: wcheck puts the names back by the room
    x = am.run(L).split('wcheck x')[1:]; out = []
    for k, b in enumerate(x):
        p = '%s_%d' % (n, k); N = am.Dump(p + '.bin'); v = cells(N)
        if v and len(v) < 30 and N.u8(0x2000064) == 1 and (v[-1] == 29 if kind == 'enemy' else v[0] == 0): out.append((int(re.search(r' s (-?\d+)', b)[1]), len(v)) + look(p + '.ppm', v, kind))
        os.remove(p + '.bin'); os.remove(p + '.ppm')
    return kind, out
def narrow():                                                       # 0/11: a pickup in a room 256 px wide
    n = T + '/nnarrow'; am.run(['wide 284'] + R.enter(0, 11, pos=(48, 144))[:-1] + ['run 50', 'shot %s.ppm' % n, 'wide 0', 'run 2', 'shot %s0.ppm' % n, 'dump %s.bin' % n])
    v = cells(am.Dump(n + '.bin')); w, a = look(n + '.ppm', v, 'item'); w0, b = look(n + '0.ppm', v, 'item'); return w == 284 and w0 == 240 and v and a == b
if __name__ == '__main__':
    cs = sorted({(a, q, e[0], e[1]) for a in range(12) for q in range(len(R.RS[a])) for l in [R.layers(R.RS[a][q])[0]] if l and l['cw'] == 512 for e in R.entities(R.RS[a][q]) if e[3] == 1 and e[1] >= 40 and abs(e[0] - 256) < 60})[:16]
    with ThreadPoolExecutor(6) as ex:
        ok = [x for x in ex.map(scout, cs) if x][:6]
        res = list(ex.map(walk, [(x, k, s, d) for x in ok for k in ('enemy', 'item') for s in ((3,) if k == 'enemy' else (1, 2, 4)) for d in 'LR']))
    for f, *_ in ok: os.remove(f + '.st')
    bad = 0
    for k in ('enemy', 'item'):
        g = [o for kk, o in res if kk == k and o]; s = [x[0] for o in g for x in o]; moved = sum(len({x[1:] for x in o}) > len({x[1] for x in o}) for o in g); far = [x for x in s if x <= -20]; mid = [x for x in s if abs(x) < 3]
        good = g and far and mid and not moved and all(x[2] == 284 for o in g for x in o); bad += not good
        print('%s names: %d walks, %d pictures, %d at a right end, %d mid-room, moved in %d %s' % (k, len(g), len(s), len(far), len(mid), moved, 'ok' if good else 'FAILED'))
    nr = narrow(); bad += not nr; print('names', 'PASS' if not bad else 'FAILED', '' if nr else 'narrow room'); sys.exit(bool(bad))
