"""Compile production mob admission/recharge bodies with controlled time and options."""
from pathlib import Path
import subprocess
import tempfile

ROOT = Path(__file__).resolve().parents[2]
source = (ROOT / 'game/server/terror/Director.cpp').read_text(encoding='latin1')

def body(sig):
    start = source.index(sig)
    b = source.index('{', start)
    depth, end = 1, b + 1
    while depth:
        depth += (source[end] == '{') - (source[end] == '}')
        end += 1
    return source[start:end]

fixture = r'''
#include <cassert>
#include <cstring>
#define MAX(a,b) ((a)>(b)?(a):(b))
void DevMsg(const char*,...){}
struct ConVar { float value=0; bool GetBool(){return value!=0;} float GetFloat(){return value;} };
ConVar DirectorNoMobs, director_debug, ZombieMobMaxSize{30}, ZombieMobMaxSizeApocalypse{40};
struct ConVarRef { ConVarRef(const char*){} float GetFloat(){return 2;} };
struct Global { float frametime=1; } globals,*gpGlobals=&globals;
struct Challenge { bool active=true; bool IsScriptActive(){return active;} } challenge;
struct Timer { bool elapsed=true; int resets=0; float GetElapsedTime(){return 0;} float GetCountdownDuration(){return 10;} bool IsElapsed(){return elapsed;} void Start(float){++resets;elapsed=false;} };
float RandomFloat(float a,float){return a;}
struct ZombieManager { int count=0;void SpawnMob(int size){count+=size;} } manager,*TheZombieManager=&manager;
struct CDirector {
 Challenge *m_pChallengeMode=&challenge; bool noMobs=false,allowTank=false,bypass=false,stage=true,m_bAllSurvivorsLeftSafeArea=true;
 int m_iTankCount=0,m_nMobCount=0, maxReads=0;float m_fMobSpawnSize=12,m_flMobSizeAcceleration=0,m_fMobSpawnInterval=0,m_flApocalypsePressure=0;
 Timer m_MobSpawnTimer;
 int GetScriptValue(const char* k,int fallback){if(!strcmp(k,"NoMobSpawns"))return noMobs;if(!strcmp(k,"ShouldAllowMobsWithTank"))return allowTank;return fallback;}
 float GetScriptValue(const char* k,float fallback){if(!strcmp(k,"MobMaxSize"))++maxReads;return fallback;}
 int GetDifficulty(){return 2;} bool ShouldSpawnMobs(){return stage;} bool IsAnySurvivorBypassingTank(){return bypass;}
 int GetMobSize(){return (int)m_fMobSpawnSize;} float GetMobSpawnMinInterval(){return 10;}float GetMobSpawnMaxInterval(){return 20;}float GetMobRechargeStartSize(){return 10;}
 void UpdateMobSpawns();void RechargeMobSize();
};
'''
fixture += body('void CDirector::UpdateMobSpawns(') + '\n' + body('void CDirector::RechargeMobSize(')
fixture += r'''
int main(){
 CDirector d; d.noMobs=true; d.UpdateMobSpawns(); assert(manager.count==0&&d.m_MobSpawnTimer.resets==0);
 d.RechargeMobSize();assert(d.m_fMobSpawnSize==14&&d.m_flMobSizeAcceleration==2);
 d.noMobs=false; d.m_iTankCount=1;d.UpdateMobSpawns();assert(manager.count==0&&d.m_MobSpawnTimer.resets==1&&d.m_fMobSpawnSize==10);
 d.RechargeMobSize();assert(d.m_fMobSpawnSize==12);
 d.m_MobSpawnTimer.elapsed=true;d.allowTank=true;d.UpdateMobSpawns();assert(manager.count==12&&d.m_MobSpawnTimer.resets==2);
 d.allowTank=false;d.bypass=true;d.m_MobSpawnTimer.elapsed=true;d.UpdateMobSpawns();assert(manager.count==22);
 d.stage=false;d.m_MobSpawnTimer.elapsed=true;d.UpdateMobSpawns();assert(d.m_MobSpawnTimer.resets==3);
 d.m_fMobSpawnSize=29;d.m_flMobSizeAcceleration=3;d.maxReads=0;d.RechargeMobSize();assert(d.m_fMobSpawnSize==30&&d.maxReads==2);
 d.m_bAllSurvivorsLeftSafeArea=false;d.RechargeMobSize();assert(d.maxReads==2);
}
'''
update = body('void CDirector::Update( void )')
assert update.index('UpdateMobSpawns();') < update.index('RechargeMobSize();')
for sig in ('int CDirector::GetBaseSpecialLimit(', 'int CDirector::GetMaxSpecials(', 'int CDirector::GetWitchLimit(', 'int CDirector::GetCommonInfectedLimit(', 'void CDirector::UpdateThreats('):
    assert 'IsScriptModeAvailable()' in body(sig)
with tempfile.TemporaryDirectory(prefix='director_recharge_', dir=ROOT/'porting/tests') as folder:
    p=Path(folder); (p/'test.cpp').write_text(fixture)
    (p/'test.cmd').write_text('@echo off\ncall "C:/Program Files/Microsoft Visual Studio/2022/Community/VC/Auxiliary/Build/vcvars64.bat" >nul\ncl /nologo /EHsc test.cpp /Fe:test.exe\nif errorlevel 1 exit /b 1\ntest.exe\n')
    result=subprocess.run(['cmd','/d','/c',str(p/'test.cmd')],cwd=p,capture_output=True,text=True)
    print(result.stdout+result.stderr); assert result.returncode==0
print('PASS: production mob timer, Tank gate, independent recharge, conditional cap lookup and mode availability')
