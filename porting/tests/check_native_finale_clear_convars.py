"""Native constructor and executable clear-and-wait decision regression."""
from pathlib import Path
import struct
import subprocess
import tempfile

ROOT = Path(__file__).resolve().parents[2]
SOURCE = (ROOT / 'game/server/terror/Director/DirectorScriptedEventManager.cpp').read_text(encoding='latin1')
data = Path('C:/ReverseEngineering/L4D2/Server/Binary/server.so').read_bytes()
for site, name, value, obj in (
    (0x3a9fdd, b'director_clear_timeout', b'10.0', 0xff2240),
    (0x3aa01d, b'director_clear_count', b'2.0', 0xff21e0),
):
    name_addr, = struct.unpack_from('<I', data, site)
    default_addr, = struct.unpack_from('<I', data, site-8)
    assert data[name_addr:name_addr+len(name)+1] == name+b'\0'
    assert data[default_addr:default_addr+len(value)+1] == value+b'\0'
    assert struct.unpack_from('<I', data, site-16)[0] == 0x4000
    assert struct.unpack_from('<I', data, site+7)[0] == obj
assert data[0x8a9763:0x8a976d] == bytes.fromhex('a1fc21ff003b70307f1b')
assert data[0x8a979e:0x8a97b1] == bytes.fromhex('0f2f83cc00000072d283fe0a7fcd83ff017ec0')
assert struct.pack('<I', 0xff225c) not in data[0x460000:0xbe8520]
start = SOURCE.index('void CDirectorScriptedEventManager::UpdateClearNWaitStage(')
end = SOURCE.index('{', start)+1
depth=1
while depth:
    depth += (SOURCE[end]=='{')-(SOURCE[end]=='}')
    end+=1
fixture = r'''
#include <cassert>
struct Globals {float curtime=100;int maxClients=4;} global,*gpGlobals=&global;
struct Timer {float deadline=-1;bool HasStarted()const{return deadline>0;}void Start(float n){deadline=global.curtime+n;}float GetRemainingTime()const{return deadline-global.curtime;}};
struct ConVar {int value=2,reads=0;int GetInt(){++reads;return value;}} director_clear_count;
struct CTerrorPlayer {bool alive=true,connected=true,zombie=true;bool IsConnected(){return connected;}bool IsAlive(){return alive;}bool IsZombie(){return zombie;}};
CTerrorPlayer* players[5]={};
CTerrorPlayer* UTIL_PlayerByIndex(int i){return players[i];}
CTerrorPlayer* ToTerrorPlayer(CTerrorPlayer* p){return p;}
struct Tactical {int commons=0;int GetCommonInfectedCount(){return commons;}};
struct Director {Tactical tactical;int tanks=0,witches=0;Tactical* GetTacticalServices(){return &tactical;}int GetTankCount(){return tanks;}int GetWitchCount(){return witches;}} director,*TheDirector=&director;
struct CDirectorScriptedEventManager {Timer m_ClearNWaitTimer;int m_nCachedCommonCount=0,m_nCachedLivePlayers=0,m_nClearCommonCount=0,m_nClearSpecialCount=0,m_nStageValue=5,advanced=0;void IncrementCustomFinaleStage(){++advanced;}void UpdateClearNWaitStage();};
'''+SOURCE[start:end]+r'''
int main(){
 CDirectorScriptedEventManager s;
 director.tactical.commons=2;s.UpdateClearNWaitStage();assert(s.advanced==1);
 director_clear_count.value=1;s.UpdateClearNWaitStage();assert(s.advanced==1);
 director_clear_count.value=7;s.UpdateClearNWaitStage();assert(s.advanced==2);
 director.tanks=1;int reads=director_clear_count.reads;s.UpdateClearNWaitStage();assert(s.advanced==2&&director_clear_count.reads==reads);
 director.tanks=0;director.witches=1;s.UpdateClearNWaitStage();assert(s.advanced==2);
 director.witches=0;director_clear_count.value=2;director.tactical.commons=10;
 CTerrorPlayer zombie,dead;dead.alive=false;players[1]=&zombie;players[2]=&dead;
 s.UpdateClearNWaitStage();assert(s.advanced==2&&s.m_ClearNWaitTimer.deadline==105);
 global.curtime=104.9f;s.UpdateClearNWaitStage();assert(s.advanced==2);
 global.curtime=105;s.UpdateClearNWaitStage();assert(s.advanced==3);
 director.tactical.commons=11;s.UpdateClearNWaitStage();global.curtime=110;s.UpdateClearNWaitStage();assert(s.advanced==3);
 director.tactical.commons=10;players[2]=&zombie;s.UpdateClearNWaitStage();global.curtime=115;s.UpdateClearNWaitStage();assert(s.advanced==3);
 players[2]=nullptr;s.UpdateClearNWaitStage();assert(s.m_ClearNWaitTimer.deadline==120&&s.advanced==3);
 global.curtime=120;s.UpdateClearNWaitStage();assert(s.advanced==4);
}
'''
with tempfile.TemporaryDirectory(prefix='native_finale_clear_') as folder:
    p=Path(folder); source=p/'test.cpp'; exe=p/'test.exe'; source.write_text(fixture)
    subprocess.run(['C:/Program Files/LLVM/bin/clang++.exe','-std=c++17','-D_ALLOW_COMPILER_AND_STL_VERSION_MISMATCH','-Wall','-Wextra','-Werror',str(source),'-o',str(exe)],check=True)
    subprocess.run([str(exe)],check=True)
print('PASS: retail clear ConVars, threshold, boss gate, exact timeout, stable counts and relaxed caps')
