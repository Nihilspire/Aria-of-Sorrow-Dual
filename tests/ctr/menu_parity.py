#!/usr/bin/env python3
"""The 3DS's launcher, pause menu and settings in C (aosmenu.c, aosscene.c, aoskit.c, through tests/ctr/menuhost) against Android's menu.js, pixel by pixel.

    python3 -u tests/ctr/menu_parity.py [name...]        only the pages whose names hold one of these

Builds the C for the desktop (address and undefined sanitizers), runs its behaviour test (menuhost ways), then has it draw every page and say what's on each (menuhost pages). The page's script
runs in headless Chromium at 320 x 240 with its timer stopped; it's changed on its way in (PATCH) so it can be put on the same page and row at the same tick. Its layout, buttons, scene, logo,
SAVE STATES, SIGNED CARDS and tour card are its own; the words of the rows, which differ on a 3DS, are given to it. Both pictures are cut to 5-6-5 and a pixel differs over 16 a channel.
Not compared: a signature's ink (Android draws it at the screen's own pixels), but where it lies is; and the launcher's top screen, but its scene is.
Pictures hold the game's logo: they stay in ~/aos-work/ctr/menuparity (c/ all of the C's, bad/ each failing pair: the page, the C, the difference)."""
import base64, io, json, os, shutil, subprocess, sys
from concurrent.futures import ProcessPoolExecutor
from PIL import Image, ImageChops
ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
WORK = os.environ.get('AOS_WORK', os.path.expanduser('~/aos-work')); KIT = WORK + '/t/t.kit'; OUT = WORK + '/ctr/menuparity'; HOST = OUT + '/menuhost'
PARTS = 6                                                                 # processes
def limit(name): return 60 if '-states-' in name else 0                   # pixels a picture may differ by. SAVE STATES: a row of the title's picture that falls just between two of its own, which Chromium settles by a rounding
b64 = lambda b: base64.b64encode(b).decode()

PATCH = [                                                                # (what's in menu.js, what the test puts there)
    ('var most = (info.rom || {}).present ? 6 : 5', 'var most = 5'),       # no Change ROM: a row less
    ("LAUNCH_LABELS = ['Continue', 'Start game', 'Save states', 'Change ROM', 'Pick ROM', 'Settings', 'Exit']", "LAUNCH_LABELS = ['Continue', 'Start game', 'Save states', 'Settings', 'Exit']"),
    ('    if (sel < 0 || sel >= rows.length || rows[sel].head) sel = firstSelectable();', '    if (window.__o) rows = __o.rows.map(function (r) { return { label: r.head ? undefined : r.label, head: r.head ? r.label : undefined, value: r.value, help: r.help, ask: r.ask, dim: !!r.dim }; });\n    if (sel < 0 || sel >= rows.length || rows[sel].head) sel = firstSelectable();'),
    ("function helpOf(r) { return r.help || HELP[page + ':' + r.label] || HELP[r.label] || ''; }", "function helpOf(r) { return r.help || ''; }"),
    ("var HOW = { hinge: 'Dual screen',", "var HOW = { n3ds: 'New 3DS', hinge: 'Dual screen',"),
    ("waiting >= 0 ? 'Press it, or wait to clear it'", "waiting >= 0 ? __o.waitLine"),
    ('  function tourSteps() {', '''  function tourSteps() {
    return __o.steps.map(function (s) { return [s.title, s.words, s.frame === -2 ? tourBox.romLine : s.frame === -3 ? tourBox.screens : s.frame >= 0 ? tourBox.rows[rows[s.frame].label.toUpperCase()] || null : null]; });'''),
    ('  window.__menu = {', '''  window.__put = function (o) {
    window.__o = o; __info.mode = o.mode; __info.kit = o.kit === 1 ? 'working' : o.kit ? 'ready' : 'none';
    __info.slots = o.slots.map(function (t, i) { return { n: i + 1, time: t * 1000 }; });
    localStorage.setItem('as.hall', JSON.stringify(o.cards)); tourAsked = true; tourStep = o.tour; stack = []; waiting = -1;
    __info.ra = o.ra; refreshInfo(); if (o.kit < 2) K.ok = false; else if (!K.ok) K.load(FE.b64(H0.kit()));
    ach = o.ach; achLay = null; achSel = o.achSel; achTop = o.achTop; achWant = false;
    page = o.page; sel = o.sel; scroll = 0; tick = o.tick; toastMsg = o.toast; toastT = o.toast ? tick + 40 : 0;
    build(); waiting = o.waiting; armed = o.armed ? { label: o.armed, line: o.line, at: now(), until: now() + 1e6 } : null;
    st.sel = o.st.sel; st.arm = o.st.n ? { n: o.st.n, act: o.st.act, until: tick + 60 } : null; st.msg = o.st.msg; st.msgT = o.st.msg ? tick + 80 : 0;
    var c = o.cards.length ? cardList()[o.cd.at] : null; cardAt = o.cd.at; cardDel = !!o.cd.del; cardMsgT = 0; cardArm = o.cd.arm && c ? { id: cardId(c), at: now(), until: now() + 1e6 } : null;
    draw(); return [W, H, layout().box, sel, scroll];
  };
  window.__pixels = function (cv) { var d = (cv || document.getElementById('c')).getContext('2d').getImageData(0, 0, (cv || document.getElementById('c')).width, (cv || document.getElementById('c')).height).data, s = '';
    for (var i = 0; i < d.length; i += 8192) s += String.fromCharCode.apply(null, d.subarray(i, i + 8192)); return btoa(s); };
  window.__logo = function (half) { return logoAt(half); };
  window.__menu = {'''),
]
NOW = 1766930700                                                         # menuhost.c's clock
INIT = '''
window.setInterval = function () { return 0; };
(function () { var D = Date; window.Date = function (t) { return arguments.length > 1 ? new D(arguments[0], arguments[1], arguments[2] || 1) : new D(arguments.length ? t : %d); }; window.Date.now = function () { return %d; }; })();
localStorage.setItem('as.menuTour', '1');
window.__info = { version: '0.3-alpha', mode: 'launcher', rom: { present: true, ok: true, crc: '35536183' }, auto: true, settings: {}, slots: [], screens: { how: 'n3ds' }, kit: 'ready' };
window.Host = { info: function () { return JSON.stringify(__info); }, binds: function () { return '[]'; }, kit: function () { return '%s'; }, thumb: function (n) { return __thumbs[n - 1] || ''; }, set: function () {}, resume: function () {} };
window.__thumbs = %s;
'''

def png(path):
    f = io.BytesIO(); Image.open(path).save(f, 'PNG'); return 'data:image/png;base64,' + b64(f.getvalue())

def q565(im):
    r, g, b = im.convert('RGB').split()
    return Image.merge('RGB', (r.point(lambda v: v >> 3 << 3), g.point(lambda v: v >> 2 << 2), b.point(lambda v: v >> 3 << 3)))

def compare(name, js, c):
    """How many pixels differ by over 16 a channel, and how many at all"""
    if js.size != c.size: return js.size[0] * js.size[1], -1, js.size + c.size
    d = ImageChops.difference(q565(js), q565(c)); r, g, b = d.split(); worst = ImageChops.lighter(ImageChops.lighter(r, g), b); h = worst.histogram(); n = sum(h[17:])
    if n > limit(name):
        w, hh = js.size; s = Image.new('RGB', (w * 3 + 16, hh), (90, 30, 90)); s.paste(js, (0, 0)); s.paste(c, (w + 8, 0)); s.paste(d.point(lambda v: min(255, v * 4)), (2 * w + 16, 0)); s.save(f'{OUT}/bad/{name}.png')
    return n, sum(h[1:]), worst.point(lambda v: 255 if v > 16 else 0).getbbox()

def part(job):
    k, cases, first = job
    from playwright.sync_api import sync_playwright
    out = []; C = OUT + '/c/'; cim = lambda n: Image.open(C + n + '.ppm').convert('RGB')
    src = open(ROOT + '/app/assets/menu/menu.js', encoding='utf8').read()
    for a, b in PATCH:
        assert src.count(a) == 1, 'menu.js has changed; no longer there once: ' + a[:90]
        src = src.replace(a, b)
    with sync_playwright() as p:
        b = p.chromium.launch(args=['--allow-file-access-from-files']); pg = b.new_context(viewport={'width': 320, 'height': 240}, timezone_id='UTC').new_page(); errs = []
        pg.on('pageerror', lambda e: errs.append(str(e))); pg.route('**/menu/menu.js', lambda r: r.fulfill(status=200, content_type='text/javascript', body=src))
        pg.add_init_script(INIT % (NOW * 1000, NOW * 1000, b64(open(KIT, 'rb').read()), json.dumps([png(C + 'thumb1.ppm'), png(C + 'thumb2.ppm')])))
        pg.goto('file://' + ROOT + '/app/assets/menu/index.html'); pg.wait_for_function('!!window.__put')
        def shot(js='null', size=(320, 240)): return Image.frombytes('RGBA', size, base64.b64decode(pg.evaluate('__pixels(%s)' % js)))
        for o in cases:
            r = pg.evaluate('(o) => __put(o)', o)
            if o['page'] == 'states': pg.wait_for_timeout(60); pg.evaluate('(o) => __put(o)', o)          # its pictures load once
            box = [r[2][q] for q in 'xywh']; n, any_, where = compare(o['name'], shot().convert('RGB'), cim(o['name']))
            if r[:2] != [320, 240] or box != o['box'] or r[3] != o['sel']: n = max(n, 1); where = ('the page is', r, 'the C', o['box'], o['sel'])
            out.append((o['name'], n, any_, where))
        if first:                                                        # the scene alone at both sizes, the title and the logo: these to the last bit
            def exact(name, js, c): n, any_, where = compare(name, js, c); out.append((name, max(n, any_), any_, where))
            for t in (0, 100, 500, 252, 640):
                for w, box in ((320, cases[0]['box'] if cases[0]['kit'] >= 2 else None), (400, [4, 4, 392, 232])):
                    if box is None: box = pg.evaluate("(o) => { o.kit = 2; return __put(o)[2]; }", dict(cases[0])); box = [box[q] for q in 'xywh']
                    pg.evaluate("([w, t, b]) => { var c = window.__cv = document.createElement('canvas'); c.width = w; c.height = 240; AosScene.draw(c.getContext('2d'), w, 240, t, { x: b[0], y: b[1], w: b[2], h: b[3] }); }", [w, t, box])
                    exact(f'scene{w}_{t}', shot('__cv', (w, 240)).convert('RGB'), cim(f'scene{w}_{t}'))
            exact('title', shot('AosKit.pic()', (240, 160)).convert('RGB'), cim('title'))
            for name, half in (('logo', 'false'), ('half', 'true')):
                im = shot(f'__logo({half}).cv', cim(name).size); a = im.split()[3]; mask = cim('logo_mask').split()[0]
                if half == 'true': mask = Image.frombytes('L', im.size, bytes(mask.getpixel((x * 2, y * 2)) for y in range(im.height) for x in range(im.width)))
                flat = lambda i, m: Image.composite(i.convert('RGB'), Image.new('RGB', i.size), m)
                exact(name, flat(im, a), flat(cim(name), mask)); exact(name + '_mask', a.convert('RGB'), mask.convert('RGB'))
            # where a signature lies: the box of its ink on the page, and in the C
            o = dict(next(q for q in cases + [json.loads(l) for l in open(C + 'pages.jsonl')] if q['name'] == 'cards-0')); sig = Image.new('RGBA', (320, 160)); sig.paste((255, 255, 255, 255), (0, 0, 320, 160)); f = io.BytesIO(); sig.save(f, 'PNG')
            o['cards'] = [dict(q, sig='data:image/png;base64,' + b64(f.getvalue())) for q in o['cards']]; pg.evaluate('(o) => __put(o)', o); pg.wait_for_timeout(60); pg.evaluate('(o) => __put(o)', o)
            x, y, w, h = pg.evaluate('_cards().ink[0]'); c = json.load(open(C + 'ink.json')); off = max(abs(a - b) for a, b in zip((x, y, w, h), c)); out.append(("a signature's place", int(off > 1), 0, ((x, y, w, h), c)))
        b.close()
    if errs: out.append((f'page errors, part {k}', 1, 0, errs[:2]))
    return out

def main():
    shutil.rmtree(OUT + '/bad', ignore_errors=True); shutil.rmtree(OUT + '/c', ignore_errors=True); os.makedirs(OUT + '/bad'); os.makedirs(OUT + '/c'); C = ROOT + '/native/ctr'
    subprocess.run([sys.executable, C + '/gen_tables.py', ROOT + '/app/assets/link/aosgfx.js', OUT + '/aostables.h'], check=True)
    subprocess.run(['gcc', '-std=gnu11', '-O1', '-g', '-Wall', '-Wextra', '-Wno-format-truncation', '-fsanitize=address,undefined', '-fno-sanitize-recover=undefined', '-I' + OUT, '-I' + C, ROOT + '/tests/ctr/menuhost.c',
                    C + '/aoskit.c', C + '/aosscene.c', C + '/canvas.c', C + '/aosgfx.c', '-lm', '-o', HOST], check=True)
    env = dict(os.environ, ASAN_OPTIONS='detect_leaks=0')
    ways = subprocess.run([HOST, 'ways', KIT], env=env).returncode
    with open(OUT + '/c/pages.jsonl', 'w') as f: subprocess.run([HOST, 'pages', KIT, OUT + '/c'], env=env, stdout=f, check=True)
    cases = [json.loads(l) for l in open(OUT + '/c/pages.jsonl')]; only = sys.argv[1:]
    if only: cases = [c for c in cases if any(o in c['name'] for o in only)] or cases[:1]
    with ProcessPoolExecutor(PARTS) as ex: res = [r for rs in ex.map(part, [(k, cases[k::PARTS], k == 0) for k in range(min(PARTS, len(cases)))]) for r in rs]
    bad = 0
    for name, n, any_, where in sorted(res):
        bad += n > limit(name)
        print('%-4s %-32s %6d differ%s%s' % ('ok' if n <= limit(name) else 'DIFF', name, n, ', %d by a shade' % any_ if any_ else '', ' in %s' % (where,) if n > limit(name) else ''), flush=True)
    print('RESULT', len(res), 'pictures,', 'all the same' if not bad else '%d DIFFER' % bad, '- ways', 'PASS' if not ways else 'FAIL (%d)' % ways)
    return 1 if bad or ways else 0

if __name__ == '__main__': sys.exit(main())
