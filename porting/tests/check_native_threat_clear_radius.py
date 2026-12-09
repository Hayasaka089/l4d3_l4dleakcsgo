"""Verify native THREAT cleanup radius and execute the production cleanup adapter."""
from pathlib import Path
import struct
import subprocess
import tempfile

ROOT = Path(__file__).resolve().parents[2]
src = (ROOT / 'game/server/terror/Director.cpp').read_text(encoding='latin1')
data = Path('C:/ReverseEngineering/L4D2/Server/Binary/server.so').read_bytes()
assert data[0xccd9f0:0xccd9f0+29] == b'director_threat_clear_radius\0'
assert data[0xbffb04:0xbffb08] == b'500\0'
assert struct.unpack_from('<I', data, 0x3a74a5)[0] == 0x4000
assert struct.unpack_from('<I', data, 0x3a74bc)[0] == 0xfefba0
assert struct.unpack_from('<f', data, 0xbfb210)[0] == 1.5
for site in (0x87b1ed, 0x8b52db, 0x8b5530):
    assert data[site] == 0xe8
    assert site + 5 + struct.unpack_from('<i', data, site+1)[0] == 0x8831f0
assert data[0x88334a:0x883354] == bytes.fromhex('c7872801000000000000')

begin = src.index('class ClearThreatWanderers')
end = src.index('void CDirector::UpdateThreats()', begin)
production = src[begin:end]
assert src.count('ClearThreatPopulation( TheNavMesh ? TheNavMesh->GetNavAreaByID( anchorID ) : NULL );') == 2
fixture = r'''
#include <cassert>
struct Vector {float x=0;};
struct CNavArea { virtual ~CNavArea()=default; CNavArea* parent=nullptr; float cost=0; bool blocked=false; Vector center;
 CNavArea* GetParent(){return parent;} float GetCostSoFar(){return cost;} Vector GetCenter(){return center;} };
struct TerrorNavArea:CNavArea{int population=5;unsigned int flags=0x4000;void SetWanderingPopulation(int n){population=n;}};
struct ConVar{float value=500;int reads=0;float GetFloat(){++reads;return value;}} director_threat_clear_radius;
enum {TEAM_ANY=-1};
CNavArea* candidates[8]={}; int count=0; float received=0; int searches=0;
template<class F>void SearchSurroundingAreas(CNavArea* seed,Vector origin,F& f,float range,unsigned options,int team){
 assert(seed->GetCenter().x==origin.x&&options==0&&team==TEAM_ANY);received=range;++searches;
 for(int i=0;i<count;++i){CNavArea* a=candidates[i];if(!a->blocked)f(a);}
}
'''+production+r'''
int main(){
 TerrorNavArea seed,inside,boundary,outside,blocked;CNavArea foreign;
 inside.parent=boundary.parent=outside.parent=blocked.parent=&seed;
 inside.cost=749.99f;boundary.cost=750;outside.cost=751;blocked.blocked=true;
 candidates[0]=&seed;candidates[1]=&inside;candidates[2]=&boundary;candidates[3]=&outside;candidates[4]=&blocked;candidates[5]=&foreign;count=6;
 ClearThreatPopulation(nullptr);assert(searches==0&&director_threat_clear_radius.reads==0);
 ClearThreatPopulation(&seed);assert(searches==1&&received==500&&director_threat_clear_radius.reads==1);
 assert(seed.population==0&&inside.population==0&&boundary.population==5&&outside.population==5&&blocked.population==5);
 assert(seed.flags==0x4000&&inside.flags==0x4000);
 director_threat_clear_radius.value=600;ClearThreatPopulation(&seed);assert(boundary.population==0&&outside.population==0&&blocked.population==5&&received==600);
 director_threat_clear_radius.value=0;outside.population=3;ClearThreatPopulation(&seed);assert(outside.population==0&&received==0);
}
'''
with tempfile.TemporaryDirectory(prefix='native_threat_clear_') as tmp:
    p = Path(tmp); cpp=p/'test.cpp'; exe=p/'test.exe'; cpp.write_text(fixture)
    subprocess.run(['C:/Program Files/LLVM/bin/clang++.exe','-std=c++17','-D_ALLOW_COMPILER_AND_STL_VERSION_MISMATCH','-Wall','-Wextra','-Werror',str(cpp),'-o',str(exe)],check=True)
    subprocess.run([str(exe)],check=True)
print('PASS: native threat-clear radius constructor, call targets, production latent cleanup and strict boundary')
