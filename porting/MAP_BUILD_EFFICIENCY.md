Current staged release: **revision 3 (2026-10-29, America/Lima)**. Its native
changes, exact-output checks and measured limitations are recorded in
[compiler_optimization_v3/NOTES.md](compiler_optimization_v3/NOTES.md) and
compiler_optimization_v3/release.json. Earlier release figures below are
historical, not measurements of the currently staged binary.

# Map compiler efficiency — 2026-10-28

Campaign builds remain paused by the user. Installed campaign BSPs and VMFs
were not modified by this optimization work. Synthetic benchmark BSPs are
isolated under porting/compiler_benchmark and are never installed.

## Native VRAD changes (TERROR only)

- Cache the exact deterministic Halton sphere directions per worker thread.
  Reuse them for indirect prop lighting, sky ambient, soft sun and ambient
  occlusion. No samples, normals, trace distances or lighting terms are removed.
- Compute each static prop's position and rotation matrices once per prop,
  using the original AngleMatrix functions, instead of once per vertex.
- Dispatch high-vertex-count props first in the local worker queue. Prop
  indices/output bindings are retained. VMPI scheduling is unchanged.
- Return full visibility immediately from TestLine_LightBlockers when its
  triangle list is empty. Nonempty blocker geometry still takes the full path.
- Keep the earlier directional-fill/CSM correction.

Native build log: porting/vrad_efficiency_build.log. Old staged DLL is retained
in the backup directory before deployment. A changed VRAD hash invalidates
lighting checkpoints automatically.

## Checkpointed build pipeline

prepare_l4d2_maps.py now delegates compilation to map_build_pipeline.py.
run_l4d2_queue.py forwards its profile/thread/install options.

The default is final quality: full VVIS, sky 4x, props 4x, bounce limit 100,
texture shadows, static prop polygons/lighting, both LDR and HDR. These match
the effective settings previously used with -final followed by explicit 4x.

Separate verified checkpoints are saved after VBSP, VVIS, LDR and HDR. A failed
or interrupted HDR can resume from completed LDR. It cannot resume halfway
through a native VRAD pass. Checkpoints have completion records and byte hashes;
an interrupted active BSP is never accepted as a checkpoint.

Lighting-only point entities are excluded from the geometry identity. For an
otherwise identical VMF, a lighting edit reuses geometry/PVS and refreshes
entities through VBSP -onlyents before rebaking. Brush/model/entity logic and
lightmap scale edits still invalidate geometry. Full/fast VVIS are separate
cache entries. Tool hashes, source hashes and profile settings participate in
cache validation.

After changing mounted materials/models/lights.rad, change the contents of
porting/l4d2_maps/asset_cache_revision.txt to invalidate asset-dependent caches.
External asset changes are not automatically discovered by the VMF hash.
Checkpoint BSP copies trade disk space for repeat-build speed.

## Coexistence with gameplay

- Revised 2026-10-29: default automatic resource mode uses up to logical CPU
  count minus two while the game is closed (or explicit --threads). It switches
  to at most four CPUs and idle priority when a game is detected. Background
  mode retains the earlier four-CPU idle budget. See compiler_optimization_v2/NOTES.md.
- Native workers start suspended, receive restricted CPU affinity and the
  selected resource-mode priority, then start. Other native worker pools inherit
  that CPU restriction.
- No compiler is allowed to use normal foreground priority by this pipeline;
  the automatic mode uses below-normal priority with the game closed.
- BSP work occurs inside build_cache, away from installed maps.
- Installation is opt-in with --install. If a game process is visible or the
  destination is locked, retain the verified product as built_pending_install.
  Installation backs up the existing map and uses a temporary file/rename.
- CPU limits reduce competition; they do not guarantee unchanged FPS or prevent
  RAM/disk contention. While gaming, builds can take longer in wall-clock time.
- PAUSED_BY_USER is honored at startup and between stages. To pause gracefully,
  create the guard and let the current stage finish; do not kill the process
  tree when preserving the current pass matters.
- The pipeline and queue have single-instance locks.

## Profiles and CLI

| Profile | VVIS | Sky | Prop samples | Bounce limit |
|---|---|---|---|---|
| preview | fast | 1x | 1x | 8 |
| balanced | full | 2x | 1x | 20 |
| final (default) | full | 4x | 4x | 100 |

Preview/balanced reduce sampling quality explicitly. Fast VVIS can increase
in-game rendering cost. Native optimizations and checkpoint reuse also apply
to final without those quality reductions. --samples overrides both sample
scales; --threads changes the worker budget. More workers are appropriate when
the machine is not being used for a game.

Example after explicit user authorization to resume:

```
python porting/tools/run_l4d2_queue.py --profile final --threads 4 --only c1m1_hotel
```

This builds a verified candidate without installing it. --install requests
deployment when the game is closed. The pause guard must only be removed after
explicit authorization; optimization work itself does not resume campaigns.

## Validation and practical limits

Nine pipeline integration tests cover HDR resume, light-only edits, quality
changes, geometry changes, checkpoint corruption, pause at stage boundaries,
game-open protection and safe deployment/backups. Native process probe confirmed
two CPUs and Windows IDLE_PRIORITY_CLASS (64) on the actual child process.

benchmark_indirect_samples.cpp compares exact directions in four threads at
several sequence lengths. Its measured direction-generation microbenchmark is
in porting/indirect_sample_benchmark.json. That speedup is not a whole-map speedup.

benchmark_map_compilers.py compares old/new VRAD on an isolated room with twelve
props, identical 4x sampling and two workers. It checks both raw lightmap lumps
and every packed VHV lighting file for byte equality. Runs use ABBA order and
record CPU and wall time. results.json and results_blocker.json record variants
without/with blocker geometry; results_mixed_blocker.json also varies model
complexity to exercise reordered prop scheduling. A fixture result does not establish a speedup
for hotel or a large outdoor map; those remain unbenchmarked at this revision.

No claim is made that a multi-hour final bake will now take thirty minutes.
The improvements remove redundant work and repeated completed stages. BSP
format limits and lightmap resolution are unchanged. This is still a CPU bake,
not a new GPU lightmapper.

An exact vertex-result cache was tested and preserved fixture lighting but did
not show a consistent additional timing benefit. It was excluded from the final
source. Its experimental result is retained as compiler_benchmark/vertex_cache_trial.json.
The legacy incremental-lighting implementation also exits before the normal
indirect-lighting finish; it is not enabled as a shortcut for final-quality maps.

## Staged release result

Final VRAD SHA256:
1b99f18319ed6e87a772cbf086465f3c3350585e5dc881a859bf65cf0da6bd47.
Installed only to runtime/maptools/bin, with the previous DLL backed up.

The final mixed-model/blocker fixture used ABBA ordering, two workers and the
same lighting settings for each version. Mean CPU work decreased 18.81%; mean
wall time decreased 28.98% (95.63 s to 67.92 s). Both lightmap payloads and all
24 VHV payloads matched byte for byte in all four runs. These numbers describe
this small synthetic fixture under variable host load, not a campaign map.
Full report: porting/maptools_efficiency_report.json.


## Revision 3: current behavior

Static prop ambient visibility uses narrow coherent ray packets with original
sample-order accumulation and conservative alpha/recursive fallbacks. Model
vertex reuse is precomputed once with exact local position/normal/tangent keys.
Immutable indirect sky polygons remove per-ray winding construction and shared
allocator locks; ordered leaf-face lists skip entries the old loop always
rejected. Geometry lookup caches have a 16 MiB cap, plus a separate 16 MiB model
index cap; overflow retains the original calculation. Final 4x sampling and
lightmap/BSP limits are unchanged.

Checkpoint identities now separate VBSP from VVIS flags/version. Preview/final
visibility changes and VVIS updates preserve valid geometry, while downstream
lighting includes visibility and both native tool identities. Verified v1
checkpoints migrate; corrupt/partial/failed products do not. External mounted
asset edits still require the existing asset-cache revision bump.

Final ABBA fixtures reduced accumulated CPU by 9.53% (3D sky), 13.25% (forced
alpha) and 32.75% (expensive retail props); every raw lightmap and VHV matched
byte for byte. Wall means varied: sky/retail improved in those runs, alpha
regressed under different host load. No complete large-map elapsed claim is
made. Campaign queues stay paused until explicitly resumed.
