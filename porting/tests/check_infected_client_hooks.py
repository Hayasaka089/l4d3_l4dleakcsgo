"""Exercise real model-path selection and ragdoll impact dispatch after the port."""
from pathlib import Path
import argparse
import subprocess
import tempfile

ROOT = Path(__file__).resolve().parents[2]
parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument('--expect-failure', action='store_true')
args = parser.parse_args()
source = (ROOT/'game/client/c_baseanimating.cpp').read_text(encoding='utf-8')


def function(signature, text=source):
    start = text.index(signature)
    opening = text.index('{', start)
    depth, end = 1, opening + 1
    while depth:
        depth += (text[end] == '{') - (text[end] == '}')
        end += 1
    return text[start:end]


functions = '\n'.join([
    function('IClientModelRenderable*\tC_BaseAnimating::GetClientModelRenderable()'),
    function('void C_ClientRagdoll::ImpactTrace('),
    function('bool FX_AffectRagdolls(', (ROOT/'game/client/fx_impact.cpp').read_bytes().decode('cp1252')),
])
prefix = r'''
#include <cstdio>
#define VPROF(...) ((void)0)
#define CHECK(c) do{if(!(c)){std::printf("FAIL: %s\n",#c);return 1;}}while(0)
constexpr int DMG_BLAST=1<<6, DMG_SLASH=1<<2;
struct Vector { float x=0,y=0,z=0; Vector operator-(Vector v)const{return {x-v.x,y-v.y,z-v.z};} void operator*=(float v){x*=v;y*=v;z*=v;} };
void VectorNormalize(Vector&){}
void VectorMA(Vector a,float t,Vector b,Vector& out){out={a.x+t*b.x,a.y+t*b.y,a.z+t*b.z};}
struct trace_t {Vector startpos,endpos;float fraction=0.5f;};
struct ConVar {int value=0;int GetInt()const{return value;}float GetFloat()const{return float(value);}};
ConVar r_drawothermodels{1},r_drawmodelstatsoverlay,mat_wireframe,RagdollImpactStrength{500};
struct IClientModelRenderable {};
struct IPhysicsObject {
    bool enabled=true;int genericForces=0;
    bool IsCollisionEnabled()const{return enabled;}
    void ApplyForceCenter(Vector){++genericForces;}
    void ApplyForceOffset(Vector,Vector){++genericForces;}
};
struct Ragdoll {int resets=0;void ResetRagdollSleepAfterTime(){++resets;}};
struct C_BaseAnimating : IClientModelRenderable {
    bool infected=false,m_bCanUseFastPath=true,m_bIsUsingRelativeLighting=false;
    IClientModelRenderable* GetClientModelRenderable();
    bool IsFollowingEntity()const{return false;}
    bool FindFollowedEntity()const{return true;}
};
struct C_ClientRagdoll : C_BaseAnimating {
    IPhysicsObject physics;Ragdoll ragdoll;Ragdoll* m_pRagdoll=&ragdoll;
    int cuts=0,boundedImpulses=0;
    IPhysicsObject* VPhysicsGetObject(){return &physics;}
    void ImpactTrace(trace_t*,int,char*);
};
bool IsTerrorInfectedWoundEntity(C_BaseAnimating* e){return e->infected;}
void ImpactTerrorInfectedCorpse(C_ClientRagdoll* e,const trace_t&,int){++e->cuts;}
bool ApplyTerrorCorpseImpulse(C_ClientRagdoll* e,const trace_t&,int){++e->boundedImpulses;return e->infected;}
struct Ray_t {void Init(Vector,Vector){}};
struct CRagdollEnumerator {CRagdollEnumerator(Ray_t&,int){} bool Hit()const{return true;}};
struct RagdollLRU {int count=0;int CountRagdolls(bool)const{return count;}} s_RagdollLRU;
constexpr int PARTITION_CLIENT_RESPONSIVE_EDICTS=1;
struct Partition {
    int queries=0;
    void EnumerateElementsAlongRay(int,Ray_t&,bool,CRagdollEnumerator*){++queries;}
} partitionValue;
Partition* partition=&partitionValue;
'''
tests = r'''
int main(){
    C_BaseAnimating ordinary,infected;
    infected.infected=true;
    CHECK(ordinary.GetClientModelRenderable()==&ordinary);
#ifdef TERROR
    // Batched rendering skips DrawTerrorInfectedModel and its inverse clip volume.
    CHECK(infected.GetClientModelRenderable()==nullptr);
#else
    CHECK(infected.GetClientModelRenderable()==&infected);
#endif
    ordinary.m_bCanUseFastPath=false;
    CHECK(ordinary.GetClientModelRenderable()==nullptr);
    trace_t trace;trace.endpos.x=20;
    C_ClientRagdoll corpse;corpse.infected=true;
    corpse.ImpactTrace(&trace,DMG_SLASH,nullptr);
#ifdef TERROR
    CHECK(corpse.cuts==1 && corpse.boundedImpulses==1);
    CHECK(corpse.physics.genericForces==0 && corpse.ragdoll.resets==1);
    // A sever disables collision bodies; this cannot suppress later visual cuts.
    corpse.physics.enabled=false;
    corpse.ImpactTrace(&trace,DMG_SLASH,nullptr);
    CHECK(corpse.cuts==2 && corpse.boundedImpulses==2);
#else
    CHECK(corpse.cuts==0 && corpse.physics.genericForces==1);
#endif
    C_ClientRagdoll unrelated;
    unrelated.ImpactTrace(&trace,DMG_SLASH,nullptr);
    CHECK(unrelated.cuts==0 && unrelated.boundedImpulses==0);
    CHECK(unrelated.physics.genericForces==1 && unrelated.ragdoll.resets==1);
    s_RagdollLRU.count=3;
#ifdef TERROR
    CHECK(FX_AffectRagdolls(trace.endpos,trace.startpos,DMG_SLASH));
    CHECK(partition->queries==1); // A pile of bodies must still receive impacts.
#else
    CHECK(!FX_AffectRagdolls(trace.endpos,trace.startpos,DMG_SLASH));
    CHECK(partition->queries==0);
#endif
    std::puts("production model-path and corpse impact dispatch passed");
}
'''
setup = Path('C:/Program Files/Microsoft Visual Studio/2022/Community/VC/Auxiliary/Build/vcvars64.bat')
with tempfile.TemporaryDirectory(prefix='infected_hooks_', dir=ROOT/'porting/tests') as folder:
    work = Path(folder)
    (work/'hooks.cpp').write_text(prefix + functions + tests, encoding='utf-8')
    for name, defines in [('terror', '/DTERROR'), ('original_csgo', '')]:
        command = work/'check.cmd'
        command.write_text(
            f'@echo off\ncall "{setup}" >nul\nif errorlevel 1 exit /b 1\n'
            f'cl /nologo /EHsc /std:c++17 {defines} hooks.cpp /Fe:hooks.exe\n'
            'if errorlevel 1 exit /b 1\nhooks.exe\n', encoding='ascii')
        result = subprocess.run(['cmd.exe', '/d', '/c', str(command)], cwd=work,
                                stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True)
        print(name, result.stdout, flush=True)
        if args.expect_failure:
            assert result.returncode != 0 and 'FAIL:' in result.stdout, result.stdout
            print('Reproduced missing per-entity wound rendering in the production path.')
            break
        assert result.returncode == 0, result.stdout
