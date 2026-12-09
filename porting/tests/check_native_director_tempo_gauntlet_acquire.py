"""Exercise extracted production decisions with a controlled clock and option reader."""
from pathlib import Path
import subprocess
import tempfile

ROOT = Path(__file__).resolve().parents[2]

def body(file, sig):
    source = (ROOT / file).read_text(encoding='latin1')
    start = source.index(sig)
    end = source.index('{', start) + 1
    depth = 1
    while depth:
        depth += (source[end] == '{') - (source[end] == '}')
        end += 1
    return source[start:end]

fixture = r'''
#include <cassert>
#include <cmath>
#include <cstring>
#include <string>
#include <vector>
#include <map>
#define MAX(a,b) ((a)>(b)?(a):(b))
#define MIN(a,b) ((a)<(b)?(a):(b))
template<class T> T clamp(T x,T a,T b){return x<a?a:x>b?b:x;}
void DevMsg(const char*,...){}
struct ConVar{float value=0;float GetFloat()const{return value;}int GetInt()const{return (int)value;}bool GetBool()const{return value!=0;}};
struct ConVarRef{std::string name;ConVarRef(const char* n):name(n){}int GetInt()const{return name=="director_music_dynamic_mob_size"?25:name=="director_music_dynamic_mobstop_size"?8:3;}};
ConVar director_debug, director_intensity_relax_threshold{.3f},director_intensity_threshold{.8f},director_relax_max_flow_travel{100},director_build_up_min_interval{4},director_sustain_peak_min_time{2},director_sustain_peak_max_time{6},director_relax_min_interval{10},director_relax_max_interval{20};
ConVar director_gauntlet_movement_threshold{100},director_gauntlet_movement_timer_length{3},director_gauntlet_movement_bonus{2},director_gauntlet_movement_bonus_max{5};
ConVar z_acquire_near_range{200},z_acquire_far_range{1200},z_acquire_near_time{.5f},z_acquire_far_time{5.5f},z_acquire_time_variance_factor{.25f};
ConVar director_music_dynamic_mob_size{25},director_music_dynamic_mob_size_apocalypse{30};
ConVar director_music_dynamic_mobstop_size{8},director_music_dynamic_scanmobstop_size{3},ZombieMobMusicSize{2};
struct Global{float curtime=0;} global,*gpGlobals=&global;
struct Timer{float started=0,duration=0;bool valid=false;int resets=0;void Start(float n){started=global.curtime;duration=n;valid=true;++resets;}void Invalidate(){valid=false;}bool HasStarted()const{return valid;}bool IsElapsed()const{return !valid||global.curtime-started>=duration;}float GetElapsedTime()const{return global.curtime-started;}float GetCountdownDuration()const{return duration;}};
int randomCalls=0;float randomFraction=.5f;
float RandomFloat(float a,float b){++randomCalls;return a+(b-a)*randomFraction;}
enum {TEMPO_BUILDUP,TEMPO_SUSTAIN_PEAK,TEMPO_PEAK_FADE,TEMPO_RELAX};
enum {FINALETYPE_NONE,FINALETYPE_GAUNTLET};
struct CTerrorPlayer{float flow=0;float GetFlowDistance(){return flow;}} player;
struct NavMesh{int clears=0;void RemoveWanderersInActiveAreaSet(){++clears;}} mesh,*TheTerrorNavMesh=&mesh;
struct Tactical{CTerrorPlayer* lead=&player;CTerrorPlayer* GetFurthestSurvivorFlow(){return lead;}} tactical;
struct Survival{bool IsRoundActive(){return false;}};
struct Scripted{bool m_bSpecialRespawn=false;};
struct Scavenge{bool ShouldLockTempoNonVirtual(){return false;}};
struct Rules{bool IsVersusMode(){return false;}} rules;
Rules* TerrorGameRules(){return &rules;}
struct CDirector{
 Tactical* m_pTacticalServices=&tactical; Survival* m_pSurvivalMode=nullptr;Scripted* m_pScriptedEventManager=nullptr;Scavenge* m_pScavengeMode=nullptr;
 int m_iTempoState=TEMPO_BUILDUP,m_iTankCount=0,difficulty=2,finale=0,commonLimit=30;
 float m_flApocalypsePressure=0,m_flRelaxStartFlow=-9999,m_fPeakFadeStartTime=0,m_fFurthestSurvivorFlow=0,intensity=0;
 Timer m_TempoTimer,m_MobSpawnTimer;std::map<std::string,float> options;std::vector<std::string> reads;
 float GetScriptValue(const char* k,float fallback){reads.push_back(k);auto it=options.find(k);return it==options.end()?fallback:it->second;}
 int GetScriptValue(const char* k,int fallback){return (int)GetScriptValue(k,(float)fallback);}
 int GetDifficulty(){return difficulty;}int GetFinaleType(){return finale;}float GetHighestIntensitySurvivor(){return intensity;}float GetFurthestSurvivorFlow(){return m_fFurthestSurvivorFlow;}int GetCommonInfectedLimit(){return commonLimit;}
 void UpdateTempo();void OnPeakStarted();void OnPeakFading();void OnRelaxStarted();
} director,*TheDirector=&director;
struct CDirectorScriptedEventManager{int m_eFinaleType=FINALETYPE_GAUNTLET;float m_flGauntletCheckpoint=0,m_flGauntletBonus=0;Timer m_GauntletMovementTimer,m_GauntletBonusTimer;void UpdateGauntlet();};
struct InfectedAlert{float ComputeAcquireDuration(float distance)const;};
struct CDirectorMusicBanks{int GetMobMusicStartSize()const;int ScanMobApproaching(int,CTerrorPlayer*,bool)const;bool ShouldContinueMobMusic(int,int)const;int CountApproachingMob(CTerrorPlayer*,int n)const{return n;}};
'''
director='game/server/terror/Director.cpp'
for sig in ['void CDirector::UpdateTempo(', 'void CDirector::OnPeakStarted(', 'void CDirector::OnPeakFading(', 'void CDirector::OnRelaxStarted(']:
    fixture += body(director,sig)+'\n'
fixture += body('game/server/terror/Director/DirectorScriptedEventManager.cpp','void CDirectorScriptedEventManager::UpdateGauntlet(')+'\n'
fixture += body('game/shared/terror/ZombieBot/Infected/InfectedAlert.cpp','float InfectedAlert::ComputeAcquireDuration(')+'\n'
fixture += body('game/server/terror/Director/DirectorMusicBanks.cpp','int CDirectorMusicBanks::GetMobMusicStartSize(')+'\n'
fixture += body('game/server/terror/Director/DirectorMusicBanks.cpp','int CDirectorMusicBanks::ScanMobApproaching(')+'\n'
fixture += body('game/server/terror/Director/DirectorMusicBanks.cpp','bool CDirectorMusicBanks::ShouldContinueMobMusic(')+'\n'
fixture += r'''
bool has(const char* key){for(auto& k:director.reads)if(k==key)return true;return false;}
void resetReads(){director.reads.clear();}
int main(){
 auto& d=director;d.intensity=.8f;d.m_TempoTimer.Start(2);d.UpdateTempo();assert(d.m_iTempoState==TEMPO_BUILDUP&&!has("IntensityThreshold")&&mesh.clears==0);
 global.curtime=2;resetReads();d.UpdateTempo();assert(d.m_iTempoState==TEMPO_SUSTAIN_PEAK&&d.m_TempoTimer.duration==4&&mesh.clears==1);
 assert(d.reads[d.reads.size()-2]=="SustainPeakMaxTime"&&d.reads.back()=="SustainPeakMinTime");
 global.curtime=6;player.flow=100;d.UpdateTempo();assert(d.m_iTempoState==TEMPO_PEAK_FADE&&d.m_flRelaxStartFlow==100);
 d.m_iTankCount=1;d.intensity=0;player.flow=200;resetReads();d.UpdateTempo();assert(d.m_iTempoState==TEMPO_PEAK_FADE&&!has("IntensityRelaxThreshold"));
 player.flow=201;d.UpdateTempo();assert(d.m_iTempoState==TEMPO_RELAX&&d.m_flRelaxStartFlow==201&&d.m_TempoTimer.duration==15);
 assert(d.reads[d.reads.size()-2]=="RelaxMaxInterval"&&d.reads.back()=="RelaxMinInterval");
 tactical.lead=nullptr;d.m_fFurthestSurvivorFlow=1000;resetReads();d.UpdateTempo();assert(d.m_iTempoState==TEMPO_RELAX&&!has("RelaxMaxFlowTravel"));
 global.curtime=21;resetReads();d.UpdateTempo();assert(d.m_iTempoState==TEMPO_BUILDUP&&has("BuildUpMinInterval")&&!has("RelaxMaxFlowTravel"));
 d.options["LockTempo"]=1;d.m_iTempoState=TEMPO_PEAK_FADE;d.UpdateTempo();assert(d.m_iTempoState==TEMPO_BUILDUP);d.options.clear();
 tactical.lead=&player;d.OnPeakFading();tactical.lead=nullptr;d.m_iTankCount=0;d.UpdateTempo();assert(d.m_iTempoState==TEMPO_RELAX&&d.m_flRelaxStartFlow==-9999);
 CDirectorScriptedEventManager g;g.m_flGauntletCheckpoint=0;g.m_flGauntletBonus=4;d.m_fFurthestSurvivorFlow=10;int resets=d.m_MobSpawnTimer.resets;resetReads();g.UpdateGauntlet();assert(g.m_flGauntletCheckpoint==110&&g.m_flGauntletBonus==0&&d.m_MobSpawnTimer.resets==resets&&!has("GauntletMovementBonus"));
 d.m_fFurthestSurvivorFlow=110;global.curtime+=3;g.UpdateGauntlet();assert(g.m_flGauntletBonus==2);global.curtime+=3;g.UpdateGauntlet();assert(g.m_flGauntletBonus==4);
 global.curtime+=3;resetReads();g.UpdateGauntlet();assert(g.m_flGauntletBonus==5&&d.reads.size()==4&&d.reads[2]=="GauntletMovementBonusMax"&&d.reads[3]=="GauntletMovementBonusMax");
 g.m_eFinaleType=FINALETYPE_NONE;resetReads();g.UpdateGauntlet();assert(d.reads.empty());
 InfectedAlert a;resetReads();randomCalls=0;assert(a.ComputeAcquireDuration(0)==.5f);assert(randomCalls==1&&d.reads.size()==6&&d.reads[0]=="NearAcquireRange"&&d.reads[2]=="NearAcquireRange"&&d.reads[5]=="NearAcquireTime");
 assert(a.ComputeAcquireDuration(700)==3.0f&&a.ComputeAcquireDuration(1800)==5.5f);
 d.options["NearAcquireRange"]=100;d.options["FarAcquireRange"]=300;d.options["NearAcquireTime"]=2;d.options["FarAcquireTime"]=6;assert(a.ComputeAcquireDuration(200)==4);
 randomFraction=0;assert(a.ComputeAcquireDuration(200)==3);randomFraction=1;assert(a.ComputeAcquireDuration(200)==5);randomFraction=.5f;d.options.clear();
 CDirectorMusicBanks banks;d.options["MusicDynamicMobSpawnSize"]=12;assert(banks.ScanMobApproaching(12,&player,false)==-1);assert(banks.ScanMobApproaching(13,&player,false)==2);
 resetReads();assert(banks.ScanMobApproaching(0,&player,true)==3&&d.reads.size()==1&&d.reads[0]=="MusicDynamicMobScanStopSize");
 resetReads();assert(banks.ShouldContinueMobMusic(9,0)&&d.reads.size()==1&&d.reads[0]=="MusicDynamicMobStopSize");
 resetReads();assert(!banks.ShouldContinueMobMusic(8,3)&&d.reads.size()==2);assert(banks.ShouldContinueMobMusic(8,4));
}
'''
with tempfile.TemporaryDirectory(prefix='director_tempo_',dir=ROOT/'porting/tests') as folder:
    p=Path(folder)
    (p/'test.cpp').write_text(fixture)
    (p/'test.cmd').write_text('@echo off\ncall "C:/Program Files/Microsoft Visual Studio/2022/Community/VC/Auxiliary/Build/vcvars64.bat" >nul\ncl /nologo /EHsc test.cpp /Fe:test.exe\nif errorlevel 1 exit /b 1\ntest.exe\n')
    result=subprocess.run(['cmd','/d','/c',str(p/'test.cmd')],cwd=p,capture_output=True,text=True)
    print(result.stdout+result.stderr)
    assert result.returncode==0
print('PASS: production tempo transitions, native read order, gauntlet timers/bonus, acquisition duration and dynamic music admission')
