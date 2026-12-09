# Interactive death impulses

Implemented in server/terror/TerrorPlayer.cpp, enabled by INTERACTIVE_RAGDOLL
(default 1 in TerrorPlayer.h; build definitions can set it to 0).

The death handler captures attack relationships before cleanup. It supplies
impulse and physics bone to the existing cs_ragdoll transport without adding
special-infected rules to cs_player.

- Tank: downward pound when incapacitated, radial throw when standing.
- Charger: downward pummel; carried victim follows charge; initial wall/ground
  slam supplies its actual direction. PREVENT_PHYSICS_FORCE remains on living
  damage; only a matching Charger pin permits the death impulse exception.
- Hunter: downward torso pressure while pinned; smaller free claw impact.
- Jockey: head impulse with current ride stagger; no random launch.
- Smoker: head impulse toward the attacker, stronger during active dragging.
- Boomer/Spitter: light direct claw impact; acid has no invented launch and
  explosions retain their supplied radial force.
- Common/Witch: small common impact, stronger Witch strike.
- Props and blasts keep supplied forces. Bullets use the weapon recorded in
  damage: parsed PenetrationPower, PenetrationNumLayers and nominal damage
  modulate the received impulse with bounded cosmetic weights. Ammo DamageForce
  supplies a fallback only when the damage omitted force. No weapon IDs and no
  second pellet-count multiplication. Missing weapon keeps the supplied force.
- Fatal falls recover a capped residual downward impact from recorded fall
  speed if movement was already stopped at landing. Airborne downward movement
  receives no second falling velocity. Brush slopes add a small downslope term.
- Death while hanging adds a small release away from the ledge and downward;
  a short clearance trace suppresses the lateral release if blocked.
- Fire, poison, acid and drowning do not receive an extra launch unless the
  victim is hanging and needs the ledge release. Existing movement/gravity remain.
- Authored lateral impulses are damped against nearby brush walls. Physical
  collision, ground contacts, stairs and slopes remain owned by the solver.
- Impulses target torso/head physics bones where available; invalid vectors
  are rejected and impulse magnitude is capped at 60000.

These are authored cosmetic approximations, not recovered L4D1 physics values.
The 75 kg conversion is a tuning reference, not a runtime measurement of mass.
No recurring impulses, new collision entities, or nonfatal animation overrides.
Server-side corpse position/defibrillator synchronization is unchanged.

Validation: whitespace/diff checks only. No compilation, deployment or runtime
test performed, per user instruction. In-game tuning remains necessary: test
each fatal pin, third-strike Tank punch from front/back, wall/ground Charger
slam, acid/fire/bleedout, moving props and explosions. Check model-specific
head/torso physics bone mappings and transitions on stairs/slopes.
