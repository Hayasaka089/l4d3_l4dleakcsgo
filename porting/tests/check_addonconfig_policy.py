from pathlib import Path
import subprocess,tempfile
ROOT=Path(__file__).resolve().parents[2]
s=(ROOT/'game/server/terror/terror_gameinterface.cpp').read_text()
start=s.index('static bool TerrorRestrictsAddons(')
s=s[start:s.index('\n}\n',start)+3]
prefix=r"""
#include <cassert>
#include <cstdio>
#include <map>
#include <string>
struct KeyValues { int value=0;std::map<std::string,KeyValues> keys;KeyValues*FindKey(const char*n){auto i=keys.find(n);return i==keys.end()?nullptr:&i->second;}int GetInt(){return value;}void SetInt(const char*n,int v){keys[n].value=v;} };
"""
tests=r"""
int main(){
 KeyValues cfg;cfg.SetInt("default",1);cfg.SetInt("coop",0);cfg.SetInt("versus",1);cfg.SetInt("mutation15",0);
 assert(!TerrorRestrictsAddons(&cfg,"coop","coop",-1));
 assert(TerrorRestrictsAddons(&cfg,"mutation12","versus",-1));
 assert(!TerrorRestrictsAddons(&cfg,"mutation15","versus",-1));
 assert(TerrorRestrictsAddons(&cfg,"unknown","unknown",-1));
 assert(!TerrorRestrictsAddons(&cfg,"versus","versus",0));
 assert(TerrorRestrictsAddons(&cfg,"coop","coop",1));
 assert(!TerrorRestrictsAddons(nullptr,"coop","coop",-1));
 KeyValues empty;assert(!TerrorRestrictsAddons(&empty,"unknown","unknown",-1));
 cfg.SetInt("default",0);assert(!TerrorRestrictsAddons(&cfg,"unknown","unknown",-1));
 puts("addonconfig policy precedence checks passed");}
"""
with tempfile.TemporaryDirectory(prefix='addon_policy_',dir=ROOT/'porting/tests',ignore_cleanup_errors=True) as folder:
 work=Path(folder);(work/'test.cpp').write_text(prefix+s+tests)
 setup=Path('C:/Program Files/Microsoft Visual Studio/2022/Community/VC/Auxiliary/Build/vcvars64.bat');command=work/'check.cmd'
 command.write_text(f'@echo off\ncall "{setup}" >nul\ncl /nologo /EHsc /std:c++17 test.cpp /Fe:test.exe\nif errorlevel 1 exit /b 1\ntest.exe\n')
 subprocess.run(['cmd.exe','/d','/c',str(command)],cwd=work,check=True)
