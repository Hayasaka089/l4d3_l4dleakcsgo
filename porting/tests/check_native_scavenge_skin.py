"""Check retail objective skin precedence and the port's actual assignment."""
from pathlib import Path
import re
import subprocess
import tempfile

root = Path(__file__).resolve().parents[2]
native = Path('C:/ReverseEngineering/L4D2/Server/Exports/server.so_ALL_decompiled.cpp').read_text(errors='replace')
spawn = native.split('//===== FUN_008d7300 @', 1)[1].split('//=====', 1)[0]
setter = native.split('//===== FUN_00538a90 @', 1)[1].split('//=====', 1)[0]
assert spawn.index('+ 0x728))(piVar4,param_1)') < spawn.index('iVar3 = param_1[0x514]') < spawn.index('piVar4[0x116] = iVar3')
assert '(-1 < iVar3)' in spawn
assert '*(undefined4 *)(param_1 + 0x458) = 1;' in setter
source = (root / 'game/shared/terror/weapons/l4d_weapon_spawn.cpp').read_text()
body = source.split('void CWeaponScavengeItemSpawn::SpawnItem()', 1)[1].split('void CWeaponScavengeItemSpawn::ItemThink()', 1)[0]
assignment = re.search(r'can->m_nSkin\s*=\s*[^;]+;', body).group()
assert body.index('SetScavengeItemSpawner( this )') < body.index(assignment)
fixture = '''#include <cassert>
struct GasCan { int m_nSkin; };
int skin(int m_weaponSkin) { GasCan item{99}; GasCan *can=&item; ''' + assignment + ''' return can->m_nSkin; }
int main(){assert(skin(-1)==1);assert(skin(0)==0);assert(skin(1)==1);assert(skin(2)==2);}
'''
with tempfile.TemporaryDirectory(prefix='scavenge_skin_', dir=root / 'porting/tests') as folder:
    p = Path(folder)
    (p / 'test.cpp').write_text(fixture)
    (p / 'test.cmd').write_text('@echo off\ncall "C:/Program Files/Microsoft Visual Studio/2022/Community/VC/Auxiliary/Build/vcvars64.bat" >nul\ncl /nologo /EHsc test.cpp /Fe:test.exe\nif errorlevel 1 exit /b 1\ntest.exe\n')
    result = subprocess.run(['cmd', '/d', '/c', str(p / 'test.cmd')], cwd=p, capture_output=True, text=True)
    print(result.stdout + result.stderr)
    assert result.returncode == 0
print('PASS: retail objective skin assignment precedes explicit override; extracted production expression preserves default and authored skins')
