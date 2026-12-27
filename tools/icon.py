# Draws the launcher icon: a castle under a total eclipse, drawn here, no game art. python3 tools/icon.py
import math, os
from PIL import Image
ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
N = 48
im = Image.new('RGB', (N, N)); p = im.load()
c5 = lambda *c: tuple(v << 3 | v >> 2 for v in c)
GLOW = [c5(31, 31, 28), c5(31, 28, 18), c5(30, 20, 13), c5(24, 12, 14), c5(16, 7, 15), c5(10, 4, 13), c5(5, 2, 9), c5(2, 1, 6)]
for y in range(N):
    for x in range(N):
        d = math.hypot(x - 23.5, y - 16.5); a = math.atan2(y - 16.5, x - 23.5); far = d - 11 - 1.6 * math.sin(a * 6 + 1) * min(1, max(0, d - 12) / 5)
        p[x, y] = c5(1, 1, 4) if d < 10 else GLOW[max(0, min(7, int(max(0, far) / 2.7) + (d >= 11.6)))]
for x, y in ((31, 8), (32, 8), (31, 9), (32, 9), (30, 8), (31, 7), (32, 10), (33, 9)): p[x, y] = GLOW[0]            # the last of the sun
def tower(x, hw, wall, tip, c):
    for i in range(-hw, hw + 1):
        for y in range(43 - wall, 46): p[x + i, y] = c
    for i in range(-hw - 1, hw + 2):
        top = 43 - wall - round((tip - wall) * (1 - abs(i) / (hw + 1.6)) ** 1.6)
        for y in range(max(0, top), 44 - wall): p[x + i, y] = c
far, near = c5(5, 2, 8), c5(1, 0, 4)
for t in ((17, 1, 12, 18), (31, 1, 11, 17)): tower(*t, far)
for t in ((24, 2, 11, 19), (12, 2, 8, 14), (36, 2, 9, 16), (20, 2, 7, 7), (28, 2, 7, 7)): tower(*t, near)
for x in range(N):
    for y in range(40 + (abs(x - 24) > 15) * min(5, (abs(x - 24) - 15) // 2), N): p[x, y] = near
for x, y in ((24, 34), (12, 37), (36, 36), (28, 38), (20, 38)): p[x, y] = p[x, y + 1] = c5(31, 24, 8)
for dpi, size in (('mdpi', 48), ('hdpi', 72), ('xhdpi', 96), ('xxhdpi', 144), ('xxxhdpi', 192)):
    d = f'{ROOT}/app/res/mipmap-{dpi}'
    os.makedirs(d, exist_ok=True)
    im.resize((size, size), Image.NEAREST).save(f'{d}/ic_launcher.png')
print('icons written')
