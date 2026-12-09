"""Executable regression using extracted production handlers and a minimal SDK fixture.

The fixture verifies C++ state/math, not network delivery, visual output or engine I/O.
"""
from pathlib import Path
import subprocess
import tempfile
import struct

ROOT = Path(__file__).resolve().parents[2]


def read(name):
    return (ROOT / name).read_text(encoding="latin1")


def function(source, signature):
    start = source.index(signature)
    brace = source.index("{", start)
    depth = 1
    end = brace + 1
    while depth:
        depth += (source[end] == "{") - (source[end] == "}")
        end += 1
    return source[start:end]


tone = read("game/server/env_tonemap_controller.cpp")
fog = read("game/server/fogcontroller.cpp")
shared = read("game/shared/playernet_vars.h")
brush = read("game/server/func_movelinear.cpp")
rot = read("game/server/bmodels.cpp")
finale = read("game/server/terror/Director/FinaleTrigger.cpp")
assert 'DEFINE_INPUTFUNC( FIELD_FLOAT, "SetTonemapScale", InputSetTonemapScale )' in tone
assert 'DEFINE_INPUTFUNC( FIELD_STRING, "BlendTonemapScale", InputBlendTonemapScale )' in tone
assert 'MapTonemapScale( m_flCurrentTonemapScale )' in read("game/client/viewpostprocess.cpp")
assert 'DEFINE_INPUTFUNC( FIELD_VOID, "FinaleWon", InputFinaleWon )' in finale
assert 'DEFINE_INPUTFUNC( FIELD_VOID, "FinaleLost", InputFinaleLost )' in finale
for label in ("Won", "Lost"):
    assert "OnFinale" + label + "();" in function(finale, "void CFinaleTrigger::InputFinale" + label)
    assert "m_OnFinale" + label + ".FireOutput( this, this );" in function(finale, "void CFinaleTrigger::OnFinale" + label)
assert 'DEFINE_INPUTFUNC( FIELD_STRING, "TeleportToTarget", InputTeleportToTarget )' in brush
assert 'DEFINE_INPUTFUNC( FIELD_FLOAT, "ResetPosition", InputResetPosition )' in brush
assert 'DEFINE_INPUTFUNC( FIELD_VOID, "SnapToStartPos", InputSnapToStartPos )' in rot
assert 'SetLocalAngles( m_angStart );' in function(rot, "void CFuncRotating::InputSnapToStartPos")
assert 'input SetTonemapScale(float)' in read("runtime/maptools/bin/base.fgd")
assert 'input BlockNav(void)' in read("runtime/maptools/bin/left4dead2.fgd")

native = Path("C:/ReverseEngineering/L4D2/Server/Binary/server.so")
if native.exists():
    b = native.read_bytes()
    for offset, member in ((0x4da380, 0x157c), (0x4da3b0, 0x1564)):
        assert b[offset+9:offset+29] == bytes.fromhex("c744240c00000000894424088944240405") + struct.pack("<I", member)[:3]
        at = offset + 0x21
        assert b[at] == 0xe8 and at + 5 + struct.unpack_from("<i", b, at+1)[0] == 0x62df10

fixture = r'''
#include <algorithm>
#include <cassert>
#include <cmath>
#include <cstdio>
template<class T> T clamp(T x,T a,T b){return std::max(a,std::min(x,b));}
float Lerp(float t,float a,float b){return a+(b-a)*t;}
bool IsFinite(float x){return std::isfinite(x);}
void Warning(const char*,...){}
struct Value { float v; const char *s; float Float(){return v;} const char *String(){return s;} };
struct inputdata_t { Value value; };
struct Globals { float curtime; } globals, *gpGlobals=&globals;
struct CV { float v=1; float GetFloat(){return v;} void SetValue(float x){v=x;} } mat_hdr_tonemapscale;
struct CEnvTonemapController {
 float m_flTonemapBlendStart=1,m_flTonemapBlendTarget=1,m_flTonemapBlendStartTime=0,m_flTonemapBlendEndTime=0,next=-1;
 void SetThink(void(CEnvTonemapController::*)()){}
 void SetNextThink(float t){next=t;}
 const char *GetClassname(){return "env_tonemap_controller";}
 const char *GetDebugName(){return "test";}
 void InputSetTonemapScale(inputdata_t&);
 void InputBlendTonemapScale(inputdata_t&);
 void TonemapBlendThink();
};
struct Fog {
 float skyboxFogFactor=0, skyboxFogFactorLerpTo=0, lerptime=0,duration=0,maxdensity=0.37f;
'''
fixture += function(shared, "float GetSkyboxFogFactor(") + "\n};\n"
fixture += r'''
#define FOG_CONTROLLER_SKYBOXFOGFACTOR_LERP (1 << 5)
struct CFogController {
 Fog m_fog;
 int m_iChangedVariables=0;
 void InputSet2DSkyboxFogFactor(inputdata_t&);
 void InputSet2DSkyboxFogFactorLerpTo(inputdata_t&);
};
'''
for name in ("InputSetTonemapScale", "InputBlendTonemapScale", "TonemapBlendThink"):
    fixture += function(tone, "void CEnvTonemapController::" + name + "(") + "\n"
for name in ("InputSet2DSkyboxFogFactor", "InputSet2DSkyboxFogFactorLerpTo"):
    fixture += function(fog, "void CFogController::" + name + "(") + "\n"
fixture += r'''
int main(){
 CEnvTonemapController c; inputdata_t d={{0.25f,""}};
 c.InputSetTonemapScale(d); assert(mat_hdr_tonemapscale.GetFloat()==0.25f);
 globals.curtime=10; d.value.s="1.25 4"; c.InputBlendTonemapScale(d);
 assert(c.m_flTonemapBlendStart==0.25f && c.m_flTonemapBlendEndTime==14);
 globals.curtime=12; c.TonemapBlendThink(); assert(mat_hdr_tonemapscale.GetFloat()==0.75f);
 globals.curtime=14; c.TonemapBlendThink(); assert(mat_hdr_tonemapscale.GetFloat()==1.25f);
 d.value.s="invalid"; c.InputBlendTonemapScale(d); assert(c.m_flTonemapBlendTarget==1.25f);
 CFogController f; d.value.v=0.25f; f.InputSet2DSkyboxFogFactor(d);
 assert(f.m_fog.skyboxFogFactor==0.25f && f.m_fog.maxdensity==0.37f);
 d.value.v=1; f.InputSet2DSkyboxFogFactorLerpTo(d);
 assert(f.m_iChangedVariables==32 && f.m_fog.skyboxFogFactorLerpTo==1);
 f.m_fog.duration=4; f.m_fog.lerptime=14;
 assert(f.m_fog.GetSkyboxFogFactor(10)==0.25f);
 assert(f.m_fog.GetSkyboxFogFactor(12)==0.625f);
 f.m_fog.skyboxFogFactor=f.m_fog.skyboxFogFactorLerpTo; f.m_fog.lerptime=14;
 assert(f.m_fog.GetSkyboxFogFactor(14)==1);
 // shader lerp reference math (not GPU execution)
 assert(Lerp(0,0.2f,0.8f)==0.2f);
 assert(std::abs(Lerp(0.5f,0.2f,0.8f)-0.5f)<0.00001f);
 assert(std::abs(Lerp(1,0.2f,0.8f)-0.8f)<0.00001f);
}
'''
with tempfile.TemporaryDirectory(prefix="map_io_states_", dir=ROOT / "porting/tests") as folder:
    p = Path(folder)
    (p / "test.cpp").write_text(fixture)
    (p / "test.cmd").write_text(
        '@echo off\ncall "C:/Program Files/Microsoft Visual Studio/2022/Community/VC/Auxiliary/Build/vcvars64.bat" >nul\n'
        'cl /nologo /EHsc test.cpp /Fe:test.exe\nif errorlevel 1 exit /b 1\ntest.exe\n')
    result = subprocess.run(["cmd", "/d", "/c", str(p / "test.cmd")], cwd=p, capture_output=True, text=True)
    print(result.stdout + result.stderr)
    assert result.returncode == 0
print("PASS: native source contracts and compiled fog/tonemap state fixture")
