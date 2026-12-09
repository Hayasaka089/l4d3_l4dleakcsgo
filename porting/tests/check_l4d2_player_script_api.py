from pathlib import Path
import subprocess,tempfile
ROOT=Path(__file__).resolve().parents[2]
s=(ROOT/'game/server/vscript_server.cpp').read_text(encoding='latin1')
a=s.index('static HSCRIPT TerrorPlayerInstanceFromIndex');end=s.index('#endif',a)
prefix=r"""
#include <cassert>
#include <cstdio>
#include <cstring>
#define TEAM_SURVIVOR 2
#define TEAM_L4D1_SURVIVOR 4
using HSCRIPT=void*;
struct CBasePlayer { int id=0,team=2,character=0;bool survivor=true,bot=false;const char* displayName="Nick";int GetUserID() const{return id;}bool IsBot() const{return bot;}bool IsSurvivor() const{return survivor;}int GetTeamNumber() const{return team;}int GetSurvivorCharacter() const{return character;}const char* GetCharacterDisplayName() const{return displayName;} };
using CTerrorPlayer=CBasePlayer;
struct Globals{int maxClients=8;}globals,*gpGlobals=&globals;
CBasePlayer* players[9]={};
CBasePlayer*UTIL_PlayerByIndex(int i){return players[i];}
CTerrorPlayer*ToTerrorPlayer(CBasePlayer*p){return p;}
CBasePlayer*ToBasePlayer(CBasePlayer*p){return p;}
CBasePlayer*ToEnt(HSCRIPT h){return static_cast<CBasePlayer*>(h);}
HSCRIPT ToHScript(CBasePlayer*p){return p;}
bool IsValidSurvivorCharacter(int n){return n>=0&&n<8;}
int GetSurvivorCharacterIndex(int n){int ids[]={4,5,7,6};return n>=0&&n<4?ids[n]:n;}
"""
tests=r"""
int main(){
 CBasePlayer human,bot,support;human.id=14;human.character=0;bot.id=99;bot.bot=true;bot.character=1;support.id=101;support.team=4;support.character=2;
 players[1]=&human;players[2]=&bot;players[3]=&support;
 assert(TerrorPlayerInstanceFromIndex(0)==nullptr&&TerrorPlayerInstanceFromIndex(9)==nullptr&&TerrorPlayerInstanceFromIndex(8)==nullptr);
 assert(TerrorPlayerInstanceFromIndex(1)==&human);
 assert(TerrorGetPlayerFromUserID(14)==&human&&TerrorGetPlayerFromUserID(99)==&bot);
 assert(TerrorGetPlayerFromUserID(-1)==nullptr&&TerrorGetPlayerFromUserID(888)==nullptr);
 assert(TerrorGetPlayerFromCharacter(4)==&human&&TerrorGetPlayerFromCharacter(5)==&bot);
 assert(TerrorGetPlayerFromCharacter(2)==&support&&TerrorGetPlayerFromCharacter(0)==nullptr&&TerrorGetPlayerFromCharacter(-1)==nullptr);
 assert(TerrorIsPlayerABot(&bot)&&!TerrorIsPlayerABot(&human)&&!TerrorIsPlayerABot(nullptr));
 assert(std::strcmp(TerrorGetCharacterDisplayName(&human),"Nick")==0);
 assert(std::strcmp(TerrorGetCharacterDisplayName(&support),"")==0);
 assert(std::strcmp(TerrorGetCharacterDisplayName(nullptr),"")==0);
 puts("L4D2 player script API checks passed");
}
"""
with tempfile.TemporaryDirectory(prefix='script_api_',dir=ROOT/'porting/tests',ignore_cleanup_errors=True) as folder:
 work=Path(folder);(work/'test.cpp').write_text(prefix+s[a:end]+tests)
 setup=Path('C:/Program Files/Microsoft Visual Studio/2022/Community/VC/Auxiliary/Build/vcvars64.bat');command=work/'check.cmd'
 command.write_text(f'@echo off\ncall "{setup}" >nul\ncl /nologo /EHsc /std:c++17 test.cpp /Fe:test.exe\nif errorlevel 1 exit /b 1\ntest.exe\n')
 subprocess.run(['cmd.exe','/d','/c',str(command)],cwd=work,check=True)
