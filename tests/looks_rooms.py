"""looks_rooms.py [p1of4] [area/room ...] - LOOKS (native/aoswide.c look_frame) in every room, Soma walking and jumping about: the picture handed over is
WIDE's own to the bit, and wherever the wall or the sky is on top, the pictures without sprites show the same; and once 240 wide, for WIDE off. 3D's own layers, laid over
each other, must be the picture again (0.6): a room is listed when over 2 pixels in 100 aren't, and more than WORST such rooms is a failure. Run the parts side by side.
KEEP=1 keeps each room's last frame in ~/aos-work/looks (looks_draw.py draws them)."""
import os, re, sys, am, rooms
from concurrent.futures import ThreadPoolExecutor
MOVES = ['R', 'RA', 'R', 'L', 'LA', 'D']; HP = ['poke 0201327A E7', 'poke 0201327B 03']; KEEP = os.environ.get('AOS_KEEP', am.W + '/looks')
def one(aq):
    L = rooms.enter(*aq)[:-1] + HP + ['wide 284', 'look 2', 'run 80']
    for k in range(6): L += HP + ['run %d %s' % (17 + k % 3, MOVES[(k + aq[1]) % 6]), 'lcheck %d/%d' % aq]
    L += ['wide 240', 'run 4', 'lcheck %d/%d' % aq, 'wide 284', 'run 4']            # WIDE off: the looks still get their layers
    return aq, am.run(L + ['peek 0200009E 2'] + (['lookshot %s/%d_%d.look' % ((KEEP,) + aq)] if os.environ.get('KEEP') else []))
if __name__ == '__main__':
    os.makedirs(KEEP, exist_ok=True)
    todo = [(a, q) for a, l in enumerate(rooms.RS) for q in range(len(l))]; args = sys.argv[1:]
    if args and args[0][0] == 'p': k, n = map(int, args.pop(0)[1:].split('of')); todo = todo[k - 1::n]
    if args: todo = [tuple(map(int, x.split('/'))) for x in args]
    tot = flat = bad = plate = far3 = 0; cls = {}; WORST = 3
    with ThreadPoolExecutor(2) as ex:
        for aq, o in ex.map(one, todo):
            said = 0; w3 = None
            for l in o.splitlines():
                if not l.startswith('lcheck'): continue
                m = re.match(r'lcheck \S+ w \d+ at \S+ room \S+ mean (-?\d+) picture (\d+) plates (\d+) (.*) 3d (\d+) (first .*)', l)
                if not m: flat += 1; continue
                tot += 1; bad += int(m[2]) > 0; plate += int(m[3]) > 0
                for k, v in re.findall(r'(\w+) (\d+)', m[4]): cls[k] = cls.get(k, 0) + int(v)
                if int(m[5]) > 960 and (not w3 or int(m[5]) > w3[0]): w3 = int(m[5]), m[6]
                if (int(m[2]) or int(m[3])) and not said: print(l); said = 1
            if w3: far3 += 1; print('3D differs in %d/%d: %d pixels, %s' % (aq + w3))
    s = sum(cls.values()) or 1; print('frames', tot, 'not a room', flat, 'picture differs', bad, 'wall or sky differs', plate, 'rooms 3D differs in', far3, ' '.join('%s %d%%' % (k, v * 100 // s) for k, v in cls.items()))
    sys.exit(bool(bad or plate or not tot or far3 > WORST))
