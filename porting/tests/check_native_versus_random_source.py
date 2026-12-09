"""Original CVersusRandom records/calls and production source; no compiler/VM."""
from pathlib import Path
import struct
import re

ROOT = Path(__file__).resolve().parents[2]
b = Path('C:/ReverseEngineering/L4D2/Server/Binary/server.so').read_bytes()
s = (ROOT / 'game/server/terror/LogicVersusRandom.cpp').read_text()
h = (ROOT / 'game/server/terror/LogicVersusRandom.h').read_text()

def call(at, target):
    assert b[at] == 0xe8
    assert at + 5 + struct.unpack_from('<i', b, at + 1)[0] == target

for i in range(16):
    typ, member, offset, flags, external = struct.unpack_from('<5I', b, 0xf2e580 + i * 64)
    assert typ == 11 and flags >> 16 & 0x10 and offset == 0x440 + i * 24
    name = b[external:b.index(b'\0', external)].decode()
    assert name == f'OnRandom{i + 1:02}'
    assert f'DEFINE_OUTPUT( m_random[{i}], "{name}" )' in s

# Original Spawn builds candidates and resets choice count/replay cursor.
assert struct.unpack_from('<I', b, 0xc8cb68 + 0x64)[0] == 0x6d8390
# PickRandom selects record/replay solely from gamerules' second-half byte.
assert b[0x6dc122:0x6dc129] == bytes.fromhex('80b99104000000')
call(0x6dc13a, 0x6dbfa0)
# New choice: captured candidate index -> selected output, input activator,
# this caller, zero delay. Appends history only after dispatch, if recording.
assert b[0x6dbff6:0x6dbffd] == bytes.fromhex('8b8483c0050000')
assert b[0x6dc005:0x6dc00b] == bytes.fromhex('895c24088b12')
call(0x6dc01f, 0x62df10)
call(0x6dc041, 0x437210)
# Replay increments its cursor before dispatch; fallback never records.
assert b[0x6dc0dc:0x6dc0e2] == bytes.fromhex('899318060000')
assert b[0x6dc0e2:0x6dc0f0] == bytes.fromhex('895c2408c744240c000000008b16')
call(0x6dc101, 0x62df10)
assert b[0x6dc08f:0x6dc097] == bytes.fromhex('c744240400000000')
call(0x6dc097, 0x6dbfa0)

spawn = s.split('void CLogicVersusRandom::Spawn()', 1)[1].split('void CLogicVersusRandom::PickNew', 1)[0]
pick = s.split('void CLogicVersusRandom::PickNew', 1)[1].split('void CLogicVersusRandom::InputPickRandom', 1)[0]
replay = s.split('void CLogicVersusRandom::InputPickRandom', 1)[1]
assert 'm_random[i].NumberOfElements() > 0' in spawn
assert 'm_candidates[m_candidateCount++] = i' in spawn
assert 'm_choices.RemoveAll()' in spawn and 'm_replayIndex = 0' in spawn
assert 'NumberOfElements' not in pick + replay
assert 'm_candidates[RandomInt( 0, m_candidateCount - 1 )]' in pick
assert pick.index('m_random[choice].FireOutput( data.pActivator, this )') < pick.index('if ( record )') < pick.index('m_choices.AddToTail( choice )')
assert 'm_replayIndex < m_choices.Count()' in replay
assert replay.index('m_choices[m_replayIndex++]') < replay.index('m_random[choice].FireOutput( data.pActivator, this )')
assert 'PickNew( data, false )' in replay and 'PickNew( data, true )' in replay
assert 'IsVersusMode' not in s and 'GetRoundNumber' not in s
assert 's_history' not in s and 'm_lastHalf' not in h and 'm_lastRound' not in h
# The entity must survive cleanup for its native per-instance history to survive.
rules = (ROOT / 'game/shared/cstrike15/cs_gamerules.cpp').read_bytes().decode('latin1')
preserve = rules.split('static const char *s_PreserveEnts[]', 1)[1].split('#ifdef TERROR', 1)[1].split('#else', 1)[0]
native_preserve = []
address = 0xf0d0a0
while True:
    pointer = struct.unpack_from('<I', b, address)[0]
    name = b[pointer:b.index(b'\0', pointer)].decode('ascii')
    if not name:
        break
    native_preserve.append(name)
    address += 4
assert address == 0xf0d138
port_preserve = re.findall(r'"([^"\n]+)"', preserve)
# The two port-only persistent lighting entities follow the exact retail list.
assert port_preserve == native_preserve + ['logic_daynightcycle_manager', 'light_environment_dynamic']
assert 'logic_versus_random' in native_preserve
cleanup = rules.split('void CCSGameRules::CleanUpMap()', 1)[1]
assert '!CS_FindInList( s_PreserveEnts, pCur->GetClassname() )' in cleanup
assert '!CS_FindInList( s_PreserveEnts, pClassname )' in cleanup
print('PASS: all 16 native output records, original selection/replay contexts and source ownership/order. Runtime and full restart/save fidelity remain unverified.')
