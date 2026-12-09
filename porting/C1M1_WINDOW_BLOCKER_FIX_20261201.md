# c1m1_hotel window and ledge collision regression

## Evidence

- Live user instance: `getpos_exact` moved from `(2318.334473, 7409.459961,
  2656.031250)` to `(2319.999512, 7543.968750, 2656.031250)` and stopped while
  forward was held. `invisible_wall_live.log` records the observation.
- The installed BSP v21 has no intersecting world brush along the subsequent
  150-unit horizontal hull sweep at that point. Ordinary VScript TraceHull
  uses COLLISION_GROUP_NONE, so it does not expose movement-only blockers.
- `CommentarySystem.cpp` loads `maps/c1m1_hotel_commentary.txt` from GAME,
  including the original L4D2 update VPK. Its `mapupdate` entities are created
  outside the BSP/VMF. VPK entries were read and CRC-checked, not modified.
- Actual baseline server bounds at `(2332, 7688, 2646)` were
  `(-4,-128,-80)` to `(4,128,80)`. Authored bounds are
  `(-44,-8,-44)` to `(4,0,8)`, BlockType 1. The erroneous lower Y boundary
  (7560) minus the 16-unit player half-width and 0.03125 trace epsilon
  predicts the observed Y=7543.96875. Correct bounds top out at Z=2654,
  below the observed standing origin Z=2656.03125.
- The other nearby blockers also had constructor defaults, not their authored
  extents (`porting/logs/c1m1_window_f6a5c6b2f398/report.json`).

## Correction

`CBaseEntity::KeyValue` handles `mins`/`maxs` before derived datamap lookup;
the blocker then overwrote the authored bounds in Spawn. `modelentities.cpp`
now captures those keys explicitly, while preserving base key handling.
Unrotated blockers prefer authored axis extents; rotated physics blockers
retain box extents, consistent with shipped `anv_functions.make_clip`.
Box-only custom content retains its prior fallback. No changes to the shared
base entity, collision masks, maps, content, or client send/receive fields.

The old `EnvBlocker.cpp` duplicate factories are removed; its existing
network class remains registered. `modelentities.cpp` is the single factory
owner, with the existing C_PhysicsBlocker client prediction implementation.

## Validation and deployment

- Release x64 `server_terror.vcxproj`: successful compilation and link;
  `porting/logs/c1m1_blocker_server_build_20261201.log`.
- `probe_c1m1_window_collision.py` queries actual runtime entities and compares
  their extents and role to the original VPK commentary data. The rebuilt
  isolated runtime connected with the unchanged client: **20/20** exact
  authored bounds and block-type matches, canonical factory, no errors.
  `porting/logs/c1m1_window_092116f3753d/report.json`.
- Earlier movement harness could not reestablish the requested position
  during startup. Post-fix manual traversal is not claimed; the actual
  runtime bounds comparison is the successful validation.
- Deployed only verified server.dll with no game running, after checking the
  source, tested and installed binary hashes. Backup:
  `porting/logs/c1m1_window_092116f3753d/server_live_backup.dll`.
- Installed SHA256: `F15D67C310622E47357376EF7000ACF8627C9C2B0890862B5BBAD6E045034B52`.
- Previous SHA256: `8CF863BEED3CF77802A401B04C8F641A4D5717EC2EE8AA84FCB0240808F50F53`.

This is a general fix to blocker extent parsing, not a blanket removal of
the original anti-exploit blockers. Other maps and rotated physics blockers
have not been independently validated in gameplay in this pass.
