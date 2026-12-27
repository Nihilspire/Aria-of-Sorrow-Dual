package com.jack.aosdual;

import android.opengl.GLES20;
import java.nio.ByteBuffer;
import java.nio.ByteOrder;
import java.nio.FloatBuffer;

/**
 * THE 3D VIEW (0.6): the room as a box seen by a real camera, from above (Tilt) or from below and the side (Low). native/aoswide.c (line3, edges3) hands over the
 * stone that stands in front, the wall behind, the sprites and what lies over them, 96 pixels further to each side, 72 further up and 40 further down than the picture, and
 * where the stone's edges are. The stone's front is at depth 0 and its edges run back to the wall, DEEP behind; sprites stand between, a few pixels thick.
 *
 * Back to front: the far picture, still; the wall; the edges (the only part that needs the depth buffer); the stone's front; sprites, trails and sparks, which nothing
 * hides; water and mist; and the HUD flat on top. Lit by LookRenderer's own light. The camera eases in from the flat picture, and a frame that isn't a room is flat.
 */
final class Look3D {
    static final int TILT = 1, LOW = 2;
    private static final float DEEP = 46, STAND = 9, BACK_AT = 16;   // the wall, how far back the sprites are, and the crates and brackets that stand behind them (0.19)
    private static final int M_X = 96, M_Y = 72, F = 6;        // the layers' margins to the left and above (aoswide.h V3_X, V3_T); floats a corner of an edge
    private final LookRenderer r;
    private int planes, w3, h3, nq, nw, texFor, pPlane, pEdge, pBack, pHud, pTrail, pFixed, edgeBuf, seen = -1;
    private boolean box, hung, back, fresh, fixed, wall;
    private final int[] tex = new int[4], one = new int[1];
    private float amt, pitch, yaw, zoom = 1, lift;                      // lift: the camera looks at a point this much above the middle
    private int view;
    private final float[] m = new float[16];
    private final float[] ev = new float[LookRenderer.MAX_QUADS * 4 * F];
    private final FloatBuffer eb = ByteBuffer.allocateDirect(ev.length * 4).order(ByteOrder.nativeOrder()).asFloatBuffer();
    private final int[] uP = new int[17], uE = new int[17], uB = new int[17], uF = new int[17], uH = new int[4], uT = new int[3];

    Look3D(LookRenderer r) { this.r = r; }

    private static final String TOP = "#ifdef GL_FRAGMENT_PRECISION_HIGH\nprecision highp float;\n#else\nprecision mediump float;\n#endif\n";
    /** A layer as a rectangle: uS its size, uO where its first pixel lies from the picture's visible corner, grown by uGrow on every side. */
    static final String VS_PLANE = "attribute vec2 aPos;\nuniform mat4 uW;\nuniform vec4 uS;\nuniform vec3 uAt;\nvarying vec2 vC;\n"
            + "void main(){ vec2 c = (aPos * .5 + .5) * (uS.xy + 2. * uAt.z) - uAt.z; vC = c; gl_Position = uW * vec4(c.x + uS.z - uAt.x, 80. - c.y - uS.w, uAt.y, 1.); }\n";
    /** uKind: 0 the stone's front, 1 the wall, 2 sprites, 3 what lies over them, 4 a sprite's thickness, 5 the wall's. Colour times alpha, in and out. */
    static final String PLANE = TOP + LookRenderer.LIT + "varying vec2 vC;\nuniform sampler2D uV, uVe;\nuniform vec4 uS;\nuniform vec2 uT, uCam;\nuniform float uKind, uSharp, uPad, uWet, uHung;\n"
            + "vec2 crisp(vec2 p){ vec2 t = p - .5, i = floor(t); return i + clamp((t - i - .5) * uSharp + .5, 0., 1.) + .5; }\n"
            + "void main(){ vec2 c = vC, in2 = min(c, uS.xy - c); float edge = min(in2.x, in2.y * 3.);\n"
            + " if (edge < 0.) { if (uKind > 1.5) discard; gl_FragColor = vec4(0., 0., 0., 1.); return; }\n"                  // past what the game has drawn: dark
            + " vec2 at = c + uS.zw; float under = 0.; if (uWet > .5 && uKind > .5 && uKind < 2.5) { under = texture2D(uVe, c / uS.xy).a > .02 ? 1. : 0.; if (under > .5) { vec2 o = sway(at + uCam) * .9; if (texture2D(uVe, (c + o) / uS.xy).a > .02) c += o; } }\n"
            + " float A = floor(texture2D(uV, (floor(c) + .5) / uS.xy).a * 255. + .5), mark = A < 6.5 || abs(mod(A, 16.) - 5.) < 3.6 ? 1. : 0.; if (uHung > -.5 && abs(uHung - mark) > .5) discard;\n"   // 0.18: a lamp on the wall (marked: 8 short of a step of 16, gbacore.c cover_out), or all the other sprites. Up to 5 less is a chip's error, not a mark (0.20)
            + " vec4 t = texture2D(uV, crisp(c) / uS.xy); if (t.a < .01) discard; if (mark > .5 && A > 6.5) t.a = min(t.a * (A + 8.) / A, 1.);\n"
            + " if (uKind > 3.5) { if (t.a < .97 || (uKind > 4.5 && abs(A - 244.5) < 4.1)) discard; float d = uKind > 4.5 ? .42 : .46; gl_FragColor = vec4(t.rgb * uTint * d * mix(1., uLevel * 1.2, uLight), t.a); return; }\n"
            + " vec3 raw = t.rgb / t.a, col = raw; float wall = uKind > .5 && uKind < 1.5 ? 1. : 0., far = wall > .5 && abs(A - 244.5) < 4.1 ? 1. : 0.; wall -= far; float spr = uKind > 1.5 && uKind < 2.5 ? 1. : 0.; vec2 q = (floor(c) + .5) / uS.xy, o1 = 1. / uS.xy, n = vec2(0.);\n"
            + " if (uKind < 2.5) { vec4 a = texture2D(uV, q), b = texture2D(uV, q + vec2(o1.x, 0.)), d = texture2D(uV, q + vec2(0., o1.y)); float l = lum(a.rgb); n = vec2(b.a > .9 ? l - lum(b.rgb) : 0., d.a > .9 ? l - lum(d.rgb) : 0.) * (1. - .6 * spr); }\n"
            + " vec2 one = 1. / uT, u = (at + vec2(uPad, 0.)) * one;\n"
            + " if (wall > .5) { vec2 ms = texture2D(uM, u - vec2(3., 6.) * one).rg; ms *= ms; col *= (1. - .55 * smoothstep(0., .8, ms.r) - .30 * ms.g * (1. - ms.r)) * .86; }\n"
            + " e = vec3(0.);\n"
            + " if (uLight > 0.) { vec3 lit; if (uKind > 2.5) { vec3 s = shade(col, raw, u, one, n, 0., 0., 0.) + e1; lit = mix(col * mix(uTint * uLevel, vec3(1.), .5) + col * e * 1.2, s, step(.97, t.a)); } else lit = shade(col, raw, u, one, n, wall, spr, far) + e1; col = mix(col, lit, uLight); }\n"
            + " if (under > .5) col += (col * .9 + .04) * caustic(at + uCam) * (1. - spr * .7) * vec3(.8, 1., 1.1) * (.24 + e);\n"
            + " if (uKind > 2.5 && uWet > .5) col += vec3(.05, .07, .09) * caustic((at + uCam) * .8 + 40.);\n"
            + " if (uLight > 0.) col = mix(col, roll(col), uLight);\n"
            + " col *= smoothstep(0., 26., edge);\n"
            + " gl_FragColor = vec4(col * t.a, t.a); }\n";
    /** The faces that run back from the stone's edges. aPos: column, row, depth 0..1, unused; aCol: kind, how thick the stone is there. Kind 8: a surface of water. */
    static final String VS_EDGE = "attribute vec4 aPos;\nattribute vec2 aCol;\nuniform mat4 uW;\nuniform vec4 uS;\nuniform vec3 uAt;\nvarying vec3 vC;\nvarying vec2 vK;\n"
            + "void main(){ vC = vec3(aPos.xy, aPos.z * 46.); vK = aCol; gl_Position = uW * vec4(aPos.x + uS.z - uAt.x, 80. - aPos.y - uS.w, aPos.z * uAt.y, 1.); }\n";
    static final String EDGE = TOP + LookRenderer.LIT + "varying vec3 vC;\nvarying vec2 vK;\nuniform sampler2D uV, uWl, uSp;\nuniform vec4 uS;\nuniform vec2 uT, uCam;\nuniform float uPad, uShine;\n"
            + "void main(){ float k = floor(vK.x + .5), z = vC.z, th = max(vK.y - 2., 1.); vec2 one = 1. / uT, at = vC.xy + uS.zw, u = (at + vec2(uPad, 0.)) * one, in2 = min(vC.xy, uS.xy - vC.xy); float dim = smoothstep(0., 26., min(in2.x, in2.y * 3.));\n"
            + " if (k > 7.5) { float t = uTick * .05; vec2 w = vec2(at.x + uCam.x, z); float o = sin(z * .55 - t * 1.4 + w.x * .06) * 1.6; vec4 m = texture2D(uWl, vec2(vC.x + o, vC.y - (46. - z) * .9 - 1.) / uS.xy); vec4 s = texture2D(uSp, vec2(vC.x + o, vC.y - 1. - abs(9. - z) * 1.6) / uS.xy);\n"
            + "  vec3 col = vec3(.16, .26, .50) * (.5 + uLevel) + m.rgb * .30 * mix(1., uLevel, uLight); col = mix(col, s.rgb, s.a * .55 * step(z, 26.)); if (uLight > 0.) { shade(col, col, u, one, vec2(0.), 0., 0., 0.); col += e * .5 * uLight; }\n"
            + "  float g = noise(vec2(w.x * .16 + t, z * .5 - t * .7)); col += vec3(.45, .58, .68) * (smoothstep(.72, .95, g) * .7 + smoothstep(2., 0., z) * .5); gl_FragColor = vec4(col * dim * .72, .72); return; }\n"
            + " bool top = k < .5 || (k > 3.5 && k < 5.5), low = (k > .5 && k < 1.5) || k > 5.5;\n"
            + " vec2 dir = k < .5 ? vec2(0., 1.) : k < 1.5 ? vec2(0., -1.) : (k < 2.5 || (k > 3.5 && k < 4.5) || (k > 5.5 && k < 6.5)) ? vec2(1., 0.) : vec2(-1., 0.);\n"
            + " float tri = floor(abs(mod(z + th, 2. * th) - th)); vec2 c = floor(vC.xy - dir * .01) + .5; if (abs(dir.y) > .5) c.y = vC.y + dir.y * (1.5 + tri); else c.x = vC.x + dir.x * (1.5 + tri);\n"
            + " vec4 t = texture2D(uV, c / uS.xy); if (t.a < .5) t = texture2D(uV, (vC.xy + dir * .5) / uS.xy); vec3 col = t.rgb / (t.a > .95 ? 1. : max(t.a, .3));\n"
            + " float back = z / 46.; col *= top ? 1.10 - .38 * back : low ? .40 - .16 * back : (k < 2.5 ? .82 : .66) * (1. - .42 * back);\n"
            + " if (top) { float a = texture2D(uSp, vec2(vC.x, vC.y - 2.5) / uS.xy).a * .55 + texture2D(uSp, vec2(vC.x - 2., vC.y - 6.) / uS.xy).a * .3 + texture2D(uSp, vec2(vC.x + 2., vC.y - 6.) / uS.xy).a * .3; float d = (z - 11.) / 9.; col *= 1. - min(a, 1.) * .62 * exp(-d * d); }\n"   // the shadow of who stands there
            + " vec3 lit = col; if (uLight > 0.) { lit = shade(col, col, u, one, vec2(0.), 0., 0., 0.) + e1 * .6; if (top) lit += col * e * .8; }\n"
            + " lit = mix(col, lit, uLight);\n"
            + " if (top && uShine > 0.) { float up = (46. - z) * .8 + 1.; vec4 m = texture2D(uWl, vec2(vC.x, vC.y - up) / uS.xy); lit += m.rgb * mix(1., uLevel, uLight) * uShine * .26 * (1. - up / 48.); if (z < 9.) { vec4 s = texture2D(uSp, vec2(vC.x, vC.y - (9. - z) * 2.2) / uS.xy); lit = mix(lit, s.rgb * .8, s.a * uShine * .30); } }\n"
            + " if (uLight > 0.) lit = mix(lit, roll(lit), uLight);\n"
            + " gl_FragColor = vec4(lit * dim, 1.); }\n";
    /** Nothing is drawn in the far picture there and the game covers it: its backdrop colour is no colour to show. */
    private static final String BARE = "uniform sampler2D uA;\nbool bare(vec4 c, vec2 q){ float k = what(c.a).x; vec3 d = abs(texture2D(uA, q).rgb - c.rgb); return k > .5 && k < 1.5 && d.x + d.y + d.z > .02; }\n";
    /** The far picture, as wide as the view: it never moves with the camera. */
    static final String BACK = LookRenderer.HEAD + LookRenderer.LIT + BARE + "uniform sampler2D uV;\nuniform vec4 uView;\nuniform vec2 uCam;\nuniform float uSea;\n"
            + "void main(){ vec2 p = uView.xy + vec2(vUv.x, 1. - vUv.y) * uView.zw, one = 1. / uT, q = (floor(p) + .5) * one; vec4 c = texture2D(uV, q); vec3 col = c.rgb; if (what(c.a).x > 1.5 && uSea >= 0.) { float dy = p.y - uSea; vec4 b = texture2D(uV, vec2((floor(p.x + sin(dy * 1.9 - uTick * .05) * (.6 + dy * .03)) + .5) * one.x, q.y)); if (what(b.a).x > 1.5) col = b.rgb; }\n"
            + " if (bare(c, q)) col = uTint * .02; else if (uLight > 0.) col = mix(col, shade(col, col, p * one, one, vec2(0.), 0., 0., 1.) + e1, uLight); gl_FragColor = vec4(col, 1.); }\n";
    /** The same fixed to the wall instead, where it isn't a whole sky but a thing seen through an opening (a moon in its window), or a wall of its own: it stays behind it.
     *  A wall goes on past the picture's sides, turned over (0.18): the camera sees further there than the game draws. */
    static final String FIXED = TOP + LookRenderer.LIT + BARE + "varying vec2 vC;\nuniform sampler2D uV;\nuniform vec4 uS;\n"
            + "void main(){ vec2 one = 1. / uS.xy, p = vec2(vC.x < 1. ? 2. - vC.x : vC.x > uS.x - 1. ? 2. * uS.x - 2. - vC.x : vC.x, vC.y), q = (floor(p) + .5) * one; vec4 c = texture2D(uV, q); if (vC.y < 1. || vC.y > uS.y - 1. || bare(c, q)) discard; vec3 col = c.rgb;\n"
            + " if (uLight > 0.) col = mix(col, shade(col, col, p * one, one, vec2(0.), 0., 0., 1.) + e1, uLight); gl_FragColor = vec4(col, 1.); }\n";
    /** What the game draws flat: the HUD, names, a box of text; not the border beside a narrow room, and numbers (which are sprites here) only over a box. */
    static final String HUD = LookRenderer.HEAD + "uniform sampler2D uV;\nuniform vec4 uView;\nuniform float uBox;\n"
            + "void main(){ vec2 p = uView.xy + vec2(vUv.x, 1. - vUv.y) * uView.zw; vec4 c = texture2D(uV, (floor(p) + .5) / uT); float v = floor(c.a * 255. + .5), k = floor(v / 32.), f = v - k * 32.;\n"
            + " if (k < 5.5 || mod(floor(f / 2.), 2.) > .5 || (f > 3.5 && uBox < .5)) discard; gl_FragColor = vec4(c.rgb, 1.); }\n";
    /** The trails (LookRenderer.TRAIL) among the sprites; the sprites themselves stay as they are. */
    static final String TRAIL3 = TOP + "varying vec2 vC;\nuniform sampler2D uV, uA;\nuniform vec4 uS;\n"
            + "void main(){ vec2 u = vC / uS.xy; float k = floor(texture2D(uA, u).a * 7.97 + .01); vec3 t = texture2D(uV, u).rgb; gl_FragColor = vec4(t * t * (k > 2.5 && k < 4.5 ? .12 : .75), 0.); }\n";
    private static final String[] NAMES = { "uW", "uS", "uAt", "uT", "uCam", "uTint", "uLight", "uLevel", "uTick", "uPad", "uKind", "uSharp", "uWet", "uShine", "uView", "uSea", "uHung" };

    boolean created() {
        texFor = 0; planes = 0; amt = 0;
        pPlane = r.program(VS_PLANE, PLANE, null); pEdge = r.program(VS_EDGE, EDGE, "aCol"); pBack = r.program(LookRenderer.VS, BACK, null); pHud = r.program(LookRenderer.VS, HUD, null);
        pTrail = r.program(VS_PLANE, TRAIL3, null);
        pFixed = r.program(VS_PLANE, FIXED, null);
        if (pPlane == 0 || pEdge == 0 || pBack == 0 || pHud == 0 || pTrail == 0 || pFixed == 0) return false;
        GLES20.glUseProgram(pTrail); GLES20.glUniform1i(r.at(pTrail, "uV"), 0); GLES20.glUniform1i(r.at(pTrail, "uA"), 1); uT[0] = r.at(pTrail, "uW"); uT[1] = r.at(pTrail, "uS"); uT[2] = r.at(pTrail, "uAt");
        int[] ps = { pPlane, pEdge, pBack, pFixed }; int[][] us = { uP, uE, uB, uF };
        for (int i = 0; i < 4; i++) { r.lightUnits(ps[i]); GLES20.glUniform1i(r.at(ps[i], "uV"), 0); for (int k = 0; k < NAMES.length; k++) us[i][k] = r.at(ps[i], NAMES[k]); }
        GLES20.glUseProgram(pBack); GLES20.glUniform1i(r.at(pBack, "uA"), 1); GLES20.glUseProgram(pFixed); GLES20.glUniform1i(r.at(pFixed, "uA"), 1);
        GLES20.glUseProgram(pPlane); GLES20.glUniform1i(r.at(pPlane, "uVe"), 1);
        GLES20.glUseProgram(pEdge); GLES20.glUniform1i(r.at(pEdge, "uWl"), 1); GLES20.glUniform1i(r.at(pEdge, "uSp"), 2);
        GLES20.glUseProgram(pHud); GLES20.glUniform1i(r.at(pHud, "uV"), 0); uH[0] = r.at(pHud, "uT"); uH[1] = r.at(pHud, "uView"); uH[2] = r.at(pHud, "uBox");
        GLES20.glGenBuffers(1, one, 0); edgeBuf = one[0];
        return true;
    }

    /** With each frame: its layers at byte at, if it has them. */
    void take(ByteBuffer b, int at, boolean room) {
        int n = room && r.view3 > 0 ? b.getInt(44) : 0;
        planes = n; if (n == 0) { seen = -1; return; }
        if (seen != r.area * 1000 + r.room) {                   // is the far picture a whole sky here? As the room is entered, so it never changes its mind in view
            seen = r.area * 1000 + r.room; int bare = 0, all = 0, open = 0, from = LookRenderer.HEAD_BYTES + 2 * 640 * r.texW;
            for (int y = 2; y < 160; y += 4) for (int x = 2; x < r.texW; x += 4, all++) { int i = (y * r.texW + x) * 4 + 3; if ((b.get(from + i) & 0xE0) == 0x20) bare++; if ((b.get(LookRenderer.HEAD_BYTES + i) & 0xE0) == 0) open++; }
            wall = bare * 50 > all; fixed = wall || (r.camX < 0 && open * 8 < all);   // or a small opening in a room one screen wide (the warp rooms' mirror)
        }
        w3 = b.getInt(36); h3 = b.getInt(40); nq = b.getInt(48); nw = b.getInt(76); box = (b.getInt(52) & 1) != 0; hung = (b.getInt(52) & 2) != 0; if ((b.getInt(52) & 4) != 0) fixed = true;       // a save room's far picture is its back wall, with a hole behind the statue
        back = (b.getInt(52) & 16) != 0; if ((b.getInt(52) & 8) != 0) fixed = wall = true;       // 0.19: one that moves with the room is a wall, whatever it shows
        if (texFor != w3 * 1000 + h3) {
            if (texFor != 0) GLES20.glDeleteTextures(4, tex, 0);
            for (int i = 0; i < 4; i++) tex[i] = r.texture(w3, h3, GLES20.GL_LINEAR);
            texFor = w3 * 1000 + h3;
        }
        for (int i = 0; i < n; i++) { r.bind(0, tex[i]); at = r.upload(b, at, w3, h3); }
        int o = 0;
        for (int i = 0; i < nq + nw; i++, at += 8) {
            int x = b.getShort(at), y = b.getShort(at + 2), len = b.getShort(at + 4), k = b.getShort(at + 6), kind = i < nq ? k & 7 : 8, th = k >> 3 & 15; boolean flat = kind < 2 || kind == 8; float z0 = i < nq && (k & 128) != 0 ? BACK_AT / DEEP : 0;
            for (int c = 0; c < 4; c++) { int e = (c & 1) * len; ev[o++] = flat ? x + e : x; ev[o++] = flat ? y : y + e; ev[o++] = c > 1 ? 1 : z0; ev[o++] = 0; ev[o++] = kind; ev[o++] = th; }
        }
        fresh = true;
    }

    /** pw: the picture's width; px: screen pixels to one of its. Draws and returns true, or false: the flat picture. */
    boolean draw(int want, boolean step, int pw, float px) {
        if (want == 0 || planes == 0) { if (want == 0 || step) { amt = 0; view = want; } return false; }
        if (amt == 0) view = want;
        float tp = want == LOW ? -10 : 16, ty = want == LOW ? 18 : 0, tz = want == LOW ? .98f : 1, up = want == LOW ? 0 : 5;
        if (amt == 0) { pitch = tp; yaw = ty; zoom = tz; lift = up; }          // from flat straight to its own place
        if (step) { amt += (1 - amt) * .14f; if (amt > .995f) amt = 1; pitch += (tp - pitch) * .14f; yaw += (ty - yaw) * .14f; zoom += (tz - zoom) * .14f; lift += (up - lift) * .14f; }
        camera(pw, amt);
        float deep = -DEEP * amt, stand = -STAND * amt;
        if (fresh) { fresh = false; eb.clear(); eb.put(ev, 0, (nq + nw) * 4 * F); eb.flip(); GLES20.glBindBuffer(GLES20.GL_ARRAY_BUFFER, edgeBuf); GLES20.glBufferData(GLES20.GL_ARRAY_BUFFER, (nq + nw) * 16 * F, eb, GLES20.GL_DYNAMIC_DRAW); r.square(); }
        r.lightBind();
        // the sky
        light(pBack, uB); GLES20.glUniform4f(uB[14], r.pad, 0, pw, 160); GLES20.glUniform1f(uB[15], r.water ? r.sea : -1); r.bind(0, r.picture(2)); r.bind(1, r.picture(0)); r.draw();
        if (fixed) { light(pFixed, uF); GLES20.glUniformMatrix4fv(uF[0], 1, false, m, 0); GLES20.glUniform4f(uF[1], r.texW, 160, -r.pad, 0); GLES20.glUniform3f(uF[2], pw / 2f, deep, wall ? 80 : 0); r.draw(); }
        GLES20.glEnable(GLES20.GL_BLEND); GLES20.glBlendFunc(GLES20.GL_ONE, GLES20.GL_ONE_MINUS_SRC_ALPHA);
        // the wall, a little thick
        light(pPlane, uP); GLES20.glUniform1f(uP[16], -1); GLES20.glUniform1f(uP[11], Math.max(1, px * zoom)); GLES20.glUniform1f(uP[12], r.wet && planes > 3 ? 1 : 0); GLES20.glUniform4f(uP[1], w3, h3, -M_X, -M_Y); r.bind(1, tex[planes > 3 ? 3 : 2]);
        for (int i = 3; i > 0; i--) plane(5, tex[1], pw, deep - i * 2 * amt, 0);
        plane(1, tex[1], pw, deep, 120);
        // the lamps on it
        if (hung) { GLES20.glUniform1f(uP[16], 1); for (int i = 0; i < 3; i++) plane(4, tex[2], pw, deep + (1 + i) * amt, 0); plane(2, tex[2], pw, deep + 4 * amt, 0); GLES20.glUniform1f(uP[16], -1); }
        // the edges
        if (nq > 0) {
            GLES20.glEnable(GLES20.GL_DEPTH_TEST); GLES20.glDepthMask(true); GLES20.glDepthFunc(GLES20.GL_LEQUAL); GLES20.glClear(GLES20.GL_DEPTH_BUFFER_BIT);
            edges(pw, 0, nq, deep);
            light(pPlane, uP);
            if (back) { GLES20.glUniform1f(uP[16], 1); plane(0, tex[0], pw, -BACK_AT * amt, 0); }
            GLES20.glDisable(GLES20.GL_DEPTH_TEST);
        }
        GLES20.glUniform1f(uP[16], back ? 0 : -1); plane(0, tex[0], pw, 0, 120); GLES20.glUniform1f(uP[16], -1);
        if (nw > 0) {
            // water's top runs back to the wall; the stone in front of it was drawn, so only where no stone is
            GLES20.glEnable(GLES20.GL_DEPTH_TEST); GLES20.glDepthMask(false);
            edges(pw, nq, nw, deep);
            GLES20.glDepthMask(true); GLES20.glDisable(GLES20.GL_DEPTH_TEST);
            light(pPlane, uP);
        }
        // sprites
        GLES20.glUniform1f(uP[16], 0);
        for (int i = 4; i > 0; i--) plane(4, tex[2], pw, stand - i * 1.1f * amt, 0);
        plane(2, tex[2], pw, stand, 0);
        GLES20.glUniform1f(uP[16], -1);
        if (r.fx) {
            GLES20.glBlendFunc(GLES20.GL_ONE, GLES20.GL_ONE);
            GLES20.glUseProgram(pTrail); GLES20.glUniformMatrix4fv(uT[0], 1, false, m, 0); GLES20.glUniform4f(uT[1], r.texW, 160, -r.pad, 0); GLES20.glUniform3f(uT[2], pw / 2f, stand, 0);
            r.bind(0, r.trail()); r.bind(1, r.picture(0)); r.draw(); r.sparks(m, stand + 2 * amt, false, false);
            GLES20.glBlendFunc(GLES20.GL_ONE, GLES20.GL_ONE_MINUS_SRC_ALPHA);
            light(pPlane, uP);
        }
        if (planes > 3) { r.bind(1, tex[3]); plane(3, tex[3], pw, -1 * amt, 0); }
        GLES20.glDisable(GLES20.GL_BLEND);
        GLES20.glUseProgram(pHud); GLES20.glUniform2f(uH[0], r.texW, 160); GLES20.glUniform4f(uH[1], r.pad, 0, pw, 160); GLES20.glUniform1f(uH[2], box ? 1 : 0); r.bind(0, r.picture(0)); r.draw();
        return true;
    }
    private void light(int p, int[] u) {
        GLES20.glUseProgram(p); GLES20.glUniform2f(u[3], r.texW, 160); GLES20.glUniform2f(u[4], r.camX, r.camY); GLES20.glUniform3f(u[5], r.tint[0], r.tint[1], r.tint[2]);
        GLES20.glUniform1f(u[6], r.light); GLES20.glUniform1f(u[7], r.level); GLES20.glUniform1f(u[8], r.tick % 100000); GLES20.glUniform1f(u[9], r.pad);
    }
    private void plane(int kind, int t, int pw, float z, float grow) {
        GLES20.glUniform1f(uP[10], kind); GLES20.glUniformMatrix4fv(uP[0], 1, false, m, 0); GLES20.glUniform3f(uP[2], pw / 2f, z, grow); r.bind(0, t); r.draw();
    }
    private void edges(int pw, int first, int n, float deep) {
        light(pEdge, uE); GLES20.glUniformMatrix4fv(uE[0], 1, false, m, 0); GLES20.glUniform4f(uE[1], w3, h3, -M_X, -M_Y); GLES20.glUniform3f(uE[2], pw / 2f, deep, 0); GLES20.glUniform1f(uE[13], r.shine());
        r.bind(0, tex[0]); r.bind(1, tex[1]); r.bind(2, tex[2]);
        GLES20.glBindBuffer(GLES20.GL_ARRAY_BUFFER, edgeBuf); GLES20.glEnableVertexAttribArray(1);
        GLES20.glVertexAttribPointer(0, 4, GLES20.GL_FLOAT, false, F * 4, 0); GLES20.glVertexAttribPointer(1, 2, GLES20.GL_FLOAT, false, F * 4, 16);
        GLES20.glBindBuffer(GLES20.GL_ELEMENT_ARRAY_BUFFER, r.index); GLES20.glDrawElements(GLES20.GL_TRIANGLES, n * 6, GLES20.GL_UNSIGNED_SHORT, first * 12);
        GLES20.glDisableVertexAttribArray(1); r.square(); r.bind(1, tex[planes > 3 ? 3 : 2]);
    }
    /** FOV 32 from top to bottom, the picture's middle in the middle; at a = 0 the stone's front is the flat picture to the pixel. */
    private void camera(int pw, float a) {
        double t = Math.tan(Math.toRadians(16)), d = 80 / t / (1 + (zoom - 1) * a), p = Math.toRadians(pitch * a), y = Math.toRadians(yaw * a);
        double cp = Math.cos(p), sp = Math.sin(p), cy = Math.cos(y), sy = Math.sin(y), n = 40, f = 2000, fx = 160 / (t * pw), fy = 1 / t, A = (f + n) / (n - f), B = 2 * f * n / (n - f);
        // turned about the upright, then tipped, then d away: rows of the view
        double[][] v = { { cy, 0, sy, 0 }, { sp * sy, cp, -sp * cy, -cp * lift * a }, { -cp * sy, sp, cp * cy, -d - sp * lift * a } };
        for (int c = 0; c < 4; c++) { m[c * 4] = (float) (fx * v[0][c]); m[c * 4 + 1] = (float) (fy * v[1][c]); m[c * 4 + 2] = (float) (A * v[2][c] + (c == 3 ? B : 0)); m[c * 4 + 3] = (float) -v[2][c]; }
    }
}
