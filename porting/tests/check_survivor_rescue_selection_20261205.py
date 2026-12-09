"""Run the production rescue target selection against deterministic player fixtures."""
from pathlib import Path
import subprocess
import tempfile

ROOT = Path(__file__).resolve().parents[2]
SERVER = (ROOT / 'game/server/terror/TerrorPlayer.cpp').read_text(encoding='utf-8')
HEADER = (ROOT / 'game/server/terror/TerrorPlayer.h').read_text(encoding='utf-8')
start = SERVER.index('const auto rescueDistance = [this]')
end = SERVER.index('\n\t\tif ( pTarget )', start)
selection = SERVER[start:end]
begin = HEADER.index('bool CanBeRevived() const')
predicate = HEADER[begin:HEADER.index('}', begin) + 1]

fixture = r'''
#include <cassert>
#include <cmath>
#include <cstdio>
#define MAX(a,b) ((a)>(b)?(a):(b))
const int MASK_BLOCKLOS=1;
struct Vector {float x; Vector operator-(const Vector& b) const {return {x-b.x};} float Length() const {return fabsf(x);} };
struct ConVar { float value=96.f; float GetFloat() const {return value;} } player_incap_use_radius;
struct Globals { int maxClients=0; } globals;
Globals* gpGlobals=&globals;
struct CTerrorPlayer;
CTerrorPlayer* players[16]={};
CTerrorPlayer* UTIL_PlayerByIndex(int i) { return players[i]; }
CTerrorPlayer* ToTerrorPlayer(CTerrorPlayer* p) {return p;}
struct CTerrorPlayer {
 bool alive=true, incap=true, captured=false, busy=false, ledge=false, fall=false, visible=true;
 int team=2;
 Vector origin{0},stand{0};
 bool IsAlive() const { return alive; }
 bool IsIncapacitatedRevivable() const {return incap && !captured;}
 bool IsBeingRevived() const {return busy;}
 bool IsHangingFromLedge() const {return ledge;}
 bool HasSurvivorFallBody() const {return fall;}
 int GetTeamNumber() const {return team;}
 Vector GetAbsOrigin() const {return origin;}
 Vector GetHangStandPos() const {return stand;}
 bool FVisible(CTerrorPlayer* p,int) const {return p->visible;}
 ''' + predicate + r'''
 CTerrorPlayer* Select(CTerrorPlayer* pTarget){
 ''' + selection + r'''
 return pTarget;
 }
};
int main(){
 CTerrorPlayer helper,a,b,c;
 helper.incap=false; a.origin={30}; b.origin={40}; c.origin={50};
 players[1]=&helper;players[2]=&a;players[3]=&b;players[4]=&c;globals.maxClients=4;
 // Preserve an eligible direct aim, even if a closer survivor exists.
 assert(helper.Select(&b)==&b);
 a.captured=true;assert(helper.Select(&a)==&b);
 a.captured=false;a.busy=true;assert(helper.Select(&a)==&b);
 a.busy=false;a.alive=false;assert(helper.Select(&a)==&b);
 a.alive=true;a.team=3;assert(helper.Select(&a)==&b);
 a.team=2;a.visible=false;assert(helper.Select(&a)==&b);
 a.visible=true;a.fall=true;assert(helper.Select(&a)==&b);
 a.fall=false;a.origin={95};assert(helper.Select(&a)==&b);
 // Ground and ledge use different anchors and range boundaries.
 b.origin={90}; c.origin={110};assert(helper.Select(nullptr)==&b);
 a.ledge=true;a.origin={250};a.stand={96};a.visible=false;
 assert(helper.Select(&a)==&a); b.origin={100};assert(helper.Select(nullptr)==&a);
 a.stand={97};assert(helper.Select(&a)==nullptr);
 a.stand={95};player_incap_use_radius.value=80;assert(helper.Select(&a)==nullptr);
 b.origin={89};assert(helper.Select(nullptr)==&b);
 b.busy=true;assert(helper.Select(nullptr)==nullptr);
 puts("PASS: direct aim, captured/busy/dead/wrong-team/occluded/fall fallback, ground/ledge distance bounds, no eligible target");
}
'''
setup = Path('C:/Program Files/Microsoft Visual Studio/2022/Community/VC/Auxiliary/Build/vcvars64.bat')
with tempfile.TemporaryDirectory(prefix='survivor_rescue_', dir=ROOT/'porting/tests') as temp:
    work = Path(temp)
    (work/'check.cpp').write_text(fixture, encoding='utf-8')
    command = work/'check.cmd'
    command.write_text(f'@echo off\ncall "{setup}" >nul\nif errorlevel 1 exit /b 1\n'
                       'cl /nologo /EHsc /std:c++17 check.cpp /Fe:check.exe\n'
                       'if errorlevel 1 exit /b 1\ncheck.exe\n', encoding='ascii')
    subprocess.run(['cmd.exe','/d','/c',str(command)], cwd=work, check=True)
