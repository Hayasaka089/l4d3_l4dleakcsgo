"""Audit shipped NUC Director calls using this checkout's public-domain ICE tables.
Does not execute scripts or overwrite game content. Requires the source checkout.
"""
from pathlib import Path
import hashlib
import json
import re
import struct

ROOT = Path(__file__).resolve().parents[2]
SOURCE = (ROOT / 'mathlib/IceKey.cpp').read_text(encoding='cp1252')

def constants(name):
    body = re.search(r'\b' + name + r'\s*\[[^;]+?=\s*\{(.*?)\};', SOURCE, re.S).group(1)
    return [int(v, 0) for v in re.findall(r'0x[0-9a-fA-F]+|\d+', body)]

def multiply(a, b, modulus):
    result = 0
    while b:
        if b & 1:
            result ^= a
        a <<= 1
        b >>= 1
        if a >= 256:
            a ^= modulus
    return result

def power7(value, modulus):
    square = multiply(value, value, modulus)
    cube = multiply(value, square, modulus)
    return multiply(value, multiply(cube, cube, modulus), modulus)

MOD, XOR, PERM = constants('ice_smod'), constants('ice_sxor'), constants('ice_pbox')
BOXES = [[0] * 1024 for _ in range(4)]
for index in range(1024):
    col, row = (index >> 1) & 255, (index & 1) | ((index & 512) >> 8)
    for box in range(4):
        value = power7(col ^ XOR[box * 4 + row], MOD[box * 4 + row]) << (24 - box * 8)
        BOXES[box][index] = sum(PERM[bit] for bit in range(32) if value & (1 << bit))

def schedule(key):
    words = list(reversed(struct.unpack('>4H', key)))
    rounds = []
    for rotation in constants('ice_keyrot')[:8]:
        subkey = [0, 0, 0]
        for j in range(15):
            for k in range(4):
                slot = (rotation + k) & 3
                bit = words[slot] & 1
                subkey[j % 3] = (subkey[j % 3] << 1) | bit
                words[slot] = (words[slot] >> 1) | ((bit ^ 1) << 15)
        rounds.append(subkey)
    return rounds

KEYS = schedule(b'SDhfi878')

def round_function(value, key):
    left = ((value >> 16) & 1023) | (((value >> 14) | (value << 18)) & 0xffc00)
    right = (value & 1023) | ((value << 2) & 0xffc00)
    salt = key[2] & (left ^ right)
    a, b = (salt ^ left) ^ key[0], (salt ^ right) ^ key[1]
    return BOXES[0][a >> 10] | BOXES[1][a & 1023] | BOXES[2][b >> 10] | BOXES[3][b & 1023]

def decode(data):
    output = bytearray(data)
    for offset in range(0, len(data) - 7, 8):
        left, right = struct.unpack_from('>2I', data, offset)
        for i in range(7, 0, -2):
            left ^= round_function(right, KEYS[i])
            right ^= round_function(left, KEYS[i - 1])
        struct.pack_into('>2I', output, offset, right, left)
    return bytes(output)

if __name__ == '__main__':
    scripts = ROOT.parent / 'game/left4dead3/scripts/vscripts'
    rows = []
    for path in sorted(scripts.rglob('*.nuc')):
        raw = path.read_bytes()
        plain = decode(raw).rstrip(b'\0')
        printable = sum(c in (9, 10, 13) or 32 <= c < 127 for c in plain) / max(1, len(plain))
        text = plain.decode('utf-8', errors='replace')
        rows.append({'file': path.relative_to(scripts).as_posix(), 'sha256': hashlib.sha256(raw).hexdigest(),
                     'text_ratio': round(printable, 4), 'director_calls': sorted(set(re.findall(r'\bDirector\.([A-Za-z_]\w*)\s*\(', text)))})
    bindings = (ROOT / 'game/server/terror/Director.cpp').read_text(encoding='cp1252').split('END_SCRIPTDESC()')[0]
    exposed = set(re.findall(r'DEFINE_SCRIPTFUNC\(\s*(\w+)', bindings))
    exposed.update(re.findall(r'DEFINE_SCRIPTFUNC_NAMED\([^,]+,\s*"([^"]+)"', bindings))
    calls = {call for row in rows for call in row['director_calls']}
    missing = sorted(calls - exposed)
    report = {'note': 'Static ICE decode and call inventory; does not prove compilation, execution, or API behavior.',
              'missing_director_bindings': missing, 'scripts': rows}
    print('Missing Director bindings:', missing)
    (ROOT / 'porting/nuc_director_calls.json').write_text(json.dumps(report, indent=2) + '\n')
    print('Scripts decoded:', len(rows))
    print('Below 90 percent ASCII:', sum(row['text_ratio'] < .9 for row in rows))
    print('Director calls:', sorted({call for row in rows for call in row['director_calls']}))
