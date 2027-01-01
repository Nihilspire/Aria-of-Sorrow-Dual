"""wide_plate.py - the HUD while things happen on it (0.22): the HP number stays whole when thrown bones and the like push its digits down the sprite list, and when a soul's name plate comes up the health
bar stays where it is and the plate stands in the picture's right corner. The same play is drawn at 240 (the game's own places) and at 284, and the insides, which nothing shines through, are compared
in every picture: souls with short and long names, walking to both ends of the room while the plate is up, one-screen rooms too. aw_plate is held against the map as well (what lies over the game goes under the plate by it).
Fails on 0.21. DRIVE=path: another driver."""
import os, sys
from concurrent.futures import ThreadPoolExecutor
from PIL import Image
import am, rooms as R, watch as X
am.DRIVE = os.environ.get('DRIVE', am.DRIVE); W = am.W; T = W + '/t'; w16 = X.w16; HP = ['poke 0201327A E7', 'poke 0201327B 03']; STEP = 3; N = 90
LATE = [(7, 55), (0, 6), (0, 10), (7, 16)]                         # where things come before the digits in the list (of all 343 rooms, watched for 400 frames each)
NUM = (10, 6, 21, 13); BAR = (34, 8, 90, 12)                        # the insides: the frame's round edge lets the room through
def plate(D):
    """the plate's first column by the map alone, or 0"""
    t = lambda x, y: D.u16(0x0600E000 + (y * 32 + x) * 2); c = [x for x in range(13, 30) if any(t(x, y) for y in range(4))]
    return c[0] if t(0, 0) and c and c[0] > 13 and c == list(range(c[0], 30)) and not any(t(x, 4) for x in range(13, 30)) else 0
def digits(D):
    """where in the sprite list the HP number stands"""
    return [i for i in range(128) if D.u16(0x07000000 + i * 8) == 6 and D.u16(0x07000002 + i * 8) < 40 and 0x80 <= (D.u16(0x07000004 + i * 8) & 1023) < 0x8A]
def owned(e, seed):
    """one of its soul already, for the plate: the first of a kind brings a box that tells what it does (seed 3)"""
    r = X.T + 0x24 * e; ty, ix = X.B(r + 0x17), X.B(r + 0x18) - 1
    return ['poke %08X %02X' % ((0x0201331C, 0x02013354, 0x0201336E)[ty] + (ix >> 1), 0x11)] if ty < 3 and seed < 3 else []
def play(job):
    a, q, e, o, d, seed, f = job; row = X.T + 0x24 * e; n = '%s/pl%d_%d_%d_%s%d_' % (T, a, q, e, d or 'x', seed); D = am.Dump(f + '.bin'); sx, sy = D.s16(0x2000526), D.s16(0x200052A); rs = []
    for w in (0, 284):
        L = ['wide %d' % w, 'load %s.st' % f, 'rpoke %08X 01' % (row + 0x12), 'poke 0201326D 28'] + w16(0x02013288, 999) + ['run 3'] + HP; k = 0
        if o: L += w16(o + 0x34, 1) + owned(e, seed)
        L += ['poke %08X %02X' % (0x02000008 + b, seed * 53 + b * 91 & 255) for b in range(4)]
        for i in range(N):
            if o and i < 14: L += w16(o + 0x42, sx + 20) + w16(o + 0x46, sy)                          # held before him until the blow lands
            L += ['run %d %s' % (STEP, 'B' if i % 6 == 0 and i < 14 else d if i > 40 else ''), 'shot %s%d_%d.ppm' % (n, w, i)] + (['dump %s%d.bin' % (n, i), 'plate'] if w else [])
        rs.append(am.run(L))
    said = [l.split()[1] for l in rs[1].splitlines() if l.startswith('plate ')]; r = dict(looks=0, late=0, num=[], plates=0, wide=set(), hud=[], pl=[], says=0)
    for i in range(N):
        D = am.Dump('%s%d.bin' % (n, i)); g, p = (Image.open('%s%d_%d.ppm' % (n, w, i)).convert('RGB') for w in (0, 284))
        [os.remove(x) for x in ('%s%d.bin' % (n, i), '%s0_%d.ppm' % (n, i), '%s284_%d.ppm' % (n, i))]
        if D.u8(0x2000010) != 4 or D.u8(0x2000064) != 1 or D.u16(0x4000000) & 0xE080 or p.width != 284: continue
        k = digits(D); l = plate(D); r['looks'] += 1; r['late'] += bool(k) and max(k) > 3; r['says'] += bool(said) and (said[i] == '1') != bool(l)
        if g.crop(NUM).tobytes() != p.crop(NUM).tobytes(): r['num'].append(i)
        if g.crop(BAR).tobytes() != p.crop(BAR).tobytes(): r['hud'].append(i)
        if l:
            r['plates'] += 1; r['wide'].add(30 - l); x = l * 8 + 14; y = 11
            if g.crop((x, y, 226, y + 8)).tobytes() != p.crop((x + 44, y, 270, y + 8)).tobytes(): r['pl'].append(i)
    return job, r
def scout(aq):
    """a room, and an enemy in it whose soul can come (none needed in LATE)"""
    a, q = aq; f = '%s/plr%d_%d' % (T, a, q); am.run(['wide 0'] + R.enter(a, q, settle=60) + ['tap R', 'run 30'] + ['save %s.st' % f, 'dump %s.bin' % f]); D = am.Dump(f + '.bin')
    if (D.u8(0x200009E), D.u8(0x200009F), D.u8(0x2000064)) != (a, q, 1): return None
    fo = [(o, e) for o, e in X.foes(D) if X.B(X.T + 0x24 * e + 0x18)]
    return (a, q, 0, 0, f) if aq in LATE else fo and (a, q, fo[0][1], fo[0][0], f)
if __name__ == '__main__':
    os.makedirs(T, exist_ok=True); every = [(a, q) for a in range(11) for q in range(len(R.RS[a])) if sum(e[3] == 1 for e in R.entities(R.RS[a][q])) >= 2]; todo = LATE + [x for x in every[::3] if x not in LATE]; seen = set(); pick = []
    with ThreadPoolExecutor(8) as ex:
        for s in ex.map(scout, todo):
            if not s: continue
            if not s[2] or s[2] not in seen and len(seen) < 16: pick.append(s); seen |= {s[2]} - {0}
        res = list(ex.map(play, [(a, q, e, o, d, k, f) for a, q, e, o, f in pick for d, k in (('L', 1), ('R', 2), ('', 3))]))
    for a, q in todo:
        for x in ('.st', '.bin'):
            if os.path.exists('%s/plr%d_%d%s' % (T, a, q, x)): os.remove('%s/plr%d_%d%s' % (T, a, q, x))
    S = lambda k: sum(r[k] if isinstance(r[k], int) else len(r[k]) for _, r in res); w = sorted(set().union(*(r['wide'] for _, r in res)))
    for (a, q, e, o, d, k, f), r in res:
        if r['num'] or r['hud'] or r['pl'] or r['says']: print('room %d/%d enemy %d %s: number %s, bar %s, plate %s, aw_plate wrong %d' % (a, q, e, d or 'still', r['num'][:4], r['hud'][:4], r['pl'][:4], r['says']))
    bad = S('num') + S('hud') + S('pl') + S('says'); enough = S('late') >= 5 and S('plates') >= 60 and len(w) >= 3
    print('plate: %d enemies, looks %d, digits past the fourth sprite in %d, a plate up in %d (%s columns); wrong: number %d, bar %d, plate %d, aw_plate %d %s' % (len(seen), S('looks'), S('late'), S('plates'), w, S('num'), S('hud'), S('pl'), S('says'), 'PASS' if enough and not bad else 'FAILED'))
    sys.exit(bool(bad or not enough))
