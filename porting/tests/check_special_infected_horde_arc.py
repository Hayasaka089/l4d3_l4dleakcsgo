"""Compile the real special infected leap trace filter with representative blockers."""
from pathlib import Path
import shutil
import subprocess
import tempfile


ROOT = Path(__file__).resolve().parents[2]
source = (ROOT / 'game/server/terror/InfectedBot/boss_zombie_player_bot.cpp').read_text(encoding='utf-8-sig')
header = (ROOT / 'game/server/terror/InfectedBot/boss_zombie_player_bot.h').read_text(encoding='utf-8-sig')
filter_class = 'class CSpecialInfectedSightTraceFilter' + header.split(
    'class CSpecialInfectedSightTraceFilter', 1
)[1].split('class BossZombiePlayerBot', 1)[0]
arc_body = source.split('bool BossZombiePlayerBot::IsLeapArcClear', 1)[1].split(
    'bool BossZombiePlayerBot::ComputeLeapDirection', 1
)[0]
assert 'CSpecialInfectedSightTraceFilter obstacles( this, COLLISION_GROUP_PLAYER_MOVEMENT );' in arc_body
assert 'MASK_PLAYERSOLID, &obstacles, &arc' in arc_body
assert 'arc.m_pEnt == victim' in arc_body
assert 'arc.startsolid' in arc_body

mock = r'''
#include <cassert>
#include <cstring>
#define OVERRIDE override
enum { COLLISION_GROUP_PLAYER_MOVEMENT=8, TEAM_ZOMBIE=3, TEAM_SURVIVOR=2 };
struct IHandleEntity { virtual ~IHandleEntity() {} };
struct StaticProp : IHandleEntity {};
struct CBaseEntity : IHandleEntity {
    const char *name; int team;
    CBaseEntity(const char *n, int t): name(n), team(t) {}
    int GetTeamNumber() const { return team; }
};
CBaseEntity *EntityFromEntityHandle(IHandleEntity *handle) {
    return dynamic_cast<CBaseEntity *>(handle);
}
bool FClassnameIs(CBaseEntity *entity, const char *name) {
    return entity && std::strcmp(entity->name, name) == 0;
}
class CTraceFilterSimple {
public:
    const CBaseEntity *skip;
    CTraceFilterSimple(const CBaseEntity *entity, int) : skip(entity) {}
    virtual bool ShouldHitEntity(IHandleEntity *handle, int) {
        return handle != skip;
    }
};
'''
cases = r'''
int main() {
    CBaseEntity jockey("player", TEAM_ZOMBIE);
    CSpecialInfectedSightTraceFilter filter(&jockey, COLLISION_GROUP_PLAYER_MOVEMENT);
    CBaseEntity common("infected", TEAM_ZOMBIE);
    CBaseEntity uncommon("infected", TEAM_SURVIVOR);
    CBaseEntity survivor("player", TEAM_SURVIVOR);
    CBaseEntity otherSpecial("player", TEAM_ZOMBIE);
    CBaseEntity closedDoor("prop_door_rotating", TEAM_ZOMBIE);
    CBaseEntity wall("worldspawn", 0);
    CBaseEntity physics("prop_physics", 0);
    StaticProp staticProp;
    assert(!filter.ShouldHitEntity(&jockey, 0));
    assert(!filter.ShouldHitEntity(&common, 0));
    assert(filter.ShouldHitEntity(&uncommon, 0));
    assert(filter.ShouldHitEntity(&survivor, 0));
    assert(filter.ShouldHitEntity(&otherSpecial, 0));
    assert(filter.ShouldHitEntity(&closedDoor, 0));
    assert(filter.ShouldHitEntity(&wall, 0));
    assert(filter.ShouldHitEntity(&physics, 0));
    assert(filter.ShouldHitEntity(&staticProp, 0));
}
'''

with tempfile.TemporaryDirectory() as temp_dir:
    path = Path(temp_dir) / 'horde_arc.cpp'
    executable = Path(temp_dir) / 'horde_arc.exe'
    path.write_text(mock + '\n' + filter_class + '\n' + cases)
    compiler = shutil.which('cl')
    if compiler:
        subprocess.run([compiler, '/nologo', '/EHsc', str(path), '/Fe:' + str(executable)],
                       cwd=temp_dir, check=True)
    else:
        compiler = shutil.which('g++') or shutil.which('clang++')
        if not compiler:
            raise RuntimeError('No C++ compiler for horde arc fixture')
        flags = ['-D_ALLOW_COMPILER_AND_STL_VERSION_MISMATCH'] if 'clang' in Path(compiler).name.lower() else []
        subprocess.run([compiler, '-std=c++17', *flags, str(path), '-o', str(executable)],
                       cwd=temp_dir, check=True)
    subprocess.run([str(executable)], check=True)

print('PASS: common infected ignored by pounce feasibility; doors, world, survivor and props still block')
