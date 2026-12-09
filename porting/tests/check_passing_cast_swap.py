from pathlib import Path
import subprocess,tempfile
ROOT=Path(__file__).resolve().parents[2]
s=(ROOT/'game/server/terror/L4D1SurvivorSpawn.cpp').read_text();a=s.index('int CL4D1SurvivorSpawn::GetSupportCharacter() const');o=s.index('{',a);end=o+1;depth=1
while depth:
 depth+=(s[end]=='{')-(s[end]=='}');end+=1
camera=(ROOT/'game/server/terror/SurvivorCamera.cpp').read_text()
cs=camera.index('static int PassingSupportPositionCharacter('); co=camera.index('{',cs); ce=co+1; depth=1
while depth:
 depth+=(camera[ce]=='{')-(camera[ce]=='}');ce+=1
prefix=r"""
#include <cassert>
#include <cstdio>
#include <cstring>
#define STRING(x) (x)
#define Q_strnicmp strncmp
#define Q_stricmp strcmp
enum {SURVIVOR_CHARACTER_UNKNOWN=-1,SURVIVOR_CHARACTER_NICK=0,SURVIVOR_CHARACTER_ROCHELLE=1,SURVIVOR_CHARACTER_COACH=2,SURVIVOR_CHARACTER_ELLIS=3,SURVIVOR_CHARACTER_BILL=4,SURVIVOR_CHARACTER_ZOEY=5,SURVIVOR_CHARACTER_FRANCIS=6,SURVIVOR_CHARACTER_LOUIS=7};
struct Globals{const char*mapname="c6m3_port";} globals,*gpGlobals=&globals;
struct Rules{int set=1;int GetSurvivorSet(){return set;}} rules;
Rules*TerrorGameRules(){return &rules;}
struct CL4D1SurvivorSpawn{int m_character;int GetSupportCharacter()const;};
"""
tests=r"""
int main(){
 CL4D1SurvivorSpawn spawn;
 int expected[]={0,1,2,3};
 for(int c=4;c<8;++c){spawn.m_character=c;assert(spawn.GetSupportCharacter()==expected[c-4]);}
 rules.set=2;
 for(int c=4;c<8;++c){spawn.m_character=c;assert(spawn.GetSupportCharacter()==c);}
 rules.set=1;globals.mapname="c1m1_hotel";
 for(int c=4;c<8;++c){spawn.m_character=c;assert(spawn.GetSupportCharacter()==c);}
 globals.mapname="c6m1_riverbank";rules.set=1;
 assert(PassingSupportPositionCharacter("zoey")==1);
 assert(PassingSupportPositionCharacter("francis")==2);
 assert(PassingSupportPositionCharacter("louis")==3);
 assert(PassingSupportPositionCharacter("rochelle")==-1);
 assert(PassingSupportPositionCharacter("coach")==-1);
 rules.set=2;assert(PassingSupportPositionCharacter("zoey")==5);
 globals.mapname="c1m1_hotel";assert(PassingSupportPositionCharacter("zoey")==-1);
 puts("Passing cast and bridge position checks passed");
}
"""
with tempfile.TemporaryDirectory(prefix='passing_swap_',dir=ROOT/'porting/tests',ignore_cleanup_errors=True) as folder:
 work=Path(folder);(work/'test.cpp').write_text(prefix+s[a:end]+camera[cs:ce]+tests)
 setup=Path('C:/Program Files/Microsoft Visual Studio/2022/Community/VC/Auxiliary/Build/vcvars64.bat');command=work/'check.cmd'
 command.write_text(f'@echo off\ncall "{setup}" >nul\ncl /nologo /EHsc /std:c++17 test.cpp /Fe:test.exe\nif errorlevel 1 exit /b 1\ntest.exe\n')
 subprocess.run(['cmd.exe','/d','/c',str(command)],cwd=work,check=True)
