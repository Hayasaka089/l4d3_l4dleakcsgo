from pathlib import Path
import subprocess,tempfile
root=Path.cwd()
def fn(path,sig):
 s=(root/path).read_text(encoding='latin1');a=s.index(sig);i=s.index('{',a)+1;depth=1
 while depth:
  depth+=(s[i]=='{')-(s[i]=='}');i+=1
 return s[a:i]
base='game/shared/terror/weapons/base_backpack_item.cpp'
player='game/server/terror/TerrorPlayer.cpp'
lesson='game/client/c_baselesson.cpp'
stop=fn(player,'void CTerrorPlayer::StopUseActions()')
cancel=fn(base,'void CBaseBackpackItem::CancelAction()')
complete=fn(base,'void CBaseBackpackItem::PrepareActionCompletion(')
end=fn(base,'static void EndBackpackOwnerAction(')
text=r'''
#include <assert.h>
#include <stdio.h>
#include <stddef.h>
#undef NULL
#define NULL nullptr
enum{USE_ACTION_NONE=0,PLAYERANIMEVENT_STOP_USE_ACTION=1,MAX_WEAPONS=8};
template<class T> struct CHandle{T* p=nullptr; CHandle(){} CHandle(T* x):p(x){} T* Get()const{return p;} operator T*()const{return p;} T* operator->()const{return p;} CHandle& operator=(T* x){p=x;return *this;}};
struct Entity{virtual ~Entity(){}};
template<class T> struct Net {T v{};void Set(T x){v=x;} T Get()const{return v;} operator T()const{return v;}};
struct CTerrorPlayer;
struct Weapon:Entity{};
struct CTerrorPlayer:Entity {
 Net<CHandle<Entity>> m_useActionOwner,m_useActionTarget;Net<int> m_iCurrentUseAction;
 Weapon* inventory[MAX_WEAPONS]{};float progress=0;int anims=0;
 int GetCurrentUseAction()const{return m_iCurrentUseAction.Get();}
 void DoAnimationEvent(int,int){++anims;}
 void SetProgressBarTime(float p){progress=p;}
 Weapon* GetWeapon(int i){return inventory[i];}
 void StopUseActions();
};
CTerrorPlayer* ToTerrorPlayer(CHandle<Entity> e){return dynamic_cast<CTerrorPlayer*>(e.Get());}
struct Timer{bool running=true;void Invalidate(){running=false;}};
struct Globals{float curtime=99;} globals,*gpGlobals=&globals;
struct CBaseBackpackItem:Weapon{
 CTerrorPlayer *owner; CHandle<CTerrorPlayer> m_hActionTarget;
 Net<bool> m_bPerformingAction;Timer m_actionTimer;int action;bool m_bHealingOther=true;float m_flNextPrimaryAttack=100,m_flNextSecondaryAttack=100;
 int cancels=0,success=0;bool reenter=false;
 CBaseBackpackItem(CTerrorPlayer* o,CTerrorPlayer* t,int a):owner(o),m_hActionTarget(t),action(a){m_bPerformingAction.Set(true);}
 int GetUseAction()const{return action;}bool IsPerformingAction()const{return m_bPerformingAction.Get();}
 CTerrorPlayer* GetActionTarget()const{return m_hActionTarget.Get();}CTerrorPlayer* GetTerrorPlayerOwner(){return owner;}
 void OnStopAction(bool ok){assert(!m_bPerformingAction.Get()&&!m_actionTimer.running);if(ok)++success;else{++cancels;assert(m_hActionTarget.Get());if(reenter)owner->StopUseActions();}}
 void CancelAction();void PrepareActionCompletion(CTerrorPlayer*);
};
'''
text+=end+'\n'+stop+'\n'+cancel+'\n'+complete+'\n'
text+=r'''
void begin(CTerrorPlayer& o,CTerrorPlayer& t,CBaseBackpackItem& w,int a){
 o.inventory[4]=&w;o.m_useActionOwner.Set(&o);o.m_useActionTarget.Set(&t);o.m_iCurrentUseAction.Set(a);o.progress=5;
 t.m_useActionOwner.Set(&o);t.m_useActionTarget.Set(&t);t.m_iCurrentUseAction.Set(a);t.progress=5;
}
int main(){
 int count=0;
 for(int a=1;a<=6;++a)for(int other=0;other<2;++other)for(int victim=0;victim<2;++victim)for(int reenter=0;reenter<2;++reenter)for(int repeat=0;repeat<20;++repeat){
  CTerrorPlayer owner,friend_;CTerrorPlayer& target=other?friend_:owner;
  CBaseBackpackItem w(&owner,&target,a);w.reenter=reenter;begin(owner,target,w,a);
  (victim?target:owner).StopUseActions();
  assert(!w.IsPerformingAction()&&!w.m_actionTimer.running&&w.cancels==1&&w.success==0);
  assert(!w.GetActionTarget()&&owner.GetCurrentUseAction()==0&&target.GetCurrentUseAction()==0);
  assert(owner.progress==0&&target.progress==0);w.CancelAction();assert(w.cancels==1);
  ++count;
 }
 for(int a=1;a<=6;++a)for(int other=0;other<2;++other){
  CTerrorPlayer owner,friend_;CTerrorPlayer& target=other?friend_:owner;
  CBaseBackpackItem w(&owner,&target,a);begin(owner,target,w,a);
  w.PrepareActionCompletion(&owner);
  assert(w.success==1&&w.cancels==0&&!w.IsPerformingAction()&&!w.m_actionTimer.running);
  assert(w.GetActionTarget()==&target&&owner.GetCurrentUseAction()==0&&target.GetCurrentUseAction()==0);++count;
 }
 printf("PASS: %d paired-action cancellation/completion scenarios\n",count);
}
'''
with tempfile.TemporaryDirectory() as td:
 p=Path(td)/'check.cpp';p.write_text(text);exe=Path(td)/'check.exe'
 subprocess.run(['clang++','-std=c++17',str(p),'-o',str(exe)],check=True)
 subprocess.run([str(exe)],check=True)
s=(root/lesson).read_text(encoding='latin1')
section=s.split('case LESSON_ACTION_WEAPON_HAS:',1)[1].split('case LESSON_ACTION_GET_ACTIVE_WEAPON_SLOT:',1)[0]
assert 'WeaponCount()' in section and 'ARRAYSIZE( survivor->m_AddonModelWeaponIDs )' in section
assert 'GetTerrorWeaponInfoByID( id )' in section and 'info->szClassName' in section
assert 'weapon_pain_pills' not in section and 'weapon_adrenaline' not in section
print('PASS: generic inventory/holstered registry path, no item-specific branch')

