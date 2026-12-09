"""Retail OutAnger instructions and float32 boundaries; no compilation."""
from pathlib import Path
import struct

ROOT = Path(__file__).resolve().parents[2]
b = Path('C:/ReverseEngineering/L4D2/Server/Binary/server.so').read_bytes()
s = (ROOT / 'game/server/terror/DirectorQuery.cpp').read_text()

def f(value):
    return struct.unpack('<f', struct.pack('<f', value))[0]

# Original datamap: HowAngry points to this actual implementation.
assert struct.unpack_from('<I', b, 0xf4e860 + 24)[0] == 0x861ff0
assert struct.unpack_from('<f', b, 0xcd2814)[0] == f(1 / 99)
assert struct.unpack_from('<f', b, 0xbea9c8)[0] == 50.0
assert struct.unpack_from('<f', b, 0xcd2818)[0] == f(1 / 49)
assert struct.unpack_from('<f', b, 0xbfe284)[0] == f(.0025)
# Separate multiply, clamp, multiply and truncation in the noise branch.
assert b[0x862185:0x86218d] == bytes.fromhex('f30f59051428cd00')
assert b[0x86218d:0x86219d] == bytes.fromhex('f30f5d05acb0be00f30f5f05ecbdbe00')
assert b[0x86219d:0x8621a9] == bytes.fromhex('f30f5905c8a9be00f30f2cf8')
# Endpoint conversion precedes subtraction; multiply by reciprocal before anger.
assert b[0x8621bf:0x8621d3] == bytes.fromhex('f30f58cbf30f5cc2f30f59051828cd00f30f59c1')
# OutAnger uses FIELD_INTEGER=5, input activator and self caller, zero delay.
assert b[0x862027:0x86202f] == bytes.fromhex('c744240405000000')
assert b[0x86205e:0x862066] == bytes.fromhex('8974240c897c2408')
assert b[0x862069:0x862071] == bytes.fromhex('c744241000000000')

noise = [int(f(min(1., max(0., f(f(roll - 1) * f(1 / 99)))) * 50))
         for roll in range(1, 101)]
assert noise[0] == 0 and noise[-1] == 50
assert all(a <= c for a, c in zip(noise, noise[1:]))
assert int(f(f(99) * f(50 / 99))) == 49  # old expression's regression
old = f(f(-20) + f(f(21) * f(f(28) / 49)))
native = f(f(f(f(21) * f(1 / 49)) * f(28)) + f(-20))
assert int(old) == -7 and int(native) == -8
assert 'health * 0.0025f' in s
assert '( 50.0f / 99.0f )' not in s
assert 'clamp( ( random - 1 ) * ( 1.0f / 99.0f ), 0.0f, 1.0f ) * 50.0f' in s
assert '( (float)m_maxAnger - (float)m_minAnger ) * ( 1.0f / 49.0f ) *' in s
assert 'm_outAnger.Set( result, data.pActivator, this )' in s
print('PASS: retail query datamap/payload contexts, float32 noise endpoint 100->50 and negative-remap boundary. Compiler float mode, roster and runtime parity remain unverified.')
