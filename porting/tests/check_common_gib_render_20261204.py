"""Compare extracted production cap algorithms across changing poses and cache hits."""
from pathlib import Path
import subprocess
root=Path(__file__).resolve().parents[2]
old=(root/'porting/logs/common_gib_render_backup_20261204/c_infected.cpp.before').read_text(encoding='utf-8')
new=(root/'game/client/terror/c_infected.cpp').read_text(encoding='utf-8')
interior=(root/'game/client/terror/infected_wound_interior.h').read_text(encoding='utf-8')
def extract(s,name):
    a=s.index(name); b=s.index('{',a); d=1; e=b+1
    while d:
        d+=(s[e]=='{')-(s[e]=='}');e+=1
    return s[a:e]
assert 'm_pRagdoll->GetRagdoll()->allowStretch = true;' in new
assert 'object->EnableGravity( true );' in new
assert 'object->EnableMotion( true );' in new
assert 'SetSequence( 0 );' in new
assert 'RagdollMoved();' in new
assert 'capMaterial->IncrementReferenceCount();' not in new or 'capMaterial->DecrementReferenceCount();' in new
fixture=r'''
#include <algorithm>
#include <cassert>
#include <cmath>
#include <cstdio>
#include <vector>
#define VPROF_BUDGET(a,b) ((void)0)
struct Vector{float x=0,y=0,z=0;Vector()=default;Vector(float a,float b,float c):x(a),y(b),z(c){}Vector operator+(const Vector& v)const{return{x+v.x,y+v.y,z+v.z};}Vector operator-(const Vector& v)const{return{x-v.x,y-v.y,z-v.z};}Vector operator*(float f)const{return{x*f,y*f,z*f};}Vector& operator+=(const Vector& v){*this=*this+v;return *this;}Vector& operator/=(float f){*this=*this*(1/f);return *this;}float LengthSqr()const{return x*x+y*y+z*z;}bool operator==(const Vector&v)const{return x==v.x&&y==v.y&&z==v.z;}};
Vector vec3_origin;float DotProduct(const Vector&a,const Vector&b){return a.x*b.x+a.y*b.y+a.z*b.z;}void CrossProduct(const Vector&a,const Vector&b,Vector&c){c={a.y*b.z-a.z*b.y,a.z*b.x-a.x*b.z,a.x*b.y-a.y*b.x};}float VectorNormalize(Vector&v){float f=sqrtf(v.LengthSqr());if(f)v/=f;return f;}
template<class T>struct CUtlVector:std::vector<T>{int Count()const{return int(this->size());}void AddToTail(const T&v){this->push_back(v);}T& Tail(){return this->back();}void Remove(int i){this->erase(this->begin()+i);}void FastRemove(int i){(*this)[i]=this->back();this->pop_back();}void Purge(){this->clear();}void PurgeAndDeleteElements(){for(auto p:*this)delete p;this->clear();}bool IsValidIndex(int i)const{return i>=0&&i<Count();}};
template<class T,int N> using CUtlVectorFixedGrowable=CUtlVector<T>;
struct GetTriangles_Vertex_t{Vector m_Position;int bone;};struct GetTriangles_MaterialBatch_t{CUtlVector<GetTriangles_Vertex_t> m_Verts;CUtlVector<int> m_TriListIndices;};struct GetTriangles_Output_t{CUtlVector<GetTriangles_MaterialBatch_t> m_MaterialBatches;};struct matrix3x4_t{Vector offset;};int skinCalls=0,sectionCalls=0;Vector TerrorBulletSurfaceVertex(const GetTriangles_Vertex_t& v,const matrix3x4_t* skin,int count){++skinCalls;assert(v.bone<count);return v.m_Position+skin[v.bone].offset;}
struct InfectedWoundState{Vector center[8],scale[8],direction[8],up[8];int type[8]={};};
'''+extract(interior,'static bool TerrorSectionEdgeFraction(').replace('{','{++sectionCalls;',1)+'\n'+extract(old,'struct TerrorCapEdge').replace('TerrorCapEdge','OldEdge')+';\n'+extract(old,'static bool BuildTerrorWoundCap(').replace('BuildTerrorWoundCap','OldCap').replace('TerrorCapEdge','OldEdge')+'\n'+extract(new,'struct TerrorCapPoint')+';\n'+extract(new,'struct TerrorCapContour')+r''';
struct TerrorBulletModel {GetTriangles_Output_t geometry;CUtlVector<TerrorCapContour*> caps;~TerrorBulletModel(){caps.PurgeAndDeleteElements();}};struct {CUtlVector<TerrorBulletModel*> models;} s_BulletStore;
'''+extract(new,'struct TerrorCapEdge')+';\n'+extract(new,'static bool BuildTerrorCapContour(')+'\n'+extract(new,'static bool BuildTerrorWoundCap(')+r'''
int main(){TerrorBulletModel model;s_BulletStore.models.AddToTail(&model);GetTriangles_MaterialBatch_t mesh;Vector verts[]={{-1,-1,-1},{1,-1,-1},{1,1,-1},{-1,1,-1},{-1,-1,1},{1,-1,1},{1,1,1},{-1,1,1}};for(int i=0;i<8;++i)mesh.m_Verts.AddToTail({verts[i],i%2});int faces[]={0,1,5,0,5,4,1,2,6,1,6,5,2,3,7,2,7,6,3,0,4,3,4,7};for(int i:faces)mesh.m_TriListIndices.AddToTail(i);model.geometry.m_MaterialBatches.AddToTail(mesh);InfectedWoundState s;s.type[0]=4;s.direction[0]={0,0,1};s.up[0]={0,1,0};s.scale[0]={1,1,1};matrix3x4_t skin[2];int oldSections=0,newSections=0;for(int i=0;i<1000;++i){skin[0].offset={i*.01f,0,0};skin[1].offset={0,i*.01f,0};CUtlVector<Vector>a,b;sectionCalls=0;bool aok=OldCap(model.geometry,skin,2,s,0,a);oldSections+=sectionCalls;sectionCalls=0;bool bok=BuildTerrorWoundCap(model.geometry,skin,2,s,0,b,true);newSections+=sectionCalls;assert(aok&&bok&&a.Count()==b.Count());for(int k=0;k<a.Count();++k)assert((a[k]-b[k]).LengthSqr()<1e-8f);}
assert(newSections*1000==oldSections);CUtlVector<Vector> shadow;skinCalls=sectionCalls=0;assert(BuildTerrorWoundCap(model.geometry,skin,2,s,0,shadow,false));assert(skinCalls==0&&sectionCalls==0&&shadow.Count()==0);s.center[0]={0,0,20};assert(!BuildTerrorWoundCap(model.geometry,skin,2,s,0,shadow,false));sectionCalls=0;assert(!BuildTerrorWoundCap(model.geometry,skin,2,s,0,shadow,false));assert(sectionCalls==0);for(int i=0;i<50;++i){s.center[0]={0,0,float(i+30)};BuildTerrorWoundCap(model.geometry,skin,2,s,0,shadow,false);}assert(model.caps.Count()==32);printf("PASS: 1000 poses identical; contour edge tests %d -> %d; no shadow skinning; negative cache and bounded eviction\n",oldSections,newSections);}
'''
out=root/'porting/build_validation/common_gib_render_20261204';out.mkdir(parents=True,exist_ok=True);(out/'probe.cpp').write_text(fixture,encoding='ascii');setup=Path('C:/Program Files/Microsoft Visual Studio/2022/Community/VC/Auxiliary/Build/vcvars64.bat');(out/'check.cmd').write_text(f'@echo off\ncall "{setup}" >nul\nif errorlevel 1 exit /b 1\ncl /nologo /std:c++17 /EHsc /O2 /MD probe.cpp /Fe:probe.exe\nif errorlevel 1 exit /b 1\nprobe.exe\n');result=subprocess.run(['cmd.exe','/d','/c',str(out/'check.cmd')],cwd=out,capture_output=True,text=True);(out/'result.txt').write_text(result.stdout+result.stderr);print(result.stdout+result.stderr);raise SystemExit(result.returncode)
