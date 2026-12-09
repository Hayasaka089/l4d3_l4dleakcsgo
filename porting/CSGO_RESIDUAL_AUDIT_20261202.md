# CS:GO residual audit — 2026-12-02

Scope: source review of inherited player, animation and movement paths. Do not
remove shared Source infrastructure or original CSGO targets. AGENTS.md requires
TERROR guards. No production changes, new builds or deployment in this review;
other MSBuild processes were active. Existing T-pose candidate fix is separate.

## Confirmed compiled or reachable residual paths

1. High: game/client/cstrike15/c_cs_player.cpp:2038-2043,5946 and
   game/server/cstrike15/cs_player.cpp:680-681,4496. Both construct the old and
   CSGO animstates alongside the independently constructed Terror state. The
   custom_player substring enables CSGO mode in both model setters. The new
   state calls Reset at construction; game/shared/cstrike15/csgo_playeranimstate.cpp:65-72
   changes layer ordering and server overlay count. Client SetSequence at 938
   forces 0 when the CSGO state is selected. This is a concrete risk for custom
   models, not proof of the stock Nick/Rochelle bug. First guard activation on
   both sides; then audit all old-state references before removing allocation.
2. High: server TerrorPlayer.cpp:2725 delegates to CCSPlayer::PlayerRunCommand
   (cs_player.cpp:1121-1196). Retain future-command rejection and generic input
   processing; separate CS weapon inspection/zoom-idle reset, bot debug controls
   and taunt movement lock after auditing Terror custom taunts. Do not delete
   the entire wrapper or bypass command validation.
3. High: client c_cs_player.cpp:6000-6011 overwrites interpolated position with
   network origin during CCSGameRules freeze. Terror synchronizes inherited
   freeze state for compatibility (TerrorGameRules.cpp:1277). Verify intro,
   transitions and prediction before removing the snap for Terror.
4. Medium: shared gamemovement.cpp:4529-4542 CSTRIKE15 landing punch is compiled
   in Terror (both project define families). Compare native fall path and
   client/server ownership before excluding it. Terror movement also delegates
   CCSGameMovement::LadderMove/OnLadder/DecayAimPunchAngle; lateral multiplier
   remains inherited (cs_gamemovement.cpp:576). Verify retail ladder behavior,
   ghost and survivor movement, stamina and recoil rather than replacing base.
5. Build isolation: client_terror.vpc:49 and generated project retain
   USE_ECONOMY_FEATURES and CSTRIKE15. Treat economy/schema, GC inventory,
   competitive and cosmetic code as dependency-removal candidates, not safe
   bulk deletions. Keep weapon definitions, generic Steam networking and Nakama.

## Already isolated — avoid regressions

- CTerrorPlayer::PostThink (terrorplayerthinks.cpp:188-230) calls CBasePlayer
  directly, so inherited PostThink radar scans, buy/bomb/rescue zone checks,
  Guardian distance damage, inventory coins/music/sprays are not executed by
  this main Terror tick. UpdateRadar is a native-confirmed no-op.
- ClientThink (c_cs_player.cpp:5085-5105) has a dedicated Terror branch; its
  CS equipment, Guardian and assassination HUD are behind #else.
- Client constructor event subscriptions (c_cs_player.cpp:2142-2184) exclude
  GunGame, C4, defuser, round and replay-specific events in Terror.
- SharedTerrorPlayer.cpp:765-799 owns collision rules on both DLLs. The
  CTerrorGameMovement PlayerMove override calls generic CGameMovement; do not
  confuse the CCSGameMovement ProcessMovement wrapper with its PlayerMove.
- Client C_BasePlayer::GetClientModelRenderable disables fast path under
  CSTRIKE15; do not blindly enable it, since Terror uses custom draws/glows.
- TerrorGameRules already bypasses CS round Think, restores retail cleanup
  list and view vectors; see STATUS.md:2856-2915 for previous evidence.

## Validation plan for subsequent changes

Guard one subsystem at a time; compile client and server with matching
network/prediction layouts, preserve original CSGO output. Compare retail and
port stock/custom model, idle/walk/run/crouch, incapacitation/revival, capture,
PVS and weapon transitions; test movement ladder, c1m1 window, ghost, chapter
transition and dedicated clients. Compare frame times before/after; no FPS or
network savings claimed without measurements. Preserve active user instance,
dirty tree and concurrent builds. No claim that residual modules cause the
reported stock T-pose without a rendered reproduction.
