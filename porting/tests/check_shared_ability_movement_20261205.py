"""Compile production ability movement helpers against controlled engine inputs."""
from pathlib import Path
import subprocess
import tempfile

root = Path(__file__).resolve().parents[2]
shared = root / "game/shared/terror/Abilities/AbilityMovement.cpp"
source = shared.read_text(encoding="utf-8")
helpers = source[source.index("bool TerrorCanGroundAbilityLaunch("):]

# Only engine inputs are stubbed: the tested functions are the production bodies.
fixture = r"""
#include <cassert>
#include <cmath>
#include <cstdio>
struct Vector {
    float x, y, z;
    Vector operator+(Vector v) const { return {x+v.x,y+v.y,z+v.z}; }
    Vector operator*(float f) const { return {x*f,y*f,z*f}; }
    Vector& operator*=(float f) { x*=f; y*=f; z*=f; return *this; }
    bool IsZero() const { return x==0 && y==0 && z==0; }
};
float VectorNormalize(Vector& v) {
    float len=std::sqrt(v.x*v.x+v.y*v.y+v.z*v.z);
    if(len) v*=1/len;
    return len;
}
enum { MOVETYPE_WALK, MOVETYPE_LADDER, MOVETYPE_NOCLIP, MASK_NPCSOLID, COLLISION_GROUP_NONE };
struct SharedTerrorPlayerType {
    bool grounded=true;
    int mode=MOVETYPE_WALK;
    Vector eye={0,0,64}, origin={0,0,0}, aim={0.96f,0,-0.28f};
    bool GetGroundEntity() const { return grounded; }
    int GetMoveType() const { return mode; }
    Vector EyePosition() const { return eye; }
    Vector GetAbsOrigin() const { return origin; }
    void EyeVectors(Vector *v) const { *v=aim; }
};
struct trace_t { bool startsolid; float fraction; Vector endpos; };
trace_t nextTrace={false,0.05f,{0,0,0}};
int traces=0;
void UTIL_TraceLine(Vector, Vector, int mask, SharedTerrorPlayerType*, int group, trace_t* tr) {
    assert(mask==MASK_NPCSOLID && group==COLLISION_GROUP_NONE);
    ++traces; *tr=nextTrace;
}
""" + helpers + r"""
int main() {
    SharedTerrorPlayerType p;
    Vector v{};
    assert(!TerrorCanGroundAbilityLaunch(nullptr,false));
    assert(TerrorCanGroundAbilityLaunch(&p,false));
    assert(TerrorBuildGroundedLeapVector(&p,400,v));
    assert(std::fabs(v.x-384)<0.001f && v.z==0 && traces==1);
    nextTrace.endpos.z=-21;
    assert(TerrorBuildGroundedLeapVector(&p,400,v) && v.z<0);
    nextTrace.endpos.z=0;
    nextTrace.startsolid=true;
    assert(TerrorBuildGroundedLeapVector(&p,400,v) && v.z<0);
    nextTrace.startsolid=false;
    nextTrace.fraction=0;
    assert(TerrorBuildGroundedLeapVector(&p,400,v) && v.z<0);
    nextTrace.fraction=1;
    assert(TerrorBuildGroundedLeapVector(&p,400,v) && v.z<0);
    nextTrace.fraction=0.05f;
    p.aim={0.6f,0,-0.8f};
    int before=traces;
    assert(TerrorBuildGroundedLeapVector(&p,400,v) && v.z<0 && traces==before);
    p.aim={1,0,0};
    assert(!TerrorBuildGroundedLeapVector(&p,0,v));
    p.aim={0,0,0};
    assert(!TerrorBuildGroundedLeapVector(&p,400,v));
    assert(!TerrorBuildGroundedLeapVector(nullptr,400,v));
    p.grounded=false;
    assert(!TerrorCanGroundAbilityLaunch(&p,false));
    assert(!TerrorJockeyFlightEnded(&p,0,1));
    p.mode=MOVETYPE_LADDER;
    assert(!TerrorCanGroundAbilityLaunch(&p,false));
    assert(TerrorCanGroundAbilityLaunch(&p,true));
    assert(TerrorJockeyFlightEnded(&p,0,0));
    p.mode=MOVETYPE_NOCLIP;
    p.grounded=true;
    assert(!TerrorCanGroundAbilityLaunch(&p,true));
    p.mode=MOVETYPE_WALK;
    assert(!TerrorJockeyFlightEnded(&p,0,0.3f));
    assert(TerrorJockeyFlightEnded(&p,0,0.31f));
    assert(!TerrorJockeyFlightEnded(nullptr,0,1));
    std::puts("PASS: grounded leap admission, direction, trace exclusions and flight grace");
}
"""

def read(path):
    return (root / path).read_text(encoding="utf-8")

leap = read("game/shared/terror/Abilities/Leap.cpp")
base = read("game/shared/terror/Abilities/BaseAbility.cpp")
assert "TerrorBuildGroundedLeapVector(" in base and "TerrorBuildGroundedLeapVector(" in leap
assert "TerrorBuildGroundedLeapVector(" in read("game/shared/terror/Abilities/Lunge.cpp")
assert leap.count("TerrorJockeyFlightEnded(") == 2
assert "SENDINFO_NAME( m_bIsLeaping, m_isLeaping )" in leap
assert "RECVINFO( m_isLeaping )" in leap
assert "DEFINE_PRED_FIELD( m_isLeaping, FIELD_BOOLEAN, FTYPEDESC_INSENDTABLE )" in leap
assert "SENDINFO( m_flLeapStartTime )" in leap
assert "RECVINFO( m_flLeapStartTime )" in leap
assert "DEFINE_PRED_FIELD_TOL( m_flLeapStartTime, FIELD_FLOAT, FTYPEDESC_INSENDTABLE, 0.001f )" in leap
for vpc in ("game/client/client_terror.vpc", "game/server/server_terror_native_inc.vpc"):
    for unit in ("BaseAbility", "AbilityMovement", "Lunge", "Leap"):
        assert read(vpc).count(f"game/shared/terror/Abilities/{unit}.cpp") == 1

setup = Path("C:/Program Files/Microsoft Visual Studio/2022/Community/VC/Auxiliary/Build/vcvars64.bat")
with tempfile.TemporaryDirectory(prefix="terror_ability_movement_") as td:
    work = Path(td)
    (work / "probe.cpp").write_text(fixture, encoding="utf-8")
    (work / "check.cmd").write_text(
        f'@echo off\ncall "{setup}" >nul\nif errorlevel 1 exit /b 1\n'
        "cl /nologo /std:c++17 /EHsc /O2 probe.cpp /Fe:probe.exe\n"
        "if errorlevel 1 exit /b 1\nprobe.exe\n",
        encoding="ascii",
    )
    result = subprocess.run(["cmd.exe", "/d", "/c", str(work / "check.cmd")], cwd=work)
    result.check_returncode()
print("PASS: Jockey network and prediction contract; shared VPC registration. Engine integration unverified.")
