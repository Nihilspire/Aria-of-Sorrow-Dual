#!/bin/bash
# ra.sh [plain|big|tls|badtls|offline]: RetroAchievements on the 3DS build, in Azahar, against the stand-in server of tests/ra (tests/ra/jvm/mockserver.py) on this computer. Never RA's own server.
#   plain    log in, the set, unlocks and their cards, the pages, progress beside a state, log out; every request looked at (big: with 160 made-up achievements, for what a frame costs)
#   tls      the same over HTTPS with a certificate made here, whose root the test build is given; badtls: without that root: the login must be refused and nothing sent
#   offline  no server at all: the game goes on
# Output in ~/aos-work/ctr/ra/KIND. Pictures hold game art: they stay there.
KIND=${1:-plain}; R=$(cd "$(dirname "$0")/../.." && pwd); O=$HOME/aos-work/ctr/ra/$KIND; rm -rf "$O"; mkdir -p "$O/mock" "$O/work"; cp "$R"/tests/ra/mock/*.json "$O/mock/"
python3 - "$O/mock" "$KIND" <<'P'
import glob, json, os, random, sys
d, kind = sys.argv[1:]
f = glob.glob(d + '/achievementsets_e*.json')[0]; j = json.load(open(f, encoding='utf8')); s = j['Sets'][0]; A = s['Achievements']
A.append({'ID': 900010, 'Title': 'Five seconds in the castle', 'Description': 'Be in play for 300 frames, by the state at 0x02000010', 'Flags': 3, 'Points': 5, 'MemAddr': '0xH008010=4.300.', 'Author': 'mock', 'BadgeName': '90010', 'Created': 1, 'Modified': 1, 'Rarity': 62.5})
if kind == 'big':                                       # shaped as real sets are: a few dozen conditions each over the game's own addresses, with deltas, hit counts and pointers
    r = random.Random(7)
    for i in range(160):
        a = [0x8000 + r.randrange(0x40000) for _ in range(24)]; c = '_'.join('%s0xH%06x%s%s0xH%06x' % (r.choice(['', '', 'R:', 'N:', 'P:']), x, r.choice(['=', '!=', '<']), r.choice(['', 'd']), y) for x, y in zip(a[::2], a[1::2])) + '_I:0xX%06x_0xH000010=%d.%d.' % (0x8000 + r.randrange(0x1000) * 4, i, 5 + i)
        A.append({'ID': 910000 + i, 'Title': 'Made up number %d' % i, 'Description': 'One of many, to see what a frame costs with a long list, and how it reads', 'Flags': 3, 'Points': 5 + i % 20, 'MemAddr': '0=1_' + c, 'Author': 'mock', 'BadgeName': '%05d' % (90100 + i), 'Created': 1, 'Modified': 1, 'Rarity': 12.5})
json.dump(j, open(f, 'w', encoding='utf8'))
P
SCHEME=http; EXTRA=; RAHOST=127.0.0.1
if [ "$KIND" = tls ] || [ "$KIND" = badtls ]; then
  SCHEME=https; RAHOST=localhost; cd "$O"        # dated a day back: the 3DS's clock is local time
  python3 - <<'P'
import datetime as D
from cryptography import x509
from cryptography.x509.oid import NameOID
from cryptography.hazmat.primitives import hashes, serialization as S
from cryptography.hazmat.primitives.asymmetric import ec, rsa
now = D.datetime.now(D.timezone.utc); nm = lambda n: x509.Name([x509.NameAttribute(NameOID.COMMON_NAME, n)]); ck = rsa.generate_private_key(65537, 2048); sk = ec.generate_private_key(ec.SECP256R1())
def cert(sub, key, ext): return x509.CertificateBuilder().subject_name(nm(sub)).issuer_name(nm('aos test root')).public_key(key.public_key()).serial_number(x509.random_serial_number()).not_valid_before(now - D.timedelta(days=1)).not_valid_after(now + D.timedelta(days=30)).add_extension(ext, critical=True).sign(ck, hashes.SHA256())
open('ca.pem', 'wb').write(cert('aos test root', ck, x509.BasicConstraints(True, None)).public_bytes(S.Encoding.PEM)); open('srv.pem', 'wb').write(cert('localhost', sk, x509.SubjectAlternativeName([x509.DNSName('localhost')])).public_bytes(S.Encoding.PEM))
open('srv.key', 'wb').write(sk.private_bytes(S.Encoding.PEM, S.PrivateFormat.PKCS8, S.NoEncryption()))
P
  [ "$KIND" = tls ] && { { echo '#define TEST_RA_ROOT \'; sed 's/.*/"&\\n" \\/' ca.pem; echo; } > "$O/test_root.h"; EXTRA="-DTEST_RA_ROOT_H -I$O"; }
fi
if [ "$KIND" != offline ]; then
  if [ $SCHEME = https ]; then python3 - "$R/tests/ra/jvm/mockserver.py" "$O" <<'P' >/dev/null 2>"$O/server.err" &
import ssl, sys, http.server
src, o = sys.argv[1:]; sys.argv = [src, o + '/mock', o + '/work', o + '/port']; T = http.server.ThreadingHTTPServer
class S(T):
    def __init__(self, *a): super().__init__(*a); c = ssl.SSLContext(ssl.PROTOCOL_TLS_SERVER); c.load_cert_chain(o + '/srv.pem', o + '/srv.key'); self.socket = c.wrap_socket(self.socket, server_side=True, do_handshake_on_connect=False)
http.server.ThreadingHTTPServer = S
exec(compile(open(src, encoding='utf8').read(), src, 'exec'))
P
  else python3 -I "$R/tests/ra/jvm/mockserver.py" "$O/mock" "$O/work" "$O/port" >/dev/null 2>"$O/server.err" & fi
  SP=$!; for i in $(seq 40); do [ -s "$O/port" ] && break; sleep 0.1; done; PORT=$(cat "$O/port"); else PORT=9; fi
# start: turn it on, log in (act 10: 1 log in, 2 out, 3 off, 4 on)
cat > "$O/script.h" <<E
#define TEST_STATE "sdmc:/3ds/aos-dual/x.st"
#define TEST_QUIT ${QUIT:-2400}
#define TEST_SCRIPT { 4, 1, 0, -1, 0, 10, 4 }, { 6, 1, 0, -1, 0, 10, 1 }, { 300, 1, 0, -1, 0, 1, 1 }, { 420, 60, KEY_DLEFT, -1, 0, 0, 0 }, { 560, 1, 0, -1, 0, 1, 2 }, { 700, 1, 0, -1, 0, 3, 2 }, { 760, 1, 0, -1, 0, 4, 2 }, \\
  { 900, 3, KEY_ZR, -1, 0, 0, 0 }, { 930, 1, 0, -1, 0, 1, 3 }, { 940, 2, KEY_DDOWN, -1, 0, 0, 0 }, { 960, 2, KEY_DDOWN, -1, 0, 0, 0 }, { 980, 2, KEY_A, -1, 0, 0, 0 }, { 1100, 1, 0, -1, 0, 1, 4 }, \\
  { 1110, 2, KEY_DDOWN, -1, 0, 0, 0 }, { 1130, 2, KEY_DDOWN, -1, 0, 0, 0 }, { 1150, 2, KEY_DDOWN, -1, 0, 0, 0 }, { 1240, 1, 0, -1, 0, 1, 5 }, { 1250, 2, KEY_B, -1, 0, 0, 0 }, \\
  { 1270, 2, KEY_DDOWN, -1, 0, 0, 0 }, { 1290, 2, KEY_A, -1, 0, 0, 0 }, { 1310, 2, KEY_DUP, -1, 0, 0, 0 }, { 1330, 2, KEY_DUP, -1, 0, 0, 0 }, { 1350, 2, KEY_A, -1, 0, 0, 0 }, { 1400, 1, 0, -1, 0, 1, 6 }, \\
  { 1500, 2, KEY_START, -1, 0, 0, 0 }, { 2200, 1, 0, -1, 0, 10, 2 }, { 2300, 1, 0, -1, 0, 1, 7 }
E
CTR_EXTRA="-DTEST_RA_HOST='\"$SCHEME://${RAHOST}:$PORT\"' $EXTRA" bash "$R/tests/ctr/build_test.sh" "$O/script.h" "$O/t" || { kill $SP; exit 1; }
cp "${STATE:-$HOME/aos-work/ctr/heavy/0_3.st}" "$O/x.st"
AZHOME=$O/az DISP=${DISP:-121} EXTRA_FILES="$O/x.st" LOGLINES=60 LS=1 bash "$R/tests/ctr/azahar_run.sh" "$O/t/aosdual3ds.3dsx" "$O/out" "e:${SECS:-110}" > "$O/run.txt" 2>&1
[ -n "$SP" ] && kill $SP
SD=$O/az/data/azahar-emu/sdmc/3ds/aos-dual; cat "$O/run.txt" | cut -c1-260
python3 - "$O" "$SD" "$KIND" <<'P'
import json, os, sys
o, sd, kind = sys.argv[1:]; q = [json.loads(l) for l in open(o + '/work/requests.log')] if os.path.exists(o + '/work/requests.log') else []; bad = []
def want(c, what): print('ok  ' if c else 'BAD ', what); c or bad.append(what)
r = [x.get('r') or x.get('get') for x in q]; print('requests:', ' '.join(r)); log = open(sd + '/aos-3ds.log', errors='replace').read(); un = open(o + '/run.txt').read()
want('no unmapped memory accesses' in un, 'no unmapped memory accesses'); want('closed' in log, 'the app went on and closed by itself')
if kind in ('plain', 'big', 'tls'):
    want(all(x['ua'].startswith('AosDual/') and 'Nintendo 3DS' in x['ua'] and 'rcheevos/' in x['ua'] for x in q), 'its own name on every request: ' + (q[0]['ua'] if q else ''))
    want(r[:1] == ['login2'], 'the login first'); want(any('achievementsets' == x for x in r) and 'startsession' in r, 'the set and its session')
    aw = [x['form'] for x in q if x.get('r') == 'awardachievement']; want(aw and all(f.get('h') == '0' for f in aw), 'unlocks sent, all softcore: %s' % [f.get('a') for f in aw])
    want(any(x.startswith('/Badge/') for x in r), 'badges fetched')
    cfg = open(sd + '/ra.cfg', 'rb').read(); want(b'mocktoken' not in cfg, 'the token is gone after logging out')
    want(os.path.exists(sd + '/slot2.st.ra'), 'progress beside the state')
if kind == 'badtls': want(not q, 'nothing reached a server with an unknown certificate'); want('SSL' in log or 'certificate' in log.lower(), 'and the log says why')
every = [f for f in os.listdir(sd) if os.path.isfile(sd + '/' + f)]; want(not any(b'not-a-password' in open(sd + '/' + f, 'rb').read() for f in every), 'the password is in no file on the card')
print('RESULT', 'PASS' if not bad else 'FAIL: ' + '; '.join(bad)); sys.exit(bool(bad))
P
