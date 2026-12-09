"""Original query warning records, latches and contexts; no engine execution."""
from pathlib import Path
import struct
ROOT = Path(__file__).resolve().parents[2]
b = Path('C:/ReverseEngineering/L4D2/Server/Binary/server.so').read_bytes()
s = (ROOT / 'game/server/terror/DirectorQuery.cpp').read_text()
def call(at, target):
    assert b[at] == 0xe8
    assert at + 5 + struct.unpack_from('<i', b, at + 1)[0] == target
for address, field, name in ((0xf4e8e0, 0x458, b'On20SecondsToMob'),
                             (0xf4e920, 0x470, b'On60SecondsToMob')):
    typ, _, offset, flags, external = struct.unpack_from('<5I', b, address)
    assert typ == 11 and offset == field and flags >> 16 & 0x10
    assert b[external:b.index(b'\0', external)] == name
assert struct.unpack_from('<f', b, 0xbebe08)[0] == 20
assert struct.unpack_from('<f', b, 0xbfb21c)[0] == 60
assert b[0x8615d3:0x8615d5] == bytes.fromhex('72b7')  # <=20 includes equality
assert b[0x86161b:0x86161d] == bytes.fromhex('7288')  # <=60 includes equality
for at in (0x8615f3, 0x861636): call(at, 0x62df10)
assert b[0x8615e3:0x8615eb] == bytes.fromhex('895c2408895c2404')
assert b[0x86162b:0x861633] == bytes.fromhex('895c2408895c2404')
# Native latches20 after the first output, before consulting latch60.
assert b[0x8615ff:0x861606] == bytes.fromhex('c6839404000001')
assert b[0x86163b:0x861642] == bytes.fromhex('c6839504000001')
# Timer invalidation re-arms without sending a false threshold notification.
assert b[0x861650:0x861657] == bytes.fromhex('c6839404000000')
assert b[0x86159e:0x8615a5] == bytes.fromhex('c6839504000000')
think = s.split('void CLogicDirectorQuery::QueryThink()', 1)[1].split('void CLogicDirectorQuery::InputHowAngry', 1)[0]
assert think.index('m_on20Seconds.FireOutput( this, this )') < think.index('m_under20 = under20') < think.index('m_on60Seconds.FireOutput( this, this )') < think.index('m_under60 = under60')
assert 'remaining <= 20.0f, under60 = remaining <= 60.0f' in think
assert 'gpGlobals->curtime + 0.2f' in think
print('PASS: original warning records, equality boundaries, self/self output contexts and sequential latch writes. Timer ownership and runtime map callbacks remain unverified.')
