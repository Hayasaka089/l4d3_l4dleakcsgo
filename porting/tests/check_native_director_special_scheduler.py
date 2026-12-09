"""Execute the production special scheduler against deterministic SDK stand-ins.

This tests the actual Director method bodies, not the engine's NAV or entity
allocation. The native references distinguish the class/slot/shared clocks.
"""
from pathlib import Path
import mmap
import struct
import subprocess
import tempfile

ROOT = Path(__file__).resolve().parents[2]
SOURCE = (ROOT / "game/server/terror/Director.cpp").read_text(encoding="latin1")
BINARY = Path("C:/ReverseEngineering/L4D2/Server/Binary/server.so")

def extract(signature):
    start = SOURCE.index(signature)
    end = SOURCE.index("{", start) + 1
    depth = 1
    while depth:
        depth += (SOURCE[end] == "{") - (SOURCE[end] == "}")
        end += 1
    return SOURCE[start:end]

with BINARY.open("rb") as file, mmap.mmap(file.fileno(), 0, access=mmap.ACCESS_READ) as data:
    phoff = struct.unpack_from("<I", data, 28)[0]
    stride, count = struct.unpack_from("<HH", data, 42)
    segments = [struct.unpack_from("<8I", data, phoff+i*stride) for i in range(count)]
    def native(address, length):
        for typ, off, va, _, size, _, flags, _ in segments:
            if typ == 1 and va <= address and address+length <= va+size:
                return data[off+address-va:off+address-va+length]
        raise AssertionError(hex(address))
    def call(site, target):
        assert native(site, 1) == b"\xe8"
        assert site + 5 + struct.unpack("<i", native(site+1, 4))[0] == target
    for site in (0x86d4c2, 0x86d4f2, 0x86d5e1, 0x86944f):
        call(site, 0x868c20)
    call(0x86d409, 0x86a5c0)
    call(0x87143b, 0x868e60)
    assert native(0x86d296, 6) == bytes.fromhex("89 86 fc 3f 00 00")
    assert native(0x86cc9e, 5) == bytes.fromhex("ff 50 30 39 c3")
    assert native(0x878f29, 10) == bytes.fromhex("c7 87 c8 01 00 00 00 00 00 00")
    assert native(0x878ff6, 7) == bytes.fromhex("83 87 c8 01 00 00 01")
    assert native(0x879010, 7) == bytes.fromhex("83 87 cc 01 00 00 01")
    assert native(0x86d2f7, 7) == bytes.fromhex("83 80 c8 01 00 00 01")
    assert native(0x86d055, 15) == bytes.fromhex("85 f6 74 11 89 34 24 e8 ff c8 d8 ff 83 f8 03")
    assert native(0x8713bb, 10) == bytes.fromhex("c7 83 fc 3f 00 00 ff ff ff ff")
    assert native(0xcccda5, len(b"l4d_airport02_offices\0")) == b"l4d_airport02_offices\0"
    assert [struct.unpack("<f", native(addr, 4))[0] for addr in
            (0xbebe08, 0xbfa538, 0xc49e80)] == [20., 5., 999.]

# Independent Win32 reference for the same persistent scheduler counters.
win32 = Path("C:/ReverseEngineering/L4D2/Steam_Win32_20261127/input/server.dll")
with win32.open("rb") as f, mmap.mmap(f.fileno(), 0, access=mmap.ACCESS_READ) as pe:
    hdr = struct.unpack_from("<I", pe, 0x3c)[0]
    count = struct.unpack_from("<H", pe, hdr+6)[0]
    optsize = struct.unpack_from("<H", pe, hdr+20)[0]
    base = struct.unpack_from("<I", pe, hdr+24+28)[0]
    sections = hdr+24+optsize
    def win(address, length):
        rva = address-base
        for i in range(count):
            vsize, va, size, off = struct.unpack_from("<IIII", pe, sections+40*i+8)
            if va <= rva and rva+length <= va+size:
                return pe[off+rva-va:off+rva-va+length]
        raise AssertionError(hex(address))
    assert win(0x102744d2, 12) == bytes.fromhex("89 86 c8 01 00 00 89 86 cc 01 00 00")
    assert win(0x102745f4, 6) == bytes.fromhex("ff 86 c8 01 00 00")
    assert win(0x1027460a, 6) == bytes.fromhex("ff 86 cc 01 00 00")
    assert win(0x10270001, 6) == bytes.fromhex("ff 83 c8 01 00 00")
    assert win(0x1027000f, 13) == bytes.fromhex("8b 42 30 8b cb ff d0 39 83 c8 01 00 00")

fixture = r'''
#include <algorithm>
#include <cassert>
#include <cmath>
#include <cstring>
#include <map>
#include <string>
#include <vector>
#define MAX(a,b) ((a)>(b)?(a):(b))
#define ARRAYSIZE(a) (sizeof(a)/sizeof((a)[0]))
#define Q_stricmp strcmp
struct Globals {float curtime=100;int maxClients=0;} globals,*gpGlobals=&globals;
struct CountdownTimer {
 float timestamp=-1,duration=0;
 void Start(float t){timestamp=globals.curtime+t;duration=t;}
 void Invalidate(){timestamp=-1;}
 bool HasStarted()const{return timestamp>0;}
 bool IsElapsed()const{return globals.curtime>timestamp;}
 float GetRemainingTime()const{return timestamp-globals.curtime;}
 float GetElapsedTime()const{return globals.curtime-timestamp+duration;}
 float GetCountdownDuration()const{return HasStarted()?duration:0;}
};
struct IntervalTimer {
 float timestamp=-1;
 void Start(){timestamp=globals.curtime;}
 void Invalidate(){timestamp=-1;}
 float GetElapsedTime()const{return timestamp>0?globals.curtime-timestamp:99999.9f;}
};
template<class T> struct CUtlVector {
 std::vector<T> v;
 int Count()const{return (int)v.size();}
 void AddToTail(){v.emplace_back();}
 void Remove(int i){v.erase(v.begin()+i);}
 void RemoveAll(){v.clear();}
 T& operator[](int i){return v[i];}
};
enum ZombieClassType {ZOMBIE_CLASS_NONE=0,ZOMBIE_CLASS_SMOKER,ZOMBIE_CLASS_BOOMER,
 ZOMBIE_CLASS_HUNTER,ZOMBIE_CLASS_SPITTER,ZOMBIE_CLASS_JOCKEY,ZOMBIE_CLASS_CHARGER,
 ZOMBIE_CLASS_WITCH,ZOMBIE_CLASS_TANK,ZOMBIE_CLASS_SCREAMER,ZOMBIE_CLASS_MAX};
enum {FINALETYPE_NONE,FINALETYPE_STANDARD};
enum {TEAM_ZOMBIE=3};
struct CTerrorPlayer {
 bool alive=true,zombie=true,ghost=false,bot=true,connected=true;
 int cls=ZOMBIE_CLASS_SMOKER;
 bool IsConnected()const{return connected;}int GetZombieClass()const{return cls;}
 bool IsAlive()const{return alive;}bool IsZombie()const{return zombie;}
 bool IsGhost()const{return ghost;}bool IsBot()const{return bot;}
 int GetTeamNumber()const{return zombie?TEAM_ZOMBIE:2;}
};
struct EHANDLE {
 CTerrorPlayer *p=nullptr;
 CTerrorPlayer *Get()const{return p;}
 EHANDLE& operator=(CTerrorPlayer* q){p=q;return *this;}
};
std::vector<CTerrorPlayer*> clients;
CTerrorPlayer* UTIL_PlayerByIndex(int i){return clients.at(i-1);}
CTerrorPlayer* ToTerrorPlayer(CTerrorPlayer* p){return p;}
struct ConVar {float value=0;float GetFloat()const{return value;}
 int GetInt()const{return (int)value;}bool GetBool()const{return value!=0;}};
ConVar director_special_initial_spawn_delay_min{30},director_special_initial_spawn_delay_max{60},
 director_special_initial_spawn_delay_max_extra{180},director_special_respawn_interval{45},
 director_special_battlefield_respawn_interval{10},z_screamer_limit{0},
 DirectorNoSpecials{0},director_allow_infected_bots{1};
bool fillBots=true;
struct ConVarRef{std::string name;ConVarRef(const char*n):name(n){}
 bool IsValid()const{return true;}bool GetBool()const{return fillBots;}
 float GetFloat()const{return name=="versus_special_respawn_interval"?20.f:float(fillBots);}};
struct Rules{bool controlled=false,survival=false;
 bool HasPlayerControlledZombies()const{return controlled;}bool IsSurvivalMode()const{return survival;}} rules;
Rules* TerrorGameRules(){return &rules;}
struct Challenge{bool active=false,overrideInterval=false,overrideSlot=false;float interval=0,slot=0;
 bool IsScriptActive()const{return active;}
 bool GetSpecialRespawnInterval(float*p){if(!overrideInterval)return false;*p=interval;return true;}
 bool GetSpecialSlotCountdownTime(float*p){if(!overrideSlot)return false;*p=slot;return true;}} challenge;
struct Survival{bool active=false;float interval=7;bool IsRoundActive()const{return active;}
 float GetSpecialRespawnInterval()const{return interval;}} survival;
struct Event{int finale=FINALETYPE_NONE;bool m_bSpecialRespawn=false;
 int GetFinaleType()const{return finale;}} eventManager;
struct Tactical{int live=0;int GetSpecialInfectedCount()const{return live;}} tactical;
struct Music{int spawns=0;void OnSpecialInfectedSpawned(ZombieClassType){++spawns;}} music;
std::vector<std::pair<float,float>> floatRng;
std::vector<std::pair<int,int>> intRng;
float fraction=.5f;
float RandomFloat(float a,float b){floatRng.emplace_back(a,b);return a+(b-a)*fraction;}
int RandomInt(int a,int b){intRng.emplace_back(a,b);return a;}
struct Manager{
 int m_nTotalSpecialsSpawned=0,attempts=0;
 bool allowed[ZOMBIE_CLASS_MAX]={},fail[ZOMBIE_CLASS_MAX]={},wrongTeam[ZOMBIE_CLASS_MAX]={};
 CTerrorPlayer spawned[32];
 std::vector<ZombieClassType> attempted;
 bool CanSpawnSpecial(ZombieClassType cls)const{return allowed[cls];}
 CTerrorPlayer* SpawnSpecial(ZombieClassType cls){
  attempted.push_back(cls);++attempts;
  if(fail[cls]||!allowed[cls])return nullptr;
  allowed[cls]=false;auto*p=&spawned[m_nTotalSpecialsSpawned++];
  p->zombie=!wrongTeam[cls];if(p->zombie)++tactical.live;return p;
 }
} manager,*TheZombieManager=&manager;
struct CDirector{
 struct SpecialSlotOwner{EHANDLE player;bool reserved=false;};
 CountdownTimer m_SpecialSpawnTimer,m_ghostSpawnTimer,m_SpecialClassSpawnTimers[6];
 CUtlVector<CountdownTimer> m_SpecialSpawnSlots;
 CUtlVector<SpecialSlotOwner> m_SpecialSpawnSlotOwners;
 IntervalTimer m_specialZombieDeathTimer[ZOMBIE_CLASS_MAX];
 float m_flSmokerDeathTime=0,m_flBoomerDeathTime=0,m_flHunterDeathTime=0,
  m_flSpitterDeathTime=0,m_flJockeyDeathTime=0,m_flChargerDeathTime=0,m_flScreamerDeathTime=0,
  m_flApocalypsePressure=0;
 bool m_bHasSurvivorLeftSafeArea=true,allow=true;
 int limit=3,difficulty=2,m_nSpecialsSpawnedThisCycle=0;
 int m_nScheduledSpecialCount=0,m_nScheduledHumanInfectedCount=0;
 Challenge*m_pChallengeMode=&challenge;Survival*m_pSurvivalMode=&survival;
 Event*m_pScriptedEventManager=&eventManager;Tactical*m_pTacticalServices=&tactical;Music*m_pMusicBanks=&music;
 std::string map="c1m1_hotel";std::map<std::string,float> options;
 std::vector<std::string> reads;
 float GetScriptValue(const char*k,float def){reads.emplace_back(k);auto i=options.find(k);return i==options.end()?def:i->second;}
 int GetScriptValue(const char*k,int def){return (int)GetScriptValue(k,(float)def);}
 const char* GetMapName()const{return map.c_str();}
 mutable size_t limitReads=0;std::vector<int> limits;
 int GetMaxSpecials()const{size_t i=limitReads++;return i<limits.size()?limits[i]:limit;}
 int GetDifficulty()const{return difficulty;}
 bool ShouldAllowSpecialSpawns()const{return allow;}
 void InitializeSpecialClassTimers();void ResizeSpecialSpawnSlots(int);
 void DelayNextGhostWave(float);void UpdateSpecialTimers();void ReleaseSpecialSpawnSlot(CTerrorPlayer*);
 void SpawnSpecials();void UpdateSpecialSpawns();void ResetSpecialTimers();
 void RefreshSpecialSpawnCounts();
 void RandomizeSpecialSpawnTimers();void StartSpecialSpawnTimer(float);void InvalidateSpecialSpawnTimer();
 float GetSpecialSpawnInterval();float GetSpecialSlotCountdownTime();
} director;
'''

for signature in (
    "void CDirector::InitializeSpecialClassTimers(",
    "void CDirector::ResizeSpecialSpawnSlots(",
    "void CDirector::DelayNextGhostWave(",
    "void CDirector::SpawnSpecials(",
    "void CDirector::RefreshSpecialSpawnCounts(",
    "void CDirector::ReleaseSpecialSpawnSlot(",
    "void CDirector::UpdateSpecialTimers(",
    "void CDirector::UpdateSpecialSpawns(",
    "void CDirector::RandomizeSpecialSpawnTimers(",
    "void CDirector::ResetSpecialTimers(",
    "void CDirector::StartSpecialSpawnTimer(",
    "void CDirector::InvalidateSpecialSpawnTimer(",
    "float CDirector::GetSpecialSpawnInterval(",
    "float CDirector::GetSpecialSlotCountdownTime(",
):
    fixture += extract(signature) + "\n"

fixture += r'''
void clean(){
 director=CDirector();manager=Manager();tactical=Tactical();music=Music();
 challenge=Challenge();rules=Rules();survival=Survival();eventManager=Event();
 globals.curtime=100;globals.maxClients=0;clients.clear();floatRng.clear();intRng.clear();
 DirectorNoSpecials.value=0;director_allow_infected_bots.value=1;z_screamer_limit.value=0;fillBots=true;
}
int main(){
 clean();director.InitializeSpecialClassTimers();
 assert(director.reads.size()==12&&floatRng.size()==6);
 for(int i=0;i<6;++i){
  assert(director.reads[2*i]=="SpecialInitialSpawnDelayMax");
  assert(director.reads[2*i+1]=="SpecialInitialSpawnDelayMin");
  assert(director.m_SpecialClassSpawnTimers[i].GetRemainingTime()==45);
 }
 clean();director.map="l4d_airport02_offices";
 director.options["SpecialInitialSpawnDelayMin"]=10;director.options["SpecialInitialSpawnDelayMax"]=20;
 director.InitializeSpecialClassTimers();
 assert(floatRng.size()==7&&director.reads.size()==13);
 assert(director.m_SpecialClassSpawnTimers[0].GetRemainingTime()==95);
 assert(director.m_SpecialClassSpawnTimers[1].GetRemainingTime()==15);
 // Shared ghost group clock is independent from slot postponement.
 clean();director.m_ghostSpawnTimer.Start(30);director.DelayNextGhostWave(8);
 director.ResizeSpecialSpawnSlots(3);director.m_SpecialSpawnSlots[0].Start(7);
 director.m_SpecialSpawnSlots[1].Start(2);director.m_SpecialSpawnSlots[2].Start(2);
 director.DelayNextGhostWave(8);
 assert(director.m_SpecialSpawnSlots[0].GetRemainingTime()==7);
 assert(director.m_SpecialSpawnSlots[1].GetRemainingTime()==10);
 assert(director.m_SpecialSpawnSlots[2].GetRemainingTime()==2);
 assert(director.m_ghostSpawnTimer.GetRemainingTime()==30);
 director.DelayNextGhostWave(0);assert(director.m_SpecialSpawnSlots[2].GetRemainingTime()==2);
 // Native always writes the clamped shortest timer, including zero.
 globals.curtime+=3;
 director.DelayNextGhostWave(0);assert(director.m_SpecialSpawnSlots[2].GetRemainingTime()==0);
 globals.curtime-=3;
 director.m_SpecialSpawnSlots[2].Start(2);
 director.ResizeSpecialSpawnSlots(4);assert(director.m_SpecialSpawnSlots[1].GetRemainingTime()==10);
 director.DelayNextGhostWave(5);assert(director.m_SpecialSpawnSlots[3].GetRemainingTime()==5);
 director.ResizeSpecialSpawnSlots(2);assert(director.m_SpecialSpawnSlots.Count()==2);
 // AddToSpawnTimer: all eligible slots independently sample RNG, equality skips.
 clean();director.ResizeSpecialSpawnSlots(3);
 director.options["AddToSpawnTimer"]=10;
 director.m_SpecialSpawnSlots[0].Start(2);director.m_SpecialSpawnSlots[1].Start(10);
 director.m_SpecialSpawnSlots[2].Start(1);
 director.RandomizeSpecialSpawnTimers();assert(floatRng.size()==2);
 assert(director.m_SpecialSpawnSlots[0].GetRemainingTime()==12);
 assert(director.m_SpecialSpawnSlots[1].GetRemainingTime()==10);
 assert(director.m_SpecialSpawnSlots[2].GetRemainingTime()==11);
 // Native mode precedence and scripted battlefield fallback.
 clean();assert(director.GetSpecialSpawnInterval()==45);
 eventManager.finale=FINALETYPE_STANDARD;assert(director.GetSpecialSpawnInterval()==10);
 director.options["SpecialRespawnInterval"]=12;assert(director.GetSpecialSpawnInterval()==12);
 rules.controlled=true;assert(director.GetSpecialSpawnInterval()==20);
 rules.survival=true;assert(director.GetSpecialSpawnInterval()==7);
 challenge.overrideInterval=true;challenge.interval=6;assert(director.GetSpecialSpawnInterval()==6);
 director.options["GetSpecialSlotCountdownTime"]=4;assert(director.GetSpecialSlotCountdownTime()==4);
 challenge.overrideSlot=true;challenge.slot=3;assert(director.GetSpecialSlotCountdownTime()==3);
 // Safe-area, disabled, quota and initial deadlines prevent spawning.
 clean();manager.allowed[ZOMBIE_CLASS_SMOKER]=true;director.m_bHasSurvivorLeftSafeArea=false;
 director.UpdateSpecialSpawns();assert(manager.attempts==0&&floatRng.empty());
 director.m_bHasSurvivorLeftSafeArea=true;DirectorNoSpecials.value=1;director.UpdateSpecialSpawns();
 assert(manager.attempts==0&&floatRng.empty());DirectorNoSpecials.value=0;
 challenge.active=true;director.options["TotalSpecials"]=1;manager.m_nTotalSpecialsSpawned=1;
 director.UpdateSpecialSpawns();assert(manager.attempts==0&&floatRng.empty());
 challenge.active=false;manager.m_nTotalSpecialsSpawned=0;director.UpdateSpecialSpawns();
 assert(manager.attempts==0&&floatRng.size()==6);
 // Expired class/slot, failed placement, eligibility retry and successful reservation.
 clean();director.limit=1;director.StartSpecialSpawnTimer(0);manager.allowed[ZOMBIE_CLASS_SMOKER]=true;
 manager.allowed[ZOMBIE_CLASS_BOOMER]=true;manager.fail[ZOMBIE_CLASS_SMOKER]=true;
 director.SpawnSpecials();assert(manager.attempted.size()==2);
 assert(manager.attempted[0]==ZOMBIE_CLASS_SMOKER&&manager.attempted[1]==ZOMBIE_CLASS_BOOMER);
 assert(director.m_SpecialClassSpawnTimers[0].GetRemainingTime()==5);
 assert(director.m_nScheduledSpecialCount==1);
 assert(director.m_SpecialClassSpawnTimers[2].GetRemainingTime()==20);
 assert(director.m_SpecialSpawnSlotOwners[0].reserved);
 assert(director.m_SpecialSpawnSlots[0].GetRemainingTime()==999&&music.spawns==1);
 // A fresh script limit is read before every outer iteration.
 clean();director.limits={3,3,1};director.StartSpecialSpawnTimer(0);
 manager.allowed[ZOMBIE_CLASS_SMOKER]=manager.allowed[ZOMBIE_CLASS_BOOMER]=true;
 director.SpawnSpecials();assert(manager.attempts==1&&director.limitReads==3);
 clean();director.limits={1,0};director.StartSpecialSpawnTimer(0);
 manager.allowed[ZOMBIE_CLASS_SMOKER]=true;
 director.SpawnSpecials();assert(manager.attempts==0&&director.limitReads==2);
 clean();director.limits={1,2,2,2};director.StartSpecialSpawnTimer(0);
 manager.allowed[ZOMBIE_CLASS_SMOKER]=manager.allowed[ZOMBIE_CLASS_BOOMER]=true;
 director.SpawnSpecials();assert(manager.attempts==2&&director.limitReads==4);
 // Wrong-team creation is a retry, not an owned slot or music callback.
 clean();director.limit=1;director.StartSpecialSpawnTimer(0);
 manager.allowed[ZOMBIE_CLASS_SMOKER]=manager.allowed[ZOMBIE_CLASS_BOOMER]=true;
 manager.wrongTeam[ZOMBIE_CLASS_SMOKER]=true;
 director.SpawnSpecials();assert(manager.attempts==2&&music.spawns==1);
 assert(director.m_SpecialSpawnSlotOwners[0].player.Get()==&manager.spawned[1]);
 assert(director.m_SpecialClassSpawnTimers[0].GetRemainingTime()==5);
 // Release starts slot-specific countdown once, not class respawn duration.
 director.options["GetSpecialSlotCountdownTime"]=17;
 CTerrorPlayer* owner=director.m_SpecialSpawnSlotOwners[0].player.Get();
 director.ReleaseSpecialSpawnSlot(owner);
 assert(!director.m_SpecialSpawnSlotOwners[0].reserved);
 assert(director.m_SpecialSpawnSlots[0].GetRemainingTime()==17);
 ++globals.curtime;director.ReleaseSpecialSpawnSlot(owner);
 assert(director.m_SpecialSpawnSlots[0].GetRemainingTime()==16);
 // Death interval strict boundary; disconnected/ghost ownership fallback.
 clean();director.limit=1;director.StartSpecialSpawnTimer(0);
 director.m_specialZombieDeathTimer[ZOMBIE_CLASS_SMOKER].Start();
 manager.allowed[ZOMBIE_CLASS_SMOKER]=true;globals.curtime+=45;
 director.SpawnSpecials();assert(manager.attempts==0);
 ++globals.curtime;director.SpawnSpecials();assert(manager.attempts==1);
 director.m_SpecialSpawnSlotOwners[0].player.Get()->ghost=true;
 director.m_SpecialSpawnSlots[0].Start(1000);director.UpdateSpecialTimers();
 assert(!director.m_SpecialSpawnSlotOwners[0].reserved);
 assert(director.m_SpecialSpawnSlots[0].GetRemainingTime()==45);
 director.InvalidateSpecialSpawnTimer();assert(director.m_SpecialSpawnSlots.Count()==0);
 assert(!director.m_SpecialClassSpawnTimers[0].HasStarted());
 // Versus slot count subtracts human players and bot-fill gate remains intact.
 clean();rules.controlled=true;CTerrorPlayer human;human.bot=false;
 clients.push_back(&human);globals.maxClients=1;fillBots=false;
 director.StartSpecialSpawnTimer(0);manager.allowed[ZOMBIE_CLASS_SMOKER]=true;
 director.RefreshSpecialSpawnCounts();
 director.SpawnSpecials();assert(director.m_SpecialSpawnSlots.Count()==2&&manager.attempts==0);
 // Independent roster snapshot: dead humans and ghosts reserve positions,
 // dead bots, disconnected clients and survivors do not; bosses are excluded
 // from special count but human bosses still occupy a human seat.
 clean();CTerrorPlayer deadHuman,deadBot,ghost,tank,witch,disconnected,survivor,liveBot;
 deadHuman.alive=false;deadHuman.bot=false;deadBot.alive=false;
 ghost.ghost=true;ghost.bot=false;tank.cls=ZOMBIE_CLASS_TANK;tank.bot=false;
 witch.cls=ZOMBIE_CLASS_WITCH;disconnected.connected=false;survivor.zombie=false;
 clients={&deadHuman,&deadBot,&ghost,&tank,&witch,&disconnected,&survivor,&liveBot,nullptr};
 globals.maxClients=(int)clients.size();director.RefreshSpecialSpawnCounts();
 assert(director.m_nScheduledSpecialCount==3&&director.m_nScheduledHumanInfectedCount==3);
 director.limit=3;director.StartSpecialSpawnTimer(0);manager.allowed[ZOMBIE_CLASS_SMOKER]=true;
 director.SpawnSpecials();assert(manager.attempts==0);
 liveBot.alive=false;director.RefreshSpecialSpawnCounts();
 assert(director.m_nScheduledSpecialCount==2);director.SpawnSpecials();
 assert(manager.attempts==1&&director.m_nScheduledSpecialCount==3);
 // Apocalypse remains an intentional early-spawn extension.
 clean();director.difficulty=4;director.m_flApocalypsePressure=1;director.limit=1;
 director.StartSpecialSpawnTimer(10);globals.curtime+=4;
 manager.allowed[ZOMBIE_CLASS_SMOKER]=true;director.SpawnSpecials();assert(manager.attempts==1);
}
'''

with tempfile.TemporaryDirectory(prefix="native_special_scheduler_") as temp:
    directory = Path(temp)
    (directory / "test.cpp").write_text(fixture, encoding="utf-8")
    (directory / "run.cmd").write_text(
        '@echo off\n'
        'call "C:/Program Files/Microsoft Visual Studio/2022/Community/VC/Auxiliary/Build/vcvars64.bat" >nul\n'
        'cl /nologo /EHsc test.cpp /Fe:test.exe\n'
        'if errorlevel 1 exit /b 1\n'
        'test.exe\n', encoding="ascii")
    subprocess.run(["cmd", "/c", "run.cmd"], cwd=directory, check=True)
print("PASS: native special class/slot scheduler, independent RNG, mode precedence, retries, owner release and ghost postponement")
