"""ps_ramp.py - ramp.npy: every grey through the LCD grid alone, by the app's own code. ps_run.py's "grid" numbers come from it, so make it again after any change to the grid."""
import sys, os, re
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from ps_lib import *
if __name__ == '__main__':
    magic = int(re.search(r'MAGIC = (0x\w+)', open(LD.SRC + 'LookRenderer.java', encoding='utf-8').read()).group(1), 16); f = D + 'ramp.look'
    h = np.zeros(128, '<i4'); h[[0, 1, 15]] = magic, 256, 512 + 256 * 640; a = np.full((160, 256, 4), 255, np.uint8); a[..., :3] = np.arange(256)[:, None]      # a column for each grey
    open(f, 'wb').write(h.tobytes() + a.tobytes()); o = build('ramp'); r = draw(o, [f], ('lcd',), 0, 0, 4)[f][1][20:140].mean(0); os.remove(f); shutil.rmtree(o)
    np.save(D + 'ramp.npy', r); print('ramp.npy: 32, 64, 128, 192, 224 come out as', *r[[32, 64, 128, 192, 224]].mean(1).round(1))
