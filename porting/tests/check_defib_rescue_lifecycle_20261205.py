"""Compile extracted production control flow with explicit engine stubs.

This does not exercise networking, physics, authored maps or rendering.
"""
from pathlib import Path
import subprocess
import tempfile

root = Path(__file__).resolve().parents[2]
server = (root / 'game/server/terror/TerrorPlayer.cpp').read_text(encoding='utf-8')
rescue = (root / 'game/server/terror/SurvivorRescue.cpp').read_text(encoding='utf-8')


def function(source, signature):
    start = source.index(signature)
    end = source.index('{', start) + 1
    depth = 1
    while depth:
        depth += (source[end] == '{') - (source[end] == '}')
        end += 1
    return source[start:end]


recovery = function(server, 'void CTerrorPlayer::UpdateDefibrillatorGetUp()')
dispatch = function(rescue, 'void CSurvivorRescue::OnDoorOpening(')
actual_rescue = function(rescue, 'bool CSurvivorRescue::Rescue(')
assert '( !doorTriggered && IsBlocked() )' in actual_rescue
assert actual_rescue.index('ReleaseSurvivor();') < actual_rescue.index('survivor->RoundRespawn();')
assert 'm_bDoorOpened &&' not in function(rescue, 'void CSurvivorRescue::RescueThink()')

fixture = r'''
#include <cassert>
#include <cstdio>
enum { KNOCKDOWN_NONE, KNOCKDOWN_DEFIBRILLATOR, USE_ACTION_NONE, USE_ACTION_DEFIB_RECOVERY, OBS_MODE_NONE };
struct Globals { float curtime=8; } globals;
auto gpGlobals=&globals;
struct CBaseEntity {};
struct CBaseCombatWeapon;
struct CBaseViewModel {
 CBaseCombatWeapon *owner=nullptr; int model=0;
 CBaseCombatWeapon *GetOwningWeapon(){return owner;}
 int GetModelIndex(){return model;}
};
struct CTerrorPlayer;
struct CBaseCombatWeapon {
 CTerrorPlayer *player; int deploys=0, binds=0, shows=0;
 bool Deploy(); void SetViewModel(); void SetWeaponVisible(bool visible){assert(visible);++shows;}
};
struct CTerrorPlayer : CBaseEntity {
 struct NetInt {int value=KNOCKDOWN_DEFIBRILLATOR; operator int()const{return value;} void Set(int n){value=n;}} m_iKnockdownReason;
 float m_flKnockdownEndTime=8, m_flKnockdownStartTime=0;
 bool m_bKnockdownLanded=true, alive=true, survivor=true, incap=false, ledge=false, pin=false, hides=false, observing=false, camera=false;
 bool present=true, shown=false; int action=USE_ACTION_DEFIB_RECOVERY, stops=0, creates=0;
 CBaseEntity other; CBaseViewModel vm; CBaseCombatWeapon weapon{this}; CBaseCombatWeapon *active=&weapon;
 bool IsPerformingActionOnSelf(int a){return action==a;}
 void StopUseActions(){action=USE_ACTION_NONE;++stops;}
 bool IsAlive(){return alive;} bool IsSurvivor(){return survivor;} int GetObserverMode(){return observing?1:OBS_MODE_NONE;}
 bool IsIncapacitated(){return incap;} bool IsHangingFromLedge(){return ledge;} bool IsDominatedBySpecialInfected(){return pin;}
 bool IsSurvivorPositionHidingWeapons(){return hides;} int GetCurrentUseAction(){return action;}
 CBaseEntity *GetViewEntity(){return camera?&other:this;}
 void ShowViewModel(bool yes){shown=yes;}
 CBaseCombatWeapon *GetActiveWeapon(){return active;}
 CBaseViewModel *GetViewModel(int){return present?&vm:nullptr;}
 void CreateViewModel(int){present=true;++creates;}
 int GetUserID(){return 17;}
 void UpdateDefibrillatorGetUp();
};
bool CBaseCombatWeapon::Deploy(){++deploys; SetViewModel();return true;}
void CBaseCombatWeapon::SetViewModel(){++binds;player->vm.owner=this;player->vm.model=42;}
struct CBasePropDoor {int entindex(){return 123;}};
struct IGameEvent {void SetInt(const char*,int){}};
struct Manager {bool enabled=true;int fires=0; IGameEvent event; IGameEvent* CreateEvent(const char*){return enabled?&event:nullptr;} void FireEvent(IGameEvent*){++fires;}} manager;
auto gameeventmanager=&manager;
bool allowed=true;
bool IsLivingRescuer(CTerrorPlayer *p){return p&&p->alive&&p->survivor&&!p->incap&&!p->ledge&&!p->pin;}
struct CSurvivorRescue {
 CBasePropDoor *door=nullptr; CTerrorPlayer *waiting=nullptr; CSurvivorRescue *next=nullptr;
 bool m_bDoorOpened=false; int calls=0; CTerrorPlayer *credited=nullptr;
 static bool IsRescueAllowed(){return allowed;} CBasePropDoor* GetRescueDoor(){return door;} CTerrorPlayer *GetSurvivor(){return waiting;}
 bool Rescue(CTerrorPlayer *rescuer,bool doorTriggered){assert(doorTriggered);++calls;credited=rescuer;waiting=nullptr;return true;}
 static void OnDoorOpening(CBasePropDoor*,CTerrorPlayer*);
};
CSurvivorRescue *first=nullptr;
CSurvivorRescue *NextRescue(CSurvivorRescue *p){return p?p->next:first;}
''' + recovery + '\n' + dispatch + r'''
int main(){
 int recoveryCases=0;
 for(unsigned mask=0; mask<512; ++mask){
  CTerrorPlayer p;
  p.alive=!(mask&1); p.survivor=!(mask&2);p.observing=mask&4;p.incap=mask&8;
  p.ledge=mask&16;p.pin=mask&32;p.hides=mask&64;p.camera=mask&128;
  p.present=!(mask&256);
  p.UpdateDefibrillatorGetUp();
  bool canShow=(mask&255)==0;
  assert(p.shown==canShow);assert(p.weapon.shows==(canShow?1:0));
  assert(p.stops==1&&p.m_iKnockdownReason==KNOCKDOWN_NONE);
  if(canShow){assert(p.vm.owner==&p.weapon&&p.vm.model==42);assert(p.creates==((mask&256)?1:0));}
  p.UpdateDefibrillatorGetUp();assert(p.stops==1&&p.weapon.shows==(canShow?1:0));
  ++recoveryCases;
 }
 CTerrorPlayer early;early.m_flKnockdownEndTime=9;early.UpdateDefibrillatorGetUp();assert(!early.shown&&!early.stops);
 CTerrorPlayer noWeapon;noWeapon.active=nullptr;noWeapon.UpdateDefibrillatorGetUp();assert(noWeapon.shown&&!noWeapon.weapon.shows);
 CTerrorPlayer alreadyValid;alreadyValid.vm.owner=&alreadyValid.weapon;alreadyValid.vm.model=42;alreadyValid.UpdateDefibrillatorGetUp();assert(alreadyValid.weapon.deploys==0&&alreadyValid.weapon.shows==1);
 CBasePropDoor door,other; CTerrorPlayer actor,dead1,dead2;
 for(int mask=0;mask<16;++mask){
  CSurvivorRescue a,b,c,d; first=&a;a.next=&b;b.next=&c;c.next=&d;
  a.door=&door;b.door=&door;c.door=&other;d.door=&door;
  a.waiting=&dead1;b.waiting=&dead2;c.waiting=&dead2;
  allowed=!(mask&1);manager.enabled=!(mask&2);actor.alive=!(mask&4);manager.fires=0;
  auto *opened=(mask&8)?&other:&door;
  CSurvivorRescue::OnDoorOpening(opened,&actor);
  bool ab=allowed&&opened==&door;bool cc=allowed&&opened==&other;
  assert(a.calls==(ab?1:0)&&b.calls==(ab?1:0)&&c.calls==(cc?1:0)&&d.calls==0);
  assert(a.m_bDoorOpened==ab&&b.m_bDoorOpened==ab&&c.m_bDoorOpened==cc&&d.m_bDoorOpened==ab);
  assert(manager.fires==(allowed&&manager.enabled?1:0));
  if(ab) assert(a.credited==(actor.alive?&actor:nullptr));
  CSurvivorRescue::OnDoorOpening(opened,&actor);assert(a.calls==(ab?1:0)&&b.calls==(ab?1:0)&&c.calls==(cc?1:0));
 }
 printf("PASS: %d extracted recovery gate combinations, 16 extracted door dispatch combinations, repeated events and missing event manager event. Engine methods are stubs.\n", recoveryCases);
}
'''

setup = r'C:\Program Files\Microsoft Visual Studio\2022\Community\VC\Auxiliary\Build\vcvars64.bat'
with tempfile.TemporaryDirectory(prefix='defib_rescue_', dir=root / 'porting/tests') as temp:
    work = Path(temp)
    (work / 'probe.cpp').write_text(fixture, encoding='utf-8')
    command = work / 'check.cmd'
    command.write_text(f'@echo off\ncall "{setup}" >nul\nif errorlevel 1 exit /b 1\ncl /nologo /EHsc /std:c++17 probe.cpp /Fe:probe.exe\nif errorlevel 1 exit /b 1\nprobe.exe\n', encoding='ascii')
    subprocess.run(['cmd.exe', '/d', '/c', str(command)], cwd=work, check=True)
