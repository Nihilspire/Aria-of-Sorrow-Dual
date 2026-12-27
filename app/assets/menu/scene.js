/* scene.js - the launcher's backdrop for Aria of Sorrow Dual (DUAL PLAYBOOK 05 "Launcher: the pixel-scene backdrop").
 * A total eclipse over a castle on its crag: the black sun in its corona, the castle a silhouette against the glow with a few windows lit, clouds
 * drifting between the two, bats crossing now and then, pines along the foot. Drawn here from scratch: nothing taken or traced from the game.
 * GBA limits: every colour a 15-bit one (5 bits a channel, widened as the hardware shows it: v << 3 | v >> 2), at most 15 to a palette. Hard pixels, no
 * smoothing or alpha; dither only where two shades meet.
 *   AosScene.draw(ctx, W, H, t, box)   ctx: the menu's canvas in game pixels (W x H); t: the menu's tick (20 a second; the scene moves at 10);
 *   box {x, y, w, h}: where the sun and the castle go (menu.js keeps it clear of the menu).
 * Two still layers (sky and sun; crag and castle) are made once per size and box; the clouds go between them, the bats and the windows over them. */
(function () {
  'use strict';
  // [r, g, b], 0-31 each
  var SKY = [[31, 31, 28], [31, 28, 19], [30, 21, 15], [25, 13, 15], [18, 9, 17], [12, 6, 16], [8, 4, 13], [5, 3, 11], [2, 2, 8], [1, 1, 5]];       // from the corona out
  var STAR = [[12, 13, 20], [20, 21, 27], [30, 30, 31]];
  var SUN = [[1, 1, 4], [4, 2, 7]];                                                                                    // the moon before it, and its edge
  var CLOUD = [[7, 4, 13], [11, 6, 15], [16, 9, 16]];
  var CASTLE = [[3, 3, 9], [2, 2, 7], [1, 1, 5], [0, 0, 3]];                                                          // far towers, near ones, the crag, the pines
  var WINDOW = [[31, 25, 9], [26, 16, 5], [14, 8, 5]], BAT = [1, 1, 4];
  function c8(v) { return v << 3 | v >> 2; }
  function abgr(c) { return (0xFF000000 | c8(c[2]) << 16 | c8(c[1]) << 8 | c8(c[0])) >>> 0; }
  function css(c) { return 'rgb(' + c8(c[0]) + ',' + c8(c[1]) + ',' + c8(c[2]) + ')'; }
  var BAYER = [0, 8, 2, 10, 12, 4, 14, 6, 3, 11, 1, 9, 15, 7, 13, 5];
  function bay(x, y) { return BAYER[(y & 3) * 4 + (x & 3)] / 16; }
  function hash(x, y) { var h = (x * 374761393 + y * 668265263) | 0; h = (h ^ (h >>> 13)) * 1274126177 | 0; return ((h ^ (h >>> 16)) >>> 0) / 4294967296; }
  function noise(x, y) {
    var i = Math.floor(x), j = Math.floor(y), f = x - i, g = y - j; f = f * f * (3 - 2 * f); g = g * g * (3 - 2 * g);
    return (hash(i, j) * (1 - f) + hash(i + 1, j) * f) * (1 - g) + (hash(i, j + 1) * (1 - f) + hash(i + 1, j + 1) * f) * g;
  }
  function layer(W, H, fn) {
    var c = document.createElement('canvas'); c.width = W; c.height = H;
    var x = c.getContext('2d'), id = x.createImageData(W, H), px = new Uint32Array(id.data.buffer);
    fn(px); x.putImageData(id, 0, 0); return c;
  }

  // the castle, in hundredths of its height: [shade, kind, ...]; a tower is x, half its width, its wall's height, its roof's top (0: battlements)
  var PARTS = [
    [0, -34, 5, 44, 62], [0, 30, 6, 50, 70], [0, 10, 6, 66, 90], [0, -13, 5, 58, 78],
    [1, 0, 7, 70, 100], [1, -22, 13, 34, 0], [1, 20, 15, 38, 0], [1, -45, 6, 30, 48], [1, 43, 7, 34, 54], [1, -27, 4, 46, 64], [1, 22, 4, 48, 66],
    [1, 0, 30, 24, 0], [1, 54, 4, 20, 32], [1, -56, 4, 18, 28]
  ];
  var LIT = [[0, 62], [0, 52], [1, 40], [-27, 40], [22, 42], [22, 34], [-45, 24], [43, 28], [-14, 27], [12, 28], [30, 44], [-34, 38], [10, 60], [-20, 16], [18, 14]];

  var key = '', L = null;
  function build(W, H, box) {
    var r = Math.round(Math.max(14, Math.min(box.w, box.h) * 0.25)), mx = Math.round(box.x + box.w / 2), my = Math.round(box.y + r * 1.5 + Math.max(0, box.h - 2 * r) * 0.08);
    var u = Math.max(30, Math.min(box.h * 0.62, box.w * 0.80, 110)), base = Math.min(H - 10, Math.round(box.y + box.h - Math.max(8, box.h * 0.13)));      // the castle's height, its foot
    var cx = mx + Math.round(u * 0.04);
    L = { W: W, H: H, box: box, r: r, mx: mx, my: my, u: u, cx: cx, base: base, win: [], stars: [] };
    var far = Math.max(60, Math.hypot(W, H) * 0.62);
    L.back = layer(W, H, function (px) {
      for (var y = 0; y < H; y++) for (var x = 0; x < W; x++) {
        var d = Math.hypot(x + 0.5 - mx, y + 0.5 - my), c;
        if (d < r) c = SUN[d > r - 1.3 ? 1 : 0];
        else {
          // the corona: bright at the rim, drawn out into streamers, then the dusk round it
          var ax = (x + 0.5 - mx) / d, ay = (y + 0.5 - my) / d, away = (d - r) / r, ray = noise(ax * 5 + 20, ay * 5 + 20) * 0.6 + noise(ax * 13 + 40, ay * 13 + 40) * 0.4;
          var t = Math.min(8.999, Math.pow((d - r) / far, 0.60) * 10.5 + (0.55 - ray) * 3.2 * Math.min(1, away * 3) * Math.exp(-away * 0.8)); t = Math.max(d < r + 1.6 ? 0 : 0.4, t);
          var k = Math.floor(t), g = t - k;
          c = SKY[g > 0.6 && bay(x, y) < (g - 0.6) * 2.5 ? k + 1 : k];
          if (d > r * 2.6 && hash(x, y) > 0.9965) { c = STAR[Math.floor(hash(y, x) * 3)]; if (c === STAR[2]) L.stars.push([x, y]); }
        }
        // the last of the sun, a bead on the rim
        var bd = Math.hypot(x + 0.5 - (mx + r * 0.72), y + 0.5 - (my - r * 0.70)); if (bd < Math.max(2, r * 0.11)) c = SKY[0]; else if (bd < Math.max(3, r * 0.2)) c = SKY[1];
        px[y * W + x] = abgr(c);
      }
    });
    function crag(x) {                                                        // how high the ground stands at x
      var d = Math.abs(x - cx) / u, h = d < 0.62 ? 0 : (d - 0.62) * u * 0.75;
      return base + Math.min(H - 6 - base > 0 ? H - 6 - base : 0, h) + (noise(x / 7, 5) - 0.5) * 5 * Math.min(1, Math.max(0, d - 0.5) * 3);
    }
    L.front = layer(W, H, function (px) {
      function col(x, top, to, c) { if (x < 0 || x >= W) return; for (var y = Math.max(0, Math.round(top)); y < Math.min(H, to); y++) px[y * W + x] = c; }
      PARTS.forEach(function (p) {
        var hw = Math.max(1, Math.round(p[2] * u / 100)), x0 = Math.round(cx + p[1] * u / 100), wall = Math.round(p[3] * u / 100), c = abgr(CASTLE[p[0]]);
        for (var i = -hw; i <= hw; i++) col(x0 + i, base - wall - (p[4] ? 0 : (i + hw) % 4 < 2 ? 2 : 0), base + 3, c);
        if (p[4]) {                                                         // a roof wider than its wall by a pixel, drawn in to a thin spire
          var roof = Math.round((p[4] - p[3]) * u / 100), rw = hw + 1;
          for (i = -rw; i <= rw; i++) col(x0 + i, base - wall - Math.max(1, roof * Math.pow(1 - Math.abs(i) / (rw + 0.6), 1.7)), base - wall + 1, c);
        }
      });
      for (var x = 0; x < W; x++) {
        col(x, crag(x), H, abgr(CASTLE[2]));
        // the pines along the foot
        var best = H - 4;
        for (var k = Math.floor(x / 9) - 1; k <= Math.floor(x / 9) + 1; k++) {
          var tx = k * 9 + Math.floor(hash(k, 77) * 8), th = 7 + Math.floor(hash(k, 31) * Math.min(12, H * 0.05)), a = Math.abs(x - tx);
          if (a < th / 3) best = Math.min(best, H - 3 - th + a * 3 + ((a & 1) ? 1 : 0));
        }
        col(x, best, H, abgr(CASTLE[3]));
      }
    });
    LIT.forEach(function (w, i) { L.win.push([Math.round(cx + w[0] * u / 100), Math.round(base - w[1] * u / 100), u > 70 ? 3 : 2, i]); });
    // the clouds: two strips twice the screen's width, their ends meeting
    L.cloud = [0, 1].map(function (n) {
      var CW = Math.max(256, W * 2), CH = n ? 26 : 18;
      return { cv: layer(CW, CH, function (px) {
        for (var y = 0; y < CH; y++) for (var x = 0; x < CW; x++) {
          var edge = Math.min(1, Math.min(x, CW - 1 - x) / 40), mid = 1 - Math.abs(y - CH * 0.55) / (CH * 0.55);
          var v = noise(x / 34 + n * 50, y / 6 + n * 9) * 0.65 + noise(x / 11 + n * 20, y / 3) * 0.35, q = v * mid * edge;
          if (q > 0.40 || (q > 0.36 && bay(x, y) < 0.5)) px[y * CW + x] = abgr(CLOUD[q > 0.52 ? 2 : q > 0.45 ? 1 : 0]);
        }
      }), w: CW, y: Math.round(my + (n ? r * 0.25 : -r * 0.45) - CH / 2), v: n ? 5 : 9 };      // v: ticks a pixel
    });
  }

  var WINGS = [['1000001', '1100011', '0111110', '0011100', '0001000'], ['0000000', '0011100', '0111110', '1101011', '1000001']];
  function bat(ctx, x, y, f) { ctx.fillStyle = css(BAT); WINGS[f].forEach(function (r, j) { for (var i = 0; i < 7; i++) if (r[i] === '1') ctx.fillRect(x + i, y + j, 1, 1); }); }

  function draw(ctx, W, H, t, box) {
    var k = [W, H, box.x, box.y, box.w, box.h].join();
    if (k !== key) { build(W, H, box); key = k; }
    t = Math.floor(t / 2) * 2;
    ctx.drawImage(L.back, 0, 0);
    L.stars.forEach(function (s, i) { if ((Math.floor(t / 14) + i * 5) % 9 === 0) { ctx.fillStyle = css(STAR[0]); ctx.fillRect(s[0], s[1], 1, 1); } });
    L.cloud.forEach(function (c) { var o = Math.floor(t / c.v) % c.w; ctx.drawImage(c.cv, -o, c.y); if (c.w - o < W) ctx.drawImage(c.cv, c.w - o, c.y); });
    ctx.drawImage(L.front, 0, 0);
    L.win.forEach(function (w) { var s = Math.floor(t / 10) * 13 + w[3] * 7; ctx.fillStyle = css(WINDOW[hash(s, w[3]) > 0.93 ? 2 : hash(w[3], 5) > 0.5 ? 1 : 0]); ctx.fillRect(w[0], w[1], 1, w[2]); });
    // a flight of bats every 24 s, from the castle across the sun
    var at = t % 480;
    for (var i = 0; i < 5; i++) {
      var a = at - i * 11 - 20; if (a < 0 || a > 260) continue;
      var dir = Math.floor(t / 480) % 2 ? -1 : 1, x = Math.round(L.cx + dir * (a * 0.7 - L.r * 0.9)), y = Math.round(L.my + L.r * 0.45 - a * 0.28 + Math.sin(a / 9 + i * 2) * 4 + i * 3);
      bat(ctx, x, y, (Math.floor(t / 4) + i) & 1);
    }
  }
  window.AosScene = { draw: draw, info: function () { return L; } };
})();
