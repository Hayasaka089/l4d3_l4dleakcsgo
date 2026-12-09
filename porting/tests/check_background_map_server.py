"""Compile the actual background target predicate and check spawn entry guards."""
from pathlib import Path
import shutil
import subprocess
import tempfile

root = Path(__file__).resolve().parents[2]
def read(path):
    return (root / path).read_text(encoding='utf-8', errors='replace')

def body(path, signature):
    return read(path).split(signature, 1)[1].split('\n}', 1)[0]

server = 'game/server/terror/'
common = 'game/shared/terror/ZombieBot/Infected/'
guard = 'engine->IsLevelMainMenuBackground()'
for path, signature, endpoint in (
    ('Director.cpp', 'void CDirector::AddSurvivorBot( SurvivorCharacterType eCharacter )', 'NextBotCreatePlayerBot<SurvivorBot>'),
    ('Director.cpp', 'void CDirector::PopulateSurvivorBots( void )', 'AddSurvivorBot('),
    ('Director.cpp', 'void CDirector::OnPlayerDisconnected( CTerrorPlayer *pPlayer )', 'pPlayer->ReplaceWithBot()'),
    ('L4D1SurvivorSpawn.cpp', 'void CL4D1SurvivorSpawn::InputSpawnSurvivor(', 'NextBotCreatePlayerBot<SurvivorBot>'),
    ('TerrorPlayer.cpp', 'bool CTerrorPlayer::ReplaceWithBot()', 'NextBotCreatePlayerBot<SurvivorBot>'),
):
    code = body(server+path, signature)
    assert code.index(guard) < code.index(endpoint), signature

for signature in ('CBaseEntity *Infected::GetClosestSurvivor(', 'CBaseEntity *Infected::GetClosestVisibleSurvivor('):
    assert guard in body(common+'Infected.cpp',signature).split('for (',1)[0]
vision = body(common+'ZombieBotVision.cpp','bool ZombieBotVision::IsIgnored(')
assert vision.index(guard) < vision.index('QueryBotTarget(')
assert 'TEAM_L4D1_SURVIVOR' in vision
for signature in ('bool ZombieBotVision::IsHeardSound(', 'bool ZombieBotVision::ShouldAcquireBySound('):
    assert guard in body(common+'ZombieBotVision.cpp',signature)
for signature in ('ActionResult<Infected> ChaseVictim::OnStart(', 'ActionResult<Infected> ChaseVictim::Update('):
    assert 'IsIntroSurvivor(' in body(common+'ChaseVictim.cpp',signature)
assert 'IsIntroSurvivor(' in body(common+'InfectedAttack.cpp','bool InfectedAttack::IsValidEnemy(')
assert 'IsIntroSurvivor(' in body(common+'Infected.cpp','void Infected::HandleMeleeHit(')
assert guard in body(common+'Infected.cpp','CBaseEntity *Infected::GetAttractionTarget(')

predicate = 'bool Infected::IsIntroSurvivor(' + body(common+'Infected.cpp','bool Infected::IsIntroSurvivor(') + '\n}'
stub = r'''
#include <assert.h>
enum {TEAM_SURVIVOR=2,TEAM_ZOMBIE=3,TEAM_L4D1_SURVIVOR=4};
struct Engine {bool background=false;bool IsLevelMainMenuBackground(){return background;}} e,*engine=&e;
struct Director {bool intro=false;bool IsPlayingIntro(){return intro;}} d,*TheDirector=&d;
struct CBaseEntity {int team;bool player;bool IsPlayer()const{return player;}int GetTeamNumber()const{return team;}};
struct Infected {static bool IsIntroSurvivor(const CBaseEntity*);};
'''
cases = r'''
int main(){
 CBaseEntity human{TEAM_SURVIVOR,true},support{TEAM_L4D1_SURVIVOR,true},zombie{TEAM_ZOMBIE,true},lure{0,false};
 for(int mode=0;mode<2;++mode){
  e.background=mode;d.intro=false;
  assert(Infected::IsIntroSurvivor(&human)==bool(mode));
  assert(Infected::IsIntroSurvivor(&support)==bool(mode));
  assert(!Infected::IsIntroSurvivor(&zombie));assert(!Infected::IsIntroSurvivor(&lure));assert(!Infected::IsIntroSurvivor(nullptr));
 }
 e.background=false;d.intro=true;assert(Infected::IsIntroSurvivor(&human));assert(!Infected::IsIntroSurvivor(&support));
}
'''
compiler=shutil.which('clang++') or shutil.which('g++')
assert compiler
with tempfile.TemporaryDirectory() as tmp:
    p=Path(tmp)/'test.cpp'; exe=Path(tmp)/'test.exe'
    p.write_text(stub+predicate+cases)
    subprocess.run([compiler,'-std=c++17',str(p),'-o',str(exe)],check=True)
    subprocess.run([str(exe)],check=True)
print('PASS: background-only survivor protection predicate and bot creation/perception/attack integration')
