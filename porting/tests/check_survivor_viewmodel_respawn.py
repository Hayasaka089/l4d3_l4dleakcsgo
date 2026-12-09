"""Exercise the production respawn repair with retained and replaced equipment."""
from pathlib import Path
import subprocess

root = Path(__file__).resolve().parents[2]
source = (root / 'game/server/terror/TerrorPlayer.cpp').read_text(encoding='utf-8')
spawn = source[source.index('void CTerrorPlayer::Spawn()'):source.index('void CTerrorPlayer::OnSpawn()')]
reset = spawn[spawn.index('\tif ( IsSurvivor() )\n\t\tDestroyViewModels();'):spawn.index('\tCBasePlayer::Spawn();')]
end = spawn.index('\n\t// NOTE: CBasePlayer::Spawn()')
start = spawn.rindex('\n\tif ( IsSurvivor() )', 0, end)
restore = spawn[start:end]
fixture = r'''
#include <cassert>
#include <cstdio>
const int EF_NODRAW = 32;
struct CBaseCombatWeapon;
struct CBaseViewModel {
 CBaseCombatWeapon *weapon = nullptr;
 int model = 0;
 bool hidden = false;
 CBaseCombatWeapon *GetOwningWeapon() { return weapon; }
 int GetModelIndex() { return model; }
 bool IsEffectActive(int) { return hidden; }
};
struct Player;
struct CBaseCombatWeapon {
 Player *owner;
 int deploys = 0;
 void SetViewModel();
 bool Deploy();
};
struct Player {
 bool survivor = true, arms = false;
 int removed = 0;
 CBaseViewModel vm;
 CBaseCombatWeapon *active = nullptr;
 bool IsSurvivor() { return survivor; }
 void DestroyViewModels() { ++removed; vm = {}; arms = false; }
 CBaseViewModel *GetViewModel(int) { return &vm; }
 CBaseCombatWeapon *GetActiveWeapon() { return active; }
 void Reset() { RESET }
 void Restore() { RESTORE }
};
void CBaseCombatWeapon::SetViewModel() {
 owner->vm.weapon = this; owner->vm.model = 1; owner->arms = true;
}
bool CBaseCombatWeapon::Deploy() {
 ++deploys; SetViewModel(); owner->vm.hidden = false; return true;
}
int main() {
 Player p;
 CBaseCombatWeapon retained{&p}, replacement{&p};
 p.active = &retained;
 // Campaign/survival keep the map and inventory through multiple deaths.
 for (int round = 0; round < 8; ++round) {
  p.vm.model = 0; p.vm.weapon = nullptr; p.vm.hidden = true; p.arms = false;
  p.Reset(); p.Restore();
  assert(p.arms && p.vm.model > 0 && !p.vm.hidden);
  assert(p.vm.weapon == &retained && retained.deploys == round + 1);
 }
 // Fresh equipment already deployed during Spawn must not deploy twice.
 p.Reset(); p.active = &replacement; replacement.Deploy(); p.Restore();
 assert(p.arms && replacement.deploys == 1 && p.vm.weapon == &replacement);
 // No equipment must not dereference a null weapon.
 p.Reset(); p.active = nullptr; p.Restore(); assert(!p.arms);
 // Infected models are outside the survivor repair.
 p.survivor = false; int removed = p.removed; p.Reset(); p.Restore();
 assert(p.removed == removed);
 puts("PASS: repeated survivor deaths, retained/fresh/missing weapons, infected unchanged");
}
'''.replace('RESET', reset).replace('RESTORE', restore)
out = root / 'porting/build_validation/survivor_hands_respawn_probe'
out.mkdir(parents=True, exist_ok=True)
(out / 'probe.cpp').write_text(fixture)
setup = 'C:/Program Files/Microsoft Visual Studio/2022/Community/VC/Auxiliary/Build/vcvars64.bat'
command = out / 'check.cmd'
command.write_text(f'@echo off\ncall "{setup}" >nul\ncl /nologo /std:c++17 /EHsc /O2 probe.cpp /Fe:probe.exe\nif errorlevel 1 exit /b 1\nprobe.exe\n')
result = subprocess.run(['cmd.exe', '/d', '/c', str(command)], cwd=out, capture_output=True, text=True)
(out / 'result.txt').write_text(result.stdout + result.stderr)
print(result.stdout + result.stderr)
raise SystemExit(result.returncode)
