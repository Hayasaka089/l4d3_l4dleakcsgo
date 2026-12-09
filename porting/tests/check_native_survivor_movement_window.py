"""Executable retail movement sampling regression using extracted Director methods."""
from pathlib import Path
import struct
import subprocess
import tempfile

ROOT = Path(__file__).resolve().parents[2]
SOURCE = (ROOT / 'game/server/terror/Director.cpp').read_text(encoding='latin1')
BINARY = Path('C:/ReverseEngineering/L4D2/Server/Binary/server.so')

def extract(signature):
    start = SOURCE.index(signature)
    end = SOURCE.index('{', start) + 1
    depth = 1
    while depth:
        depth += (SOURCE[end] == '{') - (SOURCE[end] == '}')
        end += 1
    return SOURCE[start:end]

data = BINARY.read_bytes()
assert data[0xcd0c70:0xcd0c70+34] == b'director_survivor_movement_window\0'
assert data[0xc06d92:0xc06d97] == b'10.0\0'
assert data[0x3a7459:0x3a7461] == bytes.fromhex('c744240c00400000')
assert data[0x879d2c:0x879d31] == bytes.fromhex('a11cfcfe00')
assert abs(struct.unpack_from('<f', data, 0xbeb0b4)[0] - 0.1) < 1e-8
assert data[0x879e62:0x879e6a] == bytes.fromhex('f30f1180e8010000')
assert data[0x879e6f:0x879e77] == bytes.fromhex('f30f118010020000')
assert data[0x879ee1:0x879ee4] == bytes.fromhex('83fa0a')
assert data[0x879f0f:0x879f14] == bytes.fromhex('f30f5e502c')
assert data[0x86a0b9:0x86a0bc] == bytes.fromhex('83f80a')

fixture = r'''
#include <algorithm>
#include <cassert>
#include <cmath>
#define MIN(a,b) std::min(a,b)
#define MAX(a,b) std::max(a,b)
struct Globals {int maxClients=5;float curtime=100;} globals,*gpGlobals=&globals;
struct CountdownTimer {
 float deadline=-1;
 void Invalidate(){deadline=-1;}
 void Start(float interval){deadline=globals.curtime+interval;}
 bool HasStarted()const{return deadline>0;}
 float GetRemainingTime()const{return deadline-globals.curtime;}
};
struct ConVar {float value=10;int reads=0;float GetFloat(){++reads;return value;}} director_survivor_movement_window;
struct CNavArea {virtual ~CNavArea()=default;};
struct TerrorNavArea:CNavArea {float flow=0;float GetFlow(){return flow;}};
struct CTerrorPlayer {
 bool alive=true,survivor=true;CNavArea *area=nullptr;
 bool IsSurvivor(){return survivor;}bool IsAlive(){return alive;}
 CNavArea* GetLastKnownArea(){return area;}
};
CTerrorPlayer *players[6]={};
CTerrorPlayer* UTIL_PlayerByIndex(int i){return players[i];}
CTerrorPlayer* ToTerrorPlayer(CTerrorPlayer *p){return p;}
struct CDirector {
 float m_fAvgSurvivorSpan,m_fAvgSurvivorSpeed;
 float m_survivorFlowMinimum[10],m_survivorFlowMaximum[10];
 int m_survivorMovementIndex;
 CountdownTimer m_survivorMovementTimer;
 void ResetSurvivorMovement();void UpdateSurvivorMovement();
 void CollectSurvivorMovementBounds(float&,float&)const;
};
'''
fixture += '\n'.join(extract('void CDirector::'+method) for method in (
    'ResetSurvivorMovement()', 'CollectSurvivorMovementBounds(', 'UpdateSurvivorMovement()'))
fixture += r'''
int main(){
 CDirector d;d.ResetSurvivorMovement();
 TerrorNavArea rear,lead,excluded;CNavArea foreign;
 CTerrorPlayer a,b,dead,zombie,unmapped;
 a.area=&rear;b.area=&lead;dead.area=zombie.area=&excluded;unmapped.area=&foreign;
 dead.alive=false;zombie.survivor=false;excluded.flow=99999;
 players[1]=&a;players[2]=&b;players[3]=&dead;players[4]=&zombie;players[5]=&unmapped;
 rear.flow=100;lead.flow=200;
 d.UpdateSurvivorMovement();assert(d.m_survivorMovementIndex==0&&d.m_survivorMovementTimer.deadline==101);
 globals.curtime=100.5f;d.UpdateSurvivorMovement();assert(d.m_survivorMovementIndex==0);
 globals.curtime=101;d.UpdateSurvivorMovement();assert(d.m_survivorMovementIndex==1);
 assert(d.m_fAvgSurvivorSpan==10&&d.m_fAvgSurvivorSpeed==20);
 for(int i=2;i<=10;++i){globals.curtime=100.f+i;rear.flow=100.f*i;lead.flow=rear.flow+100;d.UpdateSurvivorMovement();}
 assert(d.m_survivorMovementIndex==0&&d.m_fAvgSurvivorSpan==100&&d.m_fAvgSurvivorSpeed==90);
 globals.curtime=111;rear.flow=1100;lead.flow=1200;director_survivor_movement_window.value=20;
 d.UpdateSurvivorMovement();assert(d.m_survivorMovementIndex==1&&d.m_fAvgSurvivorSpeed==45);
 assert(d.m_survivorMovementTimer.deadline==113);
 float lo,hi;rear.flow=0;lead.flow=25;d.CollectSurvivorMovementBounds(lo,hi);assert(lo==25&&hi==25);
 players[1]=players[2]=nullptr;d.CollectSurvivorMovementBounds(lo,hi);assert(lo==0&&hi==0);
 d.ResetSurvivorMovement();assert(d.m_survivorMovementIndex==0&&!d.m_survivorMovementTimer.HasStarted());
 assert(d.m_fAvgSurvivorSpan==0&&d.m_fAvgSurvivorSpeed==0);
 for(int i=0;i<10;++i)assert(d.m_survivorFlowMinimum[i]==0&&d.m_survivorFlowMaximum[i]==0);
}
'''
with tempfile.TemporaryDirectory(prefix='native_movement_window_') as folder:
    p=Path(folder); source=p/'test.cpp'; exe=p/'test.exe'
    source.write_text(fixture)
    subprocess.run(['C:/Program Files/LLVM/bin/clang++.exe','-std=c++17','-D_ALLOW_COMPILER_AND_STL_VERSION_MISMATCH','-Wall','-Wextra','-Werror',str(source),'-o',str(exe)],check=True)
    subprocess.run([str(exe)],check=True)
print('PASS: native movement-window constructor, sampling ring, timer, flow bounds, resize and reset')
