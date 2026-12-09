"""Check L4D2 ELF map input records and their corresponding port handlers."""
from pathlib import Path
import re
import struct

ROOT = Path(__file__).resolve().parents[2]
SERVER = Path('C:/ReverseEngineering/L4D2/Server/Binary/server.so')
b = SERVER.read_bytes()


def cstr(at):
    return b[at:b.index(b'\0', at)].decode('ascii')


def input_record(at, field_type, name, target):
    typ, member, offset, flags, external, ops, func = struct.unpack_from('<7I', b, at)
    assert (typ, offset, flags, ops, func) == (field_type, 0, 0x80001, 0, target)
    assert cstr(member) == 'Input' + name and cstr(external) == name


def branch(at, opcode, target):
    assert b[at] == opcode
    assert at + 5 + struct.unpack_from('<i', b, at + 1)[0] == target


input_record(0xf2bec0, 2, 'TeleportToTarget', 0x6b13e0)
input_record(0xf2bf00, 1, 'ResetPosition', 0x6b0c20)
input_record(0xf19a80, 0, 'SnapToStartPos', 0x623a20)

# Target lookup, null-target early return, and origin setter with triggers false.
branch(0x6b1435, 0xe8, 0x66c780)
assert b[0x6b143a:0x6b1442] == bytes.fromhex('85c00f84c8000000')
assert b[0x6b1454:0x6b145c] == bytes.fromhex('c744240800000000')
branch(0x6b1463, 0xe8, 0xb1cc60)
assert b[0x6b1470:0x6b147a] == bytes.fromhex('c783d404000000000000')
# Reset stores the supplied fraction; no movement/sound call is made.
assert b[0x6b0c50:0x6b0c58] == bytes.fromhex('f30f1180d4040000')
assert b[0x6b0cfc:0x6b0d04] == bytes.fromhex('f30f1190a0040000')
# Snap clears the stop-at-start flag, calls SetTargetSpeed(0), then SetLocalAngles.
assert b[0x623a2a:0x623a31] == bytes.fromhex('c6837804000000')
assert b[0x623a34:0x623a3c] == bytes.fromhex('c744240400000000')
branch(0x623a3c, 0xe8, 0x6234f0)
branch(0x623a52, 0xe9, 0x5f2f40)

# Rotating button inherits CBaseButton's datamap; momentary button owns its own.
assert struct.unpack_from('<I', b, 0xc57648 + 0x30)[0] == 0x6243b0
assert struct.unpack_from('<I', b, 0xc57d08 + 0x30)[0] == 0x6243b0
assert struct.unpack_from('<I', b, 0xc58068 + 0x30)[0] == 0x624530
assert b[0x6243b1:0x6243b6] == bytes.fromhex('b854b0f100')
assert b[0x624531:0x624536] == bytes.fromhex('b81cb0f100')
input_record(0xf1a740, 0, 'Enable', 0x624560)
input_record(0xf1a780, 0, 'Disable', 0x624580)
for at in range(0xf1a8c0, 0xf1b000, 0x40):
    external = struct.unpack_from('<I', b, at + 16)[0]
    assert not external or cstr(external) not in ('Enable', 'Disable')


def source(file):
    return (ROOT / 'game/server' / file).read_text(encoding='latin-1')


def body(text, name):
    return re.search(r'void ' + re.escape(name) + r'\([^\n]*\)\s*\{(.*?)\n\}', text, re.S)[1]


linear = source('func_movelinear.cpp')
rotating = source('bmodels.cpp')
for text, kind, name in ((linear, 'STRING', 'TeleportToTarget'),
                         (linear, 'FLOAT', 'ResetPosition'),
                         (rotating, 'VOID', 'SnapToStartPos')):
    assert f'DEFINE_INPUTFUNC( FIELD_{kind}, "{name}", Input{name} )' in text

reset = body(linear, 'CFuncMoveLinear::ResetPosition')
assert 'm_flStartPosition = flPosition;' in reset
assert 'm_vecPosition1 = GetLocalOrigin() - (m_vecMoveDir * m_flMoveDistance * m_flStartPosition);' in reset
assert 'm_vecPosition2 = m_vecPosition1 + (m_vecMoveDir * m_flMoveDistance);' in reset
assert 'm_vecFinalDest = GetLocalOrigin();' in reset
assert 'ResetPosition( inputdata.value.Float() );' in body(linear, 'CFuncMoveLinear::InputResetPosition')
teleport = body(linear, 'CFuncMoveLinear::InputTeleportToTarget')
assert 'gEntList.FindEntityByName( NULL, inputdata.value.String() )' in teleport
assert teleport.index('if ( !pTarget )') < teleport.index('return;') < teleport.index('UTIL_SetOrigin( this, pTarget->GetAbsOrigin(), false );') < teleport.index('ResetPosition( 0.0f );')
snap = body(rotating, 'CFuncRotating::InputSnapToStartPos')
assert snap.index('m_bStopAtStartPos = false;') < snap.index('SetTargetSpeed( 0 );') < snap.index('SetLocalAngles( m_angStart );')
print('PASS: native moving-brush inputs, rotating-button datamap ownership and corresponding source. Runtime unverified.')
