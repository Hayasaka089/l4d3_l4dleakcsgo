"""Compile the actual direction cache and source selection with controlled SDK adapters."""
from pathlib import Path
import subprocess
import tempfile
import struct

ROOT = Path(__file__).resolve().parents[2]
src = (ROOT / 'game/server/terror/ZombieManager.cpp').read_text(encoding='latin1')
hdr = (ROOT / 'game/server/terror/ZombieManager.h').read_text(encoding='latin1')

def body(text, signature):
    start = text.index(signature)
    end = text.index('{', start) + 1
    depth = 1
    while depth:
        depth += (text[end] == '{') - (text[end] == '}')
        end += 1
    return text[start:end]

elf = Path('C:/ReverseEngineering/L4D2/Server/Binary/server.so').read_bytes()
assert struct.unpack_from('<8I', elf, 0xd1b6cc) == (0xa4e410,0xa4e068,0xa4e038,0xa4df38,0xa4e410,0xa4e410,0xa4de80,0xa4df38)
assert struct.unpack_from('<11I', elf, 0xd1b6a0) == (0xa4d77d,0xa4d8bc,0xa4d991,0xa4d756,0xa4d77d,0xa4d77d,0xa4db09,0xa4d756,0xa4d77d,0xa4da3d,0xa4d9b6)
assert struct.unpack_from('<f', elf, 0xbfe26c)[0] == 2.0
fixture = '#include <cassert>\n#include <cfloat>\n' + body(hdr, 'enum MobSpawnDirection') + ';\n'
fixture += r'''
#define ARRAYSIZE(a) ((int)(sizeof(a)/sizeof((a)[0])))
#define FOR_EACH_VEC(a,i) for(int i=0;i<(a).Count();++i)
#define MAX(a,b) ((a)>(b)?(a):(b))
#define MIN(a,b) ((a)<(b)?(a):(b))
float Square(float x){return x*x;}
struct Vector{float x=0,y=0,z=0;Vector operator-(Vector b)const{return {x-b.x,y-b.y,z-b.z};}float LengthSqr()const{return x*x+y*y+z*z;}};
template<class T>struct CUtlVector{T v[64]{};int count=0;void RemoveAll(){count=0;}int Count()const{return count;}bool IsEmpty()const{return !count;}T* Base(){return v;}void CopyArray(T* p,int n){count=0;for(int i=0;i<n;++i)AddToTail(p[i]);}void AddToTail(T t){assert(count<64);v[count++]=t;}T operator[](int n)const{assert(n<count);return v[n];}};
struct CNavArea{virtual ~CNavArea()=default;};
struct TerrorNavArea:CNavArea{float flow=0;Vector center;unsigned attr=0;float GetFlow(){return flow;}Vector GetCenter(){return center;}unsigned GetSpawnAttributes(){return attr;}};
struct CTerrorPlayer{bool alive=true,survivor=true,incap=false;float it=0;TerrorNavArea* area=nullptr;Vector pos;bool IsSurvivor(){return survivor;}bool IsAlive(){return alive;}bool IsIncapacitated(){return incap;}bool IsIT(){return it>0;}float GetITRemainingTime(){return it;}Vector GetAbsOrigin(){return pos;}CNavArea* GetLastKnownArea(){return area;}};
CTerrorPlayer* clients[8]{};CTerrorPlayer* UTIL_PlayerByIndex(int i){return clients[i];}CTerrorPlayer* ToTerrorPlayer(CTerrorPlayer* p){return p;}
struct Globals{float curtime=1;int maxClients=2;} globals,*gpGlobals=&globals;
struct CountdownTimer{float end=-1;float GetRemainingTime(){return end-gpGlobals->curtime;}void Start(float d){end=gpGlobals->curtime+d;}void Invalidate(){end=-1;}};
enum ZombieClassType{ZOMBIE_CLASS_SMOKER,ZOMBIE_CLASS_TANK,ZOMBIE_CLASS_COMMON};
enum FinaleType_t{FINALETYPE_NONE,FINALETYPE_GAUNTLET,FINALETYPE_PANICEVENT,FINALETYPE_OTHER};
enum{SCRIPTED_SPAWN_FINALE,SCRIPTED_SPAWN_SURVIVORS,SCRIPTED_SPAWN_BATTLEFIELD,SCRIPTED_SPAWN_POSITIONAL};
struct CDirectorChallengeMode{bool enabled=false,tank=false;int rule=0;bool IsScriptActive(){return enabled;}bool TankRun(){return tank;}int GetSpawnSetRule(){return rule;}};
struct Event{bool active=false;bool IsSpecialRespawnActive(){return active;}};
struct Director{CDirectorChallengeMode ch;Event event;FinaleType_t type=FINALETYPE_NONE;int reads=0;float first=100,second=200;FinaleType_t GetFinaleType(){return type;}CDirectorChallengeMode* GetChallengeMode(){return &ch;}Event* GetScriptedEventManager(){return &event;}float GetScriptValue(const char*,float){return ++reads==1?first:second;}float GetFinaleSpawnTankSafetyRange(){return 50;}float GetFinaleSpawnMobSafetyRange(){return 100;}float GetFinaleSpawnSafetyRange(){return 200;}} director,*TheDirector=&director;
struct Rules{bool versus=false,survival=false,scavenge=false;bool IsVersusMode(){return versus;}bool IsSurvivalMode(){return survival;}bool IsScavengeMode(){return scavenge;}} rules;
Rules* TerrorGameRules(){return &rules;}
struct ConVar{bool on=false;bool GetBool(){return on;}float GetFloat(){return 100;}} ZombieSpawnMobsFromSelectedSet,spawn_behind_survivors_distance;
struct SpawnAreaCollection_t{CUtlVector<CNavArea*> m_spawnAreas,m_adjacentAreas;int m_nAreasAdded=0;};
struct ZombieManager{
 SpawnAreaCollection_t m_specialSpawnAreaCache[11];CountdownTimer m_specialSpawnAreaTimers[11];
 CUtlVector<CNavArea*> m_finaleSpawnAreas,m_battlefieldSpawnAreas,m_positionalSpawnAreas,active,debug;
 int m_lastSpawnAreaSearchTick=42,builds=0,common=0;unsigned m_nScriptedSpawnDirectionMask=0;bool rejectLarge=false;
 void CollectSpecialSpawnAreas(ZombieClassType,MobSpawnDirection,SpawnAreaCollection_t*);
 void InvalidateSpecialSpawnAreas();void BuildSpecialSpawnAreas(ZombieClassType,MobSpawnDirection,SpawnAreaCollection_t*);
 void AccumulateSurvivorActiveSet(CUtlVector<CNavArea*>* out){*out=active;}
 void AccumulateSpawnAreaCollection(SpawnAreaCollection_t* out,CUtlVector<CNavArea*>* from,MobSpawnDirection d){++builds;if(rejectLarge&&d==SPAWN_LARGE_VOLUME)return;out->m_spawnAreas=*from;}
 void CollectSpawnAreas(SpawnAreaCollection_t* out){++common;m_lastSpawnAreaSearchTick=100;out->m_spawnAreas=debug;}
};
'''
for signature in ('static bool NativeSpecialDirectionMatches(', 'void ZombieManager::CollectSpecialSpawnAreas(', 'void ZombieManager::InvalidateSpecialSpawnAreas(', 'void ZombieManager::BuildSpecialSpawnAreas('):
    fixture += '\n' + body(src, signature) + '\n'
fixture += r'''
int main(){
 ZombieManager m;TerrorNavArea a,b,c,d,s1,s2;a.flow=100;b.flow=3000;c.flow=5000;d.flow=7000;s1.flow=1500;s2.flow=5000;
 CTerrorPlayer p,q;p.area=&s1;q.area=&s2;p.it=4;q.it=4;clients[1]=&p;clients[2]=&q;
 m.active.AddToTail(&a);m.active.AddToTail(&b);m.active.AddToTail(&c);m.active.AddToTail(&d);
 SpawnAreaCollection_t out;
 m.CollectSpecialSpawnAreas(ZOMBIE_CLASS_SMOKER,SPAWN_NEAR_IT_VICTIM,&out);
 assert(out.m_nAreasAdded==2&&out.m_spawnAreas[0]==&c&&out.m_spawnAreas[1]==&d&&m.builds==1);
 q.it=0;gpGlobals->curtime=2.99f;m.CollectSpecialSpawnAreas(ZOMBIE_CLASS_TANK,SPAWN_NEAR_IT_VICTIM,&out);assert(m.builds==1&&out.m_spawnAreas[0]==&c);
 gpGlobals->curtime=3;m.CollectSpecialSpawnAreas(ZOMBIE_CLASS_TANK,SPAWN_NEAR_IT_VICTIM,&out);assert(m.builds==2&&out.m_nAreasAdded==1&&out.m_spawnAreas[0]==&b);
 m.CollectSpecialSpawnAreas(ZOMBIE_CLASS_SMOKER,SPAWN_SPECIALS_ANYWHERE,&out);assert(m.builds==3&&out.m_nAreasAdded==4);
 m.CollectSpecialSpawnAreas(ZOMBIE_CLASS_SMOKER,SPAWN_NO_PREFERENCE,&out);assert(out.m_nAreasAdded==0&&m.builds==3);
 m.InvalidateSpecialSpawnAreas();p.it=0;m.CollectSpecialSpawnAreas(ZOMBIE_CLASS_SMOKER,SPAWN_NEAR_IT_VICTIM,&out);assert(out.m_nAreasAdded==0);int previous=m.builds;
 m.CollectSpecialSpawnAreas(ZOMBIE_CLASS_SMOKER,SPAWN_NEAR_IT_VICTIM,&out);assert(m.builds==previous);
 m.InvalidateSpecialSpawnAreas();m.m_finaleSpawnAreas.AddToTail(&c);director.type=FINALETYPE_OTHER;m.rejectLarge=true;
 m.CollectSpecialSpawnAreas(ZOMBIE_CLASS_SMOKER,SPAWN_LARGE_VOLUME,&out);assert(out.m_nAreasAdded==1&&out.m_spawnAreas[0]==&c&&m.builds==previous+2);
 m.InvalidateSpecialSpawnAreas();director.type=FINALETYPE_NONE;director.event.active=true;m.m_battlefieldSpawnAreas.AddToTail(&b);
 m.CollectSpecialSpawnAreas(ZOMBIE_CLASS_SMOKER,SPAWN_ABOVE_SURVIVORS,&out);assert(out.m_nAreasAdded==1&&out.m_spawnAreas[0]==&b);
 m.InvalidateSpecialSpawnAreas();director.event.active=false;director.ch.enabled=true;director.ch.rule=SCRIPTED_SPAWN_POSITIONAL;m.m_positionalSpawnAreas.AddToTail(&d);
 m.CollectSpecialSpawnAreas(ZOMBIE_CLASS_SMOKER,SPAWN_SPECIALS_ANYWHERE,&out);assert(out.m_nAreasAdded==1&&out.m_spawnAreas[0]==&d);
 m.InvalidateSpecialSpawnAreas();director.ch.enabled=false;m.m_nScriptedSpawnDirectionMask=1;a.attr=0;b.attr=1u<<24;c.attr=2u<<24;d.attr=3u<<24;
 m.CollectSpecialSpawnAreas(ZOMBIE_CLASS_SMOKER,SPAWN_SPECIALS_ANYWHERE,&out);assert(out.m_nAreasAdded==1&&out.m_spawnAreas[0]==&a);
 m.InvalidateSpecialSpawnAreas();m.m_nScriptedSpawnDirectionMask=0;director.reads=0;
 m.CollectSpecialSpawnAreas(ZOMBIE_CLASS_SMOKER,SPAWN_BEHIND_SURVIVORS,&out);assert(director.reads==2&&out.m_nAreasAdded==1&&out.m_spawnAreas[0]==&a);
 m.InvalidateSpecialSpawnAreas();ZombieSpawnMobsFromSelectedSet.on=true;m.debug.AddToTail(&d);director.type=FINALETYPE_OTHER;
 m.CollectSpecialSpawnAreas(ZOMBIE_CLASS_SMOKER,SPAWN_SPECIALS_ANYWHERE,&out);assert(m.common==1&&m.m_lastSpawnAreaSearchTick==42&&out.m_spawnAreas[0]==&d);
}
'''
with tempfile.TemporaryDirectory(prefix='special_spawn_collections_') as folder:
    p = Path(folder); cpp=p/'test.cpp'; exe=p/'test.exe'
    cpp.write_text(fixture)
    subprocess.run(['C:/Program Files/LLVM/bin/clang++.exe','-std=c++17','-fdelayed-template-parsing','-D_ALLOW_COMPILER_AND_STL_VERSION_MISMATCH','-Wall','-Wextra','-Werror',str(cpp),'-o',str(exe)],check=True)
    subprocess.run([str(exe)],check=True)
print('PASS: native jump tables, production directional cache, source selection, IT timer, mask and expiry')
