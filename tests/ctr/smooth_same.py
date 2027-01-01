#!/usr/bin/env python3
"""smooth_same.py HARD.png SMOOTH.png [W X Y DW DH]: a still of the top screen with Smooth scaling on, against what it should be, worked out from the same still with it off.
The hard picture holds every one of the game's pixels at least once, so the game's own picture can be read back from it. From that: twice the size, then the two nearest each way.
Also says how far that is from each pixel's exact share of the area. The picture is W x 160 at X, Y, DW x DH on the screen (as it comes: 266, the whole screen). Shots: build_test.sh."""
import sys
import numpy as np
from PIL import Image

def main():
    a = [int(v) for v in sys.argv[3:8]] or [266, 0, 0, 400, 240]; w, x0, y0, dw, dh = a
    pic = lambda p: np.asarray(Image.open(p).convert('RGB').crop((x0, y0, x0 + dw, y0 + dh))).astype(float)
    hard, soft = pic(sys.argv[1]), pic(sys.argv[2])
    def back(p, axis, n):                                                # the game's pixel i: the screen pixel nearest its centre (one between two may show either)
        m = p.shape[axis]; at = (np.arange(m) + .5) * n / m
        return np.take(p, [int(np.argmin(abs(at - i - .5))) for i in range(n)], axis=axis)
    q = back(back(hard, 1, w), 0, 160)
    def twice(p, axis, m):
        n = p.shape[axis] * 2; u = (np.arange(m) + .5) * n / m - .5; i = np.floor(u).astype(int); f = u - i; t = lambda j: np.take(p, np.clip(j, 0, n - 1) // 2, axis=axis); s = [1, 1, 1]; s[axis] = m; f = f.reshape(s)
        return t(i) * (1 - f) + t(i + 1) * f
    def share(p, axis, m):
        n = p.shape[axis]; o = []
        for k in range(m):
            lo, hi = k * n / m, (k + 1) * n / m; i = int(lo); j = min(i + 1, n - 1); c = min(1, max(0, (hi - i - 1) / (hi - lo))); o.append(np.take(p, i, axis=axis) * (1 - c) + np.take(p, j, axis=axis) * c)
        return np.stack(o, axis=axis)
    want = twice(twice(q, 1, dw), 0, dh); d = abs(want - soft).max(2); e = abs(share(share(q, 1, dw), 0, dh) - soft).max(2)
    bad = int((d > 12).sum())
    print(f'smooth against its sum: worst {d.max():.0f} of 255, mean {d.mean():.2f}, {bad} over 12; against each exact share: worst {e.max():.0f}, mean {e.mean():.2f}; changed from hard: {int((abs(hard - soft).max(2) > 8).sum())} pixels')
    return bad > 0

if __name__ == '__main__': sys.exit(main())
