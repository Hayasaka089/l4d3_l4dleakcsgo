# Smoker tongue damage callback

Source-only inspection. No compilation, deployment or game launch.

Reference: `C:/ReverseEngineering/L4D2/Server/Exports/server.so_ALL_decompiled.cpp`,
`FUN_0083f130`. The installed server binary hash remains the one recorded in
`logs/l4d2_native_output_records.json`.

The callback resolves the owner and captured victim before emitting
`blood_impact_smoker_01`, subtracts the passed damage from tongue health and
returns while health remains positive. On exhaustion it emits one rescue event
before releasing the victim and resetting the ability timer. Both event branches
set victim, smoker and release_type 4. The optional attacker supplies userid.
Only tongue_pull_stopped sets damage_type; choke_stopped does not.

The port now centralizes those operations in CTongue::OnTongueShot. TraceBullet
retains its wall-clipped, lag-compensated segment and distance attenuation.
The sharp-melee attached-tongue path previously called ReleaseVictim directly,
losing blood and rescue attribution. It now supplies the selected contact point
and sufficient damage to cut the tongue through the common callback. Flight-tip
interception remains separate: it has no captured victim to report as rescued.

Checked declaration/call sites and scoped git diff --check. This establishes the
callback's source ordering and event fields, not full tongue/aim-assist parity.
In-game bullets, pellets, cuts, corner bends, counter timing and cooldowns remain
unverified. Native melee trace selection still needs independent comparison.
