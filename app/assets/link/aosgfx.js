/* aosgfx.js - what the two pages read from the player's own Aria of Sorrow ROM: its names and texts, the enemy table and every enemy's picture, the
 * castle's map, and what stands in each room. Nothing of the game ships with the app; the small letters are the app's own (tools/letters.py). RAM-MAP.md
 * has the addresses. The sprite formats were worked out with the help of DSVEdit's notes on the series (MIT, by LagoLunatic).
 *   FG.init(romFn)   romFn(off, len) -> base64 (Native.rom / Host.rom)
 *   FG.text / textR / textC / width / fit / wrap   the small letters in any colour, 7 pixels tall (they work before there is a ROM)
 *   FG.str(n)        a line of the game's text; FG.item(id), FG.about(id), FG.area(a)
 *   FG.world()       the map, the enemies, the rooms, the pickups and the bosses (made at the first call)
 * An item's number: 1-32 used, 33-91 weapons, 92-136 worn, then souls: 200 + 64 * kind (0 red, 1 blue, 2 yellow, 3 ability) + place from 1 (aoswatch.h). */
(function (root) {
  'use strict';
  var FG = { ok: false, GH: 7, LH: 9 }, rom = null, blocks = {};
  var R = FG.R = { STR: 0x506B38, ENEMY: 0x0E9644, AREAS: 0x001990, MAP: 0x116650, LINES: 0x117DD0, SECRETS: 0x1183B0, HIDDEN: 0x4F1054,
                   SKY1: 0x4F60EC, SKY2: 0x4F7620, SKYBLK: 0x50BE38, SKYMAP: 0x0E7444, SKYPAL: 0x0E5F68 };
  FG.b64 = function (s) { var b = atob(s || ''), a = new Uint8Array(b.length); for (var i = 0; i < b.length; i++) a[i] = b.charCodeAt(i); return a; };
  function u16(b, o) { return b[o] | b[o + 1] << 8; }
  function s16(b, o) { var v = u16(b, o); return v & 0x8000 ? v - 0x10000 : v; }
  function s8(v) { return v & 0x80 ? v - 0x100 : v; }
  function u32(b, o) { return (b[o] | b[o + 1] << 8 | b[o + 2] << 16 | b[o + 3] << 24) >>> 0; }
  FG.u16 = u16; FG.u32 = u32;
  /** ROM bytes, read 32 KB at a time and kept. */
  function get(off, len) {
    var out = new Uint8Array(len);
    for (var i = 0; i < len;) {
      var n = (off + i) >> 15, o = (off + i) & 0x7FFF, b = blocks[n] || (blocks[n] = FG.b64(rom(n << 15, 0x8000))), k = Math.min(len - i, 0x8000 - o);
      out.set(b.subarray(o, o + k), i); i += k;
    }
    return out;
  }
  FG.bytes = get;
  function ptr(off) { return u32(get(off, 4), 0) - 0x08000000; }
  FG.canvas = function (w, h) { var c = document.createElement('canvas'); c.width = w; c.height = h; return c; };

  // ---- letters
  var glyphs = {}, inks = {};
  // LETTERS (written by tools/letters.py)
  var LETTERS = {
    'A': '01110|10001|10001|11111|10001|10001|10001', 'B': '11110|10001|10001|11110|10001|10001|11110', 'C': '01110|10001|10000|10000|10000|10001|01110', 'D': '11110|10001|10001|10001|10001|10001|11110',
    'E': '1111|1000|1000|1110|1000|1000|1111', 'F': '1111|1000|1000|1110|1000|1000|1000', 'G': '01110|10001|10000|10011|10001|10001|01111', 'H': '10001|10001|10001|11111|10001|10001|10001',
    'I': '111|010|010|010|010|010|111', 'J': '0011|0001|0001|0001|0001|1001|0110', 'K': '10001|10010|10100|11000|10100|10010|10001', 'L': '1000|1000|1000|1000|1000|1000|1111',
    'M': '10001|11011|10101|10101|10001|10001|10001', 'N': '10001|11001|10101|10101|10011|10001|10001', 'O': '01110|10001|10001|10001|10001|10001|01110', 'P': '11110|10001|10001|11110|10000|10000|10000',
    'Q': '01110|10001|10001|10001|10101|10010|01101', 'R': '11110|10001|10001|11110|10100|10010|10001', 'S': '01111|10000|10000|01110|00001|00001|11110', 'T': '11111|00100|00100|00100|00100|00100|00100',
    'U': '10001|10001|10001|10001|10001|10001|01110', 'V': '10001|10001|10001|10001|01010|01010|00100', 'W': '10001|10001|10001|10101|10101|11011|10001', 'X': '10001|10001|01010|00100|01010|10001|10001',
    'Y': '10001|10001|01010|00100|00100|00100|00100', 'Z': '11111|00001|00010|00100|01000|10000|11111', 'a': '0000|0000|0110|0001|0111|1001|0111', 'b': '1000|1000|1110|1001|1001|1001|1110',
    'c': '000|000|011|100|100|100|011', 'd': '0001|0001|0111|1001|1001|1001|0111', 'e': '0000|0000|0110|1001|1111|1000|0111', 'f': '011|010|111|010|010|010|010',
    'g': '0000|0000|0111|1001|1001|1001|0111|0001|0110', 'h': '1000|1000|1110|1001|1001|1001|1001', 'i': '1|0|1|1|1|1|1', 'j': '01|00|01|01|01|01|01|01|10',
    'k': '1000|1000|1001|1010|1100|1010|1001', 'l': '10|10|10|10|10|10|01', 'm': '00000|00000|11010|10101|10101|10101|10101', 'n': '0000|0000|1110|1001|1001|1001|1001',
    'o': '0000|0000|0110|1001|1001|1001|0110', 'p': '0000|0000|1110|1001|1001|1001|1110|1000|1000', 'q': '0000|0000|0111|1001|1001|1001|0111|0001|0001', 'r': '000|000|101|110|100|100|100',
    's': '0000|0000|0111|1000|0110|0001|1110', 't': '010|010|111|010|010|010|001', 'u': '0000|0000|1001|1001|1001|1001|0111', 'v': '00000|00000|10001|10001|01010|01010|00100',
    'w': '00000|00000|10001|10001|10101|10101|01010', 'x': '0000|0000|1001|1001|0110|1001|1001', 'y': '0000|0000|1001|1001|1001|1001|0111|0001|0110', 'z': '0000|0000|1111|0010|0100|1000|1111',
    '0': '0110|1001|1001|1001|1001|1001|0110', '1': '010|110|010|010|010|010|111', '2': '0110|1001|0001|0010|0100|1000|1111', '3': '1110|0001|0001|0110|0001|0001|1110',
    '4': '0010|0110|1010|1010|1111|0010|0010', '5': '1111|1000|1110|0001|0001|1001|0110', '6': '0110|1000|1000|1110|1001|1001|0110', '7': '1111|0001|0010|0010|0100|0100|0100',
    '8': '0110|1001|1001|0110|1001|1001|0110', '9': '0110|1001|1001|0111|0001|0001|0110', '?': '0110|1001|0001|0010|0100|0000|0100', '!': '1|1|1|1|1|0|1',
    '.': '0|0|0|0|0|0|1', ',': '00|00|00|00|01|01|10', '\'': '1|1|0|0|0|0|0', '"': '101|101|000|000|000|000|000',
    ':': '0|1|0|0|0|1|0', ';': '00|01|00|00|01|01|10', '-': '000|000|000|111|000|000|000', '+': '00000|00100|00100|11111|00100|00100|00000',
    '=': '0000|0000|1111|0000|1111|0000|0000', '/': '001|001|010|010|010|100|100', '%': '11001|11010|00010|00100|01000|01011|10011', '(': '01|10|10|10|10|10|01',
    ')': '10|01|01|01|01|01|10', '[': '11|10|10|10|10|10|11', ']': '11|01|01|01|01|01|11', '&': '01100|10010|10100|01000|10101|10010|01101',
    '*': '00000|10101|01110|11111|01110|10101|00000', '#': '01010|11111|01010|01010|01010|11111|01010', '$': '00100|01111|10100|01110|00101|11110|00100', '|': '1|1|1|1|1|1|1',
    '>': '1000|1100|1110|1111|1110|1100|1000', '<': '0001|0011|0111|1111|0111|0011|0001', '^': '0000000|0001000|0011100|0111110|1111111|0000000|0000000', '_': '0000000|1111111|0111110|0011100|0001000|0000000|0000000',
    '\u0001': '0000001|0000011|0000110|1001100|1111000|0110000|0000000'
  };
  // END LETTERS
  for (var ch0 in LETTERS) (function (rows) { glyphs[ch0] = { w: rows[0].length, rows: rows }; })(LETTERS[ch0].split('|'));
  function sheet(col) {
    var s = inks[col];
    if (s) return s;
    var keys = Object.keys(glyphs), c = FG.canvas(keys.length * 8, 9), x = c.getContext('2d'), pos = {};
    x.fillStyle = col;
    keys.forEach(function (k, i) {
      var g = glyphs[k]; pos[k] = i * 8;
      for (var y = 0; y < g.rows.length; y++) for (var xx = 0; xx < g.w; xx++) if (g.rows[y][xx] === '1') x.fillRect(i * 8 + xx, y, 1, 1);
    });
    return (inks[col] = { c: c, pos: pos });
  }
  FG.width = function (s) { s = String(s); var w = 0; for (var i = 0; i < s.length; i++) { var g = glyphs[s[i]]; w += (g ? g.w : 3) + 1; } return Math.max(0, w - 1); };
  FG.text = function (ctx, s, x, y, col, scale) {
    s = String(s); scale = scale || 1; x = Math.round(x); y = Math.round(y);
    var sh = sheet(col || '#fff');
    for (var i = 0; i < s.length; i++) {
      var g = glyphs[s[i]];
      if (!g) { x += 4 * scale; continue; }
      ctx.drawImage(sh.c, sh.pos[s[i]], 0, g.w, 9, x, y, g.w * scale, 9 * scale);
      x += (g.w + 1) * scale;
    }
    return x;
  };
  FG.textR = function (ctx, s, rx, y, col, scale) { FG.text(ctx, s, rx - FG.width(s) * (scale || 1), y, col, scale); };
  FG.textC = function (ctx, s, cx, y, col, scale) { FG.text(ctx, s, cx - Math.floor(FG.width(s) * (scale || 1) / 2), y, col, scale); };
  FG.fit = function (s, w) { s = String(s); while (s && FG.width(s) > w) s = s.slice(0, -1); return s; };
  FG.wrap = function (s, w, max) {
    var out = [''];
    String(s).split(/\s+/).forEach(function (wd) { wd = FG.fit(wd, w); var t = out[out.length - 1]; if (t && FG.width(t + ' ' + wd) > w) out.push(wd); else out[out.length - 1] = t ? t + ' ' + wd : wd; });
    return max ? out.slice(0, max) : out;
  };

  // ---- the game's text: plain ASCII between 01 00 and 0A, 06 a new line, 0B to 10 a button's picture
  var strs = {}, KEYS = { 11: 'B', 12: 'A', 13: 'L', 14: 'R', 15: 'Up', 16: 'Down' };
  FG.str = function (n) {
    if (strs[n] != null) return strs[n];
    var p = ptr(R.STR + n * 4), b = get(p, 240), s = '';
    for (var i = b[0] === 1 && !b[1] ? 2 : 0; i < 240 && b[i] !== 0x0A; i++) { var c = b[i]; s += c >= 32 && c < 127 ? String.fromCharCode(c) : KEYS[c] || ' '; }
    return (strs[n] = s.replace(/\s+/g, ' ').trim());
  };
  var SOUL_NAME = [0xE3, 0x11B, 0x133, 0x156], SOUL_TEXT = [0x1E4, 0x21C, 0x234, 0x257];
  FG.SOUL = 200; FG.SOULS = [56, 24, 35, 6]; FG.KIND = ['Red', 'Blue', 'Yellow', 'Ability'];
  FG.soulId = function (kind, place) { return FG.SOUL + 64 * kind + place; };
  /** [kind, place from 1] of a soul's number, or null */
  FG.soulOf = function (id) { return id > FG.SOUL ? [(id - FG.SOUL) >> 6, (id - FG.SOUL) & 63] : null; };
  FG.soul = function (kind, place) { return FG.str(SOUL_NAME[kind] + place - 1); };
  FG.item = function (id) { var s = FG.soulOf(id); return s ? FG.soul(s[0], s[1]) + ' soul' : id >= 1 && id <= 136 ? FG.str(0x5A + id) : ''; };
  FG.about = function (id) { var s = FG.soulOf(id); return s ? FG.str(SOUL_TEXT[s[0]] + s[1] - 1) : id >= 1 && id <= 136 ? FG.str(0x15B + id) : ''; };
  FG.area = function (a) { return a >= 0 && a < 12 ? FG.str(0x3B7 + a) : ''; };

  // ---- the castle
  var ROOMS = [45, 17, 22, 29, 22, 15, 35, 56, 23, 26, 12, 41], world = null, MW = 64, MH = 47;
  FG.MW = MW; FG.MH = MH; FG.REALM = 35;                                     // rows 35 on: the Chaotic Realm, which the game's own map never shows
  // the bosses: their row, and the bit of 0200037E that says they're beaten
  var BOSS = { 0x21: 11, 0x36: 10, 0x3C: 15, 0x45: 12, 0x6A: 4, 0x6B: 1, 0x6C: 5, 0x6D: 6, 0x6E: 2, 0x6F: 0, 0x70: 7 };
  FG.isBoss = function (id) { return BOSS[id] != null; };
  FG.bossName = function (id) { return id === 0x6E ? 'Julius Belmont' : FG.str(0x25D + id); };
  FG.world = function () {
    if (world) return world;
    var w = { kind: new Uint8Array(MW * MH), left: new Uint8Array(MW * MH), top: new Uint8Array(MW * MH), area: new Int8Array(MW * MH).fill(-1), room: new Int16Array(MW * MH).fill(-1),
              enemies: [], rooms: [], items: [], souls: {}, bosses: [], secrets: [], hidden: {}, total: 0 };
    var i, k, a, q, m = get(R.MAP, MW * MH * 2), l = get(R.LINES, 32 * MH), byRoom = {};
    for (a = 0; a < 12; a++) for (q = 0; q < ROOMS[a]; q++) { byRoom[a + '/' + q] = w.rooms.length; w.rooms.push({ id: w.rooms.length, a: a, q: q, x: 0, y: 0, cells: [], enemies: [] }); }
    // a cell: its room (6 bits), its area (4), a warp (bit 14), a save (bit 15). A half byte of lines: the left side's in the low two bits, the top's above:
    // 0 open, 1 a wall that opens, 2 a door, 3 a wall
    for (k = 0; k < MW * MH; k++) {
      var c = u16(m, k * 2), h = k & 1 ? l[k >> 1] & 15 : l[k >> 1] >> 4;
      w.left[k] = h & 3; w.top[k] = h >> 2;
      if (c === 0xFFFF) continue;
      w.kind[k] = c & 0x8000 ? 2 : c & 0x4000 ? 3 : 1; w.area[k] = c >> 6 & 15;
      if (k < FG.REALM * MW) w.total++;
      var r = byRoom[(c >> 6 & 15) + '/' + (c & 63)]; if (r != null) { w.room[k] = r; w.rooms[r].cells.push([k % MW, Math.floor(k / MW)]); }
    }
    var s = get(R.SECRETS, 64); for (i = 0; s[i * 2] < 0x80 && i < 32; i++) { var sy = s8(s[i * 2 + 1]); w.secrets.push({ x: s[i * 2], y: Math.abs(sy), left: sy < 0 }); }
    s = get(R.HIDDEN, 32); for (i = 0; s[i * 2] && i < 16; i++) w.hidden[s[i * 2 + 1] * MW + s[i * 2]] = 1;
    var t = get(R.ENEMY, 113 * 0x24);
    for (i = 0; i < 113; i++) {
      var o = i * 0x24, d = [];
      if (u16(t, o + 8)) d.push({ id: u16(t, o + 8), rar: t[o + 0x15], how: 1 });
      if (u16(t, o + 10)) d.push({ id: u16(t, o + 10), rar: t[o + 0x16], how: 2 });
      if (t[o + 0x18]) { d.unshift({ id: FG.soulId(t[o + 0x17], t[o + 0x18]), rar: t[o + 0x12], how: 0 }); (w.souls[d[0].id] = w.souls[d[0].id] || []).push({ enemy: i }); }
      w.enemies.push({ id: i, name: FG.bossName(i), hp: u16(t, o + 12), xp: u16(t, o + 16), atk: t[o + 0x13], def: t[o + 0x14], drops: d, boss: BOSS[i] != null, rooms: [] });
    }
    var areas = ptr(R.AREAS);
    w.rooms.forEach(function (rm) {
      var rec = get(ptr(ptr(areas + rm.a * 4) + rm.q * 4), 0x24), e = u32(rec, 0x14) - 0x08000000, p = u16(rec, 0x22); rm.x = p & 127; rm.y = p >> 7 & 127;
      for (i = 0; i < 100 && e > 0; i++, e += 12) {
        var b = get(e, 12); if (u16(b, 0) === 0x7FFF) break;
        var x = rm.x + (s16(b, 0) >> 8), y = rm.y + (s16(b, 2) >> 8), ty = b[5], su = b[6], va = u16(b, 8), vb = u16(b, 10);
        if (ty === 1 && su < 113) {
          if (rm.enemies.indexOf(su) < 0) { rm.enemies.push(su); w.enemies[su].rooms.push(rm.id); }
          if (BOSS[su] != null && !w.bosses.some(function (z) { return z.id === su; })) w.bosses.push({ id: su, f: BOSS[su], x: x, y: y, a: rm.a, r: rm.id });      // the first room that holds it: four come back as ordinary enemies
        } else if (ty >= 4 && ty <= 6) {
          // subtype 1 money, 2 used, 3 weapon, 4 worn (varB from 0), 5 to 8 a soul of that kind (varB from 1); type 5 on Hard only
          var id = su === 2 ? vb + 1 : su === 3 ? vb + 33 : su === 4 ? vb + 92 : su >= 5 && su <= 8 ? FG.soulId(su - 5, vb) : 0, it = { id: id, f: va, x: x, y: y, a: rm.a, r: rm.id, hard: ty === 5, all: ty === 6 };
          w.items.push(it); if (su >= 5) (w.souls[id] = w.souls[id] || []).push({ item: it });
        }
      }
    });
    return (world = w);
  };
  /** The BIOS's LZ77 */
  function unlz(off) {
    var h = get(off, 4), n = h[1] | h[2] << 8 | h[3] << 16, out = new Uint8Array(n), o = 0, p = 4, b;
    if (h[0] !== 0x10 || n > 0x20000) return null;
    b = get(off, Math.min(n + (n >> 3) + 16, 0x800000 - off));
    while (o < n) { var f = b[p++]; for (var i = 0; i < 8 && o < n; i++, f <<= 1) { if (f & 0x80) { var c = b[p] << 8 | b[p + 1], k = (c >> 12) + 3, d = (c & 0xFFF) + 1; p += 2; while (k-- && o < n) { out[o] = out[o - d]; o++; } } else out[o++] = b[p++]; } }
    return out;
  }

  // ---- enemies: [tiles, sprite, palette, the palette's row, the frame that shows it best (looked at one by one), 1 = one sheet whatever the parts say]
  // tiles: { 1 LZ77 or 0 plain, 4, 16, height / 8 } and its pointer; or a list of those. A sheet is 16 tiles wide.
  var FOES = [[0x1F422C,0x24B2C4,0x20BD4C,0,3,0],[0x1CBF8C,0x2178B8,0x20A62C,0,6,0],[0x1F424C,0x24C910,0x20BE3C,0,0,0],[0x1CBF44,0x2133F4,0x20A488,0,0,0],[0x1E41AC,0x23C290,0x20B7F4,0,0,0],
    [0x1E419C,0x23A52C,0x20B78C,0,0,0],[0x1CBFEC,0x21D7B4,0x20A86C,0,17,0],[0x1CBF3C,0x212FB4,0x20A464,0,8,0],[0x1E41D4,0x242F8C,0x20B8E8,0,0,0],[0x1F4274,0x24EC04,0x20BF10,0,0,0],
    [0x1F428C,0x24FDB0,0x20BF9C,0,0,0],[0x1CBF74,0x21631C,0x20A580,0,0,0],[0x1CC024,0x2215C4,0x20AA48,0,0,0],[0x1CC00C,0x21FA5C,0x20A95C,0,0,0],[0x1CBFFC,0x21EE0C,0x20A8D4,0,7,0],
    [0x1CBF6C,0x216060,0x20A53C,1,0,0],[0x1F4254,0x24CF0C,0x20BE60,1,4,0],[0x1CC02C,0x22184C,0x20AA6C,0,0,0],[0x1E41BC,0x23FFD8,0x20B83C,1,0,0],[0x1CBFA4,0x219140,0x20A698,0,0,0],
    [0x1CBF64,0x215CBC,0x20A518,0,0,0],[0x1E41A4,0x23AE10,0x20B7B0,0,0,0],[0x1E41C4,0x241790,0x20B880,0,16,0],[0x1CBF84,0x217464,0x20A608,0,29,0],[0x1F423C,0x24B92C,0x20BD94,0,0,0],
    [0x2052D0,0x256720,0x20C27C,1,0,0],[0x1CBF74,0x21631C,0x20A580,0,0,0],[0x1CC054,0x22388C,0x20ABE0,0,0,0],[0x1CBFF4,0x21ECE8,0x20A890,1,0,0],[0x1F4244,0x24BC84,0x20BDD8,0,0,0],
    [0x1E4194,0x2393E0,0x20BE3C,0,0,0],[0x1F426C,0x24DB0C,0x20BEEC,0,0,0],[0x1CC01C,0x220F84,0x20AA24,0,0,0],[0x1CC044,0x2232B8,0x20AB38,0,22,0],[0x1CBFAC,0x219804,0x20A6FC,2,1,1],
    [0x1CC0B4,0x22952C,0x20AFDC,0,0,0],[0x1CBF94,0x217D48,0x20A650,0,0,0],[0x1CC03C,0x222EFC,0x20AAF4,1,0,0],[0x1F4264,0x24D2D8,0x20BEC8,0,0,0],[0x1CC0A4,0x226EAC,0x20AF74,0,0,0],
    [0x1EC1EC,0x245CA8,0x20BBB0,0,0,0],[0x1CBF2C,0x21285C,0x20A3FC,0,0,0],[0x1E41C4,0x241790,0x20B880,0,7,0],[0x1CC02C,0x22184C,0x20AA6C,1,0,0],[0x1F4234,0x24B660,0x20BD70,0,0,0],
    [0x1F4274,0x24EC04,0x20BF10,1,0,0],[0x1E41CC,0x242994,0x20B8A4,0,0,0],[0x1EC1F4,0x246F00,0x20BBD4,0,0,0],[0x1CC014,0x220A38,0x20A9A0,2,5,0],[0x1F4254,0x24CF0C,0x20BE60,0,0,0],
    [0x1CBF34,0x212C64,0x20A440,0,0,0],[0x1CBFF4,0x21ECE8,0x20A890,0,0,0],[0x1E41B4,0x23D78C,0x20B818,0,0,0],[0x1CBFAC,0x219804,0x20A6FC,0,0,1],[0x1CBF54,0x2145BC,0x20A4D0,0,3,0],
    [0x1CBFDC,0x21C688,0x20A804,1,0,0],[0x1CBF6C,0x216060,0x20A53C,0,0,0],[0x1CC034,0x221978,0x20AAB0,0,0,0],[0x1E41BC,0x23EC00,0x20B83C,0,0,0],[0x1F426C,0x24E7F4,0x20BEEC,0,0,0],
    [0x1CC004,0x21F240,0x20A8F8,0,14,0],[0x1CBF5C,0x214C38,0x20A4F4,0,8,0],[0x1E4184,0x237C44,0x20B724,0,7,0],[0x1F4284,0x24FB10,0x20BF78,0,0,0],[0x1F4224,0x24B178,0x20BD28,0,0,0],
    [0x1E41D4,0x243830,0x20B8E8,0,0,0],[0x1EC1FC,0x247488,0x20BBF8,0,0,0],[0x1CBFE4,0x21D4E8,0x20A848,0,0,0],[0x260320,0x26798C,0x2664DC,0,0,0],[0x25EB04,0x266E08,0x26642C,0,0,0],
    [0x1E418C,0x2388AC,0x20B768,0,0,0],[0x1E4184,0x237C44,0x20B724,1,0,0],[0x1CC014,0x220A38,0x20A9A0,0,7,0],[0x1F4214,0x24A334,0x20BCA0,0,0,0],[0x1F423C,0x24B92C,0x20BD94,1,0,0],
    [0x1CBF7C,0x216A40,0x20A5C4,0,0,0],[0x1F425C,0x24D198,0x20BEA4,0,0,0],[0x1CBF9C,0x218D3C,0x20A674,0,10,0],[0x1CC05C,0x223FF8,0x20AC04,0,0,0],[0x1F429C,0x250E94,0x20C004,0,0,0],
    [0x1CBFB4,0x219804,0x20A6FC,3,16,1],[0x1CC0BC,0x22976C,0x20B000,0,9,0],[0x1CC00C,0x21FA5C,0x20A95C,0,0,0],[0x259214,0x25DA58,0x25C320,0,0,0],[0x1CBF7C,0x216A40,0x20A5C4,1,0,0],
    [0x1F421C,0x24AE0C,0x20BD04,0,0,0],[0x1CBF4C,0x2138AC,0x20A4AC,0,4,0],[0x1CBFDC,0x21C688,0x20A804,0,0,0],[0x1E41A4,0x23AE10,0x20B7B0,1,0,0],[0x1F427C,0x24F9AC,0x20BF54,0,0,0],
    [0x1F4294,0x24FEE0,0x20BFE0,0,0,0],[0x1F4214,0x24A8E0,0x20BCA0,2,0,0],[0x1CC044,0x2232B8,0x20AB38,1,22,0],[0x1CC0AC,0x229104,0x20AF98,0,0,0],[0x1F428C,0x24FDB0,0x20BF9C,1,0,0],
    [0x1CC03C,0x222EFC,0x20AAF4,0,0,0],[0x1CC04C,0x223698,0x20AB7C,0,13,0],[0x1CC064,0x225224,0x20AC28,0,0,0],[0x1CBF2C,0x21285C,0x20A3FC,1,0,0],[0x1F4214,0x24A334,0x20BCA0,1,0,0],
    [0x1E41CC,0x242994,0x20B8A4,1,0,0],[0x1CBFAC,0x219804,0x20A6FC,1,2,1],[0x1CC014,0x220A38,0x20A9A0,1,8,0],[0x1CC004,0x21F240,0x20A8F8,1,17,0],[0x1CC014,0x220A38,0x20A9A0,3,5,0],
    [0x1CC004,0x21F240,0x20A8F8,2,18,0],[0x118F00,0x21C190,0x20A780,0,2,0],[0x119498,0x249C48,0x20BC1C,0,51,0],[0x1190C0,0x2258FC,0x20AC4C,0,52,0],[0x1193FC,0x244220,0x20B92C,0,0,0],
    [0x119520,0x252748,0x20C028,0,0,0],[0x1FB2BC,0x253D60,0x20C090,0,0,0],[0x1191CC,0x225EF8,0x20AD70,0,2,0]];
  var MORE = { 0x6D: 0x24 };                                                 // a second frame behind the first: Balore's eye
  var foes = {}, sheets = {}, SHAPE = [[[8, 8], [16, 16], [32, 32], [64, 64]], [[16, 8], [32, 8], [32, 16], [64, 32]], [[8, 16], [8, 32], [16, 32], [32, 64]]];
  function one(off) { var h = get(off, 8); if (h[0] === 0) return get(off + 4, 0x200 * h[3]); var z = unlz(u32(h, 4) - 0x08000000); return z ? z.subarray(4) : null; }
  function pages(off) {
    if (sheets[off]) return sheets[off];
    var h = get(off, 8), first = u32(h, 4) - 0x08000000, out = [];
    // a list's pointer leads to another header, a sheet's to packed data (0x10 first)
    if (h[0] !== 0 && first > 0 && first < 0x7FFFF0 && get(first, 1)[0] !== 0x10) { for (var i = 0; i < h[1]; i++) out.push(one(ptr(off + 4 + 4 * i))); } else out.push(one(off));
    return (sheets[off] = out);
  }
  /** An enemy's picture from the ROM, cut to its ink, or null. */
  FG.enemy = function (id) {
    if (foes[id] !== undefined) return foes[id];
    foes[id] = null;
    try {
      var F = FOES[id]; if (!F) return null;
      var pg = pages(F[0]), pal = get(F[2] + 4, 0x400), px = {}, x0 = 999, y0 = 999, x1 = -999, y1 = -999, k;
      (MORE[id] != null ? [F[4], MORE[id]] : [F[4]]).forEach(function (fr) {
        var f = get(ptr(F[1] + 4) + 16 * fr, 16), n = f[5], list = u32(f, 12) - 0x08000000;
        for (var i = 0; i < n; i++) {                                         // the first part is in front
          var b = get(list + i * 12, 12), S = SHAPE[b[8] & 15]; if (!S) continue;
          S = S[b[8] >> 4 & 3]; var d = pg[Math.min(F[5] ? 0 : b[9], pg.length - 1)], row = (b[11] + F[3]) * 16, dx = s8(b[0]), dy = s8(b[1]);
          if (!d) continue;
          for (var y = 0; y < S[1]; y++) for (var x = 0; x < S[0]; x++) {
            var X = b[4] + (b[10] & 2 ? S[0] - 1 - x : x), Y = b[5] + (b[10] & 1 ? S[1] - 1 - y : y), v = d[((Y >> 3) * 16 + (X >> 3)) * 32 + (Y & 7) * 4 + ((X & 7) >> 1)] || 0;
            v = X & 1 ? v >> 4 : v & 15; if (!v) continue;
            k = (dy + y + 512) * 1024 + dx + x + 512; if (px[k] !== undefined) continue;
            px[k] = u16(pal, (row + v) * 2); if (dx + x < x0) x0 = dx + x; if (dx + x > x1) x1 = dx + x; if (dy + y < y0) y0 = dy + y; if (dy + y > y1) y1 = dy + y;
          }
        }
      });
      if (x1 < x0) return null;
      var c = FG.canvas(x1 - x0 + 1, y1 - y0 + 1), g = c.getContext('2d'), im = g.createImageData(c.width, c.height);
      for (k in px) { var o = ((Math.floor(k / 1024) - 512 - y0) * c.width + k % 1024 - 512 - x0) * 4; rgb(im.data, o, px[k]); }
      g.putImageData(im, 0, 0); foes[id] = c;
    } catch (e) { foes[id] = null; }
    return foes[id];
  };
  function rgb(d, o, c) { var r = c & 31, g = c >> 5 & 31, b = c >> 10 & 31; d[o] = r << 3 | r >> 2; d[o + 1] = g << 3 | g >> 2; d[o + 2] = b << 3 | b >> 2; d[o + 3] = 255; }
  var skyC;
  /** The game's own picture of the castle inside the eclipse, 240 x 160, from behind its file screen. Null if it isn't there. */
  FG.sky = function () {
    if (skyC !== undefined) return skyC;
    skyC = null;
    if (!FG.ok) { skyC = undefined; return null; }
    try {
      var t1 = unlz(R.SKY1), t2 = unlz(R.SKY2), blk = unlz(R.SKYBLK), pal = get(R.SKYPAL, 0x200), map = get(R.SKYMAP, 8 * 5 * 2), c = FG.canvas(240, 160), x = c.getContext('2d'), im = x.createImageData(240, 160);
      if (!t1 || !t2 || !blk) return null;
      for (var ty = 0; ty < 20; ty++) for (var tx = 0; tx < 30; tx++) {
        var n = u16(map, ((ty >> 2) * 8 + (tx >> 2)) * 2) & 0x3FFF, en = n ? u16(blk, 4 + (n - 1) * 32 + ((ty & 3) * 4 + (tx & 3)) * 2) : 0, t = en & 0x3FF, s = t < 256 ? t1 : t2;
        for (var py = 0; py < 8; py++) for (var px = 0; px < 8; px++) {
          var sx = en & 0x400 ? 7 - px : px, sy = en & 0x800 ? 7 - py : py, q = s[4 + (t & 255) * 32 + sy * 4 + (sx >> 1)] || 0, v = sx & 1 ? q >> 4 : q & 15;
          rgb(im.data, ((ty * 8 + py) * 240 + tx * 8 + px) * 4, u16(pal, ((en >> 12) * 16 + v) * 2 & 0x1FF));
        }
      }
      x.putImageData(im, 0, 0); skyC = c;
    } catch (e) { skyC = null; }
    return skyC;
  };

  // the app's own colours: deep blue glass, silver-blue edges, gold and red
  FG.C = { ink: '#000000', navy: '#081052', blue: '#2139b5', blue2: '#3a4a94', blue3: '#182973', cyan: '#9cb5ff', cyan4: '#4a63ce', white: '#ffffff', pale2: '#adb5de', yellow: '#ffd64a', gold: '#e7a521',
           red: '#e73131', pink: '#ff7b84', plum: '#631029', green: '#6bde84', green3: '#184a39', teal: '#31529c', dgrey: '#29314a', grey: '#737b94', silver: '#bdc6de' };
  FG.SOULC = ['#ff7b84', '#73b5ff', '#ffd64a', '#dee6f7'];                    // red, blue, yellow, ability
  FG.init = function (romFn) {
    rom = romFn; blocks = {}; strs = {}; world = null; skyC = undefined; foes = {}; sheets = {}; FG.ok = false;
    try { FG.ok = FG.str(0x5B) === 'Potion' && FG.str(0x25D + 0x6B) === 'Death'; } catch (e) { FG.ok = false; }
    return FG.ok;
  };
  root.FG = FG;
})(this);
