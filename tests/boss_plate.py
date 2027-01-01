"""boss_plate.py - the app's boss bar and the game's own name plate stand side by side (0.23). The bar was centred, and lay over the first letters of the plate that comes up with each hit.
A skeleton is hit with each boss's name in its place in the string table (the emulator's copy of the ROM only), and the plate measured on BG0's map; the bar's place is read out of GameView.java.
Fails if a plate reaches the bar at 240 or 284, or if the bar leaves the picture."""
import os, re, sys
from concurrent.futures import ThreadPoolExecutor
import am, rooms as R, watch as X
T = am.W + '/t'; w16 = X.w16; J = os.path.dirname(os.path.abspath(__file__)) + '/../app/src/com/jack/aosdual/'
gba, view = (open(J + n, encoding='utf-8').read() for n in ('Gba.java', 'GameView.java'))
num = lambda n: int(re.search(r'\b' + n + r'\s*=\s*\{?\s*(0x[0-9A-Fa-f]+|\d+)', gba)[1], 0); ROM = open(am.ROM, 'rb').read()
ent = lambda i: num('ROM_STRINGS') + 4 * (num('STR_ENEMIES') + i); IDS = [int(x, 16) for x in re.findall(r'\{(0x[0-9A-F]+), \d+\}', re.search(r'BOSS\[\]\[2\] = \{(.*?)\};', open(os.path.dirname(J) + '/../../../../../native/aoswatch.c', encoding='utf-8').read())[1])]
PLATE, BAR, PAD = (int(re.search(r'\b' + n + r' = (\d+)', view)[1]) for n in ('BOSS_PLATE', 'BOSS_BAR', 'BOSS_PAD'))
def scout():
    """a room with an ordinary enemy in it, Soma in the middle"""
    for q in (6, 3, 10):
        f = '%s/bp%d' % (T, q); am.run(['wide 284'] + R.enter(0, q, settle=60) + ['tap R', 'run 30', 'save %s.st' % f, 'dump %s.bin' % f]); D = am.Dump(f + '.bin'); os.remove(f + '.bin'); fo = X.foes(D)
        if D.u8(0x2000064) == 1 and fo: return f, D.s16(0x2000526), D.s16(0x200052A), fo[0]
def one(b):
    f, sx, sy, (o, e) = AT; row = X.T + 0x24 * e; n = '%s_%02x' % (f, b); wide = 0
    L = ['wide 284', 'load %s.st' % f, 'rpoke %08X C8' % (row + 0x12)] + ['rpoke %08X %02X' % (0x08000000 + ent(e) + k, ROM[ent(b) + k]) for k in range(4)] + w16(0x02013288, 320)
    for i in range(12): L += w16(o + 0x42, sx + 20) + w16(o + 0x46, sy) + ['run 4 ' + ('B' if i % 4 == 0 else ''), 'dump %s_%d.bin' % (n, i)]
    am.run(L)
    for i in range(12):
        D = am.Dump('%s_%d.bin' % (n, i)); r = 0; os.remove('%s_%d.bin' % (n, i))
        while r < 30 and D.u16(0x0600E000 + (19 * 32 + 29 - r) * 2): r += 1
        if r < 30: wide = max(wide, r * 8)
    return b, wide
if __name__ == '__main__':
    os.makedirs(T, exist_ok=True); AT = scout()
    with ThreadPoolExecutor(6) as ex: res = list(ex.map(one, IDS))
    os.remove(AT[0] + '.st'); most = max(w for _, w in res); lost = [hex(b) for b, w in res if not w]; bad = [hex(b) for b, w in res if w > PLATE]
    left = {w: w - PLATE - 1 - PAD - BAR - PAD for w in (240, 284)}; ok = len(res) == 11 and not lost and not bad and min(left.values()) >= 0
    print('boss plates: %d names, the widest %d px, room kept %d; the bar begins at %s; no plate %s, too wide %s %s' % (len(res), most, PLATE, left, lost, bad, 'PASS' if ok else 'FAILED')); sys.exit(not ok)
