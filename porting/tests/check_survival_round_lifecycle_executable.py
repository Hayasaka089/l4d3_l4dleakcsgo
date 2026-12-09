"""Execute the production Survival setup/start/ending methods in a small C++ harness.

Unlike a text-presence fixture, this checks the actual method bodies and
transition guards. The mock engine supplies deterministic clocks and events;
it is not a substitute for a complete running Source engine.
"""
from pathlib import Path
import re
import subprocess
import sys
import tempfile

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / 'porting/tools'))
from audit_l4d2_script_corpus import LAYERS, read_pack

# The prior mock accepted arbitrary names, including an event that the real
# engine rejects. Validate the installed retail catalog and native string pool.
steam = Path(r'C:\Program Files (x86)\Steam\steamapps\common\Left 4 Dead 2')
catalog = {}
for layer in LAYERS:
    catalog.update(read_pack(steam / layer / 'pak01_dir.vpk', lambda p: p.endswith('events.res')))
assert b'"survival_round_start"' in catalog['resource/modevents.res']
assert all(b'"survival_round_end"' not in data for data in catalog.values())
native = (steam / 'left4dead2/bin/server.dll').read_bytes()
assert b'survival_round_start\x00' in native and b'survival_round_end\x00' not in native
source = (ROOT / "game/server/terror/Director/DirectorSurvivalMode.cpp").read_text(
    encoding="utf-8"
)


def implementation(name, result="void"):
    marker = f"{result} CDirectorSurvivalMode::{name}("
    start = source.index(marker)
    opening = source.index("{", start)
    depth = 1
    cursor = opening + 1
    while depth:
        if source[cursor] == "{":
            depth += 1
        elif source[cursor] == "}":
            depth -= 1
        cursor += 1
    return source[start:cursor]


methods = "\n\n".join(
    implementation(name, result)
    for name, result in (
        ("GetScriptedSetupTime", "float"),
        ("OnGameplayStart", "void"),
        ("OnSurvivalRoundStarted", "void"),
        ("StartSurvivalPanicEvent", "void"),
        ("UpdateSetup", "void"),
        ("UpdateEnding", "void"),
        ("ShouldAllowSpecialSpawnsNonVirtual", "bool"),
        ("GetBaseSpecialLimit", "int"),
        ("GetMaxPlayerZombies", "int"),
        ("GetTankLimit", "int"),
        ("GetRoundTime", "float"),
        ("EndSurvivalRound", "void"),
        ("FireSurvivalGameEvent", "void"),
    )
)

program = r"""
#include <assert.h>
#include <math.h>
#include <string.h>
#include <stdio.h>

#define MAX(a,b) ((a) > (b) ? (a) : (b))
#define ARRAYSIZE(a) int(sizeof(a) / sizeof((a)[0]))
#define TICK_INTERVAL 0.015f
#define STRING(x) "c1m1"
#define Q_snprintf snprintf
struct Globals { float curtime=100; int maxClients=4; int mapname=0; };
Globals globals, *gpGlobals=&globals;
struct CountdownTimer {
    bool running=false;
    float deadline=0;
    void Start(float duration){ running=true; deadline=gpGlobals->curtime+duration; }
    void Invalidate(){running=false;}
    bool HasStarted() const{return running;}
    bool IsElapsed() const{return running && gpGlobals->curtime>=deadline;}
    float GetRemainingTime() const{return running?deadline-gpGlobals->curtime:0;}
};
struct IntervalTimer {
    bool running=false;
    float begin=0;
    void Start(){running=true;begin=gpGlobals->curtime;}
    bool HasStarted() const{return running;}
    float GetElapsedTime() const{return running?gpGlobals->curtime-begin:0;}
    void Invalidate(){running=false;}
};
struct ConVar {
    float value;
    float GetFloat() const{return value;}
    int GetInt() const{return int(value);}
    bool GetBool() const{return value!=0;}
};
ConVar director_debug{0}, director_survival_setup_time{0};
ConVar survival_special_spawn_interval{20}, survival_horde_stage_interval{60};
ConVar survival_tank_stage_interval{80}, survival_lull_time{15};
ConVar survival_round_restart_delay{15};
ConVar survival_max_tanks{2};
void DevMsg(const char*,...){}
enum SurvivalState { SURVIVAL_STATE_IDLE, SURVIVAL_STATE_SETUP,
                     SURVIVAL_STATE_ACTIVE, SURVIVAL_STATE_ENDING };
enum SurvivalTriggerType { SURVIVAL_TRIGGER_MAP_PANIC, SURVIVAL_TRIGGER_VOTE,
                           SURVIVAL_TRIGGER_TIMER, SURVIVAL_TRIGGER_SCRIPTED };
enum {TEAM_SURVIVOR=2, RESTART_SURVIVAL_ROUND1=14, RESTART_SURVIVAL_ROUND2=16};
struct MockDirector {
    enum {MAP_SCRIPT=1};
    float setup=-1;
    int starts=0, resets=0, special=0, ended=0, scripts=0;
    float GetScriptValue(const char* key,float fallback) const {
        return strcmp(key,"SurvivalSetupTime")==0 && setup>=0?setup:fallback;
    }
    bool RunScript(const char* path,int scope,bool warn){assert(strcmp(path,"c1m1_survival")==0 && scope==MAP_SCRIPT && !warn);++scripts;return true;}
    void OnFirstSurvivorLeftSafeArea(){++starts;}
    void InvalidateMobSpawnTimer(){}
    void StartSpecialSpawnTimer(float){++special;}
    void InvalidateBossScheduleTimer(){}
    void ResetIntensity(){++resets;}
    void InitiateEndScenario(){++ended;}
} director, *TheDirector=&director;
using CDirector=MockDirector;
struct MockZombieManager {int restart=0,finaleStarts=0;void RestartRound(){++restart;}void OnFinaleStart(){++finaleStarts;}}
    zombies, *TheZombieManager=&zombies;
struct MockRules {
    float start=0,end=0,m_flTeamBestRoundTime=0;
    bool hasZombies=false;
    int kills[9];
    MockRules(){for(int &value:kills)value=5;}
    void SetRoundStartTime(float value){start=value;}
    void SetRoundEndTime(float value){end=value;if(end-start>m_flTeamBestRoundTime)m_flTeamBestRoundTime=end-start;}
    bool HasPlayerControlledZombies() const{return hasZombies;}
    float GetRoundDuration(int) const{return end-start;}
    float GetTeamBestRoundTime() const{return m_flTeamBestRoundTime;}
    struct KillArray {
        int* values;
        void Set(int index,int value){values[index]=value;}
    } m_iSurvivalKills{kills};
} rules;
MockRules* TerrorGameRules(){return &rules;}
int participants=0,records=0;
struct CBaseMusic {
    int stop=0, gameover=0;
    void StopPlaying(const char*,float,bool){++stop;}
    void OnGameOver(){++gameover;}
} playerMusic[4];
struct CTerrorPlayer {
    bool connected=true;
    int notified=0;
    bool bot=false;
    int userId=100;
    bool IsBot() const{return bot;}
    int GetUserID() const{return userId;}
    bool WasPresentAtSurvivalStart() const{return notified!=0;}
    float record=0;
    void UpdateSurvivalRecordTime(float value){record=value;++records;}
    CBaseMusic *music=nullptr;
    CBaseMusic *GetMusicEntity() const{return music;}
    bool IsConnected() const{return connected;}
    void OnSurvivalStart(){++notified;++participants;}
} players[4];
CTerrorPlayer* UTIL_PlayerByIndex(int i){return i>=1&&i<=4?&players[i-1]:nullptr;}
CTerrorPlayer* ToTerrorPlayer(CTerrorPlayer* p){return p;}
struct IGameEvent {
    char name[64]{};
    int userid=0,time=0;
    char map[64]{};
    void SetInt(const char* key,int value){
        if(strcmp(key,"userid")==0)userid=value;
        else if(strcmp(key,"time")==0)time=value;
        else assert(false);
    }
    void SetString(const char* key,const char* value){
        if(strcmp(key,"map")==0)strcpy_s(map,sizeof(map),value);
        else assert(false);
    }
};
struct EventManager {
    char fired[16][64]{};
    int count=0;
    int startCount=0,recordCount=0;
    int recordedUserIds[16]{},recordedTimes[16]{};
    char recordedMaps[16][64]{};
    IGameEvent created[16];
    int createCount=0;
    IGameEvent* CreateEvent(const char* name){
        assert(strcmp(name,"survival_round_start")==0 || strcmp(name,"terror_survival_record")==0);
        assert(createCount<16);
        IGameEvent* event=&created[createCount++];
        strcpy_s(event->name,sizeof(event->name),name);
        return event;
    }
    void FireEvent(IGameEvent* event){
        // Retail's start callback must visit connected players first.
        if(strcmp(event->name,"survival_round_start")==0){
            assert(participants==4*(startCount+1));
            ++startCount;
        } else if(strcmp(event->name,"terror_survival_record")==0){
            assert(recordCount<16);
            recordedUserIds[recordCount]=event->userid;
            recordedTimes[recordCount]=event->time;
            strcpy_s(recordedMaps[recordCount],sizeof(recordedMaps[recordCount]),event->map);
            ++recordCount;
        } else assert(false);
        assert(count<16);
        strcpy_s(fired[count++],sizeof(fired[0]),event->name);
    }
} events,*gameeventmanager=&events;
class CDirectorSurvivalMode {
public:
    SurvivalState m_nState=SURVIVAL_STATE_IDLE;
    bool m_bRoundStarted=false,m_bPanicEventTriggered=false,m_bInLull=false;
    float m_flRoundStartTime=0,m_flSpecialSpawnInterval=0;
    float m_flBestTime=0,m_flLastRoundTime=0;
    float m_flMobSpawnInterval=0,m_flTankSpawnInterval=0,m_flLullTime=0;
    int m_nSpecialStage=0,m_nSpecialClassLimits[6]{},m_nCurrentSpecialLimit=0;
    int m_nDebugSpecialsSpawned=0,m_nTankStage=0,m_nTankAttack=0;
    int m_nScenarioExitReason=0;
    int m_nTankAttacksPerStage=0,m_nTankAttacksThisStage=0,m_nTanksThisStage=0;
    int m_nDebugTanksSpawned=0,m_nDebugMobsSpawned=0;
    int m_iSetupNotifyTime=0,m_iSetupNotifyCount=0;
    CountdownTimer m_SetupTimer,m_SpecialStageTimer,m_TankStageTimer;
    CountdownTimer m_LullTimer,m_MobSpawnTimer,m_ResultsTimer,m_RestartDelayTimer;
    IntervalTimer m_RoundTimer;
    int visible=0,restarts=0;
    float GetScriptedSetupTime() const;
    void OnGameplayStart();
    void OnSurvivalRoundStarted(SurvivalTriggerType,bool);
    void StartSurvivalPanicEvent();
    void UpdateSetup();
    void UpdateEnding();
    bool ShouldAllowSpecialSpawnsNonVirtual() const;
    int GetBaseSpecialLimit() const;
    int GetMaxPlayerZombies() const;
    int GetTankLimit() const;
    float GetRoundTime() const;
    void EndSurvivalRound();
    void FireSurvivalGameEvent(const char*);
    void SetupSpecialStageTimers(){m_SpecialStageTimer.Start(60);}
    void ShowResults(bool show){if(show)++visible;}
    void RestartSurvivalRound(){++restarts;m_RestartDelayTimer.Invalidate();}
};
""" + methods + r"""
int main() {
    // A normal Survival map starts only when its button/panic requests it.
    director.setup=0;
    players[3].connected=true;
    players[3].bot=true;
    for(int i=0;i<4;++i){players[i].music=&playerMusic[i];players[i].userId=100+i;}
    CDirectorSurvivalMode map;
    map.OnGameplayStart();
    assert(map.m_nState==SURVIVAL_STATE_IDLE && events.count==0);
    map.StartSurvivalPanicEvent();
    assert(map.m_nState==SURVIVAL_STATE_ACTIVE && map.m_bRoundStarted);
    assert(map.m_RoundTimer.HasStarted() && map.m_MobSpawnTimer.IsElapsed());
    assert(rules.start==100 && rules.end==0 && director.starts==1);
    assert(events.count==1 && strcmp(events.fired[0],"survival_round_start")==0);
    assert(zombies.restart==0 && zombies.finaleStarts==1 && map.m_nDebugMobsSpawned==0 && director.scripts==1);
    assert(map.ShouldAllowSpecialSpawnsNonVirtual());
    map.m_bInLull=true;
    assert(map.ShouldAllowSpecialSpawnsNonVirtual());
    for(int stage=1;stage<=32;++stage){map.m_nTankStage=stage;assert(map.GetTankLimit()==2);}
    for(int limit=3;limit<=8;++limit){map.m_nCurrentSpecialLimit=limit;assert(map.GetMaxPlayerZombies()==limit);}
    for(int value:rules.kills)assert(value==0);
    map.StartSurvivalPanicEvent();
    assert(events.count==1 && director.starts==1);

    // A scripted setup reaches ACTIVE only after its real countdown expiry.
    director.setup=3;
    gpGlobals->curtime=200;
    CDirectorSurvivalMode timed;
    assert(!timed.ShouldAllowSpecialSpawnsNonVirtual() && timed.GetTankLimit()==0 && timed.GetMaxPlayerZombies()==0);
    timed.OnGameplayStart();
    assert(timed.m_nState==SURVIVAL_STATE_SETUP && timed.m_SetupTimer.HasStarted());
    gpGlobals->curtime=201.8f;
    timed.UpdateSetup();
    assert(timed.m_nState==SURVIVAL_STATE_SETUP && events.count==1);
    gpGlobals->curtime=203.1f;
    timed.UpdateSetup();
    assert(timed.m_nState==SURVIVAL_STATE_ACTIVE && timed.m_bRoundStarted);
    assert(events.count==2 && director.starts==2);
    assert(timed.m_RoundTimer.HasStarted() && timed.m_flRoundStartTime==0 && rules.start==0 && timed.GetRoundTime()==0);
    float waveDeadline=timed.m_TankStageTimer.deadline;
    timed.UpdateSetup();
    assert(events.count==2);
    gpGlobals->curtime=205;
    timed.StartSurvivalPanicEvent();
    assert(rules.start==205 && timed.m_flRoundStartTime==205 && timed.GetRoundTime()==0);
    assert(events.count==2 && director.starts==2 && director.scripts==2 && timed.m_TankStageTimer.deadline==waveDeadline);
    gpGlobals->curtime=206;
    timed.StartSurvivalPanicEvent();
    assert(rules.start==205 && timed.GetRoundTime()==1 && events.count==2);

    // A map trigger during setup advances immediately, but exactly once.
    gpGlobals->curtime=300;
    CDirectorSurvivalMode forced;
    forced.OnGameplayStart();
    forced.StartSurvivalPanicEvent();
    assert(forced.m_nState==SURVIVAL_STATE_ACTIVE && events.count==3);
    forced.UpdateSetup();
    assert(events.count==3);

    // EndSurvivalRound (production) captures the time and records and
    // schedules the genuine deferred result/restart, without an invented
    // manual ENDING state.
    gpGlobals->curtime=304.25f;
    forced.EndSurvivalRound();
    assert(forced.m_nState==SURVIVAL_STATE_ENDING && rules.end==304.25f);
    assert(forced.m_flLastRoundTime>4.0f && forced.m_flLastRoundTime<4.5f);
    assert(forced.m_flBestTime==forced.m_flLastRoundTime);
    assert(rules.m_flTeamBestRoundTime==forced.m_flBestTime);
    assert(forced.m_nScenarioExitReason==RESTART_SURVIVAL_ROUND1);
    assert(records==3 && events.startCount==3 && events.recordCount==3 && events.count==6);
    assert(director.ended==1);
    for(int i=0;i<3;++i)assert(players[i].record==forced.m_flLastRoundTime);
    assert(players[3].record==0);
    for(int i=0;i<3;++i){
        assert(events.recordedUserIds[i]==100+i);
        assert(events.recordedTimes[i]==4250);
        assert(strcmp(events.recordedMaps[i],"c1m1")==0);
    }
    for(int i=0;i<4;++i)assert(playerMusic[i].gameover==1);
    forced.EndSurvivalRound();
    assert(records==3 && director.ended==1 && events.count==6);
    gpGlobals->curtime=304.5f;forced.UpdateEnding();
    assert(forced.visible==0 && forced.restarts==0);
    gpGlobals->curtime=305.3f;forced.UpdateEnding();
    assert(forced.visible==1 && forced.restarts==0);
    forced.UpdateEnding();assert(forced.visible==1);
    gpGlobals->curtime=319.3f;forced.UpdateEnding();
    assert(forced.restarts==1);
    forced.UpdateEnding();assert(forced.restarts==1);
    puts("PASS: production Survival setup/panic/start, record/event/end, delayed results/restart transitions");
}
"""

with tempfile.TemporaryDirectory(prefix="survival_state_") as directory:
    cpp = Path(directory) / "survival.cpp"
    exe = Path(directory) / "survival.exe"
    cpp.write_text(program, encoding="utf-8")
    subprocess.run(["clang++", "-std=c++17", "-O0", str(cpp), "-o", str(exe)], check=True)
    subprocess.run([str(exe)], check=True)
