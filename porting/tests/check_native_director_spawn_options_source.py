"""Execute the production direction-mask and special quota admission bodies."""
from pathlib import Path
import subprocess
import tempfile
ROOT=Path(__file__).resolve().parents[2]
s=(ROOT/'game/server/terror/ZombieManager.cpp').read_text(encoding='latin1')
def body(sig):
    start=s.index(sig); b=s.index('{',start); depth,end=1,b+1
    while depth:
        depth+=(s[end]=='{')-(s[end]=='}');end+=1
    return s[start:end]
fixture=r"""
#include <cassert>
#include <vector>
#include <cstring>
#include <algorithm>
#include <cstdarg>
#include <cstdio>
#define FOR_EACH_VEC(v,i) for(unsigned int i=0;i<(v).size();++i)
#define MAX(a,b) ((a)>(b)?(a):(b))
void Warning(const char*,...){}
int nextBit=0;
int RandomInt(int lo,int hi){return lo+(nextBit++%(hi-lo+1));}
enum ZombieClassType{ZOMBIE_CLASS_NONE,ZOMBIE_CLASS_SMOKER,ZOMBIE_CLASS_BOOMER,ZOMBIE_CLASS_HUNTER,ZOMBIE_CLASS_SPITTER,ZOMBIE_CLASS_JOCKEY,ZOMBIE_CLASS_CHARGER,ZOMBIE_CLASS_WITCH,ZOMBIE_CLASS_TANK,ZOMBIE_CLASS_SCREAMER};
struct TerrorNavArea {unsigned int bits=0;unsigned int GetSpawnAttributes(){return bits;}};
std::vector<TerrorNavArea*> TheNavAreas;
struct Timer { bool invalid=false;void Invalidate(){invalid=true;} };
struct Areas { int n=1; void RemoveAll(){n=0;} };
struct CDirectorChallengeMode{bool active=true;bool IsScriptActive()const{return active;}};
struct CDirector {int count=0,mask=0,quota=0,dominatorLimit=4,witchLimit=-1,m_iWitchCount=0;CDirectorChallengeMode challenge;int GetScriptValue(const char* key,int fallback){if(!strcmp(key,"SpawnDirectionCount"))return count;if(!strcmp(key,"SpawnDirectionMask"))return mask;if(!strcmp(key,"TotalSmokers"))return quota;return fallback;} CDirectorChallengeMode* GetChallengeMode(){return &challenge;} bool IsClassAllowed(ZombieClassType){return true;} int GetSmokerLimit(){return 4;}int GetBoomerLimit(){return 4;}int GetHunterLimit(){return 4;}int GetSpitterLimit(){return 4;}int GetJockeyLimit(){return 4;}int GetChargerLimit(){return 4;}int GetDominatorLimit(){return dominatorLimit;}int GetMaxPlayerZombies(){return 4;}int GetMaxSpecials(){return 6;}int GetWitchLimit(){return witchLimit;}bool CanSpawnWitch(bool bride=false);} director,*TheDirector=&director;
struct Rules{bool versus=false,committed=false;bool IsFinaleEscapeCommitted(){return committed;}bool HasPlayerControlledZombies(){return versus;}} rules;
Rules* TerrorGameRules(){return &rules;}
struct ConVar{int GetInt(){return 4;}} z_versus_smoker_limit,z_versus_boomer_limit,z_versus_hunter_limit,z_versus_spitter_limit,z_versus_jockey_limit,z_versus_charger_limit,z_screamer_limit;
struct CTerrorPlayer{ZombieClassType cls=ZOMBIE_CLASS_SMOKER;bool alive=true,zombie=true;bool IsZombie(){return zombie;}bool IsAlive(){return alive;}ZombieClassType GetZombieClass(){return cls;}};
struct Globals{int maxClients=0;} globals,*gpGlobals=&globals;
CTerrorPlayer* players[8]={};CTerrorPlayer* UTIL_PlayerByIndex(int i){return players[i];}CTerrorPlayer* ToTerrorPlayer(CTerrorPlayer* p){return p;}
bool IsDominatorClass(ZombieClassType z){return z==ZOMBIE_CLASS_SMOKER||z==ZOMBIE_CLASS_HUNTER||z==ZOMBIE_CLASS_CHARGER||z==ZOMBIE_CLASS_JOCKEY;}
struct ZombieManager{unsigned int m_nScriptedSpawnDirectionMask=0;Timer m_spawnAreaRefreshTimer;Areas m_mobSpawnAreas,m_mobSpawnAreasAdjacent;int m_lastSpawnAreaSearchTick=5;int m_nSpecialsSpawned[6]={};int cacheInvalidations=0;void InvalidateSpecialSpawnAreas(){++cacheInvalidations;}void ClearScriptedSpawnDirections();void ConfigureScriptedSpawnDirections();bool CanSpawnSpecial(ZombieClassType,const CTerrorPlayer*)const;};
"""
for sig in ('void ZombieManager::ClearScriptedSpawnDirections(', 'void ZombieManager::ConfigureScriptedSpawnDirections(', 'bool ZombieManager::CanSpawnSpecial('):fixture+=body(sig)+'\n'
director_source=(ROOT/'game/server/terror/Director.cpp').read_text(encoding='latin1')
start=director_source.index('bool CDirector::CanSpawnWitch(')
end=director_source.index('\n}',start)+2
fixture+=director_source[start:end]+'\n'
fixture+=r"""
int main(){ZombieManager m;TerrorNavArea nav;nav.bits=1u<<24;TheNavAreas.push_back(&nav);
 director.mask=0x108; m.ConfigureScriptedSpawnDirections();assert(m.m_nScriptedSpawnDirectionMask==8&&m.m_lastSpawnAreaSearchTick==-1&&m.m_mobSpawnAreas.n==0&&m.cacheInvalidations==1);
 director.count=3;m.ConfigureScriptedSpawnDirections();assert(m.m_nScriptedSpawnDirectionMask==7);
 director.count=8;m.ConfigureScriptedSpawnDirections();assert(m.m_nScriptedSpawnDirectionMask==0);
 director.count=0;director.mask=255;m.ConfigureScriptedSpawnDirections();assert(m.m_nScriptedSpawnDirectionMask==255);
 nav.bits=0;director.mask=8;m.ConfigureScriptedSpawnDirections();assert(m.m_nScriptedSpawnDirectionMask==8);
 director.quota=2;m.m_nSpecialsSpawned[0]=1;assert(m.CanSpawnSpecial(ZOMBIE_CLASS_SMOKER,nullptr));m.m_nSpecialsSpawned[0]=2;assert(!m.CanSpawnSpecial(ZOMBIE_CLASS_SMOKER,nullptr));assert(m.CanSpawnSpecial(ZOMBIE_CLASS_BOOMER,nullptr));director.quota=0;assert(m.CanSpawnSpecial(ZOMBIE_CLASS_SMOKER,nullptr));director.quota=-1;assert(!m.CanSpawnSpecial(ZOMBIE_CLASS_SMOKER,nullptr));director.challenge.active=false;assert(m.CanSpawnSpecial(ZOMBIE_CLASS_SMOKER,nullptr));
 // Multiple bodies of one dominator class count as one occupied class.
 CTerrorPlayer a,b,c;players[1]=&a;players[2]=&b;players[3]=&c;globals.maxClients=3;
 director.dominatorLimit=1;assert(m.CanSpawnSpecial(ZOMBIE_CLASS_HUNTER,nullptr));
 c.cls=ZOMBIE_CLASS_JOCKEY;assert(!m.CanSpawnSpecial(ZOMBIE_CLASS_HUNTER,nullptr));
 assert(m.CanSpawnSpecial(ZOMBIE_CLASS_BOOMER,nullptr));
 assert(m.CanSpawnSpecial(ZOMBIE_CLASS_HUNTER,&c));c.alive=false;assert(m.CanSpawnSpecial(ZOMBIE_CLASS_HUNTER,nullptr));
 c.alive=true;rules.versus=true;assert(m.CanSpawnSpecial(ZOMBIE_CLASS_HUNTER,nullptr));
 rules.committed=true;assert(!m.CanSpawnSpecial(ZOMBIE_CLASS_BOOMER,nullptr));
 director.m_iWitchCount=2;assert(director.CanSpawnWitch()&&director.CanSpawnWitch(true));
 director.witchLimit=0;assert(!director.CanSpawnWitch()&&!director.CanSpawnWitch(true));
 director.witchLimit=2;assert(!director.CanSpawnWitch()&&director.CanSpawnWitch(true));
 director.m_iWitchCount=1;assert(director.CanSpawnWitch());
}
"""
assert 'm_nScriptedSpawnDirectionMask & ( 1u << direction )' in body('void ZombieManager::AccumulateSpawnAreaCollection(')
assert body('void ZombieManager::CollateNavAreas(').index('CollateSpawnDirectionTags()') < body('void ZombieManager::CollateNavAreas(').index('CollectSpawnAreas(')
with tempfile.TemporaryDirectory(prefix='director_spawn_',dir=ROOT/'porting/tests') as folder:
    p=Path(folder);(p/'test.cpp').write_text(fixture)
    (p/'test.cmd').write_text('@echo off\ncall "C:/Program Files/Microsoft Visual Studio/2022/Community/VC/Auxiliary/Build/vcvars64.bat" >nul\ncl /nologo /EHsc test.cpp /Fe:test.exe\nif errorlevel 1 exit /b 1\ntest.exe\n')
    result=subprocess.run(['cmd','/d','/c',str(p/'test.cmd')],cwd=p,capture_output=True,text=True)
    print(result.stdout+result.stderr);assert result.returncode==0
print('PASS: production spawn direction masks and cumulative per-class quota admission')
