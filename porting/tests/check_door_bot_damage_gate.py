"""Execute the production physics-prop damage admission gate in isolation."""
from pathlib import Path
import re
import shutil
import subprocess
import tempfile

root = Path(__file__).resolve().parents[2]
props = (root / 'game/server/props.cpp').read_text(encoding='utf-8-sig')
claw = (root / 'game/shared/terror/claw.cpp').read_text(encoding='utf-8-sig')
base = props.split('int CBreakableProp::OnTakeDamage(', 1)[1]
# Extract the actual statements, including the minimum-damage admission.
gate = base[base.index('CTakeDamageInfo info = inputInfo;'):base.index('if (!PassesDamageFilter( info ))')]
assert 'hingedBreakableDoor' in gate and 'info.SetDamage( 0.0f )' in gate
door = props.split('int CPropDoorRotatingBreakable::OnTakeDamage(', 1)[1]
assert re.search(r'if\s*\(\s*!m_bBreakable\s*\)\s*return 0;', door)
assert 'BaseClass::OnTakeDamage( subInfo )' in door
hit = claw.split('void CClaw::OnHit(', 1)[1].split('bool CClaw::CanBeSelected', 1)[0]
assert re.search(r'if\s*\([^\n]*FClassnameIs\(\s*target,\s*"prop_door_rotating"\s*\)[^\n]*\)\s*\{[^}]*target->TakeDamage\(\s*info\s*\)', hit), 'Direct door damage missing'
killed = props.split('void CPropDoorRotatingBreakable::Event_Killed(', 1)[1].split('int CPropDoorRotatingBreakable::OnTakeDamage(', 1)[0]
assert 'while ( targetDamageState > m_currentDamageState )' in killed
assert 'te->PhysicsProp(' in killed and 'SetModel(' in killed
assert 'm_OnBreak.FireOutput(' in killed and 'BaseClass::Event_Killed(' in killed

stub = r'''
#include <cassert>
#include <cstring>
#define TERROR 1
enum { PHYSICS_MULTIPLAYER_AUTODETECT=0, PHYSICS_MULTIPLAYER_SOLID=1 };
struct CBaseEntity { virtual ~CBaseEntity(){} const char* classname="prop_physics"; };
struct CTerrorPlayer : CBaseEntity { bool bot=false; bool infected=false; bool IsBot(){return bot;} };
CTerrorPlayer* ToTerrorPlayer(CBaseEntity* e){return dynamic_cast<CTerrorPlayer*>(e);}
bool FClassnameIs(CBaseEntity* e,const char* s){return std::strcmp(e->classname,s)==0;}
struct CTakeDamageInfo { CBaseEntity* attacker; float damage; CBaseEntity* GetAttacker() const{return attacker;} float GetDamage() const{return damage;} void SetDamage(float d){damage=d;} };
struct IPhysicsObject { bool asleep=true; bool IsAsleep(){return asleep;} };
struct CBreakableProp : CBaseEntity { int m_iPhysicsMode=PHYSICS_MULTIPLAYER_SOLID; float m_iMinHealthDmg=1; float health=100; bool recent=false; IPhysicsObject physics; bool hasPhysics=true; IPhysicsObject* VPhysicsGetObject(){return hasPhysics?&physics:nullptr;} bool HasPhysicsAttacker(float){return recent;} int OnTakeDamage(const CTakeDamageInfo& inputInfo); };
struct CPropDoorRotatingBreakable : CBreakableProp { CPropDoorRotatingBreakable(){classname="prop_door_rotating";} };
struct CPropDoorRotatingCheckpoint : CBreakableProp { CPropDoorRotatingCheckpoint(){classname="prop_door_rotating_checkpoint";} };
int CBreakableProp::OnTakeDamage(const CTakeDamageInfo& inputInfo){
'''
# Only the downstream health subtraction is simulated; the admission is real.
cases = r'''
health -= info.GetDamage(); return 1; }
int main(){
 CTerrorPlayer bot;bot.bot=true;bot.infected=true;
 CTerrorPlayer human;human.infected=true;
 CTakeDamageInfo hit{&bot,25};
 CPropDoorRotatingBreakable door;assert(door.OnTakeDamage(hit)==1 && door.health==75);
 door.recent=true;door.physics.asleep=false;assert(door.OnTakeDamage(hit)==1 && door.health==50);
 hit.attacker=&human;assert(door.OnTakeDamage(hit)==1 && door.health==25);
 CBreakableProp prop;hit.attacker=&bot;assert(prop.OnTakeDamage(hit)==0 && prop.health==100);
 hit.attacker=&human;assert(prop.OnTakeDamage(hit)==1 && prop.health==75);
 prop.recent=true;prop.physics.asleep=false;assert(prop.OnTakeDamage(hit)==0 && prop.health==75);
 prop.m_iPhysicsMode=PHYSICS_MULTIPLAYER_AUTODETECT;hit.attacker=&bot;assert(prop.OnTakeDamage(hit)==1 && prop.health==50);
 CPropDoorRotatingCheckpoint checkpoint;assert(checkpoint.OnTakeDamage(hit)==0 && checkpoint.health==100);
 CPropDoorRotatingBreakable wrongClass;wrongClass.classname="prop_door_rotating_checkpoint";assert(wrongClass.OnTakeDamage(hit)==0 && wrongClass.health==100);
 CBreakableProp wrongType;wrongType.classname="prop_door_rotating";assert(wrongType.OnTakeDamage(hit)==0 && wrongType.health==100);
 hit.damage=0;assert(door.OnTakeDamage(hit)==0 && door.health==25);
}
'''
with tempfile.TemporaryDirectory() as temp:
    path = Path(temp) / 'fixture.cpp'
    path.write_text(stub + '\n' + gate + '\n' + cases)
    exe = Path(temp) / 'fixture.exe'
    compiler = shutil.which('cl')
    if compiler:
        subprocess.run([compiler, '/nologo', '/EHsc', str(path), '/Fe:' + str(exe)], cwd=temp, check=True)
    else:
        compiler = shutil.which('g++') or shutil.which('clang++')
        if not compiler:
            raise RuntimeError('C++ compiler unavailable')
        flags = ['-D_ALLOW_COMPILER_AND_STL_VERSION_MISMATCH'] if 'clang' in Path(compiler).name.lower() else []
        subprocess.run([compiler, '-std=c++17', *flags, str(path), '-o', str(exe)], check=True)
    subprocess.run([str(exe)], check=True)
print('PASS: extracted door damage admission, physics-prop immunity, checkpoint class exclusion, direct claw dispatch and fragment source checks')
