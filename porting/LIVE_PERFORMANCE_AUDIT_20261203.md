# Live performance audit — 2026-12-03

Observed the user's existing left4dead3.exe PID 16440 in the foreground at
Ducatel Diesel, 1920x1080, with rain, infected, vehicles and combat effects.
Intel i5-1335U (12 logical processors), Iris Xe driver 32.0.101.7082.

## Evidence and limitations

- `logs/live_perf_20261203/process_gameplay_v2.csv`: five consecutive valid
  foreground intervals at 17:31:53–17:32:03 local time. Busiest sampled thread
  75–84% of one logical CPU, process 117–145% of one logical CPU, GPU 3D
  engine 15–69%, resident working set 3618–3631 MiB, private bytes
  7060–7065 MiB. Earlier foreground samples reached 86% GPU 3D.
- These are coarse process/engine samples, not individual frame timings or
  VProf scopes. A low GPU reading alone does not prove CPU bottleneck.
- PresentMon 2.6.0 downloaded from official GameTechDev release, valid Intel
  Authenticode signature. ETW session failed with access denied. User step
  for an elevated capture was marked done, but frames.csv was not present.
- The existing console.log had not been updated by this instance. Do not
  attribute historical console errors to this session.
- Screenshot `logs/live_perf_20261203/gameplay.jpg` was captured only when
  the game was foreground; no gameplay input was injected.

## Source correction

`matchmaking/terror/mm_title_gamesettingsmgr.cpp`: ResolveMissionMode now
returns the same fixed mappings for standard modes and aliases before
allocating/parsing the catalog or opening scripts/gamemodes.txt. The same
mapping helper is used during custom-mode inheritance. Custom metadata is
still loaded when required; no global cache or altered mutation rules.
The old unconditional catalog read was reachable from the once-per-second
Discord presence update, UI, and mission resolution. Frame-time benefit
has not been measured yet.

Targeted ClCompile Release x64 passed (20 existing header warnings, 0 errors).
Full incremental Build Release x64 with TerrorNoDeploy=true passed (0 errors).
Built matchmaking.dll SHA256:
77A05025AA892D7F7E5BB9D745194BDA9F768E0B5595B746F99643F8E07C51E7
Installed matchmaking.dll SHA256 remained:
89F7196CD8A7F9484F958070F5CD5A75078520778B621B27D529A639A3B608AC
No live DLLs were replaced, game was not closed, and graphics were unchanged.

## Previous tanker fix

The source-side missing/empty PHY negative-cache fix remains in mdlcache.cpp.
The live datacache.dll hash differs from the December 1 report; this does
not prove the fix is absent. Requires a runtime check against current binary.

## Next controlled validation

Obtain elevated PresentMon trace or native VProf capture, correlate long
frames with scopes and filesystem activity; compare identical map/position,
settings and workload after safe deployment of the staged DLL. Prioritize
p95/p99 frame time and repeated stutters, not only average FPS.
