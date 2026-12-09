"""Check retail movement constants and execute the extracted production paths."""
from pathlib import Path
import struct
import subprocess
import tempfile

ROOT = Path(__file__).resolve().parents[2]


def read(path):
    return (ROOT / path).read_text(encoding="latin1")


def function(source, signature):
    start = source.index(signature)
    brace = source.index("{", start)
    depth, end = 1, brace + 1
    while depth:
        depth += (source[end] == "{") - (source[end] == "}")
        end += 1
    return source[start:end]


rules = read("game/shared/terror/TerrorGameRules.cpp")
shared = read("game/shared/terror/SharedTerrorPlayer.cpp")
director = read("game/server/terror/Director.cpp")
challenge = read("game/server/terror/Director/DirectorChallengeMode.cpp")
assert 'RecvPropBool( RECVINFO( m_bWaterSlowdownEnabled ) )' in rules
assert 'SendPropBool( SENDINFO( m_bWaterSlowdownEnabled ) )' in rules
assert 'TerrorGameRules()->UpdateDirectorScriptMovementOptions();' in director
assert 'FCVAR_REPLICATED' in read("game/shared/terror/weapons/l4d_support_items.cpp").split('ConVar pain_pills_decay_rate', 1)[1].split(';', 1)[0]
restore = function(challenge, 'void CDirectorChallengeMode::RestoreModeConvars()')
assert restore.index('player->SetHealthBuffer( player->GetHealthBuffer() )') < restore.index('variable.SetValue( entry->GetString() )')

native = Path('C:/ReverseEngineering/L4D2/Steam_Win32_20261127/input/server.dll')
if native.is_file():
    binary = native.read_bytes()
    pe = struct.unpack_from('<I', binary, 0x3c)[0]
    sections = struct.unpack_from('<H', binary, pe + 6)[0]
    optional_size = struct.unpack_from('<H', binary, pe + 20)[0]
    image_base = struct.unpack_from('<I', binary, pe + 24 + 28)[0]
    def native_float(va):
        rva = va - image_base
        for n in range(sections):
            off = pe + 24 + optional_size + 40 * n
            virtual_size, start, raw_size, raw = struct.unpack_from('<IIII', binary, off + 8)
            if start <= rva < start + min(virtual_size, raw_size):
                return struct.unpack_from('<f', binary, raw + rva - start)[0]
        raise AssertionError(hex(va))
    for address, expected in ((0x1068b258, 170), (0x1068b25c, 115), (0x105df6dc, 150), (0x105e0490, 220), (0x1062867c, 85)):
        assert native_float(address) == expected

fixture = r'''
#include <algorithm>
#include <cassert>
#include <cmath>
#include <cstring>
#define MIN(a,b) std::min((a),(b))
#define MAX(a,b) std::max((a),(b))
#define CLIENT_DLL
struct Globals { int maxClients=2; float curtime=0; } globals, *gpGlobals=&globals;
struct ConVar { float v; float GetFloat()const{return v;} void SetValue(float f){v=f;} };
ConVar pain_pills_decay_rate{.27f}, z_ghost_speed{500}, z_gas_speed{210}, z_exploding_speed{175},
 z_screamer_speed{200}, z_scream_move_speed{160}, z_spitter_speed{210}, z_jockey_speed{250},
 z_speed{250}, z_tank_speed_vs{210}, z_tank_speed{210}, tongue_victim_max_speed{100},
 z_jockey_min_mounted_speed{.5f}, adrenaline_run_speed{260}, survivor_limp_health{40};
bool limp=true;
struct ConVarRef { ConVarRef(const char*){} bool GetBool()const{return limp;} };
enum {LIFE_ALIVE, WL_NotInWater, ZOMBIE_CLASS_SMOKER, ZOMBIE_CLASS_BOOMER, ZOMBIE_CLASS_SCREAMER,
 ZOMBIE_CLASS_SPITTER,ZOMBIE_CLASS_JOCKEY,ZOMBIE_CLASS_CHARGER,ZOMBIE_CLASS_TANK};
struct CTerrorGameRules {
 bool m_bWaterSlowdownEnabled=true, competitive=false;
 bool IsWaterSlowdownEnabled()const{return m_bWaterSlowdownEnabled;}
 bool HasPlayerControlledZombies()const{return competitive;}
 void UpdateDirectorScriptMovementOptions();
} rules;
CTerrorGameRules *TerrorGameRules(){return &rules;}
struct CTerrorPlayer {
 bool connected=true, survivor=true, jockey=false, adrenaline=false, dying=false, ghost=false;
 int health=50, water=WL_NotInWater, m_lifeState=LIFE_ALIVE;
 float m_flStamina=0, m_flScreamEndTime=0, injury=1, m_healthBuffer=0, m_healthBufferTime=0;
 bool m_bTongueActive=false,m_bPummeling=false;
 struct { void *Get()const{return nullptr;} } m_tongueOwner;
 bool IsConnected()const{return connected;} bool IsSurvivor()const{return survivor;}
 bool IsGhost()const{return ghost;} bool IsObserver()const{return false;}
 bool IsZombie()const{return !survivor;} int GetZombieClass()const{return ZOMBIE_CLASS_BOOMER;}
 bool IsJockeyVictim()const{return jockey;} bool IsAdrenalineActive()const{return adrenaline;}
 bool IsGoingToDie()const{return dying;} int GetHealth()const{return health;}
 int GetMaxHealth()const{return 100;} float GetTotalHealth()const{return health+GetHealthBuffer();}
 int GetWaterLevel()const{return water;} float GetInjurySpeedScale()const{return injury;}
 float GetHealthBuffer()const; float GetRunTopSpeed()const; float GetRunTopSpeed(bool feetInWater)const;
 void SetHealthBuffer(float f){m_healthBuffer=f;m_healthBufferTime=globals.curtime;}
} players[2];
CTerrorPlayer *UTIL_PlayerByIndex(int i){return &players[i-1];}
CTerrorPlayer *ToTerrorPlayer(CTerrorPlayer *p){return p;}
struct CDirectorChallengeMode {
 int remembered=0; float baseline=0;
 void RememberModeConvar(const char *name){assert(!std::strcmp(name,"pain_pills_decay_rate")); if(!remembered)baseline=pain_pills_decay_rate.GetFloat(); ++remembered;}
} challenge;
struct Director {
 bool hasRate=false, hasWater=false; float rate=0; int water=1;
 float GetScriptValue(const char *key,float fallback){assert(!std::strcmp(key,"TempHealthDecayRate"));return hasRate?rate:fallback;}
 int GetScriptValue(const char *key,int fallback){assert(!std::strcmp(key,"WaterSlowsMovement"));return hasWater?water:fallback;}
 CDirectorChallengeMode *GetChallengeMode(){return &challenge;}
} director, *TheDirector=&director;
'''
fixture += function(shared, 'float CTerrorPlayer::GetHealthBuffer() const') + '\n'
fixture += function(shared, 'float CTerrorPlayer::GetRunTopSpeed() const') + '\n'
fixture += function(shared, 'float CTerrorPlayer::GetRunTopSpeed( bool feetInWater ) const') + '\n'
fixture += function(rules, 'void CTerrorGameRules::UpdateDirectorScriptMovementOptions()') + '\n'
fixture += r'''
int main(){
 auto &p=players[0]; auto &other=players[1];
 p.health=30;p.SetHealthBuffer(50);other.connected=false;other.SetHealthBuffer(20);
 globals.curtime=10;float before=p.GetHealthBuffer();
 director.hasRate=true;director.rate=2;
 rules.UpdateDirectorScriptMovementOptions();
 assert(std::abs(before-p.GetHealthBuffer())<0.0001f);
 assert(p.m_healthBufferTime==10 && other.m_healthBufferTime==0);
 assert(challenge.remembered==1 && challenge.baseline==.27f);
 rules.UpdateDirectorScriptMovementOptions();assert(challenge.remembered==1);
 globals.curtime=15;assert(std::abs(p.GetHealthBuffer()-(before-10))<.0001f);
 director.hasRate=false;rules.UpdateDirectorScriptMovementOptions();assert(pain_pills_decay_rate.GetFloat()==2);
 p.SetHealthBuffer(0);p.health=100;p.water=WL_NotInWater;
 assert(p.GetRunTopSpeed()==220);
 assert(p.GetRunTopSpeed(true)==115);
 p.water=2;assert(p.GetRunTopSpeed()==115);
 assert(p.GetRunTopSpeed(false)==220);
 rules.competitive=true;assert(p.GetRunTopSpeed()==170);
 p.survivor=false;
 assert(p.GetRunTopSpeed(true)==175 && p.GetRunTopSpeed(false)==175);
 p.survivor=true;
 p.health=20;assert(p.GetRunTopSpeed()==150);
 rules.competitive=false;assert(p.GetRunTopSpeed()==115);
 director.hasWater=true;director.water=0;rules.UpdateDirectorScriptMovementOptions();assert(p.GetRunTopSpeed()==150);
 director.hasWater=false;rules.UpdateDirectorScriptMovementOptions();assert(p.GetRunTopSpeed()==115);
 p.jockey=true;rules.competitive=true;assert(p.GetRunTopSpeed()==115);
 p.jockey=false;p.adrenaline=true;assert(p.GetRunTopSpeed()==260);
 p.adrenaline=false;p.dying=true;p.health=1;assert(p.GetRunTopSpeed()==85);
 p.dying=false;p.health=100;p.injury=.4f;assert(p.GetRunTopSpeed()==88);
 p.injury=1;p.water=WL_NotInWater;p.dying=false;p.SetHealthBuffer(0);
 for(int hp=1;hp<=100;++hp){
  p.health=hp;assert(p.GetRunTopSpeed()==(hp<40?150:220));
  p.adrenaline=true;assert(p.GetRunTopSpeed()==260);p.adrenaline=false;
 }
 p.health=1;p.dying=true;assert(p.GetRunTopSpeed()==85);
 p.SetHealthBuffer(39);assert(p.GetRunTopSpeed()==220);
 globals.curtime+=1;assert(p.GetRunTopSpeed()==150);
 p.adrenaline=true;assert(p.GetRunTopSpeed()==260);p.adrenaline=false;
 globals.curtime+=30;assert(p.GetRunTopSpeed()==85);
 limp=false;assert(p.GetRunTopSpeed()==220);limp=true;
}
'''
with tempfile.TemporaryDirectory(prefix='director_movement_', dir=ROOT / 'porting/tests') as folder:
    p = Path(folder)
    (p / 'test.cpp').write_text(fixture)
    (p / 'test.cmd').write_text('@echo off\ncall "C:/Program Files/Microsoft Visual Studio/2022/Community/VC/Auxiliary/Build/vcvars64.bat" >nul\ncl /nologo /EHsc test.cpp /Fe:test.exe\nif errorlevel 1 exit /b 1\ntest.exe\n')
    result = subprocess.run(['cmd', '/d', '/c', str(p / 'test.cmd')], cwd=p, capture_output=True, text=True)
    print(result.stdout + result.stderr)
    assert result.returncode == 0
print('PASS: native movement constants, replicated options, and compiled health/speed fixture')
