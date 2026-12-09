"""Native OnHitByTank ownership/context/caller route; no build or game."""
from pathlib import Path
import struct

ROOT = Path(__file__).resolve().parents[2]
b = Path('C:/ReverseEngineering/L4D2/Server/Binary/server.so').read_bytes()
s = (ROOT / 'game/server/props.cpp').read_bytes().decode('latin1')
h = (ROOT / 'game/server/props.h').read_bytes().decode('latin1')
claw = (ROOT / 'game/shared/terror/claw.cpp').read_text()
native = Path('C:/ReverseEngineering/L4D2/Server/Exports/server.so_ALL_decompiled.cpp').read_text(errors='replace')

def call(at, target):
    assert b[at] == 0xe8
    assert at + 5 + struct.unpack_from('<i', b, at + 1)[0] == target

typ, member, offset, flags, external = struct.unpack_from('<5I', b, 0xf44820)
assert typ == 11 and flags >> 16 & 0x10 and offset == 0x1628
assert b[external:b.index(b'\0', external)] == b'OnHitByTank'
# Helper uses this/this, event this+1628, zero delay.
assert b[0x7e0df9:0x7e0e0e] == bytes.fromhex('c744240c0000000089442408894424040528160000')
call(0x7e0e11, 0x62df10)
# Actual Tank claw caller applies MultiDamage before the successful physics
# classification branch and event helper. Not a CBreakableProp damage output.
call(0x551fc3, 0x4b8250)
assert b[0x551fc8:0x551fcf] == bytes.fromhex('80bd2cffffff00')
assert b[0x55200d:0x552011] == bytes.fromhex('85c07479')
call(0x55201a, 0x7e0df0)
f = native.split('//===== FUN_0055eaa0 @', 1)[1].split('//=====', 1)[0]
assert '"prop_physics*"' in f and '"prop_car_alarm"' in f

physics = s.split('BEGIN_DATADESC( CPhysicsProp )', 1)[1].split('END_DATADESC()', 1)[0]
broken = s.split('BEGIN_DATADESC( CBreakableProp )', 1)[1].split('END_DATADESC()', 1)[0]
assert 'DEFINE_OUTPUT( m_OnHitByTank, "OnHitByTank" )' in physics
assert 'OnHitByTank' not in broken
assert h.index('class CPhysicsProp :') < h.index('COutputEvent m_OnHitByTank')
damage = s.split('int CBreakableProp::OnTakeDamage(', 1)[1].split('void CBreakableProp::', 1)[0]
assert 'OnHitByTank' not in damage
helper = s.split('void CPhysicsProp::OnHitByTank()', 1)[1].split('#endif', 1)[0]
assert 'm_OnHitByTank.FireOutput( this, this )' in helper
hit = claw.split('void CClaw::OnHit(', 1)[1].split('bool CClaw::CanBeSelected()', 1)[0]
assert hit.index('ApplyMultiDamage()') < hit.index('prop->OnHitByTank()')
assert 'const bool tankPhysicsProp = tank &&' in hit
assert 'tankPhysicsProp && damage >= 1.0f' in hit
assert 'FClassnameIs( tr.m_pEnt, "prop_physics*" )' in hit
assert 'FClassnameIs( tr.m_pEnt, "prop_car_alarm" )' in hit
assert 'dynamic_cast<CPhysicsProp *>' in hit
print('PASS: native physics-only output record, self/self helper and post-MultiDamage Tank-claw call route. Complete Tank force/damage policy and runtime remain unverified.')
