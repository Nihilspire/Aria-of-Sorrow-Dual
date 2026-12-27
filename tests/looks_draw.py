"""looks_draw.py outdir WxH light depth [stretch|integer|context|fx|water|tilt|low|movie|lcd|crt|crtflat] a.look ... - the pictures LookRenderer makes: its own Java runs on the desktop against a GL that writes the calls down
(looks/mkstub.py, LookRun.java), and headless Chromium runs them again in WebGL (looks/replay.html). Pictures hold game art: ~/aos-work or Renders only.
looks_draw.py test - what must hold: both looks off, the picture is the game's to the bit; the HUD and what isn't a room stay as they are with them on; no GL error; a fade stays dark.
looks_draw.py test3 - 0.6: the same with souls, water and both 3D cameras on; each thing that can happen in a frame shows, near where it happened, and is gone again; a camera shows another picture than the flat one,
and its black is no more than a little."""
import base64, os, subprocess, sys, tempfile
import numpy as np
from PIL import Image
import io, am
H = os.path.dirname(os.path.abspath(__file__)); SRC = H + '/../app/src/com/jack/aosdual/'
NUDGE = float(os.environ.get('NUDGE', 0))
def near(o):
    """Look3D.java; with NUDGE every read at a pixel's middle is that many 1/256 of a pixel beside it: phones' graphics chips blend a trace of the next pixel in, this PC's doesn't (0.20: marks one step apart were lost there)"""
    s = open(SRC + 'Look3D.java', encoding='utf-8').read(); k = '(floor(c) + .5) / uS.xy'; assert s.count(k) >= 2; os.makedirs(o + '/near'); f = o + '/near/Look3D.java'
    open(f, 'w', encoding='utf-8').write(s.replace(k, '(floor(c) + .5 + (%.7f)) / uS.xy' % (NUDGE / 256))); return f
def build():
    o = tempfile.mkdtemp(prefix='looks_', dir=am.W); subprocess.run([sys.executable, H + '/looks/mkstub.py', o + '/src'], check=True)
    fs = [os.path.join(d, f) for d, _, l in os.walk(o + '/src') for f in l] + [SRC + 'LookRenderer.java', near(o), SRC + 'LookFx.java', SRC + 'FrameQueue.java', H + '/looks/LookRun.java']
    subprocess.run(['javac', '-nowarn', '-d', o + '/c'] + fs, check=True); return o
def shot(pg):
    s = pg.evaluate('grab()'); assert len(s) > 1000, 'no picture: %r, canvas %s, errors %s' % (s[:40], pg.evaluate('[cv.width, cv.height]'), pg.evaluate('errs')); return s
def draw(files, size=(1920, 1080), light=1, depth=1, opts=(), settle=60, o=None):
    """[(name, picture)] of the files, and the GL errors"""
    from playwright.sync_api import sync_playwright
    o = o or build(); log = o + '/calls%d.jsonl' % os.getpid(); out = []
    subprocess.run(['java', '-cp', o + '/c', 'com.jack.aosdual.LookRun', log, '%dx%d' % size, str(light), str(depth), str(settle), *opts, *files], check=True, stdout=subprocess.DEVNULL)
    with sync_playwright() as p:
        b = p.chromium.launch(args=['--use-gl=angle', '--use-angle=swiftshader', '--enable-webgl', '--ignore-gpu-blocklist', '--enable-unsafe-swiftshader']); pg = b.new_page(); pg.goto('file://' + H + '/looks/replay.html')
        assert pg.evaluate('([w, h]) => init(w, h)', list(size)), 'no WebGL'; buf = []
        for l in open(log):
            buf.append(l)
            if l.startswith('["SHOT"'): n = pg.evaluate('l => feed(l)', buf); buf = []; out.append((n, Image.open(io.BytesIO(base64.b64decode(shot(pg)))).convert('RGB')))
        errs = pg.evaluate('errs'); b.close()
    os.remove(log); return out, errs
def look(f):
    """its pictures and its header (native/gbacore.h gba_look)"""
    b = open(f, 'rb').read(); t = np.frombuffer(b, '<i4', 128); n = 3 if t[8] else 1; return np.frombuffer(b, np.uint8, n * 160 * t[1] * 4, 512).reshape(n, 160, t[1], 4), t
def test():
    import rooms; d = tempfile.mkdtemp(prefix='lookt_', dir=am.W); bad = []; st = am.W + '/st/2725.st'
    am.run(['wide 284', 'look 1', 'load ' + st, 'run 60', 'lookshot %s/room.look' % d] + rooms.enter(0, 2) + ['lookshot %s/two.look' % d, 'tap T', 'run 60', 'lookshot %s/menu.look' % d])
    fs = [d + '/%s.look' % n for n in ('room', 'two', 'menu')]; o = build()
    v, t = look(fs[0]); f = bytearray(open(fs[0], 'rb').read()); a = np.frombuffer(f, np.uint8, v.size).reshape(v.shape).copy(); a[..., :3] //= 6; open(d + '/fade.look', 'wb').write(bytes(f[:512]) + a.tobytes() + bytes(f[512 + v.size:]))
    def same(n, im, f, only=None):
        v, t = look(f); p = t[2]; w = v.shape[2]; g = v[0, :, p:w - p]; W = g.shape[1]; sx = im.shape[1] // W; m = im[sx // 2::sx, sx // 2::sx]; e = np.abs(m.astype(int) - g[..., :3]).max(2) > 0
        if only: e &= (g[..., 3] >> 5) == 6
        print(n, 'room' if t[8] else 'not a room', 'pixels that differ', int(e.sum())); bad.append(e.sum())
    for f, n in zip(fs, ('room', 'two', 'menu')):
        v, t = look(f); W = int(v.shape[2] - 2 * t[2]); size = (W * 3, 480)
        r, e = draw([f], size, 0, 0, o=o); same('off ' + n, np.array(r[0][1]), f); bad += e
        r, e = draw([f], size, 1, 1, o=o); same('on, HUD ' + n, np.array(r[0][1]), f, only=bool(t[8])); bad += e
        if t[8]: c = np.array(r[0][1]).astype(int); g = np.repeat(np.repeat(v[0, :, t[2]:t[2] + W, :3], 3, 0), 3, 1); print('  lit: mean', c.mean().round(1), 'was', g.mean().round(1)); bad.append(np.abs(c - g).mean() < 3)
    r, e = draw([fs[0], d + '/fade.look', fs[2], fs[1]], (852, 480), 1, 1, ('context',), 5, o); m = [np.array(i).mean() for _, i in r]; print('room, its fade, menu, room again in new contexts: mean', [round(x, 1) for x in m]); bad += e + [m[1] > m[0] * .45]
    r, e = draw([fs[0], fs[2], fs[1]], (1240, 1080), 1, 1, ('integer',), 5, o); bad += e; print('errors', [x for x in bad if isinstance(x, str)])
    import shutil; shutil.rmtree(o); shutil.rmtree(d); return any(bool(x) for x in bad)
def _job(j): return draw(*j)
def test3():
    import rooms, shutil, multiprocessing as mp; d = tempfile.mkdtemp(prefix='lookt_', dir=am.W); bad = []; o = build(); ALL = ('fx', 'water')
    am.run(['wide 284', 'look 2', 'load ' + am.W + '/st/2725.st', 'run 60', 'lookshot %s/room.look' % d, 'tap T', 'run 60', 'lookshot %s/menu.look' % d])
    am.run(rooms.enter(7, 1) + ['wide 284', 'look 2', 'run 60', 'lookshot %s/water.look' % d]); am.run(rooms.enter(0, 9, (120, 128)) + ['wide 284', 'look 2', 'run 120 L', 'lookshot %s/left.look' % d]); f, menu, water = [d + '/%s.look' % n for n in ('room', 'menu', 'water')]
    def ck(ok, what): print('ok  ' if ok else 'FAIL', what); bad.append(not ok)
    def px(im, w): a = np.array(im).astype(int); s = a.shape[1] // w; return a[s // 2::s, s // 2::s]
    v, t = look(f); p = t[2]; W = v.shape[2] - 2 * p; hud = (v[0, :, p:p + W, 3] >> 5 == 6) & (v[0, :, p:p + W, 3] & 6 == 0); flat = v[0, :, p:p + W, :3].astype(int); size = (int(W) * 3, 480); shots = {}
    ck(t[8] and t[11] >= 3 and t[12] > 0 and hud.sum() > 1000, 'the room comes with 3D layers (%d), edges (%d) and a HUD (%d pixels)' % (t[11], t[12], hud.sum()))
    b = bytearray(open(f, 'rb').read()); h = np.frombuffer(b, '<i4', 128).copy(); base = d + '/base.look'; h[18] = 0; open(base, 'wb').write(h.tobytes() + bytes(b[512:]))
    KINDS = (1, 'a hit'), (2, 'an enemy down'), (3, 'Soma hurt'), (4, 'a soul taken'), (5, 'MP spent'); VIEWS = (), ('tilt',), ('low',); jobs = {}                 # each drawing on its own, six at a time
    for n, op in (('flat', ALL), ('tilt', ALL + ('tilt',)), ('low', ALL + ('low',))): jobs[n] = [f, menu, water], size, 1, 1, op, 45, o
    for kind, _ in KINDS:
        g = h.copy(); g[18] = 1; g[20:24] = kind, h[3] + 150, h[4] + 110, 1; open(d + '/ev%d.look' % kind, 'wb').write(g.tobytes() + bytes(b[512:]))
        for view in VIEWS: jobs[kind, view] = [base, d + '/ev%d.look' % kind, base, base], size, 1, 1, ALL + ('movie',) + view, 30, o
    for n in ('tilt', 'low'): jobs['left', n] = [d + '/left.look'], size, 1, 1, ALL + (n,), 45, o
    jobs['still'] = [base] * 4, size, 1, 1, ALL + ('movie',), 30, o; jobs['off'] = [f, water], size, 0, 0, (), 5, o
    with mp.get_context('fork').Pool(6) as P: got = dict(zip(jobs, P.map(_job, jobs.values(), 1)))
    for n in ('flat', 'tilt', 'low'):
        r, e = got[n]; m = px(r[0][1], W); shots[n] = m, px(r[2][1], W); bad.extend(e)
        ck(not (np.abs(m - flat).max(2) > 0)[hud].any(), n + ': the HUD is exact'); u, s = look(menu); g = u[0, :, s[2]:u.shape[2] - s[2], :3]
        w3 = np.array(r[1][1]).astype(int); k = min(size[0] / g.shape[1], 3); x0 = (size[0] - g.shape[1] * k) / 2; ys = ((np.arange(160) + .5) * k).astype(int); xs = (x0 + (np.arange(g.shape[1]) + .5) * k).astype(int); ck(s[8] == 0 and np.abs(w3[ys][:, xs] - g).max() == 0, n + ': a menu is flat and exact')
        ck((m.max(2) < 6).mean() < .35, n + ': black %.0f%%' % ((m.max(2) < 6).mean() * 100))
    for n in ('tilt', 'low'): ck(all(np.abs(shots[n][i] - shots['flat'][i]).mean() > 6 for i in (0, 1)), n + ' is another picture than the flat one')
    u, s = look(d + '/left.look'); g = u[0, 6:14, s[2] + 6:s[2] + 22]; num = g[..., :3].min(2) > 180                                     # the HP number with the game's own camera at a room's left end too: Soma has to walk there (lost in 0.6)
    for n in ('tilt', 'low'): r, e = got['left', n]; bad.extend(e); m = px(r[0][1], W)[6:14, 6:22]; ck(s[3] == 0 and num.sum() > 20 and np.abs(m - g[..., :3].astype(int)).max(2)[num].max() == 0, n + ': the HP number shows at a room\'s left end (%d pixels)' % num.sum())
    r, e = got['still']; still = [px(i, W) for _, i in r]; bad.extend(e)
    for kind, name in KINDS:
        far = []
        for view in VIEWS:
            r, e = got[kind, view]; bad.extend(e); m = [px(i, W) for _, i in r]; c = np.abs(m[3] - m[0]).max(2) > 24; y, x = np.nonzero(c); far.append(len(x) and abs(np.median(x) - 150) < 45 and abs(np.median(y) - 88) < 45)
            if not view: n0 = len(x); ck(not (np.abs(m[3] - still[3]).max(2) > 0)[hud].any(), name + ': not over the HUD')
        ck(all(far) and n0 > 40, '%s shows (%d pixels) where it is, in all three views' % (name, n0))
    r, e = got['off']; bad.extend(e); ck(np.abs(px(r[0][1], W) - flat).max() == 0, 'all off: the game\'s own picture')
    shutil.rmtree(o); shutil.rmtree(d); print('errors', [x for x in bad if isinstance(x, str)]); return any(bool(x) for x in bad)
def near_test():
    """0.20: a phone's chip reads a trace of the next pixel (NUDGE). Lamps' rooms, a save room, crates, a wall that moves with the room: drawn so, they stay the picture they are (0.19: outlines of Soma and the enemies up on the wall)."""
    import rooms, shutil, multiprocessing as mp; global NUDGE; d = tempfile.mkdtemp(prefix='lookn_', dir=am.W); fs = []; bad = []; o = {}; size = (852, 480)
    for aq, p in (((0, 18), (120, 100)), ((9, 23), (120, 100)), ((0, 14), (120, 140)), ((6, 3), (120, 100)), ((1, 8), (120, 100)), ((5, 1), (176, 175))):
        f = d + '/%d_%d.look' % aq; am.run(rooms.enter(*aq, pos=p)[:-1] + ['wide 284', 'look 2', 'run 60', 'lookshot ' + f]); t = look(f)[1]
        if t[8] and tuple(t[5:7]) == aq: fs.append(f)
    for k in (0, 1, -1, 2): NUDGE = k; o[k] = build()
    J = [(fs, size, 1, 1, ('fx', 'water', v), 30, o[k]) for v in ('tilt', 'low') for k in o]
    with mp.get_context('fork').Pool(4) as P: got = P.map(_job, J, 1)
    for i, v in ((0, 'tilt'), (4, 'low')):
        for j, k in enumerate(o):
            r, e = got[i + j]; bad += e
            for (n, im), (_, a) in zip(r, got[i][0]): x = (np.abs(np.asarray(im).astype(int) - np.asarray(a)).max(2) > 24).mean() * 100; bad += ['%s %s %+d/256: %.2f%%' % (os.path.basename(n), v, k, x)] * int(x > .1)
    [shutil.rmtree(x) for x in o.values()]; shutil.rmtree(d); print(len(fs), 'rooms, both cameras, 4 ways; differ:', bad[:6]); return bool(bad) or len(fs) < 5
if __name__ == '__main__':
    if sys.argv[1] == 'near': r = near_test(); print('FAILED' if r else 'PASS'); sys.exit(r)
    if sys.argv[1] == 'test3': r = test3(); print('FAILED' if r else 'PASS'); sys.exit(r)
    if sys.argv[1] == 'test': r = test(); print('FAILED' if r else 'PASS'); sys.exit(r)
    out, size, light, depth = sys.argv[1], tuple(map(int, sys.argv[2].split('x'))), *map(float, sys.argv[3:5]); r = sys.argv[5:]; os.makedirs(out, exist_ok=True)
    opts = [x for x in r if x in ('stretch', 'integer', 'context', 'fx', 'water', 'tilt', 'low', 'movie', 'lcd', 'crt', 'crtflat')]; ps, e = draw([x for x in r if x not in opts], size, light, depth, opts)
    for n, i in ps: i.save('%s/%s.png' % (out, n))
    print(len(ps), 'pictures', e[:4])
