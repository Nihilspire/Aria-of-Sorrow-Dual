"""planes_same.py [every] - LOOKS' cut-outs on the 3DS (ctr/wideplanes.inc): stacked on top of each other again they must be the wide picture to the pixel, in the same rooms, menus and
doors as wide_same.py, and leave no hole. A second run with water and shine on (which does change the picture) only has to leave no hole. Run tests/ctr/build_host.sh first."""
import os, re, sys, shutil, subprocess, tempfile
from concurrent.futures import ThreadPoolExecutor
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import wide_same as ws, am
OUT = ws.W + '/ctr/planes_same'; shutil.rmtree(OUT, ignore_errors=True); os.makedirs(OUT)
def drive(lines, d, planes):
    os.makedirs(d); open(d + '/s.txt', 'w').write('\n'.join(l.replace('@', d + '/') for l in lines) + '\ndump %s/m.bin\n' % d); env = dict(os.environ); env['PLANES'] = str(planes)
    r = subprocess.run([ws.NEW, am.ROM, d + '/s.txt', d], capture_output=True, text=True, errors='replace', env=env)
    if r.returncode: raise SystemExit('driver %d: %s' % (r.returncode, r.stderr[-500:]))
    m = re.search(r'planes (\d+) holes (\d+)', r.stderr); return r.stdout, (int(m[1]), int(m[2])) if m else (0, 0)
def one(job):
    tag, lines, n = job; d = tempfile.mkdtemp(prefix='ps_', dir=OUT); bad = []
    (a, _), (b, pb), (c, pc) = (drive(lines, '%s/%d' % (d, k), k) for k in (0, 1, 3))
    if a != b: bad.append((tag, 'memory or picture', a[-90:], b[-90:]))              # ramhash takes in the picture too, which water changes: there the memory is held together by itself
    if len({open('%s/%d/m.bin' % (d, k), 'rb').read() for k in (0, 1, 3)}) != 1: bad.append((tag, 'memory'))
    if pb[1]: bad.append((tag, 'holes', pb[1]))
    if pc[1]: bad.append((tag, 'holes with water', pc[1]))
    for k in range(n):
        w, _, x = ws.ppm('%s/0/%d.ppm' % (d, k)); w2, _, y = ws.ppm('%s/1/%d.ppm' % (d, k))
        if w != w2: bad.append((tag, k, 'width', w, w2)); continue
        if x != y:
            i = [j // 3 for j in range(0, len(x), 3) if x[j:j + 3] != y[j:j + 3]]; bad.append((tag, k, 'w%d' % w, len(i), 'pixels, first at', i[0] % w, i[0] // w, 'columns', min(j % w for j in i), max(j % w for j in i)))
            for s in '01': am.png('%s/%s/%d.ppm' % (d, s, k), 2).save('%s/%s_%d_%s.png' % (OUT, tag.replace('/', '_'), k, s))
    shutil.rmtree(d); return n, pb[0], bad
if __name__ == '__main__':
    J = ws.jobs(int(sys.argv[1]) if len(sys.argv) > 1 else 3); n = p = 0; bad = []
    with ThreadPoolExecutor(8) as ex:
        for a, b, c in ex.map(one, J): n += a; p += b; bad += c
    for b in bad[:40]: print(*b)
    print('runs', len(J), 'pictures', n, 'frames in cut-outs', p, 'wrong', len(bad)); sys.exit(bool(bad) or not p)
