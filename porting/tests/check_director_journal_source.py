"""Read-only Director journal evidence/ownership check; never builds or launches."""
from pathlib import Path
import struct

ROOT = Path(__file__).resolve().parents[2]
NATIVE = Path('C:/ReverseEngineering/L4D2/Server/Binary/server.so').read_bytes()
MAPS = Path('C:/Users/GUSTAVO POLONIO/Downloads/left_4_dead_2__decompiled_maps-master/left_4_dead_2__decompiled_maps-master')


def source(name):
    return (ROOT / name).read_text(encoding='utf-8').replace('\r\n', '\n')


def call_target(address):
    assert NATIVE[address] in (0xe8, 0xe9)
    return address + 5 + struct.unpack_from('<i', NATIVE, address + 1)[0]


# Global static initialization constructs the Director. Journal is its embedded
# vector at +0x508, not a map entity that is reconstructed every round.
assert call_target(0x36596a) == 0x875710
assert NATIVE[0x875cc3:0x875ccd] == bytes.fromhex('c7830805000000000000')
assert NATIVE[0x875ce1:0x875ceb] == bytes.fromhex('c7831405000000000000')
# CreateNewJournal compares category names and removes old matching tasks before
# copying the new active category into Director+0x521.
assert call_target(0x86ed83) == 0xb6ad80
assert call_target(0x86eda3) == 0x881560
assert NATIVE[0x86edbb:0x86edc1] == bytes.fromhex('8d9721050000')
# Execute: find every named target; virtual AcceptInput with empty variant and
# null activator/caller, then remove the consumed task. Not just a debug print.
assert call_target(0x86ec28) == 0x66c780
assert NATIVE[0x86ec7c:0x86ec82] == bytes.fromhex('89542404ffd0')
assert call_target(0x86eca2) == 0x881560

journal = source('game/server/terror/Director/DirectorJournal.cpp')
director = source('game/server/terror/Director.cpp')
assert 'm_pJournal->Reset()' not in director
create = journal.split('void CDirectorJournal::CreateJournal(', 1)[1].split('void CDirectorJournal::WriteToJournal', 1)[0]
assert create.index('m_Entries.Remove( i )') < create.index('m_ActiveJournal = name')
assert 'Q_stricmp( m_Entries[i].category.Get(), name.Get() )' in create
assert 'm_Entries.RemoveAll()' not in create  # must retain other map categories
assert 'CUtlString name( pszName )' in create  # no alias to an overwritten name
assert 'target->AcceptInput( tasks[i].input.Get(), NULL, NULL, value, 0 )' in journal

# Concrete existing campaign consumers, rather than a synthetic invented journal.
outward = (MAPS / 'c4m1_milltown_a_d.vmf').read_text(errors='replace')
returning = (MAPS / 'c4m4_milltown_b_d.vmf').read_text(errors='replace')
sep = chr(27)
assert '@director' + sep + 'CreateNewJournal' + sep + 'BarricadedHouses' in outward
assert '@director' + sep + 'WriteToJournal' + sep + 'blocker_i:kill' in outward
assert '@director' + sep + 'ExecuteJournal' + sep + 'BarricadedHouses' in returning
assert '@director' + sep + 'CreateNewJournal' + sep + 'BarricadedHouses' not in returning
print('Passed native journal constructor/Create/Execute evidence, cross-map ownership, category replacement and actual Hard Rain I/O consumers. Runtime/retry parity remains unverified.')
