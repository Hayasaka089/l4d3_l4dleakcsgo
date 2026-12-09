# L4D2 retail backports — 2013–2026

Fecha de auditoria: 2026-12-08. Base: L4D2 2013 sobre CS:GO x64. Infected queda fuera (usuario lo arreglo). No recuperar recreaciones de L4D3, no tocar host/netchan. Este registro es una matriz inicial de anuncios publicos verificados, no una afirmacion de paridad total ni una reconstruccion de los parches privados de Valve.

## Fuentes

- Valve, archivo historico 2013–2015: https://store.steampowered.com/news/posts/?appgroupname=left+4+dead+2&appids=550&enddate=1447183559&feed=steam_updates
- Valve, 2015–2016: https://store.steampowered.com/oldnews/?appgroupname=Left+4+Dead+2+-+Four+Pack&appids=550&enddate=1483257600&feed=steam_updates&headlines=0
- Valve, 2017: https://store.steampowered.com/oldnews/?appgroupname=left+4+dead+2&appids=550&enddate=1514793600&feed=l4d_blog&headlines=0
- Valve, 2018–2019: https://store.steampowered.com/oldnews/?enddate=1577865600&feed=l4d_blog&headlines=0
- Valve, TLS: https://store.steampowered.com/oldnews/75849
- Valve, TLS post-launch: https://store.steampowered.com/oldnews/?enddate=1604214000&feed=l4d_blog&headlines=0
- Valve, 2020–2021: https://store.steampowered.com/oldnews/?appgroupname=Left+4+Dead+2&appids=550&feed=steam_updates&headlines=0
- Valve, 2021–2022: https://store.steampowered.com/oldnews/?appgroupname=left+4+dead+2&appids=550&enddate=1672560000&feed=steam_community_announcements&headlines=0
- Valve, 2023: https://store.steampowered.com/news/posts/?appids=550&enddate=1693499084&feed=steam_community_announcements
- Valve, 2024: https://store.steampowered.com/news/posts/?appgroupname=Left+4+Dead+2&appids=500%2C550&enddate=1712939763&feed=steam_community_announcements
- Valve, recientes: https://store.steampowered.com/oldnews/?appgroupname=left+4+dead+2&appids=550&feed=steam_community_announcements
- Indice secundario 2023–2026: https://steamdata.gg/app/550/left-4-dead-2/patch-notes
- Ultimo anuncio localizado: https://steamdb.info/patchnotes/26770911/
- Archivo completo: https://store.steampowered.com/news/app/550

## Cambios de este lote

- 2020-09-24: ammo_shotgun_max 56 -> 72, cliente y servidor. terrorammodef.cpp.
- 2020-09-24: voice_all_icons FCVAR_CHEAT, callback de limpieza de flags, limpieza en transiciones, guard del jugador local. voice_status.cpp/.h.
- 2020-09-24: nueve cl_survivor_light_* con FCVAR_CHEAT adicional. clientterrorplayer.cpp.
- 2020-09-24: GenericPanelList: interseccion real de intervalos verticales, incluido elemento que supera ambos limites. gameui/l4d360ui/vgenericpanellist.cpp (target activo).
- 2018-11-01: director_log_scavenge_items restringido a consola del servidor; protege director/rules nulos. director_itemmanager.cpp.
- 2015-02-06: hardening de scripted_user_func: VM/director/scope validos, contexto que corresponde al lookup del callback (CHALLENGE_SCRIPT, no MAP_SCRIPT). Implementacion propia equivalente propuesta, no se conoce el diff privado de Valve. director_challenge.cpp.
- Extra del port: validar rango NUM_ENT_ENTRIES antes de indexar GetEntInfoPtrByIndex (acceso directo sin check). entitylist.cpp; TERROR.

Ocho unidades CL Release x64 correctas, 0 errores. Enlazado aislado registrado por separado. No desplegar binarios encima de un juego abierto ni asumir que una unidad aislada verifica todos los modulos ABI. Backups y SHA-256: porting/backups/retail_backports_20261208_124646.

## Cronologia de correcciones publicas localizadas (pendientes salvo indicacion)

| Fecha | Areas del parche | Verificacion o candidato |
|---|---|---|
| 2013-07-02 | EMS, Linux, politica de addons por modo, estabilidad de addons, AMD | comparar base exacta; posiblemente ya incluido |
| 2013-12-17 | memoria al abrir addons; origen de comandos para plugins | filesystem/GameUI; engine fuera del alcance actual |
| 2014-01-08 | crashes en restart No Mercy, FX Witch, pose chainsaw, PostDataUpdate common, scoreboard Scavenge; busqueda Hammer | reproducir casos y auditar propietarios |
| 2014-04-29 | politica de archivos en transferencia | seguridad, revisar sin alterar netchan |
| 2014-11-21 | volumen de audio bajo | sound system |
| 2015-01-23 | muerte incorrecta en vez de incap; comandos de mezclador | terrorplayer, sound |
| 2015-02-06 | hibernacion, fisica al borrar entidades, callback VScript, bots tomando spawner agotado | callback corregido; resto pendiente |
| 2015-10-01 | seguridad sin detalles | auditoria defensiva |
| 2015-11-06 | Steam Controller, surround SteamOS | input/audio |
| 2015-11-10 | Steam Controller bindings | input |
| 2015-11-11 | Workshop Manager | herramientas |
| 2015-12-10 | Steam Controller y votos | input/GameUI |
| 2015-12-16 | Steam Cloud cortado en Options | GameUI |
| 2015-12-18 | haptics | input |
| 2016-02-02 | RCE y navegacion controller en lobby | seguridad/GameUI |
| 2016-02-18 | votos incorrectos, sonido Linux, spectate/MOTD con mando, shutdown, RCE | vote controller, input, audio |
| 2016-05-04 | RCE, tracking de debug inestable | seguridad |
| 2016-06-03 | RCE, Mac, Steam API | seguridad/SDK |
| 2016-06-28 | pantalla blanca Mac | render Mac, no copiar a DX9 Windows |
| 2017-05-30 | RCE | detalles no publicados |
| 2017-06-30 | seguridad | detalles no publicados |
| 2017-07-11 | crash de particulas de addons | particles |
| 2017-07-17 | crash al fallar carga de mapa o faltar materiales | render/map lifecycle |
| 2017-07-27 | overflow de index buffer, poblaciones y materiales L4D1 | shaderapi/studiorender, director |
| 2017-08-01 | transicion de items y precaches L4D1 | server |
| 2017-11-30 | seguridad | detalles no publicados |
| 2018-06-06 | RCE | detalles no publicados |
| 2018-08-21 | RCE, captions | seguridad/HUD |
| 2018-11-01 | overflow captions, comando Scavenge, displacement invalido, contenido competitivo | comando aplicado; resto pendiente |
| 2019-03-27 | bloqueo por spectate, chat lobby Linux | terrorplayer/matchmaking |
| 2019-04-26 | RCE | detalles no publicados |
| 2019-07-24 | RCE y tags Workshop | seguridad/tools |
| 2020-09-24 | TLS, ver desglose abajo | cuatro correcciones aplicadas |
| 2020-09-25 | voz, props transportados interfiriendo bots, spawn de armas con laser, gas can tunneling, animacion melee | fisica/bots/voice |
| 2020-09-26 | modelos/materiales Workshop, armas CS, intro de refugio, dialogo/ajustes de mapas | contenido/director |
| 2020-09-28 | nav, muzzle flash, knife, logros, Tank Run, mapas | animacion/achievements/contenido |
| 2020-10-02 | logro melee, scroll, SI atascados en survival, ghost timers y Witch incapacitados, nav | HUD/infected/Director |
| 2020-10-14 | fallos de finales, spawns, Tank Run/RocketDude, control joystick, modelos | director/modos |
| 2020-10-21 | decode bones, crosshair daltonismo, restore duplicado shadowmgr, addons de modo, melee y script | bone/shadow/HUD |
| 2020-10-22 | crash ragdoll por datos de huesos obsoletos al cambiar addons | bone/mdlcache |
| 2020-11-03 | nav y spawn, props y Village Scavenge | mapas/nav, no reemplazar por codigo inventado |
| 2020-11-04 | fixes exclusivos de competitivos no deben aparecer en coop | modo y contenido |
| 2020-12-01 | ampliaciones de ScriptAllowDamage, warp helpers | VScript |
| 2020-12-08 | VPK invalido, LocalTime y falling damage script API | filesystem/VScript |
| 2020-12-18 | stats durante demos, captions, DLC, VScript | stats y script |
| 2021-02-18 | matchmaking, dialogo, color correction, animaciones, EntityOutputs | game/HUD/VScript |
| 2021-07-08 | regresion splitscreen de parche de seguridad | no romper split-screen |
| 2021-08-20 | RCE, crash remoto, networking defib, render underwater | client/server/render |
| 2021-10-04 | crash remoto, sprays, limpieza temp, mensajes disconnect | filesystem/GameUI |
| 2021-12-09 | servidores cercanos con menor ping | matchmaking |
| 2022-02-01 | depth RT multiframes, Steam Deck, rumble, Steam API | materialsystem/input |
| 2022-02-23 | escala chat HD, vibracion, binds granada, iconos de mando | GameUI/HUD |
| 2022-04-14 | scripts no cargaban intermitentemente; finales/crescendos rotos | VScript/director |
| 2022-09-09 | shader Intel Vulkan, Linux, GetModelIndex/PrecacheModel | VScript; DXVK no es el mismo path de DX9 |
| 2022-11-18 | DXVK 2.0, crash remoto | seguridad/plataforma |
| 2023-05-18 | RCE/crashes, regresion de spawn SI de script | seguridad/Director |
| 2023-05-19 | chat consola | client |
| 2023-08-22 | creditos dano de props, swing knife, instructor Tank, LDR skybox, input, VScript, seguridad | client/server |
| 2023-08-31 | reglas Tank Run, conteo Tanks, finale Sacrifice, spawns mientras conectan | mutacion/Director |
| 2024-01-17 | vulnerabilidades | detalles no publicados |
| 2024-02-07 | validacion de red, limites de comandos, regex VScript | host/netchan excluidos; VScript pendiente |
| 2024-02-20 | fiabilidad de stream y limites comandos | red excluida |
| 2024-02-22 | rendimiento bajo entradas de red invalidas | red excluida |
| 2024-02-29 | bloqueo servidor, sprays | red excluida |
| 2024-03-11 | matchmaking y seleccion de servidores | matchmaking |
| 2024-03-13 | busqueda oficial por menor ping | matchmaking |
| 2024-03-26 | crashes remotos, lobby y busqueda | seguridad/matchmaking |
| 2024-04-12 | desconexion forzada | seguridad |
| 2024-04-23 | stall, Charger sin nav valida, NaN en traces | NextBot/trace; red excluida |
| 2024-05-14 | crash remoto, musica Linux | seguridad/audio |
| 2024-05-26 | lista de servidores comunitarios | GameUI |
| 2024-06-04 | contenido invalido, memoria, bloqueo de conexion | validacion |
| 2024-06-25 | memoria chat lobby, aislamiento de script, configuracion servidor | seguridad/VScript |
| 2024-06-26 | screenshot | engine/client |
| 2024-07-26 | privacidad de IP en mensajes de conexion | engine/events; no cambiar host/netchan |
| 2024-10-24 | RCE/crashes, NVIDIA shader high | seguridad/render |
| 2024-12-02 | crash remoto | detalles no publicados |
| 2025-01-17 | crash remoto | detalles no publicados |
| 2025-02-05 | compatibilidad Linux | no implica cambio de Windows |
| 2026-06-26 | crashes y exploits HackerOne | detalles no publicados |
| 2026-06-30 | Linux, revision de seguridad | detalles no publicados |
| 2026-11-24 | crashes y exploits remotos | detalles no publicados; build 26770911 |

## TLS 2020-09-24: tareas de paridad

P0: evitar duplicacion de pistolas, transiciones idle que pierden restricciones de puerta/Charger/efecto Boomer, preservar autoria del dano de granada al cambiar equipo, ocupacion exclusiva de personajes humanos, votos con equipo de emisor estable, rate limit de comandos (sin modificar host/netchan en esta fase), restricciones de consola de desarrollo, ghost timing, no spam de comandos de puertas.

P1: liberar reservas de spawn al morir/idle/cambiar personaje; mobs finales; restaurar decay temporal sin destruir configuracion de mutaciones (hay modo con 0.21); gestures L4D1 dedicated; breakables y desbloqueo nav; Charger contacto inicial; preferencias de armas de bots; recoger municion en combate si poca reserva; thresholds de salud de bots; fallback de persecucion sin lead; colocar Tank/Witch sin colision de flujo; arc de campanas cortas; contabilizar incaps en rescate.

P2: CS weapons, skin world/viewmodel/holster, limpiar layer de fuego en melee, reload MP5, gibs Boomer, burn skins, stats de Witch, logros Versus Survival, lobby privado, rematch, voz de lobby, votacion singleplayer, all-talk, downloadfilter, func_orator, Steam Input y menus de respuestas. GenericPanelList, shotgun ammo, voz debug y luces ya tratados en este lote.

VScript: mapspawn_addon/scriptedmode_addon/director_base_addon; refresh poblacion por addon; overrides por modo; quitar atributos nav; Witch bride; InterceptChat bool; DamageType RW; subdirectorios EMS; eventos player_left_safe_area y userid de alarmas; duracion infinita de contexto -1; rollback de convars; gender police; weapon skins; ToKVString; scripted finale progress; CS spawners; APIs CBaseEntity, CBaseAnimating, CBaseFlex, CTerrorPlayer, CTerrorWeapon, Director, ResponseCriteria, Trigger, funciones globales, entidades script_func_button/script_clip_vphysics/script_nav_attribute_region; criterios rescue/team counts; mission variants y allow_boss_mix. Comparar con las APIs del proyecto, no inventar nombres.

## CS:GO original comparado localmente

Referencia: C:/Users/GUSTAVO POLONIO/Downloads/cstrike15_src-master/cstrike15_src-master.

- Brush Model Fast Path: motor dispone de DrawBrushModelArray y IVRenderView lo declara, pero falta el consumidor cliente (modelrendersystem.cpp) y el flag m_bCanUseBrushModelFastPath de C_BaseEntity. No activar hasta auditar proxies, clip planes, materiales, draw overrides y sombras.
- Static Detail Sprite Cache: referencia tiene m_pCachedSpriteMesh y liberacion de meshes; arbol actual no tiene esos miembros. No copiar literalmente: la referencia contiene acceso al array antes de verificar limite y una inicializacion sospechosa; adaptar invalidacion, shutdown/map change, budget de VRAM y x64 SIMD. Pruebas de draw y material reload.
- World render lists: r_threaded_buildWRlist y ViewRender_IsBuildWRThreaded ya existen, implementacion actual distinta de CConcurrentViewBuilder original; medir y revisar jobs/locks antes de cambiar.
- Threaded bone setup: implementado; por defecto desactivado en PC. No activar hasta validar L4D2.
- Model fast path: ya existe; mantener heridas/RTT y overrides, no reintroducir shader recreado.
- MDLCache: archivos divergentes; pendiente comparar locks y lifetime. No afirmar mejora de FPS sin benchmark.
- Culling CSM, cache de entidades: auditoria pendiente. No se ha probado que falte una cache concreta en entitylist de CS:GO; evitar inventar optimizacion.
- Fuentes recuperadas y compiladas previamente se conservan; las recreaciones antiguas L4D3 quedan fuera.

## Criterio de cierre

Una nota publicada no demuestra que el bug siga presente en este port ni revela la implementacion original. Clasificar cada caso como presente, corregido, ya resuelto por CS:GO, no aplicable, pendiente de reproduccion o sin detalles publicos. Verificar Release x64, link completo coherente y pruebas funcionales. Nunca considerar todos los exploits cerrados con solo leer notas.

## Backports del segundo lote — 2026-12-08

Cambios efectivos adicionales, backups por archivo y hashes SHA-256:

| Fecha retail | Cambio | Estado |
|---|---|---|
| 2020-09-24 | SetContext / SetContextNum: -1 permanente, expiracion temporal preservada | CL PASS |
| 2020-09-24 | InterceptChat: false explicito impide envio, retorno ausente conserva conducta anterior | CL PASS |
| 2020-09-24 | ScriptAllowDamage: DamageType editable; guard de VM/tabla y dano finito | CL PASS |
| 2020-09-24 | Bots: umbral critico 30; autoconsumo de pildoras/adrenalina por debajo de 50 | CL PASS |
| 2020-09-24 | Director reset: restablece decay baseline, respetando valores de gamemodes.txt y rebase de buffers | CL PASS |
| 2020-09-24 | ChasePath: fallback a posicion real si falla prediccion adelantada | CL representativo PASS; rebuild completo requerido |
| 2020-09-24 | cl_downloadfilter none por defecto bajo TERROR | CL/LINK engine PASS |
| 2020-09-24 | Witch clasificada como Witch en reporte de bajas; guard de victima/reporte nulos | CL PASS |
| 2020-09-24 | func_orator sin modelo conserva funcion de voz sin cargar modelo nulo ni avanzar huesos | CL PASS |
| 2020-09-24 | Skin de pickup transferido a viewmodel, validado contra numero de familias | CL cliente/servidor PASS, LINK cliente PASS |
| 2022-09-09 | PrecacheModel devuelve indice en entidad y global; GetModelIndex/IsModelPrecached globales | CL PASS |
| 2024-04-23 | Charger recovery: guard de nav nula y limite local de 10 s; ChargerEvade guard nulo | CL PASS de attack/assault/evade |
| 2024-04-23 | TraceLine VScript: valida tabla/vectores finitos y limpia resultados obsoletos | CL PASS; no equivale a fix global de todos los traces |

Fuentes publicas:
https://store.steampowered.com/oldnews/75849
https://store.steampowered.com/news/posts/?enddate=1662746015&feed=steam_community_announcements
https://store.steampowered.com/news/posts/?appgroupname=left+4+dead+2&appids=550&enddate=1719421790&feed=steam_community_announcements

Backups:
- porting/backups/retail_backports_phase2_20261208_125747
- porting/backups/retail_backports_phase3_20261208_130120
- porting/backups/retail_backports_phase4_20261208_130431

17 invocaciones CL Release x64 correctas; engine.dll y client.dll enlazadas en staged de phase4, con hashes en link_results.json. El server completo requiere recompilar todos los consumidores de baseentity.h / nextbotchasepath.h / chargerattack.h. Una compilacion normal del servidor de Visual Studio estaba activa durante esta auditoria; no se sustituyeron sus objetos o DLL, ni se declaro PASS del link global actual. No se desplego este lote ni se hicieron pruebas funcionales en partida.

Las adaptaciones son implementaciones locales de notas publicas; no se han reconstruido todos los parches privados. Pendientes: pruebas gameplay, resto del inventario historico, trazas globales, eventos con esquemas retail, skins de addon/holster, duplicacion y estados de captura, optimizaciones CS:GO restantes. Infected, host y netchan no se modificaron.

## Lote 5 — AFK, captura e inventario (2026-12-08)

Adaptaciones de problemas de transicion reportados en The Last Stand (2020-09-24), mas hardening local.

- SurvivorReplacement: conserva m_vomitStart, m_vomitFadeStart, m_vomitTimer, m_vomitingPlayer, m_itSource y m_bAttackerExploded junto con m_itTimer; no reinicia la duracion de bilis ni pierde atribucion al cambiar humano/bot.
- Ownership: limpia el handle de secundaria restaurable en el jugador anterior si coincide con el transferido; elimina EF_NODRAW al restaurar la secundaria tras levantar al jugador.
- Charger: retarget del pummel pendiente sin sobrescribir el plazo del atacante; al retirar la cola limpia el enlace reciproco de la victima y valida puntero.
- Inicializacion: estado de dialogo y nodraw inicializados en snapshot; autores de vomito y estado exploded reiniciados en spawn; validacion de indice de personaje y atacante nulo en creditos por caida.
- Archivos: game/server/terror/terrorplayer.cpp y terrorplayerthinks.cpp.
- Backups, SHA-256 y logs: porting/backups/retail_backports_phase5_20261208_130829.
- CL Release x64 final 2/2 PASS; LINK aislado server.dll PASS, 12321280 bytes, SHA-256 4868841980a7fbd23fb9fc57378bcf4ca8bc115c58aca8465b084cd273fbefe3. El enlace sustituye las dos unidades en el ultimo conjunto de objetos compilado; no equivale a rebuild completo de toda la solucion.
- No desplegado porque el juego estaba abierto; no se han realizado pruebas gameplay. La duplicacion de pistolas en otros paths, fallo de creacion de bot durante una transferencia, propiedad de puertas, atribucion de proyectiles y optimizaciones de CS:GO siguen pendientes de auditoria. No modificar Infected, host ni netchan.


## Lote 6 — Transferencias y renderizador CS:GO (2026-12-08)

- ReplaceWithBot: crea el reemplazo antes de llamar Save (que desacopla armas, habilidades y referencias de captura). Si CreateFakeClient falla, no ejecuta el snapshot destructivo. Conserva el flujo de seleccion de personaje anterior en la ruta de exito. No modifica engine/host/netchan.
- ZombieReplacement: conserva el plazo de pummel pendiente, restablece enlace reciproco via QueuePummelVictim y evita saltarse OnStartPummelingSurvivor.
- SurvivorReplacement: conserva temporizador y efecto de adrenalina; no concede una duracion nueva.
- GoAwayFromKeyboard: comprueba equipo, jugador humano y resultado de JoinTeam antes de emitir evento AFK.
- Brush Model Fast Path: primera adaptacion conservadora de DrawBrushModelArray del CS:GO original. Agrupa 2-128 func_brush consecutivos elegibles; matrices e instancias asignadas con CMatRenderData, no stack pointers retenidos por cola. Excluye sombras, tools, proxies, translucencia, padres, clip planes, render FX, colores modulados y visualizaciones de bounds. Control corregido en lote 7: cl_brushfastpath 1 (original CS:GO, FCVAR_CHEAT), habilitado de forma predeterminada. No es paridad completa ni se afirma mejora de FPS sin mediciones.
- Detail Props: filtra sprites individuales por mascara SIMD y excluye lanes de padding, valida buffers y cantidad, evita bucles sin avance cuando no hay capacidad de vertices/indices, mantiene balance de matrices y estado de linterna, respeta cutoff de distancia en transparencia intercalada. No modifica el shader Infected ni vuelve a casts de puntero x86.
- Static Detail Sprite Cache: no se copia la implementacion original. Genera geometria distinta a billboards de L4D2 y tiene errores de indices en inicializacion y recorrido de slots. Requiere estrategia de cache compatible con fade/orientacion, invalidacion y limite de VRAM. Se mantiene ruta dinamica.
- Correcciones locales reconstruidas; no se asignan fechas retail exactas a cambios no comprobados.

Backups:
- porting/backups/retail_backports_phase6_20261208_131701
- porting/backups/csgo_brush_batch_20261208_131857
- porting/backups/csgo_detail_render_safety_20261208_132124

CL Release x64 4/4 PASS (terrorplayer, c_baseentity, viewrender, detailobjectsystem). LINK server y client PASS con objetos sustituidos y registros SHA-256. Server incluye objetos del lote 5. Client incluye viewmodel del lote 4, brush batch y detail props. No rebuild global de todos los modulos. No despliegue ni pruebas en juego porque left4dead3 seguia abierto. Pendientes: validar AFK/capturas/revivir, verificar atribucion de proyectiles y casos restantes de duplicacion, director y eventos, medir brush batch, disenar cache de sprites sin regresiones, resto de parches publicos/privados del inventario.


## Lotes 7 y 8 — controles originales y correcciones retail (2026-12-08)

- Brush Fast Path: eliminado cl_terror_brush_batch del codigo activo. Usa la declaracion original de CS:GO, static ConVar cl_brushfastpath("cl_brushfastpath","1",FCVAR_CHEAT), y respeta cl_skipfastpath. Conservar elegibilidad conservadora y fallback legacy. Activado por defecto conforme a CS:GO; requiere prueba visual.
- Voz: separa la visualizacion de voice_all_icons y voice_local_icon del estado real m_VoicePlayers. Bounds de jugadores y slots splitscreen; no se agregan comandos. Relacionado con TLS 2020-09-24.
- Atribucion de dano: autores de empujon, tos y arrastre se limpian al reaparecer. Creditos de caida requieren temporizador vigente. Guards de atacante nulo en asistencias.
- TLS 2020-09-24: votos restringidos usan m_onlyTeamToVote capturado al inicio, no el equipo actual del convocante. Indices de votantes coherentes 0-based, validacion de jugadores y ventana de votacion.
- TLS 2020-09-24: friendly fire de lanzagranadas usa equipo del proyectil registrado al lanzamiento. Se preserva escala retail-era; pendiente prueba con cambio de equipo/desconexion. No se afirma identidad con el diff privado.
- TLS 2020-09-24: peticion explicita de personaje ocupado por humano se rechaza, sin bloquear transferencias internas.
- Fuente: https://store.steampowered.com/oldnews/75849 y https://steamdb.info/patchnotes/5590884/
- CL Release x64: 5 invocaciones correctas (viewrender, voice_status, terrorplayer en dos lotes, vote_controller). LINK final client/server PASS; SHA-256 en los registros correspondientes.
- Backups: porting/backups/csgo_native_brushfastpath_20261208_132435, porting/backups/retail_backports_phase7_20261208_132602, porting/backups/retail_backports_phase8_20261208_132857.
- No despliegue sobre juego abierto. No rebuild global ni prueba en partida. El cache estatico de detalles, duplicacion de pistolas, estado de puertas y otros parches historicos pendientes necesitan auditoria adicional. No modificar Infected, host ni netchan.


## Lotes 9–11 — inventario, Director, puertas y consistencia retail (2026-12-08)

- 2015-02-06: bots excluyen spawners agotados y entidades pendientes de eliminar; spawners invisibles agotados no dispensan armas hasta reabastecerse.
- TLS 2020-09-24: armas dobles: retirar la segunda antes de materializar el objeto separado; transferencias con propietario y estado de eliminacion validos; ruta comun de recogida; preserve el par si falla la creacion. No se afirma reproducir exactamente el diff privado de Valve.
- TLS 2020-09-24: puertas no emiten comandos repetidos durante apertura/cierre; validar elegibilidad del jugador sin cambiar I/O de mapas.
- TLS 2020-09-24: aterrizajes silenciosos en estado fantasma; survivor_teammatefocus_* FCVAR_REPLICATED con nombres originales.
- TLS 2020-09-24: arco de dificultad usa metadatos de capitulos cuando disponibles (fallback legado); contar incapacitados vivos en la lista del rescate.
- Director: reserva Tank consumida al procesar, valida el candidato y el reemplazo, no ejecuta multiples transferencias. Se conservaron ediciones concurrentes del usuario/otra sesion para Tank muerto/incap y animacion.
- Backups: phase9_20261208_133320, phase10_20261208_133646, phase11_20261208_134120, todos con prefijo retail_backports_.
- CL: 4+8+6+3 invocaciones PASS; 3 unidades mas recompiladas al detectar ediciones concurrentes (24 invocaciones correctas en esta tanda).
- Consolidado: porting/backups/retail_backports_consolidated_20261208_134424/staged. Enlaces de client, server, gameui y engine PASS; se incluyen 14 objetos cliente y 30 servidor explicitos, mas GameUI y engine. Logs y hashes en link_results.json y link_results_retry.json; primer intento client/server rechazado por compilacion concurrente/objeto obsoleto, reintento PASS. Los snapshots de objetos se eliminaron tras enlazar. No es prueba de rebuild completo ni runtime. No se altero Infected, host/netchan ni se inventaron ConVars.
- Pendientes verificables: pruebas de integracion en juego, auditoria de estado AFK y colisiones, otros parches historicos del registro, cache estatica de detalles compatible con L4D2 y vulnerabilidades de diffs no publicos.


## VScript retail + Source extensions (2026-12-08)

Reference: C:/ReverseEngineering/L4D2/Steam_Win32_20261127/export/server.dll.txt, original L4D2 2013 source and original CS:GO vscript_server.cpp. Compare native descriptors: FUN_10273220 (CDirector), FUN_1006c3c0 (CBaseEntity), FUN_10038ec0 (CBaseAnimating), FUN_10330790 (CTerrorPlayer), FUN_1022c2a0 (NetProps), FUN_1022be/CScriptEntityOutputs registration and FUN_1021e170 / FUN_1021e230 (output changes), FUN_103f2d60 (weapon). Public secondary reference: https://vscript.l4d2node.org/; Source SDK: https://github.com/ValveSoftware/source-sdk-2013; extensions: https://mapbase-source.dev/docs/vscript/script-funcs/.

- All 56 native Director method names now registered. Existing C++ tactical, campaign and nav warp functions reused. Invalid zombie class and vectors guarded.
- Restored CNetPropManager (23 retail names plus existing port bool helpers), CScriptEntityOutputs (6), CScriptResponseCriteria (3), CBaseEntity model, transforms, health and damage APIs, CBaseAnimating 24, CTerrorPlayer queries and view angles, CBaseTrigger 3, CTerrorWeapon 10. All use current typed x64 storage, not Win32 offsets.
- Restored CS:GO DispatchParticleEffect (name, origin, direction vector), FrameTime, GetDeveloperLevel, EntFireByHandle. Added documented Mapbase-compatible PrecacheParticleSystem, IntervalPerTick, MaxPlayers, IsDedicatedServer, IsServer, IsClient. Particle table capacity, nulls and finite vectors guarded; by-handle I/O preserves multiplayer point_servercommand restriction.
- Retail VPK comparison: seven ANV scripts and mapspawn identical in port; retail c2m1 BSP and update NAV present. Map fixes not yet runtime-verified. No changes to game files or Steam installation.
- Static inventory: porting/VSCRIPT_RETAIL_2026_API_DIFF.json. It distinguishes 2013 source registrations, native descriptor extraction, port registrations and remaining candidates. Navigation remains a large missing group; do not register raw pointers without lifetime invalidation.
- Isolated CL Release x64 PASS: native_vscript (director, vscript_server); native_entityoutputs (vscript_server); native_entitymodel (baseentity, concurrent terrorplayer); native_director_particles (director, vscript_server, concurrent terrorplayerthinks); native_entities_players (baseentity, baseanimating, terrorplayer, triggers); native_weapons_globals (vscript_server, server/client terrorweapon). Backups and SHA256 manifests under porting/backups/retail_native_* and retail_backports_tls_mapspawn_*.
- No deployment. An earlier cumulative isolated link was rejected due to newer concurrent terrorplayer/terrorplayerthinks source, not unresolved symbols. New trigger and weapon script descriptor overrides require coherent full server rebuild; do not deploy a partial-object link. Client vscript_client.cpp is not a TERROR project unit; our earlier attempted guard was reverted to original bytes.
- Runtime test required: script API registration, handle invalidation, CBaseAnimating on player and weapon instances, particle precache/dispatch, TLS mapspawn in c2m1 versus and coop, and custom scripts. No full retail parity claimed.


## TLS / VScript navigation and map entities (2026-12-08)

- Inventory updated: 369/369 extracted method names in source (133 original 2013, 236 recovered), 0 unmatched names in this finite scan. Does not certify runtime signatures, full global API or all private changes.
- Prior nav completion: retail_native_nav_20261208_142410 and retail_native_nav_final_20261208_142656. Native CNavMesh/TerrorNavArea/CNavLadder descriptors, lifetime registry, CBaseFlex/CBaseCombatCharacter and CTerrorPlayer inventory APIs. Isolated CL passes including baseflex retry.
- retail_tls_spawn_tables_20261208_144544: correct fractional/integer KeyValues, angle/vector types, bound nesting, reject invalid root tables, release variants on failed group entities, heap-backed initialized hierarchical group entries, EHANDLE checks through Spawn/Activate. CL PASS.
- retail_tls_nav_contract_20261208_144829: matched retail Win32 decomp table names (area%i/ladder%i/obstruction%i), radius zero, center distance, 3D overlap, 71-unit downward extent for prop_physics/trigger_hurt, path traversal goal-to-start excluding start, no table on failure, zero vector goal sentinel. CL PASS.
- retail_tls_map_entities_events_20261208_145309: three native scripted entities using extent geometry, attribute region remove_attributes/tank_only/mob_only and point FGD mins/maxs; new player_left_safe_area (userid/playercount), triggered_car_alarm userid, permanent context duration zero. CL 7/7 PASS. Verified event fields and class/key labels in native Windows binary; implementations are branch adaptations, not original private source.
- New regression checks: porting/tests/check_tls_retail_vscript_nav_20261208.py, and porting/tests/tls_retail_nav_smoke.nut (read-only VM smoke test, not run/deployed).
- Public TLS reference: https://store.steampowered.com/oldnews/75849; native Windows export and retail FGD used for contracts.
- No binary deployment; other MSBuild/cl sessions and left4dead3 running. Full coherent server rebuild, link, VM smoke, event schemas from mounted VPK, gameplay and map/mutation verification remain. Do not overwrite concurrent outputs. Infected/host/netchan and retail installation untouched.

## TLS global API (2026-12-08)

- Restored 11 documented globals in vscript_server.cpp: DebugDrawBoxAngles, ClientPrint, PrecacheSound, IsSoundPrecached, GetSoundDuration, EmitAmbientSoundOn, StopAmbientSoundOn, SetFakeClientConVarValue, ScreenShake, ScreenFade, GetListenServerHost. Existing four retained: PrecacheModel, IsModelPrecached, IsDedicatedServer, HasPlayerControlledZombies. Static subset 15/15; isolated CL Release x64 PASS. Backups: retail_tls_global_api_20261208_145755.
- Pending script callback contracts: AllowFallenSurvivorItem, ShouldPlayBossMusic and GetCustomScriptedStageProgress. Map/mode gameplay, spawner skins, addon lifecycle and full coherent rebuild/runtime remain unverified. No deployment.

## TLS callbacks, skin transitions and June 2021 globals

- retail_tls_callbacks_skins_20261208_150252: AllowFallenSurvivorItem (FUN_10279ee0, FUN_10402520), ShouldPlayBossMusic (FUN_1027a210), GetCustomScriptedStageProgress (FUN_10289e60, FUN_102dddc0), FGD weaponskin=-1, model validation, item pickup and saved spawners. All six isolated server units compiled. Only one extra Infected condition, no other Infected edits.
- retail_tls_skin_transition_20261208_151136: save and restore skins of dropped weapons and player inventory including temporarily removed secondary; melee spawn uses parent transition restore. Callback receives unclamped time progress and score clamps afterwards (FUN_102dddc0). All four isolated CL calls passed, including both sides of shared gamerules.
- Retail FT_NONE is enum 5, consistent with boss music fallback !IsFinale(); ordinal stage field +0xe8 confirmed in scoring caller. Invalid/non-bool callback results use safe fallback rather than raw retail low-byte coercion. Runtime callbacks and skin/model transitions still unverified. Conversion/absorption skin policy not established.
- Mounted update/pak01_dir.vpk resource/modevents.res contains triggered_car_alarm userid (short). player_left_safe_area literal and fields verified in retail executable, but event not defined in inspected retail resource modevents/gameevents/serverevents or loose runtime event resources. Do not invent schema or claim delivery. Further registration-path audit needed.
- retail_2021_global_api_20261208_151514: nine globals documented in June 15, 2021 build 6872237 (https://steamdb.info/patchnotes/6872237/): FindRescueAreaTrigger, GetDifficulty, GetDifficultyString, HasConfigurableDifficultySetting, IsMissionFinalMap, GetScavengeItemsGoal/Remaining, SetScavengeItemsGoal/Remaining. SetRemaining keeps native Director and replicated GameRules counts in sync; negative counts rejected. Both isolated CL invocations PASS; runtime not verified.
- Addon policy audit already exists in porting/addonconfig_lobby_audit.json; remote signon, custom campaign and resource cache transition smoke tests remain. No new addon implementation claimed.
- No deploy; running game PID 28048 observed. Existing MSBuild processes identified as node-reuse workers. Full coherent build and runtime test are not certified by these isolated compilations.

## Forbidden-target deletion and staged build

- retail_2021_forbidden_target_lifetime_20261208_151801: register native IEntityListener during CDirector construction, unregister on destruction; remove deleted entities from forbidden-target list, reject invalid registrations. Existing bot interface retained. Isolated director.cpp CL Release x64 PASS; source regression PASS, runtime pending.
- Old check_terror_round_publishers_and_navscript.py fails at line 24: it expects the older CSGameRules preservation-list layout; current owner is CTerrorGameRules. This is not a pass and the actual preservation-list parity remains unverified.
- Full staged build invocation: porting/tools/build_retail_isolated_20261208.py; snapshot/log/output in porting/backups/retail_full_isolated_20261208_151926. No deploy. MSBuild reported MSB8028 on reference-project evaluation with shared intermediate override; reference linking disabled in project. Integrated result not yet certified. Check build_results.json, source_changes_during_build.json and server/client logs before considering any output for deployment.

## December 2020 / August 2023 globals, Talker and addon hooks

- retail_2020_2023_globals_talker_20261208_153146: six globals (LocalTime, QueueSpeak, RushVictim, ForceVersusStart, ForceSurvivalStart, ForceScavengeStart), Inflictor read-only damage context, full numeric campaign prefix c1-c14, Chapter (zero based), TankActive via Director active non-neutral tank count. All 3 isolated units PASS. Reference: https://steamdb.info/patchnotes/5972274/ and https://steamdb.info/patchnotes/11830180/; retail binary FUN_10221d20 verifies exact LocalTime tm values. QueueSpeak empty/null modifiers supported.
- retail_tls_addon_scripts_20261208_153352: four optional addon hooks, enumerate mounted loose and VPK paths using FindFileAbsoluteList; base scope preserved; native-only allowlist and recursion guard. Private absolute-path compile path supports encrypted .nuc and explicit NUL termination. Explicit encrypted-extension handling corrected. 3 isolated units PASS. Reference https://steamdb.info/patchnotes/5590884/ and December 8 2020 patch notes.
- retail_tls_addon_rush_contract_20261208_153532: RushVictim excludes special infected and Witch by checking common-infected interface. Existing chainsaw/native NextBot behavior untouched. Fix slash normalization and path buffer capacity. Isolated vscript_server CL PASS.
- Known limitations: addon execution order currently clear files before encrypted files with per-package deduplication, not certified against retail mixed VPK/loose order; mounted addon scope and relative includes need VM smoke. No claim of full addon lifecycle parity. The new Talker and callbacks need real game tests.
- Integrated server build from retail_full_isolated_20261208_151926 linked with exit 0, SHA256 5570480bfd222aa2d4a8e8474b5fd116a3e8264e01cd291c0f12aeace62a7fc3. The source snapshot predates this new batch; candidate is not approved for deployment. Client integration result still pending at checkpoint. Do not use stale integrated DLL.

## Retail screen effects / Engine_Post

Compared current CS:GO-derived postprocess source with local L4D2 2013 and original retail VMT extracted read-only from left4dead2/pak01_dir.vpk. Both retail engine_post variants specify basetexture _rt_SmallFB0 and no screeneffecttexture. Original blurfiltery_nohdr_clear specifies RGB (0.5,0.5,0); alpha stores blurred scene luminance.
- Engine_Post_dx9.cpp: fall back to BASETEXTURE on missing/error screen-effect texture for existing sampler 8. Preserve existing shader bytecode combos and original VMTs. Enable supported three color-correction LUT samplers for runtime use; omitted LUT weight is added to identity contribution, avoid scalar overread for constant upload; guard viewport transforms.
- viewpostprocess.cpp: initialize vomit/fade material proxy fields, reject zero viewport, use relative position for partial debug draw.
- clientterrorplayer.cpp: remove already-created leaf render handle for manually composited vomit; CP0 is screen-space origin, CP1 remains world-space; clear mask when not viewed or dead; permit activation when entering in-eye view during bile. No edits to original PCF/VMT or gameplay effects.
- matsys_interface.cpp: request BGRA8888 for SmallFB0/1 when not float HDR; alpha required by local contrast/blurred vignette/bile luminance.
- Backups with per-file SHA256: retail_screen_effects_20261208_192332 and retail_screen_particle_lifecycle_20261208_192605. Four isolated CL units PASS after correcting PCH invocation for engine (initial C2859, retry without PCH PASS). Targeted staged stdshader_dx9.dll link PASS, PE x64, SHA256 50bd39829b22fb4e7830aeb87d415e970964c2c47eb264a724ca856efcfc3c91. Other shader objects are from existing tracked build; not a full source rebuild. No installation or gameplay verification. HLSL blend math differs from original retail and was not changed because runtime combo regeneration has not been validated. Need actual bile, smoker, flash, gray/death, vignette, spectator, split-screen and MSAA smoke tests.

## December 9 CS:GO render contract modernization

Initial source inventory: 9,378 .cpp/.h/.fxc files across client, server, shared, materialsystem, particles, engine, vgui2, gameui, studiorender (includes inactive branches, not a line-by-line audit). Reviewed active postprocess, framebuffer helpers, shader API, particle draw path, glow, render-list integration and camera postprocess. Compared FXAA proxy with local original CS:GO branch.
- retail_csgo_render_contracts_20261209_053050: restore 7 original FXAA convars and bind console/quality constants separately (correct original CS:GO Q[3] typo); preserve software AA enable policy. Use actual downsample and Gaussian target dimensions. Clamp framebuffer copy rectangles with int64 endpoint arithmetic, reject invalid captures, report actual destination rect including full texture mode.
- retail_d3d9_msaa_resolve_20261209_053234: Windows native D3D9 only, unfiltered full-surface MSAA resolve to same-size/format surface. Partial/scaled copies resolve to temporary non-MSAA surface then copy to final destination. Same-size non-MSAA uses NONE, scaled uses LINEAR. Debug trace reports actual chosen filter. Temporary surface released on failure/success; partial MSAA copies may incur allocation overhead, runtime profiling required. No changes to depth resolve or network code.
- retail_render_state_safety_20261209_053430: propagate downsample/blur failures, prevent invalid/stale target sampling, balance render target stack on DOF early exits, restore previous clip state, bound entity blur passes and reject invalid projected depth. Correct debug crop source coordinates.
- Four isolated Release x64 compiler invocations PASS (viewpostprocess twice, viewrender, shaderapidx8); production UpdateScreenEffectTexture extracted into C++ fixture and 9 cases PASS using mock render context (not GPU). Per-file backups and SHA256 recorded. No integrated DLL link or install this turn; game process 12884 observed. Actual rendering/MSAA/device-loss testing pending.
- Next audits: shader combo bytecode/HLSL and retail VMT compatibility including neutral mask, glow/stencil across views, particle PCF operators and split screen, infected/survivor shader formats and studio lighting, world BSP/lightmaps/CSM, water/depth, VGUI/HUD resource scaling, animation/bone cache and client/server prediction. Do not declare whole-tree parity based on this pass.

## December 9 - CS:GO instructor word bubble and friendly fire

- Active Terror locator now uses the existing CS:GO ISurface::DrawWordBubble implementation. Native default style 2 (onscreen background with pointer; offscreen directional arrow), RGBA 16 16 16 100, border/spacing convars. Original arrow textures retained. Raw projected target coordinates are kept separately from animated and decluttered icon coordinates. Dynamic captions use the actual animated icon bounds. No new texture assets or localization overrides.
- The two retail friendly-fire lessons are present in the installed instructor_lessons.txt and have display_limit 4. Read-only inspection of save/game_instructor_counts.txt shows display 4 for BOTH Explain Friendly Fire Attacker and Explain Friendly Fire Reckless. Instructor is enabled in cfg/config.cfg. This is a confirmed suppression cause, not evidence of a missing script or broken damage event. The native gameinstructor_reset_counts command resets all lesson counts; the save file and limits were left unchanged. Constructor of CFriendlyFireAwardTemplate now calls existing Reset() to initialize its bullet group and incident state before the first event. No damage rules, thresholds, or network event schema changed.
- Six unused weapon units and headers remain registered under Unused L4D2 Content/Weapons in both client and server project/VPC; excluded from builds. No gameplay activation in this pass.
- Release x64 isolated CL validation PASS: locator.cpp, c_baselesson.cpp, friendlyfireawardtemplate.cpp. Backups, before/after SHA256 and compile logs: porting/backups/instructor_pointer_ff_20261209. No integrated link, deployment, runtime screenshot or gameplay verification; left4dead3.exe was already running. Test native instructor reset, shoot a teammate on Normal, verify onscreen bubble/target pointer, offscreen arrow, occlusion and splitscreen after coordinated build/deploy.
## December 9 - PC FXAA and postprocess resource contracts

- The active shader uses CS:GO FXAA 3.11 Quality preset 12, green-channel luma (framebuffer alpha can contain depth), AA_ENABLE on PS3.0. The existing CS:GO video configuration registers setting.mat_software_aa_strength and defaults to 1; the L4D2 game UI exposes MSAA only. The former client auto policy converted -1 to 0 on PC. Terror PC now resolves negative/automatic strength per video mode (FXAA on if MSAA samples <=1); explicit 0/positive settings remain authoritative, and no post-VGUI FXAA is performed. DX support level >=95 matches the shader hardware gate. Existing non-Terror and console policies preserved. No HLSL or shader-combo changes.
- The Terror post combine deliberately disables bloom RGB because SmallFB0 holds Boomer bile. Skip bloom-only downsample/blur; keep generation for local contrast or bile. Respect authored allowlocalcontrast in client and the mat_local_contrast_enable switch in shader to avoid stale luminance-mask reads. Native survivor glow pass validates render targets, dimensions and materials before touching stencil/state; preserve L4D2 glow colors/occlusion/vomit behavior.
- CSM source is already registered client/server and supports automatic env_cascade_light on maps with light_environment; the active Terror render path only calls CSM when MapHasLightMapAlphaData() succeeds. Do not blindly remove this retail baked-light guard. Further work: verify CSM map/lightmap-alpha contracts, separate bloom RT from bile/glow, framebuffer UV seams in splitscreen, shader bytecode/cache provenance, model/particle vertex formats, expose FXAA in native GameUI (existing video config persistence). FXAA is not a replacement for these systems or a filter for HUD/fonts.
- Validation: isolated Release x64 CL exit 0 for viewpostprocess.cpp, terrorclientmode.cpp and Engine_Post_dx9.cpp. First client attempt C2039 (shader-only helper not visible); corrected to GetDXSupportLevel() >=95, retry PASS. Targeted stdshader_dx9 staged link exit 0 using newly compiled Engine_Post object plus prior shader objects (not full clean shader build), SHA256 D57F2A58D7630119A000DD36631F0CEE8593274C9DA5C249D08BD14EF07496C4. Backups and validation in porting/backups/fxaa_render_contracts_20261209. No integrated client link, deployment or visual/GPU test. User commands: mat_software_aa_strength 1, mat_antialias 1, mat_aaquality 0, mat_savechanges; updated client supports -1 automatic mode and mat_fxaa_*_Q tweaks.
## December 9 - Independent CS:GO bloom and SpriteCard fixes

- Engine creates _rt_TerrorVomitMask (quarter-resolution BGRA8888, no depth attachment, native render-target allocation/shutdown lifecycle) on Terror PC. Client default mat_terror_bloom 1 uses original CS:GO downsample and blur, preserving RGB bloom and luminance in SmallFB0; while bile active the separate mask clears to neutral (128,128,0,0) and draws original PCF, bound to the existing $screeneffecttexture sampler. The original retail SmallFB0 mask path is retained when the target/material contract is unavailable, bloom is disabled, the view is not full-resolution, split-screen, console or float HDR. Map HDR, map bloom scale, mat_disable_bloom and cubemap policy still apply. No custom materials, PCFs, HLSL or new bytecode combos. Glow/transition blur still run later on shared temporary buffers; no simultaneous use of the bile mask. Separate mask does not imply complete independent glow targets.
- Compute actual quarter-target UV dimensions instead of assuming fbSize/4, guard near-zero UV span; preserves the existing split-screen layout math (seam/copy behavior still needs GPU validation). SpriteCard reads the authored $softedges instead of $outline and avoids unsupported inverse-depth static combos on PC or splines/no-depth. Does not enable unsupported particle depth feather variants or change PCFs.
- Isolated Release x64 compile PASS: engine/matsys_interface.cpp, game/client/viewpostprocess.cpp (both revisions), materialsystem/stdshaders/spritecard.cpp. Targeted shader link PASS using updated SpriteCard and previous Engine_Post objects plus existing shader build objects, not a clean shader build. PE x64, size 1422336, SHA256 87CBB8F8798AE43D84B3C3E0E6782A93DFCEACCD2935BDF27D0BB0D1D5261D0F. Backups/validation: csgo_independent_bloom_20261209 and csgo_post_uv_spritecard_20261209. No integrated engine/client link or deployment, no runtime validation. Test HDR exterior/indoor exposure, neutral bile and particles, FXAA A/B, odd resolution/windowed and alt-tab, transition blur and split-screen fallback. CSM baked-light guard retained; water and additional depth/particle paths not changed.