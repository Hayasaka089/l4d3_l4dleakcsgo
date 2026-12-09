"""Execute the production backpack frame handler against held-button cases.

Retail server.dll 0x103c1a80 checks the action's selected button, and
0x103c1b40 maps action selector 0/1 to IN_ATTACK/IN_ATTACK2. Placement is
independently checked against the native upgrade-pack vtable and source.
"""
from pathlib import Path
import subprocess
import tempfile
import pefile

ROOT = Path(__file__).resolve().parents[2]
RETAIL = Path(r'C:\Program Files (x86)\Steam\steamapps\common\Left 4 Dead 2\left4dead2\bin\server.dll')
pe = pefile.PE(str(RETAIL))
base = pe.OPTIONAL_HEADER.ImageBase
for table in (0x106BE39C, 0x106C4CDC):
    assert pe.get_dword_at_rva(table + 0x714 - base) == 0x103C1A80
    assert pe.get_dword_at_rva(table + 0x710 - base) == 0x103C1B40
assert pe.get_dword_at_rva(0x106C4CDC + 0x718 - base) == 0x103D2710


def body(path, signature):
    s = (ROOT / path).read_text(encoding='latin1')
    a = s.index(signature)
    j = s.index('{', a) + 1
    depth = 1
    while depth:
        depth += (s[j] == '{') - (s[j] == '}')
        j += 1
    return s[a:j]


shared = 'game/shared/terror/'
frame = body(shared + 'weapons/base_backpack_item.cpp', 'void CBaseBackpackItem::ItemPostFrame()')
pack = shared + 'weapons/l4d_support_items.cpp'
start = body(pack, 'void CBaseUpgradePack::PrimaryAttack()')
complete = body(pack, 'void CBaseUpgradePack::OnActionComplete(')
assert 'BeginBackpackAction( owner, IN_ATTACK )' in start
begin = body(shared + 'weapons/base_backpack_item.cpp', 'bool CBaseBackpackItem::BeginBackpackAction(')
assert 'm_iActionButton = button;' in begin
assert 'pTarget->GetCurrentUseAction() != USE_ACTION_NONE' in begin
assert begin.index('pOwner->StartUseAction(') < begin.index('m_bPerformingAction.Set( true )')
assert 'BeginBackpackAction( pTarget, IN_ATTACK2 )' in body(pack, 'void CFirstAidKit::SecondaryAttack(')
assert 'Length2DSqr' not in body(pack, 'bool CBaseUpgradePack::CanDeployPack(')
assert complete.index('DispatchSpawn(') < complete.index('UTIL_TraceEntity(')
assert complete.count('UTIL_TraceEntity(') == 2
assert 'trace.endpos : start' in complete
assert '"upgrade_pack_added"' not in complete
assert '"upgrade_pack_used"' in complete
assert '"upgrade_pack_added"' in body('game/server/terror/terror_upgrade_entities.cpp', 'void CBaseUpgradeItem::Use(')

fixture = r'''
#include <assert.h>
#include <stdio.h>
enum { IN_ATTACK=1, IN_ATTACK2=2048, MOVETYPE_LADDER=9, FL_FROZEN=32, FL_ATCONTROLS=64 };
enum { USE_ACTION_NONE=0, USE_ACTION_HEAL=1 };
template<class T> struct Handle { T* value=nullptr; T* Get()const{return value;} };
template<class T> struct NetHandle { Handle<T> value; Handle<T> Get()const{return value;} };
struct Globals { float curtime=10; } globals, *gpGlobals=&globals;
struct Cvar { bool enabled=false; bool GetBool()const{return enabled;} } survivor_can_use_weapons_in_ladder;
struct CTerrorPlayer {int m_nButtons=0, move=0, flags=0;bool can=true,alive=true,dominated=false,incap=false,ledge=false;
#ifdef CLIENT_DLL
 int action=USE_ACTION_NONE; Handle<CTerrorPlayer> m_useActionOwner;
#else
 int action=USE_ACTION_HEAL; NetHandle<CTerrorPlayer> m_useActionOwner,m_useActionTarget;
 CTerrorPlayer(){m_useActionOwner.value.value=this;m_useActionTarget.value.value=this;}
#endif
 int GetCurrentUseAction()const{return action;}
 bool IsAlive()const{return alive;} bool IsDominatedBySpecialInfected()const{return dominated;}
 bool IsIncapacitated()const{return incap;} bool IsHangingFromLedge()const{return ledge;}
 bool IsSurvivor()const{return true;} int GetMoveType()const{return move;} bool CanAttack()const{return can;} int GetFlags()const{return flags;} };
struct Timer { bool expired=false, started=true; bool IsElapsed()const{return expired;} bool HasStarted()const{return started;} };
struct Base {int baseFrames=0;void ItemPostFrame(){++baseFrames;} };
struct CBaseBackpackItem:Base {
 using BaseClass=Base; bool m_bPerformingAction=false, valid=true; CTerrorPlayer player; CTerrorPlayer* owner=&player;
 Handle<CTerrorPlayer> m_hActionTarget{&player}; int GetUseAction()const{return USE_ACTION_HEAL;}
 int m_iActionButton=IN_ATTACK, starts=0,cancels=0,completions=0; float m_flNextPrimaryAttack=0; Timer m_actionTimer;
 CTerrorPlayer* GetTerrorPlayerOwner(){return owner;} bool ShouldContinueAction()const{return valid;}
 void CancelAction(){m_bPerformingAction=false;++cancels;} void CompleteAction(){m_bPerformingAction=false;++completions;}
 void PrimaryAttack(){m_bPerformingAction=true;++starts;} void ItemPostFrame();
};
FRAME
int main(){
 CBaseBackpackItem w; w.player.m_nButtons=IN_ATTACK; w.m_flNextPrimaryAttack=11;w.ItemPostFrame();assert(w.starts==0);
 w.m_flNextPrimaryAttack=10;w.ItemPostFrame();assert(w.starts==1&&w.m_bPerformingAction);
 w.player.m_nButtons=IN_ATTACK|IN_ATTACK2;for(int i=0;i<60;++i)w.ItemPostFrame();assert(w.starts==1&&w.cancels==0&&w.completions==0);
 w.m_actionTimer.expired=true;w.ItemPostFrame();assert(w.completions==1&&w.cancels==0);
 CBaseBackpackItem released;released.m_bPerformingAction=true;released.player.m_nButtons=IN_ATTACK2;released.ItemPostFrame();assert(released.cancels==1);
 CBaseBackpackItem other;other.m_bPerformingAction=true;other.m_iActionButton=IN_ATTACK2;other.player.m_nButtons=IN_ATTACK|IN_ATTACK2;other.ItemPostFrame();assert(other.cancels==0);other.player.m_nButtons=IN_ATTACK;other.ItemPostFrame();assert(other.cancels==1);
 CBaseBackpackItem blocked;blocked.player.m_nButtons=IN_ATTACK;blocked.player.flags=FL_FROZEN;blocked.ItemPostFrame();assert(blocked.starts==0);
 CBaseBackpackItem invalid;invalid.m_bPerformingAction=true;invalid.player.m_nButtons=IN_ATTACK;invalid.valid=false;invalid.ItemPostFrame();assert(invalid.cancels==1);
 // Capture may suppress every weapon frame until after the timer expires.
 for(int mode=0;mode<4;++mode)for(int i=0;i<100;++i){
  CBaseBackpackItem victim;victim.m_bPerformingAction=true;victim.player.m_nButtons=IN_ATTACK;
  victim.m_actionTimer.expired=true;
  if(mode==0)victim.player.dominated=true;
  if(mode==1)victim.player.incap=true;
  if(mode==2)victim.player.ledge=true;
  if(mode==3)victim.player.alive=false;
  victim.ItemPostFrame();assert(victim.cancels==1&&victim.completions==0);
 }
#ifndef CLIENT_DLL
 for(int i=0;i<100;++i){
  CBaseBackpackItem released;released.m_bPerformingAction=true;released.player.m_nButtons=IN_ATTACK;
  released.m_actionTimer.expired=true;released.player.action=USE_ACTION_NONE;
  released.player.m_useActionOwner.value.value=nullptr;
  released.player.m_useActionTarget.value.value=nullptr;
  released.ItemPostFrame();assert(released.cancels==1&&released.completions==0);
 }
#endif
#ifdef CLIENT_DLL
 CBaseBackpackItem remote;remote.m_bPerformingAction=true;remote.player.action=USE_ACTION_HEAL;remote.player.m_useActionOwner.value=&remote.player;remote.m_actionTimer.started=false;remote.m_actionTimer.expired=true;remote.m_hActionTarget.value=nullptr;remote.valid=false;
 for(int i=0;i<60;++i)remote.ItemPostFrame();assert(remote.cancels==0&&remote.completions==0&&remote.baseFrames==0);
 CBaseBackpackItem pending;pending.m_bPerformingAction=true;pending.m_actionTimer.started=false;pending.m_hActionTarget.value=nullptr;pending.ItemPostFrame();assert(pending.cancels==0&&pending.completions==0);
 puts("PASS: confirmed and pending network actions cannot be reset by missing predicted timer/target");
#endif
 puts("PASS: primary deadline, sustained M1+M2 without restart, release, secondary action, invalid target and frozen actor");
}
'''.replace('\nFRAME\n', '\n' + frame + '\n')

with tempfile.TemporaryDirectory(prefix='backpack_lifecycle_') as folder:
    src = Path(folder) / 'check.cpp'
    exe = Path(folder) / 'check.exe'
    src.write_text(fixture, encoding='utf-8')
    subprocess.run(['clang++', '-std=c++17', str(src), '-o', str(exe)], check=True)
    subprocess.run([str(exe)], check=True)
    subprocess.run(['clang++', '-std=c++17', '-DCLIENT_DLL', str(src), '-o', str(exe)], check=True)
    subprocess.run([str(exe)], check=True)
print('PASS: native upgrade pack vtable, placement and event ownership; capture/ledge/incap/death and released stale timer guards')
server=body('game/server/terror/TerrorPlayer.cpp','void CTerrorPlayer::StopUseActions()')
cancel=body(shared+'weapons/base_backpack_item.cpp','void CBaseBackpackItem::CancelAction()')
finish=body(shared+'weapons/base_backpack_item.cpp','void CBaseBackpackItem::PrepareActionCompletion(')
assert server.index('m_iCurrentUseAction.Set( USE_ACTION_NONE )') < server.index('interruptedItem->CancelAction()')
assert 'item->GetActionTarget() == target' in server
assert cancel.index('m_bPerformingAction.Set( false )') < cancel.index('OnStopAction( false )')
assert cancel.index('m_actionTimer.Invalidate()') < cancel.index('OnStopAction( false )')
assert finish.index('m_bPerformingAction.Set( false )') < finish.index('EndBackpackOwnerAction(')
print('PASS: paired player and weapon cancellation ordering, completion cannot recurse into cancellation')
