# c1m2_streets tanker frame stall — 2026-12-01

## Root cause

`CMDLCache::ProcessPendingAsync()` returned early for missing or zero-length
optional PHY files, bypassing the loaded flag normally set by
`ProcessDataIntoCache(MDLCACHE_VCOLLIDE)`. Repeated collision queries therefore
reissued synchronous filesystem opens. The Terror-only fix caches the
completed missing/empty result using the existing collision-loaded flag;
successful collision parsing and explicit collision reload remain unchanged.

## Controlled diagnostic

Isolated x64 listen-server runtime, 1280x720, c1m2_streets, unchanged game DLLs
and content. VProf reports and main-thread filesystem traces:

- Before: `porting/logs/tanker_perf_fa82f0fff823/`.
- After: `porting/logs/tanker_perf_a62829076159/`.
- Matching position and view: -6512 -1088 390, yaw 150.
- Before: 16.66 FPS, 60.04 ms/frame (97 frames).
- After: 70.56 FPS, 14.17 ms/frame (406 frames).
- Two-second filesystem tracing window: 959 near-cable, 115 trailer, 74
  far-cable and 34 cab PHY opens before; zero tanker PHY opens afterward.
- After: 54.15 FPS looking away and 73.11 FPS at the approach point. Do not
  treat the away samples as an exact A/B because the baseline view readback
  was yaw 150, not -30. Post-patch no-AI/no-render diagnostic did not complete
  because the player was displaced from the requested position; these samples
  are excluded. Bot activity is not deterministic, and VProf measures CPU
  timings. Other repeated reads of `scripts/gamemodes.txt` remain out of scope.

## Build and deployment

`datacache_terror.vcxproj`, Release x64, compiled and linked successfully.
Only datacache.dll was replaced in the isolated runtime, then deployed to
`../game/bin/x64/datacache.dll` after verifying no game process was running
and verifying both original and new hashes. Original backup:
`porting/logs/tanker_perf_a62829076159/datacache_live_backup.dll`.

Installed SHA256: `0D86698D4D0ADBE9D38D3525060B069BFC1EB90C85C65F6DF514EA2D47AA0800`.
Original SHA256: `2C357B9B0B264C3E342924D670273E5718F7429346674FB8AAFEA49CBF217099`.

No map, physics assets, graphics settings or AI were removed or edited.
