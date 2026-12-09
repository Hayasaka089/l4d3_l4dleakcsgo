"""Execute the actual panic-stage scheduler and pause getters with SDK stubs."""
from pathlib import Path
import mmap
import struct
import subprocess
import tempfile

ROOT = Path(__file__).resolve().parents[2]
DIRECTOR = (ROOT / "game/server/terror/Director.cpp").read_text(encoding="latin1")
EVENTS = (ROOT / "game/server/terror/Director/DirectorScriptedEventManager.cpp").read_text(encoding="latin1")

def body(source, signature):
    start = source.index(signature)
    end = source.index("{", start) + 1
    depth = 1
    while depth:
        depth += (source[end] == "{") - (source[end] == "}")
        end += 1
    return source[start:end]

with open("C:/ReverseEngineering/L4D2/Server/Binary/server.so", "rb") as f, mmap.mmap(f.fileno(), 0, access=mmap.ACCESS_READ) as d:
    ph = struct.unpack_from("<I", d, 28)[0]
    stride, count = struct.unpack_from("<HH", d, 42)
    seg = [struct.unpack_from("<8I", d, ph+i*stride) for i in range(count)]
    def off(a):
        return next(o+a-v for t,o,v,p,s,m,g,l in seg if t==1 and v<=a<v+s)
    def call(a, target):
        assert d[off(a)] == 0xe8
        assert a+5+struct.unpack_from("<i",d,off(a)+1)[0] == target
    def string(a):
        p=off(a)
        return d[p:d.find(b"\0",p)]
    assert string(0xccc9af) == b"PanicWavePauseMin"
    assert string(0xccc9c1) == b"PanicWavePauseMax"
    assert string(0xcd60d3) == b"PanicSpecialsOnly"
    assert [string(a) for a in struct.unpack_from("<6I",d,off(0xcd6f48))] == [
        b"TotalSmokers",b"TotalBoomers",b"TotalHunters",b"TotalSpitters",b"TotalJockeys",b"TotalChargers"]
    for a,target in ((0x8ac0d9,0x86b0f0),(0x8ac12b,0x86a5c0),(0x8ac16f,0x86a5c0),
                     (0x8ac482,0x86a5c0),(0x8ac227,0x8697b0),(0x8ac241,0x869780)):
        call(a,target)
    assert d[off(0x8ac54d):off(0x8ac54d)+10] == bytes.fromhex("c7831002000000000000")

fixture = r'''
#include <cassert>
#include <cstring>
#include <string>
#include <vector>
#include <map>
#define ARRAYSIZE(a) (int(sizeof(a)/sizeof((a)[0])))
#define MAX(a,b) ((a)>(b)?(a):(b))
float now=100;
struct CountdownTimer {
 float end=-1; void Start(float duration){end=now+duration;}
 void Invalidate(){end=-1;} bool IsElapsed()const{return now>end;}
 float GetRemainingTime()const{return end-now;}
};
struct ConVar {float v;float GetFloat()const{return v;}int GetInt()const{return (int)v;}bool GetBool()const{return v!=0;}};
ConVar director_debug{0}, director_panic_wave_pause_min{5},director_panic_wave_pause_max{10},director_panic_forever{0};
struct ConVarRef {const char*name;ConVarRef(const char*n):name(n){}
 float GetFloat()const{return std::strcmp(name,"director_panic_wave_pause_min")==0?5:10;}};
float rngMin=0,rngMax=0;
float RandomFloat(float a,float b){rngMin=a;rngMax=b;return (a+b)*.5f;}
void DevMsg(const char*,...){}
enum PanicEventStage {STAGE_INITIAL_DELAY,STAGE_MEGA_MOB,STAGE_WAIT_FOR_COMBAT_TO_END,STAGE_PAUSE,STAGE_DONE};
enum {TEMPO_BUILDUP,TEMPO_RELAX};
enum {FINALETYPE_NONE,FINALETYPE_GAUNTLET};
enum {FINALE_IDLE,FINALE_GAUNTLET_1,FINALE_GAUNTLET_2};
struct Challenge {bool active=false;bool IsScriptActive()const{return active;}} challenge;
struct Music {int mega=0;void OnMegaMobSpawned(){++mega;}} music;
struct CDirector {
 int commonLimit=30,mega=50,tempo=TEMPO_BUILDUP;
 bool pauseRelax=false;
 mutable std::vector<std::string> reads;
 std::map<std::string,float> options;
 float GetScriptValue(const char*k,float fallback)const{
   reads.emplace_back(k);auto i=options.find(k);return i==options.end()?fallback:i->second;}
 int GetScriptValue(const char*k,int fallback)const{return (int)GetScriptValue(k,(float)fallback);}
 float GetPanicWavePauseMin()const;float GetPanicWavePauseMax()const;
 int GetCommonInfectedLimit()const{return commonLimit;}
 int GetMegaMobSize()const{return mega;}
 int GetTempoState()const{return tempo;}
 bool ShouldPausePanicWhenRelaxing()const{return pauseRelax;}
 Challenge*GetChallengeMode(){return &challenge;}
 Music*GetMusicBanks(){return &music;}
} director,*TheDirector=&director;
struct ZombieManager {
 int pending=0,mega=0,m_nSpecialsSpawned[6]={},m_nTotalSpecialsSpawned=0;
 int GetPendingMobCount()const{return pending;}
 void SetPendingMobCount(int n){pending=n;}
 void SpawnMegaMob(){++mega;}
} zombie,*TheZombieManager=&zombie;
struct CDirectorScriptedEventManager {
 PanicEventStage m_ePanicStage=STAGE_WAIT_FOR_COMBAT_TO_END;
 CountdownTimer m_PanicWaveTimer;
 int m_nPanicWaveCounter=1,m_nTotalPanicWaves=2;
 int m_eFinaleType=FINALETYPE_NONE,m_eFinaleStage=FINALE_IDLE;
 int finished=0,attacks=0,warnings=0;
 void AttackClosestSurvivor(){++attacks;}
 void PlayMegaMobWarningSounds(){++warnings;}
 void OnPanicEventFinished(){++finished;m_ePanicStage=STAGE_DONE;}
 void UpdatePanicEvents();bool ShouldPanicForever();
} event;
'''
fixture += body(DIRECTOR,"float CDirector::GetPanicWavePauseMin(") + "\n"
fixture += body(DIRECTOR,"float CDirector::GetPanicWavePauseMax(") + "\n"
fixture += body(EVENTS,"bool CDirectorScriptedEventManager::ShouldPanicForever(") + "\n"
fixture += body(EVENTS,"void CDirectorScriptedEventManager::UpdatePanicEvents(") + "\n"
fixture += r'''
void reset(){now=100;director=CDirector();challenge=Challenge();music=Music();
 zombie=ZombieManager();event=CDirectorScriptedEventManager();rngMin=rngMax=0;}
int main(){
 reset();zombie.pending=7;director.commonLimit=0;
 event.UpdatePanicEvents();
 assert(zombie.pending==0&&event.m_PanicWaveTimer.end==110);
 assert(event.m_ePanicStage==STAGE_WAIT_FOR_COMBAT_TO_END);
 now=110;director.options["PanicWavePauseMin"]=3;director.options["PanicWavePauseMax"]=9;
 event.UpdatePanicEvents();assert(event.m_ePanicStage==STAGE_PAUSE);
 assert(rngMin==3&&rngMax==9&&event.m_PanicWaveTimer.end==116);
 assert((director.reads==std::vector<std::string>{"PanicForever","PanicWavePauseMax","PanicWavePauseMin"}));
 reset();zombie.pending=2;event.UpdatePanicEvents();
 assert(zombie.pending==2&&event.m_PanicWaveTimer.end==110);
 reset();challenge.active=true;director.options["TotalHunters"]=2;
 director.options["TotalSpecials"]=3;director.options["PanicSpecialsOnly"]=1;
 event.m_nPanicWaveCounter=event.m_nTotalPanicWaves;zombie.pending=5;
 event.UpdatePanicEvents();assert(event.finished==0&&event.m_PanicWaveTimer.end==110);
 zombie.m_nSpecialsSpawned[2]=2;zombie.m_nTotalSpecialsSpawned=2;
 now=105;event.UpdatePanicEvents();assert(event.finished==0&&event.m_PanicWaveTimer.end==115);
 zombie.m_nTotalSpecialsSpawned=3;now=106;event.UpdatePanicEvents();
 assert(zombie.pending==0&&event.finished==1);
 assert(director.reads.back()=="PanicForever");
 reset();challenge.active=true;director.options["PanicSpecialsOnly"]=1;
 zombie.pending=3;event.UpdatePanicEvents();assert(zombie.pending==3);
 reset();event.m_ePanicStage=STAGE_INITIAL_DELAY;event.UpdatePanicEvents();
 assert(event.m_ePanicStage==STAGE_MEGA_MOB&&event.warnings==1);
 event.UpdatePanicEvents();assert(event.attacks==1&&zombie.mega==1&&music.mega==1);
 assert(event.m_ePanicStage==STAGE_WAIT_FOR_COMBAT_TO_END&&event.m_PanicWaveTimer.end==110);
 reset();event.m_nPanicWaveCounter=event.m_nTotalPanicWaves;
 director.options["PanicForever"]=1;event.UpdatePanicEvents();
 assert(event.m_ePanicStage==STAGE_PAUSE&&event.finished==0);
}
'''
with tempfile.TemporaryDirectory(prefix="native_panic_") as temp:
    directory=Path(temp)
    (directory/"test.cpp").write_text(fixture,encoding="utf-8")
    (directory/"run.cmd").write_text(
        '@echo off\ncall "C:/Program Files/Microsoft Visual Studio/2022/Community/VC/Auxiliary/Build/vcvars64.bat" >nul\n'
        'cl /nologo /EHsc test.cpp /Fe:test.exe\nif errorlevel 1 exit /b 1\ntest.exe\n',encoding="ascii")
    subprocess.run(["cmd","/c","run.cmd"],cwd=directory,check=True)
print("PASS: native panic quota drain, common-limit drain, equality, max/min getter order and wave transitions")
