"""Native/source Scavenge cluster preservation audit. No build or VM."""
from pathlib import Path
import struct
ROOT = Path(__file__).resolve().parents[2]
b = Path('C:/ReverseEngineering/L4D2/Server/Binary/server.so').read_bytes()
n = Path('C:/ReverseEngineering/L4D2/Server/Exports/server.so_ALL_decompiled.cpp').read_text(errors='replace')
def native(address):
    a = n.index('//===== FUN_'+address+' @')
    return n[a:n.index('//=====',a+10)]
def source(path): return (ROOT/path).read_bytes().decode('latin1').replace('\r\n','\n')
def cstring(address): return b[address:b.index(0,address)].decode()
def call(at,target):
    assert b[at] == 0xe8
    assert at+5+struct.unpack_from('<i',b,at+1)[0] == target
# Actual registrations: range is already SQUARED, not a linear radius.
assert cstring(struct.unpack_from('<I', b, 0x3a9c15)[0]) == 'scavenge_cluster_range_squared'
assert cstring(struct.unpack_from('<I', b, 0x3a9c0d)[0]) == '100000'
assert cstring(struct.unpack_from('<I', b, 0x3a9b85)[0]) == 'scavenge_cluster_bonus_time'
assert cstring(struct.unpack_from('<I', b, 0x3a9b7d)[0]) == '15'
assert cstring(0xc29e70) == 'scavenge_cluster_remove_on_pour'
assert '"cm_SingleScavengeCluster",0' in native('0089a550')
build = native('008b46b0')
assert '"point_prop_use_target"' in build and 'qsort(local_30,local_24,4,FUN_008b27b0)' in build
assert 'if (fVar13 < local_40)' in build  # strict nearest head comparison
assert 'FUN_008b42d0(param_1)' in build
select = native('008b42d0')
assert 'RandomInt(0,(iVar5 + -1) / 2)' in select
assert '*(int *)(param_1 + 100) = iVar5 + 1' in select
assert select.index('RandomInt(') < select.index('param_1 + 100')
assert 'FUN_008d7300' in select
advance = native('008b4480')
assert 'FUN_0089a550' in advance and 'FUN_008b42d0' in advance
assert advance.index('FUN_008b42d0') < advance.index('"ScavengeClusterBonusTime"') < advance.index('FUN_005077f0')
assert 'FUN_008b46b0' in native('00873e70')
assert '"weapon_scavenge_item_spawn"' in native('00873e70')
# Native invokes cluster removal at pickup only for convar0, at pour only !=0.
equip = native('00538910')
pour = native('00539430')
assert 'DAT_00fadf7c + 0x30) == 0' in equip
assert 'DAT_00fadf7c + 0x30) != 0' in pour
assert 'FUN_008b4480' in equip and 'FUN_008b4480' in pour

s = source('game/server/terror/Director/DirectorScavengeMode.cpp')
h = source('game/server/terror/Director/DirectorScavengeMode.h')
assert '"scavenge_cluster_range_squared", "100000"' in s
assert '"scavenge_cluster_bonus_time", "15"' in s
assert 'scavenge_cluster_range_squared.GetFloat()' in s
assert 'candidate < distance' in s and 'spawners[0].Get()' in s
assert 'm_currentCluster = RandomInt( 0, ( m_itemClusters.Count() - 1 ) / 2 )' in s
assert 'const int recordedCluster = m_clusterOrder[m_clusterReplay++];' in s
assert 'if ( m_itemClusters.IsValidIndex( recordedCluster ) )\n\t\t\t\tm_currentCluster = recordedCluster;' in s
assert 'm_clusterOrder.AddToTail( m_currentCluster )' in s
reset = s.split('void CDirectorScavengeMode::Reset()',1)[1].split('void CDirectorScavengeMode::OnRoundSetup()',1)[0]
assert 'ClearItemClusters()' in reset and 'm_clusterOrder.RemoveAll' not in reset
assert 'm_itemClusters.PurgeAndDeleteElements()' in s
assert 'count > 0 ? count : 16' not in s  # original publishes actual total, including0
assert 'TheDirector->GetScriptValue( "ScavengeClusterBonusTime"' in s
carry = source('game/shared/terror/weapons/l4d_carryable_items.cpp')
assert '"scavenge_cluster_remove_on_pour", "1"' in carry
assert '!scavenge_cluster_remove_on_pour.GetBool()' in carry
assert 'void CGasCan::OnPoured()' in carry and 'if ( scavenge_cluster_remove_on_pour.GetBool()' in carry
finale = source('game/server/terror/terror_finale_entities.cpp')
finish = finale.split('can->OnPoured()',1)[1].split('UTIL_Remove( item )',1)[0]
assert finish.index('carried->GetScavengeItemSpawner()') < finish.index('ConsumeItem( item )')
assert 'FindEntityByClassname' not in finish
director = source('game/server/terror/Director.cpp')
round_start = director.split('void CDirector::OnRoundStart(',1)[1].split('void CDirector::BeginRoundRestart(',1)[0]
assert round_start.index('TerrorGameRules()->InitScripts()') < round_start.index('m_pScavengeMode->InitializeItems()')
spawn = source('game/shared/terror/weapons/l4d_weapon_spawn.cpp')
spawn = spawn.split('void CWeaponScavengeItemSpawn::Spawn()',1)[1].split('void CWeaponScavengeItemSpawn::Precache()',1)[0]
assert 'if ( !TerrorGameRules() || !TerrorGameRules()->IsScavengeMode() )' in spawn
print('PASS: original cluster option/defaults, strict nearest-head grouping, random/replay selection, default pour/pickup gate and bonus order; source item initialization after scripts and mode-gated spawner. No runtime/whole-mode parity claim.')

# Announcement accepts any player with a non-world edict, excluding
# the disconnected state. Its one-second delay is passed to EmitSound.
assert b[0x8a5434:0x8a5445] == bytes.fromhex('8b403085c074582b4258c1f80485c0744e')
assert b[0x8a5454:0x8a545d] == bytes.fromhex('83be6c1f0000027430')
assert struct.unpack_from('<f', b, 0xbeb0ac)[0] == 1.0
call(0x8a5488, 0x4a4890)
announce = s.split('// Original announces the newly spawned cluster', 1)[1].split(
    'const float bonus', 1)[0]
assert 'player->edict() && player->entindex() > 0 && player->IsPlayer() && player->IsConnected()' in announce
assert 'EmitSound( "Scavenge.ClusterSpawned", gpGlobals->curtime + 1.0f )' in announce
assert 'GetTeamNumber' not in announce
print('PASS: cluster announcement recipients and one-second scheduling.')
