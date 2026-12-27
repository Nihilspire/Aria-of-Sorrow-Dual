"""wide_rooms.py [p1of8] [area/room ...] - WIDE in every room of the castle, Soma walking and jumping about: the
middle of the wide picture against mGBA's own, to the bit, and the room's block map against video memory (what the side
strips are drawn from). Prints the frames that differ. Run the parts side by side: p1of8 to p8of8."""
import sys, am, rooms, re
from concurrent.futures import ThreadPoolExecutor
W = am.W
MOVES = ['R', 'RA', 'R', 'L', 'LA', 'L', 'L', 'RA', 'D', 'LA']
HP = ['poke 0201327A E7', 'poke 0201327B 03']            # kept alive
def one(aq):
    a, q = aq
    L = rooms.enter(a, q)[:-1] + HP + ['wide 284', 'run 80', 'peek 02000064 1', 'wcheck %d/%d' % aq, 'peek 02000064 1']
    for k in range(10): L += HP + ['run %d %s' % (17 + k % 3, MOVES[(k + q) % 10]), 'peek 02000064 1', 'wcheck %d/%d' % aq, 'peek 02000064 1']
    return aq, am.run(L + ['peek 0200009E 2', 'peek 02000010 1', 'peek 04000000 2', 'shot %s/t/R%d_%d.ppm' % (W, a, q)])
if __name__ == '__main__':
    todo = [(a, q) for a, l in enumerate(rooms.RS) for q in range(len(l))]
    args = sys.argv[1:]
    if args and args[0][0] == 'p': k, n = map(int, args.pop(0)[1:].split('of')); todo = todo[k - 1::n]
    if args: todo = [tuple(map(int, x.split('/'))) for x in args]
    tot = wide = bad = blk = away = load = 0
    with ThreadPoolExecutor(2) as ex:
        for aq, o in ex.map(one, todo):
            said = 0; here = tuple(int(x, 16) for x in re.search(r'0200009E: (\w+) (\w+)', o).groups()); away += here != aq
            O = o.splitlines()
            for i, l in enumerate(O):
                m = re.match(r'wcheck \S+ w (\d+) s (-?\d+) room (\d+) main (\d+) bad (\d+) at (\S+) blk (\d+)/(\d+)(.*)', l)
                if not m: continue
                if not (O[i - 1].endswith('01') and O[i + 1].endswith('01')): load += 1; continue    # the game is loading the room
                tot += 1; w = int(m[1]); wide += w > 240; bad += int(m[5]) > 0; blk += int(m[7]) > 8      # a layer that waves line by line shows a few old cells (3/9)
                if w <= 240 or int(m[5]) or int(m[7]) > 8:
                    if not said: print(l, '|', ' '.join(O[-3:]))
                    said = 1
    print('checks', tot, 'wide', wide, 'picture differs', bad, 'block map differs', blk, 'loading', load, 'rooms that ended elsewhere', away)
    sys.exit(bool(bad or blk or not tot))
