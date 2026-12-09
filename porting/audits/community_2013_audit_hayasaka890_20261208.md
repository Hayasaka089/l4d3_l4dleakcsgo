# Community-driven L4D2 2013 compatibility audit - 2026-12-08

Sources researched (public descriptions, comments, changelogs and video metadata; videos not played frame by frame):
- 2025-11-09 revive animation interrupt: https://steamcommunity.com/sharedfiles/filedetails/?id=3602546946 . Comment reports recurring shell insert sound while reviving with a shotgun. Local deploy event overwrote the revive gesture. Source guard applied; no workshop script imported.
- 2024-12-29 residual Charger speed after team swap, clips: https://github.com/ValveSoftware/Source-1-Games/issues/6912 . Applied stale ability ownership/class/life/ghost guard to both speed override methods. Does not establish that this is the only cause of the reported bug; check spawn/base speed and reproduce.
- 2023-08-24 empty pistol worldmodel reload: https://github.com/ValveSoftware/Source-1-Games/issues/5160 . Local pistol and magnum use existing reload activities irrespective of clip state; actual model sequence path still requires validation. Do not invent activity.
- 2024-09-22 local camera stutter, corroborating comments 2026-03-09: https://github.com/ValveSoftware/Source-1-Games/issues/6367 . Local view bob had uninitialized cache fields and unguarded divisions; fixed separately. No evidence yet that these cause the reported prediction stutter. Do not force fake lag.
- Held shove after weapon switch: https://forums.alliedmods.net/showthread.php?t=327640 (2020-10-16). Local Deploy resets released-alt-fire latch even if held; TrySwing rejects it until release. Candidate, confirm expected behavior and cooldown before altering.
- Community fixes index: https://steamcommunity.com/workshop/filedetails/?id=1186253777 (Smoker drag on obstacle, spawn sounds, common death animation, etc.).
- Patch histories: https://store.steampowered.com/oldnews/?appgroupname=left+4+dead+2&appids=550&feed=steam_community_announcements and https://gist.github.com/Tsuey/b27909f56f7b9546f7a66bb8b98f82ab . M60 calm walk and MP5 rifle animation paths already present; avoid duplicating TLS agent.
- Video reference, not independently reproduced: https://www.youtube.com/watch?v=uTMQMyKuHlw survivor death animation loop (2014); https://www.youtube.com/watch?v=EvsiRDNL8pw TLS movement comparison (2020).

Applied native source fixes:
- terrorplayeranimstate.cpp: prevent deploy from replacing active revive gesture; validate weapon for fire/reload events and paired captor animstates for aim yaw.
- helpinghand.cpp: owner and Terror player cast guards.
- charge.cpp: both speed overrides require active living non-ghost Charger with matching custom ability; invalid survivor character cannot index hit array (reject repeated hits for unassigned character).
- animation.cpp: HasAnimationEventOfType and GetAnimationEvent validate sequence availability, lower bounds and event cursor lower bound.
- baseshotgun.cpp: reset reload state when owner absent; action/revive cancellation also considers shotgun-specific reload state; empty-clip attack guard no longer prevents required action/revive abort.
- clientterrorplayer.cpp: initialize bob cache/time/frame; safe floating point phase and bob configuration checks.
All edits marked Hayasaka890. No protocol changes, no host/netchan changes, no assets or retail files touched.
Validation: 8/8 + 3/3 isolated Release x64 objects; no full link/runtime test.
Backups:
- porting/backups/community_2013_audit_hayasaka890_20261208_171959/manifest.json
- porting/backups/community_followup_hayasaka890_20261208_172210/manifest.json
Logs:
- porting/logs/community_2013_audit_hayasaka890_20261208_171959
- porting/logs/community_followup_hayasaka890_20261208_172210
Remaining: actual revive while switching and continuous fire, shotgun reload/revive sound, Charger->survivor team swap, prediction stutter, pistol empty worldmodel, held shove behavior, Smoker blocked drag, defib and death phases. Do not count unverified candidates or code-only patches as runtime-validated post-TLS fixes.
