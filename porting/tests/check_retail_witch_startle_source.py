"""Inspect retail descriptors/dispatch and the corresponding restored source.

No C++ compiler, DLL loading, or game execution. Does not establish runtime
parity for the rest of the Witch behavior.
"""
from pathlib import Path
import struct
import sys

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / 'porting/tools'))
from audit_l4d2_native_outputs import inventory, RETAIL

records = inventory()['outputs']
spawn_outputs = {row['name'] for row in records
                 if row['datamap_owners'] == ['CInfoZombieSpawn']}
assert spawn_outputs == {'OnSpawn' + name for name in
                         ('Normal', 'Smoker', 'Boomer', 'Hunter', 'Spitter',
                          'Jockey', 'Charger', 'Witch', 'Tank')}
binary = RETAIL.read_bytes()
assert b'OnStartled\0' not in binary
# The original StartleZombie datadesc stores FIELD_STRING and the native handler.
assert struct.unpack_from('<I', binary, 0xf501a0)[0] == 2
assert struct.unpack_from('<I', binary, 0xf501a0 + 24)[0] == 0x8c46d0
# Recovered dispatch: root ignores attack commands; Idle and Wander override them.
assert struct.unpack_from('<I', binary, 0xd18aa8 + 0x84)[0] == 0x3d2940
assert struct.unpack_from('<I', binary, 0xd16ce8 + 0x138)[0] == 0xa0b600
assert struct.unpack_from('<I', binary, 0xd17568 + 0x138)[0] == 0xa2fe10
assert struct.unpack_from('<I', binary, 0xd17de8 + 0x138)[0] == 0xa34290

spawn = (ROOT / 'game/server/terror/Director/info_zombie_spawn.cpp').read_text()
spawn_input = spawn[spawn.index('void CInfoZombieSpawn::InputSpawnZombie'):
                    spawn.index('void CInfoZombieSpawn::InputStartleZombie')]
assert 'output->FireOutput( inputData.pActivator, this );' in spawn_input
assert spawn_input.index('output->FireOutput') < spawn_input.index('m_hSpawnedZombie = spawned;')
startle = spawn[spawn.index('void CInfoZombieSpawn::InputStartleZombie'):
                spawn.index('// This is a separate retail contract')]
assert 'CBaseEntity *victim = inputData.pActivator;' in startle
assert 'FindEntityByName( NULL, name )' in startle
assert 'witch->Startle( victim );' in startle
assert all(text not in startle for text in
           ('nearest', 'IsSurvivor', 'IsAlive', 'ChangeRageLevel', 'FireOutput',
            'OnCommandString'))
assert 'OnStartled' not in spawn

folder = ROOT / 'game/shared/terror/ZombieBot/Witch'
witch = (folder / 'Witch.cpp').read_text()
assert '"witch_rage_ramp_duration", "5.0", FCVAR_DEVELOPMENTONLY' in witch
update = witch[witch.index('void Witch::Update()'):witch.index('void Witch::OnIgnite()')]
assert 'm_flRageRampStartTime > 0.0f' in update
assert 'MAX( GetRageLevel(), progress )' in update
assert update.index('SetHarasser( m_hRageRampVictim )') < update.index('OnCommandAttack')
assert update.index('OnCommandAttack') < update.index('m_flRageRampStartTime = -1.0f')
assert 'StartRageRamp( now )' not in witch
for cls in ('WitchIdle', 'WitchWander'):
    text = (folder / (cls + '.cpp')).read_text()
    handler = text[text.index('::OnCommandAttack'):text.index('::OnInjured')]
    assert 'me->GetRageLevel() >= 1.0f' in handler
    assert 'TrySuspendFor( new WitchAttack, RESULT_IMPORTANT' in handler
    assert 'me->SetTargetVictim( victim )' in handler
assert 'OnCommandString' not in (folder / 'WitchBehavior.cpp').read_text()
print('Retail descriptor/source inspection passed: original spawner outputs, '
      'activator/name fallback, delayed monotonic rage, native attack-event path. '
      'No compiler or game invoked.')
