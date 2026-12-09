"""Compile production anatomy gates, triangle projection and weighted skinning."""
from pathlib import Path
import subprocess
import tempfile

ROOT = Path(__file__).resolve().parents[2]


def function(text, signature):
    start = text.index(signature)
    opening = text.index('{', start)
    end, depth = opening+1, 1
    while depth:
        depth += (text[end] == '{') - (text[end] == '}')
        end += 1
    return text[start:end]


catalog = (ROOT/'game/shared/terror/infected_wound_catalog.h').read_text(encoding='utf-8')
geometry = (ROOT/'game/shared/terror/infected_wound_geometry.h').read_text(encoding='utf-8')
client = (ROOT/'game/client/terror/c_infected.cpp').read_text(encoding='utf-8')
server = (ROOT/'game/shared/terror/ZombieBot/Infected/Infected.cpp').read_text(encoding='utf-8')
assert 'const bool headRupture' not in server
assert 'SpawnAuthoredCutoutGibs( source, state, slot, force )' in client
assert 'definition->m_Gibs[n].String()' in client
assert 'ConcatTransforms( sourceBone, hdr->pBone( anchor )->poseToBone, placement )' in client
assert 'TerrorBulletTriangleHit( trace.endpos-ray*8' in client
assert 'world += triangle[k] * hole.surfaceWeights[k]' in client
assert 'hole.radius = clamp( 0.22f' in client
assert 'SetTerrorCorpseImpactDamage( &corpseImpact )' in (ROOT/'game/shared/cstrike15/cs_player_shared.cpp').read_bytes().decode('latin1')

production = function(catalog, 'struct TerrorGoreImpact')+';\n'
production += '\n'.join([
    function(catalog, 'static bool TerrorFirearmCanMakeMajorWound('),
    function(catalog, 'static bool TerrorWeaponCanSever('),
    function(geometry, 'inline bool TerrorBulletTriangleHit('),
    function(client, 'static Vector TerrorBulletSurfaceVertex('),
])

fixture = r'''
#include <algorithm>
#include <cassert>
#include <cmath>
#include <cstdio>
#define MIN std::min
enum {HITGROUP_HEAD=1,HITGROUP_CHEST,HITGROUP_STOMACH,HITGROUP_LEFTARM,HITGROUP_RIGHTARM,HITGROUP_LEFTLEG,HITGROUP_RIGHTLEG};
struct Vector {
    float x=0,y=0,z=0;
    Vector()=default; Vector(float a,float b,float c):x(a),y(b),z(c){}
    void Init(float a=0,float b=0,float c=0){x=a;y=b;z=c;}
    float operator[](int i)const{return (&x)[i];}
    Vector operator+(Vector b)const{return {x+b.x,y+b.y,z+b.z};}
    Vector operator-(Vector b)const{return {x-b.x,y-b.y,z-b.z};}
    Vector operator*(float b)const{return {x*b,y*b,z*b};}
    Vector& operator+=(Vector b){x+=b.x;y+=b.y;z+=b.z;return *this;}
};
const Vector vec3_origin;
float DotProduct(Vector a,Vector b){return a.x*b.x+a.y*b.y+a.z*b.z;}
void CrossProduct(Vector a,Vector b,Vector&c){c={a.y*b.z-a.z*b.y,a.z*b.x-a.x*b.z,a.x*b.y-a.y*b.x};}
struct matrix3x4_t {float m[3][4]={{1,0,0,0},{0,1,0,0},{0,0,1,0}};};
void VectorTransform(Vector p,const matrix3x4_t&m,Vector&o){o={m.m[0][0]*p.x+m.m[0][1]*p.y+m.m[0][2]*p.z+m.m[0][3],m.m[1][0]*p.x+m.m[1][1]*p.y+m.m[1][2]*p.z+m.m[1][3],m.m[2][0]*p.x+m.m[2][1]*p.y+m.m[2][2]*p.z+m.m[2][3]};}
struct GetTriangles_Vertex_t {Vector m_Position;int m_NumBones=0;int m_BoneIndex[4]={};float m_BoneWeight[4]={};};
''' + production + r'''
int main(){
    TerrorGoreImpact pistol={400,1,1,false,false,false,1,36};
    for(int group=1;group<=7;++group)assert(!TerrorWeaponCanSever(group,pistol));
    TerrorGoreImpact unknown={400,5,0,false,false,false,1,0};
    assert(!TerrorWeaponCanSever(HITGROUP_HEAD,unknown));
    TerrorGoreImpact magnum={80,2.5,3,false,false,false,1,80};
    assert(TerrorWeaponCanSever(HITGROUP_HEAD,magnum));
    assert(!TerrorWeaponCanSever(HITGROUP_STOMACH,magnum));
    TerrorGoreImpact shotgun={60,0,0,false,false,true,1,8};
    assert(TerrorWeaponCanSever(HITGROUP_LEFTARM,shotgun));
    shotgun.damage=400;assert(!TerrorWeaponCanSever(HITGROUP_STOMACH,shotgun));
    TerrorGoreImpact blade={100,2,0,true,true,false,1,0};
    assert(TerrorWeaponCanSever(HITGROUP_LEFTLEG,blade));
    assert(TerrorWeaponCanSever(HITGROUP_STOMACH,blade));
    blade.decapitates=false;assert(!TerrorWeaponCanSever(HITGROUP_HEAD,blade));
    const Vector a(-1,-1,0),b(1,-1,0),c(0,1,0);float t;Vector weights;
    assert(TerrorBulletTriangleHit(Vector(0,0,5),Vector(0,0,-10),a,b,c,t,weights));
    assert(std::fabs(t-.5f)<.00001f && std::fabs(weights.x-.25f)<.00001f && std::fabs(weights.z-.5f)<.00001f);
    assert(!TerrorBulletTriangleHit(Vector(5,0,5),Vector(0,0,-10),a,b,c,t,weights));
    assert(!TerrorBulletTriangleHit(Vector(0,0,5),Vector(0,0,-10),a,a,a,t,weights));
    assert(!TerrorBulletTriangleHit(Vector(0,0,5),Vector(0,0,10),a,b,c,t,weights));
    matrix3x4_t bones[2];bones[0].m[0][3]=10;bones[1].m[1][3]=20;
    GetTriangles_Vertex_t vertex;vertex.m_NumBones=2;vertex.m_BoneIndex[1]=1;vertex.m_BoneWeight[0]=.25;vertex.m_BoneWeight[1]=.75;
    const Vector p=TerrorBulletSurfaceVertex(vertex,bones,2);
    assert(std::fabs(p.x-2.5f)<.00001f && std::fabs(p.y-15)<.00001f);
    std::puts("PASS: pistol/unknown-context non-severing, powerful firearm and blade gates, no ballistic waist split, visible triangle projection, animated multi-bone surface anchoring.");
}
'''
setup = Path('C:/Program Files/Microsoft Visual Studio/2022/Community/VC/Auxiliary/Build/vcvars64.bat')
with tempfile.TemporaryDirectory(prefix='gore_surface_', dir=ROOT/'porting/tests') as folder:
    work = Path(folder)
    (work/'surface.cpp').write_text(fixture, encoding='utf-8')
    command = work/'check.cmd'
    command.write_text(f'@echo off\ncall "{setup}" >nul\ncl /nologo /EHsc /std:c++17 surface.cpp /Fe:surface.exe\nif errorlevel 1 exit /b 1\nsurface.exe\n')
    result = subprocess.run(['cmd.exe','/d','/c',str(command)], cwd=work, capture_output=True, text=True)
    print(result.stdout+result.stderr)
    assert result.returncode == 0
