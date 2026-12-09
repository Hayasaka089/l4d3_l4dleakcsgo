"""Native script-template datamap, dispatch and output order; no compiler/game."""
from pathlib import Path
import struct

ROOT = Path(__file__).resolve().parents[2]
RETAIL = Path('C:/ReverseEngineering/L4D2/Server')
binary = (RETAIL / 'Binary/server.so').read_bytes()
native = (RETAIL / 'Exports/server.so_ALL_decompiled.cpp').read_text(encoding='utf-8')

def read(name):
    data = (ROOT / name).read_bytes()
    try:
        return data.decode('utf-8').replace('\r\n', '\n')
    except UnicodeDecodeError:
        return data.decode('cp1252').replace('\r\n', '\n')

def function(name):
    a = native.index('//===== FUN_' + name)
    return native[a:native.find('//===== ', a + 15)]

def cstring(address):
    return binary[address:binary.index(0, address)].decode()

# Child records are its own 16 template keys, ForceSpawn and OnEntitySpawned.
# Do not count a same-named declaration elsewhere as restoration of this owner.
records = []
for i in range(18):
    record = 0xf41560 + 64 * i
    field_type = struct.unpack_from('<I', binary, record)[0]
    name = cstring(struct.unpack_from('<I', binary, record + 16)[0])
    records.append((field_type, name))
assert records[:16] == [(2, 'Template%02d' % i) for i in range(1, 17)]
assert records[16:] == [(0, 'ForceSpawn'), (11, 'OnEntitySpawned')]
assert struct.unpack_from('<I', binary, 0xf41560 + 16 * 64 + 24)[0] == 0x7d02c0
assert 'param_1 + 0x145,param_1,param_1,0' in function('007e02c0')
assert function('007e02c0').index('FUN_007dfc30') < function('007e02c0').index('FUN_0063df10')
assert '"InstanceTemplateSpawnTables"' in function('007e09d0')
assert 'FUN_00b46d40' in function('007e09d0')
assert 'FUN_0089a9c0' in function('00b46d40')
parser_native = function('00b46a70')
for case in ['case 1:', 'case 3:', 'case 5:', 'case 6:', 'case 0x1f:', 'case 0x20:']:
    assert case in parser_native

source = read('game/server/point_template.cpp')
header = read('game/server/point_template.h')
child = source[source.index('BEGIN_ENT_SCRIPTDESC( CPointScriptTemplate'):]
assert 'class CPointScriptTemplate : public CPointTemplate' in header
assert 'LINK_ENTITY_TO_CLASS( point_script_template, CPointScriptTemplate )' in child
datamap = child.split('BEGIN_DATADESC( CPointScriptTemplate )')[1].split('END_DATADESC()')[0]
assert datamap.count('DEFINE_KEYFIELD') == 16
assert 'DEFINE_INPUTFUNC( FIELD_VOID, "ForceSpawn", InputForceSpawn )' in datamap
assert 'DEFINE_OUTPUT( m_pOutputOnSpawned, "OnEntitySpawned" )' in datamap
spawn = child.split('bool CPointScriptTemplate::CreateInstance')[1].split('void CPointScriptTemplate::CreationComplete')[0]
assert spawn.index('InstanceTemplateSpawnTables') < spawn.index('ScriptCreateEntityFromTable') < spawn.index('SpawnHierarchicalList')
assert 'CDirector::MAP_SCRIPT' in spawn and 'GetScriptedModeLevel' not in spawn
assert 'Templates_StartUniqueInstance' not in spawn and 'ScriptPreInstanceSpawn' not in spawn
assert 'matTemplateToWorld.InverseTR( matWorldToTemplate )' in spawn
assert 'MatrixMultiply( matNewTemplateToWorld, matEntityToTemplate, matStoredLocalToWorld )' in spawn
force = child.split('void CPointScriptTemplate::InputForceSpawn')[1]
assert force.index('!CreateInstance') < force.index('CreationComplete') < force.index('m_pOutputOnSpawned.FireOutput( this, this )')
assert 'ScriptPostSpawn( &m_ScriptScope' in child
assert 'ReferenceTerrorScriptScope' in child and 'ReleaseScope' not in child
assert '#ifdef TERROR\n\tvirtual\n#endif\n\tbool\t\t\tCreateInstance' in header
maker = read('game/server/env_entity_maker.cpp')
assert 'pTemplate->CreateInstance' in maker and 'pTemplate->CreationComplete' in maker

script_source = read('game/server/vscript_server.cpp')
parser = script_source.split('void ParseEntitySpawnTable')[1].split('static HSCRIPT Script_SpawnEntityFromTable')[0]
assert 'ParseEntitySpawnTable( entity, value.m_hScript, name )' in parser
assert 'KeyValueFromFloat( name, (float)value.m_int )' in parser
assert 'KeyValueFromFloat( name, value.m_bool ? 1.0f : 0.0f )' in parser
assert 'ReleaseValue( key )' in parser and 'ReleaseValue( value )' in parser
assert 'RecordScriptSpawnedEntity( entity )' in parser
assert 'DispatchSpawn' not in parser  # caller owns hierarchical spawn/activation
single_native = function('00b46d80')
assert single_native.index('FUN_00b46d40') < single_native.index('+ 0x6c') < single_native.index('FUN_00b2de80') < single_native.index('+ 0x94') < single_native.index('FUN_0060e3d0')
group_native = function('00b47410')
assert '"Failed to spawn group entity %s\\n"' in group_native
assert group_native.index('FUN_00b46d40') < group_native.index('FUN_006f0e70')
assert 'return 1;' in group_native
single = script_source.split('static HSCRIPT Script_SpawnEntityFromTable')[1].split('static bool Script_SpawnEntityGroupFromTable')[0]
assert single.index('ScriptCreateEntityFromTable') < single.index('entity->Precache()') < single.index('DispatchSpawn( entity )') < single.index('entity->Activate()') < single.index('ToHScript( entity )')
group = script_source.split('static bool Script_SpawnEntityGroupFromTable')[1].split('extern ScriptClassDesc_t')[0]
assert group.index('GetKeyValue( value.m_hScript, 0') < group.index('ScriptCreateEntityFromTable') < group.index('spawnList.AddToTail') < group.index('SpawnHierarchicalList')
assert 'HierarchicalSpawn_t spawn = { entity, 0, NULL, NULL }' in group
assert 'DispatchSpawn' not in group and 'UTIL_Remove' not in group
assert group.index('SpawnHierarchicalList') < group.index('return true;')
for value in ['key', 'value', 'classname', 'spawnTable']:
    assert f'ReleaseValue( {value} )' in group
registration = script_source.split('ScriptRegisterFunction( g_pScriptVM, GetMapName')[1].split('ScriptRegisterFunction( g_pScriptVM, LoopSinglePlayerMaps')[0]
assert '#ifdef TERROR' in registration
assert '"SpawnEntityFromTable"' in registration and '"SpawnEntityGroupFromTable"' in registration
print('Passed native child datamap, maker polymorphism, map-scope fixup, transforms, table parsing, PostSpawn/output context and reference ownership. Runtime unverified.')
