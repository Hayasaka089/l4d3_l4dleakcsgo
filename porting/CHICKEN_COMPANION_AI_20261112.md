# Chicken companion AI - 2026-11-12

Terror-only changes in the existing chicken server/client files.

- A successful physical head hop now enters a separate perched state. The networked parent carries the chicken with its owner; ground locomotion is suspended while perched. The chicken leaves after 15-40 seconds, on danger, owner loss/death, deep water, or insufficient clearance. Restore detaches transient perches. Eye height handles crouching; swept local collision bounds prevent following the owner into a ceiling.
- Hearing handles weapon_fire, weapon_reload, player_footstep, player_jump, player_hurt, player_death, player_use and heal_success/player_shoved. Gunfire and danger cause escape; quieter events draw attention. Distance, visibility muffling and reaction cooldowns limit responses. Automatic fire refreshes one escape action; escape timeout returns to following.
- Following keeps up to 24 recent grounded owner positions, tries up to six older reachable goals if the owner cannot be reached, removes consumed history, and recalculates on arrival. Search limits are 12000 units of separation/16000 route units instead of stopping at 2000/4000. Existing checked window descent and slow falling remain.
- Head yaw/pitch are replicated and smoothed. The supplied chicken.mdl contains a head bone and zero local pose parameters: the client applies missing look controls to that bone in model space, respecting its animated parent axes. Models with head_yaw/head_pitch pose parameters use those instead.

Validation: all seven chicken server translation units and c_chicken.cpp compiled successfully in Release x64, without linking/deploying. Initial normal PDB compilation hit C1041/C1902; isolated final client and behavior/flee checks passed using /Y- /Z7 to avoid the debug database. Scoped git diff --check passed.

No in-game validation or DLL deployment. Both client and server must be rebuilt together because DT_CChicken gained head angle properties. In-game checks still required: physical head landing, walking/running/crouching/jumping while perched, a low doorway, gunfire while perched, repeated automatic fire, independent dismount, owner death/disconnect, restore, and c6m2 window/stair following.
