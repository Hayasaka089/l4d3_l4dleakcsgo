# Chicken/common infected duplicate actions - 2026-11-12

The previous chicken guard inspected only the immediate child. It did not describe the complete covering/buried action stack. Common infected scheduling also used immediate-child checks.

- Added a Terror-only, read-only IsActionInStack query to Action. It searches covering interruptions, buried actions and contained child actions without changing action layout or virtual slots.
- ChickenMain checks the complete stack before consuming a new threat; an existing ChickenFlee continues to own threat refreshes. Recovery postpones another interruption.
- InfectedBehavior checks the complete stack before scheduling mob chases, ambient routes or attack-command chases, and ignores updates while suspended.
- ChickenFlee and ChaseVictim yield with Done when interrupted by another instance of their own action. Normal recovery/shove/get-up interruptions still suspend and resume normally. Resuming beneath an obsolete duplicate discards that older action.
- Fixed a framework ownership edge case under TERROR: if OnSuspend returns Done for the last contained action, InvokeOnSuspend returns NULL. Preserve its parent before deletion so the replacement remains a child rather than being published as a new behavior root.

Validation:

- Release x64 compilation PASS for chicken_behavior.cpp, chicken_flee.cpp, InfectedBehavior.cpp and ChaseVictim.cpp with the final header. Used /Y- /Z7 for isolated checks, avoiding the shared PDB problem from the preceding task.
- Isolated C++ probe PASS. Extracted the production stack query, duplicate OnSuspend policies and replacement parent-preservation statements into a minimal harness. Covered root-level interruptions, a chase/flee beneath GetUp/Recover, missing names, ordinary interruptions and 1000 replacements. Parent linkage and replacement depth stayed stable. This is not an in-game behavior simulation.
- Scoped git diff --check PASS.

No full link, deployment or in-game validation. Verify repeated automatic gunfire, repeated mob/attraction orders, shove/recovery and seated get-up with behavior debug enabled after rebuilding server and restarting the map. Existing stacks belong to the old running DLL until it is replaced/reloaded.
