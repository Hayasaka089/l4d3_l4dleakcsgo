"""Execute the current Versus Director's real OnRoundStart/OnRoundComplete.

Deterministic engine and GameRules doubles check two half-rounds, persistent
score accumulation, tiebreak gating, HUD dismissal and finale restart delay.
This fixture does not attest live human/bot handoff or a completed game.
"""
from pathlib import Path
import subprocess
import tempfile

ROOT = Path(__file__).resolve().parents[2]
source = (ROOT / "game/server/terror/Director/DirectorVersusMode.cpp").read_text(
    encoding="utf-8"
)


def method(name, signature):
    start = source.index(f"void CDirectorVersusMode::{name}({signature})")
    opening = source.index("{", start)
    cursor, depth = opening + 1, 1
    while depth:
        if source[cursor] == "{":
            depth += 1
        elif source[cursor] == "}":
            depth -= 1
        cursor += 1
    return source[start:cursor]


program = r"""
#include <assert.h>
#include <stdio.h>
#include <string.h>
#define ARRAYSIZE(x) (sizeof(x)/sizeof((x)[0]))
enum {TEAM_SURVIVOR=2,TEAM_ZOMBIE=3,RESTART_VERSUS_SOMETHING1=6};
struct Timer {void Invalidate(){++invalidations;}int invalidations=0;};
struct ConVar {float value;float GetFloat()const{return value;}};
ConVar versus_round_restarttimer{15},versus_round_restarttimer_finale{10};
struct Globals {int maxClients=2;} globals,*gpGlobals=&globals;
struct CTerrorPlayer {
    bool bot=false;
    bool connected=true;
    int hidden=0,resultsHidden=0;
    bool IsBot() const{return bot;}
    bool IsConnected() const{return connected;}
    const void* edict() const{return this;}
    int entindex() const{return 1;}
    void ShowViewPortPanel(const char* name,bool visible){
        assert(!visible);
        if(!strcmp(name,"fullscreen_vs_scoreboard"))++hidden;
        if(!strcmp(name,"fullscreen_vs_results"))++resultsHidden;
    }
} people[2];
CTerrorPlayer* UTIL_PlayerByIndex(int index){return &people[index-1];}
CTerrorPlayer* ToTerrorPlayer(CTerrorPlayer* player){return player;}
struct TeamArray {
    int data[2]{};
    void Set(int index,int value){assert(index>=0&&index<2);data[index]=value;}
    int operator[](int index)const{return data[index];}
};
struct ScoreArray {
    int data[2]{};
    void Set(int index,int value){assert(index>=0&&index<2);data[index]=value;}
};
struct Distances {
    int data[8]{};
    void Set(int index,int value){assert(index>=0&&index<8);data[index]=value;}
};
struct Rules {
    bool secondHalf=false,flipped=false;
    int roundNumber=0;
    int current[2]{},campaign[2]{};
    TeamArray m_iVersusSurvivalMultiplier,m_iVersusDefibsUsed;
    ScoreArray m_iSurvivorScore;
    Distances m_iVersusDistancePerSurvivor,m_iVersusSurvivorDeathDistance;
    int finalizations=0,lastEscaped=-1,tieBreaks=0,chapterUpdates=0;
    int setCampaigns=0,terminations=0,reason=-1;
    float restartDelay=-1;
    bool IsInSecondHalfOfRound()const{return secondHalf;}
    bool AreTeamsFlipped()const{return flipped;}
    int GetRoundNumber()const{return roundNumber;}
    int GetVersusSurvivalMultiplier(int team)const{return m_iVersusSurvivalMultiplier[team-2];}
    int GetVersusDefibsUsed(int team)const{return m_iVersusDefibsUsed[team-2];}
    int GetTeamScore(int team,bool isCampaign)const{
        return isCampaign?campaign[team-1]:current[team-1];
    }
    void FinalizeVersusScore(bool escaped){++finalizations;lastEscaped=escaped;}
    void RunVersusTieBreaker(){++tieBreaks;}
    void UpdateChapterScores(){++chapterUpdates;}
    void SetCampaignScores(int first,int second){
        ++setCampaigns;campaign[0]=first;campaign[1]=second;
    }
    void TerminateRound(float delay,int why){
        ++terminations;restartDelay=delay;reason=why;
    }
} rules;
Rules* TerrorGameRules(){return &rules;}
class CDirectorVersusMode {
public:
    bool m_bRoundFinished=true,m_bBossSpawned=true,m_bSecondRound=false,finale=false;
    float m_flTankFlowDistance=10,m_flWitchFlowDistance=12;
    int m_nRoundNumber=0,m_nScoringTeam=0,m_nCampaignScore[2]{};
    int scoreWindows=0;
    Timer m_RoundTimer;
    void OnRoundStart();
    void OnRoundComplete(bool escaped);
    bool InFinaleMap()const{return finale;}
    void ShowRoundScoreboard(){++scoreWindows;}
};
""" + method("OnRoundStart", " void ") + "\n" + method("OnRoundComplete", " bool escaped ") + r"""
int main(){
    people[1].bot=true;
    CDirectorVersusMode mode;
    rules.campaign[0]=100;rules.campaign[1]=200;
    rules.m_iVersusDefibsUsed.Set(0,7);
    mode.OnRoundStart();
    assert(!mode.m_bRoundFinished&&!mode.m_bBossSpawned);
    assert(mode.m_nCampaignScore[0]==100&&mode.m_nCampaignScore[1]==200);
    assert(mode.m_nScoringTeam==TEAM_SURVIVOR);
    assert(people[0].hidden==1&&people[0].resultsHidden==1);
    assert(people[1].hidden==0);
    assert(rules.m_iVersusDefibsUsed[0]==0);
    for(int i=0;i<4;++i)assert(rules.m_iVersusSurvivorDeathDistance.data[i]==-1);
    rules.current[0]=300;
    mode.OnRoundComplete(false);
    assert(mode.m_bRoundFinished&&rules.finalizations==1&&!rules.lastEscaped);
    assert(rules.campaign[0]==400&&rules.campaign[1]==200);
    assert(rules.chapterUpdates==1&&rules.setCampaigns==1);
    assert(rules.restartDelay==15&&rules.reason==RESTART_VERSUS_SOMETHING1);
    assert(mode.scoreWindows==1&&rules.tieBreaks==0);
    mode.OnRoundComplete(true);
    assert(rules.finalizations==1&&mode.scoreWindows==1);

    // The opposite persistent team scores its second half. The completed
    // first-half campaign scores must survive OnRoundStart.
    rules.secondHalf=true;rules.flipped=true;
    mode.OnRoundStart();
    assert(mode.m_bSecondRound&&mode.m_nScoringTeam==TEAM_ZOMBIE);
    assert(mode.m_nCampaignScore[0]==400&&mode.m_nCampaignScore[1]==200);
    for(int i=4;i<8;++i)assert(rules.m_iVersusSurvivorDeathDistance.data[i]==-1);
    rules.current[0]=0;rules.current[1]=350;
    rules.m_iVersusSurvivalMultiplier.Set(0,4);
    rules.m_iVersusSurvivalMultiplier.Set(1,4);
    rules.m_iVersusDefibsUsed.Set(0,1);
    rules.m_iVersusDefibsUsed.Set(1,1);
    mode.OnRoundComplete(true);
    assert(rules.finalizations==2&&rules.lastEscaped);
    assert(rules.tieBreaks==1);
    assert(rules.campaign[0]==400&&rules.campaign[1]==550);
    assert(rules.setCampaigns==2&&rules.chapterUpdates==2&&mode.scoreWindows==2);
    mode.OnRoundComplete(true);
    assert(rules.finalizations==2&&rules.tieBreaks==1);

    // Finale uses a 10-second result window. Different defib usage
    // suppresses the survival-multiplier tiebreak branch.
    rules.campaign[0]=400;rules.campaign[1]=550;
    mode.finale=true;
    mode.OnRoundStart();
    rules.current[0]=60;rules.current[1]=0;
    rules.m_iVersusSurvivalMultiplier.Set(0,4);
    rules.m_iVersusSurvivalMultiplier.Set(1,4);
    rules.m_iVersusDefibsUsed.Set(0,2);
    rules.m_iVersusDefibsUsed.Set(1,1);
    mode.OnRoundComplete(false);
    assert(rules.tieBreaks==1&&rules.finalizations==3);
    assert(rules.campaign[0]==460&&rules.campaign[1]==550);
    assert(rules.restartDelay==10&&rules.terminations==3);
    puts("PASS: actual Versus first/second-half scores, HUD dismissal, tiebreak and finale result window");
}
"""

with tempfile.TemporaryDirectory(prefix="versus_round_") as directory:
    cpp = Path(directory) / "round.cpp"
    exe = Path(directory) / "round.exe"
    cpp.write_text(program, encoding="utf-8")
    subprocess.run(["clang++", "-std=c++17", str(cpp), "-o", str(exe)], check=True)
    subprocess.run([str(exe)], check=True)
