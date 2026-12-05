#!/usr/bin/env python3
"""Independent signer (same format as the License Maker app).
usage: make_license.py PRIVATE.key PRODUCT "Name" email XXXX-XXXX-XXXX-XXXX [out.moonlicense]"""
import sys, hashlib, datetime, re
key, product, name, email, machine = sys.argv[1:6]
kv = dict(l.strip().split('=', 1) for l in open(key) if re.match(r'^[dn]=', l.strip()))
d, n = int(kv['d'], 16), int(kv['n'], 16)
machine = re.sub('[^23456789ABCDEFGHJKLMNPQRSTUVWXYZ]', '', machine.upper())
machine = '-'.join(machine[i:i+4] for i in range(0, 16, 4))
issued = datetime.date.today().isoformat()
payload = f"MOONLIC1\nproduct={product}\nname={name}\nemail={email}\nmachine={machine}\nissued={issued}\n"
nb = (n.bit_length() + 7) // 8
tail = '00' + '4d414531' + hashlib.sha256(payload.encode()).hexdigest()
em = int('0001' + 'ff' * (nb - 2 - len(tail) // 2) + tail, 16)
sig = format(pow(em, d, n), 'x')
text = f"MOON AUDIO ENGINEERING LICENSE\nproduct={product}\nname={name}\nemail={email}\nmachine={machine}\nissued={issued}\nsig={sig}\n"
out = sys.argv[6] if len(sys.argv) > 6 else f"{product}_{name.replace(' ', '_')}.moonlicense"
open(out, 'w').write(text); print(out)
