"""Execute retail-aligned Scavenge OnRoundEnd in isolated C++ match states.

Uses the actual DirectorScavengeMode.cpp method. Synthetic teams, clocks,
events and players are injected for deterministic first/second-half, tie
and winning-match decisions. This cannot substitute for a rendered game.
"""
from pathlib import Path
import subprocess
import tempfile

ROOT = Path(__file__).resolve().parents[2]
source = (ROOT / "game/server/terror/Director/DirectorScavengeMode.cpp").read_text(
    encoding="utf-8"
)
start = source.index("void CDirectorScavengeMode::OnRoundEnd()")
opening = source.index("{", start)
cursor, depth = opening + 1, 1
while depth:
    if source[cursor] == "{":
        depth += 1
    elif source[cursor] == "}":
        depth -= 1
    cursor += 1
production = source[start:cursor]

cpp = r"""
#include <assert.h>
#include <stdio.h>
#include <string.h>
#define MAX(a,b) ((a)>(b)?(a):(b))
enum {TEAM_SURVIVOR=2, RESTART_SCAVENGE_ROUND=10,
      RESTART_SCAVENGE_ROUND_TIE=11,RESTART_SCAVENGE_MATCH_FINISHED=12};
enum {FL_FROZEN=1,FL_GODMODE=2,FL_UNBLOCKABLE_BY_PLAYER=4,
      HIDEHUD_WEAPONSELECTION=8,HIDEHUD_HEALTH=16,
      HIDEHUD_MISCSTATUS=32,HIDEHUD_CROSSHAIR=64};
const int vec3_origin=0;
struct ConVar {
    float value;
    float GetFloat() const {return value;}
};
ConVar scavenge_round_restart_delay{10},scavenge_round_restart_delay_tied{15};
ConVar scavenge_match_finished_delay{5};
struct Globals {int maxClients=2;} globals,*gpGlobals=&globals;
struct FloatPair {
    float values[2]{};
    void Set(int index,float value){assert(index>=0&&index<2);values[index]=value;}
    float operator[](int index) const{return values[index];}
};
struct Rules {
    int score[2]{};
    int match[2]{};
    bool secondHalf=false;
    int roundNumber=0,roundLimit=3;
    float roundDuration=25, remainingAccum=1, hudTime=-1;
    FloatPair m_flTeamRoundTime;
    int winningTeam=-10,terminations=0,reason=-1;
    float delay=-1;
    int GetScavengeRoundHalfScore(int index) const{return score[index];}
    float GetRoundDuration(int team) const{assert(team==TEAM_SURVIVOR);return roundDuration;}
    float GetRemainingAccumulatedTime() const{return remainingAccum;}
    void SetScavengeTimeRemaining(float value){hudTime=value;}
    bool IsInSecondHalfOfRound() const{return secondHalf;}
    void IncrementScavengeMatchScore(int index){++match[index];}
    void SetWinningTeamNumber(int value){winningTeam=value;}
    int GetRoundLimit() const{return roundLimit;}
    int GetScavengeMatchScore(int index) const{return match[index];}
    int GetRoundNumber() const{return roundNumber;}
    void TerminateRound(float wait,int why){
        ++terminations;delay=wait;reason=why;
    }
} rules;
Rules* TerrorGameRules(){return &rules;}
struct CTerrorPlayer {
    bool connected=true;
    int flags=0,velocity=1;
    struct {int m_iHideHUD=0;} m_Local;
    bool IsConnected() const{return connected;}
    void AddFlag(int flag){flags|=flag;}
    void SetAbsVelocity(int value){velocity=value;}
} players[2];
CTerrorPlayer* UTIL_PlayerByIndex(int index){return &players[index-1];}
CTerrorPlayer* ToTerrorPlayer(CTerrorPlayer* player){return player;}
struct Timer {bool active=true;void Invalidate(){active=false;}};
char notification[80]{},music[80]{};
int notificationCount=0,musicCount=0;
void NotifyScavenge(const char* name){
    ++notificationCount;
    strcpy_s(notification,sizeof(notification),name);
}
void PlayScavengeMusic(const char* name){
    ++musicCount;
    strcpy_s(music,sizeof(music),name);
}
class CDirectorScavengeMode {
public:
    bool m_bRoundActive=true,m_bRoundFinished=false,m_bOvertime=false;
    bool m_bHadOvertime=false,m_bMatchFinished=false;
    int m_nGasCansCollected=0,m_nScoringTeam=0;
    float m_flLastScoreTime=0,remaining=10;
    Timer m_PrepareTimer;
    int hideCountdown=0,showScoreboard=0;
    float GetRoundTimeRemaining() const{return remaining;}
    float GetScavengeRoundInitialTime() const{return 90;}
    void ShowReadyCountdown(bool show){if(!show)++hideCountdown;}
    void ShowRoundScoreboard(bool show){if(show)++showScoreboard;}
    void OnRoundEnd();
};
""" + production + r"""
int main(){
    // Halftime only publishes the halftime event; no winner decided.
    CDirectorScavengeMode first;
    first.m_nGasCansCollected=2;
    first.m_flLastScoreTime=22;
    rules.score[0]=2;
    first.OnRoundEnd();
    assert(first.m_bRoundFinished&&!first.m_bRoundActive);
    assert(rules.m_flTeamRoundTime[0]==22);
    assert(!strcmp(notification,"scavenge_round_halftime"));
    assert(rules.match[0]==0&&rules.match[1]==0);
    assert(rules.reason==RESTART_SCAVENGE_ROUND&&rules.delay==10);
    assert(first.showScoreboard==1&&first.hideCountdown==1);
    for(int i=0;i<2;++i){
        assert(players[i].flags==(FL_FROZEN|FL_GODMODE|FL_UNBLOCKABLE_BY_PLAYER));
        assert(players[i].velocity==0&&players[i].m_Local.m_iHideHUD==120);
    }
    first.OnRoundEnd();
    assert(notificationCount==1 && rules.terminations==1);

    // Second half: most cans wins and match remains live after round one.
    rules=Rules{};
    rules.secondHalf=true;rules.score[0]=2;rules.score[1]=3;
    rules.m_flTeamRoundTime.Set(0,22);
    CDirectorScavengeMode second;
    second.m_nScoringTeam=1;
    second.m_nGasCansCollected=3;
    second.m_flLastScoreTime=28;
    second.OnRoundEnd();
    assert(rules.match[1]==1 && rules.match[0]==0);
    assert(rules.winningTeam==2);
    assert(!second.m_bMatchFinished);
    assert(!strcmp(notification,"scavenge_round_finished"));
    assert(rules.reason==RESTART_SCAVENGE_ROUND);

    // Equal nonzero can scores break ties by *faster* pour time.
    rules=Rules{};
    rules.secondHalf=true;rules.score[0]=3;rules.score[1]=3;
    rules.m_flTeamRoundTime.Set(0,30);
    CDirectorScavengeMode scoredTie;
    scoredTie.m_nScoringTeam=1;
    scoredTie.m_nGasCansCollected=3;
    scoredTie.m_flLastScoreTime=20;
    scoredTie.OnRoundEnd();
    assert(rules.winningTeam==2&&rules.match[1]==1);
    assert(rules.reason==RESTART_SCAVENGE_ROUND_TIE&&rules.delay==15);

    // Zero-can equal scores break ties by *longer* survival duration.
    rules=Rules{};
    rules.secondHalf=true;rules.score[0]=0;rules.score[1]=0;
    rules.roundDuration=42;rules.m_flTeamRoundTime.Set(0,29);
    CDirectorScavengeMode survivedTie;
    survivedTie.m_nScoringTeam=1;
    survivedTie.OnRoundEnd();
    assert(rules.m_flTeamRoundTime[1]==42);
    assert(rules.winningTeam==2&&rules.match[1]==1);
    assert(rules.reason==RESTART_SCAVENGE_ROUND_TIE);

    // Second round decisive score reaches best-of-three match completion.
    rules=Rules{};
    rules.secondHalf=true;rules.roundNumber=1;
    rules.score[0]=4;rules.match[0]=1;
    CDirectorScavengeMode final;
    final.m_nScoringTeam=0;
    final.m_nGasCansCollected=4;
    final.m_flLastScoreTime=15;
    final.OnRoundEnd();
    assert(rules.match[0]==2&&final.m_bMatchFinished);
    assert(!strcmp(notification,"scavenge_match_finished"));
    assert(rules.reason==RESTART_SCAVENGE_MATCH_FINISHED&&rules.delay==5);
    final.OnRoundEnd();
    assert(rules.match[0]==2&&rules.terminations==1);
    puts("PASS: production Scavenge halves, cans, freeze, tie, match win and idempotent round end");
}
"""

with tempfile.TemporaryDirectory(prefix="scavenge_match_") as directory:
    code = Path(directory) / "match.cpp"
    executable = Path(directory) / "match.exe"
    code.write_text(cpp, encoding="utf-8")
    subprocess.run(["clang++", "-std=c++17", str(code), "-o", str(executable)], check=True)
    subprocess.run([str(executable)], check=True)
