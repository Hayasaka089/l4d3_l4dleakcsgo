# Community audit: use actions, revive, defib and incap yaw (2026-12-08)
Status: applied native C++ source, 15 successful isolated Release x64 compilation operations across final passing batches. No full link or gameplay validation; no MDL edits, no sendtable additions, no host/netchan changes.

## Public sources and date scope
- Official update archive: https://store.steampowered.com/oldnews/?appgroupname=left+4+dead+2&appids=550&feed=steam_community_announcements&headlines=0
- AlliedModders index (2013-2026): https://www.sourcemod.net/plugins.php?mod=6&order=0&search=1&sortby=title&title=fix
- Healing distance fix (2023-01-25): https://forums.alliedmods.net/showthread.php?p=2796406
- Air revive (2023-02-28): https://forums.alliedmods.net/showthread.php?p=2800437 ; report's exact plugin implementation unavailable; native ground support check preserves self, ledge and elevator paths.
- Defib wrong targets/clones (2019-2023): https://github.com/LuxLuma/Left-4-fix
- Incap body_yaw (#8178, 2026-07-17, analysis comment 2026-08-16): https://github.com/ValveSoftware/Source-1-Games/issues/8178 ; video https://www.youtube.com/watch?v=KAIXRYL7npk (linked by report; not frame-reviewed).
- Candidate deathfall view locks: https://github.com/SirPlease/L4D2-Competitive-Rework/blob/master/addons/sourcemod/scripting/l4d_fix_deathfall_cam.sp
- Candidate #8222 Survival disconnected participation: https://github.com/ValveSoftware/Source-1-Games/issues/8222 (2026-08-19, video https://youtu.be/e7xDuq0qHJE; time record semantics still require investigation).
- Candidate Witch stumble (2026-03-14): https://forums.alliedmods.net/showthread.php?p=2843202 ; full page unavailable.
- Candidate reload with custom magazine size (2020-2024): https://forums.alliedmods.net/showthread.php?t=327105 ; precise source repro pending.
- Candidate saferoom +use (2024): https://forums.alliedmods.net/showthread.php?t=346254 ; full thread unavailable.
- Candidate 2013 fireaxe voice baked into model animation #1380 and pistol worldmodel #5160 skipped pending no-MDL solution; do not alter model assets.
- Candidate Jockey hitbox/interpolation #8016 (2026) not patched without proving lag-compensation cause.

## Applied source changes
1. firstaidkit: existing 96-unit non-incap player hull distance metric of FindUseEntity, cancel when target leaves range. No new convar. Guard invalid player cast for interrupted events.
2. basebackpackitem: check alive owner, capture and target state; cancel rejected StartUseAction, require matching action, do not complete invalidated timer in same tick; invalidate before owner-null return; stop only matching current use action, guard completion.
3. defib: reject obsolete/deleted/living/wrong-team corpse targets before start and during action, cancel outside original use range.
4. terrorplayer: StartReviving checks valid survivor/target and ordinary ground support, self-revive preserved. StartUseAction validates action/target/duration. StopUseActions clears reciprocal matching links and orphan local state. ResetActionProgress uses actual owner and its active item; avoids null owner. Mismatched revive link does not cancel another rescuer's valid link.
5. terrorplayerthinks: cancel if rescuer or target no longer valid or linked; regular air/ladder check with elevator/ledge exception; final timer checked only after interruption tests. Initial CHandle operator mismatch caused compilation failure; corrected to resolved pointer and recompiled.
6. terrorplayeranimstate: #8178 conditionally avoids +/-90 folding for incapacitated survivors when existing body_yaw range reaches +/-179 degrees. Existing narrower or missing parameters retain original behavior; looping pose takes short angular path. No model inspection confirms all retail assets yet.
7. terrorplayer.h/cpp: corpse identity uses server-side CHandle rather than ambiguous character lookup; explicit dead survivor bot/human replacement transfers ownership; reject incorrect/already-live revive even for direct script callers; claim corpse and copy transform before Spawn. No network changes. If owner disconnected without a valid replacement, refuse revival rather than guess identity.

## Compilations
- community_useaction_hayasaka890_20261208_172916: 6/6 PASS server/client basebackpackitem, firstaidkit, defibrillator
- community_revive_hayasaka890_20261208_173112: 2/2 PASS after CHandle fix
- community_incap_yaw_hayasaka890_20261208_173415: 2/2 PASS server/client animstate
- community_defib_identity_hayasaka890_20261208_173629: 5/5 PASS server terrorplayer, defibrillator, survivorrescue, terrorplayerthinks, survivorbehavior
All logs in porting/logs/. Last pass includes header change and final server sources. Existing compiler warnings remain; no final compilation errors.

## Backups
- porting/backups/community_useaction_hayasaka890_20261208_172916/manifest.json
- porting/backups/community_revive_hayasaka890_20261208_173112/manifest.json
- porting/backups/community_revive_compile_hayasaka890_20261208_173243/manifest.json
- porting/backups/community_incap_yaw_hayasaka890_20261208_173415/manifest.json
- porting/backups/community_defib_identity_hayasaka890_20261208_173629/manifest.json

## Runtime tests still needed
Heal same/other survivor standing, ladder, moving elevator, Tank punch, Jockey capture, interruption in completion tick, adrenaline, gascan/cola/upgradepack/defib, level transition forced CompleteAction. Revive normal, self, ledge, falling, mutual links, elevator, fire/reload/shove, last tick, bot/human. Defib dead clone, same character alive, dead owner transfer, disconnected with replacement, simultaneous users, rescue closet and script. Incap pose existing model range, 180-degree wrap, attack direction and lag compensation.
No 90-post-TLS runtime-validated count increment. Community reports remain candidates unless reproduced in port and verified after patch. No DLL deployment; full project link and gameplay test are pending. Header change requires coherent rebuild of dependent server targets.
