# Finale slowdown: common chase retry — 2026-11-11

The latest user report reopens c5m5/c6m3 performance. Earlier requests to skip map effects and the repaired vote crash still stand. No map/resource edits, compilation or game launch were performed.

## Evidence from the new log

Input: attachment 26d2b194-4b13-4e7e-8a3f-57d3b824aaed/Texto pegado.txt, read through the final campaign output. It contains 303 slow infected think warnings: median 17.38 ms among the reported slow samples, maximum 157.91 ms, 31 samples at or above 50 ms. These are thresholded warning samples, not a frame-time distribution or proof of which subroutine consumed the time. Map markers include c5m5_bridge and c6m3_port. The final section contains sustained infected think warnings before CampaignStats.

Additional distinct findings remain: repeated GasCanPoured script lookup failures during c6m3, unregistered inferno_expire, bone-access warnings and CampaignStats reading past a 64-bit payload. Those are not silently classified as the cause of the think spikes.

## Native comparison

- Retail InfectedChasePath RTTI primary vtable at ELF 0xd13ac8, slot 33, selects 0x941fd0. Its update calls ChasePath::RefreshPath at 0x3d5550 (call instruction at 0x9420d0).
- Ghidra FUN_003e5550 is truncated by an incorrectly inferred nonreturning timer helper, so its visible pseudocode alone does not establish the retry policy. Actual disassembly was inspected.
- Failed path branch at 0x3d65c8 calls the bot's range query, and 0x3d65e2 multiplies it by float at 0xbebe04: 0.004999999888241291, i.e. 0.005f. The branch then updates the failed-path timer before notifying movement failure.
- Valve's published ChasePath::RefreshPath independently uses the same distance-dependent failed retry policy: https://raw.githubusercontent.com/ValveSoftware/source-sdk-2013/master/src/game/server/NextBot/Path/NextBotChasePath.h.

## Change

InfectedChasePath previously retried invalid routes every 0.1 seconds and classified success with IsValid(). Path::Compute explicitly returns false for a valid partial route that cannot reach its destination, so IsValid() is not the right success condition.

The caller now uses Compute's return value, applies the original 0.005f * range failed retry interval, and dispatches OnMoveToFailure. Partial routes remain available to approach the reachable endpoint, but retries respect the failed-attempt timer. Successful routes retain the existing z_infected_chase_repath interval. Target replacement still resets the attempt immediately. Direct steering, airborne/committed traversal and path following remain outside the expensive planning retry gate. No global common count reduction, NAV edits or map-name exceptions were added.

## Verification and limitation

Native vtable, call destination, multiplier instruction and float checks passed. A deterministic decision-table simulation checked invalid/partial/complete routes, cooldown expiry, stationary and moved subjects, stuck state and immediate first attempts. For a stationary unreachable subject 1000 units away, a 10-second simulated retry window makes 2 planning attempts rather than 100; this is an algorithm example, not an FPS measurement. Source ordering checks preserve independent steering and traversal; focused git diff --check passed.

Runtime impact remains unverified until the user builds and repeats both finales. The log proves common-think stalls occurred, and the original/source comparison proves the retry-policy discrepancy. It does not prove this change removes every contributor to the slowdown.


## Captura VProf de los dos finales — 2026-11-14

El código incluye intervalos VProf dentro del grupo NextBot para medir
Infected::Update, el cálculo de ruta, la visión, la locomoción, la animación,
la búsqueda de vecinos y el descarte de infectados. La medición de ruta cubre
la llamada a Compute. Los intervalos conservan la frecuencia de actualización
y la política de reintento del cambio anterior.

Con los módulos actualizados, ejecutar `vprof_on` y `vprof_reset` al empezar el
tramo de prueba. En c5m5, medir desde antes de acercarse al helicóptero hasta
el comienzo de la salida. En c6m3, medir desde la bajada del puente hasta
llegar al tren. En cada tramo capturar por separado la caída de FPS y el periodo
estable con `vprof_generate_report_budget NextBot`, reiniciando los contadores
entre periodos. Usar `vprof_off` al terminar. Conservar también el reporte global
`vprof_generate_report` para comparar el tiempo de NextBot con render y física.
Los comandos están registrados en engine/vprof_engine.cpp. Los tiempos inclusivos
de los intervalos anidados no se suman entre sí.

Revisión de código y diff terminada. Las mediciones de ambos recorridos quedan
pendientes en una partida con módulos actualizados.
