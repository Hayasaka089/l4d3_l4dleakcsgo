"""Execute the production clock setter and termination route with a frozen record.

The native ELF closes the clock on the active Survival exit and reads that
duration for the result (0x8afe48..0x8afeac). This port schedules its restart
separately; the adaptation must not count the later results interval twice.
"""
from pathlib import Path
import struct
import subprocess
import tempfile

ROOT=Path(__file__).resolve().parents[2]
native=Path(r'C:\ReverseEngineering\L4D2\Server\Binary\server.so').read_bytes()
def target(at):
    assert native[at]==0xe8
    return at+5+struct.unpack_from('<i',native,at+1)[0]
assert native[0x8afe48:0x8afe4c]==bytes.fromhex('807b0200')
assert target(0x8afe74)==0x4f7570
assert target(0x8afe9c)==0x4f74f0
assert native[0x4f760b:0x4f760f]==bytes.fromhex('f30f5fc1')
source=(ROOT/'game/shared/terror/TerrorGameRules.cpp').read_bytes().decode('latin1')
def extract(signature):
    # The shared file contains separate client/server duration getters. Use
    # the last definition, which is the server-side implementation.
    a=source.rindex(signature)
    b=source.index('{',a)
    depth=1; end=b+1
    while depth:
        depth+=(source[end]=='{')-(source[end]=='}'); end+=1
    return source[a:end]
methods='\n'.join(extract(signature) for signature in (
    'void CTerrorGameRules::SetRoundEndTime(',
    'float CTerrorGameRules::CalculateRoundDuration(',
    'float CTerrorGameRules::GetRoundDuration(',
    'void CTerrorGameRules::TerminateRound(',
))
program=r'''
#include <assert.h>
#include <stdio.h>
#define MAX(a,b) ((a)>(b)?(a):(b))
enum {TEAM_SURVIVOR=2, RESTART_VERSUS_SOMETHING1=5, RESTART_SURVIVAL_ROUND1=14, RESTART_SURVIVAL_ROUND2=16};
struct Global {float curtime; } global,*gpGlobals=&global;
struct IGameEvent { int reason=0; void SetInt(const char* name,int value){if(name[0]=='r')reason=value;} void SetFloat(const char*,float){} };
struct Events {int count=0; IGameEvent e; IGameEvent* CreateEvent(const char*){return &e;} void FireEvent(IGameEvent*){++count;}} eventMgr,*gameeventmanager=&eventMgr;
void FireTerrorVersusRoundEnd(int){++eventMgr.count;}
struct Times {float a[2]{}; void Set(int i,float v){assert(i>=0&&i<2);a[i]=v;} float operator[](int i)const{return a[i];}};
struct CTerrorGameRules {
    float m_flRoundStartTime=100, m_flRoundEndTime=0, m_flTeamBestRoundTime=0, deadline=0;
    int m_iScenarioRestartReason=0, restarts=0; bool survival=true, versus=false, flipped=false;
    Times m_flRoundDuration;
    bool IsSurvivalMode()const{return survival;} bool IsVersusMode()const{return versus;}
    int GetVersusTeamFor(int team)const{return flipped?(team==2?2:1):(team==2?1:2);}
    int GetWinningTeamNumber(){return 0;}
    void SetTerrorRoundRestartTime(float v){deadline=v;}
    void RestartRound(){++restarts;}
    void SetRoundEndTime(float); float CalculateRoundDuration()const; float GetRoundDuration(int)const;
    void TerminateRound(float,int);
};
'''+methods+r'''
int main(){
    const int reasons[]={14,16};
    for(int reason:reasons){
        CTerrorGameRules r;
        r.flipped=(reason==16);
        global.curtime=110; r.SetRoundEndTime(global.curtime);
        assert(r.GetRoundDuration(TEAM_SURVIVOR)==10 && r.m_flTeamBestRoundTime==10);
        global.curtime=125; int count=eventMgr.count;
        r.TerminateRound(0,reason);
        assert(r.m_flRoundEndTime==110 && r.GetRoundDuration(TEAM_SURVIVOR)==10);
        assert(r.m_flTeamBestRoundTime==10 && r.restarts==1 && eventMgr.count==count+1);
        assert(eventMgr.e.reason==reason);
    }
    CTerrorGameRules prior; prior.m_flTeamBestRoundTime=20;
    global.curtime=105; prior.SetRoundEndTime(105); global.curtime=120;
    prior.TerminateRound(0,14); assert(prior.m_flTeamBestRoundTime==20 && prior.GetRoundDuration(2)==5);
    CTerrorGameRules active; global.curtime=111; active.TerminateRound(0,14);
    assert(active.m_flRoundEndTime==111 && active.m_flTeamBestRoundTime==11 && active.restarts==1);
    CTerrorGameRules unscored; unscored.m_flRoundStartTime=0; unscored.m_flTeamBestRoundTime=20;
    global.curtime=300; unscored.TerminateRound(0,14);
    assert(unscored.m_flRoundEndTime==0 && unscored.GetRoundDuration(2)==0 && unscored.m_flTeamBestRoundTime==20 && unscored.restarts==1);
    CTerrorGameRules other; other.survival=false; other.SetRoundEndTime(105); global.curtime=120;
    other.TerminateRound(0,14); assert(other.m_flRoundEndTime==120 && other.m_flTeamBestRoundTime==20);
    CTerrorGameRules versus; versus.survival=false; versus.versus=true; global.curtime=110;
    versus.TerminateRound(15,5); assert(versus.m_flRoundEndTime==110 && versus.deadline==125);
    int count=eventMgr.count; global.curtime=112; versus.TerminateRound(15,5);
    assert(versus.m_flRoundEndTime==110 && versus.deadline==125 && eventMgr.count==count);
    puts("PASS: native Survival exit clock, frozen results delay, record, both reasons, and ordinary termination");
}
'''
with tempfile.TemporaryDirectory(prefix='survival_frozen_record_') as directory:
    cpp=Path(directory)/'test.cpp'; exe=Path(directory)/'test.exe'
    cpp.write_text(program,encoding='utf-8')
    subprocess.run(['clang++','-std=c++17','-O0',str(cpp),'-o',str(exe)],check=True)
    subprocess.run([str(exe)],check=True)
