"""Source regression checks for map explosives and their carried proxies.

No compiler/game is invoked; this cannot validate visuals or gameplay damage.
"""
from pathlib import Path
import re

ROOT = Path(__file__).resolve().parents[2]

def read(path):
    return (ROOT / path).read_text(encoding="utf-8")

def section(source, start, end):
    return source.split(start, 1)[1].split(end, 1)[0]

props = read("game/server/props.cpp")
weapon = read("game/shared/terror/weapons/TerrorWeapon.cpp")
items = read("game/shared/terror/weapons/l4d_carryable_items.cpp")
broken = section(props, "void CBreakableProp::Break(", "// DYNAMIC PROPS")
assert broken.index("m_lifeState == LIFE_DEAD || IsMarkedForDeletion()") < broken.index("m_lifeState = LIFE_DEAD")
assert broken.index("m_lifeState = LIFE_DEAD") < broken.index("m_OnBreak.FireOutput")
assert broken.count("m_OnBreak.FireOutput") == 1
assert broken.index("DispatchCarryablePropEffect") < broken.index("ExplosionCreate(")
custom = section(broken, "if ( bCarryableExplosive )\n\t{\n\t\t// Map props", "#endif")
assert "UTIL_Remove( this );\n\t\treturn;" in custom
assert "PropBreakableCreateAll" not in custom
assert "PrecacheCarryablePropEffect( STRING( GetModelName() ) )" in props

death = section(weapon, "void CTerrorWeapon::Event_Killed(", "void CTerrorWeapon::SetCarriedProp")
assert death.index("m_lifeState = LIFE_DEAD") < death.index("prop->Event_Killed( info )")
assert death.index("m_lifeState = LIFE_DEAD") < death.index("NotifyWeaponSpawnerDestroyed( this )") < death.index("DispatchCarryablePropEffect")
spawners = read("game/shared/terror/weapons/l4d_weapon_spawn.cpp")
destroyed = section(spawners, "void CWeaponSpawn::OnWeaponDestroyed(", "void NotifyWeaponSpawnerDestroyed(")
assert "m_hSpawnedWeapon.Get() != weapon" in destroyed
assert "m_hSpawnedWeapon = NULL" in destroyed
assert "m_remaining = WeaponSpawnRules::RemainingAfterPickup" in destroyed
assert "MAX( 1.0f, m_flRespawnTime )" in destroyed
assert "FireOutput" not in destroyed  # destruction is not a fake pickup
assert death.index("ReleaseCarriedProp(") < death.index("prop->Event_Killed( info )")
assert "else\n\t{\n\t\tm_hCarriedProp = NULL;\n\t\tDispatchCarryablePropEffect" in death
release = section(weapon, "void CTerrorWeapon::ReleaseCarriedProp(", "void CTerrorWeapon::Drop(")
assert release.index("m_hCarriedProp = NULL") < release.index("prop->IsMarkedForDeletion()") < release.index("prop->RemoveEffects( EF_NODRAW )")
assert release.index("physics->SetPosition(") < release.index("physics->EnableCollisions( true )")
drop = section(weapon, "void CTerrorWeapon::Drop(", "void CTerrorWeapon::VPhysicsUpdate(")
assert drop.index("UTIL_TraceHull(") < drop.index("BaseClass::Drop( velocity )")
assert drop.index("VPhysicsDestroyObject()") < drop.index("prop->SetCollisionGroup( COLLISION_GROUP_WEAPON )") < drop.index("ReleaseCarriedProp(")
throw = section(weapon, "void CTerrorWeapon::ThrowCarriedItem()", "void CTerrorWeapon::ReleaseCarriedProp(")
assert "owner->WorldSpaceCenter() + forward * GetCarriedPropThrowDistance()" in throw
assert "Weapon_Drop( this, &target, NULL )" in throw
assert 'gascan_throw_force( "gascan_throw_force", "32", FCVAR_CHEAT )' in items
assert "return gascan_throw_force.GetFloat();" in items
acid = section(items, "int CGasCan::OnTakeDamage(", "void CGasCan::OnPoured()")
spit_pool = read("game/server/terror/Effects/inferno.cpp")
assert "return can->CanBeIgnitedBySpit();" in spit_pool
assert acid.index("gascan_spit_time.GetFloat()") < acid.index("BaseClass::OnTakeDamage( ignition )")
assert "&CGasCan::ClearSpitExposure" in acid
gas = section(items, "void CGasCan::Event_Killed(", "#else")
assert gas.index("m_bDestructionStarted = true") < gas.index("m_OnKilled.FireOutput")
assert "DEFINE_FIELD( m_bDestructionStarted, FIELD_BOOLEAN )" in items

# Supplied c1m2 really uses prop_physics, not just weapon_* entities. This
# catches accidentally fixing only the pickup proxy while leaving maps on HL2.
maps = Path("C:/Users/GUSTAVO POLONIO/Downloads/left_4_dead_2__decompiled_maps-master/left_4_dead_2__decompiled_maps-master")
map_path = next(maps.rglob("c1m2_streets_d.vmf"), maps.parent.parent / "c1m2_streets_d.vmf")
vmf = map_path.read_text(encoding="utf-8", errors="replace")
entities = re.findall(r'\bentity\s*\{(.*?)(?=\nentity\s*\{|\Z)', vmf, re.S)
for model in ("gascan001a.mdl", "propanecanister001a.mdl"):
    assert any('"classname" "prop_physics"' in entity and model in entity for entity in entities), model
print("Passed source guards, preserved map outputs, proxy consumption, common precache, and real c1m2 physics-prop coverage. Runtime validation remains pending.")
