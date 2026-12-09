# Optional magazine ammunition

Advanced match settings: **Sistema de cargadores de CS2**, off by default.
Lobby key: `game/advanced/magazine_ammo`.

Server controls, replicated to prediction:

- `ammo_magazine_system 0/1`: enable the requested magazine rules.
- `ammo_magazine_count 3`: initial spare magazines for each new firearm (0–30).
  Tube-fed shotguns receive the equivalent number of full tubes in loose shells.

Magazine-fed reloads discard the current loaded rounds at reload start. A complete
reload consumes exactly one full spare; an aborted reload keeps the spare and
leaves the gun empty. Full guns and guns with no full spare cannot start reloading.
Incendiary/explosive rounds in a discarded magazine are discarded too. Tube-fed
shotguns keep their existing per-shell reload. The M60 keeps its existing one-belt,
non-reloadable behavior; the grenade launcher consumes individual spare grenades.
Pistols become finite too. A newly acquired second pistol contributes its own
spares; dropped pistols contribute none.

The existing replicated reserve array stores rounds in whole-magazine multiples;
reload admission, consumption and HUD conversion use the weapon's clip capacity.
No new network/save layout is needed. Existing chapter snapshots and bot/player
takeovers already preserve these reserves. HUD reserves show magazine counts for
magazine-fed guns and shell counts for tube-fed guns. Client and server both
bypass the native infinite-pistol sentinel while this mode is enabled.

Ammo piles and firearm GiveAmmo pickups cannot replenish reserves in this mode.
Dropped weapons retain their loaded rounds but carry no spare reserve, including
drops on death. Fresh map weapons have the configured initial supply; replacing a
weapon with a fresh map weapon is allowed. This is an L4D campaign adaptation of
the user's requested rules, not CS2's round economy or a port of Source 2 code.
New chapters retain saved ammunition rather than automatically refilling it.
Set the option before starting the campaign; enabling it mid-map does not grant
free spares, and incomplete reserves cannot be combined into a full magazine.

All 29 base language catalogs and their TU overlays have the new menu token in
both playable and staging resources, using the existing dropdown typography.

Reference consulted: https://www.counter-strike.net/newsentry/532126482488623353
The no-replenishment rule here follows the user's requested specification.

Validation: `tests/validate_magazine_ammo.py` checks source connections and eleven
specification scenarios; `validate_advanced_lobby.py` checks 19 options, 3 pages,
resource syntax and localization references. These are source/specification
checks, not compiled or in-game validation. No compilation was performed.
