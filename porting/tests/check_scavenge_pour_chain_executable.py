"""Execute the native port's actual Scavenge pour-to-score transaction.

The harness composes the production Director::IncrementTeamScore and
DirectorScavengeMode::OnGasCanInserted/OnTeamScoreIncremented methods with a
single mock GameRules and clock. It verifies the adjacent server updates in
the same transaction, not just individual source symbols. It does not claim
to reproduce a physical can pickup or full game presentation.
"""
from pathlib import Path
import subprocess
import tempfile

ROOT = Path(__file__).resolve().parents[2]
director = (ROOT / "game/server/terror/Director.cpp").read_text(encoding="utf-8")
scavenge = (ROOT / "game/server/terror/Director/DirectorScavengeMode.cpp").read_text(
    encoding="utf-8"
)


def method(source, qualified):
    start = source.index("void " + qualified + "(")
    begin = source.index("{", start)
    end, depth = begin + 1, 1
    while depth:
        if source[end] == "{":
            depth += 1
        elif source[end] == "}":
            depth -= 1
        end += 1
    return source[start:end]


methods = "\n".join(
    (
        method(director, "CDirector::IncrementTeamScore"),
        method(scavenge, "CDirectorScavengeMode::OnGasCanInserted"),
        method(scavenge, "CDirectorScavengeMode::OnTeamScoreIncremented"),
    )
)

cpp = r"""
#include <assert.h>
#include <stdio.h>
#include <string.h>
enum { TEAM_SPECTATOR=1, TEAM_SURVIVOR=2, TEAM_ZOMBIE=3 };
int clamp(int value,int minimum,int maximum){
    return value<minimum?minimum:value>maximum?maximum:value;
}
struct CBaseEntity {virtual ~CBaseEntity(){}};
struct CTerrorPlayer: CBaseEntity {
    int team=TEAM_SURVIVOR;
    bool alive=true;
    int GetTeamNumber()const{return team;}
    bool IsAlive()const{return alive;}
} player;
CTerrorPlayer* ToTerrorPlayer(CBaseEntity* item) {
    return dynamic_cast<CTerrorPlayer*>(item);
}
struct CTerrorGameRules {
    bool scavenge=true,competitive=true,flipped=false;
    int round=0,score[10]{},remaining=16;
    float accumulated=90,roundDuration=18,hudTime=-1;
    int changes=0;
    bool IsScavengeMode()const{return scavenge;}
    bool HasPlayerControlledZombies()const{return competitive;}
    bool AreTeamsFlipped()const{return flipped;}
    int GetRoundNumber()const{return round;}
    int GetScavengeRoundHalfScore(int team)const{return score[round*2+team];}
    void IncrementScavengeTeamScore(int index) {
        assert(index>=0&&index<10);++score[index];++changes;
    }
    float GetRoundDuration(int team)const{
        assert(team==TEAM_SURVIVOR);return roundDuration;
    }
    int GetScavengeItemsRemaining()const{return remaining;}
    void SetScavengeItemsRemaining(int value){remaining=value;}
    float GetRemainingAccumulatedTime()const{return accumulated;}
    void ClearAccumulatedTime(){accumulated=0;}
    void AccumulateTime(float value){accumulated+=value;}
    void SetScavengeTimeRemaining(float value){hudTime=value;}
} rules;
CTerrorGameRules* TerrorGameRules(){return &rules;}
struct CInfoDirector: CBaseEntity {
    int scored=0,lastTeam=0;
    void NotifyTeamScored(int team){++scored;lastTeam=team;}
} relay;
struct EntityList {
    CBaseEntity* FindEntityByClassname(CBaseEntity*,const char* classname) {
        assert(!strcmp(classname,"info_director"));return &relay;
    }
} gEntList;
int tieEvents=0;
void FireScavengeEvent(const char* event) {
    assert(!strcmp(event,"scavenge_score_tied"));
    ++tieEvents;
}
struct CDirectorScriptedEventManager {
    int poured=0;
    void OnGasCanPoured(CTerrorPlayer*){++poured;}
} scripted;
struct CDirectorScavengeMode {
    bool m_bRoundActive=true,m_bRoundFinished=false;
    int m_nScoringTeam=0,m_nGasCansCollected=0,m_nIntensityLevel=3;
    float m_flLastScoreTime=0;
    float GetRoundTimeRemaining()const{return rules.accumulated;}
    float GetScavengeScoreBonusTime()const{return 20;}
    bool IsRoundActive()const{return m_bRoundActive&&!m_bRoundFinished;}
    void OnGasCanInserted(CBaseEntity*);
    void OnTeamScoreIncremented();
};
struct CDirector {
    CDirectorScavengeMode* m_pScavengeMode=nullptr;
    CDirectorScriptedEventManager* m_pScriptedEventManager=&scripted;
    void IncrementTeamScore(int team,CTerrorPlayer* scorer);
} directorObj,*TheDirector=&directorObj;
""" + methods + r"""
int main() {
    CDirectorScavengeMode mode;
    directorObj.m_pScavengeMode=&mode;
    mode.OnGasCanInserted(&player);
    assert(rules.score[0]==1 && rules.remaining==15);
    assert(mode.m_nGasCansCollected==1 && mode.m_flLastScoreTime==18);
    assert(mode.m_nIntensityLevel==0 && rules.accumulated==110);
    assert(rules.hudTime==110 && relay.scored==1);
    assert(relay.lastTeam==TEAM_SURVIVOR && tieEvents==0);
    mode.OnGasCanInserted(&player);
    assert(rules.score[0]==2 && rules.remaining==14);
    assert(rules.accumulated==130 && relay.scored==2);

    // A spectator or inactive round cannot consume an objective.
    player.team=TEAM_SPECTATOR;
    mode.OnGasCanInserted(&player);
    assert(rules.score[0]==2 && rules.remaining==14);
    player.team=TEAM_SURVIVOR;
    mode.m_bRoundActive=false;
    mode.OnGasCanInserted(&player);
    assert(rules.score[0]==2 && rules.remaining==14);

    // Second-half survivors score into persistent side 1, against side 0.
    mode.m_bRoundActive=true;
    mode.m_nScoringTeam=1;
    rules.flipped=true;
    rules.remaining=16;
    rules.accumulated=90;
    mode.OnGasCanInserted(&player);
    assert(rules.score[1]==1 && rules.score[0]==2 && rules.remaining==15);
    assert(tieEvents==0);
    mode.OnGasCanInserted(&player);
    assert(rules.score[1]==2 && rules.remaining==14 && tieEvents==1);
    assert(relay.scored==4);

    // Expired time is replaced by elapsed duration plus the pour bonus,
    // not by the stale negative/overtime balance.
    rules.accumulated=-0.5f;
    rules.roundDuration=52;
    mode.OnGasCanInserted(&player);
    assert(rules.score[1]==3 && rules.remaining==13);
    assert(rules.accumulated==72 && rules.hudTime==72);
    assert(mode.m_flLastScoreTime==52 && tieEvents==1);

    // Scripted non-Scavenge mode uses the same native Director entry but
    // routes one completed pour to its scripted event callback.
    rules.scavenge=false;
    int before=rules.changes;
    directorObj.IncrementTeamScore(TEAM_SURVIVOR,&player);
    assert(rules.changes==before+1 && scripted.poured==1);
    puts("PASS: actual Scavenge Director->pour->score->clock->tie and flip lifecycle");
}
"""

with tempfile.TemporaryDirectory(prefix="scavenge_pour_") as directory:
    cpp_file = Path(directory) / "pour.cpp"
    exe = Path(directory) / "pour.exe"
    cpp_file.write_text(cpp, encoding="utf-8")
    subprocess.run(["clang++", "-std=c++17", "-O0", str(cpp_file), "-o", str(exe)], check=True)
    subprocess.run([str(exe)], check=True)
