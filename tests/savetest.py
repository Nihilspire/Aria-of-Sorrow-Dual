"""savetest.py - loading a state, leaving, a reset or HOME must never cost the player the game's own save (game.sav), whenever it comes (0.7; after Circle
of the Moon Dual's). DRIVE= tries another driver; it fails on 0.6's core.
mGBA writes a changed save out 15 frames after the game's last write. A state loaded inside that time left the write waiting: what got written then was the
save inside the state, or what the game had just saved was dropped. The player's save here is 2725 (its state stands on the save point), the slot is another
player's (18052)."""
import os, re, shutil, subprocess, sys, tempfile
from concurrent.futures import ThreadPoolExecutor
import am
DRIVE = os.environ.get('DRIVE') or am.DRIVE; W = tempfile.mkdtemp(prefix='savet_', dir=am.W); rd = lambda p: open(p, 'rb').read()
SLOT, WRITER = am.W + '/st/18052.st', am.W + '/st/2725.st'; real, other = (rd(am.W + '/saves/%s.sav' % n)[:0x8000] for n in ('2725', '18052')); bad = []; n = 0
KEYS = [(12, 'U'), (60, ''), (6, 'A'), (400, '')]; START = ['load ' + WRITER, 'run 45']; LOAD = ['load ' + SLOT, 'run 600']            # Up, then Yes
AGAIN = ['run 200', 'run 90 L', 'run 80', 'run 120 R', 'run 80', 'poke 02000524 00', 'poke 02000525 00', 'poke 02000526 6F', 'run 60']     # it saves once a visit: out by the left door, back, and onto the point
def check(ok, what):
    global n; n += 1
    if not ok: bad.append(what); print('FAIL', what)
def go(j):
    """Runs a script on its own copy of the save. Its game.sav afterwards, what it printed, the files it wrote."""
    name, lines, sav = (j + (real,))[:3]; d = W + '/' + name; os.makedirs(d); open(d + '/game.sav', 'wb').write(sav); open(d + '/s.txt', 'w').write('\n'.join(lines).replace('@', d) + '\n')
    r = subprocess.run([DRIVE, am.ROM, d + '/s.txt', d], cwd=d, capture_output=True, text=True, errors='replace'); assert r.returncode == 0, r.stderr[-300:]
    s = rd(d + '/game.sav')[:0x8000]; x = {f: rd(d + '/' + f) for f in os.listdir(d) if f[-4:] in ('.bin', '.log', '.sta')}; shutil.rmtree(d); return s, r.stdout, x
def many(jobs):
    with ThreadPoolExecutor(8) as ex: return list(ex.map(go, jobs))
def writes(lines, more):
    """the frames, counted from the end of `lines`, in which the game writes to its save during `more`"""
    o = go(('trace', lines + ['lag', 'trace E000000 E010000 9999999 @/w.log'] + more + ['trace off'])); t0 = int(re.findall(r'^frame (\d+)', o[1], re.M)[-1])
    return sorted({int(l.split()[0]) - t0 for l in o[2]['w.log'].decode().splitlines()})
def route(upto):
    L, t = [], 0
    for f, b in KEYS + [(10 ** 6, '')]:
        f = min(f, upto - t)
        if f <= 0: break
        L.append('run %d %s' % (f, b)); t += f
    return L
def whose(s): return {real: 'the old save is', other: "the slot's save is"}.get(s, 'something else is')
try:
    assert real in rd(WRITER) and other in rd(SLOT) and real != other, 'the test states hold other saves than expected'
    # 1: a slot loaded N frames after the ROM, as the launcher and a quick load at the start do
    check(not writes([], ['run 700']), 'starting up, the game writes nothing'); N = [0, 1, 5, 15, 30, 120, 600]
    for f, (s, o, x) in zip(N, many([('b%d' % f, (['run %d' % f] if f else []) + LOAD) for f in N])):
        check('load 1' in o, 'boot + %d: the slot loads' % f); check(s == real, 'boot + %d: %s there' % (f, whose(s)))
    want = go(('want', ['load ' + SLOT, 'dump @/a.bin']))[2]['a.bin']
    check(go(('m', ['run 300', 'load ' + SLOT, 'dump @/a.bin']))[2]['a.bin'] == want, "the game is exactly the slot's after a load")
    # 2: the game saves, then a state is loaded, the app is left by Quit or HOME, or the game reset: what it saved must be there
    w = writes(START, route(500)); check(w, 'the save point saves')
    if w:
        print('at the save point the game writes in frames', w[0], 'to', w[-1]); first = START + route(w[-1] + 120); saved = go(('saved', first))[0]
        check(saved not in (real, other), 'and its save changes')
        T = sorted({w[0] - 2, w[0]} | {w[-1] + k for k in (1, 2, 4, 8, 13, 14, 15, 16, 17, 20, 30, 60, 120)})
        def after(tag, before, tail, old, new, what, W=w):
            """The save made, then `tail` at moments round its last write. The player's file must be `old` until the game has written, `new` from then on. Returns the runs."""
            R = many([('%s%d' % (tag, t), before + route(t + W[0] - w[0]) + tail) for t in T])
            for t, (s, o, x) in zip(T, R): check(s == (old if t <= w[0] else new), '%s %+d frames from the write: %s there' % (what, t - w[-1], whose(s)))
            return R
        check(go(('sk', START + route(w[-1] + 3) + ['load ' + SLOT, 'dump @/a.bin']))[2]['a.bin'] == want, "right after a save too, the game is exactly the slot's")
        after('k', START, LOAD, real, saved, 'a slot loaded'); after('q', START, ['quit'], real, saved, 'left'); after('z', START, ['reset', 'run 600'], real, saved, 'reset')
        H = after('h', START, ['home @/auto.sta'], real, saved, 'HOME, and the app closed')
        # back in with Continue, then a slot: the save must still be the player's newest
        for t, (s, o, x) in zip(T, H):
            open(W + '/a%d.st' % t, 'wb').write(x['auto.sta'])
        for t, (s, o, x) in zip(T, many([('c%d' % t, ['load %s/a%d.st' % (W, t), 'run 100'] + LOAD, H[i][0]) for i, t in enumerate(T)])):
            check(s == (real if t <= w[0] else saved), 'HOME, closed, Continue, a slot loaded %+d frames from the write: %s there' % (t - w[-1], whose(s)))
        # a second save, later (the clock in it has moved on), and a state taken while the first was still being written must not bring the first one back
        again = START + route(w[-1] + 3) + ['save @/mid.sta'] + AGAIN; w2 = writes(again, route(500))
        check(w2, 'the save point saves again')
        if w2:
            twice = go(('twice', again + route(w2[-1] + 120)))[0]; check(twice not in (saved, real), 'and its save changes again')
            after('r', again, LOAD, saved, twice, 'saved twice, a slot loaded', w2); after('p', again, ['quit'], saved, twice, 'saved twice, left', w2)
            after('y', again, ['load @/mid.sta', 'run 600'], saved, twice, 'saved twice, a state from the first save loaded', w2)
        # REWIND over the save: the save stays made
        for k in (3, 12, 40): s = go(('rw%d' % k, ['rw 1 64'] + START + route(w[-1] + k) + ['back 60', 'run 60', 'quit']))[0]; check(s == saved, 'rewound %d frames after the write: %s there' % (k, whose(s)))
    # 3: a load that fails changes nothing
    s, o, x = go(('bad', ['run 10', 'load ' + am.W + '/saves/2725.sav', 'run 600'])); check('load 0' in o and s == real, 'a file that is no state is refused, and the save stays')
finally: shutil.rmtree(W)
print('savetest', n, 'checks', 'PASS' if not bad else '%d FAILED' % len(bad)); sys.exit(bool(bad))
