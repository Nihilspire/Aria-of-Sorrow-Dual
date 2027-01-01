"""core_same.py - is the 3DS core's quick way through the sound mixer and the block copies (armfast.c, dmafast.c) exactly mGBA's own?

  python3 tests/ctr/core_same.py [frames, 300]

Plays every state in $AOS_WORK/st, the opening and rooms from tests/rooms.py twice, with and without it, with buttons pressed, and compares whole save states
(memory, registers, clocks, sound and picture hardware) many times on the way. Needs build_host.sh. "core 0" in a script turns it off."""
import sys, os, glob, hashlib, subprocess, tempfile, random
from concurrent.futures import ThreadPoolExecutor
sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '..'))
import am, rooms
D = os.environ.get('DRV', am.W + '/ctr/host/drive3ds'); N = int(sys.argv[1]) if len(sys.argv) > 1 else 300; random.seed(5)
todo = [(os.path.basename(s), ['load ' + s]) for s in sorted(glob.glob(am.W + '/st/*.st'))] + [('opening', []), ('opening, played', ['run 1200', 'run 5 T', 'run 300', 'run 5 T', 'run 300', 'run 5 A'])]
al = [(a, q) for a, l in enumerate(rooms.RS) for q in range(len(l))]
todo += [('room %d/%d' % t, rooms.enter(*t, settle=5)[:-1]) for t in random.sample(al, 40)]
KEYS = ['', 'R', 'L', 'RA', 'LB', 'D', 'A', 'B', 'U']

def one(t):
    name, start = t; r = []; rnd = random.Random(name); walk = [rnd.choice(KEYS) for _ in range(12)]
    for core in (3, 0):
        for oc in (1, 0):
            d = tempfile.mkdtemp(dir=am.W + '/ctr'); L = ['core %d' % core, 'oc %d' % oc] + start
            for i, k in enumerate(walk): L += ['run %d %s' % (max(1, N // 12 + i % 3), k), 'save %s/%02d.st' % (d, i)]
            open(d + '/c.txt', 'w').write('\n'.join(L) + '\n'); subprocess.run([D, am.ROM, d + '/c.txt', d], capture_output=True)
            r.append([hashlib.md5(open(f, 'rb').read()).hexdigest() for f in sorted(glob.glob(d + '/*.st'))]); subprocess.run(['rm', '-r', d])
    bad = [(oc, i) for oc in (0, 1) for i in range(12) if len(r[oc]) != 12 or len(r[2 + oc]) != 12 or r[oc][i] != r[2 + oc][i]]
    return name, bad

n = 0
with ThreadPoolExecutor(8) as ex:
    for name, bad in ex.map(one, todo):
        if bad: n += 1; print('DIFFERS', name, 'first at %s of 12, %s' % (bad[0][1], 'real speed' if bad[0][0] else 'no slowdown'))
print('%d runs of %d frames, twice at each speed, 12 whole states compared in each: %d differ' % (len(todo), N, n)); sys.exit(n > 0)
