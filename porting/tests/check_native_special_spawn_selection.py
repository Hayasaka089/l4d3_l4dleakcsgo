"""Exercise production special direction and retry policy with controlled NAV inputs."""
from pathlib import Path
import subprocess
import tempfile

ROOT = Path(__file__).resolve().parents[2]
source = (ROOT / 'game/server/terror/ZombieManager.cpp').read_text(encoding='latin1')
header = (ROOT / 'game/server/terror/ZombieManager.h').read_text(encoding='latin1')

def extract(text, name):
    start = text.index(name)
    end = text.index('{', start) + 1
    depth = 1
    while depth:
        depth += (text[end] == '{') - (text[end] == '}')
        end += 1
    return text[start:end]

fixture = '#include <cassert>\n#include <cstddef>\n' + extract(header, 'enum MobSpawnDirection') + ';\n'
fixture += r'''
enum ZombieClassType {ZOMBIE_CLASS_SMOKER,ZOMBIE_CLASS_CHARGER,ZOMBIE_CLASS_TANK,ZOMBIE_CLASS_COMMON};
enum FinaleType_t {FINALETYPE_NONE,FINALETYPE_GAUNTLET,FINALETYPE_OTHER};
enum {FINALE_GAUNTLET_ESCAPE=17};
int draw=11,draws=0;
int RandomInt(int lo,int hi){if(lo==1&&hi==100){++draws;return draw;}return lo;}
float Square(float n){return n*n;}
struct Vector{float z=0;};
struct CNavArea{virtual ~CNavArea()=default;int flags=0;Vector GetRandomPoint(){return {0};}int GetAttributes(){return flags;}};
struct TerrorNavArea:CNavArea{};
struct CTerrorPlayer{};
template<class T> struct FixedList{T data[32]{};int n=0;bool empty(){return n==0;}int size(){return n;}void clear(){n=0;}void push_back(T t){assert(n<32);data[n++]=t;}T operator[](int i){assert(i<n);return data[i];}};
struct Areas:FixedList<CNavArea*>{bool IsEmpty(){return empty();}int Count(){return size();}};
struct SpawnAreaCollection_t{Areas m_spawnAreas;};
struct CDirectorChallengeMode{bool TankRun(){return false;}};
struct CDirectorScriptedEventManager{bool active=false;bool IsSpecialRespawnActive(){return active;}};
struct Survival{bool IsRoundActive(){return false;}};
struct Director{int override=-1,reads=0;FinaleType_t type=FINALETYPE_NONE;int stage=0;bool transition=false;CDirectorScriptedEventManager event;
 bool IsInTransition(){return transition;} FinaleType_t GetFinaleType(){return type;}
 int GetFinaleStage(){return stage;} Survival* GetSurvivalMode(){return nullptr;}
 CDirectorScriptedEventManager* GetScriptedEventManager(){return &event;}
 CDirectorChallengeMode* GetChallengeMode(){return nullptr;}
 int GetScriptValue(const char*,int){++reads;return override;}
} director,*TheDirector=&director;
int mesh=1,*TheTerrorNavMesh=&mesh;
struct Rules{bool versus=false;bool IsVersusMode(){return versus;}} rules;
Rules* TerrorGameRules(){return &rules;}
struct ZombieManager{
 TerrorNavArea area;FixedList<MobSpawnDirection> collected;int checks=0;bool initialEmpty=false;int successAt=0;
 MobSpawnDirection GetPreferredSpecialDirection(MobSpawnDirection)const;
 bool GetRandomPZSpawnPosition(ZombieClassType,int,CTerrorPlayer*,Vector*);
 void CollectSpecialSpawnAreas(ZombieClassType,MobSpawnDirection d,SpawnAreaCollection_t* c){collected.push_back(d);c->m_spawnAreas.clear();if(!initialEmpty||d==SPAWN_SPECIALS_ANYWHERE)c->m_spawnAreas.push_back(&area);}
 bool CanZombieSpawnHere(Vector,TerrorNavArea*,ZombieClassType,bool,CTerrorPlayer*){return ++checks==successAt;}
};
'''
for signature in ['static MobSpawnDirection NativeSpecialInitialDirection(', 'static bool NativeSpecialDirectionMatches(', 'MobSpawnDirection ZombieManager::GetPreferredSpecialDirection(', 'bool ZombieManager::GetRandomPZSpawnPosition(']:
    fixture += '\n' + extract(source, signature) + '\n'
fixture += r'''
int main(){
 assert(NativeSpecialInitialDirection(ZOMBIE_CLASS_COMMON,false,false,false,false,false,false)==SPAWN_SPECIALS_IN_FRONT_OF_SURVIVORS);
 assert(NativeSpecialInitialDirection(ZOMBIE_CLASS_COMMON,false,false,false,false,true,false)==SPAWN_SPECIALS_ANYWHERE);
 assert(NativeSpecialInitialDirection(ZOMBIE_CLASS_SMOKER,true,false,false,false,false,true)==SPAWN_ABOVE_SURVIVORS);
 assert(NativeSpecialDirectionMatches(SPAWN_SPECIALS_IN_FRONT_OF_SURVIVORS,100,0,100,0,0));
 assert(!NativeSpecialDirectionMatches(SPAWN_SPECIALS_IN_FRONT_OF_SURVIVORS,-9999,0,-9999,0,0));
 assert(NativeSpecialDirectionMatches(SPAWN_ABOVE_SURVIVORS,0,200,100,0,0));
 assert(!NativeSpecialDirectionMatches(SPAWN_VERSUS_FINALE_DISTANCE,0,0,0,99,10));
 assert(NativeSpecialDirectionMatches(SPAWN_VERSUS_FINALE_DISTANCE,0,0,0,400,10));
 Vector p;ZombieManager a;a.successAt=2;draw=10;
 assert(a.GetRandomPZSpawnPosition(ZOMBIE_CLASS_CHARGER,5,nullptr,&p));
 assert(a.collected[0]==SPAWN_BEHIND_SURVIVORS&&draws==1&&director.reads==1&&p.z==18);
 ZombieManager b;director.override=6;b.initialEmpty=true;b.successAt=1;
 assert(b.GetRandomPZSpawnPosition(ZOMBIE_CLASS_CHARGER,5,nullptr,&p));
 assert(draws==2&&director.reads==2&&b.collected.size()==2&&b.collected[0]==SPAWN_ABOVE_SURVIVORS&&b.collected[1]==SPAWN_SPECIALS_ANYWHERE);
 ZombieManager c;director.override=-1;c.area.flags=0x20000000;c.successAt=5;
 assert(c.GetRandomPZSpawnPosition(ZOMBIE_CLASS_COMMON,5,nullptr,&p));
 assert(c.checks==5&&c.collected.size()==2&&c.collected[1]==SPAWN_SPECIALS_ANYWHERE&&p.z==0);
 ZombieManager d;director.type=FINALETYPE_GAUNTLET;d.area.flags=0x20000000;
 assert(!d.GetRandomPZSpawnPosition(ZOMBIE_CLASS_TANK,5,nullptr,&p));assert(d.checks==10&&d.collected.size()==1);
 director.transition=true;ZombieManager e;assert(!e.GetRandomPZSpawnPosition(ZOMBIE_CLASS_COMMON,5,nullptr,&p)&&e.collected.empty());
}
'''
with tempfile.TemporaryDirectory(prefix='special_spawn_selection_') as folder:
    p = Path(folder); cpp=p/'test.cpp'; exe=p/'test.exe'
    cpp.write_text(fixture)
    subprocess.run(['C:/Program Files/LLVM/bin/clang++.exe','-std=c++17','-fdelayed-template-parsing','-D_ALLOW_COMPILER_AND_STL_VERSION_MISMATCH','-Wall','-Wextra','-Werror',str(cpp),'-o',str(exe)],check=True)
    subprocess.run([str(exe)],check=True)
print('PASS: production special direction, script override, RNG, fallback and retry policy')
