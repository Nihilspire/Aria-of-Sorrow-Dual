# Draws the launcher icon, no game art: the castle before the black sun, its windows lit, DUAL across its foot, on rings of violet.
# Adaptive (Android 8+: background, foreground, monochrome for themed icons) and one plain rounded square for older ones.   python3 tools/icon.py [preview.png]
import math, os, sys
from PIL import Image, ImageDraw
ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
N, M, CY = 54, 26.5, 22.5                                                    # the 108 dp layer in cells of 2 dp; what is always seen is a circle of 16.5 cells round the middle. The sun's height
RINGS = (8, (82, 32, 88)), (14, (64, 26, 80)), (20, (48, 20, 68)), (26, (35, 15, 56)), (99, (24, 11, 44))
INK, WHITE, LIT, SUN, SUN2 = (14, 11, 30), (255, 255, 255), (255, 196, 84), (66, 48, 124), (48, 32, 96)
RIM, GOLD, EMBER, EDGE = (255, 255, 228), (255, 226, 130), (248, 160, 84), (214, 84, 96)
SPARK = (31, 15), (32, 15), (31, 16), (32, 16), (32, 17), (33, 16), (31, 14), (30, 15), (33, 17), (32, 14)      # the last of the sun
DUAL = '####..#...#..###..#....', '#...#.#...#.#...#.#....', '#...#.#...#.#...#.#....', '#...#.#...#.#####.#....', '#...#.#...#.#...#.#....', '#...#.#...#.#...#.#....', '####...###..#...#.#####'
# the castle: for each column, left to right, how many cells high it stands (row 40 is its foot; the word covers rows 31 to 37)
CASTLE = dict(zip(range(-15, 16), (2, 3, 4, 8, 12, 15, 18, 15, 12, 12, 15, 18, 15, 17, 21, 25, 21, 17, 12, 13, 16, 20, 16, 13, 13, 17, 13, 8, 4, 3, 2)))
WINDOWS = {(x, y + k) for x, y in ((0, 18), (0, 14), (-4, 13), (6, 14), (-9, 13), (10, 12)) for k in (0, -1)}
def dist(x, y, cy=M): return math.hypot(x - M, y - cy)

def layers():
    bg = Image.new('RGB', (N, N)); fg = {}; mono = set()
    def put(x, y, c, m=False): fg[x, y] = c; (mono.add if m else mono.discard)((x, y))
    for y in range(N):
        for x in range(N):
            bg.putpixel((x, y), next(c for r, c in RINGS if dist(x, y) < r))
            d = dist(x, y, CY); ray = 1.1 * math.cos(math.atan2(y - CY, x - M) * 12)
            if dist(x, y) < 16.3:
                if d < 7.7: put(x, y, SUN if d < 6.6 else SUN2)
                elif d < 9: put(x, y, RIM, True)
                elif d < 10.2: put(x, y, GOLD, True)
                elif d < 11.2 + ray * .5: put(x, y, EMBER, True)
                elif d < 12.3 + ray: put(x, y, EDGE)
    for x, y in SPARK: put(x, y, WHITE, True)
    for dx, h in CASTLE.items():
        for k in range(h):
            if dist(27 + dx, 40 - k) < 16: put(27 + dx, 40 - k, LIT if (dx, k) in WINDOWS else INK, (dx, k) in WINDOWS)
    for y in range(31, 39):                                                  # what runs on behind the letters lies in shadow
        for x in range(15, 40):
            if (x, y) in fg: put(x, y, tuple(round(v * .16 + w * .84) for v, w in zip(fg[x, y], INK)))
    word = {(16 + x, 31 + y) for y, row in enumerate(DUAL) for x, k in enumerate(row) if k == '#'}
    for x, y in word:                                                        # a dark edge round the letters, then the letters
        for dx, dy in ((0, 1), (1, 0), (-1, 0), (0, -1)): put(x + dx, y + dy, INK)
    for x, y in word: put(x, y, WHITE, True)
    f = Image.new('RGBA', (N, N)); m = Image.new('RGBA', (N, N))
    for p, c in fg.items(): f.putpixel(p, c + (255,))
    for p in mono: m.putpixel(p, WHITE + (255,))
    far = max(dist(x, y) for x, y in mono); print('furthest cell from the middle %.1f of 16.5' % far); assert far <= 16.5
    return bg, f, m

def main():
    bg, fg, mono = layers()
    whole = bg.convert('RGBA'); whole.alpha_composite(fg); big = whole.crop((8, 7, 46, 45)).resize((912, 912), 0); mask = Image.new('L', (912, 912)); ImageDraw.Draw(mask).rounded_rectangle((0, 0, 911, 911), 180, 255); big.putalpha(mask)
    for dpi, k in ('mdpi', 2), ('hdpi', 3), ('xhdpi', 4), ('xxhdpi', 6), ('xxxhdpi', 8):
        d = f'{ROOT}/app/res/mipmap-{dpi}'; os.makedirs(d, exist_ok=True)
        for n, im in ('background', bg), ('foreground', fg), ('monochrome', mono): im.resize((N * k, N * k), 0).save(f'{d}/ic_launcher_{n}.png', optimize=True)
        big.resize((24 * k, 24 * k), Image.LANCZOS).save(f'{d}/ic_launcher.png', optimize=True)
    d = f'{ROOT}/app/res/mipmap-anydpi-v26'; os.makedirs(d, exist_ok=True)
    open(f'{d}/ic_launcher.xml', 'w', newline='\n').write('<?xml version="1.0" encoding="utf-8"?>\n<adaptive-icon xmlns:android="http://schemas.android.com/apk/res/android">\n' + ''.join(f'    <{n} android:drawable="@mipmap/ic_launcher_{n}"/>\n' for n in ('background', 'foreground', 'monochrome')) + '</adaptive-icon>\n')
    if len(sys.argv) > 1: whole.resize((864, 864), 0).save(sys.argv[1])
    print('icons written')
if __name__ == '__main__': main()
