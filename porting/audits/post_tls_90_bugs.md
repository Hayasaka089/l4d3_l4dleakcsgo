# Auditoría de 90 defectos no resueltos por The Last Stand

Fecha de apertura: 2026-12-08. Proyecto: L4D2 nativo sobre CS:GO Branch x64.

## Criterio de conteo

Un ID es una pista de investigación, no un bug contado automáticamente. Solo se suma al objetivo de 90 cuando se confirma que es un defecto real, distinto, no resuelto por TLS ni por otro chat, presente en el código/recursos activos y corregido con validación adecuada. Los reportes de mapa, assets, Steam o Linux se mantienen como candidatos hasta demostrar que aplican al port. No contar features solicitadas, duplicados, arreglos TLS, cambios de balance, ni varias comprobaciones defensivas de un solo defecto.

Estados: `REPORTE VERIFICADO`, `CÓDIGO CONFIRMADO`, `HIPÓTESIS`, `CORREGIDO`, `COMPILADO`, `RUNTIME VALIDADO`, `NO APLICA`, `DUPLICADO`, `FUERA DE ALCANCE`.

## Lote inicial — reportes y candidatos

| ID | Defecto/reportado | Fuente | Estado / siguiente comprobación |
|---|---|---|---|
| POSTTLS-001 | La interacción/diálogo de survivors se corta al tomar control del bot que está hablando, cambiar de survivor o reemplazar al jugador que abandona. | [Steam discussion, 22-ene-2017](https://steamcommunity.com/app/550/discussions/0/143388250765942143/) | `REPORTE VERIFICADO`; se modificó continuidad de escenas, expresser y colas; pendiente compilación y prueba en `c2m1`. |
| POSTTLS-002 | Un jugador que hizo Charger charge conserva velocidad excesiva tras cambiar de lado y pasar a survivor. | [Valve issue #6912, 29-dic-2024](https://github.com/ValveSoftware/Source-1-Games/issues/6912) | `CÓDIGO CONFIRMADO`; `CTerrorPlayer::Spawn` no recalcula `m_flMaxspeed` al final. Próximo fix: `ResetMaxSpeed()` después de clase/ability. |
| POSTTLS-003 | Un survivor incapacitado mira/torso queda orientado hacia delante aunque la cámara mire atrás. | [Valve issue #8178, 17-jul-2026](https://github.com/ValveSoftware/Source-1-Games/issues/8178) | `CÓDIGO CONFIRMADO` + `HIPÓTESIS`; `ComputePoseParam_AimYaw` pliega yaw en ±90°. Comparar poseparam/QC retail antes de modificar. |
| POSTTLS-004 | En Survival, desconectarse y reconectar a la misma sesión pierde el tiempo acumulado antes de desconectar. | [Valve issue #8222, 19-ago-2026](https://github.com/ValveSoftware/Source-1-Games/issues/8222) | `REPORTE VERIFICADO`; `UpdateBestSurvivalTime` depende de `WasPresentAtSurvivalStart()` en la nueva entidad. Seguir persistencia/replacement sin otorgar récord a quien entró tarde. |
| POSTTLS-005 | Exploit de cola de Dead Center: se puede lanzar fuera de la barrera y dejarla inalcanzable, bloqueando progreso. | [Valve issue #2728, 07-ene-2019](https://github.com/ValveSoftware/Source-1-Games/issues/2728) | `REPORTE VERIFICADO`; parece defecto de mapa/entidad física. Inspeccionar `c1m2_streets` y lógica de cola; no asumir que requiere C++. |
| POSTTLS-006 | Crash por null dereference en `SurvivorUseObject::Update`. | [Valve issue #8331, 04-oct-2026](https://github.com/ValveSoftware/Source-1-Games/issues/8331) | `REPORTE VERIFICADO`; revisar stack, `SurvivorUseObject` y lifecycle del objeto antes de parche. |
| POSTTLS-007 | El slam del Charger siempre causa 15 de daño y no escala con dificultad. | [Valve issue #8271, 10-sep-2026](https://github.com/ValveSoftware/Source-1-Games/issues/8271) | `REPORTE VERIFICADO`; comprobar la ruta de daño y el comportamiento retail. No convertirlo en ajuste de balance. |
| POSTTLS-008 | Jockey usa `ACT_JUMP` en vez de `ACT_JOCKEY_POUNCE` al saltar. | [Valve issue #8270, 10-sep-2026](https://github.com/ValveSoftware/Source-1-Games/issues/8270) | `REPORTE VERIFICADO`; comprobar actividad disponible, animstate y modelo. No inventar actividades. |
| POSTTLS-009 | Hitbox del Jockey no coincide con el modelo durante el movimiento. | [Valve issue #8016, 22-may-2026](https://github.com/ValveSoftware/Source-1-Games/issues/8016) | `REPORTE VERIFICADO`; separar hitbox, animstate, interpolación y lag compensation; no agrandar hitboxes a ciegas. |
| POSTTLS-010 | Crash de servidor local al cambiar de equipo en Versus. | [Valve issue #6362, 19-sep-2024](https://github.com/ValveSoftware/Source-1-Games/issues/6362) | `REPORTE VERIFICADO`; obtener stack y revisar ruta de `ChangeTeam`/replacement. |
| POSTTLS-011 | Gas cans del Passing pueden quedar atrapados sobre un edificio. | [Valve issue #3483, 28-dic-2020](https://github.com/ValveSoftware/Source-1-Games/issues/3483) | `REPORTE VERIFICADO`; revisar entidad, física y objetivo de mapa. |
| POSTTLS-012 | Softlock en capítulo 3 de Swamp Fever al saltarse el crescendo por una ruta lateral. | [Valve issue #5365, 22-dic-2023](https://github.com/ValveSoftware/Source-1-Games/issues/5365) | `REPORTE VERIFICADO`; investigar nav, triggers y scripts del mapa; preservar rutas legítimas. |
| POSTTLS-013 | SurvivorBots tardan demasiado/no atraviesan el agujero de pared de Crash Course `c9m2_lots`. | [Valve issue #3654, 07-sep-2021](https://github.com/ValveSoftware/Source-1-Games/issues/3654) | `REPORTE VERIFICADO`; comparar navmesh y path cost; distinguir mapa de IA. |
| POSTTLS-014 | Queda un bot extra cuando se une el cuarto jugador. | [Valve issue #3101, 12-ene-2020](https://github.com/ValveSoftware/Source-1-Games/issues/3101) | `REPORTE VERIFICADO`; revisar reemplazo humano/bot y slots, sin romper split-screen. |
| POSTTLS-015 | Exploit de Versus para saltar una ronda o reiniciar el score. | [Valve issue #4258, 11-sep-2022](https://github.com/ValveSoftware/Source-1-Games/issues/4258) | `REPORTE VERIFICADO`; revisar transición de ronda y autoridad del servidor. |
| POSTTLS-016 | Exploit de votekick y entrada de jugadores aleatorios en lobbies Friends-only. | [Valve issue #3048, 01-ene-2020](https://github.com/ValveSoftware/Source-1-Games/issues/3048) | `REPORTE VERIFICADO`; revisar lobby/vote lifecycle y cambios posteriores de Steam. |
| POSTTLS-017 | Spamear `setinfo name` mediante binds puede expulsar a otros jugadores. | [Valve issue #8184, 22-jul-2026](https://github.com/ValveSoftware/Source-1-Games/issues/8184) | `REPORTE VERIFICADO`; revisar límites de cambio de nombre y flujo de userinfo; evitar castigar cambios legítimos. |
| POSTTLS-018 | ConVars `FCVAR_REPLICATED` no vuelven a su valor local al salir del servidor. | [Valve issue #7938, 04-abr-2026](https://github.com/ValveSoftware/Source-1-Games/issues/7938) | `REPORTE VERIFICADO`; revisar `CBaseClientState::ProcessServerInfo` y restauración por sesión. |
| POSTTLS-019 | Reconexión puede fallar por Steam auth/ticket de sesión colgante. | [Valve issue #7758, 19-dic-2025](https://github.com/ValveSoftware/Source-1-Games/issues/7758) | `REPORTE VERIFICADO`; revisar integración de Steam sin modificar `host`/`netchan`. |
| POSTTLS-020 | `IsSessionStartMap` devuelve true también para el segundo mapa de una sesión. | [Valve issue #3701, 02-nov-2021](https://github.com/ValveSoftware/Source-1-Games/issues/3701) | `REPORTE VERIFICADO`; revisar `CDirector`/VScript y límites entre campaña y mutación. |
| POSTTLS-021 | Algunas voces rusas se cortan y otras se reproducen en inglés. | [Valve issue #4865, 23-mar-2023](https://github.com/ValveSoftware/Source-1-Games/issues/4865) | `REPORTE VERIFICADO`; separar cola de diálogos, selección de idioma y archivos de audio. |
| POSTTLS-022 | Cheat que evita capturas de Charger y de otros infectados de control. | [Valve issue #5178, 04-sep-2023](https://github.com/ValveSoftware/Source-1-Games/issues/5178) | `REPORTE VERIFICADO`; análisis defensivo solamente; comparar con parches anticheat ya realizados y no duplicarlos. |
| POSTTLS-023 | Jugador aparece invisible, inmóvil o duplicado después de una transición/reemplazo. | [Valve issue #3485, 30-dic-2020](https://github.com/ValveSoftware/Source-1-Games/issues/3485) | `REPORTE VERIFICADO`; inspeccionar transferencia de entidad, transmit state y animstate. |
| POSTTLS-024 | Crash en `SurvivorBot::IsReachable` / `SurvivorUseObject::ShouldGiveUp`. | [Valve issue #3432, 02-nov-2020](https://github.com/ValveSoftware/Source-1-Games/issues/3432) | `REPORTE VERIFICADO`; revisar stack y comprobar si el arreglo de SurvivorBot de esta sesión ya cubre la misma raíz; no duplicar. |
| POSTTLS-025 | Reporte de speedhack que provoca crash de servidores. | [Valve issue #3307, 19-jul-2020](https://github.com/ValveSoftware/Source-1-Games/issues/3307) | `HIPÓTESIS`; reporte no demuestra causalidad. No contar hasta identificar ruta reproducible. |
| POSTTLS-026 | Fuga de memoria EMS en dedicated Linux. | [Valve issue #3124, 17-ene-2020](https://github.com/ValveSoftware/Source-1-Games/issues/3124) | `REPORTE VERIFICADO`; revisar lifetime de scripts y VScript handles; plataforma/port aún por confirmar. |
| POSTTLS-027 | EMS no ejecuta scripts desde VPK en Linux. | [Valve issue #3546, 03-may-2021](https://github.com/ValveSoftware/Source-1-Games/issues/3546) | `REPORTE VERIFICADO`; revisar filesystem search paths y montaje VPK. |
| POSTTLS-028 | `RestrictAddons` provoca límite de VPK al lanzar mutaciones Versus/Scavenge. | [Valve issue #2777, 18-jun-2019](https://github.com/ValveSoftware/Source-1-Games/issues/2777) | `REPORTE VERIFICADO`; revisar AddonConfig/Workshop y compatibilidad con mutaciones. |
| POSTTLS-029 | Softlock al inicio de `c5m5_bridge` por saltar sobre barricada/señal. | [Valve issue #3106, 13-ene-2020](https://github.com/ValveSoftware/Source-1-Games/issues/3106) | `REPORTE VERIFICADO`; candidato de mapa; no modificar geometría sin reproducir. |
| POSTTLS-030 | En `c5m1_waterfront`, survivor puede quedar colgando en balcón no previsto en Versus. | [Valve issue #3686, 16-oct-2021](https://github.com/ValveSoftware/Source-1-Games/issues/3686) | `REPORTE VERIFICADO`; revisar geometría/ledge rescue y si el estado es explotable. |
| POSTTLS-031 | Common infected no atraviesan correctamente la ventana de cocina de Dead Air. | [Valve issue #3655, 10-sep-2021](https://github.com/ValveSoftware/Source-1-Games/issues/3655) | `REPORTE VERIFICADO`; navmesh/locomotion por verificar. |
| POSTTLS-032 | Jugadores pueden quedarse atascados en el car hauler de Blood Harvest. | [Valve issue #2598, 13-may-2018](https://github.com/ValveSoftware/Source-1-Games/issues/2598) | `REPORTE VERIFICADO`; revisar colisiones y rutas de escape. |
| POSTTLS-033 | Achievement `Connecting Fights` no se concede pese a cumplir requisitos. | [Valve issue #5562, 09-mar-2024](https://github.com/ValveSoftware/Source-1-Games/issues/5562) | `REPORTE VERIFICADO`; revisar eventos y contador de achievement; no tocar Steam backend sin evidencia. |
| POSTTLS-034 | Achievement `Beat the Rush` no se concede. | [Valve issue #5146, 15-ago-2023](https://github.com/ValveSoftware/Source-1-Games/issues/5146) | `REPORTE VERIFICADO`; revisar condiciones y registro de eventos. |
| POSTTLS-035 | Achievement Z-GENOCIDEST 2 no aplica estadísticas históricas. | [Valve issue #7834, 01-feb-2026](https://github.com/ValveSoftware/Source-1-Games/issues/7834) | `REPORTE VERIFICADO`; evaluar compatibilidad con stats/achievements, no contar como gameplay hasta clasificar. |
| POSTTLS-036 | Algunos comandos de teclas usan valores incorrectos al consumir objetos. | [Valve issue #2776, 18-jun-2019](https://github.com/ValveSoftware/Source-1-Games/issues/2776) | `REPORTE VERIFICADO`; inspeccionar input/binds y reproducción. |
| POSTTLS-037 | La opción “Official Servers Only” incluye servidores comunitarios. | [Valve issue #5887, 23-abr-2024](https://github.com/ValveSoftware/Source-1-Games/issues/5887) | `REPORTE VERIFICADO`; revisar filtros del browser/matchmaking. |
| POSTTLS-038 | Steam Datagram Relay no funciona para dedicated servers. | [Valve issue #5387, 31-dic-2023](https://github.com/ValveSoftware/Source-1-Games/issues/5387) | `REPORTE VERIFICADO`; revisar compatibilidad Steamworks; no modificar `host`/`netchan`. |
| POSTTLS-039 | El jugador puede recibir varios kicks al spamear comandos de nombre en Versus. | [Valve issue #8184](https://github.com/ValveSoftware/Source-1-Games/issues/8184) | `DUPLICADO` de POSTTLS-017; no sumar dos veces. |

## Trabajo previo que NO cuenta dentro de los 90

- Mejoras SurvivorBot de rescate, curación, path cost y equipamiento opcional.
- Ajustes de IA de infectados especiales y navegación.
- Fix parcial de transferencia Tank moribundo y estado Jockey.
- Presupuesto de usercmd/anticheat defensivo y validación de movimiento Jockey.
- Fix de roca de Tank contra otro Tank (contacto repetido, daño y screen shake).
- Workaround de spawn ghost en `uf4_airfield`.

Estos cambios tienen sus propios backups y logs en `porting/backups` y `porting/logs`; no sumarlos al contador de 90.

## Exclusiones/solapamientos conocidos

- POSTTLS-042 (#3454 Jockey airstuck): ya se modificó parcialmente en el lote anticheat anterior; revisar regresiones, no contarlo como bug nuevo.
- #8260 (material queue en recarga temprana de mapa) y #8226 (datacache Linux/Windows): dejar fuera de esta tanda mientras el otro chat trabaje en rendimiento/materiales.
- #4990 TraceHull VScript y #4989 habilitar melee desde VScript: solicitudes de funciones, no bugs; fuera del conteo.
- Reportes puramente Linux/Steam/Workshop/mapa se mantienen como candidatos hasta demostrar que el código/recursos activos del port los contienen.

## Progreso del objetivo

- Bugs corregidos y validados en runtime dentro de esta auditoría: **0**.
- Bugs nuevos con código ya modificado en esta auditoría: **POSTTLS-001** (pendiente de compilación y runtime).
- Bugs con causa de código confirmada y patch aún pendiente: **POSTTLS-002**.
- Reportes verificados en la lista inicial: **38 IDs únicos**, varios todavía no aplican/no están confirmados en el port.
- Meta: 90 defectos distintos corregidos; no declarar finalización por tener 90 IDs candidatos.

## Incidencias adicionales del usuario (08-dic-2026)

| ID | Defecto | Estado |
|---|---|---|
| USER-INTRO-001 | Las animaciones de introducci?n se desincronizan o reinician al tomar control de otro superviviente o al entrar un jugador. | `COMPILADO`: SetCustomSequence ignoraba fCycle, el cliente bloqueaba avance por FL_FROZEN y el animstate pod?a reemplazar la secuencia cinematogr?fica. Se conserva el ciclo, timestamp y posici?n de intro en el reemplazo. Pendiente validaci?n en mapa y multiusuario. |
| USER-CHARGE-001 | El Charger no reproduce correctamente la animaci?n de carga. | `COMPILADO`: BeginCharge activa FL_FROZEN, mientras UpdateClientSideAnimation suspend?a cualquier animaci?n del jugador con esa bandera. Animaci?n ligada a la habilidad activa y ACT_TERROR_CHARGER_CHARGE en lugar de ACT_RUN en el cliente. Pendiente validar carrera/carry/pummel y terminaci?n. |

Referencia contrastada: C:/ReverseEngineering/L4D2/Steam_Win32_20261127/export/client.dll.txt (registro ACT_TERROR_CHARGER_CHARGE y recepci?n de m_fServerAnimStartTime) y server.dll.txt (estado m_isCharging y evento charger_charge_start). No se atribuye al retail una implementaci?n id?ntica sin recuperar la funci?n completa.

Backup de los tres fuentes modificados: porting/backups/intro_charger_anim_20261208/manifest.json. Logs: porting/logs/intro_charger_client_compile_20261208.log y porting/logs/intro_dialogue_*_20261208.log. Se compil? individualmente cada unidad modificada de client/server Release x64 sin errores; no se enlaz? ni despleg? ninguna DLL en esta tanda. Otra compilaci?n aislada del proyecto se encontraba activa al cierre de esta comprobaci?n; no se interfiri? con ella.

Pruebas pendientes: (1) en c1m1_hotel y c2m1_highway durante intro, bot?humano, humano?bot, cambio de personaje, desconexi?n y llegada tard?a; comprobar que cada actor mantiene secuencia, fase, posici?n, voz y subt?tulos. (2) Charger humano y bot, perspectiva primera/tercera persona, carga sin v?ctima, carry, colisi?n, pummel, fin de carga y observador. (3) conversaciones con follow-up y escena pausada durante reemplazos; no duplicar voz ni captions ni retener referencias al actor retirado. Las dos incidencias del usuario son adicionales; solo sumarlas al objetivo de 90 si se verifica presencia y correcci?n de defectos tambi?n en retail post-TLS.


## Animstate audit follow-up (2026-12-08)

See [animation_lock_audit_hayasaka890_20261208.md](animation_lock_audit_hayasaka890_20261208.md). Four source transactions applied, SHA-256 backups verified, final five isolated Release x64 units compiled. No full link, deployment or runtime validation. Do not count these as 90 post-TLS fixes without verified applicability.


## Community compatibility follow-up (2026-12-08)

See [community_2013_audit_hayasaka890_20261208.md](community_2013_audit_hayasaka890_20261208.md). Source-level revive/shotgun, stale Charger ability, animation event bounds, helping hand and camera bob fixes applied; 11/11 isolated Release x64 units compiled. POSTTLS-002 mitigated, full cause and runtime pending. New external candidates: #5160, #6367, revive gesture interrupt and held-shove switch. Runtime validated count unchanged.


## Community 2013-2026 use-action follow-up (2026-12-08)

See [community_2013_2026_useaction_revive_defib_hayasaka890_20261208.md](community_2013_2026_useaction_revive_defib_hayasaka890_20261208.md). Native source fixes for use-action ownership and cancellation, heal range, air revive, defibrillator corpse identity and conditional incap yaw #8178; 15 passing isolated Release x64 compilations, no MDL edits. No runtime-validated count change.


## HUD progress and continued native audit (2026-12-08)

See [progressbar_vgui_deathfall_spitter_hayasaka890_20261208.md](progressbar_vgui_deathfall_spitter_hayasaka890_20261208.md). Fixed resource/material path mismatch for ProgressBarPanel and shared Holdout consumer; native DeathFall camera release and Spitter curve bounds. 5 isolated Release x64 units passed. Runtime count unchanged; no MDL edits.

- POSTTLS-009: source repair and isolated compilation completed; runtime verification pending. See [Jockey animation/hitbox audit](jockey_animation_hitbox_hayasaka890_20261208.md). No runtime count increment.
