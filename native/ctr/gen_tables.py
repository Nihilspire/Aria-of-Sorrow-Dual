#!/usr/bin/env python3
"""gen_tables.py aosgfx.js out.h - the small letters and the enemies' picture table for aosgfx.c, taken from the Android page's own aosgfx.js at build time, so there's one source."""
import re, sys
js = open(sys.argv[1], encoding='utf8').read()
o = ['/* written by gen_tables.py from assets/link/aosgfx.js */', 'typedef struct { uint8_t w, n; uint8_t rows[9]; } Glyph;      /* a row: bit 0 its left pixel */', 'static const Glyph GLYPH[128] = {']
body = js[js.index('var LETTERS = {'):js.index('// END LETTERS')]
n = 0
for m in re.finditer(r"'((?:\\.|[^'\\])|\\u0001)'\s*:\s*'([01|]+)'", body):
    k = m.group(1)
    c = 1 if k == '\\u0001' else ord(k[-1])
    rows = m.group(2).split('|')
    assert len(rows) <= 9 and all(len(r) == len(rows[0]) for r in rows), k
    o.append('  [%d] = { %d, %d, { %s } },' % (c, len(rows[0]), len(rows), ', '.join(str(sum(1 << i for i, b in enumerate(r) if b == '1')) for r in rows)))
    n += 1
assert n == len(re.findall(r"'[01]+\|", body)) and n > 80, n
o.append('};')
foes = js[js.index('var FOES = ['):]
foes = foes[:foes.index(']];') + 2]
rows = re.findall(r'\[(0x[0-9A-F]+),(0x[0-9A-F]+),(0x[0-9A-F]+),(\d+),(\d+),(\d+)\]', foes)
assert len(rows) == 113, len(rows)
o.append('static const struct { uint32_t tiles, sprite, pal; uint8_t row, frame, one; } FOES[113] = {')
o += ['  { %s, %s, %s, %s, %s, %s },' % r for r in rows]
o.append('};')
open(sys.argv[2], 'w').write('\n'.join(o) + '\n')
