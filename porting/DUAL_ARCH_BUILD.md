# Shared Win32 and x64 projects

Open everything-terror.sln. All 62 projects expose Debug/Release for Win32/x64.
Select Win32 for left4dead3_x86.exe or x64 for left4dead3.exe. No duplicated source
checkout is needed. Compilation was not performed, per the standing instruction.

Objects and import/static libraries already use Platform/Configuration paths.
Directory.Build.targets now owns both staging and playable deployment. Legacy
per-project copy events are overridden so an x64 build cannot overwrite Win32
staging DLLs. Engine DLLs go to bin (Win32) or bin/x64; game DLLs go to
left4dead3/bin or left4dead3/bin/x64, in both game/ and runtime/. Executables are
named left4dead3_x86.exe and left4dead3.exe respectively. Debug launch settings
use the selected platform and do not force a saved video resolution.

Run porting/tools/check_dual_runtime.py without building to inspect configurations
and PE machine types. Latest inventory: x64 core files present; Win32 missing 13
core DLLs. This does not check all transitive/external dependencies or prove launch.
Build the full solution for Win32 to generate its missing modules, rather than
copying DLLs from x64 or another game. Existing third-party import libraries still
need architecture-compatible dependencies; configuration checks are not build tests.

The Terror executable's L4D icon resource is also preserved by project regeneration.
No original CSGO project, binary or icon is replaced by this change.
