# Common infected and Tank pursuit — 2026-11-01

User instruction: do not compile; user will build. No game process was changed.

## Decompiled references inspected

- Server/Exports/decompiled/by_class/InfectedAttack.decompiled.cpp: native InfectedAttack::ChaseVictim::OnContact, source line 0x219, recognizes prop_door* and func_door*. The SDK port accepted only the exact prop_door_rotating classname.
- Server/Exports/decompiled/by_class/TankIdle.decompiled.cpp, FUN_00aef850: tactical survivor-team visibility with flags 7, followed by furthest-survivor flow comparison. Those ordinary idle wake conditions are preserved.
- Server/Exports/decompiled/by_class/ZombieBotVision.decompiled.cpp, FUN_00a57350 and FUN_00a57460: recognition delay depends on arousal; vision range depends on arousal, obscured NAV and time of day. Existing ranges are preserved, rather than globally extending perception.
- Server/Exports/decompiled/by_class/IVision.decompiled.cpp, FUN_0075c5a0: cached eye-to-center LOS query. No wall-penetrating perception or extra visibility rays were added.

## Repairs

- Infected door interaction recognizes prop/brush door families. A closed checkpoint door may receive the existing continuous door-pounding animation and hit cadence without being made breakable or taking new damage. Open/opening checkpoint doors do not qualify for this protected-door interaction.
- LostVictim now performs the same obstacle interaction as ChaseVictim, toward the last observed location or route waypoint. It keeps its search window alive while interacting, then resumes searching when the obstruction is gone. It does not sample the hidden survivor's new position for navigation.
- An unspecified survivor-search range now uses FLT_MAX rather than the accidental sqrt(9999999) ~= 3162 unit cutoff. Explicit positive ranges remain unchanged.
- TankIdle rechecks the existing finale/mode aggression policy after spawning. Beginning an event after the child action was selected no longer leaves it idle until a survivor approaches. Explicit attack commands wake idle Tanks and record the known target without marking it visible.
- TankAttack retains its own ChasePath at all pursuit distances. Generic combat can update rock preparation without issuing a competing special-infected route. Committed throws/preparation still stop pursuit; the existing fallback handles an invalid chase route. Other special infected retain the previous navigation default.

## Validation and limits

- Manual review of signatures, call sites, door state/damage guards, and path ownership; git diff --check passes.
- No compiler, gameplay tests, NAV reachability measurements or behavior timing comparison was run. This is a repair of concrete gaps, not proof that the complete AI matches retail L4D2. Animation availability still depends on the model activities, using the existing fallback selection.

## Special-infected stability and climb support — follow-up

- Reviewed local exported HunterAssault, SmokerAssault, BoomerAssault, ChargerChargeAtVictim, JockeyAttack and ZombieBotLocomotion, alongside the actual NextBot Action::InvokeUpdate/SuspendFor lifecycle. Timed assault completion was retained: these behaviors suspend their decision action, so deleting that return would prevent reconsideration. No class-specific retail timing was invented from anonymous/truncated functions.
- Shared SelectVictim retains a valid victim while a generic ability windup is committed. Invalid/dead/pinned-disallowed victims still pass the existing policy and can be replaced.
- InvalidateNavigation separates route recovery from ResetCombat. Assault stuck/failure handling (Hunter, Smoker, Boomer, Charger and the custom Screamer) invalidates the failed route without cancelling ability timers. Recovery jumps require grounded, non-traversing locomotion. Route failures retry at 0.1 seconds; valid-route planning remains at 0.5 seconds. Jockey/Spitter/Tank share the navigation retry change.
- Tank climbing checks the proposed obstacle, its current ground entity, and the real landing support. Players/combat characters and objects parented to them cannot be used as ledges, regardless of team. This applies in SIBotLocomotion, which the live Tank bot actually allocates; the otherwise unused TankLocomotion wrapper was not patched instead.
- Common climbing now requires an actual, non-solid, walkable support hit, rejecting empty air and steep walls. IsAbleToClimbOnto also rejects combat characters and actor-parented props (shared by Witch locomotion).
- ChaseVictim/InfectedAttack protect traversal both before navigation and immediately after it can start a climb, preventing their run/punch activity from replacing the climb sequence. LostVictim, Wander, AmbientMob and Alert defer voluntary transitions during traversal. Burning/stumbling/death retain their existing interruption handling.
- Source/signature/guard review and git diff --check only. No compilation, gameplay tests, or claim of full retail AI equivalence. Requested next validation: each special's committed attack, moving-door repath, common ledges with real NAV, and Tank beside live/dead/teammate actors and actor-parented props.
