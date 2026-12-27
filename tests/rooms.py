"""rooms.py - the castle's rooms from the ROM (RAM-MAP.md: Rooms).
Area list: *0x08001990 -> 12 areas -> a list of room records (0x24 bytes apart in pointers). A record: 0x20 bytes, layers at +08, tiles +0C,
colours +10, entities +14, doors +18, and the room's place on the map in +1C."""
import struct, am
W = am.W
rom = open(am.ROM, 'rb').read()
P = lambda a: struct.unpack_from('<I', rom, a & 0x1FFFFFF)[0]
H = lambda a: struct.unpack_from('<H', rom, a & 0x1FFFFFF)[0]
B = lambda a: rom[a & 0x1FFFFFF]
isp = lambda v: 0x08000000 <= v < 0x08800000
AREAS = ['Castle Corridor', 'Chapel', 'Study', 'Dance Hall', 'Inner Quarters', 'Floating Garden', 'Clock Tower', 'Underground Reservoir', 'The Arena', 'Top Floor', 'Forbidden Area', 'Chaotic Realm']

def rooms():
    """[area] -> [room record addresses]"""
    top = P(0x08001990); out = []
    for a in range(12):
        l = P(top + 4 * a); rs = []
        lim = min([P(top + 4 * k) for k in range(12) if P(top + 4 * k) > l] or [1 << 32])
        while l < lim and isp(P(l)) and B(P(l) + 1) == 0x1F and P(P(l) + 4) == 0 and len(rs) < (41 if a == 11 else 99): rs.append(P(l)); l += 4
        out.append(rs)
    return out
def layers(r):
    """three layers (BG1-3) of 12 bytes: order, scroll kind, flags, map block, camera limits w and h, then the layer's size, blocks' tiles, solidity and block map"""
    L = P(r + 8); out = []
    for i in range(3):
        e = L + 12 * i; m = P(e + 8)
        out.append(None if not isp(m) else dict(z=B(e), scroll=B(e + 1), fl=B(e + 2), sb=B(e + 3), cw=B(e + 5) * 256, ch=B(e + 7) * 256, meta=m, w=B(m), h=B(m + 1), tiles=P(m + 4), coll=P(m + 8), data=P(m + 12)))
    return out
def entities(r):
    e = P(r + 0x14); out = []
    while isp(e) and H(e) != 0x7FFF and len(out) < 200:
        x, y, uid, t, st, b8, a, b = struct.unpack_from('<hhBBBBHH', rom, e & 0x1FFFFFF); out.append((x, y, uid, t, st, b8, a, b)); e += 12
    return out
def doors(r):
    d = P(r + 0x18); out = []
    while isp(d) and isp(P(d)) and len(out) < 40:
        out.append((P(d),) + struct.unpack_from('<bb', rom, (d + 4) & 0x1FFFFFF) + struct.unpack_from('<hhhhh', rom, (d + 6) & 0x1FFFFFF)); d += 16
    return out

RS = rooms()
SAVE = RS[6][15]                 # the save room st/2725.st stands in; its only door is on the left
def enter(a, q, pos=None, settle=100, st='2725'):
    """driver lines that leave Soma in room (a, q), at pos: out of the save room's door, whose destination is rewritten in the driver's memory first"""
    r = RS[a][q]; d = P(SAVE + 0x18); L = ['load %s/st/%s.st' % (W, st)]
    L += ['rpoke %08X %02X' % (d + k, r >> 8 * k & 255) for k in range(4)] + ['rpoke %08X 00' % (d + 12 + k) for k in range(4)] + ['run 105 L', 'run 110']
    if pos is None:
        es = [e for e in entities(r) if 8 < e[0] < layers(r)[0]['cw'] - 8 and e[1] > 40]
        es = [e for e in es if e[3] == 1] or [e for e in es if e[3] in (3, 4)] or es
        pos = es[len(es) // 2][:2] if es else (120, 100)
    for ad, v in ((0x02000524, pos[0]), (0x02000528, pos[1] - 8)): L += ['poke %08X %02X' % (ad + k, v >> 8 * (k - 2) & 255 if k > 1 else 0) for k in range(4)]
    return L + ['run %d' % settle]
