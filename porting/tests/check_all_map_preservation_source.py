from pathlib import Path
r=Path.cwd();props=(r/'game/server/props.cpp').read_bytes().decode('latin1');header=(r/'game/server/BasePropDoor.h').read_bytes().decode('latin1');p=props[props.index('class CPropBreakableWall'):props.index('LINK_ENTITY_TO_CLASS(prop_wall_breakable')]
assert 'CDynamicProp::Spawn();' in p and 'InitializeDamageModels();' in p
assert 'SetUse(NULL)' in p and 'HasSpawnFlags(524288)' in p
assert 'SetDoorState(DOOR_STATE_OPEN)' in p
assert 'void InitializeDamageModels();' in header
assert 'protected:' in header[header.index('class CPropDoorRotatingBreakable'):]
particle=(r/'game/server/particle_system.cpp').read_bytes().decode('latin1');assert 'DEFINE_INPUTFUNC( FIELD_VECTOR, "SetControlPointValue"' in particle and 'SetControlPointValue(1, value);' in particle
spawn=(r/'game/server/terror/Director/info_zombie_spawn.cpp').read_text(encoding='utf-8')
assert 'm_OnStartled' not in spawn
assert 'witch->Startle( victim );' in spawn
assert 'CBaseEntity *victim = inputData.pActivator;' in spawn
print('Source checks PASS: stationary staged wall, unbreakable flag, non-door use; particle RGB/CP1 dispatch; retail startle input. No compiler invoked.')
