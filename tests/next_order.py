"""next_order.py - the order of the Link page's Next against the castle. From the ROM's doors: a step whose room can only be reached through a boss's room must
come after that boss. And in the running game, for the two it once had the wrong way round (0.20): unbeaten, Balore and Graham hold Soma in; beaten, he walks on
to the Giant Bat and the Black Panther. Not checked: which soul each way on asks for. Exit code 1 on a failure."""
import re, sys
from collections import deque
from concurrent.futures import ThreadPoolExecutor
import am, linkpage, rooms
JS = """()=>{var w=__as.world(),s=__as.route();return s.map(function(o){var r=-1;
 if(o.boss){var b=w.bosses.filter(function(v){return w.enemies[v.id].name===o.name;})[0];r=b.r;}else if(!o.end){var u=w.items.filter(function(v){return v.x===o.x&&v.y===o.y&&v.a===o.a&&FG.item(v.id)===o.name;})[0];r=u.r;}
 return {n:o.name,boss:!!o.boss,room:r<0?null:[w.rooms[r].a,w.rooms[r].q]};});}"""
at = {r: (a, q) for a, l in enumerate(rooms.RS) for q, r in enumerate(l)}
starts = sorted({rooms.P(r + 0x18) for r in at if rooms.isp(rooms.P(r + 0x18))})
def ways(r):
    """a room's doors: its list ends where the next room's starts"""
    d = rooms.P(r + 0x18)
    if d not in starts: return []
    i = starts.index(d); n = (starts[i + 1] - d) // 16 if i + 1 < len(starts) else 40
    return [at[x[0]] for x in rooms.doors(r)[:n] if x[0] in at]
E = {aq: ways(r) for r, aq in at.items()}
def reach(shut=()):
    seen = {(0, 0)}; d = deque(seen)
    while d:
        r = d.popleft()
        if r in shut: continue                              # got into, not through
        for x in E[r]:
            if x not in seen: seen.add(x); d.append(x)
    return seen
def hold(j):
    """in the boss's room, walking left for 70 s by three rhythms of jumps: the rooms he was in"""
    n, a, q, pos, bit, b, k = j; L = rooms.enter(a, q, pos, 30); L = L[:1] + ['poke 0200037E %02X' % (0x72 & ~(1 << bit) | b << bit)] + L[1:]
    for i in range(700): L += ['poke 0201327A E7', 'poke 0201327B 03', 'run 4 L' + ('A' if [i % 9 < 3, 0, i % 14 < 4][k] else ''), 'run 2 L'] + (['tap A'] if i % 12 == 5 and i < 200 else []) + ['peek 0200009E 2']
    return j, {tuple(int(v, 16) for v in m) for m in re.findall(r'0200009E: (\w+) (\w+)', am.run(L))}
if __name__ == '__main__':
    bad = 0; f = am.W + '/t/next.bin'; am.run(['load %s/st/2725.st' % am.W, 'run 5', 'dump ' + f])
    with linkpage.page(f) as pg: S = pg.evaluate(JS)
    full = reach(); B = [(i, tuple(s['room'])) for i, s in enumerate(S) if s['boss']]; n = 0
    for i, s in enumerate(S):
        r = s['room'] and tuple(s['room'])
        if not r or r not in full: print('%-20s %s not checked by doors' % (s['n'], r)); continue
        need = [j for j, b in B if b != r and r not in reach({b})]; late = [S[j]['n'] for j in need if j > i]; bad += bool(late); n += 1
        print('%-20s %s behind %s%s' % (s['n'], r, [S[j]['n'] for j in need], '  <-- FAIL: shown before ' + ', '.join(late) if late else ''))
    J = [(m, a, q, pos, bit, b, k) for m, a, q, pos, bit, _ in (('Balore', 8, 5, (24, 652), 6, 0), ('Graham', 9, 4, (205, 150), 0, 0)) for b in (0, 1) for k in range(3)]; on = {'Balore': ((8, 1), (8, 0)), 'Graham': ((9, 4), (9, 0))}
    with ThreadPoolExecutor(6) as ex:
        for (m, *_, b, k), seen in ex.map(hold, J):
            ok = on[m][0] in seen and (on[m][1] in seen) == bool(b); bad += not ok; print(m, 'beaten' if b else 'unbeaten', 'rhythm', k, sorted(seen), '' if ok else '  <-- FAIL')
    print('next_order: %d steps by doors, %d walks' % (n, len(J)), 'FAILED %d' % bad if bad else 'PASS'); sys.exit(bool(bad or n < 15))
