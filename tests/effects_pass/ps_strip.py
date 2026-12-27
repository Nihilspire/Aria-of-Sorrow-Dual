"""Take the saved-up events out of every captured look (header word 18, how many)."""
import sys, os, json; sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from ps_lib import *
n = 0
for r in json.load(open(D + 'cap.json')):
    for g in r[2]:
        with open(g[0], 'r+b') as f:
            f.seek(72); k = int.from_bytes(f.read(4), 'little')
            if k: f.seek(72); f.write(bytes(4)); n += 1
print('stripped', n)
