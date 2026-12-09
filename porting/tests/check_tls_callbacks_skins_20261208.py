import pathlib,json
root=pathlib.Path(__file__).resolve().parents[2]
def read(p): return (root/p).read_text(encoding='latin1')
def require(p,*terms):
 s=read(p)
 for t in terms: assert t in s,(p,t)
 return s
require('game/server/terror/director_challenge.cpp','"AllowFallenSurvivorItem"','"ShouldPlayBossMusic"','GetCurrentCustomFinaleStage()')
require('game/server/terror/zombiebot/infected/infected.cpp','AllowFallenSurvivorItem( gFallenAttachmentInfo[i].weaponID )')
require('game/server/terror/director_scriptedevents.cpp','"GetCustomScriptedStageProgress"','CDirector::LOCAL_SCRIPT')
s=require('game/shared/terror/terrorgamerules.cpp','float flStageProgress = (int)( flTimeInCurrentStage / 5 ) * 0.1f;','GetCustomScriptedStageProgress( flStageProgress )','clamp( flStageProgress, 0.0f, 1.0f ) * flProgressPerStage')
assert s.index('GetCustomScriptedStageProgress( flStageProgress )')<s.index('clamp( flStageProgress, 0.0f, 1.0f ) * flProgressPerStage')
require('game/server/terror/itemweaponspawn.cpp','"weaponskin"','ApplyConfiguredWeaponSkin','hdr->numskinfamilies()')
require('game/server/terror/changelevel.cpp','SavedWeaponSpawn::PreSpawn( entity );','SetInt( "skin", weapon->GetSkin() )','GetInt( "skin", -1 )')
require('game/server/terror/playerchangelevel.cpp','restoreSecondaryWeaponSkin','RestoreWeaponSkin','weaponData->SetInt( "skin", weapon->GetSkin() )','weaponData->GetInt( "skin", -1 )')
j=json.loads(read('porting/VSCRIPT_RETAIL_2026_API_DIFF.json'))
s=read('game/server/vscript_server.cpp')
for n in j['retail_2021_06_15_global_inventory']['registered']:
 assert 'ScriptRetail_'+n+', "'+n+'"' in s,n
assert j['summary']['remaining']==0
assert len(j['tls_2020_global_inventory']['script_hooks_compiled'])==3
print('PASS: TLS callbacks, skin transitions and 9 June 2021 globals (source checks only)')

# Entity lifetime regression: 2021 forbidden-target crash.
require('game/server/terror/director.cpp','class CDirectorForbiddenTargetListener : public IEntityListener','void OnEntityDeleted( CBaseEntity *entity ) override','TheDirector->UnregisterForbiddenTarget( entity )','gEntList.AddListenerEntity( &s_directorForbiddenTargetListener )','gEntList.RemoveListenerEntity( &s_directorForbiddenTargetListener )','if ( !prop || prop->IsMarkedForDeletion() ) return;')
print('PASS: forbidden target deletion listener and registration guard (source checks only)')
