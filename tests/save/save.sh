#!/bin/bash
# save.sh FILES... - Import save's reader on real .sps / .sav files, then each one booted: the game must load it from its file screen.
HERE=$(cd "$(dirname "$0")" && pwd); ROOT=$(cd "$HERE/../.." && pwd); O=$(mktemp -d); trap 'rm -rf "$O"' EXIT
python3 - "$ROOT" "$O" <<'P'
import sys
s=open(sys.argv[1]+'/app/src/com/jack/aosdual/MainActivity.java',encoding='utf-8').read(); a=s.index('    static byte[] cartSave('); b=s.index('    void saveIo(')
open(sys.argv[2]+'/SaveTest.java','w').write(open(sys.argv[1]+'/tests/save/SaveTest.java').read().replace('// METHODS',s[a:b]))
P
javac -d "$O" "$O/SaveTest.java" && java -Dout="$O" -cp "$O" SaveTest "$@" || exit 1
cd "$ROOT/tests" && python3 - "$O" <<'P'
import am, glob, sys
from concurrent.futures import ThreadPoolExecutor
def boot(f):
    for way in ([], ['tap R', 'run 30'], ['tap R', 'run 30'] * 2):               # the first slot, or the next one with a game in it
        o = am.run(['run 1100', 'tap T', 'run 120', 'tap T', 'run 120', 'tap A', 'run 150'] + way + ['tap A', 'run 150'] * 4 + ['peek 02000010 1', 'peek 0200009E 2', 'peek 0201327A 2'], sav=f)
        if '02000010: 04' in o: break
    return f.split('/')[-1], ' | '.join(l for l in o.splitlines() if l.startswith('0200') or l.startswith('0201'))
with ThreadPoolExecutor(4) as ex:
    r = list(ex.map(boot, sorted(glob.glob(sys.argv[1] + '/*.sav'))))
for x in r: print(*x)
n = sum('02000010: 04' in x[1] for x in r); print('in play from', n, 'of', len(r)); sys.exit(n != len(r))
P
