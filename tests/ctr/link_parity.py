#!/usr/bin/env python3
"""The 3DS's Link screen in C (aoslink.c and aosart.c, through linkhost.c) against Android's link.js, from the same RAM dumps and the same steps, pixel by pixel.

    python3 -u tests/ctr/link_parity.py [part of a case's name] [--keep]      (--keep: every pair as a PNG, not only the failing ones)

The page runs in headless Chromium at 640 x 480 (link.js then draws 320 x 240, twice the size), its timer, clock and animation frames stopped and driven by hand; the C is built
here with the address and undefined behaviour sanitizers. Both get the same steps:
    T n   n ticks of 66 ms, each drawn          A ms  the clock moves on, and a draw         D x y, V x y, U   the stylus down, moved, up (page pixels)
    P address value   a byte of the game's memory      W last seq enemy item kills held got   the watch      K 1   some kills in the counts
    O name value   a setting, as the menu sends it     G   the LINK PANEL button      Y   LINK TOUR      F   first of all: the tour not seen yet
    Z, N, E 1/0   the pause menu up, a game running, playtest codes used               S name   a picture
The C draws 16-bit colour, so the page is cut to 5-6-5 first; a pixel differs when a channel is more than 16 off. The dumps are drive.c's, in ~/aos-work/t.
Pictures hold game art: they go to ~/aos-work/ctr/parity and stay on this computer."""
import base64, io, json, multiprocessing as mp, os, subprocess, sys, time
import numpy as np
from PIL import Image
from playwright.sync_api import sync_playwright
ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__)))); C = ROOT + '/native/ctr'; LINK = ROOT + '/app/assets/link'
WORK = os.environ.get('AOS_WORK', os.path.expanduser('~/aos-work')); ROM = WORK + '/rom.gba'; T = WORK + '/t/'; KIT = T + 't.kit'
BUILD = WORK + '/ctr/linkpar'; OUT = WORK + '/ctr/parity'; HOST = BUILD + '/linkhost'
FRAMES = ['chain', 'scroll', 'bat', 'pewter']; JOBS = 6
LIMIT = 12                                      # pixels of 76800 a picture may differ by
# the last step of the tour names the 3DS's own buttons: the page is given the same words
WORDS = ('press Back, or Select and Start together.', 'press Select and Start together, or ZR.')

# ---------------------------------------------------------------- the cases
def tap(x, y): return ['D %d %d' % (x, y), 'U']
def drag(x0, y0, x1, y1, up=True): return ['D %d %d' % (x0, y0)] + ['V %d %d' % (x0 + (x1 - x0) * i // 4, y0 + (y1 - y0) * i // 4) for i in range(1, 5)] + (['U'] if up else [])
def tab(i): return tap(50 + 67 * i + 33, 10)
SHUT, NEXT = tap(312, 120), tap(120, 219)
OPEN = SHUT + ['A 300']
AREA, ROOMQ, GAME = '200009E', '200009F', '2000010'
def u16(a, v): return ['P %x %d' % (a, v & 255), 'P %x %d' % (a + 1, v >> 8)]

def cases():
    o = []
    def add(group, name, dump, steps): o.append((group, name, T + dump, steps))
    dumps = [('full', 'e_3131.bin'), ('early', 'e_2625.bin'), ('dance', 'e_2630.bin'), ('mid', 'e_2725.bin'), ('first', 'e_15689.bin'), ('a9', 'd_2731.bin'), ('a10', 'q10_5.bin'), ('a7', 'q7_17.bin'), ('a4', 'q4_12.bin'), ('realm', 'q11_9.bin'), ('hard11', 'd_4563.bin')]
    for nm, d in dumps:
        add('map', nm, d, ['T 1', 'S map', 'T 4', 'S blink'] + NEXT + ['S next', 'T 4', 'S next2'] + tap(150, 100) + ['S zoom'] + drag(150, 100, 90, 60) + ['S dragged', 'T 8', 'S later'])
        add('tabs', nm, d, ['K 1', 'W 4 1 0 0 0 0 -1', 'T 2', 'W 4 2 0 0 0 0 -1', 'T 2'] + OPEN + ['S drops'] + drag(150, 225, 150, 180) + ['S drops_scrolled'] + tap(100, 200) + ['S drops_picked'] + drag(150, 170, 150, 20) + ['S drops_end']
            + tab(1) + ['S quest'] + drag(150, 100, 150, 40) + ['S quest_scrolled'] + tap(150, 60) + ['S quest_next', 'T 1'] + tab(2) + ['S souls'] + tab(3) + ['S status', 'T 4', 'S status2'])
    for nm, d in (('mid', 'e_2725.bin'), ('full', 'e_3131.bin'), ('early', 'e_2625.bin')):
        s = ['T 2'] + OPEN + tab(2)
        for k in range(4): s += tap(53 + 66 * k + 30, 45) + ['S k%d' % k] + tap(90, 75) + ['S k%d_a' % k] + tap(220, 110) + ['S k%d_b' % k] + drag(150, 160, 150, 70) + ['S k%d_low' % k] + tap(80, 150) + ['S k%d_c' % k]
        add('souls', nm, d, s)
    # every enemy as the card (the last one beaten), and every area's rows
    for j in range(4): add('enemies', '%d' % j, 'e_2725.bin', ['T 2'] + OPEN + sum([['W %d %d 0 0 0 0 -1' % (i, i + 1), 'T 1', 'S e%d' % i] for i in range(j, 113, 4)], []))
    for a in range(12): add('areas', '%d' % a, 'e_3131.bin', ['K 1', 'P %s %d' % (AREA, a), 'P %s 0' % ROOMQ, 'T 1', 'S map'] + OPEN + sum([['S r%d' % i] + drag(150, 230, 150, 164) for i in range(8)], []) + ['S r8'])
    # tracked: from the card, from a soul's plate, one that lives elsewhere, one that came, a reset; no kills and one
    for nm, d in (('early', 'e_2625.bin'), ('mid', 'e_2725.bin'), ('a7', 'q7_17.bin')):
        s = ['K 1', 'T 2'] + OPEN + tap(294, 78) + ['T 1', 'S card'] + SHUT[:0] + tap(38, 120) + ['A 300', 'S map', 'T 8', 'S map2'] + tap(150, 100) + ['S zoomed'] + tap(150, 100) + OPEN
        s += tab(2) + tap(284, 222) + ['T 1', 'S soul'] + tab(0) + ['S elsewhere', 'W 4 5 9 1 1 0 -1', 'T 1', 'S one', 'W 4 6 9 1 7 0 1', 'T 1', 'S got'] + tap(290, 41) + ['T 1', 'S stopped']
        add('track', nm, d, s)
        add('filter', nm, d, ['T 2'] + OPEN + tap(287, 157) + ['T 1', 'S missing', 'W -1 1 0 0 0 0 -1', 'T 2', 'S missing2', 'P 201331C 255'] + ['P %x 17' % a for a in range(0x201331C, 0x2013396)] + ['T 1', 'S all'])
    for i, f in enumerate(FRAMES): add('frames', f, 'e_2725.bin', ['O frame %d' % i, 'T 1', 'S map'] + tap(150, 100) + ['S zoom'] + OPEN + ['S panel'])
    # Next's room off the map's edge and under the frame's corners: the arrow, in both halves of its blink, wherever the map is dragged to
    for nm, d in dumps:
        s = ['T 1'] + NEXT + ['O zoom 2', 'T 4']
        for k, (x, y) in enumerate(((150, 60), (150, 60), (-150, 0), (-150, 0), (-150, 0), (0, -80), (0, -80), (0, -80), (90, 0), (150, 0), (60, 30), (40, 40), (-200, 50))): s += drag(160 - x // 2, 120 - y // 2, 160 + x // 2, 120 + y // 2) + ['S d%d' % k, 'T 4', 'S d%d_' % k]
        add('arrow', nm, d, s + ['O tabSize 2', 'T 4', 'S large', 'T 4', 'S large_', 'O zoom 1', 'T 4', 'S whole', 'T 4', 'S whole_'])
    for z in (1, 2): add('tabsize', 'x%d' % z, 'e_2725.bin', ['O tabSize %d' % z, 'T 1', 'S map'] + SHUT + ['A 300', 'S drops'] + tab(1) + ['S quest'] + tab(2) + ['S souls'] + tab(3) + ['S status'])
    for nm, d in (('early', 'e_2625.bin'), ('mid', 'e_2725.bin')): add('options', nm, d, ['O reveal 1', 'T 1', 'S reveal', 'O marks 0', 'T 1', 'S nomarks', 'O guide 0', 'T 1', 'S noguide', 'O zoom 2', 'T 4', 'S zoom', 'O reveal 0', 'O marks 1', 'T 1', 'S back'])
    # Hammer's three maps, and a wall that has opened
    add('options', 'bought', 'e_2625.bin', ['T 1', 'P 20132B1 1', 'T 1', 'S one', 'P 20132B2 1', 'T 1', 'S two', 'P 20132B3 1', 'T 1', 'S three', 'P 200033C 255', 'P 200033D 255', 'P 200033E 255', 'P 200033F 255', 'T 1', 'S walls'])
    # the slide, in and out and turned back half way; the button; what the panel covers
    add('slide', 'mid', 'e_2725.bin', ['T 1'] + SHUT + ['S t0', 'A 40', 'S t40', 'A 80', 'S t120', 'A 100', 'S t220', 'A 60', 'S open'] + tap(38, 120) + ['A 90', 'S back90', 'G', 'A 50', 'S turned', 'A 300', 'S open2'] + tap(20, 219) + ['S covered', 'G', 'A 300', 'S shut'])
    # the Chaotic Realm: rooms walked through, then another game
    rooms = realm_rooms()
    def go(r): return ['P %s 11' % AREA, 'P %s %d' % (ROOMQ, r[0])] + u16(0x200008C, r[1] | r[2] << 7) + ['P %x 0' % (0x200A094 + i) for i in range(12)] + ['P %x 0' % (0x2000524 + i) for i in range(8)] + ['P 2000526 100', 'P 200052A 100', 'P 2000064 1', 'T 1']
    s = ['T 1'] + go(rooms[0]) + ['S one']
    for r in rooms[1:9]: s += go(r)
    s += ['S nine', 'T 4', 'S blink'] + tap(150, 100) + ['S zoom'] + tap(150, 100) + ['O reveal 1', 'T 1', 'S reveal', 'O reveal 0'] + ['P %x 0' % (0x20000AC + i) for i in range(4)] + ['T 1', 'S another_game']
    add('realm', 'walk', 'e_3131.bin', s + OPEN + ['S drops'])
    # outside play: no game, the title, back, a game over, a short gap that doesn't count; without the captured title
    add('quiet', 'logo', 'e_2725.bin', ['T 1', 'P %s 1' % GAME, 'T 2', 'S gap', 'T 6', 'S title', 'P %s 4' % GAME, 'T 1', 'S back', 'P %s 5' % GAME, 'T 9', 'S over', 'N 0', 'T 1', 'S none', 'N 1', 'P %s 8' % GAME, 'T 1', 'S rush'])
    add('quiet', 'nologo', 'e_2725.bin', ['L', 'N 0', 'T 1', 'S none', 'Z 1', 'T 1', 'S paused'])
    add('paused', 'mid', 'e_2725.bin', ['T 1', 'Z 1', 'T 1', 'S map', 'Z 0', 'T 1', 'S back'] + OPEN + ['Z 1', 'T 1', 'S panel'])
    # the tour, all of it; each guide; by itself; hidden by a scene and the pause menu
    add('tour', 'all', 'e_2725.bin', ['T 1', 'Y', 'T 1', 'S s0'] + sum([['>', 'S s%d' % i, 'T 2'] for i in range(1, 11)], []) + ['<', 'S back', '>', '>', 'S done'])
    add('tour', 'full', 'e_3131.bin', ['T 1', 'O guide 0', 'O zoom 2', 'O tabSize 2', 'Y', 'T 1', 'S s0'] + sum([['>', 'S s%d' % i] for i in range(1, 10)], []) + ['>', 'S done'])
    add('tour', 'early', 'e_2625.bin', ['F', 'T 44', 'S not_yet', 'T 1', 'S begun', 'T 3', '>', 'Z 1', 'T 1', 'S paused', 'Z 0', 'P %s 7' % GAME, 'T 9', 'S scene', 'P %s 4' % GAME, 'T 1', 'S again', '<', '<', 'S skipped', 'T 60', 'S gone'])
    # the end card: signed, back, saved, signed again, closed, brought back
    scribble = lambda a=0: ['D 60 90', 'V 90 %d' % (60 + a), 'V 130 110', 'V 150 70', 'V 201 113', 'U', 'D 220 60', 'V 221 120', 'U', 'D 250 100', 'U']
    end = ['T 2', 'P %s 6' % GAME, 'T 5']; PAD = tap(100, 130) + ['A 300']
    add('end', 'mid', 'e_2725.bin', end + ['S card'] + tap(270, 100) + ['S sign', 'A 300'] + ['S field'] + tap(270, 220) + ['S nosave'] + scribble() + ['S ink'] + tap(160, 220) + ['A 300', 'S inked'] + PAD + tap(60, 220) + ['S cleared'] + scribble(20) + tap(270, 220)
        + ['A 300', 'S signed'] + tap(270, 110) + ['A 300', 'S again'] + ['D 30 30', 'V 300 200', 'U'] + tap(270, 220) + ['A 300', 'S signed2'] + tap(270, 130) + ['A 300', 'S closed'] + tap(160, 212) + ['A 300', 'S back', 'P %s 4' % GAME, 'T 1', 'S play'])
    add('end', 'codes', 'e_3131.bin', ['E 1'] + end + ['S card'] + PAD + ['D 100 100', 'U'] + ['S dot'] + tap(270, 220) + ['A 300', 'S signed', 'O tabSize 2', 'T 1', 'S tall'])
    return o

def realm_rooms():
    """the Realm's rooms, from the ROM's map: room, first cell"""
    rom = open(ROM, 'rb').read(); out = {}
    for k in range(64 * 35, 64 * 47):
        c = rom[0x116650 + k * 2] | rom[0x116651 + k * 2] << 8
        if c != 0xFFFF and c >> 6 & 15 == 11: out.setdefault(c & 63, (c & 63, k % 64, k // 64))
    return list(out.values())

# '>' and '<' press the tour card's right and left button: where they are is asked of the page, and both sides get the same place
JS = r"""
window.__now = 1000; performance.now = function () { return __now; }; window.setInterval = function () { return 0; }; window.requestAnimationFrame = function () { return 0; };
(function () { var D = Date; window.Date = function () { return new D(D.UTC(2026, 11, 29, 13, 5, 0)); }; window.Date.now = D.now; })();
function __u(s) { var b = atob(s), a = new Uint8Array(b.length); for (var i = 0; i < b.length; i++) a[i] = b.charCodeAt(i); return a; }
var __rom = {}, __S = null, __errs = []; window.onerror = function (m) { __errs.push(String(m)); };
window.Native = {
  dual: function () { return true; }, screen: function () { return 'off'; }, running: function () { return __S.run; },
  mem: function (spec) { var o = []; spec.split(',').forEach(function (p) { var a = parseInt(p.split(':')[0], 16), n = +p.split(':')[1]; for (var i = 0; i < n; i++) { var v = (a + i) >>> 24 === 2 ? __S.ew[(a + i) & 0x3FFFF] : 0; o.push((v < 16 ? '0' : '') + v.toString(16)); } }); return o.join(''); },
  rom: function (off, len) { var k = off + '/' + len; if (!__rom[k]) { var x = new XMLHttpRequest(); x.open('GET', '/rom/' + k, false); x.send(); __rom[k] = x.responseText; } return __rom[k]; },
  watch: function () { return JSON.stringify(__S.watch); }, target: function (e, i) { __S.watch.t = [e, i, 0, 0, -1]; },
  kit: function () { return __S.kit; }, devUsed: function () { return __S.dev; }, paused: function () { return __S.paused; }, panelOn: function () { return false; }
};
function __case(src, ew, kit, steps) {
  localStorage.clear(); if (steps[0] !== 'F') localStorage.setItem('as.tour', '1');
  __S = { run: true, ew: __u(ew), watch: { last: [-1, 0], t: [0, 0, 0, 0, -1], kills: [] }, kit: steps[0] === 'L' ? '' : kit, dev: false, paused: false }; __now = 1000; __errs = [];
  if (!__S.kit) { AosKit.logo0 = AosKit.logo0 || AosKit.logo; AosKit.logo = function () { return null; }; } else if (AosKit.logo0) { AosKit.logo = AosKit.logo0; }
  for (var i = 0; i < 113; i++) __S.watch.kills.push(0);
  var old = document.getElementById('c'), cv = old.cloneNode(false); old.parentNode.replaceChild(cv, old);
  (0, eval)(src);
  var shots = {}, done = [], P = function (k, x, y) { cv.dispatchEvent(new PointerEvent(k, { pointerId: 1, clientX: x * 2, clientY: y * 2, bubbles: true, cancelable: true })); }, last = [0, 0];
  function go(st) {
    var c = st[0], a = st.slice(1).trim().split(' '), n = +a[0];
    done.push(st);
    if (c === 'T') while (n--) { __now += 66; __as.tick(); }
    else if (c === 'A') { __now += n; onDev(); }
    else if (c === 'D' || c === 'V') { last = [n, +a[1]]; P(c === 'D' ? 'pointerdown' : 'pointermove', n, +a[1]); }
    else if (c === 'U') P('pointerup', last[0], last[1]);
    else if (c === 'P') __S.ew[parseInt(a[0], 16) & 0x3FFFF] = +a[1];
    else if (c === 'W') { a = a.map(Number); __S.watch.last = a.slice(0, 2); __S.watch.t = a.slice(2); }
    else if (c === 'K') __S.watch.kills = __S.watch.kills.map(function (v, i) { return n ? i * 7 % 23 : 0; });
    else if (c === 'O') { var o = {}, v = +a[1]; o[a[0]] = a[0] === 'frame' ? __FRAMES[v] : a[0] === 'filter' ? (v ? 'missing' : 'here') : a[0] === 'zoom' || a[0] === 'tabSize' ? v : !!v; onMenu({ opts: o }); }
    else if (c === 'G') { onDrawer(); onDev(); }
    else if (c === 'Y') onMenu({ tour: true });
    else if (c === 'Z') __S.paused = !!n; else if (c === 'N') __S.run = !!n; else if (c === 'E') __S.dev = !!n;
    else if (c === 'S') shots[a[0]] = cv.toDataURL('image/png');
    else if (c !== 'F' && c !== 'L') throw new Error('step ' + st);
  }
  steps.forEach(function (st) {
    if (st !== '>' && st !== '<') { go(st); return; }
    var b = __as.buttons().filter(function (b) { return /^TOUR ./.test(b.label); })[st === '>' ? 1 : 0]; if (!b) { __errs.push('no tour button'); return; }
    go('D ' + (b.x + 20) + ' ' + (b.y + 6)); go('U');
  });
  return { shots: shots, steps: done, errs: __errs, hall: JSON.parse(localStorage.getItem('as.hall') || '[]'), size: __as.size() };
}
window.__u = __u; window.__case = __case;
""".replace('__FRAMES', json.dumps(FRAMES))

def build():
    os.makedirs(BUILD, exist_ok=True); os.makedirs(OUT, exist_ok=True)
    subprocess.run([sys.executable, C + '/gen_tables.py', LINK + '/aosgfx.js', BUILD + '/aostables.h'], check=True)
    subprocess.run(['gcc', '-std=gnu11', '-O1', '-g', '-fsanitize=address,undefined', '-fno-sanitize-recover=all', '-Wall', '-Wextra', '-I' + C, '-I' + BUILD] + [C + '/' + f for f in ('canvas.c', 'aosgfx.c', 'aosart.c', 'aoslink.c')]
                   + [ROOT + '/tests/ctr/linkhost.c', '-lm', '-o', HOST], check=True)

def q565(im): return np.asarray(im.convert('RGB')).astype(int) & [0xF8, 0xFC, 0xF8]
def of565(path):
    v = np.fromfile(path, '<u2').reshape(240, 320).astype(int); return np.stack([v >> 11 << 3, (v >> 5 & 63) << 2, (v & 31) << 3], 2)
def sheet(name, a, b):
    d = np.clip(np.abs(a - b) * 4, 0, 255); im = Image.fromarray(np.concatenate([a, b, d], 1).astype('uint8')); im.save(f'{OUT}/{name}.png')

def card(js, path):
    """what SAVE kept: the fields and the signature's own pixels"""
    b = open(path, 'rb').read(); s = lambda o, n: b[o:o + n].split(b'\0')[0].decode(); v = np.frombuffer(b, '<i2', 6, 52); h = js[-1]
    got = (s(4, 12), s(16, 8), s(24, 12), s(36, 16), v[0], v[1] / 10, '%d/%d' % (v[2], v[3]), '%d/%d' % (v[4], v[5]), bool(b[64])); want = (h['date'], h['clock'], h['time'], h['mode'], h['level'], h['map'], h['souls'], h['items'], h['dev'])
    ink = np.unpackbits(np.frombuffer(b, 'u1', 320 * 160 // 8, 68), bitorder='little').reshape(160, 320); png = np.asarray(Image.open(io.BytesIO(base64.b64decode(h['sig'].split(',')[1]))).convert('RGBA'))[:, :, 3] > 0
    return ([] if got == want else ['card %s, not %s' % (got, want)]) + ([] if (ink == png).all() else ['signature: %d pixels differ' % (ink != png).sum()]), len(js)

def work(args):
    jobs, keep = args; out = []; rom = open(ROM, 'rb').read(); b64 = lambda b: base64.b64encode(b).decode(); kit = b64(open(KIT, 'rb').read())
    src = open(LINK + '/link.js', encoding='utf8').read(); assert WORDS[0] in src; src = src.replace(*WORDS)
    def route(r):
        p = r.request.url.split('rom.local')[1]
        if p.startswith('/rom/'): o, n = map(int, p.split('/')[2:]); return r.fulfill(status=200, content_type='text/plain', body=b64(rom[o:o + n]))
        f = os.path.normpath(LINK + p[5:]) if p.startswith('/link/') else os.path.normpath(ROOT + '/app/assets' + p)
        if not os.path.isfile(f): return r.fulfill(status=404, body='')
        body = open(f, 'rb').read()
        if f.endswith('index.html'): body = body.replace(b'<script src="link.js"></script>', b'')
        r.fulfill(status=200, content_type='text/html' if f.endswith('html') else 'text/javascript', body=body)
    with sync_playwright() as p:
        b = p.chromium.launch(); pg = b.new_context(viewport={'width': 640, 'height': 480}, timezone_id='UTC').new_page()
        pg.route('http://rom.local/**', route); pg.add_init_script(JS); pg.goto('http://rom.local/link/index.html')
        logo = '%s/logo%d.bin' % (BUILD, os.getpid())
        v = pg.evaluate("(k)=>{AosKit.load(__u(k));var l=AosKit.logo();if(!l)return null;return [l.w,l.h,Array.from(l.cv.getContext('2d').getImageData(0,0,l.w,l.h).data)];}", kit); assert v, 'no logo in t.kit'
        open(logo, 'wb').write(bytes([v[0] & 255, v[0] >> 8, v[1] & 255, v[1] >> 8]) + bytes(v[2]))
        for group, name, dump, steps in jobs:
            r = pg.evaluate('([s, e, k, t]) => __case(s, e, k, t)', [src, b64(open(dump, 'rb').read()[0x8000:0x48000]), kit, steps]); key = group + '_' + name; pre = BUILD + '/' + key; bad = list(r['errs'])
            if r['size'] != [320, 240]: bad.append('the page is %s' % r['size'])
            open(pre + '.txt', 'w').write('\n'.join(s for s in r['steps'] if s != 'L') + '\n')
            if os.path.exists(pre + '.card'): os.remove(pre + '.card')
            c = subprocess.run([HOST, ROM, dump, pre + '.txt', pre] + ([] if 'L' in r['steps'] else [logo]), capture_output=True, text=True, env=dict(os.environ, ASAN_OPTIONS='detect_leaks=0'))
            if c.returncode: out.append((group, name, -1, ['linkhost: ' + c.stderr[:600]])); continue
            # again with the touches quicker than the page is drawn: the same pictures
            subprocess.run([HOST, ROM, dump, pre + '.txt', pre + '.lazy'] + ([] if 'L' in r['steps'] else [logo]), check=True, env=dict(os.environ, LAZY='1', ASAN_OPTIONS='detect_leaks=0'))
            bad += ['%s: another picture when the touches come quicker than the draws' % s for s in r['shots'] if open(f'{pre}_{s}.565', 'rb').read() != open(f'{pre}.lazy_{s}.565', 'rb').read()]
            if r['hall'] or os.path.exists(pre + '.card'):
                if not (r['hall'] and os.path.exists(pre + '.card')): bad.append('a card on one side only')
                else: e, n = card(r['hall'], pre + '.card'); bad += e + ([] if n == 1 else ['%d cards' % n])
            if bad: out.append((group, name, -1, bad))
            for shot, url in r['shots'].items():
                x = q565(Image.open(io.BytesIO(base64.b64decode(url.split(',')[1])))); y = of565(f'{pre}_{shot}.565'); d = np.abs(x - y).max(2) > 16; n = int(d.sum()); more = []
                if n: ys, xs = np.nonzero(d); more = ['in x %d-%d, y %d-%d' % (xs.min(), xs.max(), ys.min(), ys.max())]
                if n > LIMIT or keep: sheet(f'{key}_{shot}', x, y)
                out.append((group, f'{name}_{shot}', n, more))
        b.close()
    return out

def fuzz(seed):
    pre = BUILD + '/fuzz%d' % seed; open(pre + '.txt', 'w').write('X %d 6000\n' % seed)
    c = subprocess.run([HOST, ROM, T + ('e_2725.bin', 'q11_9.bin', 'e_3131.bin')[seed % 3], pre + '.txt', pre], capture_output=True, text=True, env=dict(os.environ, ASAN_OPTIONS='detect_leaks=0'))
    return ('fuzz', '%d' % seed, 0 if not c.returncode else -1, [c.stderr[:900]] if c.returncode else [])

def main():
    t0 = time.time(); keep = '--keep' in sys.argv; only = [a for a in sys.argv[1:] if a[0] != '-']; build()
    jobs = [c for c in cases() if not only or any(o in c[0] + '_' + c[1] for o in only)]
    for f in os.listdir(OUT): os.remove(OUT + '/' + f)
    # the longest first, dealt out in turn
    if not jobs and 'fuzz' not in only: sys.exit('no such case')
    jobs.sort(key=lambda c: -sum(s[0] in 'ST' for s in c[3])); n = min(JOBS, max(1, len(jobs))); parts = [(jobs[i::n], keep) for i in range(n)]
    with mp.get_context('spawn').Pool(n) as pool: res = sum(pool.map(work, parts), []) + (pool.map(fuzz, range(1, 13)) if not only or 'fuzz' in only else [])
    groups = {}; fails = 0
    for g, name, px, more in sorted(res):
        bad = px < 0 or px > LIMIT; fails += bad; w = groups.setdefault(g, [0, 0, 0, 0]); w[0] += px >= 0; w[1] += max(px, 0); w[2] = max(w[2], px); w[3] += bad
        print('%-4s %s %s: %s %s' % ('FAIL' if bad else 'ok', g, name, 'broken' if px < 0 else '%d pixels differ' % px, ' '.join(more)))
    print()
    f = groups.pop('fuzz', None)
    if f: print('fuzz     %d runs of random memory and touches under the sanitizers, %d failed' % (f[0] + f[3], f[3]))
    for g, w in groups.items(): print('%-8s %3d pictures, %d pixels differ in all, %d at most, %d failed' % (g, *w))
    print('RESULT %s: %d pictures, %d failed, limit %d pixels, %.0f s' % ('FAIL' if fails or not res else 'PASS', sum(w[0] for w in groups.values()), fails, LIMIT, time.time() - t0))
    return 1 if fails or not res else 0

if __name__ == '__main__': sys.exit(main())
