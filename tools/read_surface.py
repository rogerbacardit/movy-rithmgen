"""Decode the pad/step LED state from Move's /stream-auto?v=2 capture (captures/stream.bin).
Prints palette index per pad (top row first) and the 16 steps. Usage: python3 tools/read_surface.py captures/stream.bin"""
import base64, json, sys
OFF = dict(noteLed=24, rgb=536, size=2232)
raw = open(sys.argv[1], 'rb').read().decode('utf-8', 'replace')
last = None
for blk in raw.split('\n\n'):
    if blk.startswith('event: surface'):
        for ln in blk.split('\n'):
            if ln.startswith('data:'):
                try: last = json.loads(ln[5:])
                except Exception: pass
if not last: sys.exit('no surface event in capture')
u = base64.b64decode(last['data'])
def led(n):
    o = OFF['rgb'] + n * 4
    rgb = tuple(u[o:o+3]) if u[o+3] else None
    return u[OFF['noteLed'] + n], rgb
print('PADS (top row first):')
for r in range(4):
    print('  ' + '  '.join('%3d' % led(68 + (3 - r) * 8 + c)[0] for c in range(8)))
print('PADS rgb override:')
for r in range(4):
    print('  ' + ' '.join(str(led(68 + (3 - r) * 8 + c)[1]) for c in range(8)))
print('STEPS: ' + ' '.join('%d' % led(16 + i)[0] for i in range(16)))
