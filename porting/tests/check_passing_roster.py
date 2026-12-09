"""Exercise the actual survivor role allocator with mixed campaign casts."""
from pathlib import Path
import subprocess,tempfile
ROOT=Path(__file__).resolve().parents[2]
s=(ROOT/'game/server/terror/TerrorPlayer.cpp').read_text(encoding='latin1');start=s.index('void CTerrorPlayer::ChooseSurvivorCharacter()');o=s.index('{',start);end=o+1;depth=1
while depth:
 depth+=(s[end]=='{')-(s[end]=='}');end+=1
function=s[start:end]
prefix=r"""
#include <cassert>
#include <cstdio>
#define TEAM_SURVIVOR 2
#define TEAM_L4D1_SURVIVOR 4
#define SURVIVOR_CHARACTER_NICK 0
#define SURVIVOR_TEAM_SIZE 4
struct NetInt { int value=-1; operator int() const {return value;} void Set(int n) {value=n;} };
struct Globals { int maxClients=8; } globals,*gpGlobals=&globals;
struct CTerrorPlayer { int team=2; NetInt m_survivorCharacter; int m_iDesiredCharacter=-1; int GetTeamNumber(){return team;} int GetSurvivorCharacter(){return m_survivorCharacter;} void ChooseSurvivorCharacter(); };
CTerrorPlayer* players[9]={};
CTerrorPlayer* UTIL_PlayerByIndex(int i){return players[i];}
CTerrorPlayer* ToTerrorPlayer(CTerrorPlayer*p){return p;}
bool IsValidSurvivorCharacter(int i){return i>=0&&i<8;}
"""
tests=r"""
int main(){
 CTerrorPlayer nick,copy,coach,ellis,zoey,francis,louis;
 nick.m_survivorCharacter.Set(0);copy.m_survivorCharacter.Set(0);coach.m_survivorCharacter.Set(2);ellis.m_survivorCharacter.Set(3);
 zoey.team=francis.team=louis.team=4;zoey.m_survivorCharacter.Set(5);francis.m_survivorCharacter.Set(6);louis.m_survivorCharacter.Set(7);
 players[1]=&nick;players[2]=&copy;players[3]=&coach;players[4]=&ellis;players[5]=&zoey;players[6]=&francis;players[7]=&louis;
 copy.ChooseSurvivorCharacter();assert(copy.GetSurvivorCharacter()==1);assert(nick.GetSurvivorCharacter()==0);
 zoey.ChooseSurvivorCharacter();francis.ChooseSurvivorCharacter();louis.ChooseSurvivorCharacter();
 assert(zoey.GetSurvivorCharacter()==5&&francis.GetSurvivorCharacter()==6&&louis.GetSurvivorCharacter()==7);
 for(int repeat=0;repeat<3;++repeat)for(int i=1;i<=7;++i)players[i]->ChooseSurvivorCharacter();
 for(int i=1;i<=4;++i)for(int j=i+1;j<=4;++j)assert(players[i]->GetSurvivorCharacter()!=players[j]->GetSurvivorCharacter());
 puts("Passing mixed roster checks passed");
}
"""
with tempfile.TemporaryDirectory(prefix='passing_',dir=ROOT/'porting/tests',ignore_cleanup_errors=True) as folder:
 work=Path(folder);(work/'test.cpp').write_text(prefix+function+tests)
 setup=Path('C:/Program Files/Microsoft Visual Studio/2022/Community/VC/Auxiliary/Build/vcvars64.bat');command=work/'check.cmd'
 command.write_text(f'@echo off\ncall "{setup}" >nul\ncl /nologo /EHsc /std:c++17 test.cpp /Fe:test.exe\nif errorlevel 1 exit /b 1\ntest.exe\n')
 subprocess.run(['cmd.exe','/d','/c',str(command)],cwd=work,check=True)
