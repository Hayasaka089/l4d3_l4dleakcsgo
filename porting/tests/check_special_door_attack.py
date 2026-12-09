"""Compile the in-class door-claw primitive and exercise the assault action contract."""
from pathlib import Path
import shutil
import subprocess
import tempfile

root = Path(__file__).resolve().parents[2]
cpp = (root / 'game/server/terror/InfectedBot/boss_zombie_player_bot.cpp').read_text()
assert not (root / 'game/server/terror/InfectedBot/special_door_attack.h').exists()
assert 'special_door_attack.h' not in cpp
navigation = cpp.split('void BossZombiePlayerBot::NavigateTo( const Vector &goal )', 1)[1]
assert 'TryClawBlockingDoor' not in navigation.split('bool BossZombiePlayerBot::IsLeapArcClear', 1)[0]
assert 'TryClawBlockingDoor( const Vector &goal )' in (root / 'game/server/terror/InfectedBot/boss_zombie_player_bot.h').read_text()
actions = root / 'game/server/terror/InfectedBot/behavior'
for zombie in ('boomer', 'smoker', 'hunter', 'charger', 'jockey', 'spitter'):
    behavior = (actions / f'{zombie}_behavior.cpp').read_text()
    assert 'TryClawBlockingDoor(' in behavior, f'{zombie} must own its door decision'
for zombie in ('boomer', 'smoker', 'hunter', 'charger'):
    for action in ('assault', 'attack'):
        assert 'TryClawBlockingDoor(' in (actions / f'{zombie}_{action}.cpp').read_text()
assert 'TryClawBlockingDoor(' not in (actions / 'tank_attack.cpp').read_text()
source = 'static bool IsSpecialClawDoor' + cpp.split('static bool IsSpecialClawDoor', 1)[1].split('void BossZombiePlayerBot::NavigateTo', 1)[0]
stub = r'''
#include <cassert>
#include <cmath>
#include <cstring>
#include <cstddef>
struct Vector { float x,y,z; Vector(float a=0,float b=0,float c=0):x(a),y(b),z(c){} Vector operator-(Vector v)const{return Vector(x-v.x,y-v.y,z-v.z);} Vector operator-()const{return Vector(-x,-y,-z);} Vector operator+(Vector v)const{return Vector(x+v.x,y+v.y,z+v.z);} Vector operator*(float f)const{return Vector(x*f,y*f,z*f);} float NormalizeInPlace(){float n=std::sqrt(x*x+y*y+z*z);if(n){x/=n;y/=n;z/=n;}return n;} };
enum { DAMAGE_YES=2, SF_BREAK_TRIGGER_ONLY=1, MASK_SHOT=1, COLLISION_GROUP_NONE=0 };
struct CBaseEntity { virtual ~CBaseEntity(){} const char* name="prop_door_rotating"; int m_takedamage=DAMAGE_YES, health=100; bool world=false, combat=false; bool IsWorld(){return world;} bool MyCombatCharacterPointer(){return combat;} int GetHealth(){return health;} };
bool FClassnameIs(CBaseEntity* e,const char* n){size_t s=std::strlen(n);return n[s-1]=='*'?std::strncmp(e->name,n,s-1)==0:std::strcmp(e->name,n)==0;}
struct CBreakable:CBaseEntity {bool breakable=true, trigger=false; bool IsBreakable(){return breakable;} bool HasSpawnFlags(int){return trigger;}};
struct CBasePropDoor:CBaseEntity {bool closed=true, closing=false; bool IsDoorClosed(){return closed;} bool IsDoorClosing(){return closing;}};
struct CBaseAbility {bool active=false,target=false;bool IsActive(){return active;}bool HasAbilityTarget(){return target;}};
struct CClaw:CBaseEntity {float m_flClawSwingStart=-1,m_flNextSecondaryAttack=0;float GetHullRadius(){return 3;}float GetMeleeReach(){return 52;}};
struct ILocomotion {bool climb=false,ladder=false;int faces=0;bool IsClimbingOrJumping(){return climb;}bool IsUsingLadder(){return ladder;}void FaceTowards(Vector){++faces;}};
struct IBody {enum {CRITICAL};int aims=0;void AimHeadTowards(Vector,int,float,void*,const char*){++aims;}};
struct Path {struct Segment { Vector pos; };};
struct MockPath {bool valid=false;Path::Segment seg;bool IsValid(){return valid;}const Path::Segment* GetCurrentGoal(){return &seg;}};
struct BossZombiePlayerBot:CBaseEntity {bool alive=true,ghost=false,stunned=false,stagger=false,getting=false,can=true,preparing=false,traversing=false;int presses=0,releases=0,movementReleases=0;ILocomotion mover;IBody body;CBaseAbility ability;CClaw claw;CBaseEntity* weapon=&claw;MockPath m_combatPath;bool IsAlive(){return alive;}bool IsGhost(){return ghost;}bool IsStunned(){return stunned;}bool IsStaggering(){return stagger;}bool IsGettingUp(){return getting;}bool CanAttack(){return can;}bool IsPreparingAbility(){return preparing;}bool IsTraversingPathLink(){return traversing;}ILocomotion* GetLocomotionInterface(){return &mover;}IBody* GetBodyInterface(){return &body;}CBaseAbility* GetCustomAbility(){return &ability;}CBaseEntity* GetActiveWeapon(){return weapon;}Vector EyePosition(){return Vector(0,0,64);}void EyeVectors(Vector* f){*f=Vector(1,0,0);}void ReleaseFireButton(){++releases;}void PressAltFireButton(float){++presses;}void ReleaseForwardButton(){++movementReleases;}void ReleaseBackwardButton(){++movementReleases;}void ReleaseLeftButton(){++movementReleases;}void ReleaseRightButton(){++movementReleases;}bool TryClawBlockingDoor(const Vector& goal);};
struct trace_t { CBaseEntity* m_pEnt;Vector endpos;};
CBaseEntity* obstacle=nullptr;bool aligned=true;float distance=30;
void UTIL_TraceHull(Vector start,Vector end,Vector,Vector,int,BossZombiePlayerBot*,int,trace_t* tr){assert(start.z==64 && end.z==64);tr->m_pEnt=distance<=end.x?obstacle:nullptr;tr->endpos=Vector(distance,0,64);}
bool WouldClawSwingHit(BossZombiePlayerBot*,CClaw*,CBaseEntity* door,Vector){return aligned && door==obstacle;}
struct Globals {float curtime=1;} globals;Globals* gpGlobals=&globals;
'''
cases = r'''
int main(){
 BossZombiePlayerBot bot; CBasePropDoor door; Vector goal(200,0,0); obstacle=&door;
 assert(bot.TryClawBlockingDoor(goal)); assert(bot.presses==1 && bot.releases==1 && bot.body.aims==1 && bot.movementReleases==4);
 bot.claw.m_flNextSecondaryAttack=2;assert(bot.TryClawBlockingDoor(goal));assert(bot.presses==1);
 bot.claw.m_flNextSecondaryAttack=0;aligned=false;assert(bot.TryClawBlockingDoor(goal));assert(bot.presses==1);
 aligned=true;bot.claw.m_flClawSwingStart=0;assert(bot.TryClawBlockingDoor(goal));assert(bot.presses==1);bot.claw.m_flClawSwingStart=-1;
 door.closed=false;assert(!bot.TryClawBlockingDoor(goal));door.closing=true;assert(bot.TryClawBlockingDoor(goal));assert(bot.presses==2);
 door.name="prop_door_rotating_checkpoint";assert(!bot.TryClawBlockingDoor(goal));door.name="prop_door_rotating";
 door.m_takedamage=0;assert(!bot.TryClawBlockingDoor(goal));door.m_takedamage=DAMAGE_YES;
 door.health=0;assert(!bot.TryClawBlockingDoor(goal));door.health=100;
 distance=60;assert(!bot.TryClawBlockingDoor(goal));distance=30;
 bot.ability.active=true;assert(!bot.TryClawBlockingDoor(goal));bot.ability.active=false;
 bot.ability.target=true;assert(!bot.TryClawBlockingDoor(goal));bot.ability.target=false;
 bot.preparing=true;assert(!bot.TryClawBlockingDoor(goal));bot.preparing=false;
 bot.can=false;assert(!bot.TryClawBlockingDoor(goal));bot.can=true;
 bot.mover.climb=true;assert(!bot.TryClawBlockingDoor(goal));bot.mover.climb=false;
 bot.mover.ladder=true;assert(!bot.TryClawBlockingDoor(goal));bot.mover.ladder=false;
 bot.ghost=true;assert(!bot.TryClawBlockingDoor(goal));bot.ghost=false;
 bot.traversing=true;assert(!bot.TryClawBlockingDoor(goal));bot.traversing=false;
 CBreakable brush;brush.name="func_door";brush.trigger=true;obstacle=&brush;assert(!bot.TryClawBlockingDoor(goal));brush.trigger=false;assert(bot.TryClawBlockingDoor(goal));
 brush.name="func_breakable";assert(!bot.TryClawBlockingDoor(goal));
 obstacle=nullptr;assert(!bot.TryClawBlockingDoor(goal));assert(bot.presses==3);
 obstacle=&door;bot.m_combatPath.valid=true;bot.m_combatPath.seg.pos=Vector(0,200,0);
 assert(!bot.TryClawBlockingDoor(goal));bot.m_combatPath.valid=false;
}
'''
with tempfile.TemporaryDirectory() as temp:
    path = Path(temp) / 'fixture.cpp'
    path.write_text(stub + '\n' + source + '\n' + cases)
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
print('PASS: class-owned door eligibility, path segment, reach, alignment, cooldown, and attack input')
