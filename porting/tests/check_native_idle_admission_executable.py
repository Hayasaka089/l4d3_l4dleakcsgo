"""Exercise the original command admission and the client menu mirror."""
from pathlib import Path
import subprocess
import tempfile

ROOT = Path(__file__).resolve().parents[2]
native = Path(r'C:\ReverseEngineering\L4D2\Server\Binary\server.so').read_bytes()
assert native[0x991fb0:0x991fb5] == bytes.fromhex('83fb0175c9')
assert native[0x991fc0:0x991fca] == bytes.fromhex('83f80275b9e976ffffff')
assert native[0x41ddc8:0x41ddd2] == bytes.fromhex('ff907807000084c075d6')
server = (ROOT / 'game/server/terror/TerrorPlayer.cpp').read_bytes().decode('latin1')
begin = server.index('void CTerrorPlayer::GoAwayFromKeyboard()')
gate = server[begin:server.index('// Stop any active use actions', begin)]
client = (ROOT / 'game/client/terror/gameui/mod/vingamemainmenu.cpp').read_bytes().decode('latin1')
begin = client.index('static bool CanGoIdle(')
end = client.index('//=============================================================================', begin)
menu = client[begin:end]
assert 'SetControlEnabled( "BtnGoIdle", CanGoIdle(' in client
assert 'if ( CanGoIdle( iUserSlot ) )' in client
cpp = r'''
#include <assert.h>
#include <stdio.h>
enum { TEAM_SURVIVOR=2, TEAM_ZOMBIE=3, TEAM_SPECTATOR=1 };
struct CTerrorPlayer {int team=2,index=1,accepted=0;bool alive=true,bot=false,connected=true,fake=false,hltv=false,incap=false;
 bool IsAlive(){return alive;} bool IsSurvivor(){return team==2;}bool IsBot(){return bot;}bool IsConnected(){return connected;}bool IsFakeClient(){return fake;}bool IsIncapacitated(){return incap;}bool IsHangingFromLedge(){return false;}bool IsDominatedBySpecialInfected(){return false;}bool IsStunned(){return false;}int GetTeamNumber(){return team;}int entindex(){return index;}static CTerrorPlayer* GetLocalPlayer(int);void GoAwayFromKeyboard();};
CTerrorPlayer players[5];
CTerrorPlayer* CTerrorPlayer::GetLocalPlayer(int){return &players[0];}
using C_BasePlayer=CTerrorPlayer;
CTerrorPlayer* UTIL_PlayerByIndex(int i){return &players[i-1];}CTerrorPlayer* ToTerrorPlayer(CTerrorPlayer* p){return p;}
struct Globals{int maxClients=5;} globals,*gpGlobals=&globals;
struct Rules {bool competitive=false;bool HasPlayerControlledZombies(){return competitive;}} rules;
Rules* TerrorGameRules(){return &rules;}
struct C_TerrorPlayerResource {bool IsConnected(int i){return players[i-1].connected;}int GetTeam(int i){return players[i-1].team;}} resource;
C_TerrorPlayerResource* TerrorPlayerResource(){return &resource;}
struct player_info_t {bool fakeplayer,ishltv;};
struct Engine {int GetMaxClients(){return 5;}bool GetPlayerInfo(int i,player_info_t* out){out->fakeplayer=players[i-1].fake||players[i-1].bot;out->ishltv=players[i-1].hltv;return players[i-1].connected;}} eng,*engine=&eng;
''' + gate + r'''
 ++accepted;
}
''' + menu + r'''
void check(bool expected){players[0].accepted=0;players[0].GoAwayFromKeyboard();assert((players[0].accepted!=0)==expected);assert(CanGoIdle(0)==expected);}
int main(){for(int i=0;i<5;++i){players[i].index=i+1;players[i].bot=i!=0;}check(false);
 players[1].bot=false;check(true);players[1].alive=false;check(true);players[1].team=TEAM_SPECTATOR;check(false);
 players[1].team=TEAM_SURVIVOR;players[1].connected=false;check(false);players[1].connected=true;players[1].fake=true;check(false);players[1].fake=false;players[1].team=TEAM_ZOMBIE;check(true);
 rules.competitive=true;check(false);rules.competitive=false;players[1].team=TEAM_SURVIVOR;check(true);players[0].alive=false;check(false);
 puts("PASS: native idle admission, bots/spectators/disconnects, dead human seats, competitive modes, client/server agreement");}
'''
with tempfile.TemporaryDirectory(prefix='idle_admission_') as d:
    path = Path(d) / 'test.cpp'
    exe = path.with_suffix('.exe')
    path.write_text(cpp, encoding='utf-8')
    subprocess.run(['clang++', '-std=c++17', str(path), '-o', str(exe)], check=True)
    subprocess.run([str(exe)], check=True)
