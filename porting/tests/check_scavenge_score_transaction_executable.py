"""Run the real Director score-transaction body across competitive round states.

This fixture exercises score slots, team flips, inactive-round rejection,
Hammer callbacks and scripted finale routing with fake engine interfaces.
It does not simulate infected AI or claim a complete multiplayer match.
"""
from pathlib import Path
import subprocess
import tempfile

ROOT = Path(__file__).resolve().parents[2]
source = (ROOT / "game/server/terror/Director.cpp").read_text(encoding="utf-8")
marker = "void CDirector::IncrementTeamScore("
start = source.index(marker)
opening = source.index("{", start)
cursor, depth = opening + 1, 1
while depth:
    if source[cursor] == "{":
        depth += 1
    elif source[cursor] == "}":
        depth -= 1
    cursor += 1
method = source[start:cursor]

cpp = r"""
#include <assert.h>
#include <string.h>
#include <stdio.h>
enum { TEAM_SPECTATOR=1,TEAM_SURVIVOR=2,TEAM_ZOMBIE=3 };
int clamp(int value,int low,int high){
    return value<low?low:value>high?high:value;
}
struct CTerrorPlayer {};
struct CTerrorGameRules {
    bool scavenge=true, competitive=true, flipped=false;
    int round=0;
    int scores[10]{};
    bool IsScavengeMode() const{return scavenge;}
    bool HasPlayerControlledZombies() const{return competitive;}
    bool AreTeamsFlipped() const{return flipped;}
    int GetRoundNumber() const{return round;}
    void IncrementScavengeTeamScore(int index){
        assert(index>=0&&index<10);
        ++scores[index];
    }
} rules;
CTerrorGameRules* TerrorGameRules(){return &rules;}
struct CBaseEntity {virtual ~CBaseEntity(){}};
struct CInfoDirector: CBaseEntity {
    int notices=0,lastTeam=0;
    void NotifyTeamScored(int team){lastTeam=team;++notices;}
} router;
struct EntityList {
    CBaseEntity* FindEntityByClassname(CBaseEntity*,const char* classname) {
        assert(strcmp(classname,"info_director")==0);
        return &router;
    }
} gEntList;
struct ScavengeMode {
    bool active=true;
    int updates=0;
    bool IsRoundActive() const{return active;}
    void OnTeamScoreIncremented(){++updates;}
} scavenge;
struct ScriptedEventManager {
    int pours=0;
    CTerrorPlayer* last=nullptr;
    void OnGasCanPoured(CTerrorPlayer* scorer){last=scorer;++pours;}
} scripted;
struct CDirector {
    ScavengeMode* m_pScavengeMode=&scavenge;
    ScriptedEventManager* m_pScriptedEventManager=&scripted;
    void IncrementTeamScore(int team,CTerrorPlayer* scorer);
};
""" + method + r"""
int main() {
    CDirector director;
    CTerrorPlayer scorer;
    // First half: gameplay survivor team is persistent score side 0.
    director.IncrementTeamScore(TEAM_SURVIVOR,&scorer);
    assert(rules.scores[0]==1 && rules.scores[1]==0);
    assert(scavenge.updates==1 && router.notices==1 && router.lastTeam==TEAM_SURVIVOR);
    scavenge.active=false;
    director.IncrementTeamScore(TEAM_SURVIVOR,&scorer);
    assert(rules.scores[0]==1 && scavenge.updates==1 && router.notices==1);

    // Second half maps survivors to the other persistent score side.
    scavenge.active=true;rules.flipped=true;
    director.IncrementTeamScore(TEAM_SURVIVOR,&scorer);
    assert(rules.scores[1]==1 && scavenge.updates==2);
    director.IncrementTeamScore(TEAM_ZOMBIE,&scorer);
    assert(rules.scores[0]==2 && router.lastTeam==TEAM_ZOMBIE);

    // New Scavenge round selects new chapter slots, preserving completed ones.
    rules.round=1;rules.flipped=false;
    director.IncrementTeamScore(TEAM_SURVIVOR,&scorer);
    assert(rules.scores[2]==1 && rules.scores[0]==2 && rules.scores[1]==1);

    // A scripted competitive finale uses the same scoring transaction but
    // routes its pour callback to the ScriptedEventManager.
    rules.scavenge=false;rules.flipped=true;
    director.IncrementTeamScore(TEAM_SURVIVOR,&scorer);
    assert(rules.scores[3]==1 && scripted.pours==1 && scripted.last==&scorer);
    assert(scavenge.updates==4);
    puts("PASS: production Director Scavenge score slots, flips, inactive gate and scripted pour callback");
}
"""

with tempfile.TemporaryDirectory(prefix="director_score_") as directory:
    source_file = Path(directory) / "score.cpp"
    executable = Path(directory) / "score.exe"
    source_file.write_text(cpp, encoding="utf-8")
    subprocess.run(
        ["clang++", "-std=c++17", "-O0", str(source_file), "-o", str(executable)],
        check=True,
    )
    subprocess.run([str(executable)], check=True)
