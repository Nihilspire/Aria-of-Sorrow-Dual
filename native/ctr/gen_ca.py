"""gen_ca.py - makes cacert.inc: the certificate roots RetroAchievements' host may be signed by (Cloudflare's partners and the other large ones), out of the system's list of roots (Mozilla's).
All 140 would take the 3DS seconds to read at each connection. Run it again when RA's host changes its issuer: python3 gen_ca.py /etc/ssl/certs/ca-certificates.crt cacert.inc"""
import re, sys
from cryptography import x509
from cryptography.hazmat.primitives.serialization import Encoding
WANT = r'^(ISRG Root X[12]|GTS Root R[1-4]|GlobalSign( Root CA| ECC Root CA.*)?|DigiCert Global Root (CA|G2|G3)|DigiCert TLS (RSA4096|ECC P384) Root G5|USERTrust (RSA|ECC) Certification Authority|' \
       r'Sectigo Public Server Authentication Root [RE]46|SSL\.com (TLS (RSA|ECC) Root CA 2022|Root Certification Authority (RSA|ECC))|Baltimore CyberTrust Root|Amazon Root CA [1-4])$'
out = []; names = []
for pem in re.findall(rb'-----BEGIN CERTIFICATE-----.*?-----END CERTIFICATE-----', open(sys.argv[1], 'rb').read(), re.S):
    c = x509.load_pem_x509_certificate(pem); cn = c.subject.get_attributes_for_oid(x509.NameOID.COMMON_NAME)
    if cn and re.match(WANT, cn[0].value): names.append(cn[0].value); out.append(c.public_bytes(Encoding.PEM).decode())
assert 'ISRG Root X1' in names and 'GTS Root R4' in names, names
with open(sys.argv[2], 'w', newline='\n') as f:
    f.write('/* made by gen_ca.py from Mozilla\'s list of roots: %s */\nstatic const char CACERT[] =\n' % ', '.join(sorted(names)))
    for l in ''.join(out).splitlines(): f.write('"%s\\n"\n' % l)
    f.write(';\n')
print(len(names), 'roots:', ', '.join(sorted(names)))
