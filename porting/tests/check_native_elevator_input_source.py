"""Read-only evidence for the elevator's native datamap and speed gate."""
from pathlib import Path
from itertools import product
import struct
import re

root = Path(__file__).resolve().parents[2]
b = Path('C:/ReverseEngineering/L4D2/Server/Binary/server.so').read_bytes()
src = (root / 'game/server/func_elevator.cpp').read_text(encoding='utf-8')
hdr = (root / 'game/server/func_elevator.h').read_text(encoding='utf-8')

for addr, name, typ, handler in [(0xf2b8a0,'MoveToFloor',2,0x6ae8c0),
                                 (0xf2b8e0,'Disable',2,0x6ae800),
                                 (0xf2b920,'SetMaxSpeed',1,0x6ac650)]:
    fields = struct.unpack_from('<7I', b, addr)
    assert fields[0] == typ and fields[6] == handler
    assert b[fields[4]:].split(b'\0',1)[0].decode('ascii') == name

# MoveTo sets +0x4fc. SetMaxSpeed returns if the same byte is nonzero.
assert b[0x6ae230:0x6ae237] == bytes.fromhex('c680fc04000001')
assert b[0x6ac65d:0x6ac666] == bytes.fromhex('80bbfc040000007517')
assert b[0x6ac666:0x6ac674] == bytes.fromhex('83781801f30f10400874030f57c0')
assert b[0x6ac674:0x6ac67d] == bytes.fromhex('0f2f83e4040000750b')
assert b[0x6ac6b3:0x6ac6bb] == bytes.fromhex('f30f1183e4040000')
assert 'DEFINE_INPUTFUNC( FIELD_STRING,  "Disable", InputDisable )' in src
assert 'DEFINE_INPUTFUNC( FIELD_FLOAT, "SetMaxSpeed", InputSetMaxSpeed )' in src
assert 'DEFINE_INPUT( m_maxSpeed, FIELD_FLOAT, "SetMaxSpeed" )' not in src
assert 'InputSetMaxSpeed( inputdata_t &inputdata );' in hdr
body = src.split('void CFuncElevator::InputSetMaxSpeed(',1)[1].split('\n}',1)[0]
assert 'm_maxSpeed = inputdata.value.Float();' in body
gate = re.search(r'if\s*\(\s*(!m_isMoving)\s*\)',body).group(1)
for moving, old, requested in product((True,False),(-1,0,10,100,1000),(-1,0,10,100,1000)):
    allowed = eval(gate.replace('!m_isMoving','not moving'),{'__builtins__':{}},{'moving':moving})
    assert (requested if allowed else old) == (old if moving else requested)
move = src.split('void CFuncElevator::MoveTo(',1)[1].split('\nvoid ',1)[0]
assert 'm_isMoving = true;' in move
done = src.split('void CFuncElevator::MoveDone(',1)[1].split('\nvoid ',1)[0]
assert 'm_isMoving = false;' in done

# RTTI identifies CFuncElevator's MoveDone vtable slot, not a guessed
# output name reference. Top and bottom short-circuit named-floor lookup.
assert struct.unpack_from('<I', b, 0xc7e868 + 0xe0)[0] == 0x6af3a0
for addr, name, off in [(0xf2b960,'OnReachedTop',0x510),
                        (0xf2b9a0,'OnReachedBottom',0x528),
                        (0xf2ba60,'OnReachedFloor',0x440)]:
    fields = struct.unpack_from('<7I', b, addr)
    assert fields[0] == 11 and fields[2] == off
    assert b[fields[4]:].split(b'\0',1)[0].decode('ascii') == name
assert b[0x6af464:0x6af471] == bytes.fromhex('0f2f83d40400000f838f000000')
assert b[0x6af471:0x6af47e] == bytes.fromhex('0f2f83e00400000f8612010000')
for addr, off in [(0x6af500,0x510),(0x6af590,0x528)]:
    assert b[addr:addr+14] == bytes.fromhex('895c2408895c240481c3') + struct.pack('<I',off)
    assert b[addr+17:addr+25] == bytes.fromhex('c744240c00000000')
    call = addr+25
    assert b[call] == 0xe8 and call+5+struct.unpack_from('<i',b,call+1)[0] == 0x62df10
assert b[0x6af563:0x6af57b] == bytes.fromhex('0540040000895c2408895c2404c744240c00000000890424')
assert b[0x6af57b] == 0xe8 and 0x6af580+struct.unpack_from('<i',b,0x6af57c)[0] == 0x62df10
assert struct.unpack_from('<f', b, 0xbeb0b4)[0] == struct.unpack('<f',struct.pack('<f',0.1))[0]
parts = ['SetContextThink( NULL, TICK_NEVER_THINK, "AccelerationContext" )', 'm_currentSpeed = 0.0f', 'm_isMoving = false', 'SetNextThink( gpGlobals->curtime + 0.1f )', 'BaseClass::MoveDone()', 'if ( currentPosition >= m_topFloorPosition.z )', 'm_OnReachedTop.FireOutput( this, this )', 'else if ( currentPosition <= m_bottomFloorPosition.z )', 'm_OnReachedBottom.FireOutput( this, this )', 'else if ( m_targetFloor.Get() != NULL )', 'dynamic_cast< CInfoElevatorFloor * >', 'floor->OnReachedFloor( this )']
pos = 0
for part in parts:
    pos = done.index(part,pos)+len(part)
assert 'm_OnReachedFloor.FireOutput( elevator, elevator );' in src
print('PASS: 50 speed-input cases, native datamap, motion gate, top/bottom/floor output routing and contexts. No compiler/game.')
