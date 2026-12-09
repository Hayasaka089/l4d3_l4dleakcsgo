# Lobby capacity and advanced search preferences

Source/resources only. No compilation or launch performed; builds remain with
the user as requested.

## Capacity controls

Advanced match settings now include:

- **Slots de survivors en campana**: default or 1–8 playable survivors. Expansion
  is restricted to campaign/realism and inherited campaign modes; modes declaring
  a native single-player limit retain that limit.
- **Jugadores por equipo**: default or 1–4. Versus/scavenge use equal survivor and
  infected limits, giving 1v1, 2v2, 3v3 or 4v4. Other non-campaign cooperative modes
  use the selected single-team count without expanding beyond four.

Stored keys are `game/advanced/campaign_slots` and `game/advanced/team_slots`.
Zero means mode default. A shared resolver supplies Steam lobby capacity,
normalized settings, launch validation and native team limits. Launch applies
`survivor_limit` and `z_max_player_zombies` before starting the map. The existing
32-client engine allocation leaves room for replacement bots; advertised human
capacity comes from the configured mode/team limits.

Automatic campaign bot population can allocate all eight raw character identities
on playable team 2. The primary four follow the selected survivor set; additional
identities use the opposite cast, avoiding duplicate character save slots. Explicit
L4D1 support actors retain team 4 and absolute model/voice identities. Weapon arms
resolve the cast exactly once. Existing eight-character transition snapshots are
preserved; no extra arrays with duplicate identities are introduced.

The host cannot use the slot dropdown to reduce capacity below existing lobby
membership. Inherited or mode-change overcapacity does not silently kick members:
Steam keeps room for present members, and launch refuses excess membership until
the host resolves it. Bot filling still respects its separate enable/disable option.
Campaign supply counts, custom scripts, and existing HUD teammate-card limits are
not automatically redesigned by this change.

## Search controls

Public search has an **Advanced option filters** button. It opens the existing
advanced-settings dialog in a separate preference mode:

- **Cualquiera / Any** leaves a setting unrestricted.
- Choosing a normal option value requires that exact advertised value, including
  multivalue friendly fire, survivor-set, voice, and slot settings.
- Preferences live in private archived client ConVars named
  `ui_public_lobby_filter_advanced_<key>`, with `-1` meaning unrestricted. They do
  not alter the current host's lobby settings.

Steam list requests include advanced string filters, then results are checked
locally as well. Quick-match selection uses the same rules. Joining a visible
result re-reads its lobby data so changed host settings cannot bypass preferences.
Closing the dialog saves preferences and restarts public search. Slot preferences
only apply to their relevant mode; campaign slots do not filter competitive games.

An active preference requires published, numeric metadata. Unknown/unpublished
values are rejected rather than assumed to be defaults. LAN server responses do
not currently include advanced rules, so they are excluded when relevant active
filters cannot be verified. Unrestricted searches retain them. Values describe
the host's advertised lobby configuration, not arbitrary out-of-band console changes.

All registered options are published/read using `terror_advanced_options.h`, so
the additional Mods option already present in the workspace is retained. This
registry also drives the dialog and its resource validator. The dialog now spans
four pages. Slot/filter controls reuse the existing dropdown/button styles; new
captions are supplied in base and TU language catalogs in both resource trees.

## Validation

- `tests/validate_lobby_capacity_filters.py`: source integration, 31 capacity
  specification cases, nine exact-value/unknown-metadata filter cases.
- `validate_advanced_lobby.py`: generated KeyValues syntax, command counts,
  navigation resources and localization references for every registered option.

These checks do not execute game code. Steam joins, eight-player chapter changes,
bot possession, campaign events, controller navigation and live team balancing
still require validation after the user builds and runs both game DLLs and
matchmaking. No runtime success is claimed.
