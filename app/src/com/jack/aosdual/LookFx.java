package com.jack.aosdual;

/**
 * SOULS AND HITS (0.6): sparks, rings and glows for what native/aoswatch.c saw happen (aw_events): an enemy hit or beaten, Soma hurt, a soul taken in, MP spent.
 * They live in the room's own pixels, one step a frame of the game, so they stay put as the view scrolls and stop with the game. Plain Java, no GL: LookRenderer
 * draws what fill() writes, in the 2D picture and in the 3D view.
 */
final class LookFx {
    static final int MAX = 320, FLOATS = 9, VERTS = 4;              // a corner: x, y, u, v (-1..1), r, g, b, kind, 0
    private static final int SPARK = 0, RING = 1, GLOW = 2;
    private final float[] x = new float[MAX], y = new float[MAX], vx = new float[MAX], vy = new float[MAX], age = new float[MAX], life = new float[MAX],
            s0 = new float[MAX], s1 = new float[MAX], r = new float[MAX], g = new float[MAX], b = new float[MAX], pull = new float[MAX];
    private final int[] kind = new int[MAX];
    private int n;
    private long seed = 0x5EED;

    void clear() { n = 0; }
    int count() { return n; }
    private float rnd() { seed = seed * 6364136223846793005L + 1442695040888963407L; return ((seed >>> 40) & 0xFFFF) / 65536f; }
    private float rnd(float a, float b) { return a + (b - a) * rnd(); }
    private void add(int k, float px, float py, float ux, float uy, float t, float a, float z, float cr, float cg, float cb, float in) {
        if (n == MAX) return;
        int i = n++;
        kind[i] = k; x[i] = px; y[i] = py; vx[i] = ux; vy[i] = uy; age[i] = 0; life[i] = t; s0[i] = a; s1[i] = z; r[i] = cr; g[i] = cg; b[i] = cb; pull[i] = in;
    }
    private void sparks(int many, float px, float py, float fast, float t, float cr, float cg, float cb) {
        for (int i = 0; i < many; i++) {
            double a = rnd() * Math.PI * 2; float v = rnd(.35f, 1) * fast;
            add(SPARK, px, py, (float) Math.cos(a) * v, (float) Math.sin(a) * v - .5f, t * rnd(.6f, 1.2f), rnd(1.6f, 3.4f), .4f, cr, cg, cb, 0);
        }
    }
    /** The colours of red, blue, yellow and ability souls. */
    private static final float[][] SOUL = { { 1f, .30f, .16f }, { .30f, .62f, 1f }, { 1f, .78f, .22f }, { .82f, .86f, 1f } };

    /** e: kind, x, y (the feet), how much or which; somaX, Y: Soma's feet, in the same pixels. */
    void event(int k, float ex, float ey, int v, float somaX, float somaY) {
        if (k == 1) {                                               // the blow lands on the side Soma stands on
            float px = ex + Math.max(-9, Math.min(9, somaX - ex)), py = ey - 24;
            sparks(9, px, py, 2.6f, 15, 1f, .80f, .42f);
            add(GLOW, px, py, 0, 0, 7, 15, 9, 1f, .72f, .40f, 0);
            add(RING, px, py, 0, 0, 9, 3, 15, .55f, .50f, .42f, 0);
        } else if (k == 2) {
            sparks(16, ex, ey - 20, 2.2f, 26, 1f, .52f, .20f);
            add(GLOW, ex, ey - 20, 0, -.2f, 16, 26, 14, .85f, .42f, .20f, 0);
            add(RING, ex, ey - 20, 0, 0, 17, 5, 36, .60f, .36f, .22f, 0);
        } else if (k == 3) {
            sparks(9, ex, ey - 26, 2f, 16, 1f, .20f, .16f);
            add(GLOW, ex, ey - 24, 0, 0, 12, 24, 16, .75f, .10f, .08f, 0);
        } else if (k == 4) {
            float[] c = SOUL[Math.max(0, Math.min(3, v))]; float py = ey - 24;
            for (int i = 0; i < 26; i++) {                          // motes that close in on him, then the soul goes out through him as two rings
                double a = i * Math.PI * 2 / 26 + rnd(-.1f, .1f); float d = rnd(26, 46);
                add(SPARK, ex + (float) Math.cos(a) * d, py + (float) Math.sin(a) * d, (float) -Math.sin(a) * 1.5f, (float) Math.cos(a) * 1.5f, rnd(18, 26), 2.8f, .8f, c[0], c[1], c[2], .05f);
            }
            add(RING, ex, py, 0, 0, 16, 46, 5, c[0] * .6f, c[1] * .6f, c[2] * .6f, 0);
            add(RING, ex, py, 0, 0, 34, 4, 74, c[0] * .8f, c[1] * .8f, c[2] * .8f, 0);
            add(GLOW, ex, py, 0, 0, 40, 20, 44, c[0] * .8f, c[1] * .8f, c[2] * .8f, 0);
        } else if (k == 5) {
            add(RING, ex, ey - 24, 0, 0, 13, 7, 27, .34f, .42f, .85f, 0);
            add(GLOW, ex, ey - 24, 0, 0, 13, 22, 26, .24f, .30f, .70f, 0);
        }
    }
    /** One frame of the game. */
    void step(float somaX, float somaY) {
        int k = 0;
        for (int i = 0; i < n; i++) {
            age[i]++;
            if (age[i] >= life[i]) continue;
            if (pull[i] > 0) { vx[i] += (somaX - x[i]) * pull[i] * .12f; vy[i] += (somaY - 24 - y[i]) * pull[i] * .12f; vx[i] *= .96f; vy[i] *= .96f; }
            else if (kind[i] == SPARK) { vy[i] += .09f; vx[i] *= .95f; vy[i] *= .97f; }
            x[i] += vx[i]; y[i] += vy[i];
            if (k != i) { x[k] = x[i]; y[k] = y[i]; vx[k] = vx[i]; vy[k] = vy[i]; age[k] = age[i]; life[k] = life[i]; s0[k] = s0[i]; s1[k] = s1[i]; r[k] = r[i]; g[k] = g[i]; b[k] = b[i]; pull[k] = pull[i]; kind[k] = kind[i]; }
            k++;
        }
        n = k;
    }
    /** Every one as four corners, x and y less ox, oy. Returns how many. */
    int fill(float[] o, float ox, float oy) {
        int p = 0;
        for (int i = 0; i < n; i++) {
            float t = age[i] / life[i], s = s0[i] + (s1[i] - s0[i]) * (kind[i] == RING ? 1 - (1 - t) * (1 - t) : t), f = kind[i] == GLOW ? (1 - t) * (1 - t) : 1 - t * t;
            float ax = 1, ay = 0, l = s, w = s;
            if (kind[i] == SPARK) {                                 // a streak along the way it goes
                float v = (float) Math.sqrt(vx[i] * vx[i] + vy[i] * vy[i]);
                if (v > .05f) { ax = vx[i] / v; ay = vy[i] / v; }
                l = s + v * 1.6f; w = Math.max(.8f, s * .55f);
            }
            for (int c = 0; c < 4; c++) {
                float u = (c & 1) * 2 - 1, q = (c >> 1) * 2 - 1;
                o[p++] = x[i] - ox + ax * l * u - ay * w * q; o[p++] = y[i] - oy + ay * l * u + ax * w * q;
                o[p++] = u; o[p++] = q; o[p++] = r[i] * f; o[p++] = g[i] * f; o[p++] = b[i] * f; o[p++] = kind[i]; o[p++] = 0;
            }
        }
        return n;
    }
}
