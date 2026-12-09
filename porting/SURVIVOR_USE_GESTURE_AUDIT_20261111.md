# Survivor interaction gesture — 2026-11-11

## Current user scope

The user says map effects/performance and the vote-restart crash are already fixed. Skip those items and other previously corrected items in the same list. This change addresses the remaining pickup/interaction/door gestures only. No compilation or game launch was performed.

## Original evidence

- Retail server.so primary CTerrorPlayer RTTI vtable at ELF 0xd0b6a8: slot 442 resolves to 0x987090, OnUseEntity. The older public offset list is useful for method identity but is not a current binary layout: https://wiki.alliedmods.net/CTerrorPlayer_Offset_List_(Left_4_Dead_2).
- Disassembly is necessary here: the local Ghidra FUN_00997090 truncates the function at an incorrectly inferred non-returning call.
- Native 0x987108 supplies event 64, data 0, and 0x987113 dispatches through virtual offset 0x7fc. The native handler excludes null targets, teams other than 2/4, player targets, active-weapon reload and m_usingMountedWeapon before this event and player_use.
- Weapon datamap descriptor at 0xf04aa4 identifies m_bInReload at 0x1459. The native use handler reads that byte at 0x9870ec. Named send-property registration near 0x9beae7 identifies m_usingMountedWeapon at player offset 0x33bd, read by 0x9870f5. It does not test the adjacent m_usingMountedGun byte.
- CTerrorPlayerAnimState RTTI vtable at 0xc1e188 resolves its event handler to 0x508480 (Ghidra FUN_00518480). Case 0x40 selects activity 699 in gesture slot 0. The port already maps its symbolic PLAYERANIMEVENT_PLAYER_USE to ACT_TERROR_ITEM_PICKUP in that slot.
- SourceMod's maintained original animation-event definitions independently identify PLAYERANIMEVENT_PLAYER_USE = 64 as originating in CTerrorPlayer::OnUseEntity: https://github.com/SilvDev/Left4DHooks/blob/main/sourcemod/scripting/include/left4dhooks.inc.
- Original mounted VPK sequence descriptors contain Pickup_Standing_M4 / ACT_TERROR_ITEM_PICKUP in anim_biker, anim_namvet, anim_teenangst, anim_mechanic, anim_coach, anim_producer and anim_gambler. survivor_manager includes anim_Biker.mdl, so Louis shares that bank. The supplemental anim_manager is not his main animation bank.

## Change

CTerrorPlayer::OnUseEntity now requests the existing symbolic animation event before player_use, with the original team/target/reload/mounted-weapon exclusions. This restores the missing connection to the existing gesture handler and TE_PlayerAnimEvent replication. No new activities, sequence-number constants, character exceptions or map-name checks were introduced.

SurvivorUseObject calls the shared OnUseEntity notification before its direct Use call. Other bot actions already press the use button and go through PlayerUse. The direct-use adapter rechecks its target handle/deletion state after notification because game-event callbacks may remove the target.

## Verification and limits

Native vtable/event instruction and named field-offset checks passed. Source ordering and single-dispatch checks passed. The seven original main animation banks were read and the pickup sequence/activity descriptors verified; Louis's original include path was checked separately. Existing server TE dispatch, client TE receiver and Terror client animation forwarding were inspected. Focused git diff --check passed.

These are source and original-binary/resource checks, not compilation or gameplay proof. After the user builds, verify human and bot interactions with doors, ammo/upgrade piles and weapons; verify no pickup gesture during reload, mounted-weapon use or teammate rescue. Weapon switching may select its own authored deploy gesture, as already implemented; this change does not assert full gesture-layer blending parity.
