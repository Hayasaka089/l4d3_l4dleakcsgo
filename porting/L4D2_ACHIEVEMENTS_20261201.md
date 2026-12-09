# L4D2 achievements restoration - 2026-12-01

Retail sources: Win32 client.dll decomp and RTTI in Steam_Win32_20261127; Linux exports under C:/ReverseEngineering/L4D2; Steam App 550 cached schema (read-only).

101 catalog entries; 4 gameplay rules implemented (lifetime common kills, chainsaw kills, defibrillator use excluding survivor-caused deaths, destroyed tank rock). The remaining 97 are explicitly pending, not awarded by placeholder logic. Retail numeric IDs and the AchievementEvent short-ID mapping are not yet restored: IDs 1000+ are port-local. Local profile persistence is isolated from App 550; Steam achievement write/reset is disabled for Terror until an appropriate mod-owned schema is available. Icons use existing locked artwork when individual assets are unavailable. Runtime verification and full client/server link remain outstanding.

Native client callbacks: FUN_10235500, FUN_10234650, FUN_10234a70, FUN_10235070/FUN_10235090.

## Second pass: native callback restoration

Added 11 rules (15/101 total). Win32 retail callbacks:
- 10234cc0: adrenaline revive, exclude subjects incapacitated by survivors.
- 102359b0: vomit_bomb_tank, local actor.
- 10235b70: infected_death, attacker, gender 12 and submerged. The server maps the authored mudman model to gender 12; the water-level adapter still needs retail runtime parity testing.
- 1023be60: lunge_pounce damage > 24.
- 102380d0: charger_carry_kill.
- 10238cf0: local gascan_pour_completed in Scavenge.
- 10238de0: 15 same-team pours per Scavenge round.
- 10237080: jockey_ride_end ride_length >= 12 seconds.
- 10237f20: same carry victim, > 1000 horizontal units.
- 10237da0: same pummel victim, > 15 seconds.
- 10237b70: four distinct victims per charge.

Retail floating-point constants extracted directly from the Win32 client image. Restored vomit_bomb_tank on a successful jar hit and mudman gender/submerged fields on infected_death. Client compilation passed x64 Release, selective compile only. 86 entries remain pending; no complete retail fidelity, runtime verification or new DLL deployment claimed.
