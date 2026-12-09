"""Compare retail deploy dispatch and scripts, then execute the port's actual deploy logic."""
from pathlib import Path
import re
import subprocess
import sys
import tempfile

import pefile

ROOT = Path(__file__).resolve().parents[2]
RETAIL = Path(r'C:\Program Files (x86)\Steam\steamapps\common\Left 4 Dead 2')
sys.path.insert(0, str(ROOT / 'porting/tools'))
from audit_l4d2_script_corpus import LAYERS, read_pack

pe = pefile.PE(str(RETAIL / 'left4dead2/bin/server.dll'))
base = pe.OPTIONAL_HEADER.ImageBase
assert pe.get_data(0x1024D710 - base, 3) == bytes.fromhex('b001c3')
# All these retail classes inherit DefaultDeploy and its duration scale.
tables = {
    'CTerrorWeapon': 0x106D6CE4, 'CTerrorGun': 0x106D559C,
    'CChainsaw': 0x106BC854, 'CTerrorMeleeWeapon': 0x106D6174,
    'CFirstAidKit': 0x106C021C, 'CPainPills': 0x106C9B6C,
    'CItemDefibrillator': 0x106C4514, 'CBaseCSGrenade': 0x10664194,
    'CItem_Adrenaline': 0x106C3B14, 'CItemBaseUpgradePack': 0x106C4CDC,
}
for name, table in tables.items():
    assert pe.get_dword_at_rva(table + 0x418 - base) == 0x1024FCD0, name
    assert pe.get_dword_at_rva(table + 0x59C - base) == 0x103EF9D0, name
    assert pe.get_dword_at_rva(table + 0x660 - base) == 0x1024D710, name
print('PASS: retail default-deploy, duration-scale and timer-admission slots:', len(tables))

retail = {}
for layer in LAYERS:
    retail.update(read_pack(RETAIL / layer / 'pak01_dir.vpk',
                            lambda k: k.startswith('scripts/weapon_') and k.endswith('.txt')))


def timing(data):
    return {k.lower(): float(v) for k, v in re.findall(
        rb'"(DeployDuration|DualDeployDuration)"\s+"([^"\r\n]+)"', data, re.I)}


mismatches = []
for name, data in sorted(retail.items()):
    port = ROOT.parent / 'game/left4dead3' / name
    if not port.exists():
        continue
    expected, actual = timing(data), timing(port.read_bytes())
    if expected != actual:
        mismatches.append((name, expected, actual))
    if expected or actual or any(s in name for s in ('aid_kit', 'adrenaline', 'pain_pills', 'defibrillator', 'molotov', 'pipe_bomb', 'vomitjar', 'upgradepack')):
        print(name, 'retail:', expected or 'authored sequence', 'port:', actual or 'authored sequence')
assert not mismatches, mismatches


def body(path, signature):
    text = (ROOT / path).read_text(encoding='latin1')
    start = text.index(signature)
    end = text.index('{', start) + 1
    depth = 1
    while depth:
        depth += (text[end] == '{') - (text[end] == '}')
        end += 1
    return text[start:end]


shared = 'game/shared/terror/'
deploy = body(shared + 'weapons/TerrorWeapon.cpp', 'bool CTerrorWeapon::Deploy()')
saw = body(shared + 'weapons/chainsaw.cpp', 'void CChainsaw::ItemPostFrame()')
for name, method in (('weapons/terrorgun.cpp', 'bool CTerrorGun::Deploy()'),
                     ('terror_melee_weapon.cpp', 'bool CTerrorMeleeWeapon::Deploy()'),
                     ('weapons/base_backpack_item.cpp', 'bool CBaseBackpackItem::Deploy()'),
                     ('weapons/chainsaw.cpp', 'bool CChainsaw::Deploy()')):
    source = body(shared + name, method)
    assert 'BaseClass::Deploy()' in source and 'SetNextAttack(' not in source, name

fixture = r'''
#include <assert.h>
#include <stdio.h>
#define MAX(a,b) ((a)>(b)?(a):(b))
enum {IN_ATTACK=1, IN_ATTACK2=2048, CHAINSAW_STATE_IDLE, CHAINSAW_STATE_ATTACKING, CHAINSAW_STATE_REVVING, CHAINSAW_STATE_RUNNING};
struct Globals {float curtime=10;} globals, *gpGlobals=&globals;
struct CTerrorPlayer {int m_nButtons=0; bool m_bWaitForNoAttack=true,survivor=true,ready=true,alive=true; float next=99;
 bool IsSurvivor()const{return survivor;} bool IsReadyToShove()const{return ready;} bool IsAlive()const{return alive;} void SetNextAttack(float t){next=t;}};
using CCSPlayer=CTerrorPlayer;
struct CTerrorWeaponInfo {float m_fDeployDuration=0,m_fDualDeployDuration=0;};
struct Timer {void Invalidate(){}};
struct Inherited {virtual ~Inherited()=default;virtual bool Deploy(){return true;} virtual void ItemPostFrame(){++baseFrames;} int baseFrames=0;};
struct CTerrorWeapon:Inherited {
 using BaseClass=Inherited; CTerrorPlayer player; CTerrorWeaponInfo info; float seq=0,idle=0,m_flNextPrimaryAttack=0,m_flNextSecondaryAttack=0;
 bool m_releasedFireButton=false,m_releasedAltFireButton=false,m_isHoldingFireButton=false,m_isHoldingAltFireButton=false; Timer m_attackTimer,m_swingTimer;
 bool Deploy() override; CTerrorPlayer* GetTerrorPlayerOwner(){return &player;} const CTerrorWeaponInfo& GetTerrorWeaponData()const{return info;}
 float GetViewModelSequenceDuration(){return seq;} void SetWeaponIdleTime(float t){idle=t;} void SetContextThink(void*,int,const char*){}; int deployCallbacks=0; void CallCustomWeaponFunction(const char*){++deployCallbacks;}
};
bool TerrorWeaponIsAllowedForPlayer(CTerrorWeapon*,CTerrorPlayer*){return true;}
struct CTerrorGun:CTerrorWeapon{bool dual=false; bool IsDualWielding()const{return dual;}};
struct CChainsaw:CTerrorWeapon{
 using BaseClass=CTerrorWeapon; int m_iClip1=100,m_iChainsawState=CHAINSAW_STATE_ATTACKING,updates=0,shoves=0; bool canRun=true;
 bool RemoveWhenEmpty(){return m_iClip1<=0;} bool CanRunMotor(){return canRun;} void InterruptMotor(){m_iChainsawState=CHAINSAW_STATE_IDLE;}
 CCSPlayer* GetPlayerOwner(){return &player;} void StopMotorSounds(){} void StopRevving(){m_iChainsawState=CHAINSAW_STATE_IDLE;}
 void UpdateChainsawState(){++updates;} void SecondaryAttack(){++shoves;InterruptMotor();m_flNextPrimaryAttack=MAX(m_flNextPrimaryAttack,globals.curtime+0.7f);m_flNextSecondaryAttack=globals.curtime+0.7f;}
 void ItemPostFrame() override;
};
DEPLOY
SAW
void check(CTerrorWeapon &w,float delay){const int callbacks=w.deployCallbacks;assert(w.Deploy());assert(w.deployCallbacks==callbacks+1);float error=w.m_flNextPrimaryAttack-(10+delay);assert(error>-0.0001f&&error<0.0001f);assert(w.m_flNextSecondaryAttack==10);assert(w.player.next==10);assert(w.idle>=w.m_flNextPrimaryAttack);}
int main(){CTerrorWeapon item;item.seq=1.1f;check(item,1.1f);item.info.m_fDeployDuration=0.1f;check(item,0.1f);item.info.m_fDeployDuration=-1;check(item,1.1f);item.seq=0;item.info.m_fDeployDuration=0.5f;check(item,0);
 CTerrorGun gun;gun.seq=1.2f;gun.info={0.5f,0.65f};check(gun,0.5f);gun.dual=true;check(gun,0.65f);gun.info.m_fDualDeployDuration=0;check(gun,1.2f);
 CChainsaw saw;saw.seq=0.9f;saw.info.m_fDeployDuration=0.5f;check(saw,0.5f);saw.player.m_nButtons=IN_ATTACK|IN_ATTACK2;saw.ItemPostFrame();assert(saw.shoves==1&&saw.updates==0&&saw.baseFrames==0);assert(saw.m_iChainsawState==CHAINSAW_STATE_IDLE);assert(saw.m_flNextPrimaryAttack>=10.5f);
 saw.player.ready=false;saw.player.m_nButtons=IN_ATTACK|IN_ATTACK2;saw.ItemPostFrame();assert(saw.shoves==1&&saw.updates==1&&saw.baseFrames==1);
 puts("PASS: native timing branches and chainsaw simultaneous M1/M2 dispatch");}
'''.replace('\nDEPLOY\n', '\n' + deploy + '\n').replace('\nSAW\n', '\n' + saw + '\n')

with tempfile.TemporaryDirectory(prefix='native_weapon_deploy_') as folder:
    source = Path(folder) / 'check.cpp'
    source.write_text(fixture, encoding='utf-8')
    executable = Path(folder) / 'check.exe'
    subprocess.run(['clang++', '-std=c++17', str(source), '-o', str(executable)], check=True)
    subprocess.run([str(executable)], check=True)
