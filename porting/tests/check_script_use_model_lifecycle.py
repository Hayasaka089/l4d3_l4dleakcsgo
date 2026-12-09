"""Retail use-model rebind/removal evidence; source-only, no build or launch."""
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
native = Path('C:/ReverseEngineering/L4D2/Server/Exports/server.so_ALL_decompiled.cpp').read_bytes().decode('latin1')

def function(address):
    return native.split('//===== FUN_' + address + ' @', 1)[1].split('//===== ', 1)[0]

rebind = function('00902bc0')
assert 'param_1 + 0x45c' in rebind and 'FUN_00902940()' in rebind
assert 'FUN_00902600' not in rebind and 'FUN_0063df10' not in rebind
resolve = function('00902940')
assert '"UseModelEntity"' in resolve
assert '*(undefined4 *)(iVar5 + 0x118) = *puVar6' in resolve
remove = function('00902870')
assert remove.index('*(undefined4 *)(iVar2 + 0x118) = 0xffffffff') < remove.index('FUN_00902600(param_1)') < remove.index('FUN_00615250()')
assert 'FUN_0063df10' not in remove

source = (ROOT / 'game/server/terror/FuncButtonTimed.cpp').read_text()
point = source.split('class CPointScriptUseTarget :', 1)[1]
rebind = point.split('void InputSetUseModel(', 1)[1].split('const char *GetUseModelName', 1)[0]
assert 'ResolveUseModel()' in rebind and 'Cancel()' not in rebind
resolve = point.split('void ResolveUseModel()', 1)[1].split('void UpdateOnRemove()', 1)[0]
assert 'SetOwnerEntity( this )' in resolve and '"UseModelEntity"' in resolve
for unexpected in ('SetParent(', 'SetLocalOrigin(', 'SetLocalAngles(', 'SetCollisionBounds('):
    assert unexpected not in resolve
remove = point.split('void UpdateOnRemove()', 1)[1].split('int ObjectCaps()', 1)[0]
assert remove.index('SetOwnerEntity( NULL )') < remove.index('StopUse()') < remove.index('CBaseEntity::UpdateOnRemove()')
assert 'BaseClass::UpdateOnRemove()' not in remove
print('PASS: retail rebind without immediate stop/output, model reference without transform changes, removal ownership/stop/base order. Runtime and complete inheritance unverified.')
