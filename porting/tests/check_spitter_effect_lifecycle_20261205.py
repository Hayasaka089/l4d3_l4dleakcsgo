"""Compile the production client inferno routines with a minimal effect harness."""
import pathlib
import shutil
import subprocess
import tempfile


ROOT = pathlib.Path(__file__).resolve().parents[2]
source = (ROOT / 'game/client/terror/Effects/clientinferno.cpp').read_text()


def function(name):
    start = source.index('void C_Inferno::' + name + '(')
    brace = source.index('{', start)
    depth = 1
    end = brace + 1
    while depth:
        depth += (source[end] == '{') - (source[end] == '}')
        end += 1
    return source[start:end]


stub = r'''
#include <assert.h>
#include <math.h>
#include <stdio.h>
struct Vector {
    float x,y,z;
    Vector(float a=0,float b=0,float c=0):x(a),y(b),z(c){}
    Vector operator+(const Vector& v) const {return {x+v.x,y+v.y,z+v.z};}
    bool operator!=(const Vector& v) const {return x!=v.x||y!=v.y||z!=v.z;}
    float DistToSqr(const Vector& v) const {return (x-v.x)*(x-v.x)+(y-v.y)*(y-v.y)+(z-v.z)*(z-v.z);}
};
static bool VectorsAreEqual(const Vector& a,const Vector& b,float t) {return fabsf(a.x-b.x)<=t&&fabsf(a.y-b.y)<=t&&fabsf(a.z-b.z)<=t;}
struct CVar { int value; int GetInt() const {return value;} float GetFloat() const {return float(value);} };
CVar InfernoFire{2}, InfernoDlightSpacing{200}, InfernoDlights{30};
enum { NEW_FIRE_MASK=2, PATTACH_ABSORIGIN=0, PATTACH_ABSORIGIN_FOLLOW=1, LIGHT_INDEX_TE_DYNAMIC=100, INVALID_CLIENT_RENDER_HANDLE=-1, MAX_EDICTS=2048 };
struct dlight_t { Vector origin; struct {int r,g,b,exponent;} color; float radius,die; };
struct Effects { dlight_t light; int calls=0,lastKey=0; dlight_t* CL_AllocElight(int key){++calls;lastKey=key;return &light;} } effectsObj,*effects=&effectsObj;
struct Effect { int stop=0, points=0; Vector cp[64], sort; bool bbox=false;
    void StopEmission(){++stop;}
    void SetControlPointParent(int i,int p){assert(i>0&&i<64&&p==0);}
    void SetControlPoint(int i,Vector p){assert(i>=0&&i<64);cp[i]=p;if(points<i+1)points=i+1;}
    void SetSortOrigin(Vector p){sort=p;}
    void SetNeedsBBoxUpdate(bool b){bbox=b;}
};
struct ParticleProperty { Effect effect; int attach=-1,creates=0;
    Effect* Create(const char*,int a){attach=a;++creates;return &effect;}
};
struct Globals {float realtime=0,curtime=100;} globals,*gpGlobals=&globals;
struct Random {float RandomFloat(float a,float){return a;} int RandomInt(int a,int){return a;}} randomObj;
#define random (&randomObj)
#define VPROF_BUDGET(a,b) ((void)0)
struct Leaf { int calls=0; void RenderableChanged(int){++calls;} } leaf;
Leaf* ClientLeafSystem(){return &leaf;}
struct C_Inferno {
    enum { MAX_INFERNO_FIRES=64 };
    enum FireState { STARTING,BURNING,GOING_OUT,FIRE_OUT,UNKNOWN };
    struct Drawable {Vector m_pos,m_normal; int m_fireIndex,m_frame,m_dlightIndex; float m_framerate,m_size,m_maxSize; bool m_mirror; FireState m_state; void SetState(FireState s){m_state=s;} };
    Drawable m_drawable[64]{}; int m_drawableCount=0,m_fireCount=0;
    int m_fireXDelta[64]{},m_fireYDelta[64]{},m_fireZDelta[64]{}; bool m_bFireIsBurning[64]{};
    float m_maxFireHalfWidth=30,m_maxFireHeight=80;
    Vector m_minBounds,m_maxBounds,origin{100,200,300};
    int entityIndex=10;int entindex(){return entityIndex;}
    Effect *m_spitEffect=nullptr; ParticleProperty property;
    Vector GetAbsOrigin(){return origin;}
    int GetRenderHandle(){return 1;}
    ParticleProperty* ParticleProp(){return &property;}
    const char* GetParticleEffectName(){return "spitter_areaofdenial";}
    Drawable* GetDrawable(int fireIndex);
    void UpdateSpitParticles(); void RecomputeBounds(); void SynchronizeDrawables();
};
'''
start = source.index('C_Inferno::Drawable *C_Inferno::GetDrawable(')
end = source.index('void C_Inferno::SynchronizeDrawables(', start)
body = stub + '\n' + '\n'.join(function(name) for name in ('UpdateSpitParticles', 'RecomputeBounds', 'SynchronizeDrawables')) + '\n' + source[start:end]
body += r'''
int main(){
    C_Inferno pool;
    pool.UpdateSpitParticles(); assert(!pool.m_spitEffect);
    pool.m_fireCount=1; pool.m_fireXDelta[0]=100; pool.m_bFireIsBurning[0]=true;
    pool.SynchronizeDrawables(); assert(pool.m_drawableCount==1);
    assert(pool.m_minBounds.x<=170&&pool.m_maxBounds.x>=230&&pool.m_maxBounds.z>=380&&leaf.calls==1);
    pool.UpdateSpitParticles(); assert(pool.property.creates==1&&pool.property.attach==PATTACH_ABSORIGIN);
    assert(pool.m_spitEffect->cp[0].x==200&&pool.m_spitEffect->bbox);
    assert(effects->calls==1&&effects->light.origin.z==364&&effects->light.radius==30&&effects->light.color.exponent==5);
    assert(effects->light.color.r==254&&effects->light.color.g==100&&effects->light.color.b==10);
    int firstLight=effects->lastKey;
    pool.m_fireCount=64;
    for(int i=1;i<64;++i){pool.m_fireXDelta[i]=100+100*i;pool.m_bFireIsBurning[i]=true;}
    pool.SynchronizeDrawables(); pool.UpdateSpitParticles();
    assert(pool.m_drawableCount==64&&pool.property.creates==1&&pool.m_spitEffect->points==64);
    assert(pool.m_maxBounds.x>=6530&&pool.m_spitEffect->cp[63].x==6500);
    pool.m_drawable[0].m_state=C_Inferno::BURNING;
    pool.UpdateSpitParticles(); assert(pool.property.creates==1);
    InfernoFire.value=0; pool.UpdateSpitParticles(); assert(!pool.m_spitEffect&&pool.property.effect.stop==1);
    InfernoFire.value=2; pool.UpdateSpitParticles(); assert(pool.m_spitEffect&&pool.property.creates==2);
    for(int i=0;i<64;++i)pool.m_bFireIsBurning[i]=false;
    pool.SynchronizeDrawables(); pool.UpdateSpitParticles();
    assert(!pool.m_spitEffect&&pool.property.effect.stop==2);
    assert(pool.m_minBounds.x==100&&pool.m_maxBounds.x==100&&pool.m_minBounds.y==200&&pool.m_maxBounds.z==300);
    pool.UpdateSpitParticles(); assert(pool.property.creates==2);
    C_Inferno moving;
    moving.m_fireCount=2; moving.m_bFireIsBurning[0]=moving.m_bFireIsBurning[1]=true;
    moving.m_fireXDelta[1]=5; // separate server slots must never merge
    moving.entityIndex=11;
    int lightCalls=effects->calls;
    moving.SynchronizeDrawables(); moving.UpdateSpitParticles();
    assert(moving.m_drawableCount==2&&moving.m_spitEffect->cp[1].x==105);
    assert(effects->calls==lightCalls+1&&effects->lastKey!=firstLight);
    moving.origin=Vector(300,400,500); moving.SynchronizeDrawables(); moving.UpdateSpitParticles();
    assert(moving.m_drawableCount==2&&moving.m_spitEffect->cp[0].x==300&&moving.m_spitEffect->cp[1].x==305);
    assert(moving.m_minBounds.x<=270&&moving.m_maxBounds.x>=335&&moving.m_maxBounds.z>=580);
    moving.m_bFireIsBurning[0]=false; moving.SynchronizeDrawables();
    assert(moving.m_drawable[0].m_state==C_Inferno::FIRE_OUT&&moving.m_drawable[1].m_state==C_Inferno::STARTING);
    lightCalls=effects->calls;moving.UpdateSpitParticles();assert(effects->calls==lightCalls);
    InfernoDlights.value=0;moving.m_drawable[0].m_state=C_Inferno::BURNING;moving.UpdateSpitParticles();assert(effects->calls==lightCalls);
    puts("PASS: empty, first patch bounds, 64 CPs, enable/disable, shared expiry, stable slots, moving origin, retail acid lights");
}
'''
compiler = shutil.which('clang++') or shutil.which('g++')
if not compiler:
    raise SystemExit('clang++ or g++ required')
with tempfile.TemporaryDirectory() as directory:
    cpp = pathlib.Path(directory) / 'probe.cpp'
    exe = pathlib.Path(directory) / 'probe.exe'
    cpp.write_text(body)
    subprocess.run([compiler, '-std=c++17', str(cpp), '-o', str(exe)], check=True)
    subprocess.run([str(exe)], check=True)
