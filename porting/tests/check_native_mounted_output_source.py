"""Read-only mounted output records, call sites and rotary transition policy."""
from pathlib import Path
import re
import struct

ROOT = Path(__file__).resolve().parents[2]
BINARY = Path('C:/ReverseEngineering/L4D2/Server/Binary/server.so').read_bytes()


def read(name):
    return (ROOT / name).read_bytes().decode('latin1').replace('\r\n', '\n')


def target(address):
    assert BINARY[address] == 0xe8
    return address + 5 + struct.unpack_from('<i', BINARY, address + 1)[0]


for record, name, offset in (
    (0xf0ef80, 'OnFireStart', 0x1630), (0xf0efc0, 'OnFireStop', 0x1648),
    (0xf0f1c0, 'OnFireStart', 0x1630), (0xf0f200, 'OnFireStop', 0x1648),
):
    typ, _, displacement, flags, external = struct.unpack_from('<5I', BINARY, record)
    assert typ == 11 and flags >> 16 & 0x10 and displacement == offset
    assert BINARY[external:BINARY.index(b'\0', external)].decode() == name
# Rotary output helpers: entity copied into both context arguments, delay0.
for address, offset in ((0x53b5a0, 0x1630), (0x53b5d0, 0x1648)):
    assert BINARY[address + 9:address + 25] == bytes.fromhex('c744240c000000008944240889442404')
    assert BINARY[address + 25] == 0x05
    assert struct.unpack_from('<I', BINARY, address + 26)[0] == offset
    assert target(address + 33) == 0x62df10
# Real production caller is UpdateBarrel, not the bullet FireThink function.
assert target(0x53bfd0) == 0x53b5a0
assert target(0x53bfab) == 0x53b5d0
assert BINARY[0x53bf60:0x53bf6b] == bytes.fromhex('0f2fc8f30f118310160000')
assert BINARY[0x53bf79:0x53bf7c] == bytes.fromhex('0f2fc3')
# .50cal retains its own start/stop helpers and invalid-operator stop path.
assert target(0x540578) == 0x53ebe0
assert target(0x5407d3) == 0x53ec80

base = read('game/server/terror/BaseMountedWeapon.cpp')
mini = read('game/server/terror/PropMinigun.cpp')
override = mini.split('void CPropMinigun::SetFiring(', 1)[1].split('// Returns', 1)[0]
assert 'm_firing = firing;' in override and 'FireOutput' not in override
assert 'virtual void SetFiring( bool firing );' in read('game/server/terror/BaseMountedWeapon.h')
assert 'void SetFiring( bool firing ) OVERRIDE;' in read('game/server/terror/PropMinigun.h')
spin = mini.split('bool CPropMinigun::UpdateSpinAndHeat(', 1)[1].split('void CPropMinigun::FireThink()', 1)[0]
assert 'm_OnFireStart.FireOutput( this, this )' in spin
assert 'm_OnFireStop.FireOutput( this, this )' in spin
assert 'const float previousSpin = m_spin;' in spin
# Evaluate the actual C++ branch predicates; no compiler or duplicated event
# state machine. Existing spin/heat simulation is outside this narrow audit.
predicates = re.findall(r'(?:if|else if)\s*\( ([^()\n]+) \)', spin)
changed, reaches, leaves = predicates[:3]


def evaluate(expr, previous, current, desired, full=15.0):
    for key, value in dict(previousSpin=previous, m_spin=current,
                           targetSpin=desired, speed=full).items():
        expr = re.sub(r'\b' + key + r'\b', str(value), expr)
    expr = re.sub(r'([0-9.]+)f\b', r'\1', expr)
    return eval(expr.replace('&&', ' and '), {'__builtins__': {}}, {})


for previous, current, desired, expected in (
    (0, 3, 15, None), (3, 0, 0, None), (12, 15, 15, 'start'),
    (15, 15, 15, None), (15, 14, 0, 'stop'), (14, 0, 0, None),
    (15, 15, 0, None), (14, 15, 15, 'start'),
):
    actual = None
    if evaluate(changed, previous, current, desired):
        if evaluate(reaches, previous, current, desired):
            actual = 'start'
        elif evaluate(leaves, previous, current, desired):
            actual = 'stop'
    assert actual == expected, (previous, current, desired, actual, expected)
assert 'if ( m_firing == firing )' in base
assert 'm_OnFireStart.FireOutput( this, this )' in base
assert 'm_OnFireStop.FireOutput( this, this )' in base
print('PASS: four original output records, rotary self/self contexts, native barrel-speed caller, eight production predicate cases and retained .50cal output route. Full simulation/runtime parity unverified.')
