"""wide_green.py - WIDE: no placeholder tile (pure green or magenta) at the right-hand door of Chapel 1/6, where a slower layer's map goes on past what the game
ever scrolls to (0.9). The other tests can't see one: it lies outside the GBA's own picture. The margins the light and depth use (8 columns more) are looked at too."""
import sys, am, rooms, looks_draw as LD, numpy as np
o = am.W + '/t/green'; bad = n = 0
def odd(a): a = a.astype(int); r, g, b = a[..., 0], a[..., 1], a[..., 2]; return int((((g > 220) & (r < 40) & (b < 40)) | ((g < 40) & (r > 220) & (b > 220))).sum())
L = rooms.enter(1, 6, pos=(320, 607))[:-1] + ['wide 284', 'look 1', 'run 56']
for k in range(4): L += ['run 4', 'peek 0200009E 2', 'lookshot %s%d.look' % (o, k)]
t = am.run(L); here = t.count('0200009E: 01 06')
for k in range(here):
    v, h = LD.look('%s%d.look' % (o, k)); n += 1; c = [odd(v[p][..., :3]) for p in range(3)]; bad += any(c); print('look', k, 'camera', h[3], h[4], 'placeholder pixels: picture, wall, far', c)
print('looks', n, 'with a placeholder', bad); sys.exit(bool(bad or n < 3))
