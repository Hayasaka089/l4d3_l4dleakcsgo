"""Executable native ghost-clock and spawn-behind regression; no game build.

Compiles numeric production functions extracted verbatim from TerrorPlayer.cpp
and ZombieManager.cpp and ties each runtime call to the raw retail ELF.
"""
from pathlib import Path
import struct
import subprocess
import tempfile

ROOT = Path(__file__).resolve().parents[2]
PLAYER = (ROOT / "game/server/terror/TerrorPlayer.cpp").read_text(encoding="latin1")
HEADER = (ROOT / "game/server/terror/TerrorPlayer.h").read_text(encoding="latin1")
MANAGER = (ROOT / "game/server/terror/ZombieManager.cpp").read_text(encoding="latin1")
ELF = Path("C:/ReverseEngineering/L4D2/Server/Binary/server.so").read_bytes()
WIN32 = Path("C:/ReverseEngineering/L4D2/Steam_Win32_20261127/input/server.dll").read_bytes()


def body(source, signature):
    start = source.index(signature)
    begin = source.index("{", start)
    end, nesting = begin + 1, 1
    while nesting:
        nesting += (source[end] == "{") - (source[end] == "}")
        end += 1
    return source[start:end]


def native_call(address, target, key):
    assert ELF[address] == 0xE8
    assert address + 5 + struct.unpack_from("<i", ELF, address + 1)[0] == target
    assert key in ELF


# Ghidra's ELF addresses are rebased by 0x10000 in server.so_ALL_decompiled.cpp.
for call, target, name in (
    (0x9B6BFB, 0x868C20, b"ZombieGhostDelayMin\0"),
    (0x9B6C23, 0x868C20, b"ZombieGhostDelayMax\0"),
    (0x9B6D0B, 0x868C20, b"TankRunSpawnDelay\0"),
    (0xA4E0C8, 0x868C20, b"SpawnBehindSurvivorsDistance\0"),
    (0xA4E109, 0x868C20, b"SpawnBehindSurvivorsDistance\0"),
):
    native_call(call, target, name)

# 0x9b6c9c..0x9b6cb6: population ratio, multiplication, max/min and subtraction.
assert ELF[0x9B6C9C:0x9B6CA4] == bytes.fromhex("f30f5ecaf30f59cb")
assert ELF[0x9B6CA4:0x9B6CA9] == bytes.fromhex("f30f5f482c")
assert ELF[0x9B6CA9:0x9B6CAD] == bytes.fromhex("f30f5cd9")
native_call(0x9B6C40, 0x868DA0, b"ZombieGhostDelayMax\0")
native_call(0x9B6C68, 0x867F20, b"ZombieGhostDelayMin\0")
native_call(0x867F83, 0x41DD80, b"ZombieGhostDelayMin\0")
assert ELF[0x9B6C79:0x9B6C7C] == bytes.fromhex("ff5230")
assert ELF[0x86CC1A:0x86CC1D] == bytes.fromhex("ff5030")
assert ELF[0x41DDC8:0x41DDD2] == bytes.fromhex("ff907807000084c075d6")
assert struct.unpack_from("<f", ELF, 0xBEA9C4)[0] == 3.0
assert ELF[0x9B6D36:0x9B6D42] == bytes.fromhex("f30f5c45a40f2f05c4a9be00")
native_call(0x9B6FCB, 0x862AD0, b"ZombieGhostDelayMin\0")
# 0xa4de63 jump table: case 1 goes to the script-adjusted branch 0xa4e068.
assert struct.unpack_from("<I", ELF, 0xD1B6CC + 4)[0] == 0xA4E068
assert ELF[0xA4E0D0:0xA4E0E3].endswith(bytes.fromhex("f30f5cce0f2fc8"))
for address, literal in ((0xD058F3, b"20\0"), (0xC92420, b"30\0"),
                         (0xC7B375, b"15\0"), (0xBFA5C4, b"0\0")):
    assert ELF[address:address + len(literal)] == literal

ghost_schedule = body(PLAYER, "\nstatic float TerrorVersusRespawnDelay( CTerrorPlayer *player, float *deferredDelay )\n{")
for token in (
    'GetScriptValue( "ZombieGhostDelayMin", z_ghost_delay_min.GetFloat() )',
    'GetScriptValue( "ZombieGhostDelayMax", z_ghost_delay_max.GetFloat() )',
    'NativeGhostDistanceDelay(', 'NativeGhostPopulationDelay(',
    'GetScriptValue( "TankRunSpawnDelay", tank_run_spawn_delay.GetFloat() )',
    'GetMaxSpecials()',
    'player->GetScrimmageSphereRadius()',
    'player->GetScrimmageSphereCenter()',
    '!TerrorGameRules()->IsSurvivalMode()',
):
    assert token in ghost_schedule, token
assert PLAYER.count("ScheduleGhostRespawn();") == 4
assert "void ScheduleGhostRespawn();" in HEADER
assert 'TerrorVersusRespawnDelay( this, &deferredDelay )' in PLAYER
reservation = body(PLAYER, "void CTerrorPlayer::SetBecomeGhostAt(")
assert 'CreateEvent( "ghost_spawn_time" )' not in reservation
clock_reservation = body(PLAYER, "void CTerrorPlayer::ScheduleGhostRespawn(")
assert 'event->SetInt( "spawntime"' in clock_reservation
assert clock_reservation.index('SetBecomeGhostAt( gpGlobals->curtime + respawnDelay );', clock_reservation.index('return;', clock_reservation.index('if ( m_flBecomeGhostAt >= 0.0f )'))) < clock_reservation.index('DelayNextGhostWave( deferredDelay )') < clock_reservation.index('CreateEvent( "ghost_spawn_time" )')
assert 'm_flBecomeGhostAt >= 0.0f' in clock_reservation
assert 'TheDirector->DelayNextGhostWave( deferredDelay )' in clock_reservation
gate = body(PLAYER, "bool CTerrorPlayer::CanBecomeGhost(")
assert "gpGlobals->curtime > m_flBecomeGhostAt" in gate

spawn_think = body(PLAYER, "void CTerrorPlayer::OnPreThinkGhostState()")
assert "const bool requestedSpawn = ( m_afButtonPressed & IN_ATTACK ) && !( m_afButtonPressed & IN_USE );" in spawn_think
assert spawn_think.index("if ( checkSpawnClock || requestedSpawn )") < spawn_think.index("state |= locationSpawnState()")
assert spawn_think.index("state |= locationSpawnState()") < spawn_think.index("MaterializeFromGhost();")
assert "if ( checkSpawnClock && m_ghostSpawnClockMaxDelay <= 0" in spawn_think
assert "else if ( checkSpawnClock && m_ghostSpawnClockCurrentDelay > 0" in spawn_think
leave = body(PLAYER, "void CTerrorPlayer::OnLeaveGhostState()")
assert "m_nGhostAttackButtons = m_nButtons & ( IN_ATTACK | IN_ATTACK2 );" in leave

# Windows 103102a0 produces these exact personal fields; FUN_102c8dd0
# consumes the radius/timestamp and the two scrimmage-creep ConVars.
assert b'z_scrimmage_creep_delay\0' in WIN32
assert b'z_scrimmage_creep_rate\0' in WIN32
assert WIN32[0x2C81D0:0x2C81DC] == bytes.fromhex('558bec51f30f10912c2c0000')
assert bytes.fromhex('f30f1089242c0000') in WIN32[0x2C81D0:0x2C8200]
assert bytes.fromhex('8b0daca98410') in WIN32[0x2C81D0:0x2C8210]
assert bytes.fromhex('8b15f4a98410') in WIN32[0x2C81D0:0x2C8228]
for source_field in (
    'm_scrimmageSphereCenter', 'm_scrimmageSphereInitialRadius',
    'm_scrimmageStartTime', 'm_scrimmageType',
):
    assert source_field in HEADER, source_field
personal_radius = body(PLAYER, 'float CTerrorPlayer::GetScrimmageSphereRadius() const')
for token in ('m_scrimmageStartTime > 0.0f', 'z_scrimmage_creep_delay.GetFloat()',
              'z_scrimmage_creep_rate.GetFloat()', 'MAX( 10.0f, m_scrimmageSphereInitialRadius'):
    assert token in personal_radius, token
tank_started = body(PLAYER, 'void CTerrorPlayer::OnZombieSpawned(')
tank_ended = body(PLAYER, 'void CTerrorPlayer::OnZombieDied(')
assert 'm_scrimmageStartTime = 0.0f' in tank_started
assert 'm_scrimmageStartTime = gpGlobals->curtime - z_scrimmage_creep_delay.GetFloat()' in tank_ended

selection = body(MANAGER, "void ZombieManager::ProcessPendingMobs(")
assert 'GetScriptValue( "SpawnBehindSurvivorsDistance"' in selection
assert "NativeBehindSurvivorFlow(" in selection
assert "scriptedBehind && area->GetFlow() <= behindFlow" in selection
assert "scriptedBehind ? behindFlow : flFurthestFlow" in selection

functions = "\n".join((
    body(PLAYER, "static float NativeGhostPopulationDelay("),
    body(PLAYER, "static float NativeGhostDistanceDelay("),
    body(MANAGER, "static float NativeBehindSurvivorFlow("),
))
full_scheduler = "\n".join((body(PLAYER, "static float NativeGhostRunnerFlow("),
    body(PLAYER, "static bool NativeGhostRunnerEligible("),
    body(PLAYER, "static float NativeGhostRunnerDelay("), ghost_schedule))

fixture = r'''
#include <cassert>
#include <cmath>
#include <cstring>
#define MAX(a,b) ((a) > (b) ? (a) : (b))
static float clamp(float v,float a,float b) { return v<a?a:v>b?b:v; }
struct Vector {
  float x=0,y=0,z=0;
  Vector operator-(const Vector &b) const { return {x-b.x,y-b.y,z-b.z}; }
  float Length() const { return std::sqrt(x*x+y*y+z*z); }
  float LengthSqr() const { return x*x+y*y+z*z; }
};
struct CNavArea {virtual ~CNavArea()=default;};
struct TerrorNavArea:CNavArea {float flow=0;float GetFlow(){return flow;}};
struct Box {
  Vector lo{},hi{};
  void WorldSpaceAABB(Vector *a, Vector *b) const { *a=lo; *b=hi; }
};
struct CTerrorPlayer {
  bool zombie=true,bot=false,ghost=false,alive=false;
  bool connected=true,incap=false,hanging=false,dominated=false;
  int hp=100;float buffer=0;CNavArea* area=nullptr;
  int cls=0;
  int resizeCalls=0,updateCalls=0;
  float m_flBecomeGhostAt=-1.0f;
  int m_ghostSpawnState=0;
  float m_scrimmageSphereInitialRadius=200, m_scrimmageStartTime=0.0f;
  int m_scrimmageType=0;
  Vector position{};
  Vector scrimmageCenter{};
  Box box{};
  bool IsZombie() const { return zombie; }
  bool IsBot() const { return bot; }
  bool IsGhost() const { return ghost; }
  bool IsAlive() const { return alive; }
  bool IsConnected() const { return connected; }
  bool IsSurvivor() const { return !zombie; }
  bool IsIncapacitated() const { return incap; }
  bool IsHangingFromLedge() const { return hanging; }
  bool IsDominatedBySpecialInfected() const { return dominated; }
  int GetHealth() const { return hp; }
  float GetHealthBuffer() const { return buffer; }
  CNavArea* GetLastKnownArea() const { return area; }
  int GetZombieClass() const { return cls; }
  int GetUserID() const { return 42; }
  const Vector &GetAbsOrigin() const { return position; }
  Box *CollisionProp() { return &box; }
  int GetScrimmageType() const { return m_scrimmageType; }
  const Vector &GetScrimmageSphereCenter() const { return scrimmageCenter; }
  float GetScrimmageSphereRadius() const;
  void SetBecomeGhostAt(float time);
  void ScheduleGhostRespawn();
  bool CanBecomeGhost(bool spawn);
  void ResizeScrimmageSphere() { ++resizeCalls; m_scrimmageStartTime=100; }
  void UpdateLineOfScrimmage() { ++updateCalls; }
  void OnZombieSpawned(CTerrorPlayer *player);
  void OnZombieDied(CTerrorPlayer *player);
};
enum { ZOMBIE_CLASS_TANK = 8 };
struct Tactical {
  CTerrorPlayer *target=nullptr;
  float distance=0;
  CTerrorPlayer *GetClosestSurvivor(const Vector &,float *out) const {
    *out=distance;
    return target;
  }
};
struct Challenge {
  bool tankRun=false;
  bool TankRun() const { return tankRun; }
};
using CDirectorChallengeMode=Challenge;
enum {FINALETYPE_NONE=5};
struct Scripted {bool respawn=false;bool IsSpecialRespawnActive(){return respawn;}};
struct Director {
  Tactical *tactical=nullptr;
  Challenge challenge{};
  int maxPlayers=4;
  int tanks=0,witches=0,finale=FINALETYPE_NONE;Scripted scripted;
  int GetTankCount(){return tanks;}int GetWitchCount(){return witches;}
  int GetFinaleType(){return finale;}Scripted* GetScriptedEventManager(){return &scripted;}
  float interval=25, countdown=200;
  float minValue=20, maxValue=30, tankValue=15;
  float postponed=0;
  int postponements=0;
  float GetScriptValue(const char *key,float fallback) const {
    if (!std::strcmp(key,"ZombieGhostDelayMin")) return minValue;
    if (!std::strcmp(key,"ZombieGhostDelayMax")) return maxValue;
    if (!std::strcmp(key,"TankRunSpawnDelay")) return tankValue;
    return fallback;
  }
  float GetSpecialSpawnInterval() const { return interval; }
  float GetSpecialSlotCountdownTime() const { return countdown; }
  Tactical *GetTacticalServices() const { return tactical; }
  int GetMaxSpecials() const { return maxPlayers; }
  const Challenge *GetChallengeMode() const { return &challenge; }
  void DelayNextGhostWave(float seconds) { postponed+=seconds; ++postponements; }
};
struct Rules {
  bool playerZombies=true,survival=false,escaped=false;
  float roundEnd=0;
  bool HasPlayerControlledZombies() const { return playerZombies; }
  bool IsSurvivalMode() const { return survival; }
  bool IsFinaleEscapeCommitted() const { return escaped; }
  float GetRoundEndTime() const { return roundEnd; }
};
struct ConVar {
  float value;
  float GetFloat() const { return value; }
  bool GetBool() const { return value != 0; }
};
ConVar DirectorNoSpecials{0};
ConVar versus_special_respawn_interval{20},z_ghost_delay_min{20},z_ghost_delay_max{30};
ConVar z_ghost_delay_minspawn{3},tank_run_spawn_delay{15};
ConVar z_ghost_runner_spawn_multiplier{.5f},z_ghost_runner_spawn_multiplier_dist{3000};
ConVar z_scrimmage_creep_delay{30},z_scrimmage_creep_rate{50};
Rules rules;
Rules *TerrorGameRules() { return &rules; }
Director *TheDirector=nullptr;
struct Globals { int maxClients=0; float curtime=100; } globals,*gpGlobals=&globals;
CTerrorPlayer* roster[8]={};
CTerrorPlayer* UTIL_PlayerByIndex(int n) { return roster[n-1]; }
CTerrorPlayer* ToTerrorPlayer(CTerrorPlayer *p) { return p; }
struct IGameEvent { int userid=0,spawntime=0;
  void SetInt(const char *key,int value) {
    if (!std::strcmp(key,"userid")) userid=value;
    if (!std::strcmp(key,"spawntime")) spawntime=value;
  }
};
struct Manager { int events=0; IGameEvent event{};
  IGameEvent *CreateEvent(const char*) { ++events; return &event; }
  int observedPostponements=0;
  void FireEvent(IGameEvent *) { observedPostponements=TheDirector->postponements; }
};
Manager manager,*gameeventmanager=&manager;
'''+functions+'\n'+full_scheduler+'\n'+personal_radius+'\n'+reservation+'\n'+clock_reservation+'\n'+gate+'\n'+tank_started+'\n'+tank_ended+r'''
int main() {
  float deferred=-1;
  assert(NativeGhostDistanceDelay(0,200,30,20)==30);
  assert(NativeGhostDistanceDelay(100,200,30,20)==25);
  assert(NativeGhostDistanceDelay(210,200,30,20)==20);
  assert(NativeGhostDistanceDelay(-50,200,30,20)==30);
  assert(NativeGhostDistanceDelay(0,0,30,20)==30);
  assert(NativeGhostDistanceDelay(50,0,30,20)==20);
  assert(NativeGhostPopulationDelay(30,4,4,3,&deferred)==30 && deferred==0);
  assert(NativeGhostPopulationDelay(30,2,4,3,&deferred)==15 && deferred==15);
  assert(NativeGhostPopulationDelay(30,0,4,3,&deferred)==3 && deferred==27);
  assert(NativeGhostPopulationDelay(30,4,0,3,&deferred)==30 && deferred==0);
  assert(NativeGhostPopulationDelay(30,5,4,3,&deferred)==30 && deferred==0);
  assert(NativeBehindSurvivorFlow(2000,0)==2000);
  assert(NativeBehindSurvivorFlow(2000,250)==1750);
  assert(NativeBehindSurvivorFlow(200,500)==0);
  assert(NativeBehindSurvivorFlow(2000,-50)==2050);
  Director director;
  CTerrorPlayer player;
  TheDirector=nullptr;
  assert(TerrorVersusRespawnDelay(&player,&deferred)==20 && deferred==0);
  TheDirector=&director;
  rules.playerZombies=false;
  assert(TerrorVersusRespawnDelay(&player,&deferred)==20 && deferred==0);
  rules.playerZombies=true;
  CTerrorPlayer first,second,third,fourth;
  roster[0]=&first; roster[1]=&second; roster[2]=&third; roster[3]=&fourth;
  gpGlobals->maxClients=4;
  assert(TerrorVersusRespawnDelay(&player,&deferred)==30);  // non-Survival maximum fallback
  fourth.bot=true;
  assert(TerrorVersusRespawnDelay(&player,&deferred)==22.5f && deferred==7.5f);
  fourth.bot=false;
  Tactical tactical;
  CTerrorPlayer survivor;
  tactical.target=&survivor;
  director.tactical=&tactical;
  player.m_scrimmageType=2;
  tactical.distance=0;
  assert(TerrorVersusRespawnDelay(&player,&deferred)==30);
  tactical.distance=100;
  assert(TerrorVersusRespawnDelay(&player,&deferred)==25);
  tactical.distance=200;
  assert(TerrorVersusRespawnDelay(&player,&deferred)==20);
  rules.survival=true;
  assert(TerrorVersusRespawnDelay(&player,&deferred)==25); // survival bypasses personal sphere
  rules.survival=false;
  tactical.distance=0;
  director.minValue=10; director.maxValue=50;
  assert(TerrorVersusRespawnDelay(&player,&deferred)==50); // VScript override
  gpGlobals->maxClients=2;
  assert(TerrorVersusRespawnDelay(&player,&deferred)==25 && deferred==25);
  director.challenge.tankRun=true;
  director.tankValue=12;
  assert(TerrorVersusRespawnDelay(&player,&deferred)==12 && deferred==25);
  director.challenge.tankRun=false;
  gpGlobals->maxClients=0;
  assert(TerrorVersusRespawnDelay(&player,&deferred)==3); // floor from native CVar

  CTerrorPlayer lead,other,thirdSurvivor;TerrorNavArea leadArea,otherArea,thirdArea;
  lead.zombie=other.zombie=thirdSurvivor.zombie=false;
  lead.alive=other.alive=thirdSurvivor.alive=true;
  lead.area=&leadArea;other.area=&otherArea;thirdSurvivor.area=&thirdArea;
  leadArea.flow=4000;otherArea.flow=1000;thirdArea.flow=500;
  lead.position={1200,0,0};other.position={0,0,0};thirdSurvivor.position={-100,0,0};
  roster[0]=&lead;roster[1]=&other;roster[2]=&thirdSurvivor;gpGlobals->maxClients=3;
  assert(NativeGhostRunnerDelay(30)==15);
  assert(NativeGhostRunnerDelay(4)==3);
  otherArea.flow=1000.01f;assert(NativeGhostRunnerDelay(30)==30);otherArea.flow=1000;
  lead.position.x=1199;assert(NativeGhostRunnerDelay(30)==30);lead.position.x=1200;
  other.hp=5;thirdSurvivor.hp=5;assert(NativeGhostRunnerDelay(30)==30);
  other.buffer=.1f;assert(NativeGhostRunnerDelay(30)==15);
  lead.hanging=true;assert(NativeGhostRunnerDelay(30)==30);lead.hanging=false;
  other.dominated=true;thirdSurvivor.incap=true;assert(NativeGhostRunnerDelay(30)==30);
  other.dominated=thirdSurvivor.incap=false;
  director.tanks=1;assert(NativeGhostRunnerDelay(30)==30);director.tanks=0;
  director.witches=1;assert(NativeGhostRunnerDelay(30)==30);director.witches=0;
  director.finale=0;assert(NativeGhostRunnerDelay(30)==30);director.finale=FINALETYPE_NONE;
  director.scripted.respawn=true;assert(NativeGhostRunnerDelay(30)==30);director.scripted.respawn=false;
  z_ghost_runner_spawn_multiplier.value=0;assert(NativeGhostRunnerDelay(30)==30);
  z_ghost_runner_spawn_multiplier.value=.25f;assert(NativeGhostRunnerDelay(30)==7.5f);
  z_ghost_runner_spawn_multiplier_dist.value=3100;assert(NativeGhostRunnerDelay(30)==30);
  z_ghost_runner_spawn_multiplier.value=.5f;z_ghost_runner_spawn_multiplier_dist.value=3000;
  roster[0]=&first;roster[1]=&second;roster[2]=&third;roster[3]=&fourth;gpGlobals->maxClients=0;

  player.m_scrimmageSphereInitialRadius=200;
  player.m_scrimmageStartTime=0;
  assert(player.GetScrimmageSphereRadius()==200);
  player.m_scrimmageStartTime=90;
  gpGlobals->curtime=100;
  assert(player.GetScrimmageSphereRadius()==200); // 30s grace
  gpGlobals->curtime=121;
  assert(player.GetScrimmageSphereRadius()==150); // 1s * 50 creep rate
  gpGlobals->curtime=140;
  assert(player.GetScrimmageSphereRadius()==10); // retail floor
  player.m_scrimmageStartTime=0;
  player.m_scrimmageSphereInitialRadius=200;
  gpGlobals->curtime=100;
  director.minValue=20; director.maxValue=30;
  gpGlobals->maxClients=2;
  tactical.distance=100;
  player.m_flBecomeGhostAt=-1;
  player.ScheduleGhostRespawn();
  assert(player.m_flBecomeGhostAt==112.5f); // 25s personal, population half
  assert(manager.events==1 && manager.event.userid==42 && manager.event.spawntime==12);
  assert(director.postponements==1 && director.postponed==12.5f);
  assert(manager.observedPostponements==1);
  player.ScheduleGhostRespawn();
  assert(manager.events==1 && director.postponements==1); // never double reserve
  // Six seconds of death camera must not defer the existing reservation.
  gpGlobals->curtime=106;
  player.ScheduleGhostRespawn();
  assert(player.m_flBecomeGhostAt==112.5f&&manager.events==1&&director.postponements==1);
  gpGlobals->curtime=100;
  // Native deadline comparison is strict >3 seconds, never postpones an
  // existing reservation and never defers the shared slot a second time.
  player.m_flBecomeGhostAt=115.5f;
  player.ScheduleGhostRespawn();
  assert(player.m_flBecomeGhostAt==115.5f);
  player.m_flBecomeGhostAt=115.75f;
  player.ScheduleGhostRespawn();
  assert(player.m_flBecomeGhostAt==112.5f);
  player.m_flBecomeGhostAt=105;
  player.ScheduleGhostRespawn();
  assert(player.m_flBecomeGhostAt==105);
  assert(manager.events==1 && director.postponements==1);
  player.m_flBecomeGhostAt=-1;
  director.challenge.tankRun=true;
  player.ScheduleGhostRespawn();
  assert(player.m_flBecomeGhostAt==112.0f); // override controls reserved deadline
  assert(director.postponements==2 && director.postponed==25.0f);
  player.m_flBecomeGhostAt=-1;
  rules.escaped=true;player.ScheduleGhostRespawn();
  assert(player.m_flBecomeGhostAt==-1 && director.postponements==2);
  rules.escaped=false;rules.roundEnd=1;player.ScheduleGhostRespawn();
  assert(player.m_flBecomeGhostAt==-1 && director.postponements==2);
  rules.roundEnd=0;player.ghost=true;player.ScheduleGhostRespawn();
  assert(player.m_flBecomeGhostAt==-1 && director.postponements==2);
  player.ghost=false;director.challenge.tankRun=false;
  gpGlobals->maxClients=4;player.ScheduleGhostRespawn();
  assert(player.m_flBecomeGhostAt==125 && director.postponements==3 && director.postponed==25);
  gpGlobals->curtime=125;
  assert(!player.CanBecomeGhost(true));
  gpGlobals->curtime=125.01f;
  assert(player.CanBecomeGhost(true));
  player.zombie=false;player.m_ghostSpawnState=1;
  assert(!player.CanBecomeGhost(true)&&player.m_flBecomeGhostAt==-1&&player.m_ghostSpawnState==0);
  player.zombie=true;player.bot=true;player.m_ghostSpawnState=2;player.m_flBecomeGhostAt=140;
  assert(!player.CanBecomeGhost(true)&&player.m_flBecomeGhostAt==-1&&player.m_ghostSpawnState==2);
  player.bot=false;player.alive=true;player.m_flBecomeGhostAt=140;player.ScheduleGhostRespawn();
  assert(player.m_flBecomeGhostAt==-1&&director.postponements==3&&manager.events==3);
  player.alive=false;player.m_flBecomeGhostAt=140;rules.roundEnd=1;player.ScheduleGhostRespawn();
  assert(player.m_flBecomeGhostAt==-1&&director.postponements==3);rules.roundEnd=0;
  DirectorNoSpecials.value=1;player.m_flBecomeGhostAt=140;
  player.ScheduleGhostRespawn();
  assert(player.m_ghostSpawnState==1&&player.m_flBecomeGhostAt==-1&&manager.events==3&&director.postponements==3);
  assert(!player.CanBecomeGhost(false));player.ScheduleGhostRespawn();
  assert(manager.events==3&&director.postponements==3);
  DirectorNoSpecials.value=0;player.ScheduleGhostRespawn();
  assert(player.m_ghostSpawnState==0&&player.m_flBecomeGhostAt>gpGlobals->curtime&&manager.events==4&&director.postponements==4&&manager.observedPostponements==4);
  player.ScheduleGhostRespawn();assert(manager.events==4&&director.postponements==4);
  gpGlobals->curtime=100;

  player.m_scrimmageType=2;
  CTerrorPlayer tank;
  tank.cls=ZOMBIE_CLASS_TANK;
  player.OnZombieSpawned(&tank);
  assert(player.resizeCalls==1 && player.m_scrimmageStartTime==0);
  player.OnZombieDied(&tank);
  assert(player.resizeCalls==2 && player.m_scrimmageStartTime==70);
  player.m_scrimmageType=1;
  player.OnZombieSpawned(&tank);
  assert(player.updateCalls==1);
  tank.cls=0;
  player.OnZombieDied(&tank);
  assert(player.updateCalls==1);
}
'''
with tempfile.TemporaryDirectory(prefix="native_ghost_clock_") as temporary:
    source = Path(temporary) / "clock.cpp"
    executable = Path(temporary) / "clock.exe"
    source.write_text(fixture)
    subprocess.run(["C:/Program Files/LLVM/bin/clang++.exe", "-std=c++17",
                    "-D_ALLOW_COMPILER_AND_STL_VERSION_MISMATCH",
                    "-Wall", "-Wextra", "-Werror", str(source), "-o", str(executable)], check=True)
    subprocess.run([str(executable)], check=True)
print("PASS: native ghost clock and spawn-behind branch bytes, script consumers, production numeric paths executable")
