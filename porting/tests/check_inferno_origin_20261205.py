"""Run production origin, expiry and bounds functions against deterministic adapters."""
from pathlib import Path
import shutil
import subprocess
import tempfile

ROOT = Path(__file__).resolve().parents[2]
source = (ROOT / 'game/server/terror/Effects/inferno.cpp').read_text()


def function(signature):
    start = source.index(signature)
    opening = source.index('{', start)
    depth, end = 1, opening + 1
    while depth:
        depth += (source[end] == '{') - (source[end] == '}')
        end += 1
    return source[start:end]


stub = r'''
#include <assert.h>
#include <stdio.h>
struct Vector {
    float x,y,z;
    Vector(float a=0,float b=0,float c=0):x(a),y(b),z(c){}
    Vector operator+(Vector v)const{return {x+v.x,y+v.y,z+v.z};}
    Vector operator-(Vector v)const{return {x-v.x,y-v.y,z-v.z};}
    Vector operator*(float k)const{return {x*k,y*k,z*k};}
    bool operator!=(Vector v)const{return x!=v.x||y!=v.y||z!=v.z;}
};
Vector operator*(float k,Vector v){return v*k;}
float DotProduct(Vector a,Vector b){return a.x*b.x+a.y*b.y+a.z*b.z;}
struct QAngle{};void VectorAngles(Vector,QAngle&){}
void DispatchParticleEffect(const char*,Vector,QAngle){}
struct CVar {float value;float GetFloat(){return value;}bool GetBool(){return value!=0;}};
CVar InfernoSurfaceOffset{8},InfernoVelocityNormalFactor{.5f},InfernoDebug{0};
const float InfernoFire_HalfWidth=30,InfernoFire_FullHeight=80;
namespace NDebugOverlay{void Sphere(Vector,float,int,int,int,bool,float){}}
#define VPROF_BUDGET(a,b) ((void)0)
enum {INFERNO_TYPE_SPITTER,INFERNO_TYPE_FIREWORKS};
template<class T>struct Array{T data[64]{};void Set(int i,T v){data[i]=v;}T operator[](int i)const{return data[i];}};
struct Timer{bool elapsed=false,started=false;bool IsElapsed(){return elapsed;}void Start(){started=true;}};
struct CInferno;
void UTIL_Remove(CInferno*);
struct CInferno{
    enum ECreateFireResult_t{k_ECreateFireResult_OK,k_ECreateFireResult_AllSolid};
    struct FireInfo{Vector m_pos,m_center;bool m_burning=true;Timer m_lifetime;};
    Vector origin{100,200,300},m_startPos,m_splashVelocity,waterAdjust;
    Array<int> m_fireXDelta,m_fireYDelta,m_fireZDelta;Array<bool>m_bFireIsBurning;
    FireInfo storage[64],*m_fire[64]{};int m_fireCount=0,sounds=0;bool removed=false,fail=false;
    Timer m_activeTimer;struct{Vector lo,hi;}m_extent;
    Vector GetAbsOrigin(){return origin;}void SetAbsOrigin(Vector p){origin=p;}
    const char*GetImpactParticleEffectName(){return nullptr;}int GetInfernoType(){return INFERNO_TYPE_SPITTER;}
    void EmitSound(const char*){++sounds;}
    ECreateFireResult_t CreateFire(Vector pos,Vector,FireInfo*,int){
        if(fail)return k_ECreateFireResult_AllSolid;
        int i=m_fireCount++;FireInfo* fire=&storage[i];m_fire[i]=fire;fire->m_pos=pos+waterAdjust;
        fire->m_center=fire->m_pos+Vector(0,0,.5f*InfernoFire_FullHeight);
        Vector delta=fire->m_pos-origin;m_fireXDelta.Set(i,(int)delta.x);m_fireYDelta.Set(i,(int)delta.y);m_fireZDelta.Set(i,(int)delta.z);
        m_bFireIsBurning.Set(i,true);RecomputeExtent();return k_ECreateFireResult_OK;
    }
    void StartBurning(const Vector&,const Vector&,const Vector&,int);
    bool CheckExpired();void RecomputeExtent();
};
void UTIL_Remove(CInferno*p){p->removed=true;}
'''
body = stub + '\n'.join(function(name) for name in ('void CInferno::StartBurning(', 'bool CInferno::CheckExpired(', 'void CInferno::RecomputeExtent('))
body += r'''
int main(){
    for(int kind=0;kind<3;++kind){
        CInferno pool;pool.waterAdjust=kind==2?Vector(0,0,20):Vector();
        Vector normal=kind==0?Vector(0,0,1):Vector(1,0,0);
        pool.StartBurning(Vector(120,220,330),normal,Vector(10,0,-20),0);
        assert(pool.m_fireCount==1&&pool.sounds==1&&pool.m_activeTimer.started);
        assert(pool.m_fireXDelta[0]==0&&pool.m_fireYDelta[0]==0&&pool.m_fireZDelta[0]==0);
        Vector first=pool.origin;assert(!(pool.m_fire[0]->m_pos!=first));
        assert(!pool.CheckExpired()&&!(pool.m_fire[0]->m_pos!=first));
        pool.waterAdjust=Vector();pool.CreateFire(first+Vector(90,-40,12),normal,nullptr,1);
        assert(pool.m_fireCount==2&&pool.m_fireXDelta[1]==90&&pool.m_fireYDelta[1]==-40);
        pool.origin=first+Vector(200,300,-10);assert(!pool.CheckExpired());
        assert(!(pool.m_fire[0]->m_pos!=pool.origin));
        assert(!(pool.m_fire[1]->m_pos!=pool.origin+Vector(90,-40,12)));
        assert(!(pool.m_fire[1]->m_center!=pool.m_fire[1]->m_pos+Vector(0,0,40)));
        assert(pool.m_extent.lo.x==pool.origin.x-30&&pool.m_extent.hi.x==pool.origin.x+120);
        pool.m_fire[0]->m_lifetime.elapsed=true;assert(!pool.CheckExpired());
        assert(!pool.m_bFireIsBurning[0]&&pool.m_extent.lo.x==pool.origin.x+60);
        pool.m_fire[1]->m_lifetime.elapsed=true;assert(pool.CheckExpired()&&pool.removed);
    }
    CInferno rejected;rejected.fail=true;rejected.StartBurning(Vector(),Vector(0,0,1),Vector(),0);
    assert(rejected.removed&&!rejected.m_activeTimer.started&&rejected.m_fireCount==0);
    puts("PASS: slope, water offset, initial and translated patch/center, extent, expiry, rejected ignition");
}
'''

# Retail StartBurning commits the first patch as origin after successful creation.
native = Path('C:/ReverseEngineering/L4D2/Server/Exports/server.so_ALL_decompiled.cpp').read_text()
start = native.index('//===== FUN_008c8f80')
end = native.index('//===== ', start + 15)
retail = native[start:end]
assert retail.index('FUN_008c7f10') < retail.index('piVar7 = (int *)param_1[0x292]') < retail.index('FUN_0060c8c0(param_1,param_1 + 0x2e3)')
compiler = shutil.which('clang++') or shutil.which('g++')
assert compiler
with tempfile.TemporaryDirectory(prefix='inferno_origin_') as tmp:
    path = Path(tmp) / 'test.cpp'
    exe = path.with_suffix('.exe')
    path.write_text(body)
    subprocess.run([compiler, '-std=c++17', str(path), '-o', str(exe)], check=True)
    subprocess.run([str(exe)], check=True)
