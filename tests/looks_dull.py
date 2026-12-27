"""looks_dull.py - LOOKS: the seven other enemies whose colours are a flame's give no light (0.18; the bat has looks_bats.py). Each is met in a room of its own and filmed;
every pixel of it that would shine is marked (LF_DULL), nothing far from it is, and the Merman's fireballs, in its own colours, still shine. OLD=driver tries another core (0.17's must fail)."""
import os, re, shutil, sys, tempfile
import numpy as np
from concurrent.futures import ThreadPoolExecutor
import am, rooms, looks_draw as LD
am.DRIVE = os.environ.get('OLD') or am.DRIVE; W = tempfile.mkdtemp(prefix='dull_', dir=am.W); N = 30; bad = []; S = lambda b: int.from_bytes(b, 'little', signed=True); A = [0x020012D0 + 1024 * i for i in range(4)]
# enemy: name, its colours in the ROM, copies of them there (the Blue Crow's: a small bird's too), room, where Soma stands
WHO = {56: ('Harpy', 0x20A540, 1, (6, 0), (150, 100)), 45: ('Red Crow', 0x20BF34, 1, (5, 0), (40, 180)), 9: ('Blue Crow', 0x20BF14, 2, (0, 24), None), 88: ('Red Minotaur', 0x20B7D4, 1, (8, 7), (184, 112)),
       80: ('Flesh Golem', 0x20A760, 1, (7, 23), (186, 176)), 34: ('Wooden Golem', 0x20A740, 1, (3, 26), (178, 144)), 3: ('Merman', 0x20A48C, 1, (7, 2), (26, 176))}
def shines(c):                                            # LookRenderer's EMIT, for a sprite
    r, g, b = [(v * 8 + v // 4) / 255 for v in c]; st = lambda a, z, x: max(0, min(1, (x - a) / (z - a))); mx, mn = max(r, g, b), min(r, g, b)
    return max(st(.7, .9, r) * st(.34, .55, r - b), st(.7, .9, mx) * st(.55, .75, g) * st(.25, .45, mx - mn)) > .3
def one(i):
    name, at, copies, aq, pos = WHO[i]; rom = bytes(rooms.rom); P = np.frombuffer(rom, '<u2', 16, at).astype(int); er = set(); hot = [c for c in ((v & 31, v >> 5 & 31, v >> 10 & 31) for v in P[1:]) if shines(c)]; up = rooms.P(0x080E9644 + 0x24 * i + 4)
    if len(re.findall(re.escape(rom[at + 2:at + 32]), rom)) != copies: er.add('its colours stand elsewhere in the ROM')
    e = [e for e in rooms.entities(rooms.RS[aq[0]][aq[1]]) if e[3] == 1 and e[4] == i][0]; fs = ['%s/%d_%d.look' % (W, i, k) for k in range(N)]; L = rooms.enter(*aq, pos=pos or (max(24, e[0] - 70), e[1]))[:-1] + ['wide 284', 'look 1', 'run 20']
    for f in fs: L += ['poke 0201327A E7', 'poke 0201327B 03', 'run 6', 'lookshot ' + f] + ['peek %08X 1024' % a for a in A]
    t = am.run(L); ob = [[bytes.fromhex(m.replace(' ', '')) for m in re.findall(r'%08X: ((?:[0-9A-Fa-f]{2} ?)+)' % a, t)] for a in A]; seen = marked = spat = met = 0
    for k, f in enumerate(fs):
        v, h = LD.look(f); p = int(h[2])
        if not h[8]: continue
        m = b''.join(q[k] for q in ob); on = [(S(m[s + 0x42:s + 0x44]), S(m[s + 0x46:s + 0x48])) for s in range(0, 31 * 0x84, 0x84) if S(m[s:s + 4]) % 2**32 == up]
        a = v[0, :, p:v.shape[2] - p]; kd = a[..., 3] >> 5; spr = (kd == 3) | (kd == 4); dull = spr & (a[..., 3] & 8 > 0); off = (a.shape[1] - 240) // 2; near = np.zeros(spr.shape, bool); q = a[..., :3] >> 3
        for x, y in on: near[max(0, y - 100):max(0, y + 60), max(0, x + off - 70):max(0, x + off + 70)] = 1
        h = spr & near & np.any([(q == c).all(2) for c in hot], 0); met += bool(h.any()); seen += int(h.sum()); marked += int((h & dull).sum()); spat += int((h & ~dull).sum())
        if (dull & ~near).any(): er.add('marked away from it')
    if met < 5 or seen < 800: er.add('not met')
    if i == 3 and spat < 100: er.add('its fireballs do not shine')
    if marked < seen * (.8 if i == 3 else .97): er.add('not marked')
    return '%s %d/%d: %d pixels that would shine, %d marked' % (name, *aq, seen, marked), er
try:
    with ThreadPoolExecutor(4) as ex:
        for s, er in ex.map(one, WHO): print(s, *er); bad += [s.split(' ')[0] + ' ' + x for x in er]
finally: shutil.rmtree(W, ignore_errors=True)
print('looks_dull', bad[:8], 'PASS' if not bad else 'FAILED'); sys.exit(bool(bad))
