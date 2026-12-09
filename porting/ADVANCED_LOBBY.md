# Advanced lobby configuration

Updated 2026-10-25. Fourteen options across two pages; only the host can
change lobby settings. Offline settings use the same keys. Resources are
staged in runtime/left4dead3/resource and ../game/left4dead3/resource.
English, Spanish and Latin American Spanish tokens are included.

## Console variables

Existing variables retain their original meaning:

- `mp_friendlyfire`: master friendly-fire switch. Lobby sets 0 for Disabled
  and 1 for the other modes.
- `sv_rescue_disabled`: 1 disables survivor rescue closets, 0 allows them
  subject to the existing game-mode rules.
- `vomitjar_radius_survivors`: 0 disables survivor bile exposure; enabling
  the lobby option preserves a positive configured radius, or uses
  `vomitjar_radius` (normally 110). Infected and survivor radii are checked
  independently, with the existing visibility checks.

New variables follow the naming style of the supplied L4D2 list. These are
project additions, not claims that the stock game exposes these names:

| Variable | Default | Meaning |
| --- | --- | --- |
| survivor_can_pass_throwers | 0 | Secondary attack passes molotov, pipe bomb or vomit jar to an eligible teammate with an empty slot. |
| survivor_can_be_incapacitated | 1 | 0 makes lethal damage kill directly. |
| survivor_can_hang | 1 | Enables ledge detection and grabbing. |
| survivor_limp_enabled | 1 | Enables health-dependent movement penalties. |
| survivor_permanent_death | 0 | Keeps saved dead survivors dead across campaign chapter transitions. |
| survivor_friendly_fire_mode | 1 | 0 off, 1 all, 2 gunfire, 3 fire, 4 explosions. |
| survivor_set_override | 0 | 0 campaign selection, 1 L4D1, 2 L4D2. |
| director_allow_cs_weapons | 1 | Allows CS:Source weapon selections; when off, fixed CS weapon spawns use equivalent standard weapons. |
| director_fill_teams_with_bots | 1 | Allows automatic team filling and disconnect replacement. |

Damage filtering retains the existing difficulty and bot damage factors.
Incendiary bullets count as gunfire; explosions take precedence over mixed
fire flags. Self damage and environmental damage retain their existing rules.
The survivor bile option is independent of friendly-fire damage modes.

Throwable-specific targeting, configuration and secondary attacks live in
`game/shared/terror/weapons/l4d_throwables.cpp` (there is no l4d_throwers
file in this checkout). The handoff calls `CTerrorPlayer::GiveActiveWeapon`,
the same server function used by pills and adrenaline, transferring the
existing entity and ammunition rather than creating another item.

Permanent death restores an observer state without a second kill event.
Explicit rescues and scripted respawns remain available. A new campaign and
the existing transition snapshot lifecycle retain their normal reset behavior.

## Validation

`validate_advanced_lobby.py` checks KeyValues syntax, duplicate controls,
flyout option counts and localization references for both resource trees.
Results are recorded in `advanced_lobby_validation.json`.
The final changes were not compiled or run in-game, as requested.
The update/extend/finalize scripts are one-time edit records; do not rerun
them against already modified sources.
