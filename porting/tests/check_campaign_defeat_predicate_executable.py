"""Exercise the existing campaign defeat policy rather than mocking its result."""
from pathlib import Path
import subprocess
import tempfile

ROOT = Path(__file__).resolve().parents[2]
source = (ROOT / 'game/shared/terror/TerrorGameRules.cpp').read_text(encoding='utf-8')
start = source.rindex('bool CTerrorGameRules::AreAllSurvivorsIncapacitatedOrDead() const')
method = source[start:source.index('\nbool CTerrorGameRules::IsAnySurvivorAliveAndStanding()', start)]
cpp = r'''
#include <assert.h>
#include <stdio.h>
enum { TEAM_SURVIVOR=2 };
struct Flag { bool value=false;bool GetBool(){return value;} } director_no_death_check;
struct CTerrorPlayer {
 bool connected=true,alive=true,bot=false,down=false,hanging=false;int team=TEAM_SURVIVOR;
 bool IsConnected(){return connected;}bool IsAlive(){return alive;}bool IsBot(){return bot;}
 bool IsIncapacitated(){return down;}bool IsHangingFromLedge(){return hanging;}int GetTeamNumber(){return team;}
} players[2];
struct Globals { int maxClients=2; } globals,*gpGlobals=&globals;
CTerrorPlayer* UTIL_PlayerByIndex(int i){return &players[i-1];}
CTerrorPlayer* ToTerrorPlayer(CTerrorPlayer* p){return p;}
struct Director { bool allBots=false;bool IsAllBotGame(){return allBots;} } director,*TheDirector=&director;
struct CTerrorGameRules {
 int mode=0;int GetSurvivorCount()const{int n=0;for(auto &p:players)if(p.connected&&p.team==TEAM_SURVIVOR)++n;return n;}
 bool IsCoopMode()const{return mode==0;}bool IsRealismMode()const{return mode==1;}
 bool AreAllSurvivorsIncapacitatedOrDead()const;
};
''' + method + r'''
int main(){
 CTerrorGameRules r;players[1].bot=true;
 assert(!r.AreAllSurvivorsIncapacitatedOrDead());
 players[0].down=true;assert(!r.AreAllSurvivorsIncapacitatedOrDead());
 players[1].hanging=true;assert(r.AreAllSurvivorsIncapacitatedOrDead());
 director_no_death_check.value=true;assert(!r.AreAllSurvivorsIncapacitatedOrDead());director_no_death_check.value=false;
 players[1].hanging=false;players[0].alive=false;assert(r.AreAllSurvivorsIncapacitatedOrDead());
 director.allBots=true;assert(!r.AreAllSurvivorsIncapacitatedOrDead());
 director.allBots=false;r.mode=1;assert(r.AreAllSurvivorsIncapacitatedOrDead());
 r.mode=2;assert(!r.AreAllSurvivorsIncapacitatedOrDead());
 players[0].connected=false;players[1].connected=false;assert(!r.AreAllSurvivorsIncapacitatedOrDead());
 puts("PASS: actual defeat predicate handles human rescue, all-bot policy, modes, empty team and override");
}
'''
with tempfile.TemporaryDirectory(prefix='campaign_predicate_') as directory:
    path = Path(directory) / 'test.cpp'
    exe = path.with_suffix('.exe')
    path.write_text(cpp, encoding='utf-8')
    subprocess.run(['clang++', '-std=c++17', str(path), '-o', str(exe)], check=True)
    subprocess.run([str(exe)], check=True)
