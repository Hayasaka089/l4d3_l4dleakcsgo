# L4D3 native reintegration ? 2026-12-09

## Scope
Reference: old repository archived HEAD 1daef71fd357a56195b5488251d0e7be09c80c4d. Preserve native L4D2 ownership. Exclude Screamer and new liquid simulation. Do not restore obsolete terror_* diagnostics. The previous directional crawl changes are superseded: terrorgamemovement.cpp restored byte-for-byte, related PlayerRunCommand and shared crawl changes reversed. Existing native forward crawl retained.

## Implemented source changes
- Native advanced settings window in gameui/l4d360ui, using CL4DFrame, CL4DBasePanel, L4D360HybridButton, native dropdowns and footer. Historical 37-rule schema, categories, pagination, presets, public search filters and authored resources. Source overlay adds buttons in applicable create/edit game settings and public browser. Search and commentary screens cannot open host settings. Both VPC and native x64 project definitions updated.
- Matchmaking reservation root now left4dead2, matching native ApplyGameSettings. Server reads the advanced block and applies bounded native ConVars for throwable passing, incapacitation, forward crawl, ledge hang, low-health slow, rescue, proximity voice, player votes, kick votes and teammate vomit.
- Native grenade handoff via ThrowWeapon and OnDropped, preserving normal secondary attack fallback; defaults disabled. Shared class contains client cooldown prediction and server transfer. No new movement simulation.
- Unsupported host rules are disabled in the UI and rejected for direct command/preset application; the historical search filters remain available to inspect advertised metadata. No claim that all rules have gameplay implementation.
- Previous proximity voice and optional limp/ledge/incap work retained.

## Validation
Final native GameUI isolated Release x64: vadvancedgamesettings, l4dbasepanel, vgamesettings, vfoundpublicgames: PASS 4/4. Native server/client/matchmaking isolated compilation: gameinterface, shared grenade (both DLLs), sharedterrorplayer (both DLLs), terrorplayer, mm_framework: PASS 7/7. Logs in porting/logs/l4d3_reintegration_native_ui1 and l4d3_reintegration_native_rules. Backup manifests in porting/backups/l4d3_reintegration_20261209. No full DLL link, no deployed files, no live runtime test. Concurrent MSBuild and unrelated edits observed; not overwritten or included in this work.

## Remaining
Other BaseModFrame windows, Green Flu Stories gameplay, extended slots, magazine ammo, recoil, injuries, cinematic/third-person/active ragdoll, environment and other unsupported gameplay rules need genuine native integration, not dummy ConVars. Complete compile/link, resource staging, lobby and gameplay testing still required. No Screamer or liquid system integration. No Git commit/push in this batch.
