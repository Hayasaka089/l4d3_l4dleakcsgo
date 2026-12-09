"""Execute the shared special-infected visibility filter and audit LOS callers."""
from pathlib import Path
import re
import shutil
import subprocess
import tempfile

root = Path(__file__).resolve().parents[2]
behavior = root / 'game/server/terror/InfectedBot/behavior'
expected = {'boomer_attack':1, 'boomer_behavior':1, 'boomer_vomit':3,
            'charger_behavior':1, 'charger_charge_at_victim':1,
            'hunter_attack':1, 'hunter_behavior':1, 'hunter_lunge_at_victim':1,
            'smoker_attack':1, 'spitter_behavior':1}
for name, count in expected.items():
    s = (behavior / (name + '.cpp')).read_text()
    calls = re.findall(r'UTIL_TraceLine\([^;]+?MASK_SHOT\s*,\s*&filter\s*,\s*&\w+\s*\);', s)
    assert len(calls) == count, name
    assert 'CSpecialInfectedSightTraceFilter filter( me, COLLISION_GROUP_NONE );' in s
    assert not re.search(r'MASK_SHOT\s*,\s*me\s*,', s), name
jockey = (behavior / 'jockey_behavior.cpp').read_text()
assert jockey.count('IsLeapArcClear(') == 2
assert jockey.index('IsLeapArcClear( victim, forward') < jockey.index('leap->OnButtonPressed()')
charger = (behavior / 'charger_charge_at_victim.cpp').read_text()
assert 'MASK_PLAYERSOLID' in charger and 'IsChargerLaneBlocked(' in charger
assert charger.index('corridor.startsolid') < charger.index('charge->OnButtonPressed()')
header = (root / 'game/server/terror/InfectedBot/boss_zombie_player_bot.h').read_text()
body = 'class CSpecialInfectedSightTraceFilter' + header.split(
    'class CSpecialInfectedSightTraceFilter', 1
)[1].split('class BossZombiePlayerBot', 1)[0]
stub = r'''
#include <assert.h>
#include <string.h>
#define OVERRIDE override
enum { TEAM_ZOMBIE=3, TEAM_SURVIVOR=2, COLLISION_GROUP_NONE=0 };
struct IHandleEntity { virtual ~IHandleEntity(){} bool base=true; };
struct CBaseEntity: IHandleEntity {
 const char* classname; int team;
 CBaseEntity(const char* name,int t):classname(name),team(t) {}
 int GetTeamNumber(){return team;}
};
CBaseEntity* EntityFromEntityHandle(IHandleEntity* h){return dynamic_cast<CBaseEntity*>(h);}
bool FClassnameIs(CBaseEntity* e,const char* c){return strcmp(e->classname,c)==0;}
struct CTraceFilterSimple {
 const IHandleEntity* skip;
 CTraceFilterSimple(const IHandleEntity* e,int):skip(e){}
 virtual bool ShouldHitEntity(IHandleEntity* h,int){return h && h!=skip && h->base;}
};
'''
cases = r'''
int main(){
 CBaseEntity bot("player", TEAM_ZOMBIE);
 CSpecialInfectedSightTraceFilter f(&bot,COLLISION_GROUP_NONE);
 CBaseEntity common("infected", TEAM_ZOMBIE), otherCommon("infected", TEAM_SURVIVOR),
 door("prop_door_rotating", 0), wall("worldspawn", 0), prop("prop_physics", 0),
 survivor("player", TEAM_SURVIVOR), denied("player", TEAM_SURVIVOR);
 IHandleEntity staticProp;
 denied.base=false;
 for(int i=0;i<100;++i) assert(!f.ShouldHitEntity(&common,1));
 assert(f.ShouldHitEntity(&otherCommon,1));
 assert(f.ShouldHitEntity(&door,1)); assert(f.ShouldHitEntity(&wall,1));
 assert(f.ShouldHitEntity(&prop,1)); assert(f.ShouldHitEntity(&survivor,1));
 assert(f.ShouldHitEntity(&staticProp,1)); assert(!f.ShouldHitEntity(&bot,1));
 assert(!f.ShouldHitEntity(&denied,1)); assert(!f.ShouldHitEntity(nullptr,1));
}
'''
compiler = shutil.which('clang++') or shutil.which('g++')
assert compiler, 'C++ compiler unavailable'
with tempfile.TemporaryDirectory() as d:
    path = Path(d)/'fixture.cpp'
    exe = Path(d)/'fixture.exe'
    path.write_text(stub+body+cases)
    subprocess.run([compiler,'-std=c++17',str(path),'-o',str(exe)],check=True)
    subprocess.run([str(exe)],check=True)
print('PASS: special LOS consumers, extracted filter, static props, solid blockers and leap/charge guards; runtime pending')
