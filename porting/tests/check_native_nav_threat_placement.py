"""Run the production NAV THREAT placement body against native ELF evidence.

No game build or game launch. The fixture compiles the extracted mesh method
with small NAV/Director test doubles, exercising its route and bit consumers.
"""
from pathlib import Path
import mmap
import re
import struct
import subprocess
import tempfile


ROOT = Path(__file__).resolve().parents[2]
MESH = (ROOT / 'game/server/terror/terror_nav_mesh.cpp').read_text(encoding='latin1')
HEADER = (ROOT / 'game/server/terror/terror_nav_mesh.h').read_text(encoding='latin1')
AREA = (ROOT / 'game/server/terror/terror_nav_area.cpp').read_text(encoding='latin1')
ELF = Path('C:/ReverseEngineering/L4D2/Server/Binary/server.so')


def body(text, signature):
    pos = text.index(signature)
    begin = text.index('{', pos)
    depth = 1
    end = begin + 1
    while depth:
        depth += (text[end] == '{') - (text[end] == '}')
        end += 1
    return text[pos:end]


METHOD = body(MESH, 'void TerrorNavMesh::PlaceThreatAreasAlongEscapeRoute(')
CLEAR = body(MESH, 'void TerrorNavMesh::ClearGeneratedThreatAreas(')
POPULATION = body(MESH, 'void TerrorNavMesh::InitializeWanderingPopulation(')
assert 'm_bThreatAreasPlaced' in HEADER
assert 'm_generatedThreatAreas' in HEADER
assert 'm_spawnAttributes |= spawnAttr' in body(AREA, 'void TerrorNavArea::SetSpawnAttributes(')
assert 'PlaceThreatAreasAlongEscapeRoute();' in body(MESH, 'void TerrorNavMesh::OnServerActivate(')
assert 'PlaceThreatAreasAlongEscapeRoute();' in body(MESH, 'void TerrorNavMesh::PostCustomAnalysis(')
assert 'PlaceThreatAreasAlongEscapeRoute();' in body(MESH, 'void TerrorNavMesh::OnRoundRestart(')
assert 'ClearGeneratedThreatAreas();' in body(MESH, 'void TerrorNavMesh::OnRoundRestart(')
assert 'ClearGeneratedThreatAreas();' in body(MESH, 'NavErrorType TerrorNavMesh::PostLoad(')
assert 'PlaceThreatAreasAlongEscapeRoute();' in body(MESH, 'NavErrorType TerrorNavMesh::PostLoad(')
assert 'ClearGeneratedThreatAreas();' in body(MESH, 'void TerrorNavMesh::PostCustomAnalysis(')
assert 'ClearGeneratedThreatAreas();' in body(MESH, 'void TerrorNavMesh::OnServerActivate(')
assert 'SetWanderingPopulation( 0 );' in body(MESH, 'void TerrorNavMesh::RemoveWanderersInActiveAreaSet(')


EXPECTED = {
    0x101875C: ('director_threat_radius', '1000'),
    0x10186FC: ('director_debug_threat_placement', '0'),
    0x10187BC: ('director_threat_max_separation', '5000'),
    0x101881C: ('director_threat_min_separation', '5000'),
    0x101869C: ('director_max_threat_areas', '4'),
    0x101857C: ('vs_threat_initial_distance_max', '8000'),
    0x10185DC: ('vs_threat_initial_distance_min', '3000'),
    0x10184BC: ('vs_threat_initial_distance_first_map_max', '12000'),
    0x101851C: ('vs_threat_initial_distance_first_map_min', '8000'),
}

with ELF.open('rb') as file, mmap.mmap(file.fileno(), 0, access=mmap.ACCESS_READ) as data:
    phoff = struct.unpack_from('<I', data, 28)[0]
    entsize, count = struct.unpack_from('<HH', data, 42)
    segments = [struct.unpack_from('<8I', data, phoff + i * entsize) for i in range(count)]

    def native_string(va):
        for kind, offset, base, _, size, _, _, _ in segments:
            if kind == 1 and base <= va < base + size:
                start = offset + va - base
                return data[start:data.find(b'\0', start, start + 100)].decode('ascii', errors='replace')
        return ''

    for parent, expected in EXPECTED.items():
        found = []
        pattern = re.compile(re.escape(struct.pack('<I', parent - 0x1C)))
        for typ, off, va, _, size, _, flags, _ in segments:
            if typ != 1 or not flags & 1:
                continue
            for match in pattern.finditer(data, off, off + size):
                pos = match.start()
                if not 0x3BF000 <= va + pos - off < 0x3C0000:
                    continue
                if (data[pos-3:pos] == bytes.fromhex('c70424') and
                        data[pos-11:pos-7] == bytes.fromhex('c7442404') and
                        data[pos-19:pos-15] == bytes.fromhex('c7442408')):
                    found.append((native_string(struct.unpack_from('<I', data, pos-7)[0]),
                                  native_string(struct.unpack_from('<I', data, pos-15)[0])))
        assert expected in found, (hex(parent), expected, found)
        name, default = expected
        assert re.search(r'ConVar\s+' + name + r'\s*\(\s*"' + name +
                         r'"\s*,\s*"' + default + r'"', MESH), name

    def has(addr, pattern):
        actual = data[addr:addr+len(pattern)]
        assert actual == pattern, (hex(addr), actual.hex(), pattern.hex())

    has(0xA52288, bytes.fromhex('c744240400400000'))  # remove THREAT bit
    has(0xA52352, bytes.fromhex('8b4078'))  # native parent pointer
    has(0xA5265F, bytes.fromhex('c744240c00007043'))  # radius = 240
    has(0xA526F0, bytes.fromhex('f6802e01000008'))  # NOTHREAT bit 0x80000
    has(0xA527D7, bytes.fromhex('c744240400400000'))  # OR THREAT bit
    has(0xA527E5, bytes.fromhex('e81632f1ff'))  # call 0x965a00 OR
    has(0xA527EA, bytes.fromhex('a1fc860101'))  # debug cvar parent
    assert struct.unpack_from('<f', data, 0xBFB95C)[0] == 1000.0
    assert native_string(0xD19EE5) == 'Escape route length is %f\n'
    assert native_string(0xD1ACB4) == 'Total wandering zombie population = %d wanderers\n'
    has(0xA522A1, bytes.fromhex('c7862801000000000000'))  # clear +0x128 population
    has(0xA528A3, bytes.fromhex('e8f866e1ff'))  # density method at 0x868fa0
    has(0xA528BA, bytes.fromhex('f30f580500bebe00'))  # add 0.5 before truncation
    has(0xA528C2, bytes.fromhex('f30f2cc0'))  # truncating float -> signed int
    has(0xA528D0, bytes.fromhex('81fee7030000'))  # 999 failure bound
    has(0xA52900, bytes.fromhex('e80b00f1ff'))  # native valid predicate 0x962910
    has(0xA5290C, bytes.fromhex('83832801000001'))  # increment area+0x128
    has(0xA52924, bytes.fromhex('31f6'))  # reset consecutive failures
    has(0x96294C, bytes.fromhex('f7832c01000082080100'))  # SPAWN excluding 0x10882
    assert struct.unpack_from('<f', data, 0xC04D3C)[0] == 24.0  # min x/y size
    assert native_string(0xD19E33) == 'ZombieSpawnRange'
    assert data[0x97492C] == 0xE8
    assert 0x974931 + struct.unpack_from('<i', data, 0x97492D)[0] == 0xA52230


fixture = r'''
#include <cassert>
#include <cmath>
#include <cstring>
#include <utility>
#include <vector>
struct Vector {
  float x,y,z;
  Vector(float a=0,float b=0,float c=0):x(a),y(b),z(c){}
  Vector operator-(const Vector &r)const{return Vector(x-r.x,y-r.y,z-r.z);}
  Vector operator+(const Vector &r)const{return Vector(x+r.x,y+r.y,z+r.z);}
  float Length()const{return sqrtf(x*x+y*y+z*z);}
};
template<typename T> struct CUtlVector: std::vector<T> {
  int Count()const{return (int)this->size();}
  void AddToTail(T t){this->push_back(t);}
  bool HasElement(T t)const{for(auto& item:*this)if(item==t)return true;return false;}
  T& Tail(){return this->back();}
  void RemoveAll(){this->clear();}
};
#define FOR_EACH_VEC(vec,i) for (int i=0;i<(vec).Count();++i)
#define MAX(a,b) ((a)>(b)?(a):(b))
#define MIN(a,b) ((a)<(b)?(a):(b))
template<typename T> void V_swap(T&a,T&b){std::swap(a,b);}
bool IsFinite(float v){return std::isfinite(v);}
constexpr unsigned int SPAWN_THREAT=1<<14, SPAWN_NOTHREAT=1<<19, SPAWN_PLAYER_START=1<<7;
constexpr int TEAM_ANY=-1;
struct CNavArea {virtual ~CNavArea(){};Vector center; float sx=100,sy=100,flow=-1,reverse=-1;CNavArea* step=nullptr;
  virtual Vector GetCenter()const{return center;}
  virtual float GetSizeX()const{return sx;}
  virtual float GetSizeY()const{return sy;}
};
struct TerrorNavArea:CNavArea {
  unsigned int flags=0;int latent=0;bool eligible=true,blocked=false;
  float GetFlow()const{return flow;}
  float GetReverseFlow()const{return reverse;}
  CNavArea* GetNextEscapeStep(void*)const{return step;}
  bool HasSpawnAttributes(unsigned int bits)const{return (flags&bits)!=0;}
  void SetSpawnAttributes(unsigned int bits){flags|=bits;}
  void RemoveSpawnAttributes(unsigned int bits){flags&=~bits;}
  bool IsBlocked(int team)const{assert(team==TEAM_ANY);return blocked;}
  bool IsValidForWanderingPopulation()const{return eligible&&flow>=0;}
  int GetWanderingPopulation()const{return latent;}
  void SetWanderingPopulation(int amount){latent=MAX(0,amount);}
};
CUtlVector<CNavArea*> TheNavAreas;
struct ConVar {float v; ConVar(float f):v(f){} float GetFloat()const{return v;}int GetInt()const{return (int)v;}bool GetBool()const{return v!=0;}};
ConVar director_debug_threat_placement(0);
int debugArrows=0, debugMessages=0;
namespace NDebugOverlay {void VertArrow(Vector a,Vector b,float width,int r,int g,int blue,int alpha,bool noDepth,float duration){
  assert(a.x==b.x&&a.y==b.y&&a.z-b.z==1000&&width==20&&r==0&&g==255&&blue==0&&alpha==255&&noDepth&&duration==9999.9f);++debugArrows;
}}
void Msg(const char*,...){++debugMessages;}
ConVar director_threat_min_separation(5000),director_threat_max_separation(5000),director_max_threat_areas(4);
ConVar vs_threat_initial_distance_min(3000),vs_threat_initial_distance_max(8000);
ConVar vs_threat_initial_distance_first_map_min(8000),vs_threat_initial_distance_first_map_max(12000);
struct Director {bool first=false;float density=0.03f;
  bool IsFirstMapInScenario()const{return first;}
  float GetWanderingZombieDensityModifier()const{return density;}
} director,*TheDirector=&director;
struct ZombieManager {float range=1000;float GetZombieSpawnRange()const{return range;}} manager,*TheZombieManager=&manager;
struct Rules {bool versus=false;bool IsVersusMode()const{return versus;}} rules;
Rules* TerrorGameRules(){return &rules;}
std::vector<std::pair<float,float>> draws;
float RandomFloat(float a,float b){draws.push_back({a,b});return (a+b)*0.5f;}
int randomIntCalls=0;
std::vector<int> nextSamples;
int RandomInt(int a,int b){
  assert(a<=b);
  const int index=randomIntCalls++;
  const int result=index<(int)nextSamples.size()?nextSamples[index]:a;
  assert(result>=a&&result<=b);
  return result;
}
static TerrorNavArea authored, excluded, tooNarrow;
static int neighborCalls=0;
void CollectSurroundingAreas(CUtlVector<CNavArea*> *found,CNavArea* start,float radius){
  assert(radius==240.0f && start);++neighborCalls;
  found->AddToTail(start);found->AddToTail(&authored);found->AddToTail(&excluded);found->AddToTail(&tooNarrow);
}
struct Timer {void Invalidate(){}};
struct DebugCVar {bool GetBool()const{return false;}} ZombieDebug;
void DevMsg(const char*,...){}
struct TerrorNavMesh {bool m_bFlowComputed=true,m_bThreatAreasPlaced=false,m_bWanderingPopulationInitialized=false;
  CUtlVector<TerrorNavArea*> m_generatedThreatAreas;
  Timer m_wanderingActiveTimer,m_wanderingSpawnTimer;
  float m_maxFlowDistance=39000;
  void PlaceThreatAreasAlongEscapeRoute();
  void ClearGeneratedThreatAreas();
  void InitializeWanderingPopulation(float routeLength=-1);
};
'''
fixture += CLEAR + '\n' + POPULATION + '\n' + METHOD + r'''
void makeRoute(TerrorNavArea*nodes,int n){
  TheNavAreas.clear();
  for(int i=0;i<n;++i){nodes[i].center=Vector((float)i*1000,0,0);nodes[i].flow=(float)i*1000;
    nodes[i].reverse=(float)(n-i-1)*1000;nodes[i].step=i+1<n?&nodes[i+1]:nullptr;
    nodes[i].flags=0;nodes[i].latent=0;nodes[i].eligible=true;nodes[i].blocked=false;
    TheNavAreas.AddToTail(&nodes[i]);}
}
int countThreat(TerrorNavArea*nodes,int n){int count=0;for(int i=0;i<n;++i)if(nodes[i].flags&SPAWN_THREAT)++count;return count;}
int main(){
  TerrorNavArea path[40];makeRoute(path,40);
  authored.flags=SPAWN_THREAT|0x20;
  excluded.flags=SPAWN_NOTHREAT|0x40;
  tooNarrow.sx=20;tooNarrow.flags=0x80;
  path[7].flags=SPAWN_NOTHREAT|0x100;
  path[17].flags=SPAWN_THREAT|0x20; // pre-existing authored THREAT on the actual route
  TerrorNavMesh mesh;
  mesh.PlaceThreatAreasAlongEscapeRoute();
  assert(mesh.m_bThreatAreasPlaced && neighborCalls==4);
  assert(debugArrows==0&&debugMessages==0);
  assert(mesh.m_bWanderingPopulationInitialized);
  assert(path[0].latent==1170); // 39000 * .03, full NAV random sample
  for(int i=1;i<40;++i)assert(path[i].latent==0);
  assert(countThreat(path,40)==3); // capped 4 areas: first at 7k is NOTHREAT
  assert((path[7].flags&SPAWN_THREAT)==0 && path[7].flags==(SPAWN_NOTHREAT|0x100));
  assert(path[17].flags==(SPAWN_THREAT|0x20));
  assert((authored.flags&(SPAWN_THREAT|0x20))==(SPAWN_THREAT|0x20));
  assert(excluded.flags==(SPAWN_NOTHREAT|0x40) && tooNarrow.flags==0x80);
  int oldCalls=neighborCalls;
  mesh.PlaceThreatAreasAlongEscapeRoute();
  assert(neighborCalls==oldCalls); // one pass per completed route
  assert(path[0].latent==1170); // no second population distribution
  mesh.ClearGeneratedThreatAreas();
  assert(!mesh.m_bThreatAreasPlaced && mesh.m_generatedThreatAreas.Count()==0);
  assert(!mesh.m_bWanderingPopulationInitialized); // route population must be regenerated
  assert(countThreat(path,40)==1); // only dynamic area tags removed
  assert(path[17].flags==(SPAWN_THREAT|0x20)); // authored flag on route survives
  assert(authored.flags==(SPAWN_THREAT|0x20)); // authored/script flags stay
  director_debug_threat_placement.v=1;
  mesh.PlaceThreatAreasAlongEscapeRoute();
  assert(debugArrows>0&&debugMessages==2);
  director_debug_threat_placement.v=0;
  assert(mesh.m_bThreatAreasPlaced && path[0].latent==1170); // rebuild resets counts
  assert(draws[0].first==0 && draws[0].second==1); // initial jitter
  bool foundSpacing=false;
  for(auto p:draws)if(p.first==0.8f&&p.second==1.0f)foundSpacing=true;
  assert(foundSpacing);

  makeRoute(path,40);draws.clear();neighborCalls=0;rules.versus=true;director.first=true;
  TerrorNavMesh versus;
  versus.PlaceThreatAreasAlongEscapeRoute();
  assert(versus.m_bThreatAreasPlaced && neighborCalls==3);
  assert((path[9].flags&SPAWN_THREAT)==0); // first-map initial range 8k-12k
  assert(path[10].flags&SPAWN_THREAT);
  bool firstMapRange=false;
  for(auto p:draws)if(p.first==8000&&p.second==12000)firstMapRange=true;
  assert(firstMapRange);

  makeRoute(path,40);draws.clear();neighborCalls=0;director.first=false;
  TerrorNavMesh nextMap;
  nextMap.PlaceThreatAreasAlongEscapeRoute();
  assert(nextMap.m_bThreatAreasPlaced);
  assert((path[6].flags&SPAWN_THREAT)!=0); // 3000-8000 -> halfway 5500 -> step 6
  bool laterRange=false;
  for(auto p:draws)if(p.first==3000&&p.second==8000)laterRange=true;
  assert(laterRange);

  makeRoute(path,40);path[20].step=nullptr;neighborCalls=0;
  TerrorNavMesh disconnected;
  disconnected.PlaceThreatAreasAlongEscapeRoute();
  assert(!disconnected.m_bThreatAreasPlaced && neighborCalls==0);
  for(int i=0;i<40;++i)assert(!(path[i].flags&SPAWN_THREAT));

  // No THREAT quota still runs retail population assignment.
  makeRoute(path,40);director_max_threat_areas.v=0;rules.versus=false;
  TerrorNavMesh noThreats;
  noThreats.PlaceThreatAreasAlongEscapeRoute();
  assert(noThreats.m_bThreatAreasPlaced && countThreat(path,40)==0);
  assert(path[0].latent==1170);
  director_max_threat_areas.v=4;

  // A rejected full-NAV sample counts toward the native 1000-failure cutoff.
  makeRoute(path,40);path[0].eligible=false;randomIntCalls=0;director.density=.1f;
  TerrorNavMesh noEligible;
  noEligible.InitializeWanderingPopulation(10.0f);
  assert(noEligible.m_bWanderingPopulationInitialized);
  assert(randomIntCalls==1000 && path[0].latent==0);

  // Truncate route length before density multiplication. 10.9 * .047 + .5
  // would round to one, whereas retail truncates 10 first, yielding zero.
  makeRoute(path,40);randomIntCalls=0;director.density=.047f;
  TerrorNavMesh truncated;
  truncated.InitializeWanderingPopulation(10.9f);
  assert(path[0].latent==0 && randomIntCalls==0);
  truncated.InitializeWanderingPopulation(11.0f);
  assert(path[0].latent==1 && randomIntCalls==1);

  // A successful sample resets the consecutive-miss counter so multiple
  // rejected draws can precede each accepted NAV area.
  makeRoute(path,40);path[0].eligible=false;director.density=.15f;
  randomIntCalls=0;nextSamples={0,0,1,0,0,1};
  TerrorNavMesh mixed;
  mixed.InitializeWanderingPopulation(10.0f);
  assert(path[1].latent==2 && path[0].latent==0 && randomIntCalls==6);
  nextSamples.clear();

  // Area deletion/mesh reset may invalidate a previously generated pointer;
  // the lifecycle guard must check membership before dereferencing it.
  makeRoute(path,40);director.density=.03f;
  TerrorNavMesh destroyed;
  destroyed.PlaceThreatAreasAlongEscapeRoute();
  assert(!destroyed.m_generatedThreatAreas.empty());
  TheNavAreas.clear();
  destroyed.ClearGeneratedThreatAreas();
  assert(destroyed.m_generatedThreatAreas.empty() && !destroyed.m_bThreatAreasPlaced &&
         !destroyed.m_bWanderingPopulationInitialized);
}
'''

with tempfile.TemporaryDirectory(prefix='nav_threat_', dir=ROOT / 'porting/tests') as folder:
    directory = Path(folder)
    (directory / 'test.cpp').write_text(fixture, encoding='utf-8')
    (directory / 'test.cmd').write_text(
        '@echo off\n'
        'call "C:/Program Files/Microsoft Visual Studio/2022/Community/VC/Auxiliary/Build/vcvars64.bat" >nul\n'
        'cl /nologo /EHsc /std:c++17 test.cpp /Fe:test.exe\n'
        'if errorlevel 1 exit /b 1\n'
        'test.exe\n', encoding='utf-8')
    result = subprocess.run(['cmd', '/d', '/c', str(directory / 'test.cmd')],
                            cwd=directory, capture_output=True, text=True)
    print(result.stdout + result.stderr)
    assert result.returncode == 0, result.returncode

print('PASS: native THREAT/population bytes, seven ConVars, executable production route, lifetime and 1000-failure sampler')
