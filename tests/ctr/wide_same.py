"""wide_same.py [every] - the 3DS's wide picture (ctr/widefast.inc on ctr/gbacore3ds.c) against Android's (aoswide.c on gbacore.c), whole pictures, in the castle's rooms with Soma walking
and jumping about, in menus and through doors, at the 3DS's widths. every: one room in so many (default 3; 1 = all 343). Run tests/ctr/build_host.sh first. A minute or so, 8 at a time."""
import os, re, sys, shutil, subprocess, tempfile
from concurrent.futures import ThreadPoolExecutor
sys.path.insert(0, os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
import am, rooms
W = am.W; NEW = W + '/ctr/host/drive3ds'; OLD = am.DRIVE; OUT = W + '/ctr/wide_same'; shutil.rmtree(OUT, ignore_errors=True); os.makedirs(OUT)
MOVES = ['R', 'RA', 'R', 'L', 'LA', 'L', 'L', 'RAB', 'D', 'LA', 'RB', '']; HP = ['poke 0201327A E7', 'poke 0201327B 03', 'poke 0201327C E7', 'poke 0201327D 03']
def drive(exe, lines, d):
    os.makedirs(d); open(d + '/s.txt', 'w').write('\n'.join(l.replace('@', d + '/') for l in lines) + '\n')
    r = subprocess.run([exe, am.ROM, d + '/s.txt', d], capture_output=True, text=True, errors='replace')
    if r.returncode: raise SystemExit('driver %s %d: %s' % (exe, r.returncode, r.stderr[-500:]))
    return r.stdout
def ppm(p):
    b = open(p, 'rb').read(); h = b.split(b' 255\n', 1); _, w, hh = h[0].split(); return int(w), int(hh), h[1]
def one(job):
    tag, lines, n = job; d = tempfile.mkdtemp(prefix='ws_', dir=OUT); a, b = drive(OLD, lines, d + '/old'), drive(NEW, lines, d + '/new'); bad = []; wide = 0
    if a != b: bad.append((tag, 'memory', a.strip()[-60:], b.strip()[-60:]))
    for k in range(n):
        wo, _, po = ppm('%s/old/%d.ppm' % (d, k)); wn, _, pn = ppm('%s/new/%d.ppm' % (d, k)); wide += wo > 240
        if wo != wn: bad.append((tag, k, 'width', wo, wn)); continue
        if po != pn:
            i = [j // 3 for j in range(0, len(po), 3) if po[j:j + 3] != pn[j:j + 3]]; bad.append((tag, k, 'w%d' % wo, len(i), 'pixels, first at', i[0] % wo, i[0] // wo, 'columns', min(j % wo for j in i), max(j % wo for j in i)))
            for s in ('old', 'new'): am.png('%s/%s/%d.ppm' % (d, s, k), 2).save('%s/%s_%d_%s.png' % (OUT, tag.replace('/', '_'), k, s))
    shutil.rmtree(d); return n, wide, bad
def jobs(every):
    J = []; todo = [(a, q) for a, l in enumerate(rooms.RS) for q in range(len(l))]
    for i, (a, q) in enumerate(todo):
        if i % every: continue
        w = (266, 284, 320)[i // every % 3]; L = rooms.enter(a, q, settle=20)[:-1] + HP + ['wide %d' % w, 'run 40']
        for k in range(12): L += HP + ['run %d %s' % (9 + (k * 5 + q) % 7, MOVES[(k + q) % 12]), 'shot @%d.ppm' % k]
        J.append(('%d/%d' % (a, q), L + ['ramhash x'], 12))
    for st in ('2725', '3131', '4873', '29209', '34901', '26810', '15689', '7188'):
        for w in (266, 284, 320):
            L = ['load %s/st/%s.st' % (W, st), 'wide %d' % w, 'run 20']; k = 0
            for b, n in (('', 10), ('T', 4), ('', 20), ('T', 30), ('', 60), ('A', 20), ('B', 13), ('RB', 9), ('L', 40), ('LA', 17), ('E', 4), ('', 40), ('E', 60), ('R', 50), ('RA', 31), ('U', 3), ('UB', 7), ('W', 9), ('L', 77), ('L', 60), ('R', 33), ('R', 90)):
                L += ['run %d %s' % (n, b), 'shot @%d.ppm' % k]; k += 1
            J.append(('st%s_%d' % (st, w), L + ['ramhash x'], k))
    L = ['load %s/st/2725.st' % W, 'wide 284', 'run 60 L']
    for k in range(90): L += ['run 3 L' if k < 45 else 'run 3 R', 'shot @%d.ppm' % k]
    J.append(('doors', L + ['ramhash x'], 90))
    for w in (266, 284, 320):                                             # a new game from the title on: names, the opening's boxes of text (windows), its first fight
        for part in range(3):                                             # the same way each time, looked at a third at a time
            L = ['wide %d' % w, 'run 200']; k = 0
            for i in range(110):
                L += ['run 20 %s' % ('T' if i % 3 == 0 else 'A' if i % 3 == 1 else '')] + (['shot @%d.ppm' % k] if i % 3 == part else []) + ['run %d' % (27 + i % 5)]; k += i % 3 == part
            J.append(('new%d_%d' % (part, w), L + ['ramhash x'], k))
    return J
if __name__ == '__main__':
    J = jobs(int(sys.argv[1]) if len(sys.argv) > 1 else 3); n = w = 0; bad = []
    with ThreadPoolExecutor(8) as ex:
        for a, b, c in ex.map(one, J): n += a; w += b; bad += c
    for b in bad[:40]: print(*b)
    print('runs', len(J), 'pictures', n, 'wide', w, 'that differ', len(bad)); sys.exit(bool(bad) or not w)
