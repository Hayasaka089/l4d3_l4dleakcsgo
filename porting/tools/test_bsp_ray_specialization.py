"""Compare the production specialized traversal against the untouched native one."""
from pathlib import Path
import subprocess
import json
import os

ROOT = Path(__file__).resolve().parents[2]
OUT = ROOT/'porting/compiler_optimization_v4/traversal_test'
OUT.mkdir(exist_ok=True)
common = (ROOT/'utils/common/bsplib.cpp').read_bytes().decode('latin-1')
begin = common.index('static bool EnumerateNodesAlongRay_R(')
end = common.index('\n\nbool EnumerateNodesAlongRay(', begin)
original = common[begin:end]
prefix = r'''
#include <vector>
#include <cstdint>
#include <cstring>
#include <cstdio>
#include <cstdlib>
#include <cmath>
using intp = intptr_t;
struct Vector {
    float v[3];
    float operator[](int i) const { return v[i]; }
};
float DotProduct(const Vector &a,const Vector &b) {
    return a[0]*b[0]+a[1]*b[1]+a[2]*b[2];
}
struct Ray_t { Vector m_Start, m_Delta; };
struct dnode_t { int planenum, children[2]; };
struct dplane_t { Vector normal; float dist; int type; };
dnode_t dnodes[127];
dplane_t dplanes[127];
constexpr int PLANE_Z = 2;
#define TEST_EPSILON (0.03125)
struct IBSPNodeEnumerator {
    virtual bool EnumerateNode(int,const Ray_t&,float,intp)=0;
    virtual bool EnumerateLeaf(int,const Ray_t&,float,float,intp)=0;
};
struct Event {
    int id; float start,end;
    bool operator==(const Event &b) const {
        return id==b.id && !memcmp(&start,&b.start,4) && !memcmp(&end,&b.end,4);
    }
};
struct Collector : IBSPNodeEnumerator {
    std::vector<Event> visits;
    unsigned salt;
    bool EnumerateNode(int id,const Ray_t&,float f,intp) override {
        visits.push_back({id,f,f}); return (salt ^ (id*1777u)) % 19 != 0;
    }
    bool EnumerateLeaf(int id,const Ray_t&,float a,float b,intp) override {
        visits.push_back({-id-1,a,b}); return (salt ^ (id*3337u)) % 13 != 0;
    }
};
'''
suffix = r'''
int main() {
    uint32_t rng = 722013u;
    auto random = [&]() { rng ^= rng<<13; rng ^= rng>>17; rng ^= rng<<5; return rng; };
    for(int i=0;i<127;i++) {
        dnodes[i].planenum=i;
        for(int side=0;side<2;side++) {
            int child=2*i+1+side;
            dnodes[i].children[side]=child<127?child:-child;
        }
        auto &p=dplanes[i];
        p.type=i%6;
        for(int axis=0;axis<3;axis++) p.normal.v[axis]=p.type<3?(axis==p.type?1.f:0.f):float(int(random()%2001)-1000)/1000.f;
        p.dist=float(int(random()%65)-32)*0.03125f;
    }
    size_t events=0;
    for(int i=0;i<120000;i++) {
        Ray_t ray;
        for(int axis=0;axis<3;axis++) {
            ray.m_Start.v[axis]=float(int(random()%65537)-32768)/64.f;
            ray.m_Delta.v[axis]=float(int(random()%65537)-32768)/32.f;
        }
        // Boundaries, parallel rays, zero length, signed zero and epsilon ties.
        if(i%3==0) ray.m_Delta.v[i%3]=0.f;
        if(i%7==0) ray.m_Start.v[0]=dplanes[0].dist;
        if(i%11==0) ray.m_Start.v[0]=dplanes[0].dist+0.03125f;
        if(i%13==0) ray.m_Start.v[0]=dplanes[0].dist-0.03125f;
        if(i%17==0) ray.m_Delta={{-0.f,0.f,-0.f}};
        if(i%23==0) ray.m_Delta={{0.f,0.f,32768.f}};
        Collector a,b; a.salt=b.salt=random();
        bool old=EnumerateNodesAlongRay_R(0,ray,0.f,1.f,&a,0);
        bool next=TerrorEnumerateNodesAlongRay(0,ray,0.f,1.f,&b,0);
        if(old!=next || a.visits!=b.visits) {
            printf("Traversal mismatch ray %d\n",i); return 1;
        }
        events+=a.visits.size();
    }
    printf("120000 rays matched, %zu callback events/fracs bit-identical.\n",events);
}
'''
header = ROOT/'porting/compiler_optimization_v4/experiments/terror_bsp_ray.h'
source = OUT/'compare.cpp'
source.write_text(prefix+original+'\n#include "'+header.as_posix()+'"\n'+suffix)
project = OUT/'compare.vcxproj'
project.write_text('''<Project DefaultTargets="Build" xmlns="http://schemas.microsoft.com/developer/msbuild/2003">
  <ItemGroup Label="ProjectConfigurations"><ProjectConfiguration Include="Release|x64"><Configuration>Release</Configuration><Platform>x64</Platform></ProjectConfiguration></ItemGroup>
  <PropertyGroup Label="Globals"><WindowsTargetPlatformVersion>10.0</WindowsTargetPlatformVersion></PropertyGroup>
  <Import Project="$(VCTargetsPath)\\Microsoft.Cpp.Default.props" />
  <PropertyGroup Label="Configuration"><ConfigurationType>Application</ConfigurationType><PlatformToolset>v143</PlatformToolset></PropertyGroup>
  <Import Project="$(VCTargetsPath)\\Microsoft.Cpp.props" />
  <PropertyGroup><OutDir>$(ProjectDir)</OutDir><IntDir>$(ProjectDir)obj\\</IntDir><LinkIncremental>false</LinkIncremental></PropertyGroup>
  <ItemDefinitionGroup><ClCompile><Optimization>MaxSpeed</Optimization><FloatingPointModel>Fast</FloatingPointModel><LanguageStandard>stdcpp17</LanguageStandard><ExceptionHandling>Sync</ExceptionHandling><DebugInformationFormat>None</DebugInformationFormat></ClCompile><Link><GenerateDebugInformation>false</GenerateDebugInformation></Link></ItemDefinitionGroup>
  <ItemGroup><ClCompile Include="compare.cpp" /></ItemGroup>
  <Import Project="$(VCTargetsPath)\\Microsoft.Cpp.targets" />
</Project>''')
msbuild = Path(os.environ.get('ProgramFiles',r'C:\Program Files'))/'Microsoft Visual Studio/2022/Community/MSBuild/Current/Bin/MSBuild.exe'
with (OUT/'compile.log').open('w') as log:
    result = subprocess.run([str(msbuild),str(project),'/p:Configuration=Release','/p:Platform=x64','/v:minimal'],stdout=log,stderr=subprocess.STDOUT)
assert result.returncode==0,(OUT/'compile.log').read_text(errors='replace')
result=subprocess.run([str(OUT/'compare.exe')],cwd=OUT,capture_output=True,text=True)
assert result.returncode==0,result.stdout+result.stderr
text=result.stdout
(OUT/'result.txt').write_text(text)
print(text,end='')
(OUT/'result.json').write_text(json.dumps({'passed':True,'rays':120000,'native_reference':'utils/common/bsplib.cpp (extracted unchanged)','output':text},indent=2))
