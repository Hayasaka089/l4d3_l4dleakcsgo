"""Read-only source and retail binary checks; no VM/game runtime validation."""
from pathlib import Path
import re, json, struct
ROOT=Path(__file__).resolve().parents[2]
def source(name): return (ROOT/name).read_text(encoding='latin1')
inv=json.loads((ROOT/'porting/VSCRIPT_RETAIL_2026_API_DIFF.json').read_text())
assert inv['summary']['matched_port']==inv['summary']['retail_extracted']==369
assert all(not row['missing_now'] for row in inv['classes'])
paths={'CNavLadder':'game/server/terror/terrornav.cpp','CNavMesh':'game/server/nav_mesh.cpp','TerrorNavArea':'game/server/terror/terrornav.cpp','CBaseFlex':'game/server/baseflex.cpp','CBaseCombatCharacter':'game/server/basecombatcharacter.cpp','CTerrorPlayer':'game/server/terror/terrorplayer.cpp'}
for row in inv['classes']:
    cls=row['script_class']
    if cls not in paths: continue
    descriptor=re.search(r'BEGIN_(?:ENT_)?SCRIPTDESC(?:_ROOT)?\(\s*'+cls+r'\s*,.*?END_SCRIPTDESC',source(paths[cls]),re.S)
    assert descriptor, cls
    names=set(re.findall(r'DEFINE_SCRIPTFUNC\(\s*(\w+)',descriptor.group()))|set(re.findall(r'DEFINE_SCRIPTFUNC_NAMED\(\s*\w+\s*,\s*"([^"]+)"',descriptor.group()))
    assert set(row['retail'])<=names,(cls,set(row['retail'])-names)
nav=source('game/server/terror/terrornav.cpp')
vm=source('game/server/vscript_server.cpp')
assert 'InvalidateNavScriptHandle( this );' in nav
assert 'InvalidateNavScriptHandle( this );' in source('game/server/nav_ladder.cpp')
assert vm.index('InvalidateAllNavScriptHandles();') < vm.index('scriptmanager->DestroyVM( g_pScriptVM );')
assert 'V_snprintf( key, sizeof(key), "%s%i", prefix, index );' in nav
for prefix in ('area','ladder','obstruction'):
    assert 'NavScriptSetIndexed( table, "'+prefix+'"' in nav
assert 'ForAllAreasInRadius( collector, origin, radius );' in nav
assert 'ForAllAreasOverlappingExtent( collector, extent );' in nav
assert 'extent.lo.z -= 71.0f' in nav
assert 'goal.IsZero() ? NULL : &goal' in nav
assert 'p && p != a && p->GetParent()' in nav
assert 'depth >= 16' in vm and 'ParseSpawnTable( entity, (HSCRIPT)value, name, depth + 1, budget )' in vm
assert 'CUtlVector<HierarchicalSpawn_t> spawnList' in vm
assert 'HierarchicalSpawn_t entry = {};' in vm
assert 'V_snprintf( number, sizeof(number), "%.9g", (double)value )' in vm
for name, file in [('script_nav_attribute_region',paths['TerrorNavArea']),('script_func_button','game/server/buttons.cpp'),('script_clip_vphysics','game/server/bmodels.cpp')]:
    assert 'LINK_ENTITY_TO_CLASS( '+name+',' in source(file)
assert '"remove_attributes"' in nav and 'area->RemoveSpawnAttributes( GetSpawnFlags() );' in nav
assert 'CreateEvent( "player_left_safe_area" )' in source('game/server/terror/director.cpp')
assert 'event->SetInt( "userid", pAttackerPlayer ? pAttackerPlayer->GetUserID() : 0 );' in source('game/server/props.cpp')
assert 'duration == -1.0f || duration == 0.0f' in source('game/server/baseentity.h')
# Cross-check the retail Windows binary itself for documented class/key names and the extent constant.
binary=Path('C:/ReverseEngineering/L4D2/Steam_Win32_20261127/input/server.dll')
if binary.is_file():
    data=binary.read_bytes()
    for label in ('remove_attributes','tank_only','mob_only','script_nav_attribute_region','script_func_button','script_clip_vphysics','area%i','ladder%i','obstruction%i','player_left_safe_area','triggered_car_alarm'):
        assert label.encode()+b'\0' in data,label
    pe=struct.unpack_from('<I',data,60)[0]; n=struct.unpack_from('<H',data,pe+6)[0]; opt=pe+24; size=struct.unpack_from('<H',data,pe+20)[0]; rva=0x106018dc-struct.unpack_from('<I',data,opt+28)[0]
    for i in range(n):
        _,va,rawsize,raw=struct.unpack_from('<IIII',data,opt+size+40*i+8)
        if va<=rva<va+rawsize:
            assert struct.unpack_from('<f',data,raw+rva-va)[0]==71.0
            break
    else: raise AssertionError('extent constant not mapped')
    print('PASS: retail binary labels and 71-unit extent constant')
print('PASS: 369-name inventory, six updated descriptors, nav contracts, spawn tables, TLS entities and events (static checks only)')
