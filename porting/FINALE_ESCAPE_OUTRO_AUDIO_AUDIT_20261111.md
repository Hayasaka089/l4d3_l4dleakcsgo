# Finale placement and outro scene audio — 2026-11-11

User requests: restore survivor placement in the safe area during campaign escape, and silence background/weather sound while outro/credits music plays. No compilation, game launch or map edits.

## Original escape route

The retail input descriptor at server.so ELF 0xf0c1b8 selects 0x4db760 (Ghidra FUN_004eb760). Its actual disassembly follows CLogicRelay callers (EHANDLE at 0x470, accessed at 0x4db958) until it finds CTriggerMultiple. It collects live team-2 players in that trigger's touching list; absent a trigger it collects live survivors globally. An empty trigger list does not mean all survivors escaped. The public mapping report describes the original dependency on the escape trigger still being active: https://steamcommunity.com/app/550/discussions/3/4038104133473807529/?l=english.

Native Director helper 0x87ac10 (Ghidra FUN_0088ac10) receives that list, sets escape state 2 and emits finale_vehicle_leaving with survivorcount. The actual positioning helper at 0x87a780 (FUN_0088a780) gathers info_survivor_position, separates character-named and ordered markers, and calls the original position setter 0x99f990. That setter's existing port adapter takes parent/freeze/HUD/sequence ownership. Named positions have precedence; unnamed markers are used in authored order. Neither proximity to the relay nor left/right substrings determine the destination.

ForceSurvivorEscapePositions now follows this collection/placement route. Removed the old nearest-cluster, left/right-name, fixed-four and no-intro-sequence restrictions. The SDK's existing GameMode marker filter remains necessary because inactive Survival markers also exist in its entity pool. Existing authored position setter is used instead of a raw Teleport. Relay caller handles are saved and updated only when a Trigger input is accepted, under TERROR; non-Terror relay behavior is unchanged. A visited list bounds malformed cyclic relay chains.

Read-only VMF inventory confirms c5m5 defines survivor_pos1..4 in its hidden safe area, and c6m3 defines train_survivor_pos1..4. Their outro relays request FinaleEscapeForceSurvivorPositions. The same map files also contain Survival-only spawn markers, which must remain mode-filtered. No map names or coordinates were added to gameplay code.

## Audio scope and limits of native evidence

Original StatsCrawlMsg/CreditsMsg callbacks resolve at client.so 0x83dbc0/0x83dd50 and enter the shared crawl initialization path at 0x83d860. Those paths and the original info_survivor_position route were inspected. No standalone original command that globally mutes ambient audio while preserving music was established from those functions. The audio change below is an explicit SDK adaptation to the requested behavior, not a claim that a guessed native mixer name was recovered.

The existing per-GUID sound mix adapter now applies scene silence while the real stats/credits UI is active, including late joins, or while Event.ScenarioWin is playing before the crawl starts. Dynamic music is recognized by its actual layer GUID, preserving custom waves outside music/. Ordinary music/ waves and player voice channels are retained. Newly started scene sounds are also mixed each update. Existing original-volume tracking restores the scene when neither outro condition applies, and existing level shutdown restores tracked sounds. No volume cvar, permanent rain disable, map-specific audio list, missing mixer alias or StopAllSounds command was added.

## Verification

- Native input descriptor, relay caller access and position-setter call assertions passed.
- Source checks confirm trigger selection, empty-trigger semantics, named/ordered placement, cycle termination and removal of proximity/name guesses.
- Decision-table simulation covers relay chains, cycles, no caller, empty trigger, music/voice preservation and restoration from silence. It is a model check, not compiled gameplay execution.
- Native original callback/marker inventories were read; non-Terror relay code matches HEAD after selecting guards and ignoring comments/whitespace.
- Scoped git diff --check passed. In-game rescue eligibility, safe placement, camera visibility, late joins and audible transitions still require a build and playtest by the user.
