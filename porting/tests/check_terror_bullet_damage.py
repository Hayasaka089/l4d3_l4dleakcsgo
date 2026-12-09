"""Exercise the production FireBullet damage flags before infected wound selection."""
from pathlib import Path
import argparse
import subprocess
import tempfile

ROOT = Path(__file__).resolve().parents[2]
parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument('--expect-failure', action='store_true')
args = parser.parse_args()

raw = (ROOT / 'game/shared/cstrike15/cs_player_shared.cpp').read_bytes()
try:
    source = raw.decode('utf-8')
except UnicodeDecodeError:
    source = raw.decode('cp1252')
start = source.index('int iDamageType =', source.index('void CCSPlayer::FireBullet('))
end = source.index('if( bDoEffects )', start)
policy = source[start:end]

fixture = r'''
#include <cstdio>
constexpr int DMG_BULLET=1<<1, DMG_NEVERGIB=1<<12, DMG_SHOCK=1<<8, DMG_BUCKSHOT=1<<29;
constexpr int UPGRADE_FLAG_EXPLOSIVE=4, UPGRADE_FLAG_INCENDIARY=2, WEAPON_TASER=99;
struct CTerrorWeaponInfo { int pellets; int GetBullets()const{return pellets;} };
struct CWeaponCSBase { bool taser=false; bool IsA(int)const{return taser;} };
CWeaponCSBase* activeWeapon=nullptr;
CWeaponCSBase* GetActiveCSWeapon(){return activeWeapon;}
int DamageFlags(const CTerrorWeaponInfo* terrorInfo,int terrorUpgradeFlags=0){
''' + policy + r'''
return iDamageType;
}
#define CHECK(c) do{if(!(c)){std::printf("FAIL: %s\n",#c);return 1;}}while(0)
int main(){
    CTerrorWeaponInfo rifle{1}, shotgun{8};
    CHECK(DamageFlags(nullptr)==(DMG_BULLET|DMG_NEVERGIB));
#ifdef TERROR
    // Ordinary Terror gunfire must reach RecordWound without a blanket gib ban.
    CHECK(DamageFlags(&rifle)==DMG_BULLET);
    CHECK(DamageFlags(&shotgun)==(DMG_BULLET|DMG_BUCKSHOT));
    CHECK(DamageFlags(&shotgun,UPGRADE_FLAG_INCENDIARY)==(DMG_BULLET|DMG_BUCKSHOT));
    // FX_TerrorFireBullets combines explosive pellets into a single slug.
    CHECK(DamageFlags(&shotgun,UPGRADE_FLAG_EXPLOSIVE)==DMG_BULLET);
#else
    CHECK(DamageFlags(&rifle)==(DMG_BULLET|DMG_NEVERGIB));
    CHECK(DamageFlags(&shotgun)==(DMG_BULLET|DMG_NEVERGIB));
#endif
    CWeaponCSBase taser{true};activeWeapon=&taser;
    CHECK(DamageFlags(nullptr)==(DMG_SHOCK|DMG_NEVERGIB));
    std::puts("production FireBullet damage flags passed");
}
'''

setup = Path('C:/Program Files/Microsoft Visual Studio/2022/Community/VC/Auxiliary/Build/vcvars64.bat')
with tempfile.TemporaryDirectory(prefix='bullet_damage_', dir=ROOT/'porting/tests') as folder:
    work = Path(folder)
    (work/'damage_test.cpp').write_text(fixture, encoding='utf-8')
    configurations = {
        'terror_server': '/DTERROR /DTERROR_DLL /DGAME_DLL',
        'terror_client': '/DTERROR /DTERROR_DLL /DCLIENT_DLL',
        'original_csgo': '',
    }
    for name, defines in configurations.items():
        command = work/'check.cmd'
        command.write_text(
            f'@echo off\ncall "{setup}" >nul\nif errorlevel 1 exit /b 1\n'
            f'cl /nologo /EHsc /std:c++17 {defines} damage_test.cpp /Fe:damage_test.exe\n'
            'if errorlevel 1 exit /b 1\ndamage_test.exe\n', encoding='ascii')
        result = subprocess.run(['cmd.exe', '/d', '/c', str(command)], cwd=work,
                                stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True)
        print(name, result.stdout, flush=True)
        if args.expect_failure:
            assert result.returncode != 0 and 'FAIL:' in result.stdout, result.stdout
            print('Reproduced the blanket DMG_NEVERGIB ban in the production firing path.')
            break
        assert result.returncode == 0, result.stdout
