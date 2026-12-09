"""Compare actual old/new hitbox resolver and exercise the particle/pose guards."""
from pathlib import Path
import subprocess
root=Path(__file__).resolve().parents[2]
bak=root/'porting/logs/common_death_gore_backup_20261204'
old=(bak/'Infected.cpp.before').read_text(encoding='utf-8')
new=(root/'game/shared/terror/ZombieBot/Infected/Infected.cpp').read_text(encoding='utf-8')
client=(root/'game/client/terror/c_infected.cpp').read_text(encoding='utf-8')
def extract(s,name):
    a=s.index(name); b=s.index('{',a); depth=1; c=b+1
    while depth:
        depth+=(s[c]=='{')-(s[c]=='}');c+=1
    return s[a:c]
assert 'RecordWound( adjusted, vecDir, *ptr, hitboxResolved )' in new
assert 'if ( !hitboxResolved && !ResolveWoundHitbox' in new
assert 'SpawnNewWoundFragments( &saved )' in client
assert client.count('ReadParticleConfigFile( "particles/blood_fx.pcf", true )')==1
assert 's_BloodParticleLoadAttempted = false;' in extract(client,'void LevelInitPreEntity()')
fixture=r'''
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cassert>
#include <cfloat>
#include <random>
#include <vector>
#include <string>
#define VPROF_BUDGET(a,b) ((void)0)
#define MIN std::min
#define MAX std::max
using std::clamp;
constexpr int HITGROUP_GENERIC=0,HITGROUP_HEAD=1,HITGROUP_RIGHTLEG=7,MAXSTUDIOBONES=32,BONE_USED_BY_ANYTHING=1,SURF_HITBOX=0x8000;
struct Vector{float x=0,y=0,z=0;Vector operator-(const Vector& b)const{return{x-b.x,y-b.y,z-b.z};}Vector operator+(const Vector& b)const{return{x+b.x,y+b.y,z+b.z};}Vector operator*(float f)const{return{x*f,y*f,z*f};}float& operator[](int i){return (&x)[i];}float operator[](int i)const{return (&x)[i];}float LengthSqr()const{return x*x+y*y+z*z;}float NormalizeInPlace(){float n=sqrtf(LengthSqr());if(n)*this=*this*(1/n);return n;}};
float DotProduct(const Vector&a,const Vector&b){return a.x*b.x+a.y*b.y+a.z*b.z;}
struct matrix3x4_t{Vector t;};using matrix3x4a_t=matrix3x4_t;
void MatrixCopy(const matrix3x4_t&a,matrix3x4_t&b){b=a;}
void VectorTransform(const Vector&a,const matrix3x4_t&m,Vector&b){b=a+m.t;}
void VectorITransform(const Vector&a,const matrix3x4_t&m,Vector&b){b=a-m.t;}
struct mstudiobbox_t{int bone,group;Vector bbmin,bbmax;};
struct mstudiohitboxset_t{std::vector<mstudiobbox_t> boxes;int numhitboxes=0;mstudiobbox_t* pHitbox(int i){return &boxes[i];}};
struct Bone{const char* name="0";const char* pszName(){return name;}};
struct CStudioHdr{mstudiohitboxset_t set;Bone bones[MAXSTUDIOBONES];int numbones(){return MAXSTUDIOBONES;}mstudiohitboxset_t* pHitboxSet(int){return &set;}Bone* pBone(int i){return &bones[i];}};
int HitgroupFromBoneName(const char* p){return p[0]-'0';}
struct trace_t{int hitbox,hitgroup;Vector startpos,endpos;struct{int flags=0;} surface;};
struct Infected{int calls=0;matrix3x4_t transforms[MAXSTUDIOBONES];int GetHitboxSet(){return 0;}void GetBoneTransform(int i,matrix3x4_t&t){++calls;t=transforms[i];}};
'''+extract(old,'static bool ResolveWoundHitbox(').replace('ResolveWoundHitbox','OldResolve')+'\n'+extract(new,'static bool ResolveWoundHitbox(').replace('ResolveWoundHitbox','NewResolve')+r'''
struct ParticleManager{int reads=0;bool loaded=false;void* FindParticleSystem(const char* name){return std::string(name)=="present"||(loaded&&std::string(name)=="fallback")?this:nullptr;}bool ReadParticleConfigFile(const char*,bool){++reads;loaded=true;return true;}};
ParticleManager manager;ParticleManager* g_pParticleSystemMgr=&manager;bool s_BloodParticleLoadAttempted=false;
'''+extract(client,'static bool EnsureTerrorBloodParticle(')+r'''
struct Globals{float curtime=1;} globals;Globals* gpGlobals=&globals;
struct C_BaseAnimating {struct AutoAllowBoneAccess{AutoAllowBoneAccess(bool,bool){}};int setups=0,samples=0;bool ragdoll=false,fail=false;CStudioHdr hdr;CStudioHdr* GetModelPtr(){return &hdr;}bool SetupBones(matrix3x4a_t* out,int n,int,float){++setups;if(fail)return false;for(int i=0;i<n;++i)out[i].t={float(i),0,0};return true;}bool IsRagdoll(){return ragdoll;}void GetRagdollInitBoneArrays(matrix3x4a_t* p,matrix3x4a_t* n,matrix3x4a_t* c,float){++samples;for(int i=0;i<MAXSTUDIOBONES;++i){p[i].t.x-=1;n[i].t=c[i].t;}}};
'''+extract(client,'struct TerrorGibPose')+r''';
int main(){
  std::mt19937 rng(42);Infected inf;CStudioHdr hdr;const char* names[]={"0","1","2","3","4","5","6","7","8"};
  for(int i=0;i<24;++i){inf.transforms[i].t={float(i*4),0,0};hdr.bones[i].name=names[(i%8)+1];hdr.set.boxes.push_back({i,i%8+1,{-1,-1,-1},{1,1,1}});}hdr.set.numhitboxes=int(hdr.set.boxes.size());
  long long oldCalls=0,newCalls=0;for(int k=0;k<10000;++k){int i=rng()%24;trace_t a={i,int(rng()%8),{-100,0,0},{float(i*4)+float(int(rng()%31)-15)*.2f,float(rng()%8),0}};if(k%11==0)a.hitbox=-1;if(k%13==0)a.hitgroup=0;trace_t b=a;inf.calls=0;bool x=OldResolve(&inf,&hdr,a);oldCalls+=inf.calls;inf.calls=0;bool y=NewResolve(&inf,&hdr,b);newCalls+=inf.calls;assert(x==y);if(x)assert(a.hitbox==b.hitbox&&a.hitgroup==b.hitgroup);}
  trace_t a={23,2,{-100,0,0},{92,0,0}};hdr.bones[23].name="2";trace_t b=a;inf.calls=0;assert(OldResolve(&inf,&hdr,a));int oldPrecise=inf.calls;inf.calls=0;assert(NewResolve(&inf,&hdr,b));assert(inf.calls==1&&a.hitbox==b.hitbox&&a.hitgroup==b.hitgroup);
  hdr.bones[23].name="1";trace_t head={23,3,{-100,0,0},{92,0,0}};head.surface.flags=SURF_HITBOX;assert(NewResolve(&inf,&hdr,head,true)&&head.hitbox==23&&head.hitgroup==HITGROUP_HEAD);
  trace_t projected={-1,0,{-100,0,0},{92,3,0}};assert(NewResolve(&inf,&hdr,projected,true)&&projected.hitbox==23&&projected.hitgroup==HITGROUP_HEAD&&projected.endpos.y==1);
  assert(EnsureTerrorBloodParticle("present"));assert(manager.reads==0);assert(EnsureTerrorBloodParticle("fallback"));for(int i=0;i<100;++i)assert(!EnsureTerrorBloodParticle("missing"));assert(manager.reads==1);assert(EnsureTerrorBloodParticle("fallback"));s_BloodParticleLoadAttempted=false;manager.loaded=false;assert(EnsureTerrorBloodParticle("fallback"));assert(manager.reads==2);
  C_BaseAnimating source;TerrorGibPose batch;for(int i=0;i<8;++i)assert(batch.Ensure(&source,.1f));assert(source.setups==1&&source.samples==1&&batch.previous[4].t.x==3&&batch.current[4].t.x==4);TerrorGibPose other;source.ragdoll=true;assert(other.Ensure(&source,.1f));assert(source.setups==2&&source.samples==1&&other.previous[4].t.x==4);TerrorGibPose retry;source.fail=true;assert(!retry.Ensure(&source,.1f));source.fail=false;assert(retry.Ensure(&source,.1f));
  std::printf("PASS: 10000 old/new hitbox cases; bone queries %lld -> %lld, precise late hit %d -> 1; blood PCF once per level; 8 cuts share 1 bone sample\n",oldCalls,newCalls,oldPrecise);
}
'''
out=root/'porting/build_validation/common_death_gore_20261204';out.mkdir(parents=True,exist_ok=True);(out/'probe.cpp').write_text(fixture,encoding='ascii');setup=Path('C:/Program Files/Microsoft Visual Studio/2022/Community/VC/Auxiliary/Build/vcvars64.bat');(out/'check.cmd').write_text(f'@echo off\ncall "{setup}" >nul\nif errorlevel 1 exit /b 1\ncl /nologo /std:c++17 /EHsc /O2 /MD probe.cpp /Fe:probe.exe\nif errorlevel 1 exit /b 1\nprobe.exe\n');result=subprocess.run(['cmd.exe','/d','/c',str(out/'check.cmd')],cwd=out,capture_output=True,text=True);(out/'result.txt').write_text(result.stdout+result.stderr);print(result.stdout+result.stderr);raise SystemExit(result.returncode)
