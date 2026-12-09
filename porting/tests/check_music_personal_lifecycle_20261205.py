"""Execute selected production music methods with deterministic engine adapters."""
from pathlib import Path
import subprocess
import tempfile

ROOT = Path(__file__).resolve().parents[2]
server = (ROOT / 'game/server/terror/Music.cpp').read_text(encoding='utf-8')
client = (ROOT / 'game/client/terror/c_music.cpp').read_text(encoding='utf-8')


def method(text, signature):
    start = text.index(signature)
    opening = text.index('{', start)
    depth, end = 1, opening + 1
    while depth:
        depth += (text[end] == '{') - (text[end] == '}')
        end += 1
    return text[start:end]


stubs = r'''
#include <assert.h>
#include <stdio.h>
#include <string.h>
#define Q_stricmp _stricmp
#define V_stricmp _stricmp
#define V_strnicmp _strnicmp
#define V_strlen strlen
#define V_snprintf snprintf
#define MAX(a,b) ((a)>(b)?(a):(b))
#define MUSIC_EVENT_MAX_NAME 128
#define MUSIC_MAX_LAYERS 8
void Q_strncpy(char *out,const char *in,int n){snprintf(out,n,"%s",in);}
enum {ZOMBIE_CLASS_NONE,ZOMBIE_CLASS_SMOKER,ZOMBIE_CLASS_BOOMER,ZOMBIE_CLASS_HUNTER,ZOMBIE_CLASS_SPITTER,ZOMBIE_CLASS_JOCKEY,ZOMBIE_CLASS_CHARGER,ZOMBIE_CLASS_TANK};
struct Vector {float x,y,z;Vector(float a=0,float b=0,float c=0):x(a),y(b),z(c){} Vector operator+(Vector v)const{return {x+v.x,y+v.y,z+v.z};} Vector operator-(Vector v)const{return {x-v.x,y-v.y,z-v.z};}};
Vector vec3_origin;
struct Rules {int set=2;bool competitive=false;int FastGetSurvivorSet(){return set;}bool HasPlayerControlledZombies(){return competitive;}} rules;
Rules *TerrorGameRules(){return &rules;}
struct MusicEventInfo_t {float flDelayTime=0,flDelayTimeMax=0;char szTagTrack[64]{};};
struct Database {MusicEventInfo_t event;const MusicEventInfo_t *FindEvent(const char *name){return !_stricmp(name,"Event.Down_L4D1")||!_stricmp(name,"Event.SurvivorDeath_L4D1")||!_stricmp(name,"Event.Queued")?&event:nullptr;}} database,*TheMusicDatabase=&database;
bool mapOverride=false;
void BuildTerrorMapMusicEvent(const char*event,char*out,int n){Q_strncpy(out,mapOverride?"Event.Down_Custom":event?event:"",n);}
struct Director{int tanks=0;int GetTankCount(){return tanks;}} director,*TheDirector=&director;
struct Globals{float curtime=100;int maxClients=5;} globals,*gpGlobals=&globals;
struct CVar{float GetFloat(){return 45;}} music_calm_min_interval;
struct CBaseEntity{virtual ~CBaseEntity(){} };
struct CBaseMusic;
struct CTerrorPlayer:CBaseEntity {
    bool alive=true,pummeling=false,m_bTongueChoking=false,spit=false,bile=false,scream=false;
    int type=ZOMBIE_CLASS_NONE; CTerrorPlayer *dom=nullptr;
    bool IsAlive(){return alive;} bool IsDominatedBySpecialInfected(){return dom!=nullptr;}
    CTerrorPlayer* GetSpecialInfectedDominatingMe(){return dom;} int GetZombieClass(){return type;}
    bool IsPummeling(){return pummeling;}bool IsRecentlyHurtBySpit(){return spit;}
    bool IsIT(){return bile;}bool IsScreamAffected(){return scream;}Vector GetAbsOrigin(){return {};}
    bool connected=true,survivor=true;CBaseMusic* music=nullptr;int directStops=0;
    char lastTrack[128]{};float lastFade=0;int lastCommand=-1,lastForce=-1;
    bool IsConnected(){return connected;}bool IsSurvivor(){return survivor;}CBaseMusic*GetMusicEntity(){return music;}
};
CTerrorPlayer* players[6]{};
CTerrorPlayer* UTIL_PlayerByIndex(int i){return players[i];}
CTerrorPlayer* ToTerrorPlayer(CTerrorPlayer*p){return p;}
struct CSingleUserRecipientFilter{CTerrorPlayer*player;CSingleUserRecipientFilter(CTerrorPlayer*p):player(p){}void MakeReliable(){}};
enum {MUSIC_CMD_STOP_TRACK=7,MUSIC_CMD_STOP_EVENT=2};
CTerrorPlayer* recipient=nullptr;int writes=0;
void UserMessageBegin(CSingleUserRecipientFilter&f,const char*){recipient=f.player;writes=0;}
void WRITE_BYTE(int i){if(writes++==0)recipient->lastCommand=i;else recipient->lastForce=i;}
void WRITE_STRING(const char*s){Q_strncpy(recipient->lastTrack,s,sizeof(recipient->lastTrack));}
void WRITE_FLOAT(float f){recipient->lastFade=f;}
void MessageEnd(){++recipient->directStops;recipient=nullptr;}
#define Q_strnicmp _strnicmp
struct CInferno:CBaseEntity{bool IsTouching(Vector,Vector){return false;}};
struct EntList{CBaseEntity *FindEntityByClassname(CBaseEntity*,const char*){return nullptr;}} gEntList;
struct Handle {CTerrorPlayer *value=nullptr;CTerrorPlayer *Get(){return value;}};
struct Timer{int resets=0;void Invalidate(){++resets;}};
struct CBaseMusic {
    bool m_bDead=false,m_bTankActive=true,m_bWitchActive=true,m_bPZAttackActive=true,m_bBacteriaActive=true;
    bool m_bPZAttackChoking=true,m_bPZAttackPummeling=true,m_bSmokerDragPlayed=true,m_bSmokerChokePlayed=true;
    int m_nPZAttackClass=ZOMBIE_CLASS_CHARGER,m_nBacteriaClass=ZOMBIE_CLASS_HUNTER,m_nBacteriaTier=3,m_nWitchMusicState=2;
    float m_flWitchMusicVolume=.5f;bool m_bWitchMusicBride=true;
    bool m_bIncapacitated=true,m_bBleedingOutActive=true,m_bIncapDeathMusicActive=true,m_bLedgeActive=true,m_bLedgeFalling=true,m_bAtmospherePlaying=true;
    int m_nLedgePhase=2,m_iPreviousMusicHealth=100,m_nTeammateCount=3;
    float m_flDamageMusicEnd=100,m_flNearbyCommonsMusic=.9f,m_flMobbedMusicEnd=100,m_flMobbedMusicGain=.8f,m_flNextAtmosphere=0;
    Timer m_WorldScanTimer;Handle m_hOwner;
    int stops=0,resets=0,plays=0,finaleChecks=0,trackStops=0;char last[128]{};float fade=0;bool track=false;
    void StopAllMusic(){++stops;}void ResetMobMusicState(){++resets;}void CheckFinaleState(){++finaleChecks;}
    void PlayEvent(const char*event){++plays;Q_strncpy(last,event,sizeof(last));}
    void StopPlaying(const char*name,float time,bool isTrack){++trackStops;Q_strncpy(last,name,sizeof(last));fade=time;track=isTrack;}
    bool UpdatePersonalDeathState(CTerrorPlayer*);void CheckPZAttackState();void OnBossDefeated(int);
    static void DispatchBossDefeated(int);static void StopPlayingForPlayer(CTerrorPlayer*,const char*,float,bool);
};
template<int N>void V_strcpy_safe(char (&out)[N],const char*in){Q_strncpy(out,in,N);}
float RandomFloat(float a,float){return a;}
enum {SOUND_FROM_WORLD=-1};
struct C_Music {
    struct PendingMusic_t{char event[128];float earliest,target;int masterGuid;bool resolved,positional;Vector origin;int source;};
    struct PendingList{PendingMusic_t data[8];int n=0;int Count(){return n;}PendingMusic_t& operator[](int i){return data[i];}void AddToTail(PendingMusic_t v){data[n++]=v;}} m_PendingMusic;
    struct Layer{bool bPlaying=false,bStopping=false;char szEvent[128]{};}m_Layers[8];
    void QueueMusicEvent(const char*,float,const Vector*,int);int FindLayerByEvent(const char*)const;
};
'''

body = stubs + '\n'.join(method(server, name) for name in (
    'static const char *GetBacteriaAlertTrackForClass(', 'static void ResolveMusicCue(',
    'bool CBaseMusic::UpdatePersonalDeathState(', 'void CBaseMusic::CheckPZAttackState(',
    'void CBaseMusic::OnBossDefeated(', 'void CBaseMusic::StopPlayingForPlayer(',
    'void CBaseMusic::DispatchBossDefeated(', 'void StopTankMusic(')) + '\n' + '\n'.join(method(client, name) for name in (
    'static bool IsMusicCue(', 'void C_Music::QueueMusicEvent(', 'int C_Music::FindLayerByEvent('))

body += r'''
int main(){
    char cue[128];ResolveMusicCue("Event.Down",cue,sizeof(cue));assert(!strcmp(cue,"Event.Down"));
    rules.set=1;ResolveMusicCue("Event.Down",cue,sizeof(cue));assert(!strcmp(cue,"Event.Down_L4D1"));
    ResolveMusicCue("Event.Tank",cue,sizeof(cue));assert(!strcmp(cue,"Event.Tank"));
    mapOverride=true;ResolveMusicCue("Event.Down",cue,sizeof(cue));assert(!strcmp(cue,"Event.Down_Custom"));mapOverride=false;
    assert(IsMusicCue("Event.SurvivorDeath_L4D1","Event.SurvivorDeath"));assert(!IsMusicCue("Event.SurvivorDeathHit_L4D1","Event.SurvivorDeath"));
    CTerrorPlayer victim,attacker;CBaseMusic music;music.m_hOwner.value=&victim;
    assert(!music.UpdatePersonalDeathState(&victim));assert(music.plays==0);
    victim.alive=false;assert(music.UpdatePersonalDeathState(&victim));assert(music.stops==1&&music.plays==1&&music.resets==1);
    assert(!music.m_bTankActive&&!music.m_bWitchActive&&!music.m_bBacteriaActive&&!music.m_bPZAttackActive&&!music.m_bIncapacitated);
    assert(music.m_nWitchMusicState==0&&music.m_flWitchMusicVolume==-1&&music.m_flMobbedMusicGain==0&&music.m_nTeammateCount==0);
    assert(music.UpdatePersonalDeathState(&victim)&&music.plays==1&&music.finaleChecks==2);
    victim.alive=true;assert(!music.UpdatePersonalDeathState(&victim)&&!music.m_bDead&&!music.m_bTankActive);
    victim.alive=false;assert(music.UpdatePersonalDeathState(&victim)&&music.plays==2);victim.alive=true;
    victim.dom=&attacker;attacker.type=ZOMBIE_CLASS_CHARGER;victim.pummeling=false;attacker.pummeling=true;music.CheckPZAttackState();
    assert(music.m_bPZAttackActive&&music.m_bPZAttackPummeling&&music.m_nPZAttackClass==ZOMBIE_CLASS_CHARGER);
    attacker.pummeling=false;music.CheckPZAttackState();assert(!music.m_bPZAttackPummeling&&music.m_bPZAttackActive);
    attacker.type=ZOMBIE_CLASS_SMOKER;victim.m_bTongueChoking=true;music.CheckPZAttackState();assert(music.m_bPZAttackChoking&&!music.m_bPZAttackPummeling);
    victim.dom=nullptr;victim.spit=true;music.CheckPZAttackState();assert(music.m_nPZAttackClass==ZOMBIE_CLASS_SPITTER&&!music.m_bPZAttackChoking);
    victim.spit=false;music.CheckPZAttackState();assert(!music.m_bPZAttackActive);
    music.m_bTankActive=true;director.tanks=2;music.OnBossDefeated(ZOMBIE_CLASS_TANK);assert(music.trackStops==0&&music.m_bTankActive);
    director.tanks=0;music.OnBossDefeated(ZOMBIE_CLASS_TANK);assert(music.trackStops==2&&!music.m_bTankActive&&music.fade==2);
    music.m_bBacteriaActive=true;music.m_nBacteriaClass=ZOMBIE_CLASS_HUNTER;music.OnBossDefeated(ZOMBIE_CLASS_HUNTER);assert(!music.m_bBacteriaActive&&music.trackStops==3&&music.fade==0&&!strcmp(music.last,"HunterAlert"));
    CTerrorPlayer infected,spectator,disconnected,withoutController;
    victim.music=&music;victim.alive=false;infected.survivor=false;spectator.survivor=false;disconnected.connected=false;
    players[1]=&victim;players[2]=&infected;players[3]=&spectator;players[4]=&disconnected;players[5]=&withoutController;
    CBaseMusic::DispatchBossDefeated(ZOMBIE_CLASS_SMOKER);
    assert(music.trackStops==4&&withoutController.directStops==1&&infected.directStops==0&&spectator.directStops==0&&disconnected.directStops==0);
    rules.competitive=true;CBaseMusic::DispatchBossDefeated(ZOMBIE_CLASS_HUNTER);
    assert(music.trackStops==5&&infected.directStops==1&&spectator.directStops==1&&withoutController.directStops==2&&disconnected.directStops==0);
    assert(!strcmp(infected.lastTrack,"HunterAlert")&&infected.lastFade==0&&infected.lastCommand==MUSIC_CMD_STOP_TRACK&&infected.lastForce==0);
    CBaseMusic::DispatchBossDefeated(ZOMBIE_CLASS_NONE);assert(music.trackStops==5&&infected.directStops==1);
    director.tanks=1;StopTankMusic();assert(music.trackStops==5&&infected.directStops==1);
    director.tanks=0;StopTankMusic();assert(music.trackStops==7&&infected.directStops==3&&spectator.directStops==3&&withoutController.directStops==4&&disconnected.directStops==0);
    assert(!strcmp(infected.lastTrack,"tank2")&&infected.lastFade==2&&infected.lastForce==0);
    C_Music local;Vector position(12,34,56);database.event.flDelayTime=2;local.QueueMusicEvent("Event.Queued",10,&position,42);
    assert(local.m_PendingMusic.n==1&&local.m_PendingMusic[0].positional&&local.m_PendingMusic[0].origin.z==56&&local.m_PendingMusic[0].source==42&&local.m_PendingMusic[0].target==12);
    local.QueueMusicEvent("Event.Queued",20,nullptr,SOUND_FROM_WORLD);assert(local.m_PendingMusic.n==1);
    local.m_Layers[0].bPlaying=true;local.m_Layers[0].bStopping=true;V_strcpy_safe(local.m_Layers[0].szEvent,"Event.Down");
    local.m_Layers[1].bPlaying=true;V_strcpy_safe(local.m_Layers[1].szEvent,"Event.Down");assert(local.FindLayerByEvent("Event.Down")==1);
    local.m_Layers[1].bPlaying=false;assert(local.FindLayerByEvent("Event.Down")==0);
    puts("PASS: classic mapping, death-rescue-death, capture state, multiple Tanks, SI exit, Coop/Versus recipient dispatch, direct stop transport, delayed position and retiring layers");
}
'''

# The harness tests the queue payload; verify the consumer retains it too.
timing = method(client, 'void C_Music::UpdateTagTiming(')
assert timing.index('const Vector origin = pending.origin') < timing.index('PlayMusicEvent( name, true, positional ? &origin : NULL, source )')
assert 'MUSIC_PARAM_AFTER_MISSION_END' in timing
assert 'UpdatePersonalDeathState( pOwner )' in method(server, 'void CBaseMusic::UpdateGameMusic(')
assert 'StopPlaying( "Event.SpitterBurn", 1.0f, false )' in server
assert '"autocache_file"' in (ROOT / 'game/shared/terror/music_database.cpp').read_text()
with tempfile.TemporaryDirectory(prefix='music_lifecycle_') as directory:
    path = Path(directory) / 'test.cpp'
    executable = path.with_suffix('.exe')
    path.write_text(body, encoding='utf-8')
    subprocess.run(['clang++', '-std=c++17', str(path), '-o', str(executable)], check=True)
    subprocess.run([str(executable)], check=True)
