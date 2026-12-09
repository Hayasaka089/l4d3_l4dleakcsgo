"""Compile the real droplet think method with deterministic trace/physics adapters."""
from pathlib import Path
import subprocess
import tempfile

ROOT = Path(__file__).resolve().parents[2]
src = (ROOT / 'game/shared/terror/Abilities/Vomit.cpp').read_text(encoding='utf-8')
start = src.index('void CVomitParticle::FlyThink()')
think = src[start:src.index('\nBEGIN_DATADESC( CVomit )', start)]
start = src.index('unsigned int PhysicsSolidMaskForEntity() const OVERRIDE')
mask = src[start:src.index('\n\tvoid Spawn()', start)].replace(' OVERRIDE', '')
cpp = r'''
#include <assert.h>
#include <stdio.h>
struct Vector { float x,y,z; Vector(float a=0,float b=0,float c=0):x(a),y(b),z(c){} Vector operator+(Vector v)const{return {x+v.x,y+v.y,z+v.z};} Vector operator*(float f)const{return {x*f,y*f,z*f};} void operator*=(float f){*this=*this*f;} };
enum { CONTENTS_SOLID=1, CONTENTS_WINDOW=2, CONTENTS_GRATE=8, CONTENTS_MOVEABLE=0x4000, CONTENTS_PLAYERCLIP=0x10000, CONTENTS_MONSTER=0x2000000, COLLISION_GROUP_NONE=0 };
struct CBaseEntity {} owner, wall, survivor, clip, grate;
struct trace_t { bool startsolid=false,allsolid=false;float fraction=1;CBaseEntity* m_pEnt=nullptr; };
struct CTraceFilterSkipTwoEntities { CBaseEntity* self,*owner;CTraceFilterSkipTwoEntities(CBaseEntity* a,CBaseEntity* b,int group):self(a),owner(b){assert(group==0);} };
struct Globals {float curtime=0;} globals,*gpGlobals=&globals;
struct Var {float value;float GetFloat(){return value;}} z_vomit_lifetime{.5f},z_vomit_velocityfadestart{.3f},z_vomit_velocityfadeend{.5f},z_vomit_drag{.89f},z_vomit_float{-130};
float RemapValClamped(float x,float a,float b,float c,float d){float t=(x-a)/(b-a);if(t<0)t=0;if(t>1)t=1;return c+t*(d-c);}
struct CVomitParticle:CBaseEntity {float m_flExpires=.5f;Vector m_vecPreviousPosition,m_vecVelocity{100,0,0},m_vecInherited,origin,velocity;int removals=0,hits=0,thinks=0;CBaseEntity* hit=nullptr;CBaseEntity* GetOwnerEntity(){return &owner;}Vector GetAbsOrigin(){return origin;}void SetAbsVelocity(Vector v){velocity=v;}void SetNextThink(float){++thinks;}void OnCollide(CBaseEntity* e){++hits;hit=e;}void FlyThink();
''' + mask + r'''
};
void UTIL_Remove(CVomitParticle* p){++p->removals;}
// Trace adapter: candidates near the line but outside it are not ray hits.
struct Candidate {CBaseEntity* entity=nullptr;unsigned contents=0;bool onRay=false;bool startsolid=false;float fraction=.5f;} candidate;
int traces=0;
void UTIL_TraceLine(Vector from,Vector to,unsigned mask,CTraceFilterSkipTwoEntities* filter,trace_t* tr){
 ++traces;assert(from.x<=to.x);assert(mask==0x2004003);assert(filter->owner==&owner);
 if((candidate.contents&mask)&&candidate.entity!=filter->owner&&candidate.entity!=filter->self&&candidate.onRay){tr->fraction=candidate.fraction;tr->m_pEnt=candidate.entity;tr->startsolid=candidate.startsolid;}
}
''' + think + r'''
int main(){
 CVomitParticle p;p.origin.x=10;candidate={&wall,CONTENTS_SOLID,false};p.FlyThink();assert(p.hits==0&&p.thinks==1&&p.m_vecPreviousPosition.x==10);
 candidate={&grate,CONTENTS_GRATE,true};p.origin.x=20;p.FlyThink();assert(p.hits==0&&p.thinks==2);
 candidate={&clip,CONTENTS_PLAYERCLIP,true};p.origin.x=30;p.FlyThink();assert(p.hits==0);
 candidate={&owner,CONTENTS_MONSTER,true};p.FlyThink();assert(p.hits==0);
 candidate={nullptr,CONTENTS_SOLID,true,true,0};p.FlyThink();assert(p.hits==0);
 candidate={&wall,CONTENTS_SOLID,true};p.FlyThink();assert(p.hits==1&&p.hit==&wall);
 CVomitParticle q;q.origin.x=10;candidate={&survivor,CONTENTS_MONSTER,true};q.FlyThink();assert(q.hits==1&&q.hit==&survivor);
 CVomitParticle glass;candidate={&wall,CONTENTS_WINDOW,true};glass.FlyThink();assert(glass.hits==1);
 CVomitParticle movable;candidate={&wall,CONTENTS_MOVEABLE,true};movable.FlyThink();assert(movable.hits==1);
 globals.curtime=.5f;int before=traces;p.FlyThink();assert(p.removals==1&&traces==before);
 puts("PASS: secondary ray near-miss, clip/grate, owner, missing hit entity, valid blockers, survivor and expiry");
}
'''
with tempfile.TemporaryDirectory(prefix='vomit_ray_') as directory:
    path = Path(directory) / 'test.cpp'
    exe = path.with_suffix('.exe')
    path.write_text(cpp, encoding='utf-8')
    subprocess.run(['clang++', '-std=c++17', str(path), '-o', str(exe)], check=True)
    subprocess.run([str(exe)], check=True)
