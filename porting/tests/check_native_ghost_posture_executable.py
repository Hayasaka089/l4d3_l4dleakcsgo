"""Native posture calls plus executable shared player/movement regression."""
from pathlib import Path
import subprocess,tempfile
import pefile
ROOT=Path(__file__).resolve().parents[2]
pe=pefile.PE(r'C:\Program Files (x86)\Steam\steamapps\common\Left 4 Dead 2\left4dead2\bin\server.dll')
base=pe.OPTIONAL_HEADER.ImageBase
for va,hexbytes in [(0x102d53b8,'e8c34affff'),(0x102d5404,'e8674bffff'),(0x102c9f12,'8b0d74ca8410d9412c'),(0x102c9f8c,'a14ccb8410d9402c')]:
    b=bytes.fromhex(hexbytes); assert pe.get_data(va-base,len(b))==b,hex(va)
def body(path,signature):
    s=(ROOT/path).read_text(encoding='latin1'); a=s.index(signature); i=s.index('{',a); depth=1; j=i+1
    while depth:
        depth+=(s[j]=='{')-(s[j]=='}'); j+=1
    return s[a:j]
shared='game/shared/terror/SharedTerrorPlayer.cpp'
move='game/shared/terror/terrorgamemovement.cpp'
cpp=r'''
#include <assert.h>
#include <stdio.h>
#define MIN(a,b) ((a)<(b)?(a):(b))
enum {WL_NotInWater=0, IN_DUCK=4, IN_SPEED=0x20000, FL_DUCKING=2, MOVETYPE_NOCLIP=8, LIFE_ALIVE=0, ZOMBIE_CLASS_HUNTER=3,ZOMBIE_CLASS_TANK=8,ZOMBIE_CLASS_BOOMER=2,ZOMBIE_CLASS_SMOKER=1};
struct Var{float v;float GetFloat() const{return v;}bool GetBool() const{return v!=0;}} z_walk_speed{85},z_crouch_speed{75},z_tank_walk_speed{100},survivor_crouch_speed{75},survivor_fumes_walk_speed{60},survivor_limp_walk_speed{70};
struct ConVarRef:Var{ConVarRef(const char*):Var{1}{}};
struct CBaseAbility{float GetSpeedOverride()const{return -1;}};
struct CTerrorPlayer {int m_lifeState=0,m_nButtons=0,flags=0,cls=1,movetype=2;bool ghost=true,zombie=true,observer=false,incap=false,m_bIsCharging=false,m_duckUntilOnGround=false;float m_flStamina=0,run=450;struct{bool m_bDucking=false;}m_Local;
 int GetWaterLevel()const{return WL_NotInWater;}bool IsSurvivor()const{return !zombie;}bool IsGhost()const{return ghost;}bool IsZombie()const{return zombie;}bool IsObserver()const{return observer;}bool IsIncapacitated()const{return incap;}bool IsJockeyVictim()const{return false;}bool GetStaggerDir()const{return false;}bool IsAdrenalineActive()const{return false;}bool IsGoingToDie()const{return false;}bool CanCrawl()const{return false;}bool IsAbleToMove()const{return true;}int GetZombieClass()const{return cls;}int GetFlags()const{return flags;}int GetMoveType()const{return movetype;}bool GetGroundEntity()const{return true;}int GetHealth()const{return 100;}float GetHealthBuffer()const{return 0;}float GetInjurySpeedScale()const{return 1;}float GetRunTopSpeed(bool=false)const{return run;}float GetCrawlTopSpeed()const{return 0;}const CBaseAbility*GetCustomAbility()const{return 0;}
 float GetWalkTopSpeed()const;float GetCrouchTopSpeed()const;float GetPlayerMaxSpeed();float GetPlayerMaxSpeed(bool);};
struct Move{int m_nButtons=0;float m_flMaxSpeed=450;};struct CTerrorGameMovement{CTerrorPlayer *m_pTerrorPlayer,*m_pCSPlayer,*player;Move*mv;void ApplyPostureSpeed();};
SHARED
MOVE
int main(){CTerrorPlayer p;Move m;CTerrorGameMovement g{&p,&p,&p,&m};
 assert(p.GetPlayerMaxSpeed()==450);p.m_nButtons=IN_SPEED;assert(p.GetPlayerMaxSpeed()==85);p.m_nButtons=IN_DUCK|IN_SPEED;assert(p.GetPlayerMaxSpeed()==75);p.m_nButtons=0;p.flags=FL_DUCKING;assert(p.GetPlayerMaxSpeed()==75);p.flags=0;
 p.m_flStamina=3000;m.m_nButtons=IN_SPEED;g.ApplyPostureSpeed();assert(m.m_flMaxSpeed==85);m.m_flMaxSpeed=450;m.m_nButtons=IN_DUCK;g.ApplyPostureSpeed();assert(m.m_flMaxSpeed==75);m.m_flMaxSpeed=450;m.m_nButtons=0;g.ApplyPostureSpeed();assert(m.m_flMaxSpeed==450);
 p.ghost=false;m.m_flMaxSpeed=250;g.ApplyPostureSpeed();assert(m.m_flMaxSpeed==1);p.m_bIsCharging=true;m.m_flMaxSpeed=500;m.m_nButtons=IN_DUCK;g.ApplyPostureSpeed();assert(m.m_flMaxSpeed==500);puts("PASS: native posture branches, ghost movement/prediction cap, materialized fatigue and charge preserved");}
'''.replace('SHARED','\n'.join(body(shared,s) for s in ['float CTerrorPlayer::GetWalkTopSpeed() const','float CTerrorPlayer::GetCrouchTopSpeed() const','float CTerrorPlayer::GetPlayerMaxSpeed()', 'float CTerrorPlayer::GetPlayerMaxSpeed( bool feetInWater )'])).replace('\nMOVE\n','\n'+body(move,'void CTerrorGameMovement::ApplyPostureSpeed()')+'\n')
# Replace only the fixture placeholder; MOVE also occurs in MOVETYPE names.
with tempfile.TemporaryDirectory(prefix='ghost_posture_') as folder:
    src=Path(folder)/'check.cpp';src.write_text(cpp,encoding='utf-8')
    for branch in ('server','client'):
        exe=Path(folder)/(branch+'.exe');subprocess.run(['clang++','-std=c++17',*(['-DCLIENT_DLL'] if branch=='client' else []),str(src),'-o',str(exe)],check=True);subprocess.run([str(exe)],check=True)

