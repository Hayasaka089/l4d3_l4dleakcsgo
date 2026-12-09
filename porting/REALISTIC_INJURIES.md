# Optional realistic injuries

Advanced match settings: **Heridas realistas**, disabled by default.
Lobby key: `game/advanced/realistic_injuries`.
Console switch: `survivor_realistic_injuries 0/1`.
These are gameplay rules, not a physiological simulation.

## Behavior

- Falls below 15 accepted damage do not injure a leg. At 15 damage a mild injury
  begins; 70 damage produces maximum severity. Further significant falls can
  worsen the injury. Existing fatal-fall and incapacitation rules still apply.
- Leg injuries use the existing injured animations. At maximum severity the
  normal running cap is 110 rather than 220; walking and crouching are reduced
  less. The injury cap does not multiply an already slower low-health running
  speed. Pinned, mounted, crawling and observer movement retain their own rules.
- Accepted fire damage accumulates burn trauma, including damage absorbed by
  temporary health. The first 10 points cause no maximum-health penalty. Further
  trauma reduces maximum health by one point per two damage, up to 35 points or
  40% of the original health pool, whichever is smaller. Damage rejected by
  immunity, scripts or friendly-fire rules cannot generate wounds.
- Recovery starts after 20 seconds without accepted damage. A full leg injury
  takes 480 moving seconds to recover, maximum burn trauma 600. Standing still
  on solid ground recovers 1.5 times faster. Recovery pauses while incapacitated
  or hanging. It does not progress during level loading or while dead.
- A completed medkit reduces leg severity by 50% and burn trauma by 40% before
  calculating health restored. Interrupted medkits do not treat injuries.
  Adrenaline eases part of the handling penalty; it does not heal the leg.
- Recovering the maximum-health ceiling does not grant health. Medkits and the
  normal health grant path respect the current ceiling. Incapacitation and ledge
  health pools are never clamped to the upright survivor ceiling.

## Persistence and reset

Both wound severities, the applied health penalty and recovery delay are saved
in chapter snapshots. Entering a chapter credits 60 equivalent recovery seconds,
so serious wounds can remain in the next map. Restore never writes the improved
severity back to the snapshot: repeatedly retrying that checkpoint cannot stack
the rest credit. Actual fresh spawns reset wounds; a transition then reapplies
its snapshot. Human/bot swaps and replacement bots copy the body's wound state.
Engine save/restore fields include injury timers with FIELD_TIME.

Turning the option off clears wounds and removes its maximum-health penalty;
it does not restore lost current health. Infected do not receive these wounds.
The health ceiling preserves the existing maximum pool rather than forcing 100.

## Tuning

All new variables use bounded values. Only the switch and movement factor need
replication; recovery and damage processing are authoritative on the server.

| ConVar | Default | Meaning |
|---|---:|---|
| survivor_injury_speed_scale | 0.5 | Full-injury running-speed fraction |
| survivor_injury_fall_threshold | 15 | Minimum damaging fall for a leg injury |
| survivor_injury_fall_damage_full | 70 | Fall damage for full severity |
| survivor_injury_recovery_delay | 20 | Delay after accepted damage, seconds |
| survivor_injury_leg_recovery_time | 480 | Full leg recovery while moving, seconds |
| survivor_injury_burn_recovery_time | 600 | Full burn recovery while moving, seconds |
| survivor_injury_burn_threshold | 10 | Fire trauma before health-cap loss |
| survivor_injury_burn_health_limit | 35 | Maximum points removed from health cap |
| survivor_injury_checkpoint_recovery | 60 | Recovery credited entering a chapter |

## Verification limits

`tests/validate_realistic_injuries.py` checks replicated/save fields, takeover,
accepted-damage ordering, treatment ordering, and numerical specification cases
for thresholds, recovery, health caps and speed limits. The advanced-lobby
validator checks 20 options across 3 pages and localization references in both
resource trees. The menu uses the existing typography and has translations in
the base catalogs and TU overlays.

No compilation or in-game verification was performed, as requested. Animation
appearance, movement prediction, live damage and actual map transitions still
need to be checked in the game after the user builds both game DLLs.


## Expanded injury logic (no HUD changes)

Localized accepted bullet, pellet, slash and blunt impacts now injure arms or
legs using a same-tick, same-attacker trace witness. Unlocalized damage does not
reuse a stale head/limb hitgroup. Head trauma and sufficiently damaging blasts
cause short-lived concussion; arms reduce accuracy and slow magazine and
per-shell reloads. These penalties use replicated state and shared prediction.
Capped bleeding from cuts/bullets drains up to 0.75 health/second through the
normal damage path (including incapacitation), without recursively generating
wounds or resetting recovery delay. It pauses while downed or hanging; clots
slowly while moving and faster at rest after the damage cooldown. God mode,
noclip and chapter transitions do not accumulate delayed bleeding damage.

Completed medkits stop bleeding, halve arm and leg injuries, reduce concussion
by 25%, and reduce burn trauma by 40%. Pills relieve part of the arm-related aim
penalty for 45 seconds; adrenaline offers similar relief but cannot repair a
structural leg injury. No new HUD, interface or localization modifications were
made in this expansion. These are deliberately bounded gameplay abstractions,
not a claim to reproduce human physiology or diagnose real injuries.

New server tuning: survivor_injury_bleed_rate (0.75),
survivor_injury_bleed_clot_time (90), survivor_injury_arm_recovery_time (360),
survivor_injury_concussion_recovery_time (120). Wounds persist through chapters,
engine saves and human/bot handovers; pain-relief duration is saved relative to
the old map clock. Fresh respawns clear wounds. No compilation performed.
