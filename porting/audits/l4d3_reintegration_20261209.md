# L4D3 reintegration on the native L4D2/CSGO base - 2026-12-09

Reference: Hayasaka089/Left4Dead3-CSGOBranch, master `1daef71fd357a56195b5488251d0e7be09c80c4d` (remote HEAD verified; local bare archive matches). Target: Hayasaka089/l4d3_l4dleakcsgo, main, `5b1a5a41edbcfa0ba8c95397068178ee660bd781`. No merge, no cherry-pick and no change to either remote.

## Inventory (static candidates, not runtime coverage)

- Old gameplay definitions: 1609; names also found in current source after phase 1: 1279; missing candidates: 330, including 49 `terror_`-prefixed. Three missing names implemented in phase 2. Regex scan may miss macro variants, duplicate definitions or inactive project units; do not treat as a runtime command registry.
- Name/path mapping: 499 candidates, 485 without a unique normalized match, 106 ambiguous. Many original files were relocated or renamed; missing path does not prove missing functionality. The first recursive GitHub tree was truncated; subsequent comparisons use the complete local archived tree.
- Full source/path and command inventories: `porting/backups/l4d3_reintegration_20261209/mapping.json`, `comparison.json`, `commands.json`. Do not import old headers or old UI implementations wholesale.

## Applied changes

1. Directional incapacitated crawl: `survivor_allow_crawling` stays off by default; existing `survivor_crawl_speed` bounded, `survivor_crawl_back_speed` and `survivor_crawl_side_speed` restored. Preserve analog magnitude, normalize diagonal input, reject invalid input, block crawling while revived, pinned, hanging, stunned or mounted. Native player command, shared prediction and original movement owners.
2. Proximity voice: `sv_voice_proximity`, `sv_voice_proximity_range`, `sv_voice_dead_echo_delay`, `sv_voice_dead_echo_gain`. Default off; mode 1 living teammates nearby, mode 2 dead teammates non-positional (existing engine echo path). Existing mute mask retained. Explicit proximity mode takes precedence over `sv_alltalk`; normal mode preserves previous behavior. No duplicate `survivor_voice_mouth` (already defined in engine).
3. `survivor_can_be_incapacitated` defaults 1; disabled mode takes native death path instead of starting survivor incap. Tank incap unchanged. Forced-incap damage follows native death branch when disabled.
4. `survivor_can_hang` defaults 1; disabled mode prevents new ledge grabs and retains ladder grabs. Existing hanging state is not forcibly interrupted.
5. `survivor_limp_enabled` defaults 1; disabled mode bypasses normal low-health running/walking penalty and health-scaled Jockey mounted speed. Water, adrenaline, zoom and other original caps remain. Wounded animation selection intentionally unchanged as in old movement-only switch.

## Verification

- 6 unique changed cpp files, 0 new headers, 0 new network fields. Before/after SHA-256 chain verified against two manifests. 14 isolated x64 compile operations passed (9 unique DLL/unit pairs); each object nonzero; no C++ errors in logs. Logs: `porting/logs/l4d3_reintegration_20261209_phase1` and `phase2`. Not a linked DLL build or a gameplay test.
- No changes to playable `../game`, Steam retail, old remote or Git history. No commit/push performed.

## Remaining integration

Prioritize actual consumer wiring and tests before restoring old cvars: magazine ammo, realistic injuries, shoulder rule and first-person actions/legs, survivor hitgroups, ragdolls and defib state, day/night environment, pass throwables, weapon recoil, Director/modes, SurvivorBot and infected bot behavior, special entities, additional weapons, destruction/liquid systems, lobby/settings resources, visual/audio features. Review each against the original L4D2 owner and current VPC, save/restore, net/prediction contracts, avoid unnecessary headers and obsolete terror_ diagnostics. Old command prefix alone is not proof of uselessness; do not remove required live commands. Existing matchmaking metadata keys are not proof of UI or server launch wiring. No full link, deployment or runtime verification yet. Test mode 0/1/2 with voice mutes/alltalk, directional crawl including ledges and pins, forced incap, ladder/ledge and low-health speeds in listen and dedicated builds.
