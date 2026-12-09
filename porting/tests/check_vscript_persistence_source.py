"""Native save conversion tables and source ownership/lifecycle; no VM/build."""
from pathlib import Path
import struct

ROOT = Path(__file__).resolve().parents[2]
b = Path('C:/ReverseEngineering/L4D2/Server/Binary/server.so').read_bytes()
s = (ROOT / 'game/server/terror/Director/DirectorChallengeMode.cpp').read_bytes().decode('latin1')
v = (ROOT / 'game/server/vscript_server.cpp').read_bytes().decode('latin1')
native = Path('C:/ReverseEngineering/L4D2/Server/Exports/server.so_ALL_decompiled.cpp').read_text(errors='replace')

# Actual native key/value type jump tables. Keys become 128-byte strings;
# values preserve strings/numbers, convert bool to integer, nested tables to KV.
key_targets = {i: struct.unpack_from('<I', b, 0xcd3860 + i * 4)[0] for i in range(32)}
value_targets = {i: struct.unpack_from('<I', b, 0xcd38e0 + i * 4)[0] for i in range(33)}
assert {i for i, target in key_targets.items() if target != 0x891798} == {1, 5, 6, 8, 31}
assert {i for i, target in value_targets.items() if target != 0x891a68} == {1, 5, 6, 8, 31, 32}
assert value_targets[32] == 0x891830  # recurse into table snapshot
assert value_targets[6] == 0x891950   # bool -> KeyValues integer
restore = native.split('//===== FUN_0089ef20 @', 1)[1].split('//=====', 1)[0]
assert restore.index('FUN_008a1b40') < restore.index('FUN_00b6e330') < restore.index('FUN_00b70800')
save = native.split('//===== FUN_0089deb0 @', 1)[1].split('//=====', 1)[0]
assert save.index('FUN_00b6e330') < save.index('FUN_008a1540')

port_save = s.split('void CDirectorChallengeMode::SaveTable(', 1)[1].split('void CDirectorChallengeMode::RestoreTable(', 1)[0]
assert port_save.index('previous->deleteThis()') < port_save.index('CopySavedTable( name, table, 0 )')
port_restore = s.split('void CDirectorChallengeMode::RestoreTable(', 1)[1].split('void CDirectorChallengeMode::ClearSavedTables()', 1)[0]
assert port_restore.index('RestoreSavedTable( saved, table )') < port_restore.index('RemoveSubKey( saved )') < port_restore.index('saved->deleteThis()')
assert 'char keyName[128]' in s
assert 'value.m_bool ? 1 : 0' in s
assert 'CreateTable( child )' in s and 'ReleaseValue( child )' in s
reset = s.split('void CDirectorChallengeMode::ResetNonVirtual(', 1)[1].split('void CDirectorChallengeMode::RecordScriptSpawnedEntity', 1)[0]
assert 'ClearSavedTables' not in reset and 'm_savedTables' not in reset
destructor = s.split('CDirectorChallengeMode::~CDirectorChallengeMode()', 1)[1].split('}', 1)[0]
assert 'ClearSavedTables();' in destructor
assert 'RestoreModeConvars();' in destructor
assert '__TerrorIsSavedTable(value) { return typeof value == "table"; }' in v
for cpp, name in (('TerrorSaveTable', 'SaveTable'), ('TerrorRestoreTable', 'RestoreTable'),
                  ('TerrorClearSavedTables', 'ClearSavedTables'),
                  ('TerrorStringToFile', 'StringToFile'), ('TerrorFileToString', 'FileToString')):
    assert f'ScriptRegisterFunctionNamed( g_pScriptVM, {cpp}, "{name}"' in v
assert '"ems/%s"' in v and 'V_RemoveDotSlashes' in v
assert 'const int length = V_strlen( text ) + 1' in v
assert 'buffer[16385]' in v and 'length > 16384' in v
file_read = v.split('static const char *TerrorFileToString(', 1)[1].split('static void TerrorSaveTable(', 1)[0]
assert file_read.index('Close( file )') < file_read.index('return NULL', file_read.index('length > 16384'))
assert 'buffer[count] = 0' in file_read
assert 'depth > 64' in s  # Documented bound, not claimed native behavior.
print('PASS: actual native save type tables, replacement/consume ordering, source VM-free ownership and file boundary paths. No roundtrip, filesystem writes, compiler or Squirrel execution; cross-map runtime and full parity unverified.')
