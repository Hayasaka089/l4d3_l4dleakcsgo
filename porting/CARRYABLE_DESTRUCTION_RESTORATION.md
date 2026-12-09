# Explosive props and carried proxies — 2026-10-31

## Diagnosed paths

- c1m2_streets_d contains gascan001a and propanecanister001a as
  prop_physics. Fixing only weapon_gascan/weapon_propanetank cannot fix these.
- CBreakableProp::Break previously used the model's HL2 ExplosionCreate and
  break-model gib path for these props. It now routes the four recognized
  explosive models through the existing shared carried-item effects.
- CTerrorWeapon::UpdateOnRemove restores a hidden backing map prop. Destruction
  previously dispatched its effect, then removal could restore that prop intact.
  Destruction now releases and kills the original through its own Event_Killed,
  which preserves its map OnBreak and avoids a second independent explosion.

## Changes

- Commit LIFE_DEAD, DAMAGE_NO and hidden/non-solid state before callbacks or
  chain damage. Reentrant Break/Event_Killed calls cannot detonate again.
- Keep break_prop and OnBreak; bypass HL2 explosion/gibs for recognized props.
  Other physical props retain their existing behavior under the TERROR guard.
- CGasCan guards its own OnKilled callback before firing it, including repeated
  direct calls; its destruction-started state is saved.
- ReleaseCarriedProp clears the backing handle first and never restores an
  entity already marked for deletion. Normal throws/drops still restore props.
- Both placed props and carried weapons precache the existing shared effects.

## Validation and limits

check_carryable_destruction_source.py passed: source ordering/guards, preservation
of outputs, proxy consumption and actual supplied c1m2 prop_physics coverage.
Changed-file whitespace checks passed. No compiler, deploy or game launch.

The existing tank blast still reuses immediate pipe-bomb detonation. This fix
does not establish native propane/oxygen damage, fuse or particle parity.
Verify chain explosions, map OnBreak, pickup/drop and disappearance in-game.
