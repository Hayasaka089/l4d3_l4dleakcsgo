"""Run actual Director defeat and fade branches with deterministic engine sinks."""
from pathlib import Path
import subprocess
import tempfile

ROOT = Path(__file__).resolve().parents[2]
source = (ROOT / 'game/server/terror/Director.cpp').read_text(encoding='utf-8')


def block(start):
    opening = source.index('{', start)
    depth, end = 1, opening + 1
    while depth:
        depth += (source[end] == '{') - (source[end] == '}')
        end += 1
    return source[start:end]


lost = block(source.index('void CDirector::OnMissionLost('))
competitive_finished = block(source.index('bool CDirector::HasFinishedCompetitiveRound('))
update = source.index('void CDirector::UpdateScenarioState(')
fade = block(source.index('if ( m_bMissionLost )', update))
death_start = source.index('if ( TerrorGameRules() && ( TerrorGameRules()->IsCoopMode() || TerrorGameRules()->IsRealismMode() ) &&', source.index('else if ( FStrEq( eventName, "player_death" ) )'))
death_route = source[death_start:source.index('OnMissionLost();', death_start)+len('OnMissionLost();')]
rules_source = (ROOT / 'game/shared/terror/TerrorGameRules.cpp').read_text(encoding='utf-8')
rules_anchor = 'if ( ( IsCoopMode() || IsRealismMode() ) && AreAllSurvivorsIncapacitatedOrDead() )'
rules_begin = rules_source.index(rules_anchor)
rules_end = rules_source.index('\n\t}', rules_begin)+3
rules_route = rules_source[rules_begin:rules_end]
director_header = (ROOT / 'game/server/terror/Director.h').read_text(encoding='utf-8')
population_begin = director_header.index('bool CanMaintainPopulation() const')
population = director_header[population_begin:director_header.index('\n\t}',population_begin)+3]
cpp = r'''
#include <assert.h>
#include <string.h>
#include <stdio.h>
bool disabled=false;
struct ConVarRef { ConVarRef(const char*){} bool GetBool(){return disabled;} };
struct Debug { bool GetBool(){return false;} } director_debug;
void DevMsg(const char*){}
struct Globals { int maxClients=2; float curtime=0; } globals,*gpGlobals=&globals;
struct Timer { float deadline=-1; void Start(float d){deadline=globals.curtime+d;} void Invalidate(){deadline=-1;} bool HasStarted(){return deadline>=0;} bool IsElapsed(){return globals.curtime>=deadline;} };
enum { TEAM_SURVIVOR=2, FFADE_OUT=1, FFADE_STAYOUT=2, FFADE_PURGE=4 };
struct color32 { unsigned char r,g,b,a; };
struct CBaseMusic { bool m_bMissionLost=false; int plays=0; void StopPlaying(const char*,float,bool){} void OnGameOver(){} void PlayEvent(const char*){++plays;} };
struct CTerrorPlayer { bool survivor=false; int lost=0,fades=0; CBaseMusic music; bool IsSurvivor(){return survivor;} int GetTeamNumber(){return survivor?TEAM_SURVIVOR:3;} void OnMissionLost(){++lost;} CBaseMusic* GetMusicEntity(){return &music;} } players[2];
CTerrorPlayer* UTIL_PlayerByIndex(int i){return &players[i-1];}
CTerrorPlayer* ToTerrorPlayer(CTerrorPlayer* p){return p;}
void UTIL_ScreenFade(CTerrorPlayer* p,color32 c,float duration,float hold,int flags){assert(c.r==0&&c.g==0&&c.b==0&&c.a==255); assert(duration==3&&hold==99&&flags==7); ++p->fades;}
struct Rules { int mode=0,restarts=0; bool m_bResetSurvivorInventory=false,allDown=true,escaped=false; bool AreAllSurvivorsIncapacitatedOrDead(){return allDown;} bool IsCoopMode()const{return mode==0;} bool IsRealismMode()const{return mode==1;} bool IsVersusMode()const{return mode==2;} bool IsScavengeMode()const{return mode==3;} bool IsSurvivalMode()const{return mode==4;} bool IsFinaleEscapeCommitted()const{return escaped;} void TerminateRound(float d,int r){assert(d==6&&r==0);++restarts;} void DetectLoss(); } rules;
using CTerrorGameRules = Rules;
Rules* TerrorGameRules(){return &rules;}
struct IGameEvent {} event;
struct Events { int fired=0; IGameEvent* CreateEvent(const char* name){assert(!strcmp(name,"mission_lost"));return &event;} void FireEvent(IGameEvent*){++fired;} } events,*gameeventmanager=&events;
struct Mode { int endings=0; bool complete=false; bool IsRoundComplete()const{return complete;} void EndSurvivalRound(){++endings;} void OnRoundComplete(){++endings;} void OnRoundEnd(){++endings;} void OnFinaleLost(){++endings;} } survival,versus,scavenge,script;
struct CDirector {
 bool m_bMissionLost=false,m_bScreenFadeTriggered=false,m_bEnabled=true,m_bScenarioEnding=false;
 Mode *m_pSurvivalMode=&survival,*m_pVersusMode=&versus,*m_pScavengeMode=&scavenge,*m_pScriptedEventManager=&script;
 Timer m_MobSpawnTimer,m_BossScheduleTimer,m_WitchScheduleTimer,m_MissionLostFadeTimer;
 void ClearRoundSupportSurvivors(){} void InvalidateSpecialSpawnTimer(){}
 void OnMissionLost(); void FadeOnly(); void DetectPlayerDeath(); bool HasFinishedCompetitiveRound()const;
''' + population + r'''
} *TheDirector;
''' + lost + '\n' + competitive_finished + '\nvoid CDirector::FadeOnly(){\n' + fade + r'''
}
void CDirector::DetectPlayerDeath(){
''' + death_route + r'''
}
void Rules::DetectLoss(){
''' + rules_route + r'''
}
int main(){
 CDirector d;
 TheDirector=&d;
 players[0].survivor=true;
 disabled=true; d.OnMissionLost(); assert(!d.m_bMissionLost&&events.fired==0);
 disabled=false;
 rules.escaped=true; d.OnMissionLost(); assert(!d.m_bMissionLost&&events.fired==0&&script.endings==0);
 rules.escaped=false; d.m_bScenarioEnding=true; d.OnMissionLost(); assert(!d.m_bMissionLost&&events.fired==0&&script.endings==0);
 d.m_bScenarioEnding=false;
 for(int mode=0;mode<=4;++mode){
     rules.mode=mode;
     for(int mask=0;mask<4;++mask){
         versus.complete=(mask&1)!=0; scavenge.complete=(mask&2)!=0;
         const bool expected=(mode==2&&versus.complete)||(mode==3&&scavenge.complete);
         assert(d.HasFinishedCompetitiveRound()==expected);
         assert(d.CanMaintainPopulation()!=expected);
     }
 }
 versus.complete=scavenge.complete=false;
 for(int mode=2;mode<=4;++mode){rules.mode=mode;d.OnMissionLost();assert(!d.m_bMissionLost&&events.fired==0&&rules.restarts==0);}
 assert(survival.endings==1&&versus.endings==1&&scavenge.endings==1);
 int scriptEnds=script.endings;
 rules.mode=2;versus.complete=true;d.OnMissionLost();assert(versus.endings==1&&script.endings==scriptEnds);
 rules.mode=3;scavenge.complete=true;d.OnMissionLost();assert(scavenge.endings==1&&script.endings==scriptEnds);
 versus.complete=scavenge.complete=false;
 rules.mode=0; players[0].survivor=false;d.OnMissionLost();assert(!d.m_bMissionLost&&events.fired==0);
 players[0].survivor=true; rules.allDown=false;d.DetectPlayerDeath();rules.DetectLoss();assert(events.fired==0);
 rules.allDown=true;d.DetectPlayerDeath();rules.DetectLoss();d.DetectPlayerDeath();d.OnMissionLost();
 assert(d.m_bMissionLost&&events.fired==1&&rules.restarts==1&&rules.m_bResetSurvivorInventory);
 assert(players[0].lost==1&&players[1].lost==1&&players[0].music.plays==1);
 globals.curtime=2.99f; d.FadeOnly(); assert(players[0].fades==0);
 globals.curtime=3;d.FadeOnly();d.FadeOnly();assert(players[0].fades==1&&players[1].fades==0);
 CDirector realism;rules.mode=1;realism.OnMissionLost();assert(events.fired==2&&rules.restarts==2);
 puts("PASS: campaign defeat publishes one event, one restart, one delayed fade; committed escape and scenario end suppress defeat; 20 mode/population combinations");
}
'''
with tempfile.TemporaryDirectory(prefix='campaign_defeat_') as directory:
    path = Path(directory) / 'test.cpp'
    exe = path.with_suffix('.exe')
    path.write_text(cpp, encoding='utf-8')
    subprocess.run(['clang++', '-std=c++17', str(path), '-o', str(exe)], check=True)
    subprocess.run([str(exe)], check=True)
