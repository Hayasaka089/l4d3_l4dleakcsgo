"""Retail ELF evidence and executable extraction of the Tank's hand geometry.

The harness scripts collision results; it does not emulate Source physics or
load a game map. No game binaries are built or deployed by this fixture.
"""
from pathlib import Path
import os
import shutil
import struct
import subprocess
import tempfile


ROOT = Path(__file__).resolve().parents[2]
RETAIL = Path("C:/ReverseEngineering/L4D2/Server")
elf = (RETAIL / "Binary/server.so").read_bytes()
native = (RETAIL / "Exports/server.so_ALL_decompiled.cpp").read_text(errors="replace")
source = (ROOT / "game/shared/terror/weapons/tankfist.cpp").read_text()


def call(site, target):
    assert elf[site] == 0xe8
    assert site + 5 + struct.unpack_from("<i", elf, site + 1)[0] == target


def u32(address):
    return struct.unpack_from("<I", elf, address)[0]


def cstring(address):
    return elf[address:elf.index(b"\0", address)]


# Select gesture sequences 44/45, prefer attachment then the corresponding
# bone, sweep the old and new hand, and write the new hand to the same member.
assert elf[0x54fbcf:0x54fbd5] == bytes.fromhex("83e82c83f801")
assert cstring(0xc40856) == b"ValveBiped.Bip01_R_Hand"
assert cstring(0xc4086e) == b"rhand"
assert cstring(0xc40874) == b"ValveBiped.Bip01_L_Hand"
assert cstring(0xc4088c) == b"lhand"
call(0x54fbfc, 0x5d17d0)
call(0x54fc5a, 0x5d1990)
call(0x54fc75, 0x5d1d80)
call(0x54fc16, 0x54ecc0)
assert elf[0x54fc20:0x54fc28] == bytes.fromhex("f30f118314180000")

# The exact trace filter is recoverable from the constructed vtable and RTTI.
assert u32(0x54ed84) == 0xc1f740
assert cstring(u32(u32(0xc1f740 - 4) + 4)) == b"30CTraceFilterSimpleListNoGhosts"
assert u32(0xc1f740) == 0x511130
filter_native = native.split("//===== FUN_00521130 @", 1)[1].split("//=====", 1)[0]
assert "0x558" in filter_native and "return uVar2 ^ 1;" in filter_native

# Both hulls and the competitive impact visibility line use MASK_SHOT_HULL.
for at in (0x54ef52, 0x54f1ac, 0x54f372):
    assert elf[at:at + 8] == bytes.fromhex("c74424080b400006"), hex(at)
call(0x54efbd, 0x6c1750)  # DidHitNonWorldEntity
assert elf[0x54efc2:0x54efca] == bytes.fromhex("84c00f8566020000")
assert elf[0x54f214:0x54f224] == bytes.fromhex(
    "80bd0affffff00750d80bd0bffffff00"
)
for site in (0x54f23e, 0x54ff18, 0x550e8e):
    call(site, 0x4f6790)
mode_native = native.split("//===== FUN_00506790 @", 1)[1].split("//=====", 1)[0]
assert '"playercontrolledzombies"' in mode_native and "0 < iVar2" in mode_native
call(0x54f434, 0x6c1730)  # DidHitWorld
assert elf[0x54f439:0x54f441] == bytes.fromhex("84c00f844f010000")
assert struct.unpack_from("<f", elf, 0xbeb0ac)[0] == 1.0

# Compile the actual production filter, hand-selection and trace decision
# blocks with minimal instrumented SDK stand-ins. Keep the extraction bounded
# so an accidental change in ownership or call ordering fails loudly.
filter_code = source.split("class TankSwingTraceFilter", 1)[1].split(
    "// Survivor branch", 1
)[0]
filter_code = "class TankSwingTraceFilter" + filter_code
normal = source.split("void CTankClaw::DoSwing()", 1)[1]
hand_code = normal.split("\tVector fist;", 1)[1].split("// A teleport/model reset", 1)[0]
trace_code = normal.split("const float radius = MAX( 0.0f, GetHullRadius() );", 1)[1].split("// World contacts", 1)[0]
trace_code = "const float radius = MAX( 0.0f, GetHullRadius() );" + trace_code
full_swing_code = "Vector fist;" + normal.split("\tVector fist;", 1)[1].split("#endif", 1)[0]
helper_code = source[source.index("static bool TankUsesLeftHand("):source.index("// Retail tankfist's trace filter")]
claw_source = (ROOT / "game/shared/terror/claw.cpp").read_text()
canonical_code = claw_source[claw_source.index("CBaseEntity *ClawDamageTarget("):].split("#endif", 1)[0]
math_source = (ROOT / "mathlib/mathlib_base.cpp").read_text()
angle_diff = "float AngleDiff(" + math_source.split("float AngleDiff(", 1)[1].split("float AngleDistance(", 1)[0]
assert "m_vecPreviousFist = fist;" in normal
assert normal.index("OnHit( tr, direction );", normal.index("// World contacts")) < normal.rindex(
    "m_vecPreviousFist = fist;"
)


PRELUDE = r"""
#include <assert.h>
#include <string.h>
#include <algorithm>
#include <cctype>
#include <cmath>
#include <limits>
#include <vector>
#define MAX(a,b) ((a)>(b)?(a):(b))
#define RAD2DEG(a) ((a)*57.29577951308232f)
#define DEG2RAD(a) ((a)*0.017453292519943295f)
float Square(float x) { return x*x; }
float Lerp(float f,float a,float b) { return a+(b-a)*f; }
int Q_stricmp(const char* a,const char* b) {
    for(; *a && *b; ++a,++b) {
        int d=std::tolower((unsigned char)*a)-std::tolower((unsigned char)*b);
        if(d) return d;
    }
    return (unsigned char)*a-(unsigned char)*b;
}
struct Vector {
    float x, y, z;
    Vector(float a=0,float b=0,float c=0):x(a),y(b),z(c){}
    Vector operator-() const { return Vector(-x,-y,-z); }
    Vector operator-(const Vector& v) const { return Vector(x-v.x,y-v.y,z-v.z); }
    bool operator==(const Vector& v) const { return x==v.x&&y==v.y&&z==v.z; }
    bool IsValid() const { return std::isfinite(x)&&std::isfinite(y)&&std::isfinite(z); }
    void Invalidate() { x=y=z=std::numeric_limits<float>::quiet_NaN(); }
    float LengthSqr() const { return x*x+y*y+z*z; }
};
const Vector vec3_origin;
struct QAngle { float y=0; };
const QAngle vec3_angle;
struct DebugToggle { bool GetBool() const { return false; } } z_show_swings;
namespace NDebugOverlay {
    void SweptBox(Vector,Vector,Vector,Vector,QAngle,int,int,int,int,float) {}
}
struct IHandleEntity {
    bool baseAllowed=true, staticProp=false;
    bool world=false, combat=false, marked=false, solid=true, infected=false;
    IHandleEntity* damageOwner=nullptr;
    virtual ~IHandleEntity() {}
    bool IsWorld() const { return world; }
    IHandleEntity* MyCombatCharacterPointer() { return combat?this:nullptr; }
    bool IsMarkedForDeletion() const { return marked; }
    bool IsSolid() const { return solid; }
};
using CBaseEntity=IHandleEntity;
bool FClassnameIs(const CBaseEntity* e,const char* name) {
    return e && e->infected && strcmp(name, "infected")==0;
}
CBaseEntity* GetSurvivorFallRagdollOwner(CBaseEntity* e) { return e && !e->marked ? e->damageOwner : nullptr; }
struct EHANDLE {
    CBaseEntity* p=nullptr;
    EHANDLE()=default;
    EHANDLE(CBaseEntity* e):p(e){}
    CBaseEntity* Get() const { return p; }
};
struct HandleList : std::vector<EHANDLE> {
    int Count() const { return (int)size(); }
    void AddToTail(CBaseEntity* e) { push_back(EHANDLE(e)); }
};
constexpr int COLLISION_GROUP_NONE=0;
constexpr int MASK_SHOT_HULL=0x0600400b;
#define OVERRIDE override
class CTraceFilterSimpleList {
public:
    explicit CTraceFilterSimpleList(int) {}
    std::vector<IHandleEntity*> ignored;
    void AddEntityToIgnore(IHandleEntity* h) { ignored.push_back(h); }
    virtual bool ShouldHitEntity(IHandleEntity* h,int) {
        return h && h->baseAllowed && std::find(ignored.begin(),ignored.end(),h)==ignored.end();
    }
};
struct StaticPropMgr {
    bool IsStaticProp(IHandleEntity* h) { return h->staticProp; }
} staticManager;
auto* staticpropmgr=&staticManager;
struct CAnimationLayer { int m_nSequence=0; };
constexpr int GESTURE_SLOT_ATTACK_AND_RELOAD=0;
struct AnimState {
    CAnimationLayer layer;
    bool hasLayer=true;
    CAnimationLayer* GetGestureSlotLayer(int slot) {
        assert(slot==GESTURE_SLOT_ATTACK_AND_RELOAD);
        return hasLayer ? &layer : nullptr;
    }
};
struct CTerrorPlayer : IHandleEntity {
    bool ghost=false, attachment=true, bone=true;
    bool invalidAttachment=false;
    const char* sequenceOverride=nullptr;
    Vector center=Vector(1,2,36), hand=Vector(10,20,30);
    QAngle eyeAngles;
    CBaseEntity* fallBody=nullptr;
    int invalidations=0, boneReads=0;
    const char* requestedAttachment=nullptr;
    const char* requestedBone=nullptr;
    AnimState state;
    AnimState* m_pTerrorAnimState=&state;
    CTerrorPlayer() { combat=true; }
    bool IsGhost() const { return ghost; }
    bool IsZombie() const { return infected; }
    CBaseEntity* GetSurvivorFallBody() const { return fallBody; }
    const char* GetSequenceName(int sequence) const {
        if(sequenceOverride) return sequenceOverride;
        return sequence==44 ? "Hulk_RunAttack2_layer" :
               sequence==45 ? "Hulk_RunAttack2_gesture" : "Hulk_RunAttack1_gesture";
    }
    void InvalidateBoneCache() { ++invalidations; }
    bool GetAttachment(const char* name,Vector& p,QAngle&) {
        requestedAttachment=name;
        if (!attachment) return false;
        p=hand;
        if(invalidAttachment) p.Invalidate();
        return true;
    }
    int LookupBone(const char* name) {
        requestedBone=name;
        return bone ? 5 : -1;
    }
    void GetBonePosition(int index,Vector& p,QAngle&) {
        assert(index==5); ++boneReads; p=Vector(11,21,31);
    }
    Vector EyePosition() const { return Vector(1,2,64); }
    Vector WorldSpaceCenter() const { return center; }
    QAngle EyeAngles() const { return eyeAngles; }
    void EyeVectors(Vector* direction) const {
        *direction=Vector(cosf(DEG2RAD(eyeAngles.y)),sinf(DEG2RAD(eyeAngles.y)),0);
    }
};
CTerrorPlayer* ToTerrorPlayer(CBaseEntity* e) { return dynamic_cast<CTerrorPlayer*>(e); }
CBaseEntity* EntityFromEntityHandle(IHandleEntity* h) { return h; }
struct CClaw {
    int fallbackCount=0;
    void DoSwing() { ++fallbackCount; }
    Vector m_vecPreviousSwing;
};
constexpr int LAG_COMPENSATE_HITBOXES=0;
struct LagCompensation {
    int starts=0, finishes=0;
    void StartLagCompensation(CTerrorPlayer*,int) { ++starts; }
    void FinishLagCompensation(CTerrorPlayer*) { ++finishes; }
} lagManager;
auto* lagcompensation=&lagManager;
struct ViewVectors { Vector m_vHullMax=Vector(16,16,72); };
struct GameRules {
    ViewVectors v;
    bool controlled=false, versus=false;
    ViewVectors* GetViewVectors() { return &v; }
    bool HasPlayerControlledZombies() const { return controlled; }
    bool IsVersusMode() const { return versus; }
} rules;
GameRules* g_pGameRules=&rules;
GameRules* TerrorGameRules() { return &rules; }
CBaseEntity world, target;
struct trace_t {
    CBaseEntity* m_pEnt=nullptr;
    Vector endpos=Vector(30,40,50);
    bool startsolid=false, allsolid=false;
    bool DidHit() const { return m_pEnt || startsolid || allsolid; }
    bool DidHitWorld() const { return m_pEnt==&world; }
    bool DidHitNonWorldEntity() const { return m_pEnt && !DidHitWorld(); }
};
struct Query { Vector start,end,mins,maxs; int mask; bool line; };
Query queries[128];
trace_t responses[128];
int queryCount=0;
void UTIL_TraceHull(Vector start,Vector end,Vector mins,Vector maxs,int mask,
                    CTraceFilterSimpleList*,trace_t* out) {
    queries[queryCount]={start,end,mins,maxs,mask,false};
    *out=responses[queryCount++];
}
void UTIL_TraceLine(Vector start,Vector end,int mask,CTraceFilterSimpleList*,trace_t* out) {
    queries[queryCount]={start,end,Vector(),Vector(),mask,true};
    *out=responses[queryCount++];
}
"""

WRAPPER = r"""
struct Probe : CClaw {
    Vector m_vecPreviousFist=Vector(20,0,64);
    HandleList m_swingVictims;
    std::vector<CBaseEntity*> actualHits;
    float m_flClawSwingStart=1;
    bool m_bClawHit=false, m_hitInfected=false, m_hitOther=false;
    float GetHullRadius() { return 15; }
    float GetMeleeReach() { return 56; }
    void OnHit(trace_t& tr,const Vector&) { actualHits.push_back(ClawDamageTarget(tr.m_pEnt)); }
    void Hand(CTerrorPlayer* owner,Vector& fist) {
HAND_CODE
    }
    int Impact(CTerrorPlayer* owner,Vector fist) {
        TankSwingTraceFilter filter;
        const int segment=1,segmentCount=1;
        Vector segmentStart=m_vecPreviousFist,segmentEnd=fist;
        for(int hit=0;hit<1;++hit) {
            trace_t tr;
TRACE_CODE
            return tr.DidHitWorld()?2:1;
        }
        return 0;
    }
    void Swing(CTerrorPlayer* owner) {
FULL_SWING_CODE
    }
};
static void scenario(trace_t first,trace_t fallback={},trace_t line={},bool controlled=false) {
    queryCount=0;
    for(auto& r:responses) r=trace_t();
    responses[0]=first; responses[1]=fallback; responses[2]=line;
    rules.controlled=controlled; rules.versus=false;
}
int main() {
    Probe p;
    CTerrorPlayer owner;
    Vector fist;
    world.world=true;
    for(int i=43;i<=46;++i) {
        owner.state.layer.m_nSequence=i;
        p.Hand(&owner,fist);
        assert(fist==Vector(10,20,30));
        assert(!strcmp(owner.requestedAttachment,(i==44||i==45)?"lhand":"rhand"));
    }
    owner.state.layer.m_nSequence=45;
    owner.attachment=false;
    p.Hand(&owner,fist);
    assert(!strcmp(owner.requestedBone,"ValveBiped.Bip01_L_Hand"));
    assert(owner.boneReads==1 && fist==Vector(11,21,31));
    owner.m_pTerrorAnimState=nullptr;
    p.Hand(&owner,fist);
    assert(!strcmp(owner.requestedBone,"ValveBiped.Bip01_R_Hand"));
    owner.bone=false;
    p.Hand(&owner,fist);
    assert(p.fallbackCount==1 && owner.invalidations==7);
    owner.m_pTerrorAnimState=&owner.state;
    owner.state.layer.m_nSequence=12;
    owner.sequenceOverride="hulk_runattack2_gesture";
    owner.attachment=true;
    owner.bone=true;
    p.Hand(&owner,fist);
    assert(!strcmp(owner.requestedAttachment,"lhand"));
    owner.state.layer.m_nSequence=44;
    owner.sequenceOverride="different_gesture";
    owner.invalidAttachment=true;
    p.Hand(&owner,fist);
    assert(!strcmp(owner.requestedBone,"ValveBiped.Bip01_R_Hand"));
    assert(fist==Vector(11,21,31));
    TankSwingTraceFilter filter;
    CTerrorPlayer live, ghost;
    ghost.ghost=true;
    assert(filter.ShouldHitEntity(&live,MASK_SHOT_HULL));
    assert(!filter.ShouldHitEntity(&ghost,MASK_SHOT_HULL));
    assert(filter.ShouldHitEntity(&target,MASK_SHOT_HULL));
    ghost.staticProp=true;
    assert(filter.ShouldHitEntity(&ghost,MASK_SHOT_HULL));
    live.baseAllowed=false;
    assert(!filter.ShouldHitEntity(&live,MASK_SHOT_HULL));
    trace_t hit; hit.m_pEnt=&target;
    trace_t wall; wall.m_pEnt=&world;
    trace_t stuck=hit; stuck.startsolid=true;
    trace_t allSolid=hit; allSolid.allsolid=true;
    fist=Vector(42,12,70);
    p.m_vecPreviousFist=Vector(20,0,64);
    scenario(hit);
    assert(p.Impact(&owner,fist)==1 && queryCount==1);
    assert(queries[0].start==p.m_vecPreviousFist && queries[0].end==fist);
    assert(queries[0].mins==Vector(-15,-15,-15));
    assert(queries[0].maxs==Vector(15,15,15));
    scenario({},hit);
    assert(p.Impact(&owner,fist)==1 && queryCount==3);
    assert(queries[1].start==owner.WorldSpaceCenter() && queries[1].end==fist);
    assert(queries[1].mins==Vector(-15,-15,-15));
    scenario(wall,hit);
    assert(p.Impact(&owner,fist)==1 && queryCount==3);
    scenario(wall,hit,wall);
    assert(p.Impact(&owner,fist)==0 && queryCount==3);
    assert(queries[2].line && queries[2].start==owner.EyePosition());
    scenario({},wall);
    assert(p.Impact(&owner,fist)==2 && queryCount==2);
    scenario({},stuck);
    assert(p.Impact(&owner,fist)==0 && queryCount==2);
    scenario({},allSolid);
    assert(p.Impact(&owner,fist)==0 && queryCount==2);
    scenario({},{});
    assert(p.Impact(&owner,fist)==0 && queryCount==2);
    // Player-controlled non-Versus mode still uses the native visibility gate.
    scenario(hit,wall,{},true);
    assert(p.Impact(&owner,fist)==0 && queryCount==2);
    assert(queries[1].line && queries[1].start==owner.EyePosition());
    assert(queries[1].end==hit.endpos && queries[1].mask==MASK_SHOT_HULL);
    scenario(hit,{},{},true);
    assert(p.Impact(&owner,fist)==1 && queryCount==2);
    scenario(hit,hit,{},true);
    assert(p.Impact(&owner,fist)==1 && queryCount==2);
    scenario({},hit,wall,true);
    assert(p.Impact(&owner,fist)==0 && queryCount==3);
    scenario(hit,wall,{},false);
    rules.versus=true;
    assert(p.Impact(&owner,fist)==1 && queryCount==1);
    scenario(wall,wall,{},true);
    assert(p.Impact(&owner,fist)==2 && queryCount==2);
    for(int i=0;i<queryCount;++i) assert(queries[i].mask==MASK_SHOT_HULL);

    // Geometry uses measured hand endpoints and command yaw, not a 360
    // radius hit. Four 90-degree updates cover one actual revolution.
    auto handAt=[](float yaw,float radius=56.0f) {
        return Vector(radius*cosf(DEG2RAD(yaw)),radius*sinf(DEG2RAD(yaw)),64);
    };
    for (int direction : {-1,1}) {
        int steps=0;
        for(int i=0;i<4;++i) {
            float start=direction*i*90.0f, end=direction*(i+1)*90.0f;
            Vector from(0,0,start),to(0,0,end),a=handAt(start),b=handAt(end);
            float turn=TankHandTurn(from,to,a,b);
            assert(fabsf(turn-direction*90.0f)<0.01f);
            int segments=TankHandSegmentCount(turn);
            assert(segments>=3 && segments<=4);
            steps+=segments;
            for(int s=0;s<=segments;++s) {
                float f=(float)s/segments;
                Vector point=TankHandArcPoint(from,to,a,b,turn,f);
                Vector expected=handAt(start+(end-start)*f);
                assert((point-expected).LengthSqr()<0.01f);
            }
        }
        assert(steps>=12);
    }
    Vector pose0(0,0,0),pose90(0,0,90),a=handAt(0),b=handAt(90);
    assert(TankHandTurn(pose0,pose90,a,a)==0); // view alone cannot hit
    assert(TankHandTurn(pose0,pose90,a,handAt(-90))==0);
    assert(TankHandTurn(pose0,Vector(0,0,20),a,handAt(20))==0);
    assert(fabsf(TankHandTurn(Vector(0,0,170),Vector(0,0,-145),handAt(170),handAt(-145))-45)<0.01f);
    assert(fabsf(TankHandTurn(pose0,Vector(0,0,180),a,handAt(180)))>179);
    Vector movedPose(20,10,90),movedHand(20,66,80);
    Vector mid=TankHandArcPoint(pose0,movedPose,a,movedHand,90,0.5f);
    assert((mid-Vector(10+56*sqrtf(0.5f),5+56*sqrtf(0.5f),72)).LengthSqr()<0.01f);

    // Full production trace loop: the ragdoll and its owner are one damage
    // target; a replacement body must not cause a second damage event.
    CTerrorPlayer tank,survivor,second;
    CBaseEntity body,replacement,door;
    body.damageOwner=&survivor; replacement.damageOwner=&survivor;
    survivor.fallBody=&replacement;
    assert(ClawDamageTarget(&body)==&survivor);
    assert(ClawDamageTarget(nullptr)==nullptr);
    TankSwingTraceFilter canonicalFilter;
    TankIgnoreHitTarget(canonicalFilter,&survivor);
    assert(!canonicalFilter.ShouldHitEntity(&survivor,MASK_SHOT_HULL));
    assert(!canonicalFilter.ShouldHitEntity(&replacement,MASK_SHOT_HULL));
    survivor.ghost=true;
    assert(!TankSwingTraceFilter().ShouldHitEntity(&body,MASK_SHOT_HULL));
    survivor.ghost=false;
    trace_t rawHit; rawHit.m_pEnt=&body;
    trace_t aliasHit; aliasHit.m_pEnt=&replacement;
    trace_t secondHit; secondHit.m_pEnt=&second;
    trace_t doorHit; doorHit.m_pEnt=&door;
    Probe swing;
    scenario(rawHit,aliasHit,secondHit);
    swing.Swing(&tank);
    assert(swing.actualHits.size()==2 && swing.actualHits[0]==&survivor && swing.actualHits[1]==&second);
    assert(swing.m_swingVictims.Count()==2 && swing.m_bClawHit);
    assert(queryCount==4);
    Probe blocked;
    scenario(doorHit,secondHit);
    blocked.Swing(&tank);
    assert(blocked.actualHits.size()==1 && blocked.actualHits[0]==&door && queryCount==1);
    assert(blocked.m_hitOther && !blocked.m_hitInfected);
    CTerrorPlayer otherInfected;
    otherInfected.infected=true;
    trace_t infectedHit; infectedHit.m_pEnt=&otherInfected;
    Probe infectedOnly;
    scenario(infectedHit);
    infectedOnly.Swing(&tank);
    assert(infectedOnly.m_hitInfected && !infectedOnly.m_hitOther);

    // A real 90 degree hand update uses arc segments but a wall (or solid
    // prop) between the current Tank and an interpolated hit suppresses it.
    tank.center=Vector(0,0,36); tank.eyeAngles.y=90; tank.hand=b;
    for(auto obstacle : {wall,doorHit}) {
        Probe arc;
        arc.m_vecPreviousSwing=pose0; arc.m_vecPreviousFist=a;
        scenario(secondHit,obstacle);
        arc.Swing(&tank);
        assert(arc.actualHits.empty());
        assert(queries[0].start==a && queries[0].end.x>40 && queries[0].end.y>20);
        assert(queries[1].line);
        assert(arc.m_vecPreviousFist==b);
    }
    Probe teleported;
    teleported.m_vecPreviousSwing=pose0; teleported.m_vecPreviousFist=a;
    tank.center=Vector(1000,0,36); tank.hand=Vector(1000,56,64);
    scenario({});
    teleported.Swing(&tank);
    assert(queries[0].start==tank.hand && queries[0].end==tank.hand);
    assert(queryCount==2);
    assert(lagManager.starts==lagManager.finishes);
}
"""

compiler = os.environ.get("CXX") or shutil.which("clang++")
setup = Path("C:/Program Files/Microsoft Visual Studio/2022/Community/VC/Auxiliary/Build/vcvars64.bat")
with tempfile.TemporaryDirectory(prefix="tank_hand_sweep_") as d:
    path = Path(d) / "probe.cpp"
    executable = Path(d) / "probe.exe"
    path.write_text(
        PRELUDE + angle_diff + canonical_code + helper_code + filter_code +
        WRAPPER.replace("FULL_SWING_CODE", full_swing_code).replace("HAND_CODE", hand_code).replace("TRACE_CODE", trace_code)
    )
    if os.name == "nt" and setup.is_file() and not os.environ.get("CXX"):
        command = Path(d) / "check.cmd"
        command.write_text(
            f'@echo off\ncall "{setup}" >nul\nif errorlevel 1 exit /b 1\n'
            "cl /nologo /std:c++17 /EHsc /O2 probe.cpp /Fe:probe.exe\n"
            "if errorlevel 1 exit /b 1\nprobe.exe\n", encoding="ascii"
        )
        subprocess.run(["cmd.exe", "/d", "/c", str(command)], cwd=d, check=True)
    else:
        assert compiler, "clang++ or CXX is required for the extraction fixture"
        subprocess.run([compiler, "-std=c++17", str(path), "-o", str(executable)], check=True)
        subprocess.run([str(executable)], check=True)
print("PASS: retail hand selection, filter RTTI, native hull/visibility, 360-degree sampled arcs, victim aliases, prop/wall rejection and teleport reset. Runtime animation/physics not tested.")
