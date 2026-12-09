"""Compile production finale methods with small deterministic SDK stand-ins."""
from pathlib import Path
import re
import subprocess
import tempfile

ROOT = Path(__file__).resolve().parents[2]
DIR = ROOT / "game/server/terror/Director"
source = (DIR / "DirectorScriptedEventManager.cpp").read_text(encoding="latin1")
challenge = (DIR / "DirectorChallengeMode.cpp").read_text(encoding="latin1")
defs = (ROOT / "game/shared/terror/TerrorSharedDefs.h").read_text(encoding="latin1")


def function(text, name):
    start = re.search(r"^.*\b" + re.escape(name) + r"\([^\n]*\)\s*\{", text, re.M)
    if not start:
        raise ValueError(name)
    pos = text.index("{", start.start())
    depth = 1
    end = pos + 1
    while depth:
        depth += (text[end] == "{") - (text[end] == "}")
        end += 1
    return text[start.start():end] + "\n"


enums = "\n".join(re.search(r"enum " + name + r"\s*\{[^}]+\};", defs).group()
                  for name in ("FinaleStageType", "ScriptedEventStage", "FinaleType_t", "PanicEventStage"))
prefix = r"""
#include <cassert>
#include <cstdio>
#include <cstring>
#include <algorithm>
#include <map>
#include <string>
#include <vector>
#define ARRAYSIZE(a) (int(sizeof(a)/sizeof((a)[0])))
#define MAX(a,b) std::max(a,b)
#define Q_snprintf std::snprintf
void Q_strncpy(char* dst,const char* src,size_t n){ std::snprintf(dst,n,"%s",src); }
void Warning(const char*,...){}
void DevMsg(const char*,...){}
int RandomInt(int lo,int hi){return lo;}
float RandomFloat(float lo,float hi){return lo;}
struct Globals{float curtime=100;int maxClients=0;} globals,*gpGlobals=&globals;
struct Timer{
 float end=-1;
 void Start(float seconds=0){end=globals.curtime+seconds;}
 void Invalidate(){end=-1;}
 bool HasStarted()const{return end>=0;}
 bool IsElapsed()const{return !HasStarted()||globals.curtime>=end;}
};
struct ConVar{float v;bool GetBool(){return v!=0;}int GetInt(){return int(v);}float GetFloat(){return v;}};
ConVar director_debug{0},director_finale_panic_waves{2},director_custom_finale_tank_spacing{10};
struct Vector{float x=0,y=0,z=0;}; Vector vec3_origin;
struct QAngle{QAngle(float,float,float){}};
struct CTerrorPlayer{};
constexpr int ZOMBIE_CLASS_TANK=8;
struct Zombie{
 int configured=0,cleared=0,attempts=0,spawned=0,positions=0;
 bool placement=true,spawn=true;
 void ClearScriptedSpawnDirections(){++cleared;}
 void ConfigureScriptedSpawnDirections(){++configured;}
 void AddToPositionalSpawnSet(bool,Vector,float){++positions;}
 bool GetRandomPZSpawnPosition(int,int,void*,Vector*){++attempts;return placement;}
 CTerrorPlayer* SpawnTank(Vector,QAngle){static CTerrorPlayer tank;if(!spawn)return nullptr;++spawned;return &tank;}
} zombie,*TheZombieManager=&zombie;
void StopTankMusic(){}
using HSCRIPT=void*;
struct ScriptVariant_t{};
constexpr int SCRIPT_DONE=0;
struct CDirectorChallengeMode{
 bool m_bScriptActive=false;
 HSCRIPT m_hScript=(void*)1;
 int m_nSpawnSetRule=0;
 bool IsScriptActive(){return m_bScriptActive;}
 bool GetNextStage(int&,int&);
} challenge;
struct VM{
 bool fail=false,shutdown=false;
 int released=0;
 int ExecuteFunction(HSCRIPT,void*,int,ScriptVariant_t*,HSCRIPT,bool){
   if(shutdown){challenge.m_hScript=nullptr;challenge.m_bScriptActive=false;}
   return fail?1:SCRIPT_DONE;
 }
 void ReleaseValue(ScriptVariant_t&){++released;}
 void ReleaseScript(HSCRIPT){++released;}
 void ReleaseFunction(HSCRIPT){++released;}
} vm,*g_pScriptVM=&vm;
HSCRIPT LookupTerrorScriptFunction(VM*,const char*,HSCRIPT,bool){return (void*)2;}
HSCRIPT ReferenceTerrorScriptScope(VM*,HSCRIPT h){return h;}
struct Music{std::string last;void BroadcastMusicEvent(const char*s){last=s;}};
struct Director{
 std::map<std::string,int> ints;
 std::map<std::string,std::string> strings;
 std::vector<int> stageCalls;
 std::string local;
 int finished=0,randomized=0,ended=0,tanks=0,tankEvents=0;
 Music music;
 int GetScriptValue(const char*k,int d){auto i=ints.find(k);return i==ints.end()?d:i->second;}
 float GetScriptValue(const char*k,float d){auto i=ints.find(k);return i==ints.end()?d:float(i->second);}
 const char* GetScriptValue(const char*k,const char*d){auto i=strings.find(k);return i==strings.end()?d:i->second.c_str();}
 Vector GetScriptValue(const char*,Vector d){return d;}
 CDirectorChallengeMode* GetChallengeMode(){return &challenge;}
 void OnCustomPanicStageFinished(){++finished;}
 void RandomizeSpecialSpawnTimers(){++randomized;}
 void CallFinaleStageScript(int s){stageCalls.push_back(s);}
 bool CallFinaleStageChangeScript(int,int){return false;}
 Music* GetMusicBanks(){return &music;}
 void BeginLocalScript(const char*s){local=s;}
 void EndLocalScript(){local.clear();++ended;}
 bool HasSurvivorLeftSafeArea(){return true;}
 int GetTankCount(){return tanks;}
 void OnTankSpawned(){++tankEvents;}
} director,*TheDirector=&director;
struct CDirectorScriptedEventManager{
 FinaleType_t m_eFinaleType=FINALETYPE_CUSTOM;
 FinaleStageType m_eFinaleStage=FINALE_IDLE;
 int m_nCustomStageIndex=0,m_nCustomStageCount=0,m_nStageValue=0,m_nCustomScriptedCounter=0,m_nTanksSpawned=0;
 char m_cCustomPrefix=0;
 bool m_bDelayStage=false,m_bTankPending=false,m_bFinaleWon=false;
 int m_nClearCommonCount=0,m_nClearSpecialCount=0,panicWaves=0,escapeCalls=0;
 float holdout=0;
 Timer m_FinaleStartTime,m_StageDelayTimer,m_ClearNWaitTimer,m_ClearTimer,m_ScriptedStageTimer,m_TankSpacingTimer;
 void ResetPanicEvent(){panicWaves=0;}
 void StartPanicEvent(int waves,void*){panicWaves=waves;}
 void InitScriptedEscapeStage(){++escapeCalls;}
 void SetHoldoutCooldownEndTime(float t){holdout=t;}
 void ChangeFinaleStage(FinaleStageType,const char*);
 void ChangeScriptedEventStage(int,const char*);
 int GetNextScriptedStage(bool*);
 void IncrementCustomFinaleStage();
 void InitScriptsNonVirtual();
 void AdvanceFinaleStage();
 void InitScriptedSetupStage();
 bool UpdateScriptedSetupStage();
 void InitScriptedTankStage();
 bool UpdateScriptedTankStage(int*);
 void InitScriptedDelayStage();
 bool UpdateScriptedDelayStage(int);
 void InitScriptedResultsStage();
 bool UpdateScriptedResultsStage(int);
};
"""

methods = [
    "ChangeFinaleStage", "ChangeScriptedEventStage", "GetNextScriptedStage",
    "IncrementCustomFinaleStage", "InitScriptsNonVirtual", "AdvanceFinaleStage",
    "InitScriptedSetupStage", "UpdateScriptedSetupStage", "InitScriptedTankStage",
    "UpdateScriptedTankStage", "InitScriptedDelayStage", "UpdateScriptedDelayStage",
    "InitScriptedResultsStage", "UpdateScriptedResultsStage",
]

tests = r"""
int main(){
 CDirectorScriptedEventManager m;
 director.ints={{"C_CustomFinale1",SCRIPTED_STAGE_CUSTOM_DELAY},{"C_CustomFinaleValue1",3},
 {"C_CustomFinale_StageCount",3},{"C_CustomFinale2",SCRIPTED_STAGE_CUSTOM_SCRIPTED},
 {"C_CustomFinale3",SCRIPTED_STAGE_CUSTOM_TANK},{"C_CustomFinaleValue3",2},{"MinimumStageTime",4}};
 director.strings={{"C_CustomFinaleValue2","custom_stage"},{"C_CustomFinaleMusic1","music.stage"}};
 m.IncrementCustomFinaleStage();
 assert(m.m_cCustomPrefix=='C'&&m.m_nCustomStageCount==3&&m.m_nStageValue==3);
 assert(m.m_eFinaleStage==FINALE_CUSTOM_DELAY&&director.music.last=="music.stage");
 assert(!m.UpdateScriptedDelayStage(3)&&m.holdout==103);
 globals.curtime=102;assert(!m.UpdateScriptedDelayStage(3));
 globals.curtime=103;assert(m.UpdateScriptedDelayStage(3));
 m.AdvanceFinaleStage();
 assert(m.m_eFinaleStage==FINALE_CUSTOM_SCRIPTED&&director.local=="custom_stage");
 assert(m.m_ScriptedStageTimer.end==107);
 m.AdvanceFinaleStage();
 assert(m.m_eFinaleStage==FINALE_CUSTOM_TANK&&m.m_nStageValue==2);
 int remaining=-1;
 assert(!m.UpdateScriptedTankStage(&remaining)&&remaining==2&&zombie.attempts==0);
 globals.curtime=104;zombie.placement=false;
 assert(!m.UpdateScriptedTankStage(&remaining)&&zombie.attempts==1&&m.m_nTanksSpawned==1);
 assert(!m.UpdateScriptedTankStage(&remaining)&&remaining==1);
 globals.curtime=113;assert(!m.UpdateScriptedTankStage(&remaining)&&zombie.attempts==1);
 globals.curtime=114;zombie.placement=true;
 assert(!m.UpdateScriptedTankStage(&remaining)&&zombie.spawned==1&&director.tankEvents==1);
 assert(!m.UpdateScriptedTankStage(&remaining)); // wait for acknowledgement
 director.tanks=1;assert(!m.UpdateScriptedTankStage(&remaining)&&!m.m_bTankPending);
 director.tanks=0;assert(m.UpdateScriptedTankStage(&remaining)&&remaining==0);
 m.AdvanceFinaleStage();
 assert(m.m_eFinaleStage==FINALE_ESCAPE&&m.escapeCalls==1&&director.ended==1);
 m.InitScriptedDelayStage();assert(!m.UpdateScriptedDelayStage(-1)&&!m.m_StageDelayTimer.HasStarted());
 m.InitScriptedResultsStage();assert(!m.UpdateScriptedResultsStage(0)&&m.UpdateScriptedResultsStage(0));
 m.InitScriptsNonVirtual();m.m_eFinaleType=FINALETYPE_PANICEVENT;
 m.ChangeScriptedEventStage(-1,"");
 assert(m.m_eFinaleType==FINALETYPE_NONE&&director.ended==2);
 challenge.m_bScriptActive=true;
 director.ints["ScriptedStageType"]=SCRIPTED_STAGE_CUSTOM_PANIC;
 director.ints["ScriptedStageValue"]=5;director.ints["SpawnSetRule"]=3;
 m.m_eFinaleType=FINALETYPE_CUSTOM;m.InitScriptsNonVirtual();
 m.IncrementCustomFinaleStage();
 assert(m.m_eFinaleStage==FINALE_CUSTOM_PANIC&&m.panicWaves==5);
 assert(zombie.positions==1&&zombie.configured==1&&director.randomized==1&&vm.released==3);
 vm.fail=true;bool selected=false;
 assert(m.GetNextScriptedStage(&selected)==SCRIPTED_STAGE_IDLE&&selected);
 vm.shutdown=true;
 assert(m.GetNextScriptedStage(&selected)==SCRIPTED_STAGE_CUSTOM_TANK&&!selected);
 assert(vm.released==9);
 puts("Production custom finale stages passed");
}
"""

with tempfile.TemporaryDirectory(prefix="custom_finale_", dir=ROOT/"porting/tests", ignore_cleanup_errors=True) as tmp:
    work = Path(tmp)
    # Production enum and method bodies are extracted verbatim; only external services are mocked.
    (work/"test.cpp").write_text(enums + prefix + (DIR/"finale_rules.h").read_text() +
        function(challenge, "CDirectorChallengeMode::GetNextStage") +
        "".join(function(source, "CDirectorScriptedEventManager::"+name) for name in methods) + tests)
    setup = Path("C:/Program Files/Microsoft Visual Studio/2022/Community/VC/Auxiliary/Build/vcvars64.bat")
    command = work/"check.cmd"
    command.write_text(f'@echo off\ncall "{setup}" >nul\ncl /nologo /EHsc /std:c++17 test.cpp /Fe:test.exe\nif errorlevel 1 exit /b 1\ntest.exe\n')
    subprocess.run(["cmd.exe","/d","/c",str(command)], cwd=work, check=True)
