"""wide_hud.py - nothing over the HUD at a room's ends (0.2): the game parks unused sprites at -32, 0, just off its own screen, and near a
room's right end the wide picture reaches there. Walks to both ends of wide rooms; the top of the HUD (over the HP digits) must look the same at each."""
import sys, re, am, rooms
from concurrent.futures import ThreadPoolExecutor
from PIL import Image
W = am.W
ROOMS = [(0, 3), (1, 3), (2, 1), (3, 3), (4, 10), (5, 1), (6, 1), (7, 1), (8, 3), (9, 1), (10, 1), (11, 12)]
def one(aq):
    a, q = aq; L = ['wide 284'] + rooms.enter(a, q)[:-1] + ['run 60']; f = []
    for d in 'RL':
        for k in range(8):
            f.append('%s/t/hud%d_%d_%s%d.ppm' % (W, a, q, d, k))
            L += ['poke 0201327A E7', 'poke 0201327B 03', 'run 60 ' + d, 'shot ' + f[-1], 'wcheck x', 'peek 04000000 2', 'peek 02000064 1']
    o = am.run(L).split('wcheck x')[1:]; out = []
    for b, p in zip(o, f):
        m = re.search(r' w (\d+) s (-?\d+) room (\d+)', b); d = re.search(r'04000000: (\w+) (\w+)', b); s = re.search(r'02000064: (\w+)', b)
        if not (m and d and s) or m[1] != '284' or s[1] != '01' or int(d[2], 16) & 0xE0: continue
        im = Image.open(p).convert('RGB'); out.append((int(m[2]), im.crop((12, 0, 20, 6)).tobytes(), p))
    return aq, out
if __name__ == '__main__':
    looks = []
    with ThreadPoolExecutor(6) as ex:
        for aq, o in ex.map(one, ROOMS): looks += o
    mid = [px for s, px, p in looks if s >= 0]; ref = max(set(mid), key=mid.count)
    right = [x for x in looks if x[0] <= -8]; bad = [(s, p) for s, px, p in right if px != ref]
    print('hud: looks', len(looks), 'at a right end', len(right), 'something over it', len(bad), bad[:4], 'PASS' if right and not bad else 'FAILED')
    sys.exit(bool(bad or not right))
