/* link.js - Aria of Sorrow Dual's Link screen: the MAP (the whole castle), and in the panel DROPS (what each enemy leaves, its chances and the one
 * you're after), QUEST (bosses, the souls that open the way, items by area), SOULS (all of them and who gives them) and STATUS. Everything is read
 * from the player's ROM (aosgfx.js) and the game's memory (RAM-MAP.md); the kills are counted by native/aoswatch.c.
 * Draws at about the GBA's resolution and lets CSS scale it up with nearest-neighbour. */
(function () {
  'use strict';
  var G = FG;
  var DUAL = !!(window.Native && Native.dual);
  var cv = document.getElementById('c'), ctx = cv.getContext('2d');
  var W = 256, H = 240, layout = {}, tabs = ['drops', 'quest', 'souls', 'status'], tab = 'drops', MA = window.MapArt, buttons = [];
  var store = window.localStorage || { getItem: function () { return null; }, setItem: function () {} };
  function load(k, d) { try { var v = JSON.parse(store.getItem(k)); return v == null ? d : v; } catch (e) { return d; } }
  function save(k, v) { try { store.setItem(k, JSON.stringify(v)); } catch (e) {} }
  var OPTS = { reveal: false, marks: true, guide: true, zoom: 1, tabSize: 0, filter: 'here', frame: 'chain' }, opts = load('as.opts', {});
  if (!opts.v) { opts.v = 1; opts.filter = 'here'; save('as.opts', opts); }        // 0.4: DROPS begins on HERE. Until 0.3 any setting changed kept ALL with it, so once, for everyone
  if (opts.filter !== 'missing') opts.filter = 'here';        // DROPS is the area's alone, as the DS Duals': ALL is gone
  for (var ok0 in OPTS) if (opts[ok0] == null) opts[ok0] = OPTS[ok0];
  tab = load('as.tab', 'drops'); if (tabs.indexOf(tab) < 0) tab = 'drops';
  var tickN = 0, ram = null, watch = null, romOk = false, world = null, C = G.C;

  // RAM spec: name, address, bytes. Every address is in RAM-MAP.md.
  var FIELDS = [['state', 0x2000010, 1], ['sub', 0x2000064, 1], ['place', 0x200008C, 2], ['roomB', 0x200009E, 4], ['time', 0x20000AC, 4], ['vis', 0x20000B4, 0x280], ['opened', 0x200033C, 4],
                ['got', 0x2000360, 32], ['rush', 0x20004CC, 1], ['pos', 0x2000524, 8], ['cam', 0x200A094, 12], ['sum', 0x20131EE, 12], ['num', 0x2013266, 0x12F], ['known', 0x20133A0, 16]];
  var SPEC = FIELDS.map(function (f) { return '0' + f[1].toString(16) + ':' + f[2]; }).join(',');
  function parse(hex) {
    var o = 0, r = {};
    FIELDS.forEach(function (f) { var a = new Uint8Array(f[2]); for (var i = 0; i < f[2]; i++, o += 2) a[i] = parseInt(hex.substr(o, 2), 16); r[f[0]] = a; });
    var n = r.num, b = function (a) { return n[a - 0x66]; }, u = function (a) { return n[a - 0x66] | n[a - 0x65] << 8; }, s = function (a, i) { var v = a[i] | a[i + 1] << 8; return v & 0x8000 ? v - 65536 : v; };
    r.game = r.state[0]; r.inPlay = r.game === 4 || r.game === 8;                  // 8: the boss rush
    r.area = r.roomB[0]; r.room = r.roomB[1]; r.hard = !!(r.roomB[3] & 0xF0);
    r.frames = (r.time[0] | r.time[1] << 8 | r.time[2] << 16 | r.time[3] << 24) >>> 0;
    r.x = s(r.cam, 6) + s(r.pos, 2); r.y = s(r.cam, 10) + s(r.pos, 6);              // Soma in the room: the camera's corner, and where he is on the screen
    r.julius = b(0x66) === 1; r.wear = [b(0x68), b(0x69), b(0x6A), b(0x6B), b(0x6C), b(0x6D)];     // weapon, red, blue, yellow, body, the other thing worn; FF: none
    r.level = b(0x79); r.hp = u(0x7A); r.mp = u(0x7C); r.maxHp = u(0x7E); r.maxMp = u(0x80);
    r.exp = (u(0x8C) | u(0x8E) << 16) >>> 0; r.gold = (u(0x90) | u(0x92) << 16) >>> 0;
    r.atk = s(r.sum, 0); r.def = s(r.sum, 2); r.str = s(r.sum, 4); r.con = s(r.sum, 6); r.int = s(r.sum, 8); r.lck = s(r.sum, 10);
    return r;
  }
  function got(f) { return !!(ram && ram.got[f >> 3] >> (f & 7) & 1); }                // a pickup taken
  function beaten(f) { return !!(ram && (ram.got[0x1E] | ram.got[0x1F] << 8) >> f & 1); }
  // The map's cells, two words a row for each half: walked in, then revealed (which the game's map draws grey, and its RATE counts)
  function visBit(x, y, w) { return !!(ram.vis[y * 8 + w * 4 + (x >> 5) * 0x140 + ((x & 31) >> 3)] >> (x & 7) & 1); }
  function seen(x, y) { return y < G.REALM && visBit(x, y, 0); }
  function nib(a, k) { return ram.num[a - 0x66 + (k >> 1)] >> (k & 1) * 4 & 15; }
  /** How many are held: items from their counts, souls from their half bytes (two sets, which the game adds up) */
  function held(id) {
    if (!ram) return 0;
    var s = G.soulOf(id); if (!s) return id < 1 ? 0 : ram.num[(id <= 136 ? 0x94 : 0) - 0x66 + id - 1];
    var k = s[1] - 1; return s[0] === 3 ? (nib(0x192, k) ? 1 : 0) : nib([0x11C, 0x154, 0x16E][s[0]], k) + nib([0x138, 0x161, 0x180][s[0]], k);
  }
  function have(id) { return held(id) > 0; }
  function roomNow() { return world.rooms.filter(function (r) { return r.a === ram.area && r.q === ram.room; })[0] || null; }
  function cellNow() {
    if (ram.game !== 4) return null;
    var x = ((ram.place[0] | ram.place[1] << 8) & 127) + (ram.x >> 8), y = ((ram.place[0] | ram.place[1] << 8) >> 7 & 127) + (ram.y >> 8);
    return x >= 0 && y >= 0 && x < G.MW && y < G.MH && world.kind[y * G.MW + x] ? [x, y] : null;
  }

  // ------------------------------------------------------------------ ROM
  function loadRom() {
    if (!window.Native) return;
    if (G.init(function (o, l) { return Native.rom(o, l); })) { world = G.world(); romOk = true; }
  }
  window.onRom = function () { romOk = false; loadRom(); kitPic = undefined; mapKey = ''; MA.forget(); draw(); };
  window.onSession = function () {};
  window.onLayout = function () { resize(); };
  window.onDev = function () { draw(); };
  /** The screen look (0.8), LCD grid or CRT, as it changes in the menus; Native.screen has it as the page loads */
  window.onScreen = function (k) { AosScreen.set(k); draw(); };
  if (window.Native && Native.screen) AosScreen.set(Native.screen());
  /** From the menus (menu.js setLink and LINK TOUR, through Host.tellLink): {opts: {name: value}} or {tour: true} */
  window.onMenu = function (m) {
    if (typeof m === 'string') { try { m = JSON.parse(m); } catch (e) { return; } }
    if (!m) return;
    if (m.opts) { for (var k in m.opts) if (k in OPTS) opts[k] = m.opts[k]; mapKey = ''; mapPan.x = mapPan.y = 0; save('as.opts', opts); }
    if (m.tour && DUAL) { tourAsked = true; tourBegin(); }
    resize();
  };

  // ------------------------------------------------------------------ layout: the tabs at the foot, the pane above them
  function resize() {
    // the page's view is 0 x 0 while it's hidden: the size stays as it was, or the page's own to begin with
    var none = !(innerWidth >= 1 && innerHeight >= 1);
    if (none && layout.pane) return;
    var r = none ? 256 / 240 : Math.max(0.25, Math.min(8, innerWidth / innerHeight));
    var d = window.devicePixelRatio || 1, pw = Math.round(innerWidth * d), ph = Math.round(innerHeight * d), n = Math.floor(Math.min(ph / 240, pw / 256));
    if (!none && n >= 1) {                             // whole screen pixels per page pixel, so the letters stay even
      W = Math.floor(pw / n); H = Math.floor(ph / n);
      cv.style.width = (W * n / d) + 'px'; cv.style.height = (H * n / d) + 'px';
      cv.style.left = Math.floor((pw - W * n) / 2) / d + 'px'; cv.style.top = Math.floor((ph - H * n) / 2) / d + 'px';
    } else {
      cv.style.width = cv.style.height = cv.style.left = cv.style.top = '';
      if (r >= 256 / 240) { H = 240; W = Math.max(256, Math.round(240 * r)); } else { W = 256; H = Math.round(256 / r); }
    }
    cv.width = W; cv.height = H;
    ctx.imageSmoothingEnabled = false;
    var tabH = Math.round(14 * ([1, 1.4, 1.8][opts.tabSize] || 1));      // TAB SIZE, under SETTINGS > LINK PANEL
    layout = { tabY: H - tabH, tabH: tabH, pane: true };
    draw();
  }
  addEventListener('resize', resize);

  // ------------------------------------------------------------------ polling
  var played = false, lastRam = null, endSeen = false;
  function tick() {
    tickN++;
    if (!romOk && window.Native && tickN % 15 === 1) loadRom();
    var hex = window.Native && Native.running() ? Native.mem(SPEC) : '';
    ram = hex ? parse(hex) : null;
    if (ram && Native.watch) { try { watch = JSON.parse(Native.watch()); } catch (e) { watch = null; } } else if (!ram) watch = null;
    // an ending: the game goes from play to its credits (state 6). The card shows how things stood in the last of the play
    if (!ram) { played = endSeen = false; lastRam = null; }
    else if (ram.inPlay) { played = ram.game === 4; endSeen = false; if (ram.maxHp) lastRam = ram; realmTick(); }
    else if (ram.game === 6) { if (played && lastRam) endSeen = true; }
    else if (ram.game === 1 || ram.game === 2) played = false;
    stepQuiet();
    if (watch && watch.last[1] !== lastSeq) { killedAt = lastSeq >= 0 ? hereKey() : null; lastSeq = watch.last[1]; if (watch.last[0] >= 0 && !(watch.t[1])) pickedEnemy = -1; }
    tourTick();
    draw();
  }

  // ------------------------------------------------------------------ the quiet screen (Dual Playbook 05)
  // Outside play the page is the title's logo, dimmed, and nothing else: no game, the title, file select, the story, a game over, the credits.
  // The game's own menus and its talks aren't: the page stays as it was.
  var quiet = true, quietRun = 99, QUIET_AFTER = 4, logoBox = null;
  function quietKind(r) { return !r ? 2 : !r.inPlay || !r.maxHp ? 1 : 0; }
  function stepQuiet() {
    var k = quietKind(ram);
    quietRun = k === 0 ? 0 : quietRun + 1;
    quiet = k !== 0 && (k === 2 || quietRun >= QUIET_AFTER || (quiet && quietRun > 0));
  }

  // ------------------------------------------------------------------ drawing
  var lists = [];
  function draw() { drawPage(); AosScreen.show(cv); }
  function drawPage() {
    if (!romOk) { ctx.fillStyle = '#000'; ctx.fillRect(0, 0, W, H); buttons = []; return; }
    buttons = []; lists = []; mapBox = null; sigBox = null; logoBox = null; tourBox = {}; tourShown = false;
    wall();
    var ending = endSeen && !!ram && (quiet || !!report);
    if (!endSeen) { report = null; reportClosed = false; if (endPad) setFull(false); if (endSmall) setSmall(false); }
    if (ending && !reportClosed) missionReport();
    else if (quiet) quietScreen();
    else {
      tourApply();
      drawMap();
      drawPanel();
    }
    if (tourLive()) drawTour();
    // the pause menu is up: the game isn't answering, so the last view stays at 40%
    if (DUAL && Native.paused && Native.paused()) { ctx.fillStyle = 'rgba(0,0,0,0.6)'; ctx.fillRect(0, 0, W, H); }
  }
  function fill(x, y, w, h, c) { ctx.fillStyle = c; ctx.fillRect(x, y, w, h); }
  function quietScreen() {
    fill(0, 0, W, H, 'rgba(0,0,0,0.45)');
    titlePic();
    var K = window.AosKit, L = K && K.logo ? K.logo() : null;
    ctx.save(); ctx.globalAlpha = 0.5;
    if (L) {
      var s = Math.max(1, Math.min(3, Math.floor(Math.min((W - 16) / L.w, (H - 16) / L.h))));
      var x = Math.round((W - L.w * s) / 2), y = Math.round((H - L.h * s) / 2);
      ctx.drawImage(L.cv, x, y, L.w * s, L.h * s);
      logoBox = { x: x, y: y, w: L.w * s, h: L.h * s, s: s, kit: true };
    } else {
      var nm = 'Aria of Sorrow', tw = G.width(nm) * 2;
      G.textC(ctx, nm, W / 2, Math.round(H / 2 - 7), C.cyan, 2);
      logoBox = { x: Math.round((W - tw) / 2), y: Math.round(H / 2 - 7), w: tw, h: 14, s: 2, kit: false };
    }
    ctx.restore();
    if (endSeen && report && reportClosed) { var ew = G.width('End card') + 14; bigButton('End card', (W - ew) >> 1, layout.tabY - 22, ew, 16, false, function () { reportClosed = false; endAt = ms(); }); }
  }
  function tabBox(x, y, w, h, on) {
    fill(x + 1, y + 1, w - 2, h - 1, on ? C.blue : C.navy);
    ctx.fillStyle = on ? C.cyan : C.cyan4; ctx.fillRect(x + 1, y + 1, w - 2, 1); ctx.fillRect(x + 1, y + 1, 1, h - 1); ctx.fillRect(x + w - 2, y + 1, 1, h - 1);
  }
  /** The wall behind everything: night, a little lighter toward the ground. */
  var wallC = null;
  function wall() {
    if (!wallC || wallC.height !== H) {
      wallC = G.canvas(8, H); var x = wallC.getContext('2d');
      for (var y = 0; y < H; y++) { var t = y / H * 6, i = Math.floor(t), d = (t - i) > 0.75; for (var k = 0; k < 8; k++) { var v = i + (d && (k + y) & 1 ? 1 : 0); x.fillStyle = 'rgb(' + (v * 2) + ',' + (v * 2) + ',' + (16 + v * 8) + ')'; x.fillRect(k, y, 1, 1); } }
    }
    ctx.fillStyle = ctx.createPattern(wallC, 'repeat'); ctx.fillRect(0, 0, W, H);
  }
  /** A window in the game's menus' style: deep blue, a silver-blue edge with cut corners. */
  function panel(x, y, w, h) {
    fill(x + 1, y + 1, w - 2, h - 2, C.navy);
    ctx.fillStyle = C.cyan4; ctx.fillRect(x + 2, y, w - 4, 1); ctx.fillRect(x + 2, y + h - 1, w - 4, 1); ctx.fillRect(x, y + 2, 1, h - 4); ctx.fillRect(x + w - 1, y + 2, 1, h - 4);
    ctx.fillStyle = C.cyan; ctx.fillRect(x + 1, y + 1, 1, 1); ctx.fillRect(x + w - 2, y + 1, 1, 1); ctx.fillRect(x + 1, y + h - 2, 1, 1); ctx.fillRect(x + w - 2, y + h - 2, 1, 1); ctx.fillRect(x + 2, y, 8, 1); ctx.fillRect(x + w - 10, y + h - 1, 8, 1);
  }
  function headBar(x, y, w, left, right, col) {
    fill(x, y, w, 11, C.blue3); fill(x, y + 10, w, 1, C.cyan4);
    if (right) G.textR(ctx, right, x + w - 4, y + 2, C.white);
    G.text(ctx, G.fit(left, w - 12 - (right ? G.width(right) : 0)), x + 4, y + 2, col || C.yellow);
  }
  function pad(n, w) { n = String(n); while (n.length < w) n = '0' + n; return n; }
  function clock(f) { var s = Math.floor(f / 60); return Math.floor(s / 3600) + ':' + pad(Math.floor(s / 60) % 60, 2) + ':' + pad(s % 60, 2); }
  function small(label, x, y, w, on, fn) {
    fill(x, y, w, 11, on ? C.gold : C.cyan4); fill(x + 1, y + 1, w - 2, 9, on ? C.plum : C.navy);
    G.textC(ctx, label, x + w / 2, y + 2, on ? C.yellow : C.white);
    buttons.push({ x: x, y: y - 1, w: w, h: 13, fn: fn, label: label });
  }
  /** Rows that scroll by a drag: n rows of h pixels in a box; row(i, y) draws one. The list keeps its place in at[key]. */
  var at = {}, listDrag = null;
  function list(key, x, y, w, h, n, rh, row, tap) {
    var all = n * rh, top = at[key] = Math.max(0, Math.min(at[key] || 0, Math.max(0, all - h)));
    ctx.save(); ctx.beginPath(); ctx.rect(x, y, w, h); ctx.clip();
    for (var i = Math.floor(top / rh); i < n && i * rh < top + h; i++) row(i, y + i * rh - top);
    ctx.restore();
    if (all > h) { fill(x + w - 2, y, 2, h, C.blue3); fill(x + w - 2, y + Math.round(top / all * h), 2, Math.max(6, Math.round(h * h / all)), C.cyan4); }
    lists.push({ key: key, x: x, y: y, w: w, h: h, tap: tap ? function (yy, xx) { var k = Math.floor((yy - y + top) / rh); if (k >= 0 && k < n) tap(k, xx); } : null });
  }

  // ------------------------------------------------------------------ MAP: the whole castle, as the game's own map screen draws it
  var mapBox = null, mapPan = { x: 0, y: 0 }, mapDrag = null, mapKey = '', mapPic = null, EXT = {};
  // The Chaotic Realm: the game shows no map there and keeps no record of its rooms, so the page keeps its own, for the game it saw them in
  var realm = load('as.realm', null); if (!realm || !realm.c) realm = { t: 0, c: {} };
  function realmTick() {
    if (!ram || ram.game !== 4 || ram.sub[0] !== 1 || !world) return;
    var here = cellNow();
    if (ram.frames < realm.t - 36000 && Object.keys(realm.c).length) { realm = { t: ram.frames, c: {} }; save('as.realm', realm); }      // another game, ten minutes and more behind
    if (!here || here[1] < G.REALM) return;
    var k = here[1] * G.MW + here[0]; if (!realm.c[k]) { realm.c[k] = 1; realm.t = Math.max(realm.t, ram.frames); save('as.realm', realm); }
  }
  function inRealm() { return !!ram && ram.area === 11; }
  /** Cells a map from Hammer's shop fills in: 1 the first two areas, 2 the Dance Hall, 3 the Floating Garden; five it leaves out */
  function bought(k) { var a = world.area[k], m = a < 2 ? 30 : a === 3 ? 31 : a === 5 ? 32 : 0; return a >= 0 && m > 0 && have(m) && !world.hidden[k]; }
  function been(x, y) { return y >= G.REALM ? !!realm.c[y * G.MW + x] : seen(x, y); }
  function shown(x, y) { if (x < 0 || y < 0 || x >= G.MW || y >= G.MH) return false; var k = y * G.MW + x; return !!world.kind[k] && (opts.reveal || been(x, y) || (y < G.REALM && visBit(x, y, 1)) || bought(k)); }
  /** The game's own RATE: every revealed bit there is, of 848 (an edited save can say more than 100) */
  function mapDone() { var n = 0; for (var y = 0; y < 40; y++) for (var x = 0; x < G.MW; x++) if (visBit(x, y, 1)) n++; return Math.floor(n * 1000 / world.total) / 10; }
  /** Items to find: [taken, all], for an area or the castle. Money isn't counted; what only Hard has counts on Hard. */
  function itemsDone(a) { var n = 0, t = 0; world.items.forEach(function (u) { if (!u.id || (u.hard && !ram.hard) || (a != null && u.a !== a)) return; t++; if (got(u.f)) n++; }); return [n, t]; }
  /** The cells there are, of the castle or of the Realm: x, y, w, h. */
  function ext() {
    var z = inRealm() ? 1 : 0; if (EXT[z]) return EXT[z];
    var x0 = 64, y0 = 64, x1 = 0, y1 = 0;
    for (var i = z ? G.REALM * G.MW : 0; i < (z ? G.MH : G.REALM) * G.MW; i++) if (world.kind[i]) { var x = i % G.MW, y = Math.floor(i / G.MW); if (x < x0) x0 = x; if (x > x1) x1 = x; if (y < y0) y0 = y; if (y > y1) y1 = y; }
    return (EXT[z] = { x: x0, y: y0, w: x1 - x0 + 1, h: y1 - y0 + 1 });
  }
  /** The still map, n pixels a cell, made again only when what's on it changes. A cell's lines are its left and top; the next cell's close it. */
  function mapStill(n) {
    var k = [n, opts.reveal, inRealm(), have(30), have(31), have(32), Object.keys(realm.c).length].join() + ':' + Array.prototype.join.call(ram.vis, '') + ':' + Array.prototype.join.call(ram.opened, ','), x, y, E = ext(), t = n >= 10 ? 2 : 1, d0 = Math.max(1, Math.round((n - t) * 0.3));
    if (k === mapKey && mapPic) return mapPic;
    mapKey = k;
    var c = G.canvas(E.w * n + t, E.h * n + t), g = c.getContext('2d'), open = {};
    world.secrets.forEach(function (s, i) { if (ram.opened[i >> 3] >> (i & 7) & 1) open[s.x + ',' + s.y + ',' + s.left] = 1; });
    for (y = E.y; y < E.y + E.h; y++) for (x = E.x; x < E.x + E.w; x++) if (shown(x, y)) {
      var kind = world.kind[y * G.MW + x], P = been(x, y) ? MA.MAP : MA.MAP.dark;
      g.fillStyle = kind === 2 ? P.save : kind === 3 ? P.warp : P.room; g.fillRect((x - E.x) * n + t, (y - E.y) * n + t, n, n);
    }
    g.fillStyle = MA.MAP.wall;
    var line = function (e, bx, by, vert, left) {          // from the corner, over its whole side; a door is a gap in it; a wall that opens is a wall until it has
      if (e === 1) e = open[x + ',' + y + ',' + left] ? 2 : 3;
      var a = e === 2 ? t + d0 : n + t;
      if (vert) { g.fillRect(bx, by, t, a); if (e === 2) g.fillRect(bx, by + n + t - a, t, a); } else { g.fillRect(bx, by, a, t); if (e === 2) g.fillRect(bx + n + t - a, by, a, t); }
    };
    for (y = E.y; y <= E.y + E.h; y++) for (x = E.x; x <= E.x + E.w; x++) {
      var me = shown(x, y), i = y * G.MW + x, px = (x - E.x) * n, py = (y - E.y) * n, L = x < G.MW && y < G.MH ? world.left[i] : 3, T = x < G.MW && y < G.MH ? world.top[i] : 3;
      if (me || shown(x - 1, y)) { if (L) line(L, px, py, true, true); }
      if (me || shown(x, y - 1)) { if (T) line(T, px, py, false, false); }
    }
    return (mapPic = c);
  }
  function markOf(it) { return !it.id ? '#6bde84' : it.id <= 32 ? '#ff9cad' : '#63c6ff'; }              // money, used, weapons and what's worn
  /** What's still to get, on the cells the map shows: items by colour, souls as gold diamonds, bosses as red skulls. */
  function marksNow() {
    var out = [], z = inRealm(), on = function (v) { return (v.y >= G.REALM) === z && shown(v.x, v.y); };
    world.items.forEach(function (u) { if (!got(u.f) && !(u.hard && !ram.hard) && !u.all && on(u)) out.push({ t: u.id > G.SOUL ? 'relic' : 'up', x: u.x, y: u.y, c: u.id > G.SOUL ? C.yellow : markOf(u) }); });
    world.bosses.forEach(function (b) { if (on(b)) out.push({ t: 'boss', x: b.x, y: b.y, c: beaten(b.f) ? C.grey : C.red, done: beaten(b.f) }); });
    return out;
  }
  function trackedRooms() {
    if (!watch || !watch.t[1]) return null;
    return world.enemies[watch.t[0]].rooms;
  }
  var nextShown = -1;
  /** A line over the cloth: a dark edge round the letters */
  function over(s, x, y, col) { [[-1, 0], [1, 0], [0, -1], [0, 1], [1, 1]].forEach(function (d) { G.text(ctx, s, x + d[0], y + d[1], '#040810'); }); return G.text(ctx, s, x, y, col); }
  var nextMark = null;
  /** Where the map's next target lies off the map's edge or under a corner of the frame: a spot in the clear as near as can be, and the way from there to it (0.24). null: it can be seen */
  function outOfSight(mx, my, box) {
    var K = MA.CORNER, corner = function (x, y, m) { return (x < K + m || x > W - K - m) && (y < K + m || y > H - K - m); };
    if (mx > box.x + 1 && mx < box.x + box.w - 1 && my > box.y + 1 && my < box.y + box.h - 1 && !corner(mx, my, -6)) return null;
    var ax = Math.max(box.x + 8, Math.min(box.x + box.w - 9, mx)), ay = Math.max(box.y + 8, Math.min(box.y + box.h - 9, my)), tw = pullW(), th = Math.round(54 * layout.tabH / 14);
    if (corner(ax, ay, 6)) {
      var bx = ax < W / 2 ? K + 6 : W - K - 6, by = ay < H / 2 ? K + 6 : H - K - 6;
      if (Math.hypot(bx - mx, ay - my) <= Math.hypot(ax - mx, by - my)) ax = bx; else ay = by;
    }
    if (ax > W - tw - 9 && Math.abs(ay - H / 2) < th / 2 + 8) ax = W - tw - 9;                       // beside the pull tab
    return { x: Math.round(ax), y: Math.round(ay), a: Math.atan2(my - ay, mx - ax), far: true };
  }
  function arrow(p) {
    var c = Math.cos(p.a), s = Math.sin(p.a);
    [[8.2, -5.6, C.ink], [5.6, -4, C.yellow]].forEach(function (q) {
      for (var y = -9; y <= 9; y++) for (var x = -9; x <= 9; x++) { var f = x * c + y * s, v = Math.abs(y * c - x * s); if (f <= q[0] && f >= q[1] && v <= (q[0] - f) * 0.58) fill(p.x + x, p.y + y, 1, 1, q[2]); }
    });
  }
  /** The whole screen, as the DS Castlevanias' map screens are: cloth, frame, map; what it says stands inside the frame between the corners */
  function drawMap() {
    var here = cellNow(), E = ext(), pc = mapDone().toFixed(1) + '%', I = MA.INSET, K = MA.CORNER, fh = layout.tabH;
    if (here && (here[1] >= G.REALM) !== inRealm()) here = null;
    ctx.drawImage(MA.cloth(W, H), 0, 0); ctx.drawImage(MA.shade(W, H, opts.frame), 0, 0);
    var top = I + 11, foot = I + fh + 1, box = { x: I, y: top, w: W - 2 * I, h: H - top - foot }, n = Math.max(3, Math.min(Math.floor((box.w - 1) / E.w), Math.floor((box.h - 1) / E.h), 24));
    if (opts.zoom === 2) n *= 2;
    var pic = mapStill(n), t = n >= 10 ? 2 : 1, mw = pic.width, mh = pic.height, ox = box.x + ((box.w - mw) >> 1), oy = box.y + ((box.h - mh) >> 1), pan = mw > box.w || mh > box.h;
    if (pan) {                                             // follows Soma, as far as the map goes; a drag looks round
      if (mw > box.w) ox = Math.max(box.x + box.w - mw, Math.min(box.x, (here ? Math.round(box.w / 2 - (here[0] - E.x + 0.5) * n) : ox) + Math.round(mapPan.x)));
      if (mh > box.h) oy = Math.max(box.y + box.h - mh, Math.min(box.y, (here ? Math.round(box.y + box.h / 2 - (here[1] - E.y + 0.5) * n) : oy) + Math.round(mapPan.y)));
    }
    ctx.save(); ctx.beginPath(); ctx.rect(box.x, box.y, box.w, box.h); ctx.clip();
    ctx.drawImage(pic, ox, oy);
    var X = function (x) { return ox + (x - E.x) * n + t; }, Y = function (y) { return oy + (y - E.y) * n + t; }, blink = (tickN >> 2) % 2, u = n - t, q = Math.max(1, Math.round(u / 4));
    // the rooms the tracked enemy lives in
    var tr = trackedRooms();
    if (tr && opts.marks) tr.forEach(function (id) { world.rooms[id].cells.forEach(function (c) { if ((c[1] >= G.REALM) === inRealm() && shown(c[0], c[1])) fill(X(c[0]), Y(c[1]), u, u, (tickN >> 3) % 2 ? '#48c878' : '#2c8c60'); }); });
    if (opts.marks) marksNow().forEach(function (m) {
      var x = X(m.x), y = Y(m.y), i = u - 2 * q;
      if (m.t === 'up') { if (u <= 3) { fill(x, y, u, u, C.ink); fill(x, y, 2, 2, m.c); } else { fill(x + q - 1, y + q - 1, i + 2, i + 2, C.ink); fill(x + q, y + q, i, i, m.c); } }
      else if (m.t === 'relic') { fill(x, y, u, u, C.ink); fill(x + q, y, i, u, m.c); fill(x, y + q, u, i, m.c); fill(x + q, y + q, i, i, blink ? C.white : m.c); }
      else { fill(x, y, u, u, C.ink); fill(x, y, u, u - q, m.c); fill(x + q, y + u - q, i, q, m.c); fill(x + q - (q > 1 ? 1 : 0), y + q, q, q, C.ink); fill(x + u - 2 * q + (q > 1 ? 1 : 0), y + q, q, q, C.ink); }     // a skull
    });
    // what's next, once it's tapped open
    var nx = opts.guide ? nextStep() : null, open = nx && nextShown === nx.f;
    var onIt = open && nx.x != null && (nx.y >= G.REALM) === inRealm(), far = onIt ? outOfSight(X(nx.x) + u / 2, Y(nx.y) + u / 2, box) : null; nextMark = onIt ? far || { x: X(nx.x) + u / 2, y: Y(nx.y) + u / 2 } : null;
    if (onIt && !far && (tickN >> 2) % 2) { ctx.strokeStyle = C.yellow; ctx.lineWidth = 1; ctx.strokeRect(X(nx.x) - 2.5, Y(nx.y) - 2.5, u + 4, u + 4); }
    if (here) {                                            // the DS's white burst
      var hx = X(here[0]), hy = Y(here[1]);
      if (blink) { fill(hx - 2, hy, u + 4, u, C.white); fill(hx, hy - 2, u, u + 4, C.white); fill(hx - 1, hy - 1, u + 2, u + 2, C.white); }
      else { fill(hx - 1, hy - 1, u + 2, u + 2, C.ink); fill(hx, hy, u, u, C.white); }
    }
    ctx.restore();
    mapBox = { x: box.x, y: box.y, w: box.w, h: box.h, pan: pan, n: n, map: [ox, oy, mw, mh] };
    mark('map', box.x, box.y, box.w, box.h);
    ctx.drawImage(MA.frame(W, H, opts.frame), 0, 0);
    if (far && (tickN >> 2) % 2) arrow(far);
    var tx = K + 6, by = H - I - 1 - fh, bx = W - K - 5, fy = by + ((fh - 7) >> 1);
    over(G.fit(G.area(ram.area), W - 2 * K - 46), tx, I + 2, C.yellow); over(pc, W - K - 6 - G.width(pc), I + 2, C.white);
    mark('area', tx - 2, I, W - 2 * K - 8, 11);
    if (DUAL && Native.overlay && Native.overlay()) {          // over the game (LINK PANEL from the pause menu): BACK, to the game
      var bw = Math.round(BACK_W * fh / 14); bx -= bw; fill(bx, by, bw, fh, C.ink); tabBox(bx, by, bw, fh, false); G.textC(ctx, 'Back', bx + bw / 2, by + 2 + ((fh - 8) >> 1), C.white);
      buttons.push({ x: bx, y: by, w: bw, h: fh, fn: function () { Native.close(); }, label: 'BACK' });
    }
    var room = bx - 5 - tx;
    if (nx) {
      var ax = over('Next:', tx, fy, C.cyan) + 4;
      over(G.fit(open ? nx.name + (nx.a != null ? ' - ' + G.area(nx.a) : '') : 'tap to show', bx - 5 - ax), ax, fy, open ? C.yellow : C.white);
      buttons.push({ x: tx - 4, y: by - 2, w: room + 4, h: fh + 4, fn: function () { nextShown = nextShown === nx.f ? -1 : nx.f; }, label: 'NEXT' });
      mark('next', tx - 2, by, room + 2, fh);
    } else { u = itemsDone(); over(G.fit('Souls ' + soulsOwned().n + '/' + SOUL_ALL + '  Items ' + u[0] + '/' + u[1], room), tx, fy, C.white); }
  }

  // ------------------------------------------------------------------ QUEST: the bosses and the souls that open the way, in the order the game leads to them
  // b: a boss, by its row; i: a soul that stands in a room, by its flag; s: one to hold for the true ending, by its enemy. A soul behind a boss comes after it: its doors stay shut till it's beaten (tests/next_order.py)
  var ORDER = [['b', 0x21], ['i', 2], ['b', 0x36], ['b', 0x3C], ['i', 3], ['b', 0x45], ['i', 4], ['b', 0x6A], ['i', 6], ['i', 1], ['b', 0x6B], ['i', 7], ['b', 0x6C], ['i', 9], ['b', 0x6D], ['i', 8], ['i', 5],
               ['s', 'Flame Demon'], ['s', 'Succubus'], ['b', 0x6F], ['i', 10], ['b', 0x6E], ['b', 0x70]], stepsC = null;
  function steps() {
    if (stepsC) return stepsC;
    return (stepsC = ORDER.map(function (o, k) {
      if (o[0] === 'b') { var b = world.bosses.filter(function (v) { return v.id === o[1]; })[0]; return { f: k, name: world.enemies[o[1]].name, a: b.a, x: b.x, y: b.y, boss: true, done: function () { return beaten(b.f); } }; }
      if (o[0] === 'i') { var u = world.items.filter(function (v) { return v.f === o[1]; })[0]; return { f: k, name: G.item(u.id), a: u.a, x: u.x, y: u.y, done: function () { return got(u.f); } }; }
      var e = world.enemies.filter(function (v) { return v.name === o[1]; })[0], id = e.drops[0].id, r = world.rooms[e.rooms[0]]; return { f: k, name: G.item(id), a: r ? r.a : null, x: null, y: null, end: true, done: function () { return have(id); } };
    }));
  }
  function nextStep() { var s = steps(); for (var i = 0; i < s.length; i++) if (!s[i].done()) return s[i]; return null; }
  function drawQuest(p) {
    var rows = steps(), nx = nextStep(), done = rows.filter(function (r) { return r.done(); }).length, u = itemsDone();
    headBar(p.x, p.y, p.w, 'Bosses and key souls', done + '/' + rows.length);
    var wide = p.w >= 420, half = Math.ceil(rows.length / (wide ? 2 : 1)), rh = 10, upH = 0, areas = [];
    for (var a = 0; a < 12; a++) { var q = itemsDone(a); if (q[1]) areas.push([a, q[0], q[1]]); }
    upH = 14 + Math.ceil(areas.length / (wide ? 4 : 2)) * 10;
    var ly = p.y + 13, lh = Math.max(40, p.h - 13 - upH - 3);
    mark('quest', p.x, ly, p.w, lh);
    var cw = wide ? (p.w >> 1) : p.w;
    list('quest', p.x, ly, p.w, lh, half, rh, function (i, y) {
      [i, i + half].forEach(function (k, c) {
        var r = rows[k]; if (!r || (c && !wide)) return;
        var x = p.x + c * cw, d = r.done(), isNext = nx && nx.f === r.f, open = d || (isNext && nextShown === r.f);
        fill(x + 1, y, cw - 5, rh - 1, isNext ? C.blue3 : (k & 1 ? '#0a0f38' : '#0d1444'));
        G.text(ctx, d ? '\x01' : r.boss ? '*' : '-', x + 4, y + 1, d ? C.green : r.boss ? C.red : C.cyan4);
        var nm = open ? r.name : isNext ? 'Next: tap to show' : '- - -';
        G.text(ctx, nm, x + 15, y + 1, d ? C.white : isNext ? C.yellow : C.grey);
        if (open) G.textR(ctx, G.fit(r.end && !d ? 'For the true ending' : r.a != null ? G.area(r.a) : '', cw - 30 - G.width(nm)), x + cw - 8, y + 1, C.pale2);
      });
    }, function () { if (nx) nextShown = nextShown === nx.f ? -1 : nx.f; });
    var uy = p.y + p.h - upH;
    panel(p.x, uy, p.w, upH); mark('ups', p.x, uy, p.w, upH);
    G.text(ctx, 'Items found', p.x + 5, uy + 3, C.yellow);
    G.textR(ctx, u[0] + '/' + u[1], p.x + p.w - 5, uy + 3, C.white);
    var cols = wide ? 4 : 2, aw = Math.floor((p.w - 8) / cols), per = Math.ceil(areas.length / cols);
    areas.forEach(function (v, i) {
      var x = p.x + 5 + Math.floor(i / per) * aw, y = uy + 13 + (i % per) * 10, n = v[1] + '/' + v[2];
      G.text(ctx, G.fit(G.area(v[0]).replace('Underground', 'U.'), aw - 10 - G.width(n)), x, y, v[0] === ram.area ? C.yellow : C.pale2);
      G.textR(ctx, n, x + aw - 6, y, v[1] === v[2] ? C.green : C.white);
    });
  }

  // ------------------------------------------------------------------ DROPS: the area's enemies, one large, the rest in rows (the DS Duals' layout)
  var placeKey = null, killedAt = null, cardId = -1;
  var pickedEnemy = -1, lastSeq = -1;
  /** The chance of each thing an enemy leaves, in percent, worked out as the game does as it dies (080683BC): first the soul, then, if it didn't come, the rarer
   *  item a quarter of the time or else the first. Luck counts by sixteens. Owned souls come half as often; the Soul Eater Ring and the Rare Ring help. */
  function chances(e) {
    var L = ram.lck >> 4, ring = ram.wear[5], out = {}, ps = 0, w = (ring === 0x27 ? 0x60 : 0x40) / 256, n = ring === 0x27 ? 8 : 4;
    e.drops.forEach(function (d) { if (d.how === 0 && d.rar) ps = Math.min(1, ((have(d.id) ? 3 : ram.hard ? 7 : 6) + (ring === 0x28 ? 8 : 0)) / Math.max(16, d.rar * 8 + 32 - L)); });
    e.drops.forEach(function (d) { out[d.how] = 100 * (d.how === 0 ? ps : (1 - ps) * (d.how === 2 ? w : 1 - w) * Math.min(1, n / Math.max(16, d.rar * 4 + 16 - L))); });
    return out;
  }
  function pct(v) { return (v >= 10 ? v.toFixed(1) : v.toFixed(2)) + '%'; }
  function dropCol(id) { var s = G.soulOf(id); return s ? G.SOULC[s[0]] : C.white; }
  function noSoul(e) { return e.drops.some(function (d) { return d.how === 0 && d.rar && !have(d.id); }); }
  /** The area you're in; -1: none known */
  function hereKey() { return ram && world ? ram.area : -1; }
  function roomKey(r) { return r.a; }
  /** The enemies of the area that leave something, and the one just beaten here whatever it leaves. A boss only once you've met it: beaten, or in this room */
  function dropList(any) {
    var key = hereKey(), rm = roomNow(), last = watch && killedAt === key ? watch.last[0] : -1;
    return world.enemies.filter(function (e) {
      var near = (rm && rm.enemies.indexOf(e.id) >= 0);
      if (e.id !== last) {
        if (!e.drops.length || !(near || e.rooms.some(function (r) { return roomKey(world.rooms[r]) === key; }))) return false;
        if (e.boss && !near && !(watch && watch.kills[e.id] > 0) && !world.bosses.some(function (b) { return b.id === e.id && beaten(b.f); })) return false;
      }
      return any || opts.filter !== 'missing' || noSoul(e);
    });
  }
  /** A row's picture: the enemy's head and shoulders, or all of a small one */
  function mini(id, x, y, n) {
    fill(x, y, n, n, C.ink); var im = G.enemy(id); if (!im) return;
    var k = Math.min(1, n / Math.min(im.width, im.height)), w = Math.min(im.width, Math.round(n / k)), h = Math.min(im.height, Math.round(n / k)), dw = Math.min(n, Math.round(w * k)), dh = Math.min(n, Math.round(h * k));
    ctx.imageSmoothingEnabled = k < 1; ctx.drawImage(im, (im.width - w) >> 1, 0, w, h, x + ((n - dw) >> 1), y + ((n - dh) >> 1), dw, dh); ctx.imageSmoothingEnabled = false;
  }
  function areasOf(e) { var a = []; e.rooms.forEach(function (r) { var v = world.rooms[r].a; if (a.indexOf(v) < 0) a.push(v); }); return a.sort(function (x, y) { return x - y; }); }
  function tracking(e, id) { return !!(watch && watch.t[1] === id && watch.t[0] === e); }
  function track(e, id, on) { if (!Native.target) return; if (on) Native.target(0, 0); else { Native.target(e, id); pickedEnemy = e; } }
  /** An enemy's picture in the middle of a box: doubled when it fits, halved when it's a giant */
  function portrait(id, x, y, w, h) {
    var im = G.enemy(id); fill(x, y, w, h, C.ink);
    if (!im) { G.textC(ctx, 'No picture', x + w / 2, y + (h >> 1) - 3, C.grey); return; }
    var s = Math.min((w - 4) / im.width, (h - 4) / im.height); s = s >= 2 ? 2 : s >= 1 ? 1 : 0.5;
    var sw = Math.min(im.width, Math.floor(w / s)), sh = Math.min(im.height, Math.floor(h / s));
    ctx.drawImage(im, (im.width - sw) >> 1, (im.height - sh) >> 1, sw, sh, x + Math.floor((w - sw * s) / 2), y + Math.floor((h - sh * s) / 2), Math.floor(sw * s), Math.floor(sh * s));
  }
  function drawDrops(p) {
    var key = hereKey(); if (key !== placeKey) { if (placeKey !== null) { pickedEnemy = -1; at.drops = 0; } placeKey = key; }      // a new area: from the top
    var ls = dropList(), T = watch ? watch.t : [0, 0, 0, 0, -1], ids = ls.map(function (q) { return q.id; }), y = p.y + 12;
    var id = [pickedEnemy, T[1] ? T[0] : -1, watch ? watch.last[0] : -1].concat(ids).filter(function (v) { return ids.indexOf(v) >= 0; })[0], only = opts.filter === 'missing';
    cardId = id == null ? -1 : id;
    headBar(p.x, p.y, p.w, G.area(ram.area), 'Luck ' + ram.lck);
    if (T[1] && world.enemies[T[0]] && ids.indexOf(T[0]) < 0) {                  // the drop you're after comes from an enemy that isn't listed: what it is, and STOP
      var got1 = T[4] >= 0 ? T[4] : T[2];
      fill(p.x, y, p.w, 13, C.plum); G.text(ctx, G.fit((T[4] >= 0 ? 'Got one: ' : 'Tracking: ') + G.item(T[1]) + ', ' + world.enemies[T[0]].name + ', ' + got1 + (got1 === 1 ? ' kill' : ' kills'), p.w - 48), p.x + 4, y + 3, T[4] >= 0 ? C.yellow : C.green);
      small('Stop', p.x + p.w - 38, y + 1, 36, false, function () { if (Native.target) Native.target(0, 0); }); y += 14;
    }
    function filterBar(fy) {
      var lab = only ? 'No soul yet' : 'Filter', fw = G.width(lab) + 12, fx = p.x + p.w - 3 - fw;
      small(lab, fx, fy, fw, only, function () { opts.filter = only ? 'here' : 'missing'; at.drops = 0; save('as.opts', opts); });
      G.text(ctx, ls.length + (ls.length === 1 ? ' enemy' : ' enemies') + ' in this area', p.x + 3, fy + 2, C.pale2); mark('filter', fx, fy, fw, 11);
    }
    if (id == null) {
      filterBar(y + 3); G.textC(ctx, only && dropList(true).length ? 'You have every soul here' : 'No enemies in this area', p.x + p.w / 2, y + 34, C.grey); return;
    }
    var e = world.enemies[id], ch = 114, bw = 66, k = watch ? watch.kills[id] || 0 : 0, ce = chances(e), lastOne = watch && watch.last[0] === id && killedAt === key;
    panel(p.x, y, p.w, ch); mark('dropCard', p.x, y, p.w, ch);
    portrait(id, p.x + 4, y + 4, bw, ch - 8);
    var x = p.x + bw + 9, w = p.w - bw - 13;
    var tg = lastOne && w > G.width(e.name) + 46 ? 'Last kill' : ''; G.text(ctx, G.fit(e.name, w - 2), x, y + 4, e.boss ? C.yellow : C.white); if (tg) G.textR(ctx, tg, x + w - 1, y + 4, C.yellow);
    G.text(ctx, 'HP ' + e.hp, x, y + 14, C.pink); G.text(ctx, 'EXP ' + e.xp, x + (w >> 1), y + 14, C.cyan);
    G.text(ctx, 'Killed ' + k, x, y + 23, C.white);
    e.drops.forEach(function (d, i) {
      var yy = y + 32 + i * 20, on = tracking(id, d.id), h = held(d.id), soul = d.how === 0, sure = soul && !d.rar;       // four bosses give theirs as they fall
      fill(x, yy, w, 19, on ? C.plum : C.blue3); fill(x, yy, w, 1, on ? C.gold : C.cyan4);
      G.text(ctx, G.fit(G.item(d.id), w - 46), x + 3, yy + 2, dropCol(d.id));
      G.text(ctx, sure ? 'Always' : pct(ce[d.how]), x + 3, yy + 11, C.green);
      G.text(ctx, soul ? (h ? 'Have ' + h : 'Missing') : 'Have ' + h, x + 42, yy + 11, h ? C.pale2 : C.pink);
      if (!sure) small(on ? 'Stop' : 'Track', x + w - 38, yy + 4, 36, on, function () { track(id, d.id, on); });
      if (!i) mark('track', x, yy, w, 19);
    });
    var on = T[1] && T[0] === id, line = !e.drops.length ? 'Drops nothing' : on ? (T[4] >= 0 ? 'Got one after ' + T[4] + (T[4] === 1 ? ' kill' : ' kills') : 'Tracking: ' + T[2] + (T[2] === 1 ? ' kill' : ' kills')) : '';
    var ar = areasOf(e), wh = line || (ar.length ? 'In ' + ar.map(G.area).join(', ') : ''), ly0 = y + 32 + Math.max(1, e.drops.length) * 20 + 1;
    if (on) small('Reset', x + w - 38, ly0, 36, false, function () { Native.target(T[0], T[1]); });
    G.wrap(wh, w - (on ? 42 : 0), Math.max(1, Math.floor((y + ch - 3 - ly0) / 9))).forEach(function (l, i) { G.text(ctx, l, x, ly0 + 2 + i * 9, line && T[4] >= 0 ? C.yellow : line ? C.green : C.pale2); });
    // every other enemy here: its picture, its name and what it leaves
    var fy = y + ch + 3, ly = fy + 14, rest = ls.filter(function (q) { return q.id !== id; }), mx = p.x + Math.floor(p.w * 0.45), end = p.x + p.w - 6;
    filterBar(fy); mark('dropList', p.x, ly, p.w, p.y + p.h - ly);
    list('drops', p.x, ly, p.w, p.y + p.h - ly, rest.length, 23, function (i, yy) {
      var q = rest[i]; fill(p.x, yy, p.w - 3, 22, i & 1 ? '#0a0f38' : '#0d1444'); mini(q.id, p.x, yy, 22);
      function drop(it, pc, ty) { G.textR(ctx, pc, end, ty, C.pale2); G.text(ctx, G.fit(G.item(it), end - mx - G.width(pc) - 5), mx, ty, tracking(q.id, it) ? C.green : have(it) ? C.grey : C.cyan); }
      var soul = q.drops.filter(function (d) { return d.how === 0; })[0], items = q.drops.filter(function (d) { return d.how !== 0; }), c = chances(q), own = soul && have(soul.id);
      G.text(ctx, G.fit(q.name, mx - p.x - 32), p.x + 27, yy + (soul ? 2 : 7), q.boss ? C.yellow : C.white);
      if (soul) { var sx = G.text(ctx, 'Soul ' + (soul.rar ? pct(c[0]) : 'always'), p.x + 27, yy + 12, tracking(q.id, soul.id) ? C.green : own ? C.grey : dropCol(soul.id)); if (own) G.text(ctx, '\x01', sx + 3, yy + 12, C.green); }
      items.forEach(function (d, j) { drop(d.id, pct(c[d.how]), yy + (items.length > 1 ? j ? 12 : 2 : 7)); });
    }, function (i) { pickedEnemy = rest[i].id; });
  }

  // ------------------------------------------------------------------ SOULS: every one by its kind, what it does and where it comes from
  var SOUL_WORN = 0, kindAt = 0, pickedSoul = [-1, -1, -1, -1], SOUL_ALL = 0, soulLists = null;
  /** A kind's souls the game can give: from an enemy, a boss or a room. One in the list, Cagnazzo's, has nobody who gives it. */
  function soulList(kind) {
    if (!soulLists) { soulLists = [0, 1, 2, 3].map(function (k) { var o = []; for (var i = 1; i <= G.SOULS[k]; i++) if (world.souls[G.soulId(k, i)]) o.push(G.soulId(k, i)); return o; }); SOUL_ALL = soulLists.reduce(function (a, l) { return a + l.length; }, 0); }
    return soulLists[kind];
  }
  function soulsOwned() { var o = { n: 0, k: [0, 0, 0, 0] }; for (var k = 0; k < 4; k++) soulList(k).forEach(function (id) { if (have(id)) { o.n++; o.k[k]++; } }); return o; }
  function drawSouls(p) {
    var own = soulsOwned(), ls = soulList(kindAt), i;
    headBar(p.x, p.y, p.w, 'Souls', own.n + '/' + SOUL_ALL);
    var y = p.y + 13, bw = Math.floor((p.w - 6) / 4);
    for (i = 0; i < 4; i++) (function (k) {
      var x = p.x + k * (bw + 2), on = k === kindAt;
      fill(x, y, bw, 20, on ? C.gold : C.cyan4); fill(x + 1, y + 1, bw - 2, 18, on ? C.plum : C.navy);
      G.textC(ctx, G.KIND[k], x + bw / 2, y + 3, G.SOULC[k]); G.textC(ctx, own.k[k] + '/' + soulList(k).length, x + bw / 2, y + 11, own.k[k] === soulList(k).length ? C.green : C.white);
      buttons.push({ x: x, y: y, w: bw, h: 20, fn: function () { kindAt = k; at.souls = 0; }, label: 'KIND ' + k });
    })(i);
    mark('kinds', p.x, y, p.w, 20);
    var sel = pickedSoul[kindAt]; if (sel < 0 || sel >= ls.length) { sel = 0; for (i = 0; i < ls.length; i++) if (!have(ls[i])) { sel = i; break; } }
    var id = ls[sel], ph = 60, ly = y + 23, lh = p.h - (ly - p.y) - ph - 3, wide = p.w >= 420 ? 3 : 2, n = Math.ceil(ls.length / wide), cw = Math.floor((p.w - 3) / wide);
    mark('souls', p.x, ly, p.w, lh);
    list('souls', p.x, ly, p.w, lh, n, 11, function (r, yy) {
      for (var c = 0; c < wide; c++) {
        var k = r + c * n; if (k >= ls.length) return;
        var x = p.x + c * cw, h = held(ls[k]); fill(x, yy, cw - 2, 10, k === sel ? C.blue : r & 1 ? '#0a0f38' : '#0d1444');
        var worn = kindAt < 3 && ram.wear[1 + kindAt] === soulWorn(ls[k]);
        G.text(ctx, G.fit(G.soul(kindAt, G.soulOf(ls[k])[1]), cw - 26), x + 3, yy + 1, h ? (k === sel ? C.yellow : C.white) : C.grey);
        G.textR(ctx, worn ? 'Set' : h > 1 ? 'x' + h : h ? '\x01' : '-', x + cw - 5, yy + 1, worn ? C.yellow : h ? C.green : C.pink);
      }
    }, function (r, xx) { var k = r + Math.min(wide - 1, Math.max(0, Math.floor((xx - p.x) / cw))) * n; if (k < ls.length) pickedSoul[kindAt] = k; });
    var py = p.y + p.h - ph, h = held(id), src = world.souls[id] || [], line = '', who = -1;
    panel(p.x, py, p.w, ph); mark('soul', p.x, py, p.w, ph);
    G.text(ctx, G.soul(kindAt, G.soulOf(id)[1]), p.x + 6, py + 5, G.SOULC[kindAt]); G.textR(ctx, h ? 'Have ' + h : 'Missing', p.x + p.w - 6, py + 5, h ? C.pale2 : C.pink);
    var ab = G.wrap(G.about(id), p.w - 12, 2); ab.forEach(function (l, j) { G.text(ctx, l, p.x + 6, py + 15 + j * 9, C.white); });
    src.forEach(function (s) {
      if (s.item) { if (!line) line = 'In the ' + G.area(s.item.a); return; }
      var e = world.enemies[s.enemy], ar = areasOf(e).map(G.area).join(', ');
      if (e.boss && !e.drops[0].rar) line = 'From beating ' + e.name; else { who = e.id; line = 'From ' + e.name + ', ' + pct(chances(e)[0]) + (ar ? ': ' + ar : ''); }
    });
    var on = who >= 0 && tracking(who, id);
    if (who >= 0) small(on ? 'Stop' : 'Track', p.x + p.w - 42, py + ph - 14, 36, on, function () { track(who, id, on); });
    G.wrap(line, p.w - (who >= 0 ? 58 : 12), 2).forEach(function (l, j) { G.text(ctx, l, p.x + 6, py + 38 + j * 9, C.cyan); });
  }

  // ------------------------------------------------------------------ STATUS
  function modeName() { return (ram.julius ? 'Julius' : 'Soma') + (ram.hard ? ', Hard' : ''); }
  function progress() {
    var b = 0, u = itemsDone(); world.bosses.forEach(function (v) { if (beaten(v.f)) b++; });
    return { souls: soulsOwned().n, items: u[0], itemsAll: u[1], bosses: b, map: mapDone(), level: ram.level };
  }
  function bar(x, y, w, v, m, c) { fill(x, y, w, 5, C.ink); fill(x + 1, y + 1, Math.max(0, Math.round((w - 2) * Math.min(1, m ? v / m : 0))), 3, c); }
  function soulWorn(id) { return G.soulOf(id)[1] + SOUL_WORN; }
  function drawStatus(p) {
    var pr = progress(), low = ram.hp * 4 <= ram.maxHp, n = ram.level + 1, need = n * (n + 1) * (2 * n + ram.level + 9);
    headBar(p.x, p.y, p.w, modeName() + '  Level ' + ram.level, clock(ram.frames));
    var y = p.y + 13, w = p.w, x = p.x;
    panel(x, y, w, 46); mark('vitals', x, y, w, 46);
    [['HP', ram.hp, ram.maxHp, low && (tickN & 4) ? C.white : C.red], ['MP', ram.mp, ram.maxMp, C.cyan], ['Next', Math.max(0, need - ram.exp), 0, C.gold]].forEach(function (r, i) {
      var yy = y + 6 + i * 13; G.text(ctx, r[0], x + 6, yy, C.pale2);
      if (i < 2) { G.textR(ctx, r[1] + '/' + r[2], x + 92, yy, C.white); bar(x + 98, yy + 1, w - 106, r[1], r[2], r[3]); }
      else if (ram.level >= 99) G.textR(ctx, 'Max level', x + 92, yy, C.green);
      else { var last = ram.level * n * (2 * ram.level + ram.level - 1 + 9); if (ram.level <= 1) last = 0; G.textR(ctx, r[1] + ' EXP', x + 92, yy, C.white); bar(x + 98, yy + 1, w - 106, ram.exp - last, need - last, r[3]); }
    });
    y += 48; var hw = Math.floor((w - 2) * 0.36), sh = 73;
    panel(x, y, hw, sh); panel(x + hw + 2, y, w - hw - 2, sh); mark('stats', x, y, w, sh);
    [['ATT', ram.atk], ['DEF', ram.def], ['STR', ram.str], ['CON', ram.con], ['INT', ram.int], ['LCK', ram.lck]].forEach(function (r, i) { G.text(ctx, r[0], x + 6, y + 6 + i * 11, C.pale2); G.textR(ctx, r[1], x + hw - 6, y + 6 + i * 11, C.white); });
    var gx = x + hw + 8, gw = w - hw - 14, thing = function (v, base) { return v === 0xFF ? '-' : G.item(base + v); }, soul = function (k) { var v = ram.wear[1 + k]; return v === 0xFF || (!v && SOUL_WORN === 0) ? '-' : G.soul(k, v - SOUL_WORN); };
    [['Weapon', thing(ram.wear[0], 33), C.white], ['Body', thing(ram.wear[4], 92), C.white], ['Other', thing(ram.wear[5], 92), C.white], ['Red', soul(0), G.SOULC[0]], ['Blue', soul(1), G.SOULC[1]], ['Yellow', soul(2), G.SOULC[2]]].forEach(function (r, i) {
      G.text(ctx, r[0], gx, y + 6 + i * 11, C.pale2); G.textR(ctx, G.fit(r[1], gw - 40), gx + gw, y + 6 + i * 11, r[2]); });
    y += sh + 2; var h = p.y + p.h - y, rows = [['Map', pr.map.toFixed(1) + '%', pr.map / 100], ['Souls', pr.souls + '/' + SOUL_ALL, pr.souls / SOUL_ALL], ['Items', pr.items + '/' + pr.itemsAll, pr.items / pr.itemsAll], ['Bosses', pr.bosses + '/' + world.bosses.length, pr.bosses / world.bosses.length], ['Gold', String(ram.gold), -1]];
    panel(x, y, w, h); mark('found', x, y, w, h);
    var rh = Math.min(20, Math.floor((h - 8) / rows.length));
    rows.forEach(function (r, i) { var yy = y + 6 + i * rh; G.text(ctx, r[0], x + 6, yy, C.pale2); G.textR(ctx, r[1], x + 92, yy, r[2] >= 1 ? C.green : C.white); if (r[2] >= 0) bar(x + 98, yy + 1, w - 106, r[2], 1, r[2] >= 1 ? C.green : C.gold); });
  }

  // ------------------------------------------------------------------ the end card
  // Comes up as the credits begin, whichever ending it is. The date and time sit beside the signature with its buttons under them.
  // Tap to sign (Dual Playbook 05; after Portrait of Ruin Dual 0.57-0.59 and Fire Emblem Dual 0.74): the field on the card is a button; the big
  // field covers the whole screen this page is on (Native.panelFull). On a single screen SAVE leaves a small box (Native.panelCompact).
  var report = null, reportClosed = false, hall = load('as.hall', []), sigBox = null, endPad = false, endSmall = false, endAt = -999, down = null, stroke = null, SWAP = 250;
  function ms() { return performance.now(); }
  function settled() { return ms() - endAt >= SWAP; }              // after a swap nothing counts for a moment: a double tap's second lands on what came up
  function setFull(on) { stroke = down = null; if (endPad === on) return; endPad = on; endAt = ms(); if (window.Native && Native.panelFull) Native.panelFull(on); }
  function setSmall(on) { down = null; if (endSmall === on) return; endSmall = on; endAt = ms(); if (window.Native && Native.panelCompact) Native.panelCompact(on); }
  window.onPadShut = function () { stroke = down = null; if (endPad) { endPad = false; endAt = ms(); } draw(); };
  window.onPanelShut = function () { down = null; if (endSmall) { endSmall = false; endAt = ms(); reportClosed = true; } draw(); };
  function dp(n) { return n * W / Math.max(1, cv.getBoundingClientRect().width); }
  function line(c, x0, y0, x1, y1, pen) {
    x0 = Math.round(x0); y0 = Math.round(y0); x1 = Math.round(x1); y1 = Math.round(y1);
    var dx = Math.abs(x1 - x0), dy = -Math.abs(y1 - y0), sx = x0 < x1 ? 1 : -1, sy = y0 < y1 ? 1 : -1, err = dx + dy, o = pen >> 1;
    for (var n = 0; n < 4000; n++) {
      c.fillRect(x0 - o, y0 - o, pen, pen);
      if (x0 === x1 && y0 === y1) break;
      var e2 = 2 * err;
      if (e2 >= dy) { err += dy; x0 += sx; }
      if (e2 <= dx) { err += dx; y0 += sy; }
    }
  }
  /** Strokes (points as shares of the big field's shorter side) drawn with one page pixel as unit u from (x, y) */
  function drawStrokes(c, ink, x, y, u, pen) {
    ink.forEach(function (s) { for (var i = 0; i < s.length; i += 2) line(c, x + s[Math.max(0, i - 2)] * u, y + s[Math.max(1, i - 1)] * u, x + s[i] * u, y + s[i + 1] * u, pen); });
  }
  /** The ink whole in a box, in its own proportions, in the middle; never so big that a dot isn't one */
  function fitInk(c, ink, x, y, w, h, pen) {
    var a = 1e9, b = 1e9, p = -1e9, q = -1e9;
    ink.forEach(function (s) { for (var i = 0; i < s.length; i += 2) { a = Math.min(a, s[i]); p = Math.max(p, s[i]); b = Math.min(b, s[i + 1]); q = Math.max(q, s[i + 1]); } });
    if (p < a) return;
    var u = Math.min(1.6 * w, (w - 8) / Math.max(0.001, p - a), (h - 8) / Math.max(0.001, q - b));
    c.fillStyle = C.white;
    drawStrokes(c, ink, x + w / 2 - (a + p) / 2 * u, y + h / 2 - (b + q) / 2 * u, u, pen);
  }
  function endSave() {
    var r = report; if (!r || !r.ink.length) return;
    var oc = G.canvas(320, 160); fitInk(oc.getContext('2d'), r.ink, 0, 0, 320, 160, 2);
    hall = load('as.hall', []); if (!Array.isArray(hall)) hall = [];
    hall = hall.filter(function (c) { return !(c && c.t === r.t); });              // signed again: the same card
    hall.push({ dev: !!r.dev, sig: oc.toDataURL('image/png'), date: r.date, clock: r.clock, time: r.time, t: r.t, mode: r.mode, level: r.p.level, map: r.p.map, souls: r.p.souls + '/' + SOUL_ALL, items: r.p.items + '/' + r.p.itemsAll });
    hall = hall.slice(-20); save('as.hall', hall); r.saved = true; endAt = ms();
    if (DUAL && Native.panelOn && Native.panelOn()) { endPad = false; setSmall(true); } else setFull(false);
  }
  function endClose() { reportClosed = true; setFull(false); setSmall(false); endAt = ms(); }
  function missionReport() {
    if (!report) {
      var now = new Date(), live = ram; ram = lastRam || ram; var p = progress(), mode = modeName(), time = clock(ram.frames); ram = live;
      report = { date: now.getFullYear() + '-' + pad(now.getMonth() + 1, 2) + '-' + pad(now.getDate(), 2), clock: pad(now.getHours(), 2) + ':' + pad(now.getMinutes(), 2),
                 t: now.getTime(), time: time, mode: mode, p: p, saved: false, ink: [] };
    }
    if (window.Native && Native.devUsed && Native.devUsed()) report.dev = true;
    fill(0, 0, W, H, C.navy);
    if (endPad) { drawPad(); return; }
    if (endSmall) { drawSmall(); return; }
    var r = report, cx = W / 2, y = 6;
    G.textC(ctx, 'The eclipse ends', cx, y, C.yellow, 2); y += 20;
    var rows = [['Time', r.time], ['Mode', r.mode], ['Level', String(r.p.level)], ['Map', r.p.map.toFixed(1) + '%'], ['Souls', r.p.souls + '/' + SOUL_ALL], ['Items', r.p.items + '/' + r.p.itemsAll]];
    var colW = Math.floor((W - 22) / 2), per = 3;
    rows.forEach(function (row, i) { var x0 = 8 + Math.floor(i / per) * (colW + 6), yy = y + (i % per) * 11; G.text(ctx, row[0], x0, yy, C.pale2); G.textR(ctx, row[1], x0 + colW, yy, C.white); });
    y += per * 11 + 4;
    if (r.dev) { G.textC(ctx, 'Playtest codes used', cx, y, C.red); y += 11; }
    var cw = Math.max(56, G.width(r.date) + 6, G.width('Sign again') + 10), bx = 8, bw = W - 16 - cw - 4, by = y, bh = Math.min(Math.round(bw * 0.9), Math.max(64, layout.tabY - 4 - y)), colX = W - 8 - cw;
    panel(bx, by, bw, bh); sigBox = { x: bx, y: by, w: bw, h: bh };
    if (r.ink.length) fitInk(ctx, r.ink, bx, by, bw, bh, 1); else G.textC(ctx, 'Tap to sign', bx + bw / 2, by + (bh >> 1) - 4, C.yellow);
    buttons.push({ x: bx, y: by, w: bw, h: bh, fn: function () { setFull(true); }, label: 'Signature' });
    G.textC(ctx, r.date, colX + cw / 2, by + 2, C.white); G.textC(ctx, r.clock, colX + cw / 2, by + 12, C.white);
    var ty = by + 24;
    bigButton(r.saved ? 'Sign again' : r.ink.length ? 'Save' : 'Sign', colX, ty, cw, 16, !r.saved, r.saved || !r.ink.length ? function () { setFull(true); } : endSave); ty += 19;
    bigButton('Close', colX, ty, cw, 16, false, endClose); ty += 19;
    if (r.saved) G.textC(ctx, 'Signed', colX + cw / 2, ty + 2, C.green);
  }
  /** The big field: a gold frame, a line to write along with an X at its start, and its buttons under it */
  function drawPad() {
    var r = report, m = 4, bh = Math.max(16, Math.min(Math.round(dp(48)), Math.round(H / 6))), fh = H - bh - 3 * m, fw = W - 2 * m, inked = r.ink.length > 0, k = Math.max(1, Math.min(3, Math.floor(Math.min(W / 200, H / 160))));
    sigBox = { x: m, y: m, w: fw, h: fh, u: Math.min(fw, fh) };
    fill(m, m, fw, fh, C.yellow); fill(m + 2, m + 2, fw - 4, fh - 4, '#04082c');
    var ly = m + Math.round(fh * 0.7); fill(m + 14 + 8 * k, ly, fw - 28 - 8 * k, 1, C.cyan4); G.text(ctx, 'x', m + 10, ly - 7 * k, C.cyan4, k);
    if (inked) { ctx.save(); ctx.beginPath(); ctx.rect(m + 2, m + 2, fw - 4, fh - 4); ctx.clip(); ctx.fillStyle = C.white; drawStrokes(ctx, r.ink, m, m, sigBox.u, Math.max(1, Math.round(dp(4)))); ctx.restore(); }
    else { G.textC(ctx, 'Sign your card', W / 2, m + Math.round(fh * 0.3), C.yellow, k); G.textC(ctx, 'Write anywhere in the box', W / 2, m + Math.round(fh * 0.3) + 11 * k, C.pale2); }
    var bw = Math.floor((fw - 2 * m) / 3), y = H - bh - m;
    [['Clear', function () { r.ink = []; r.saved = false; }, !inked], ['Back', function () { setFull(false); }, false], ['Save', endSave, !inked]].forEach(function (b, i) {
      ctx.save(); if (b[2]) ctx.globalAlpha = 0.4;
      bigButton(b[0], m + i * (bw + m), y, bw, bh, i === 2, b[2] ? function () {} : b[1]); ctx.restore();
    });
  }
  /** After SAVE on a single screen: the game has the screen back, the signed card is a small box; a tap brings the card */
  function drawSmall() {
    var r = report, k = Math.max(1, Math.floor(Math.min(W / 90, H / 80))), top = 4 + 10 * k;
    panel(0, 0, W, H); G.textC(ctx, 'Signed', W / 2, 4, C.green, k);
    fitInk(ctx, r.ink, 4, top, W - 8, H - top - 11 * k - 2, k); G.textC(ctx, r.date, W / 2, H - 9 * k - 2, C.pale2, k);
    buttons.push({ x: 0, y: 0, w: W, h: H, fn: function () { setSmall(false); }, label: 'Card' });
  }
  // page pixels under a touch; the canvas is smaller than the window in the SINGLE SCREEN panel
  function pageXY(e) { var b = cv.getBoundingClientRect(), p = AosScreen.from((e.clientX - b.left) / Math.max(1, b.width), (e.clientY - b.top) / Math.max(1, b.height)); return [p[0] * W, p[1] * H]; }
  var sizeAt = '';
  function sizeSame() { var s = innerWidth + 'x' + innerHeight, same = s === sizeAt; sizeAt = s; if (!same) stroke = down = null; return same; }   // a stroke ends when the page's size changes
  function cardUp() { return !!report && !reportClosed && endSeen; }
  // the card and the field take every touch while up: buttons act as the finger lifts, one pointer draws, the first one down
  cv.addEventListener('pointerdown', function (e) {
    if (!cardUp()) return;
    e.stopImmediatePropagation(); sizeSame();
    if (!settled() || down || stroke) return;
    var p = pageXY(e), b = buttonAt(p[0], p[1]);
    try { cv.setPointerCapture(e.pointerId); } catch (err) {}
    if (b) { down = { id: e.pointerId, label: b.label }; return; }
    if (endPad && inBox(sigBox, p[0], p[1])) { stroke = { id: e.pointerId, s: [(p[0] - sigBox.x) / sigBox.u, (p[1] - sigBox.y) / sigBox.u] }; report.ink.push(stroke.s); report.saved = false; draw(); }
  }, true);
  cv.addEventListener('pointermove', function (e) {
    if (!stroke || e.pointerId !== stroke.id || !sizeSame() || !endPad || !sigBox) return;
    var p = pageXY(e); stroke.s.push((p[0] - sigBox.x) / sigBox.u, (p[1] - sigBox.y) / sigBox.u); draw();
  });
  cv.addEventListener('pointerup', function (e) {
    if (stroke && e.pointerId === stroke.id) { stroke = null; return; }
    if (!down || e.pointerId !== down.id) return;
    var h = down, p = pageXY(e), b = buttonAt(p[0], p[1]); down = null;
    if (cardUp() && b && b.label === h.label) press(b, p[0]);
  });
  cv.addEventListener('pointercancel', function (e) { if (stroke && e.pointerId === stroke.id) stroke = null; if (down && e.pointerId === down.id) down = null; });

  // ------------------------------------------------------------------ buttons
  function bigButton(label, x, y, w, h, hot, fn) {
    ctx.fillStyle = hot ? C.plum : C.blue3; ctx.fillRect(x, y, w, h);
    ctx.fillStyle = hot ? C.pink : C.cyan; ctx.fillRect(x, y, w, 1); ctx.fillRect(x, y + h - 1, w, 1);
    G.textC(ctx, label, x + w / 2, y + Math.floor((h - 7) / 2), C.white);
    buttons.push({ x: x, y: y, w: w, h: h, fn: fn, label: label });
  }
  function button(label, x, y, w, fn) { bigButton(label, x, y, w, 14, false, fn); }
  var kitPic;
  var kitAt = -999;
  /** The title capture, tried again every 5 s until there is one: it's made when a ROM is first picked, maybe after this page is up. */
  function titlePic() {
    if (kitPic === undefined || (kitPic === null && tickN - kitAt >= 75)) {
      kitPic = null; kitAt = tickN;
      var K = window.AosKit;
      if (K && DUAL && Native.kit) { try { var s = Native.kit(); if (s) { K.load(G.b64(s)); kitPic = K.pic(); } } catch (e) { kitPic = null; } }
    }
    return kitPic;
  }

  // ------------------------------------------------------------------ tabs
  var TAB_NAMES = { drops: 'Drops', quest: 'Quest', souls: 'Souls', status: 'Status' }, BACK_W = 30;
  var TAB_PICS = {                                                           // drawn for this app
    drops: ['..#####..', '...###...', '..#####..', '.#..#..#.', '#...##..#', '#..##...#', '#...##..#', '.#..#..#.', '..#####..'],
    quest: ['##.......', '#######..', '########.', '########.', '#######..', '##.......', '##.......', '##.......', '##.......'],
    souls: ['....#....', '...##....', '..###..#.', '.####.##.', '.#######.', '###.#####', '##...####', '.##..###.', '..#####..'],
    status: ['.##...##.', '####.####', '#########', '#########', '#########', '.#######.', '..#####..', '...###...', '....#....'] };
  // ------------------------------------------------------------------ the LINK panel (0.2)
  // As the DS Castlevania Duals have it: the map is the screen, and a pull tab on its right edge (or the LINK PANEL button) slides everything else in
  // over it, 260 ms, slowing down. It starts shut. On a wide screen the map's left part stays in sight.
  var drawer = false, panelT = 0, slideFrom = 0, slideAt = -1, SLIDE = 260;
  function panelW() { return Math.min(W - pullW(), Math.max(240, Math.min(360, Math.round(W * 0.86)))); }
  function pullW() { return Math.round(15 * Math.sqrt(layout.tabH / 14)); }
  function setDrawer(on, now) {
    drawer = on;
    if (now) { panelT = on ? 1 : 0; slideAt = -1; return; }
    listDrag = mapDrag = null; slideFrom = panelT; slideAt = ms();
    requestAnimationFrame(function go() { if (slideAt < 0) return; draw(); if (slideAt >= 0) requestAnimationFrame(go); });
  }
  function slideNow() {
    if (slideAt < 0) return;
    var k = Math.min(1, (ms() - slideAt) / SLIDE);
    panelT = slideFrom + ((drawer ? 1 : 0) - slideFrom) * (1 - (1 - k) * (1 - k));
    if (k >= 1) { panelT = drawer ? 1 : 0; slideAt = -1; }
  }
  /** The LINK MAP button where the Link has a screen of its own (MainActivity.act) */
  function drawerFree() { return romOk && ram && !quiet && !cardUp() && !tourShown; }
  window.onDrawer = function () { if (drawerFree()) { setDrawer(!drawer); draw(); } };
  // The LINK PANEL button (0.14). Its own screen: as above. SINGLE SCREEN, the Link away (out: the app has just brought it): it comes with the panel already open,
  // and the next press puts both away (keyed); with the map up, only the panel comes and goes. The pull tab in between: the map stays, as if LINK MAP had brought it.
  var keyed = false;
  function keyDrawer(on) { if (tourSaved) tourSaved.open = on; else setDrawer(on, true); draw(); }                  // the tour gives the panel back as this leaves it
  window.onPanelKey = function (out) {
    if (out) { keyed = true; keyDrawer(true); }
    else if (keyed && Native.panelOn && Native.panelOn() && (drawer || !drawerFree())) Native.panel(false);         // open till the Link is out of sight: onLinkOut shuts it
    else window.onDrawer();
  };
  /** SINGLE SCREEN: the Link is brought out. LINK MAP: on its map. The arrow or the pause menu: as it was left, but for a panel LINK PANEL had opened */
  window.onLinkOut = function (map) { if (map || keyed) { keyed = false; keyDrawer(false); } };
  function drawPanel() {
    slideNow();
    var pw = panelW(), x = Math.round(W - pw * panelT), tw = pullW(), th = Math.round(54 * layout.tabH / 14), ty = (H - th) >> 1;
    if (panelT > 0) {
      // what the panel covers takes no taps
      buttons = buttons.filter(function (b) { return b.x + b.w / 2 < x - tw; });
      if (mapBox) { mapBox.w = Math.max(0, Math.min(mapBox.w, x - mapBox.x)); }
      fill(0, 0, x, H, 'rgba(0,0,0,' + (0.35 * panelT).toFixed(3) + ')');
      fill(x, 0, W - x, H, '#0a0d22'); fill(x, 0, 1, H, '#e2b95a'); fill(x + 1, 0, 1, H, '#2a140a'); fill(x + 2, 0, 1, H, '#9a7428');
      var h = layout.tabH, fy = h + 5, fx = x + 5, fw = pw - 7, fh = H - fy - 2;
      drawTabs(x + 5, 3, pw - 7);
      ctx.fillStyle = C.cyan4; ctx.fillRect(fx, fy, fw, 1); ctx.fillRect(fx, fy + fh - 1, fw, 1); ctx.fillRect(fx, fy, 1, fh); ctx.fillRect(fx + fw - 1, fy, 1, fh);
      [[fx, fy], [fx + fw - 1, fy], [fx, fy + fh - 1], [fx + fw - 1, fy + fh - 1]].forEach(function (c) { for (var i = -2; i <= 2; i++) fill(c[0] - (2 - Math.abs(i)), c[1] + i, 5 - 2 * Math.abs(i), 1, C.gold); });
      ({ drops: drawDrops, quest: drawQuest, souls: drawSouls, status: drawStatus })[tab]({ x: fx + 3, y: fy + 3, w: fw - 6, h: fh - 6 });
    }
    ctx.drawImage(MA.tab(tw, th, drawer), x - tw, ty);
    var pad = Math.max(8, Math.round(dp(20)));
    var hx = Math.max(0, x - tw - pad); buttons.push({ x: hx, y: ty - pad, w: x + (panelT > 0 ? 4 : 0) - hx, h: th + 2 * pad, fn: function () { keyed = false; setDrawer(!drawer); }, label: 'PULL' });
    mark('pull', x - tw, ty, tw, th);
  }
  function drawTabs(x0, y, wAll) {
    var w = Math.floor(wAll / tabs.length), h = layout.tabH, ty = y + 2 + ((h - 8) >> 1);
    var pic = tabs.every(function (t) { return w >= G.width(TAB_NAMES[t]) + 15; });            // a narrow panel: the words alone, on every tab
    tabs.forEach(function (t, i) {
      var sel = t === tab, x = x0 + i * w;
      tabBox(x, y, w, h, sel);
      if (sel) { fill(x + 1, y + 1, w - 2, 1, C.gold); fill(x + 1, y + 1, 1, h - 1, C.gold); fill(x + w - 2, y + 1, 1, h - 1, C.gold); }
      var nw = G.width(TAB_NAMES[t]);
      if (pic) TAB_PICS[t].forEach(function (r, j) { for (var k = 0; k < 9; k++) if (r.charAt(k) === '#') fill(x + ((w - nw - 11) >> 1) + k, y + 1 + ((h - 9) >> 1) + j, 1, 1, sel ? C.yellow : C.cyan); });
      G.text(ctx, TAB_NAMES[t], x + ((w - nw + (pic ? 11 : 0)) >> 1), ty, sel ? C.yellow : C.pale2);
      buttons.push({ x: x, y: y - 3, w: w, h: h + 4, fn: function () { tab = t; save('as.tab', t); }, label: TAB_NAMES[t] });
      mark('tab_' + t, x, y, w, h);
    });
    mark('tabs', x0, y, w * tabs.length, h);
  }

  function press(b, x) { b.fn(x - b.x < b.w / 3 ? -1 : 1); draw(); }
  function buttonAt(x, y) { for (var i = buttons.length - 1; i >= 0; i--) { var b = buttons[i]; if (x >= b.x && x < b.x + b.w && y >= b.y && y < b.y + b.h) return b; } return null; }
  function tapAt(x, y) {
    var b = buttonAt(x, y); if (b) { press(b, x); return; }
    var l = listAt(x, y); if (l && l.tap) { l.tap(y, x); draw(); }
  }
  function inBox(b, x, y) { return b && x >= b.x && x < b.x + b.w && y >= b.y && y < b.y + b.h; }
  function listAt(x, y) { for (var i = 0; i < lists.length; i++) if (inBox(lists[i], x, y)) return lists[i]; return null; }
  cv.addEventListener('pointermove', function (e) {
    var q = pageXY(e), x = q[0], y = q[1];
    if (listDrag && e.pointerId === listDrag.id) {
      var d = y - listDrag.y;
      if (!listDrag.moved && Math.abs(d) > 5) listDrag.moved = true;
      if (listDrag.moved) { at[listDrag.key] = listDrag.top - d; draw(); }
      return;
    }
    if (!mapDrag || e.pointerId !== mapDrag.id) return;
    var dx = x - mapDrag.x, dy = y - mapDrag.y;
    if (!mapDrag.moved && Math.abs(dx) + Math.abs(dy) > 5) mapDrag.moved = true;
    if (mapDrag.moved && mapBox && mapBox.pan) { mapPan.x = mapDrag.px + dx; mapPan.y = mapDrag.py + dy; draw(); }
  });
  cv.addEventListener('pointerup', function (e) {
    if (listDrag && e.pointerId === listDrag.id) {
      var ld = listDrag; listDrag = null;
      if (!ld.moved && ld.tap) { ld.tap(ld.y, ld.x); draw(); }
      return;
    }
    if (mapDrag && e.pointerId === mapDrag.id) {
      var md = mapDrag; mapDrag = null;
      if (!md.moved) { opts.zoom = opts.zoom === 2 ? 1 : 2; mapPan.x = mapPan.y = 0; save('as.opts', opts); draw(); }
    }
  });
  cv.addEventListener('pointercancel', function () { listDrag = mapDrag = null; });
  cv.addEventListener('pointerdown', function (e) {
    var q = pageXY(e), x = q[0], y = q[1];
    if (tourShown) { var tb = buttonAt(x, y); if (tb) press(tb, x); return; }      // the tour's card takes every tap: no drags under it
    var b = buttonAt(x, y); if (b) { press(b, x); return; }
    if (report && !reportClosed) return;
    var l = listAt(x, y), cap = function () { try { cv.setPointerCapture(e.pointerId); } catch (err) {} };
    if (l) { listDrag = { id: e.pointerId, key: l.key, x: x, y: y, top: at[l.key] || 0, moved: false, tap: l.tap }; cap(); return; }
    if (inBox(mapBox, x, y)) { mapDrag = { id: e.pointerId, x: x, y: y, px: mapPan.x, py: mapPan.y, moved: false }; cap(); }
  });
  // ------------------------------------------------------------------ the Link screen's app tour (0.12, DUAL PLAYBOOK 14, after Shantae Dual 0.62)
  // Starts by itself once a game has played calmly for 3 s (in a room, not paused, no scene, no report), the first time; LINK TOUR, under SETTINGS >
  // LINK PANEL in the pause menu, shows it again (onMenu). Each step shows its tab, frames the part it's about in gold (recorded by mark() as the page draws it), dims the rest and says what
  // the part does. The game keeps running: a scene, the pause menu or the ending hides the tour, which comes back at the same step. At the end the
  // player's tab comes back. Dual only (DUAL): mark() stores nothing without it. Seen mark: 'as.tour' (the launcher's is 'as.menuTour').
  var TOUR_KEY = 'as.tour', tourBox = {}, tourStep = -1, tourAsked = false, tourCalm = 0, tourShown = false, tourCard = null, tourSaved = null, TOUR_CALM = 45;
  function mark(k, x, y, w, h) { if (DUAL) tourBox[k] = { x: x, y: y, w: w, h: h }; }
  function tourSeen() { try { return !!store.getItem(TOUR_KEY); } catch (e) { return false; } }
  function tourMark() { try { store.setItem(TOUR_KEY, '1'); } catch (e) {} }
  function tourCalmNow() { return !!ram && !quiet && !report && !(Native.paused && Native.paused()); }
  function tourLive() { return DUAL && tourStep >= 0 && !!ram && !quiet && !(report && !reportClosed) && !(Native.paused && Native.paused()); }
  function tourTick() {
    if (!DUAL) return;
    tourCalm = tourCalmNow() ? tourCalm + 1 : 0;
    if (tourStep < 0 && !tourAsked && tourCalm >= TOUR_CALM && !tourSeen()) { tourAsked = true; tourBegin(); }
  }
  function tourBegin() { if (!tourSaved) tourSaved = { tab: tab, open: drawer }; tourStep = 0; }
  function tourEnd(seen) {
    tourStep = -1;
    if (tourSaved) { if (tabs.indexOf(tourSaved.tab) >= 0) tab = tourSaved.tab; setDrawer(tourSaved.open, true); tourSaved = null; }
    if (seen) tourMark();
  }
  /** [id, title, words, tab, parts] for each step: the first part that leaves room for the card is framed */
  function tourSteps() {
    var s = [['map', 'The castle', 'The whole castle, filled in as you explore. The flashing white square is you. Red rooms save, orange rooms warp. Small squares are items you left behind, gold diamonds are souls. Tap the map to zoom, and drag it to look around. The game keeps running during the tour.', 'map', ['map', 'area']]];
    if (opts.guide) s.push(['next', 'Next', 'The next boss or key soul in the game\'s order. It stays hidden until you tap it.', 'map', ['next', 'tab_map']]);
    s.push(['pull', 'The Link panel', 'Tap this tab to slide the Link panel in over the map, and again to put it away. It has your drops, quest, souls and status.', 'map', ['pull']]);
    s.push(['tabs', 'Its pages', 'Tap a name at the top to change the page.', 'drops', ['tabs']]);
    s.push(['drops', 'Drops', 'The enemies of the area you are in. The large card is the last one you beat: its soul and items, and the chance of each at your luck. Tap a row to see that enemy instead.', 'drops', ['dropCard', 'tab_drops']]);
    s.push(['track', 'Track a drop', 'Tap Track and the app counts your kills until you get one. The map lights the rooms where that enemy lives.', 'drops', ['track', 'tab_drops']]);
    s.push(['filter', 'Filter', 'Tap Filter for only the enemies here whose soul you still need.', 'drops', ['filter', 'tab_drops']]);
    s.push(['quest', 'Quest', 'Bosses and the souls that open the way, ticked off as you go, and the items found in each area.', 'quest', ['quest', 'tab_quest']]);
    s.push(['souls', 'Souls', 'Every soul by its kind. Tap one to read what it does and who gives it.', 'souls', ['soul', 'tab_souls']]);
    s.push(['status', 'Status', 'Your stats, what you wear and how much you have found.', 'status', ['found', 'tab_status']]);
    s.push(['menu', 'The pause menu', 'Save states and settings are in the pause menu: press Back, or Select and Start together. Settings, then Link panel, shows this tour again.', 'map', []]);
    return s;
  }
  /** Before anything is drawn: the step's tab (not saved) */
  function tourApply() {
    if (!tourLive()) return;
    var st = tourSteps()[tourStep];
    if (!st) { tourEnd(true); return; }
    if (tabs.indexOf(st[3]) >= 0) { tab = st[3]; setDrawer(true, true); } else setDrawer(false, true);
  }
  function tourGo(n) { var N = tourSteps().length; if (n < 0) tourEnd(false); else if (n >= N) tourEnd(true); else tourStep = n; }
  function tourWrap(s, w) {
    var lines = [''];
    String(s).split(' ').forEach(function (wd) { wd = G.fit(wd, w); var t = lines[lines.length - 1]; if (t && G.width(t + ' ' + wd) > w) lines.push(wd); else lines[lines.length - 1] = t ? t + ' ' + wd : wd; });
    return lines;
  }
  /** Where the card goes round part p (null: the middle): the bigger space above or below, else the other, else beside, the wider side first */
  function tourPlace(p, words) {
    var cw = Math.min(W - 16, 240), lines = tourWrap(words, cw - 20), ch = 29 + lines.length * 9 + 13;
    if (!p) return { x: (W - cw) >> 1, y: (H - ch) >> 1, w: cw, h: ch, lines: lines, where: 'middle' };
    var above = p.y - 4 - 2, below = H - (p.y + p.h + 4) - 2, fa = above >= ch + 2, fb = below >= ch + 2;
    if (fa && (above >= below || !fb)) return { x: (W - cw) >> 1, y: Math.max(2, Math.min(Math.round((p.y - 4 - ch) / 2), p.y - 6 - ch)), w: cw, h: ch, lines: lines, where: 'above' };
    if (fb) { var top = p.y + p.h + 4; return { x: (W - cw) >> 1, y: Math.max(top + 2, Math.min(top + Math.round((H - top - ch) / 2), H - 2 - ch)), w: cw, h: ch, lines: lines, where: 'below' }; }
    var left = p.x - 6, right = W - (p.x + p.w + 4) - 2, side = right >= left ? 'right' : 'left', room = Math.min(240, (side === 'right' ? right : left) - 2);
    if (room < 120) return null;
    lines = tourWrap(words, room - 20); ch = 29 + lines.length * 9 + 13;
    if (ch > H - 4) return null;
    return { x: side === 'right' ? p.x + p.w + 6 : p.x - 6 - room, y: Math.max(2, Math.min(H - 2 - ch, Math.round(p.y + p.h / 2 - ch / 2))), w: room, h: ch, lines: lines, where: side };
  }
  function tourPart(k) {
    var b = tourBox[k]; if (!b) return null;
    var x0 = Math.max(3, b.x), y0 = Math.max(3, b.y), x1 = Math.min(W - 3, b.x + b.w), y1 = Math.min(H - 3, b.y + b.h);
    return x1 > x0 && y1 > y0 ? { x: x0, y: y0, w: x1 - x0, h: y1 - y0, key: k } : null;
  }
  /** Last in the draw: the dim, the frame, the catch-all, the card, its buttons */
  function drawTour() {
    var steps = tourSteps(), st = steps[tourStep];
    if (!st) return;
    var part = null, card = null;
    for (var i = 0; i < st[4].length && !card; i++) { part = tourPart(st[4][i]); if (part) card = tourPlace(part, st[2]); }
    if (!card) { part = null; card = tourPlace(null, st[2]); }        // a part not drawn yet (a map still being read): the card in the middle
    ctx.fillStyle = 'rgba(0,0,0,0.6)';
    if (part) {
      var hx = part.x - 3, hy = part.y - 3, hw = part.w + 6, hh = part.h + 6;
      ctx.fillRect(0, 0, W, hy); ctx.fillRect(0, hy + hh, W, H - hy - hh); ctx.fillRect(0, hy, hx, hh); ctx.fillRect(hx + hw, hy, W - hx - hw, hh);
      ctx.fillStyle = '#ffd23c';                                    // 2 px of gold just outside the part, inside the 3 px clamp
      ctx.fillRect(part.x - 3, part.y - 3, part.w + 6, 2); ctx.fillRect(part.x - 3, part.y + part.h + 1, part.w + 6, 2);
      ctx.fillRect(part.x - 3, part.y - 1, 2, part.h + 2); ctx.fillRect(part.x + part.w + 1, part.y - 1, 2, part.h + 2);
    } else ctx.fillRect(0, 0, W, H);
    buttons.push({ x: 0, y: 0, w: W, h: H, fn: function () {}, label: 'TOUR' });      // the catch-all, before the card's buttons
    panel(card.x, card.y, card.w, card.h);
    G.text(ctx, st[1], card.x + 10, card.y + 6, C.yellow);
    G.textR(ctx, (tourStep + 1) + '/' + steps.length, card.x + card.w - 10, card.y + 6, C.pale2);
    card.lines.forEach(function (l, j) { G.text(ctx, l, card.x + 10, card.y + 18 + j * 9, C.white); });
    var bh = 13, bw = 44, by = card.y + card.h - 7 - bh, first = tourStep === 0, last = tourStep === steps.length - 1;
    var bs = [{ x: card.x + 7, label: first ? 'Skip' : 'Back', fn: function () { if (first) tourEnd(true); else tourGo(tourStep - 1); } },
              { x: card.x + card.w - 7 - bw, label: last ? 'Done' : 'Next', fn: function () { tourGo(tourStep + 1); } }];
    bs.forEach(function (b, j) {
      ctx.fillStyle = j ? '#ffd23c' : C.teal; ctx.fillRect(b.x, by, bw, bh);
      ctx.fillStyle = j ? C.plum : C.navy; ctx.fillRect(b.x + 1, by + 1, bw - 2, bh - 2);
      G.textC(ctx, b.label, b.x + bw / 2, by + 3, j ? C.yellow : C.white);
      buttons.push({ x: b.x, y: by, w: bw, h: bh, fn: b.fn, label: 'TOUR ' + b.label });
    });
    tourShown = true;
    tourCard = { step: tourStep, id: st[0], title: st[1], words: st[2], lines: card.lines, tab: tab, frame: part, part: part ? part.key : null,
                 card: { x: card.x, y: card.y, w: card.w, h: card.h }, where: card.where, buttons: bs.map(function (b) { return { x: b.x, y: by, w: bw, h: bh, label: b.label }; }) };
  }
  window._linkTour = function () { return { live: tourLive(), shown: tourShown, card: tourShown ? tourCard : null, step: tourStep, calm: tourCalm, seen: tourSeen(),
    tab: tab, steps: tourSteps().map(function (s) { return [s[0], s[1], s[2], s[3], s[4]]; }), parts: tourBox, W: W, H: H }; };
  window._linkTourGo = function (n) { if (n < 0) tourEnd(false); else { if (tourStep < 0) tourBegin(); tourGo(n); } draw(); };
  window._linkTourReset = function () { try { store.removeItem(TOUR_KEY); } catch (e) {} tourAsked = false; tourCalm = 0; };

  window.__as = { route: steps, nextMark: function () { return nextMark; }, setTab: function (t) { tab = t; draw(); }, drawer: function (on) { if (on != null) { setDrawer(!!on, true); draw(); } return { on: drawer, t: panelT, x: Math.round(W - panelW() * panelT), w: panelW() }; }, tick: tick, tab: function () { return tab; }, size: function () { return [W, H]; },
    layout: function () { return layout; }, buttons: function () { return buttons.map(function (b) { return { x: b.x, y: b.y, w: b.w, h: b.h, label: b.label }; }); },
    tap: function (x, y) { tapAt(x, y); }, opts: function () { return opts; }, at: function (n) { tickN = n; draw(); }, parts: function () { return tourBox; },
    listBox: function (k) { draw(); return lists.filter(function (l) { return l.key === k; }).map(function (l) { return { x: l.x, y: l.y, w: l.w, h: l.h }; })[0] || null; }, setWatch: function (k) { if (watch) watch.kills = k; }, pick: function (id) { pickedEnemy = id; draw(); }, drops: function () { draw(); return { key: hereKey(), ids: dropList(true).map(function (e) { return e.id; }), shown: dropList().map(function (e) { return e.id; }), card: cardId, top: at.drops || 0 }; }, marks: function () { return marksNow(); }, cell: function () { return cellNow(); }, next: function () { return nextStep(); }, ram: function () { return ram; }, progress: function () { return progress(); }, map: function () { return mapBox; }, lists: function () { return lists.map(function (l) { return [l.key, l.x, l.y, l.w, l.h]; }); }, at: function (n) { tickN = n; draw(); }, chances: function (id) { return chances(world.enemies[id]); }, steps: function () { return steps().map(function (s) { return [s.name, s.a, s.done()]; }); }, held: function (id) { return held(id); }, soul: function (k, i) { tab = 'souls'; kindAt = k; pickedSoul[k] = i; draw(); }, world: function () { return world; }, shown: function (x, y) { return shown(x, y); },
    quiet: function () { return { quiet: quiet, run: quietRun, logo: logoBox, closed: reportClosed, report: !!report, sig: sigBox, pad: endPad, small: endSmall, ink: report ? report.ink.length : 0, next: nextShown }; } };

  resize();
  loadRom();
  setInterval(tick, 66);
})();
