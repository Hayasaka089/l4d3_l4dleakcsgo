"""Check actual retail team selection and ConVar provenance, not a guessed shove distance."""
from pathlib import Path
import struct
ROOT = Path(__file__).resolve().parents[2]
b = Path('C:/ReverseEngineering/L4D2/Server/Binary/server.so').read_bytes()
def u32(a): return struct.unpack_from('<I', b, a)[0]
def string(a): return b[a:b.index(b'\0', a)].decode('ascii')
# Constructor links name -> ConVar object. At runtime +0x1c is its parent.
assert string(u32(0x3b8659)) == 'z_tank_max_stagger_distance'
assert u32(0x3b8660) == 0x1009ac0
assert string(u32(0x3b8149)) == 'survivor_max_tongue_stagger_distance'
assert u32(0x3b8150) == 0x100a120
# Native StartStagger checks team==3, then selects those parents.
assert b[0x99eb94:0x99eb9d] == bytes.fromhex('83f8030f846c020000')
assert b[0x99ec05:0x99ec0a] == bytes.fromhex('a13ca10001')
assert b[0x99ee71:0x99ee76] == bytes.fromhex('a1dc9a0001')
s = (ROOT / 'game/server/terror/TerrorPlayer.cpp').read_bytes().decode('latin1')
cap = s.split('m_staggerDist = MAX( 0.0f, IsZombie()', 1)[1].split('Vector facing', 1)[0]
assert 'GetZombieClass()' not in cap
assert 'z_tank_max_stagger_distance.GetFloat()' in cap
assert 'survivor_max_tongue_stagger_distance.GetFloat()' in cap
print('PASS: retail team-based stagger cap and ConVar identity. Actual displacement still depends on animation, speed, duration and collision; full shove parity is not established.')
