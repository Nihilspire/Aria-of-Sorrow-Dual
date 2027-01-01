"""linktest.py - the Link page's tabs, end card and tour, in headless Chromium with real touches.
    python3 tests/linktest.py drops|tabs|facts|frames|following|end|panel|tour|drawer|sky|here [size's name]      (needs drive.c dumps in ~/aos-work/t: e_*.bin, title.bin, t.kit)
Pictures hold game art: they go to ~/aos-work/lshots and stay on this computer."""
import json, os, sys
import am, linkpage
W = am.W; OUT = W + '/lshots'; os.makedirs(OUT, exist_ok=True)
SEEN = dict(linkpage.NOWATCH, last=[4, 1], kills=[i * 7 % 23 for i in range(113)]); FULL, EARLY, MID, KIT = (W + '/t/' + n for n in ('e_3131.bin', 'e_2625.bin', 'e_2725.bin', 't.kit'))
bad = []; n = 0; ONLY = sys.argv[2] if len(sys.argv) > 2 else ''
def ok(what, good, more=''):
    global n; n += 1
    if not good: bad.append(what); print('FAIL', what, more)
def buttons(pg): return pg.evaluate('__as.buttons()')
def at(pg, x, y):
    k = pg.evaluate("(function(){var c=document.getElementById('c'),r=c.getBoundingClientRect();return [r.width/c.width,r.height/c.height,r.left,r.top]})()")
    return x * k[0] + k[2], y * k[1] + k[3]
def spot(pg, label):
    b = [b for b in buttons(pg) if b['label'] == label]
    return at(pg, b[0]['x'] + b[0]['w'] / 2, b[0]['y'] + b[0]['h'] / 2) if b else None
class Fingers:
    """touches through the browser's own input, as a finger's arrive"""
    def __init__(s, pg): s.pg = pg; s.c = pg.context.new_cdp_session(pg); s.c.send('Emulation.setTouchEmulationEnabled', {'enabled': True, 'maxTouchPoints': 5})
    def send(s, kind, pts): s.c.send('Input.dispatchTouchEvent', {'type': kind, 'touchPoints': [{'x': p[0], 'y': p[1], 'id': i} for i, p in enumerate(pts)]})
    def tap(s, p): s.send('touchStart', [p]); s.send('touchEnd', [])
    def stroke(s, pts):
        s.send('touchStart', [pts[0]])
        for p in pts[1:]: s.send('touchMove', [p])
        s.send('touchEnd', [])
    def press(s, label, wait=330):
        p = spot(s.pg, label); ok('button ' + label, p is not None, [b['label'] for b in buttons(s.pg)])
        if p: s.tap(p); s.pg.wait_for_timeout(wait)
q = lambda pg: pg.evaluate('__as.quiet()')
hall = lambda pg: pg.evaluate("JSON.parse(localStorage.getItem('as.hall')||'[]')")
def state(pg, s, wait): pg.evaluate('__ew[0x10]=%d' % s); pg.wait_for_timeout(wait)            # 4 play, 6 the credits, 7 the story, 1 the title
def ending(pg): state(pg, 4, 300); state(pg, 6, 900)
def scribble(pg):
    s = q(pg)['sig']; return [at(pg, s['x'] + s['w'] * (0.2 + 0.05 * i), s['y'] + s['h'] * (0.4 + 0.15 * (i % 2))) for i in range(12)]

def tabs():
    for name, size, dump in (('small', (256, 240), FULL), ('thor', (310, 290), FULL), ('wide', (1080, 480), EARLY), ('tall', (540, 1200), EARLY), ('duo', (675, 776), FULL)):
        if ONLY not in ('', name): continue
        with linkpage.page(dump, SEEN, size, 1, kit=KIT) as pg:
            f = Fingers(pg)
            pg.screenshot(path=f'{OUT}/{name}_map.png'); f.press('PULL', 400); ok(name + ' opens', pg.evaluate('__as.drawer()')['t'] == 1)
            for t in ('Drops', 'Quest', 'Souls', 'Status'):
                f.press(t, 200); ok(f'{name} {t} tab', pg.evaluate('__as.tab()') == t.lower()); pg.screenshot(path=f'{OUT}/{name}_{t}.png')
            if name == 'duo':
                f.press('Drops', 200); f.press('Track', 200); ok('track', pg.evaluate("__calls.some(function(c){return c[0]==='target'})"))
            ok(name + ' errors', not pg.errors, pg.errors[:3])

def end(panel=False):
    """the card, the big field, SAVE, sign again, double taps, a palm, BACK, the app folding it; panel: SINGLE SCREEN, with the small box"""
    for name, size, whole in ((('panel', (494, 554), (944, 554)), ('duopanel', (741, 948), (1875, 925))) if panel else (('thor', (310, 290), (310, 290)), ('duo', (675, 776), (675, 776)), ('side', (266, 561), (944, 554)))):
        if ONLY not in ('', name): continue
        with linkpage.page(FULL, SEEN, size, 1, kit=KIT) as pg:
            f = Fingers(pg); go = lambda s, w=330: (pg.set_viewport_size({'width': s[0], 'height': s[1]}), pg.wait_for_timeout(w))
            pg.evaluate("Native.panelFull=function(o){__calls.push(['full',o]);};Native.panelCompact=function(o){__calls.push(['small',o]);};Native.panelOn=function(){return %s;}" % ('true' if panel else 'false'))
            calls = lambda: pg.evaluate("__calls.splice(0)")
            ending(pg); s = q(pg); ok(name + ' card', s['report'] and not s['pad'] and not s['closed'], s); pg.screenshot(path=f'{OUT}/end_{name}_1card.png')
            # nothing is drawn on the small field; a stroke begun on it opens the big one as the finger lifts
            p = scribble(pg); f.stroke(p[:4]); pg.wait_for_timeout(50); s = q(pg)
            ok(name + ' opens', s['pad'] and s['ink'] == 0, s); ok(name + ' asks for the screen', calls() == [['full', True]]); go(whole)
            pg.screenshot(path=f'{OUT}/end_{name}_2pad.png'); f.press('Save'); ok(name + ' save with no ink does nothing', q(pg)['pad'] and not hall(pg))
            # the palm: a second finger neither draws nor presses
            p = scribble(pg); sv = spot(pg, 'Save'); f.send('touchStart', [p[0]]); f.send('touchStart', [p[0], sv]); f.send('touchMove', [p[3], sv]); f.send('touchEnd', [p[3]]); f.send('touchEnd', [])
            pg.wait_for_timeout(50); s = q(pg); ok(name + ' palm', s['pad'] and s['ink'] == 1 and not hall(pg), s)
            f.press('Clear'); ok(name + ' clear', q(pg)['ink'] == 0)
            f.stroke(scribble(pg)); pg.wait_for_timeout(30); pg.screenshot(path=f'{OUT}/end_{name}_3ink.png')
            f.press('Back', 40); s = q(pg); ok(name + ' back keeps the ink', not s['pad'] and s['ink'] == 1 and not hall(pg)); calls(); go(size)
            pg.screenshot(path=f'{OUT}/end_{name}_4back.png'); f.press('Signature', 40); go(whole)
            pg.evaluate('onPadShut()'); go(size); s = q(pg); ok(name + ' folded by the app', not s['pad'] and s['ink'] == 1)
            f.press('Signature', 40); go(whole); calls(); f.stroke(scribble(pg))
            sv = spot(pg, 'Save'); f.tap(sv); f.tap(sv); pg.wait_for_timeout(40)      # straight after a stroke, and twice
            s = q(pg); h = hall(pg); ok(name + ' saved once', len(h) == 1 and h[0]['sig'].startswith('data:image/png') and not s['closed'], (len(h), s))
            if panel:
                ok(name + ' small box', s['small'] and not s['pad'], s); ok(name + ' asks for the box', calls() == [['small', True]]); go((222, 166)); pg.screenshot(path=f'{OUT}/end_{name}_5small.png')
                f.press('Card', 40); ok(name + ' box to card', not q(pg)['small'] and calls() == [['small', False]])
            else: ok(name + ' to the card', not s['pad'] and calls() == [['full', False]])
            go(size); pg.screenshot(path=f'{OUT}/end_{name}_6signed.png')
            f.press('Sign again', 40); go(whole); f.stroke(scribble(pg)); f.press('Save', 40); go((222, 166) if panel else size); ok(name + ' signed again: one card', len(hall(pg)) == 1)
            if panel: f.press('Card', 40); go(size)
            f.press('Close'); ok(name + ' closed', q(pg)['closed']); pg.screenshot(path=f'{OUT}/end_{name}_7closed.png')
            f.press('End card'); ok(name + ' comes back', not q(pg)['closed'])
            state(pg, 1, 300); ok(name + ' stays at the title', q(pg)['report']); f.press('Close'); state(pg, 4, 600); ok(name + ' gone in play', not q(pg)['report']); f.press('PULL', 400); f.press('Quest', 150); ok(name + ' tabs after it', pg.evaluate('__as.tab()') == 'quest')
            for kind in ('Signature',):                                              # the game quit with the field up: the app gets its page back
                state(pg, 6, 700); f.press(kind); calls(); pg.evaluate('__run=false'); pg.wait_for_timeout(300)
                s = q(pg); ok(name + ' quit', not s['pad'] and not s['report'] and ['full', False] in calls(), s)
            ok(name + ' errors', not pg.errors, pg.errors[:3])

def tour():
    with linkpage.page(FULL, SEEN, (675, 776), 1, tour=True, kit=KIT) as pg:
        f = Fingers(pg); steps = 0; pg.wait_for_timeout(1000); ok('not at once', not pg.evaluate('_linkTour().shown'))
        try: pg.wait_for_function('_linkTour().shown', timeout=30000)      # by itself after 45 calm ticks: 3 s, longer on a busy PC
        except Exception: pass                                             # never shown: 0 steps, failed below
        for i in range(20):
            b = [b['label'] for b in buttons(pg) if b['label'] in ('TOUR Next', 'TOUR Done')]
            if not b: break
            if i in (0, 3, 4, 5): pg.screenshot(path=f'{OUT}/tour{i}.png')
            steps += 1; f.press(b[0], 150)
        ok('tour ends and is marked', steps == len(pg.evaluate('_linkTour().steps')) and not pg.evaluate('__as.drawer()')['on'] and pg.evaluate("localStorage.getItem('as.tour')") == '1', steps)
        ok('tour errors', not pg.errors, pg.errors[:3])

def here():
    """DROPS begins on HERE (0.4), once for settings kept by 0.3 too (the rest of them stay); a filter picked after that is kept"""
    opts = lambda pg: pg.evaluate("JSON.parse(localStorage.getItem('as.opts'))")
    def again(pg, js=''):
        if js: pg.evaluate(js)
        pg.reload(); pg.wait_for_function('window.__as && __as.ram() !== undefined'); pg.wait_for_timeout(700)
    with linkpage.page(FULL, SEEN, (675, 776), 1, kit=KIT) as pg:
        f = Fingers(pg); ok('new: here', pg.evaluate('__as.opts().filter') == 'here')
        f.press('PULL', 400); f.press('Drops', 200); pg.screenshot(path=f'{OUT}/drops_here.png')
        again(pg, "localStorage.setItem('as.opts', JSON.stringify({reveal:false,marks:false,guide:true,zoom:1,tabSize:1,filter:'all',frame:'gold'}))")
        o = opts(pg); ok('kept by 0.3: here', pg.evaluate('__as.opts().filter') == 'here' and o['filter'] == 'here', o); ok('the rest stays', o['marks'] is False and o['tabSize'] == 1 and o['frame'] == 'gold', o)
        f.press('PULL', 400); f.press('Drops', 200); f.press('Filter', 200); ok('Filter picked', opts(pg)['filter'] == 'missing'); again(pg); ok('and kept', pg.evaluate('__as.opts().filter') == 'missing')
        ok('here errors', not pg.errors, pg.errors[:3])

def drawer():
    """the LINK panel (0.2): shut at first, slides from the right in about 260 ms, covers the map's taps, the button's call, a scene, the tour's return"""
    for name, size in (('small', (256, 240)), ('duo', (675, 776)), ('wide', (1080, 480))):
        if ONLY not in ('', name): continue
        with linkpage.page(FULL, SEEN, size, 1, kit=KIT) as pg:
            f = Fingers(pg); d = lambda: pg.evaluate('__as.drawer()'); zoom = lambda: pg.evaluate('__as.opts().zoom'); W_ = pg.evaluate('__as.size()[0]'); H_ = pg.evaluate('__as.size()[1]')
            ok(name + ' shut at first', not d()['on'] and d()['x'] == W_); ok(name + ' no tabs or FF on the map', not [b for b in buttons(pg) if b['label'] in ('Drops', 'Quest', 'Souls', 'Status', 'FF')])
            shot = lambda: pg.evaluate("document.getElementById('c').toDataURL()"); state(pg, 7, 1800); logo = shot()   # the logo fades in: done at 0.5 to 0.8 s, later on a busy PC
            state(pg, 4, 500)
            z = zoom(); f.tap(at(pg, W_ / 2, H_ / 2)); pg.wait_for_timeout(120); ok(name + ' map zooms', zoom() != z); f.tap(at(pg, W_ / 2, H_ / 2)); pg.wait_for_timeout(120); ok(name + ' and back', zoom() == z)
            pg.evaluate("window.__xs=[];window.__t0=performance.now();onDrawer();(function g(){var q=__as.drawer();__xs.push([performance.now()-__t0,q.x,q.t]);if(q.t<1&&performance.now()-__t0<2000)requestAnimationFrame(g);})()"); pg.wait_for_timeout(700)
            xs = pg.evaluate('__xs'); ok(name + ' slides', len(xs) > 4 and all(a[1] >= b[1] for a, b in zip(xs, xs[1:])) and xs[-1][2] == 1 and 200 < xs[-1][0] < 500, xs[-1])
            x = d()['x']; ok(name + ' some map stays', x >= 14, x)
            hid = [b['label'] for b in buttons(pg) if b['label'] in ('NEXT', 'FF', 'Drops') and b['x'] + b['w'] / 2 > x]; ok(name + ' no FF, no NEXT under it', 'FF' not in hid and 'NEXT' not in hid, hid)
            pg.evaluate("__as.setTab('status')"); f.tap(at(pg, (x + W_) / 2, H_ / 2)); pg.wait_for_timeout(120); ok(name + ' a tap on the panel leaves the map', zoom() == z and d()['on'])
            f.press('PULL', 60); pg.evaluate('onDrawer()'); pg.wait_for_timeout(500); ok(name + ' turned back half way', d()['on'] and d()['t'] == 1, d())
            state(pg, 7, 1800); pg.evaluate('onDrawer()'); ok(name + ' a scene: the logo, no pull tab', q(pg)['quiet'] and not [b for b in buttons(pg) if b['label'] == 'PULL'] and d()['on'])
            ok(name + ' the logo has the whole screen, panel open or shut', shot() == logo and not buttons(pg), [b['label'] for b in buttons(pg)]); pg.screenshot(path=f'{OUT}/{name}_quiet.png')
            state(pg, 4, 500); f.press('PULL', 500); ok(name + ' shuts', d()['t'] == 0 and d()['x'] == W_)
            # LINK MAP and LINK PANEL on one screen (0.14): what MainActivity tells the page, and what the page asks back
            pg.evaluate("window.__puts=[];window.__one=true;Native.panelOn=function(){return __one;};Native.panel=function(o){__puts.push(o);};0"); puts = lambda: pg.evaluate('__puts')
            def key(out): pg.evaluate('onPanelKey(%s)' % ('true' if out else 'false')); pg.wait_for_timeout(400)
            key(True); ok(name + ' LINK PANEL, the Link away: it comes with the panel open', d()['on'] and d()['t'] == 1 and puts() == [], (d(), puts()))
            key(False); ok(name + ' again: both away, the panel open till out of sight', d()['on'] and puts() == [False], (d(), puts()))
            pg.evaluate('onLinkOut(false)'); ok(name + ' then the arrow: the map', not d()['on'] and d()['t'] == 0, d())
            key(False); ok(name + ' LINK PANEL over the map: the panel comes', d()['on'] and d()['t'] == 1); key(False); ok(name + ' and goes, the map stays', not d()['on'] and puts() == [False], (d(), puts()))
            f.press('PULL', 400); pg.evaluate('onLinkOut(false)'); ok(name + ' left open by the pull tab: the arrow brings it as it was', d()['on']); pg.evaluate('onLinkOut(true)'); ok(name + ' LINK MAP: always the map', not d()['on'] and d()['t'] == 0)
            key(True); f.press('PULL', 400); key(False); ok(name + ' the pull tab in between: the panel comes', d()['on']); key(False); ok(name + ' and the map stays', not d()['on'] and puts() == [False], (d(), puts()))
            state(pg, 7, 1800); key(True); key(False); ok(name + ' in a scene: the Link comes and goes', puts() == [False, False], puts()); state(pg, 4, 500); pg.evaluate('onLinkOut(false)')
            key(True); pg.evaluate('__one=false'); key(False); ok(name + ' a screen of its own: the panel alone', not d()['on'] and puts() == [False, False], (d(), puts()))
            pg.evaluate('__one=true;_linkTourGo(0)'); key(True); pg.evaluate('_linkTourGo(-1)'); ok(name + ' brought during the tour: open after it', d()['on'], d()); pg.evaluate('onLinkOut(true)')
            ok(name + ' errors', not pg.errors, pg.errors[:3])

def sky():
    """the castle in the eclipse read from the ROM against the emulator's own video memory (t/title.bin: the title's background, or the file screen's)"""
    with linkpage.page(FULL, SEEN, (675, 776), 1, kit=KIT) as pg:
        got = pg.evaluate("(function(){var c=FG.sky();if(!c)return null;var d=c.getContext('2d').getImageData(0,0,c.width,c.height).data,n={},o=0;for(var i=0;i<d.length;i+=4){n[d[i]<<16|d[i+1]<<8|d[i+2]]=1;o+=d[i+3]===255;}return [c.width,c.height,Object.keys(n).length,o];})()")
        ok('castle picture', got and got[:2] == [240, 160] and got[2] > 12 and got[3] == 38400, got)
        # a ROM without it (a hack): the cloth alone, no error
        pg.evaluate("FG.sky=function(){return null;};MapArt.forget();__as.tick()"); ok('no picture: the cloth alone', not pg.errors, pg.errors[:2])

def facts():
    """what the page says of the real saves: the game's own numbers, the lists' totals, every enemy's card and every soul's, the bought maps, the Realm's own record"""
    CELLS = "(function(){var w=__as.world(),n=0;for(var k=0;k<w.kind.length;k++)if(__as.shown(k%FG.MW,Math.floor(k/FG.MW)))n++;return n;})()"
    for dump, want in ((MID, dict(map=63.2, level=39, souls=34, bosses=8)), (EARLY, dict(map=19.1, level=8, bosses=3)), (FULL, dict(map=100, level=82, souls=120, bosses=10))):
        with linkpage.page(dump, SEEN, (675, 776), 1, kit=KIT) as pg:
            nm = os.path.basename(dump); p = pg.evaluate('__as.progress()'); ok(nm + ' numbers', all(p[k] == v for k, v in want.items()), p)
            w = pg.evaluate('(function(){var w=__as.world();return {total:w.total,rooms:w.rooms.length,enemies:w.enemies.map(function(e){return [e.name,e.drops.length,e.hp];}),bosses:w.bosses.length,souls:Object.keys(w.souls).length};})()')
            ok(nm + ' world', w['total'] == 848 and w['bosses'] == 11 and w['souls'] == 120 and len(w['enemies']) == 113 and all(e[0] for e in w['enemies']), {k: v for k, v in w.items() if k != 'enemies'})
            ok(nm + ' steps', len(pg.evaluate('__as.steps()')) == 23 and all(s[0] for s in pg.evaluate('__as.steps()')))
            bad_ = pg.evaluate("(function(){var o=[];for(var i=0;i<113;i++){var c=__as.chances(i);for(var k in c)if(!(c[k]>=0&&c[k]<=100))o.push([i,k,c[k]]);__as.pick&&__as.pick(i);}return o;})()"); ok(nm + ' chances', not bad_, bad_)
            pg.evaluate('__as.drawer(true)')
            for k, m in enumerate((55, 24, 35, 6)):
                for i in range(m): pg.evaluate(f'__as.soul({k},{i})')
            ok(nm + ' every soul drawn', not pg.errors, pg.errors[:3])
            if dump == EARLY:                                                   # the shop's three maps
                pg.evaluate('__as.drawer(false)'); had = pg.evaluate(CELLS); n3 = []
                for k in range(3): pg.evaluate('__ew[0x132B1+%d]=1' % k); pg.wait_for_timeout(200); n3.append(pg.evaluate(CELLS))
                pg.evaluate('__ew.fill(0,0x132B1,0x132B4)'); pg.wait_for_timeout(200); ok('bought maps', had <= n3[0] < n3[1] < n3[2] and pg.evaluate(CELLS) < n3[0], (had, n3, pg.evaluate(CELLS)))
                ok('the count leaves them out', pg.evaluate('__as.progress()')['map'] == 19.1)
            if dump == FULL:                                                    # in the Realm: its own map, kept by the page
                pg.evaluate('__as.drawer(false)')
                for x, y in ((0, 0), (1, 0)):
                    r = pg.evaluate("(function(){var r=__as.world().rooms.filter(function(r){return r.a===11&&r.y>=FG.REALM&&r.cells.length;});return r.map(function(v){return [v.q,v.cells[0][0],v.cells[0][1]];});})()")[x * 3]
                    pg.evaluate("(function(q,cx,cy){__ew[0x9E]=11;__ew[0x9F]=q;var v=cx|cy<<7;__ew[0x8C]=v&255;__ew[0x8D]=v>>8;for(var i=0;i<12;i++)__ew[0xA094+i]=0;for(i=0;i<8;i++)__ew[0x524+i]=0;__ew[0x526]=100;__ew[0x52A]=100;})(%d,%d,%d)" % tuple(r)); pg.wait_for_timeout(300)
                    ok('the Realm cell', pg.evaluate('__as.cell()') == r[1:], (r, pg.evaluate('__as.cell()'))); ok('the Realm shown', pg.evaluate('__as.shown(%d,%d)' % tuple(r[1:])))
                pg.screenshot(path=OUT + '/realm_map.png'); ok('kept', len(pg.evaluate("Object.keys(JSON.parse(localStorage.getItem('as.realm')).c)")) == 2)
            ok(nm + ' errors', not pg.errors, pg.errors[:3])

def frames():
    """the map's borders (0.24): each one its own, drawn at every size, chosen from the menus, and never under the words or over the map"""
    for name, size in (('small', (256, 240)), ('thor', (310, 290)), ('wide', (1080, 480)), ('tall', (540, 1200)), ('duo', (675, 776))):
        if ONLY not in ('', name): continue
        with linkpage.page(FULL, SEEN, size, 1, kit=KIT) as pg:
            fs = pg.evaluate('MapArt.FRAMES'); seen = set(); ok(name + ' four borders', fs == ['chain', 'scroll', 'bat', 'pewter'], fs)
            for f in fs:
                pg.evaluate("onMenu({opts:{frame:'%s'}})" % f); pg.wait_for_timeout(120)
                r = pg.evaluate("""(f)=>{var c=document.getElementById('c'),w=c.width,h=c.height,F=MapArt.frame(w,h,f),d=F.getContext('2d').getImageData(0,0,w,h).data,e=MapArt.shade(w,h,f).getContext('2d').getImageData(0,0,w,h).data,I=MapArt.INSET,K=MapArt.CORNER,ink=0,inWords=0,inMap=0,gaps=0,sum=0,x,y;
                  for(y=0;y<h;y++)for(x=0;x<w;x++){var a=d[(y*w+x)*4+3];if(!a)continue;ink++;sum=(sum*31+d[(y*w+x)*4]+d[(y*w+x)*4+1]*3+d[(y*w+x)*4+2]*7)%1000000007;
                    if(x>=K+6&&x<w-K-6&&(y>=I+3&&y<I+10||y>=h-I-12&&y<h-I-4))inWords++;if(x>=K+2&&x<w-K-2&&y>=I+3&&y<h-I-3||y>=K+2&&y<h-K-2&&x>=I+3&&x<w-I-3)inMap++;}
                  for(x=0;x<w;x++){var any=0;for(y=0;y<I;y++)any|=d[(y*w+x)*4+3]|e[(y*w+x)*4+3];if(!any)gaps++;}
                  return {ink:ink,words:inWords,map:inMap,gaps:gaps,sum:sum,saved:JSON.parse(localStorage.getItem('as.opts')).frame};}""", f)
                ok(f'{name} {f}: drawn all round, clear of the words and the map', r['ink'] > 2000 and not r['words'] and not r['map'] and not r['gaps'], r); ok(f'{name} {f} kept', r['saved'] == f, r); seen.add(r['sum'])
            ok(name + ' each its own', len(seen) == 4, seen); ok(name + ' an unknown one is the first', pg.evaluate("MapArt.frame(300,300,'x')===MapArt.frame(300,300,'chain')")); ok(name + ' errors', not pg.errors, pg.errors[:3])

def following():
    """Next's mark (0.24): for every target, at both zooms, it is the square in the clear or an arrow in the clear pointing at it; never under the frame's corners, the words or the pull tab"""
    for name, size in (('small', (256, 240)), ('thor', (310, 290)), ('duo', (675, 776))):
        if ONLY not in ('', name): continue
        with linkpage.page(EARLY, SEEN, size, 1, kit=KIT) as pg:
            f = Fingers(pg); pg.evaluate("onMenu({opts:{zoom:2,frame:'chain'}})"); pg.wait_for_timeout(120); f.press('NEXT', 150); seen = set(); shots = 0
            w, h, K = pg.evaluate("[document.getElementById('c').width,document.getElementById('c').height,MapArt.CORNER]"); steps = pg.evaluate("__as.route().map(function(o){return o.x!=null&&o.y<FG.REALM;})"); ok(name + ' targets', sum(steps) >= 15, steps)
            for z in (1, 2):
                pg.evaluate("onMenu({opts:{zoom:%d}})" % z)
                for k, there in enumerate(steps):                               # every target in the order Next leads, those before it done
                    if not there: continue
                    pg.evaluate("(k)=>{__as.route().forEach(function(o,i){o.done=function(){return i<k;};});__as.tick();}", k); pg.wait_for_timeout(90)
                    if pg.evaluate('__as.nextMark()') is None: f.press('NEXT', 90)
                    m = pg.evaluate('__as.nextMark()'); ok(f'{name} x{z} target {k} has a mark', m is not None)
                    if not m: continue
                    seen.add(bool(m.get('far'))); r = 6 if m.get('far') else -6
                    ok(f'{name} x{z} target {k} in the clear', 13 <= m['x'] <= w - 13 and 24 <= m['y'] <= h - 24 and not ((m['x'] < K + r or m['x'] > w - K - r) and (m['y'] < K + r or m['y'] > h - K - r)), (m, w, h))
                    if m.get('far') and shots < 6:
                        shots += 1; t = pg.evaluate("new Promise(function(d){var n=0,i=setInterval(function(){var c=document.getElementById('c'),m=__as.nextMark(),p=c.getContext('2d').getImageData(m.x,m.y,1,1).data;if(p[0]>200&&p[2]<120||++n>60){clearInterval(i);d(n);}},16);})")
                        ok(f'{name} x{z} target {k}: the arrow is drawn', t <= 60, t); pg.screenshot(path=f'{OUT}/{name}_arrow{shots}.png')
            ok(name + ' the square came up' + (' and the arrow' if name != 'duo' else ''), True in seen and False in seen if name != 'duo' else False in seen, seen); print(name, 'kinds of mark', seen); e = [x for x in pg.errors if 'willReadFrequently' not in x]; ok(name + ' errors', not e, e[:3])

def drops():
    """DROPS lists the area you're in and nothing else (the DS Duals' way): every area against the rooms' own lists, no boss before it's met, FILTER, a row picked, a drop tracked elsewhere"""
    for name, size in (('small', (256, 240)), ('thor', (310, 290)), ('duo', (675, 776)), ('wide', (1080, 480)), ('tall', (540, 1200))):
        if ONLY not in ('', name): continue
        with linkpage.page(FULL, SEEN, size, 1, kit=KIT) as pg:
            f = Fingers(pg); f.press('PULL', 400); f.press('Drops', 200); pg.screenshot(path=f'{OUT}/area_{name}.png'); d = lambda: pg.evaluate('__as.drops()'); names = lambda: [b['label'] for b in buttons(pg)]
            r = d(); ok(name + ' an area, a card from it', r['ids'] and r['card'] in r['ids'], r); ok(name + ' one FILTER, no ALL or HERE', 'Filter' in names() and not {'All', 'Here'} & set(names()), names())
            if name == 'duo':
                bad_ = pg.evaluate("""()=>{var H=__as,w=H.world(),r=H.ram(),o=[],n=0,seen=[],by={},save=__watch.kills;
                  w.rooms.forEach(function(q){var k=q.a;if(q.a<0||!q.cells.length)return;(by[k]=by[k]||[]).push(q);});
                  Object.keys(by).forEach(function(k){by[k].slice(0,3).forEach(function(q){r.area=q.a;r.room=q.q;
                    var s=H.drops(),want=w.enemies.filter(function(e){return e.drops.length&&e.rooms.some(function(i){var q=w.rooms[i];return q.a==k;});});n++;seen.push(s.ids.length);
                    if(String(s.key)!==String(k))o.push(['area',k,s.key]);
                    s.ids.forEach(function(i){if(!want.some(function(e){return e.id===i;})&&q.enemies.indexOf(i)<0&&__watch.here.indexOf(i)<0)o.push(['not from here',k,i]);});
                    want.forEach(function(e){if(!e.boss&&s.ids.indexOf(e.id)<0)o.push(['left out',k,e.id]);});
                    if(s.ids.length&&s.ids.indexOf(s.card)<0)o.push(['card',k,s.card]);});});
                  return {bad:o,areas:Object.keys(by).length,rooms:n,most:Math.max.apply(null,seen),all:w.enemies.length};}""")
                ok('every area', not bad_['bad'] and bad_['areas'] >= 10 and bad_['most'] < bad_['all'] / 2, bad_); print('areas', bad_['areas'], 'rooms', bad_['rooms'], 'most enemies', bad_['most'], 'of', bad_['all'])
                b = pg.evaluate("""()=>{var H=__as,w=H.world(),r=H.ram(),k=__watch.kills,o=[];
                  w.enemies.filter(function(e){return e.boss&&e.drops.length;}).forEach(function(e){var h=e.rooms.map(function(i){return w.rooms[i];}).filter(function(q){return q.a>=0;})[0];if(!h)return;
                    var q=w.rooms.filter(function(q){return q.cells.length&&q.a===(function(q){return q.a;})(h)&&q.enemies.indexOf(e.id)<0;})[0];if(!q)return;r.got[0x1E]=0;r.got[0x1F]=0;r.area=q.a;r.room=q.q;
                    H.setWatch(k.map(function(){return 0;}));var a=H.drops().ids.indexOf(e.id)>=0;H.setWatch(k.map(function(){return 1;}));var c=H.drops().ids.indexOf(e.id)>=0;H.setWatch(k);o.push([e.id,a,c]);});return o;}""")
                ok('a boss only once met', all(x[1:] == [False, True] for x in b), b); print('bosses that leave something', len(b))
            pg.wait_for_timeout(200); r = d()
            lst = pg.evaluate("__as.listBox('drops')")
            if len(r['ids']) > 1:                                                  # the first row: it becomes the card, and leaves the rows
                f.tap(at(pg, lst['x'] + lst['w'] / 3, lst['y'] + 8)); pg.wait_for_timeout(200); s = d(); first = [i for i in r['ids'] if i != r['card']][0]; ok(name + ' a row picked', s['card'] == first and s['ids'] == r['ids'], (r, s, first))
            ok(name + ' room for a row', lst['h'] >= 23, lst)
            f.press('Filter', 200); s = d(); ok(name + ' FILTER', set(s['shown']) <= set(s['ids']) and pg.evaluate("JSON.parse(localStorage.getItem('as.opts')).filter") == 'missing', s); pg.screenshot(path=f'{OUT}/area_{name}_missing.png')
            f.press('No soul yet', 200); ok(name + ' and off', d()['shown'] == s['ids'] and pg.evaluate("JSON.parse(localStorage.getItem('as.opts')).filter") == 'here')
            # a drop tracked from another area: its line and STOP stay, the card is still from here
            far = pg.evaluate("()=>{var H=__as,s=H.drops().ids,e=H.world().enemies.filter(function(e){return e.drops.length&&!e.boss&&s.indexOf(e.id)<0;})[0],d=e.drops[0];__watch.t=[e.id,d.id==null?d[0]:d.id,4,0,-1];return e.id;}"); pg.wait_for_timeout(700)
            s = d(); ok(name + ' tracked elsewhere', s['card'] in s['ids'] and far not in s['ids'] and names().count('Stop') == 1, (s, names())); pg.screenshot(path=f'{OUT}/area_{name}_far.png')
            pg.evaluate('__calls.splice(0)'); f.press('Stop', 100); ok(name + ' STOP', ['target', 0, 0] in pg.evaluate('__calls'), pg.evaluate('__calls'))
            pg.evaluate("localStorage.setItem('as.opts', JSON.stringify({v:1,filter:'all',zoom:2,frame:'bat'}))"); pg.reload(); pg.wait_for_function('window.__as && __as.ram() !== undefined'); pg.wait_for_timeout(500)
            o = pg.evaluate('__as.opts()'); ok(name + ' ALL kept from before: the area, the rest as it was', o['filter'] == 'here' and o['zoom'] == 2 and o['frame'] == 'bat', o)
            ok(name + ' errors', not pg.errors, pg.errors[:3])

{'following': following, 'frames': frames, 'drops': drops, 'tabs': tabs, 'drawer': drawer, 'sky': sky, 'facts': facts, 'end': end, 'panel': lambda: end(True), 'tour': tour, 'here': here}[sys.argv[1]]()
print(sys.argv[1], 'PASS' if not bad else 'FAILED %d' % len(bad), n, 'checks')
sys.exit(bool(bad))
