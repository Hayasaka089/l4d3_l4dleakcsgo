"""Compile and exercise the real nav functions with deterministic trace fixtures.

Only engine dependencies are stubbed. The blocking and area-selection functions
are extracted verbatim, including their TERROR/CSTRIKE15 preprocessor branches.
No BSP/NAV data is changed, and the game is not launched.
"""
from pathlib import Path
import argparse
import subprocess
import tempfile

ROOT = Path(__file__).resolve().parents[2]
parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument('--expect-failure', action='store_true', help='Reproduce the pre-fix Terror failure')
args = parser.parse_args()


def function(path, signature):
    raw = path.read_bytes()
    try:
        text = raw.decode('utf-8')
    except UnicodeDecodeError:
        text = raw.decode('cp1252')
    start = text.index(signature)
    opening = text.index('{', start)
    depth, end = 1, opening + 1
    while depth:
        depth += (text[end] == '{') - (text[end] == '}')
        end += 1
    return text[start:end] + '\n'


functions = '\n'.join([
    function(ROOT/'game/server/nav_area.cpp', 'bool CNavArea::IsBlocked('),
    function(ROOT/'game/server/nav_area.cpp', 'void CNavArea::UpdateBlocked('),
    function(ROOT/'game/server/nav_mesh.cpp', 'void CNavMesh::UpdateBlockedAreas('),
    function(ROOT/'game/server/nav_mesh.cpp', 'CNavArea *CNavMesh::GetNavArea( CBaseEntity'),
    function(ROOT/'game/server/nav_mesh.cpp', 'CNavArea *CNavMesh::GetNearestNavArea( CBaseEntity'),
    function(ROOT/'game/server/basecombatcharacter.cpp', 'void CBaseCombatCharacter::UpdateLastKnownArea('),
    function(ROOT/'game/server/basecombatcharacter.cpp', 'bool CBaseCombatCharacter::IsAreaTraversable('),
    function(ROOT/'game/server/basecombatcharacter.cpp', 'void CBaseCombatCharacter::ClearLastKnownArea('),
])

prefix = r'''
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <vector>
#define VPROF(...) ((void)0)
#define VPROF_BUDGET(...) ((void)0)
#define SNPROF(...) ((void)0)
#define MAX(a,b) (((a)>(b))?(a):(b))
#define MIN(a,b) (((a)<(b))?(a):(b))
#define FOR_EACH_VEC(v,i) for(int i=0;i<(v).Count();++i)
#define CHECK(condition) do { if(!(condition)) { std::printf("FAIL line %d: %s\n",__LINE__,#condition); return 1; } } while(0)
constexpr int TEAM_ANY=-2, TEAM_INVALID=-1, TEAM_SURVIVOR=2, TEAM_ZOMBIE=3, MAX_NAV_TEAMS=2;
constexpr unsigned NAV_MESH_NAV_BLOCKER=0x80000000u, NAV_MESH_BLOCKED_PROPDOOR=0x10000000u, NAV_MESH_NAV_BLOCKER_AFFECTS_FLOW=0x08000000u;
constexpr int COLLISION_GROUP_PLAYER_MOVEMENT=1, COLLISION_GROUP_NONE=0;
constexpr int WALK_THRU_PROP_DOORS=1, WALK_THRU_DOORS=2, WALK_THRU_BREAKABLES=4, MASK_NPCSOLID_BRUSHONLY=8;
constexpr float HalfHumanHeight=35.5f, HalfHumanWidth=16, StepHeight=18;
constexpr int GETNAVAREA_CHECK_LOS=1, GETNAVAREA_ALLOW_BLOCKED_AREAS=2, GETNAVAREA_CHECK_GROUND=4;
struct Vector { float x=0,y=0,z=0; Vector()=default; Vector(float a,float b,float c):x(a),y(b),z(c){} void Init(float a,float b,float c){x=a;y=b;z=c;} };
const Vector VEC_DUCK_HULL_MAX(16,16,55);
struct Extent { Vector lo,hi; };
struct trace_t { bool startsolid=false; float fraction=1; Vector endpos; };
bool traceSolid=false; int traceCount=0, overlayCount=0;
struct CTraceFilterWalkableEntities { CTraceFilterWalkableEntities(void*,int,int){} };
void UTIL_TraceHull(Vector,Vector,Vector,Vector,int,CTraceFilterWalkableEntities*,trace_t* t){t->startsolid=traceSolid;++traceCount;}
void UTIL_TraceLine(Vector,Vector end,int,void*,int,trace_t* t){t->fraction=1;t->endpos=end;}
namespace NDebugOverlay { void Box(Vector,Vector,Vector,int,int,int,int,float){++overlayCount;} }
struct ConVar { bool value=false; bool GetBool()const{return value;} } DebugZombieBreakables, nav_blockers_can_affect_flow;
struct { float GetFloat() const { return 4.0f; } } z_last_area_update_tolerance;
struct Timer { bool elapsed=true; bool IsElapsed()const{return elapsed;} void Start(float){elapsed=false;} };
struct IGameEvent { void SetInt(const char*,int){} };
struct Events { IGameEvent event; int count=0; IGameEvent* CreateEvent(const char*){return &event;} void FireEvent(IGameEvent*){++count;} } events;
Events* gameeventmanager=&events;
template<class T> struct List {
    std::vector<T> values;
    int Count()const{return static_cast<int>(values.size());}
    T& operator[](int i){return values[i];} const T& operator[](int i)const{return values[i];}
};
struct CNavArea;
struct CBaseCombatCharacter;
struct CBaseEntity {
    int team=TEAM_ZOMBIE; Vector origin;
    CBaseEntity* ground=nullptr;
    bool world=false;
    const Vector& GetAbsOrigin()const{return origin;}
    CBaseEntity* GetGroundEntity()const{return ground;}
    bool IsWorld()const{return world;}
    int GetTeamNumber()const{return team;}
    int entindex()const{return 1;}
    CBaseCombatCharacter* MyCombatCharacterPointer(){return nullptr;}
};
struct MoveMonitor {
    Vector origin;
    float tolerance=0;
    bool IsMarkSet() const { return tolerance>0; }
    void ClearMark() { tolerance=0; }
    void SetMark(const CBaseEntity* entity,float range) {
        origin=entity->GetAbsOrigin();
        tolerance=range;
    }
    bool TargetMoved(const CBaseEntity* entity) const {
        const Vector& current=entity->GetAbsOrigin();
        float dx=current.x-origin.x, dy=current.y-origin.y, dz=current.z-origin.z;
        return dx*dx+dy*dy+dz*dz>tolerance*tolerance;
    }
};
struct CBaseCombatCharacter : CBaseEntity {
    CNavArea* m_lastNavArea=nullptr;
    MoveMonitor m_NavAreaUpdateMonitor;
    int m_registeredNavTeam=TEAM_INVALID, areaChanges=0;
    CNavArea *entered=nullptr, *left=nullptr;
    CNavArea* GetLastKnownArea()const{return m_lastNavArea;}
    void UpdateLastKnownArea();
    void ClearLastKnownArea();
    bool IsAreaTraversable(const CNavArea*)const;
    void OnNavAreaChanged(CNavArea* next,CNavArea* previous){++areaChanges;entered=next;left=previous;}
};
struct TerrorNavArea { static constexpr unsigned NAV_PLAYERCLIP=0x40000; };
struct CNavArea {
    unsigned m_attributeFlags=0; int m_id=1; bool m_isBlocked[MAX_NAV_TEAMS]={false,false};
    Timer m_blockedTimer; int updates=0, blockerChecks=0;
    int occupants[MAX_NAV_TEAMS]={0,0}, enters=0, exits=0;
    bool IsBlocked(int team,bool ignoreNavBlockers=false)const;
    void UpdateBlocked(bool force=false,int team=TEAM_ANY);
    void UpdateBlockedFromNavBlockers(){++blockerChecks;}
    Vector GetCenter()const{return Vector();}
    float GetSizeX()const{return 100;} float GetSizeY()const{return 100;}
    int GetID()const{return 1;} float GetZ(Vector)const{return 0;}
    bool IsOverlapping(Vector)const{return true;}
    void IncrementPlayerCount(int team,int){++occupants[team%MAX_NAV_TEAMS];}
    void DecrementPlayerCount(int team,int){--occupants[team%MAX_NAV_TEAMS];}
    void OnEnter(CBaseEntity*,CNavArea*){++enters;}
    void OnExit(CBaseEntity*,CNavArea*){++exits;}
};
using NavAreaVector=List<CNavArea*>;
struct CNavMesh {
    List<CNavArea*> m_blockedAreas;
    mutable List<NavAreaVector> m_grid;
    int m_gridSizeX=1, blockedEvents=0, unblockedEvents=0;
    bool generating=false;
    CNavArea* fallbackArea=nullptr;
    mutable int fallbackTeam=TEAM_INVALID;
    CNavMesh(){m_grid.values.resize(1);}
    void UpdateBlockedAreas();
    bool IsGenerating()const{return generating;}
    CNavArea* GetNavArea(CBaseEntity*,int,float=120)const;
    CNavArea* GetNearestNavArea(CBaseEntity*,int,float)const;
    CNavArea* GetNearestNavArea(const Vector&,bool,float,bool,bool,int team=TEAM_ANY)const{
        fallbackTeam=team;
        return fallbackArea && !fallbackArea->IsBlocked(team)?fallbackArea:nullptr;
    }
    CNavArea* GetNearestNavArea(const Vector& pos,bool anyZ,float distance,bool los,bool ground,
                                bool,int team)const{
        return GetNearestNavArea(pos,anyZ,distance,los,ground,team);
    }
    void OnAreaBlocked(CNavArea* a){++blockedEvents;auto& v=m_blockedAreas.values;if(std::find(v.begin(),v.end(),a)==v.end())v.push_back(a);}
    void OnAreaUnblocked(CNavArea* a){++unblockedEvents;auto& v=m_blockedAreas.values;v.erase(std::remove(v.begin(),v.end(),a),v.end());}
    CNavArea* GetMarkedArea(){return nullptr;}
    int WorldToGridX(float)const{return 0;} int WorldToGridY(float)const{return 0;}
};
CNavMesh mesh; CNavMesh* TheNavMesh=&mesh;
'''

tests = r'''
int main(){
    CNavArea empty;
    traceSolid=false;
    empty.UpdateBlocked(true);
#ifdef TERROR
    CHECK(!empty.IsBlocked(TEAM_ANY)); // force means recheck, not force-block.
#else
    CHECK(empty.IsBlocked(TEAM_ANY)); // Native CS:GO policy remains unchanged.
#endif
    mesh.m_blockedAreas.values.clear();
    CNavArea solid;
    traceSolid=true;
    solid.UpdateBlocked(true,TEAM_ZOMBIE);
    CHECK(solid.IsBlocked(TEAM_ZOMBIE));
    CHECK(!solid.IsBlocked(TEAM_SURVIVOR));
    traceSolid=false; solid.m_blockedTimer.elapsed=true;
    DebugZombieBreakables.value=true;
    solid.UpdateBlocked(false);
#ifdef TERROR
    CHECK(!solid.IsBlocked(TEAM_ANY)); // Debug drawing cannot keep an area blocked.
    CHECK(overlayCount>0);
#endif
    DebugZombieBreakables.value=false;
    CNavArea explicitBlocker;
    explicitBlocker.m_attributeFlags=NAV_MESH_NAV_BLOCKER;
    explicitBlocker.m_isBlocked[TEAM_ZOMBIE%2]=true;
    int traces=traceCount;
    explicitBlocker.UpdateBlocked(true);
    CHECK(traceCount==traces && explicitBlocker.blockerChecks==1);
    CHECK(explicitBlocker.IsBlocked(TEAM_ZOMBIE));
    CHECK(!explicitBlocker.IsBlocked(TEAM_ZOMBIE,true));
    CNavArea door;
    door.m_attributeFlags=NAV_MESH_BLOCKED_PROPDOOR;
    door.m_isBlocked[TEAM_ZOMBIE%2]=true;
    door.UpdateBlocked(true);
    CHECK(door.IsBlocked(TEAM_ZOMBIE));

    CNavArea teamArea;
    teamArea.m_isBlocked[TEAM_SURVIVOR%2]=true;
    mesh.m_grid[0].values={&teamArea};
    CBaseEntity infected; infected.team=TEAM_ZOMBIE;
    CBaseEntity survivor; survivor.team=TEAM_SURVIVOR;
#ifdef TERROR
    CHECK(mesh.GetNavArea(&infected,0,100)==&teamArea);
#else
    CHECK(mesh.GetNavArea(&infected,0,100)==nullptr);
#endif
    CHECK(mesh.GetNavArea(&survivor,0,100)==nullptr);
    CHECK(mesh.GetNavArea(&survivor,GETNAVAREA_ALLOW_BLOCKED_AREAS,100)==&teamArea);
    teamArea.m_isBlocked[TEAM_ZOMBIE%2]=true;
    CHECK(mesh.GetNavArea(&infected,0,100)==nullptr);

    // Areas remove themselves from the update list when their trace is clear.
    CNavArea previouslyBlocked[8]; mesh.m_blockedAreas.values.clear();
    for(auto& area:previouslyBlocked){area.m_isBlocked[0]=area.m_isBlocked[1]=true;mesh.OnAreaBlocked(&area);}
    mesh.UpdateBlockedAreas();
#ifdef TERROR
    CHECK(mesh.m_blockedAreas.Count()==0); // Visit every original entry once.
    for(auto& area:previouslyBlocked)CHECK(!area.IsBlocked(TEAM_ANY));
#else
    CHECK(mesh.m_blockedAreas.Count()==4); // Original forward-iteration policy.
#endif

    CNavArea start, destination;
    mesh.m_grid[0].values={&start};
    CBaseCombatCharacter common;
    common.UpdateLastKnownArea();
#ifdef TERROR
    CHECK(common.GetLastKnownArea()==&start); // A spawned common must enter the nav mesh.
    CHECK(start.occupants[TEAM_ZOMBIE%2]==1 && start.enters==1);
    common.UpdateLastKnownArea();
    CHECK(common.areaChanges==1 && start.enters==1); // No duplicate registration.
    mesh.m_grid[0].values={&destination};
    common.UpdateLastKnownArea();
    CHECK(common.GetLastKnownArea()==&start); // Short movements reuse the cached area.
    CBaseEntity movingPlatform;
    common.ground=&movingPlatform;
    common.UpdateLastKnownArea(); // Moving ground forces a fresh query at the same position.
    CHECK(common.GetLastKnownArea()==&destination);
    CHECK(common.left==&start && common.entered==&destination);
    CHECK(start.occupants[TEAM_ZOMBIE%2]==0 && start.exits==1);
    CHECK(destination.occupants[TEAM_ZOMBIE%2]==1 && destination.enters==1);
    mesh.generating=true;
    common.UpdateLastKnownArea();
    CHECK(common.GetLastKnownArea()==nullptr && common.m_registeredNavTeam==TEAM_INVALID);
    CHECK(destination.occupants[TEAM_ZOMBIE%2]==0 && destination.exits==1);
    mesh.generating=false;
#else
    CHECK(common.GetLastKnownArea()==nullptr); // Original CS player owns its nav update.
#endif

    // No directly overlapping area: nearest-area fallback must retain the team.
    mesh.m_grid[0].values.clear();
    CNavArea fallback;
    fallback.m_isBlocked[TEAM_SURVIVOR%2]=true;
    mesh.fallbackArea=&fallback;
#ifdef TERROR
    CHECK(mesh.GetNearestNavArea(&infected,GETNAVAREA_CHECK_GROUND,50)==&fallback);
    CHECK(mesh.fallbackTeam==TEAM_ZOMBIE);
#else
    CHECK(mesh.GetNearestNavArea(&infected,GETNAVAREA_CHECK_GROUND,50)==nullptr);
    CHECK(mesh.fallbackTeam==TEAM_ANY);
#endif
    CHECK(mesh.GetNearestNavArea(&survivor,GETNAVAREA_CHECK_GROUND,50)==nullptr);
    std::puts("nav blocking, team lookup, NPC area registration and update-list production functions passed");
}
'''

setup = Path('C:/Program Files/Microsoft Visual Studio/2022/Community/VC/Auxiliary/Build/vcvars64.bat')
with tempfile.TemporaryDirectory(prefix='nav_blocking_', dir=ROOT/'porting/tests') as folder:
    work = Path(folder)
    (work/'nav_test.cpp').write_text(prefix + functions + tests, encoding='utf-8')
    for configuration in ('terror', 'original_csgo'):
        defines = '/DCSTRIKE15 /DCSTRIKE_DLL /DTERROR' if configuration == 'terror' else '/DCSTRIKE15 /DCSTRIKE_DLL'
        command = work/'check.cmd'
        command.write_text(
            f'@echo off\ncall "{setup}" >nul\nif errorlevel 1 exit /b 1\n'
            f'cl /nologo /EHsc /std:c++17 {defines} nav_test.cpp /Fe:nav_test.exe\n'
            'if errorlevel 1 exit /b 1\nnav_test.exe\n', encoding='ascii')
        result = subprocess.run(['cmd.exe', '/d', '/c', str(command)], cwd=work,
                                stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True)
        print(configuration, result.stdout, flush=True)
        if args.expect_failure and configuration == 'terror':
            assert result.returncode != 0 and 'FAIL line' in result.stdout, result.stdout
            print('Reproduced the pre-fix Terror regression in the real function.')
            break
        assert result.returncode == 0, result.stdout
