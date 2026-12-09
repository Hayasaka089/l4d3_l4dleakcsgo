"""Compile the production line search and exercise the retail safety branch."""
from pathlib import Path
import struct
import subprocess
import tempfile

ROOT = Path(__file__).resolve().parents[2]
source = (ROOT / 'game/server/terror/TerrorPlayer.cpp').read_text(encoding='latin1')
elf = Path('C:/ReverseEngineering/L4D2/Server/Binary/server.so').read_bytes()
assert elf[0x9A319E:0x9A31AD] == bytes.fromhex('a11caf0001f30f5c402cf30f5d4590')
assert elf[0x9A30AD:0x9A30B0] == bytes.fromhex('3b45c4')
assert struct.unpack_from('<f', elf, 0xBFB200)[0] == 25.0
assert elf[0x3B7751:0x3B7755] == b'\0'*4
assert elf[0xD09358:0xD09358+len(b'z_ghost_line_of_scrimmage_safety\0')] == b'z_ghost_line_of_scrimmage_safety\0'
assert elf[0xD46ADE:0xD46AE1] == b'10\0'

def body(signature):
    start = source.index(signature)
    begin = source.index('{', start)
    end, nesting = begin+1, 1
    while nesting:
        nesting += (source[end] == '{') - (source[end] == '}')
        end += 1
    return source[start:end]

fixture = r'''
#include <cassert>
#include <cmath>
#include <cfloat>
#include <vector>
#define MAX(a,b) ((a)>(b)?(a):(b))
#define MIN(a,b) ((a)<(b)?(a):(b))
#define FOR_EACH_VEC(v,i) for(int i=0;i<(v).Count();++i)
bool IsFinite(float f){return std::isfinite(f);}
struct Vector {float x=0,y=0,z=0;Vector operator-(const Vector&v)const{return {x-v.x,y-v.y,z-v.z};}};
struct QAngle{float x=0,y=0,z=0;}; Vector vec3_origin;
void VectorAngles(Vector,QAngle&){}
template<class T>struct CUtlVector:std::vector<T>{int Count()const{return (int)this->size();}void AddToTail(T t){this->push_back(t);}};
enum NavDirType{NORTH,NUM_DIRECTIONS}; enum{TEAM_ZOMBIE=3, SPAWN_FINALE=64, FINALETYPE_NONE=5};
struct CNavArea{virtual ~CNavArea(){};};
struct TerrorNavArea:CNavArea{float f;bool exit=false,initial=false,finale=false,blocked=false;explicit TerrorNavArea(float a):f(a){}
 float GetFlow()const{return f;} bool IsBlocked(int)const{return blocked;}
 bool HasSpawnAttributes(int mask)const{return mask==SPAWN_FINALE&&finale;}
 Vector GetCenter()const{return {f,0,0};}int GetAdjacentCount(NavDirType)const{return 0;}CNavArea*GetAdjacentArea(NavDirType,int){return nullptr;}};
CUtlVector<CNavArea*> TheNavAreas;
struct Mesh{float max=100;bool IsLoaded(){return true;}float GetMaxFlowDistanceOutsideCheckpoint(){return max;}
 bool IsInExitCheckpoint_NoLandmark(TerrorNavArea*a){return a->exit;}bool IsInInitialCheckpoint_NoLandmark(TerrorNavArea*a){return a->initial;}}mesh,*TheTerrorNavMesh=&mesh,*TheNavMesh=&mesh;
struct Director{int finale=FINALETYPE_NONE;int GetFinaleType(){return finale;}}director,*TheDirector=&director;
struct Cvar{float v=10;int reads=0;float GetFloat(){++reads;return v;}}z_ghost_line_of_scrimmage_safety;
struct Globals{int maxClients=2;}globals,*gpGlobals=&globals;
struct CTerrorPlayer{TerrorNavArea*a=nullptr;bool zombie=false,alive=true;float distance=40;
 bool IsZombie(){return zombie;}bool IsSurvivor(){return !zombie;}bool IsAlive(){return alive;}bool IsConnected(){return true;}
 CNavArea*GetLastKnownArea(){return a;}float GetLineOfScrimmageDistance(){return distance;}
 bool FindPotentialLineOfScrimmage(bool,float,float*,Vector*,QAngle*);};
CTerrorPlayer clients[3];CTerrorPlayer*UTIL_PlayerByIndex(int i){return &clients[i];}CTerrorPlayer*ToTerrorPlayer(CTerrorPlayer*p){return p;}
'''+body('static float NativeGhostRunnerFlow(')+'\n'+body('static bool ClampAutomaticScrimmageFlow(')+'\n'+body('static TerrorNavArea *FindScrimmageFlowArea(')+'\n'+body('bool CTerrorPlayer::FindPotentialLineOfScrimmage(')+r'''
int main(){
 float x=120;assert(ClampAutomaticScrimmageFlow(true,90,100,10,x)&&x==90);
 x=120;assert(!ClampAutomaticScrimmageFlow(true,91,100,10,x)&&x==90);
 x=120;assert(!ClampAutomaticScrimmageFlow(false,89,100,10,x)&&x==90);
 TerrorNavArea a(10),b(50),c(80),d(90),e(100),f(120);for(auto*p:{&a,&b,&c,&d,&e,&f})TheNavAreas.AddToTail(p);
 clients[1].a=&b;clients[2].a=&c;CTerrorPlayer ghost;ghost.zombie=true;
 float flow=-1;Vector pos;QAngle angle;
 assert(ghost.FindPotentialLineOfScrimmage(true,-1,&flow,&pos,&angle)&&flow==90);
 assert(z_ghost_line_of_scrimmage_safety.reads==1);
 z_ghost_line_of_scrimmage_safety.v=21;assert(!ghost.FindPotentialLineOfScrimmage(true,-1,&flow,&pos,&angle));
 int before=z_ghost_line_of_scrimmage_safety.reads;assert(ghost.FindPotentialLineOfScrimmage(true,120,&flow,&pos,&angle)&&flow==120);
 assert(z_ghost_line_of_scrimmage_safety.reads==before); // explicit flow bypasses safety
 f.finale=true;assert(ghost.FindPotentialLineOfScrimmage(true,120,&flow,&pos,&angle)&&flow==90);
 c.exit=true;assert(!ghost.FindPotentialLineOfScrimmage(true,-1,&flow,&pos,&angle));c.exit=false;
 director.finale=1;assert(!ghost.FindPotentialLineOfScrimmage(true,-1,&flow,&pos,&angle));director.finale=5;
 assert(!clients[1].FindPotentialLineOfScrimmage(true,80,&flow,&pos,&angle));
 z_ghost_line_of_scrimmage_safety.v=10;assert(ghost.FindPotentialLineOfScrimmage(false,-1,&flow,&pos,&angle)&&flow==10);
}
'''
with tempfile.TemporaryDirectory(prefix='scrimmage_',dir=ROOT/'porting/tests') as folder:
    p=Path(folder);(p/'test.cpp').write_text(fixture)
    (p/'test.cmd').write_text('@echo off\ncall "C:/Program Files/Microsoft Visual Studio/2022/Community/VC/Auxiliary/Build/vcvars64.bat" >nul\ncl /nologo /EHsc /std:c++17 test.cpp /Fe:test.exe\nif errorlevel 1 exit /b 1\ntest.exe\nexit /b %errorlevel%\n')
    subprocess.run(['cmd','/c','test.cmd'],cwd=p,check=True)
print('PASS: retail scrimmage safety cap, directional equality, explicit bypass, exit and finale rejection')
