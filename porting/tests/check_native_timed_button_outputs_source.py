"""Inspect original timed-button instructions and source; never build or launch."""
from pathlib import Path
import struct

ROOT = Path(__file__).resolve().parents[2]
b = Path('C:/ReverseEngineering/L4D2/Server/Binary/server.so').read_bytes()
s = (ROOT / 'game/server/terror/FuncButtonTimed.cpp').read_text()
h = (ROOT / 'game/server/terror/FuncButtonTimed.h').read_text()

def call(at, target):
    assert b[at] == 0xe8
    assert at + 5 + struct.unpack_from('<i', b, at + 1)[0] == target

for at, offset, name in ((0xf1a0c0, 0x5a8, 'OnUnpressed'),
                         (0xf1a100, 0x5c0, 'OnTimeUp')):
    typ, member, field, flags, external = struct.unpack_from('<5I', b, at)
    assert typ == 11 and field == offset and flags >> 16 & 0x10
    assert b[external:b.index(b'\0', external)].decode() == name

# CButtonTimed vtable: release, complete, enable, disable.
assert struct.unpack_from('<4I', b, 0xc583a8 + 0x330) == (
    0x6253e0, 0x624e20, 0x624f50, 0x625110)
# Completion: OnTimeUp(user, this, 0), then virtual release, then auto-disable.
assert b[0x624e5a:0x624e60] == bytes.fromhex('8d83c0050000')
assert b[0x624e60:0x624e64] == bytes.fromhex('894c2404')
assert b[0x624e6f:0x624e73] == bytes.fromhex('895c2408')
call(0x624e73, 0x62df10)
assert b[0x624e7d:0x624e83] == bytes.fromhex('ff9030030000')
assert b[0x624e83:0x624e8a] == bytes.fromhex('80bb9c05000000')
assert b[0x624e9d:0x624ea3] == bytes.fromhex('8b803c030000')
# Release resets the handle and passes a null activator, this as caller.
assert b[0x625433:0x625439] == bytes.fromhex('81c3a8050000')
assert b[0x625440:0x62544a] == bytes.fromhex('c783ecfeffffffffffff')
assert b[0x625452:0x62545e] == bytes.fromhex('89742408c744240400000000')
call(0x625461, 0x62df10)
# Completion is strictly after the deadline (JA), not at equality.
assert b[0x624ddc:0x624dde] == bytes.fromhex('7725')

cancel = s.split('void CFuncButtonTimed::Cancel()', 1)[1].split('void CFuncButtonTimed::Use(', 1)[0]
assert cancel.index('m_user = NULL') < cancel.index('m_unpressed.FireOutput( NULL, this )')
finish = s.split('void CFuncButtonTimed::UseThink()', 1)[1].split('void CFuncButtonTimed::InputEnable', 1)[0]
assert 'if ( IsUseComplete() )' in finish
assert 'virtual bool IsUseComplete() const { return gpGlobals->curtime > m_finish; }' in h
assert finish.index('m_timeUp.FireOutput( player, this )') < finish.index('CFuncButtonTimed::Cancel()') < finish.index('m_enabled = false')
assert 'DEFINE_OUTPUT( m_unpressed, "OnUnpressed" )' in s
assert 'm_unpressed.FireOutput( player, this )' not in s
print('PASS: original timed-button records, vtable, call contexts, strict deadline and completion/release/disable order. Full behavior and runtime unverified.')
