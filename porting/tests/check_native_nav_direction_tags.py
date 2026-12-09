"""Verify native Compass collation bytes and execute the live NAV producer."""
from pathlib import Path
import struct
import subprocess
import tempfile

ROOT = Path(__file__).resolve().parents[2]
mesh = (ROOT / 'game/server/terror/terror_nav_mesh.cpp').read_text(encoding='latin1')
area = (ROOT / 'game/server/terror/terror_nav_area.cpp').read_text(encoding='latin1')
native = Path('C:/ReverseEngineering/L4D2/Server/Binary/server.so')


def body(source, signature):
    start = source.index(signature)
    brace = source.index('{', start)
    depth, end = 1, brace + 1
    while depth:
        depth += (source[end] == '{') - (source[end] == '}')
        end += 1
    return source[start:end]


if native.is_file():
    b = native.read_bytes()
    assert b[0xd19e80:0xd19e88] == b'Compass\0'
    for address, constant in ((0xd1b9e0, 0.39269908169872414),
                              (0xc472e0, 6.283185307179586),
                              (0xd1b9e8, 1.2732395447351628)):
        assert struct.unpack_from('<d', b, address)[0] == constant
    # atan2f arguments: center.x-origin.x, center.y-origin.y.
    assert b[0xa4c48c:0xa4c491] == bytes.fromhex('f30f104630')
    assert b[0xa4c49f:0xa4c4a4] == bytes.fromhex('f30f10462c')
    assert b[0xa4c4fd:0xa4c501] == bytes.fromhex('f20f2cc0')
    assert b[0xa4c510:0xa4c513] == bytes.fromhex('c1e018')
    assert b[0x965a09:0x965a0f] == bytes.fromhex('09902c010000')
    assert b[0xa4c517] == 0xe8
    assert 0xa4c51c + struct.unpack_from('<i', b, 0xa4c518)[0] == 0x965a00

# NAV save strips the tag; raw attribute mutations remain available to scripts.
assert 'm_spawnAttributes & 0x0019ffe6' in body(area, 'void TerrorNavArea::Save(')
assert 0x0019ffe6 & 0x07000000 == 0

fixture = r'''
#include <cassert>
#include <cmath>
#include <cstring>
#include <vector>
struct Vector {
 float x,y,z;
 Vector(float X=0,float Y=0,float Z=0):x(X),y(Y),z(Z){}
 Vector operator-(const Vector &r)const{return Vector(x-r.x,y-r.y,z-r.z);}
};
using QAngle=Vector;
void AngleVectors(const QAngle &a,Vector *v){
 const float p=a.x*0.017453292519943295f,y=a.y*0.017453292519943295f;
 *v=Vector(cosf(p)*cosf(y),cosf(p)*sinf(y),-sinf(p));
}
struct CBaseEntity { Vector pos,angles; Vector GetAbsOrigin(){return pos;} QAngle GetAbsAngles(){return angles;} } compass;
struct EntityList {bool found=false;CBaseEntity *FindEntityByName(void *start,const char *name){assert(!start&&!strcmp(name,"Compass"));return found?&compass:nullptr;}} gEntList;
struct CNavArea{virtual ~CNavArea(){};Vector center;Vector GetCenter(){return center;}};
struct TerrorNavArea : CNavArea {
 unsigned int flags=0x20;
 void SetSpawnAttributes(unsigned int v){flags|=v;}
 unsigned int Tag()const{return (flags>>24)&7;}
};
std::vector<CNavArea*> TheNavAreas;
#define FOR_EACH_VEC(v,i) for(int i=0;i<(int)(v).size();++i)
struct TerrorNavMesh {void CollateSpawnDirectionTags();} mesh;
'''
fixture += body(mesh, 'void TerrorNavMesh::CollateSpawnDirectionTags(') + '\n'
fixture += r'''
int main(){
 TerrorNavArea sectors[8]; CNavArea other;
 const float points[8][2]={{1,0},{1,-1},{0,-1},{-1,-1},{-1,0},{-1,1},{0,1},{1,1}};
 for(int i=0;i<8;++i){sectors[i].center=Vector(points[i][0],points[i][1],i*100);TheNavAreas.push_back(&sectors[i]);}
 TheNavAreas.push_back(nullptr);TheNavAreas.push_back(&other);
 mesh.CollateSpawnDirectionTags();
 for(int i=0;i<8;++i){assert(sectors[i].Tag()==(unsigned)i);assert((sectors[i].flags&0xffffff)==0x20);}
 mesh.CollateSpawnDirectionTags();
 for(int i=0;i<8;++i)assert(sectors[i].Tag()==(unsigned)i);
 // Translate and rotate Compass by 90 degrees, independent of elevation.
 compass.pos=Vector(400,-200,1000);compass.angles=QAngle(0,90,0);gEntList.found=true;
 for(int i=0;i<8;++i){sectors[i].flags=0x2000;sectors[i].center=Vector(400+points[i][0]*100,-200+points[i][1]*100,-50);}
 mesh.CollateSpawnDirectionTags();
 for(int i=0;i<8;++i){assert(sectors[i].Tag()==(unsigned)((i+2)%8));assert((sectors[i].flags&0xffffff)==0x2000);}
 // Native OR does not erase an existing tag even when Compass changes.
 compass.angles=QAngle(0,0,0);mesh.CollateSpawnDirectionTags();
 for(int i=0;i<8;++i)assert(sectors[i].Tag()==(unsigned)(((i+2)%8)|i));
 // Boundaries either side of +22.5 degrees clockwise from the default forward.
 gEntList.found=false;
 for(int i=0;i<2;++i){float a=(i?22.6f:22.4f)*0.017453292519943295f;sectors[i].flags=0;sectors[i].center=Vector(cosf(a),-sinf(a),0);}
 mesh.CollateSpawnDirectionTags();assert(sectors[0].Tag()==0&&sectors[1].Tag()==1);
}
'''
with tempfile.TemporaryDirectory(prefix='nav_direction_tags_', dir=ROOT / 'porting/tests') as folder:
    p = Path(folder)
    (p / 'test.cpp').write_text(fixture)
    (p / 'test.cmd').write_text('@echo off\ncall "C:/Program Files/Microsoft Visual Studio/2022/Community/VC/Auxiliary/Build/vcvars64.bat" >nul\ncl /nologo /EHsc /fp:precise test.cpp /Fe:test.exe\nif errorlevel 1 exit /b 1\ntest.exe\n')
    result = subprocess.run(['cmd', '/d', '/c', str(p / 'test.cmd')], cwd=p, capture_output=True, text=True)
    print(result.stdout + result.stderr)
    assert result.returncode == 0
print('PASS: native Compass constants, runtime OR tag, all eight bins and collation fixture')
