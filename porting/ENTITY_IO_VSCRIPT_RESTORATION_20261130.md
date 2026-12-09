# Entidades, I/O y VScript — estado de restauración (2026-11-30)

Este documento distingue **código registrado**, **comportamiento implementado** y
**compatibilidad comprobada en juego**. No se utiliza el porcentaje de nombres
presentes como prueba de paridad con L4D2.

## Evidencias verificadas

- Inventario anterior de 62 VMF originales: 182.603 entidades y 21.585
  conexiones I/O (véase `ALL_MAPS_PRESERVATION.md`). No se detectaron classnames
  de ejecución faltantes tras considerar alias y entidades del compilador,
  pero el informe reconoce conexiones y comportamiento pendientes.
- Inventario de 2.513 contratos heredados de FGD: 430 candidatos para revisión
  en `logs/l4d2_fgd_candidate_groups.json`. Muchos son diferencias legítimas
  entre FGD y datamaps; **430 no significa 430 fallos funcionales**.
- Referencia VScript de 650 firmas: 446 tienen al menos un candidato de enlace
  por nombre (68,6 %). Las otras 204 incluyen funciones estándar de Squirrel,
  sobrecargas, hooks y nombres sin coincidencia detectada. Ninguno de esos dos
  grupos demuestra cobertura conductual sin ejecutar el script.
- El puerto ya registra los 23 nombres de métodos NetProps encontrados en el
  corpus local de scripts y contempla sendtables y datamaps. La resolución de
  propiedades concretas, sus tamaños y sus cambios de red requieren pruebas.
- La wiki de AlliedModders corresponde a un dump de offsets de 2010; **esos
  offsets no deben copiarse a memoria de esta rama**. Comparar nombre, clase,
  tipo, datamap/sendtable y predicción en lugar de direcciones absolutas.

## Cambio verificable en esta pasada

`game/server/terror/Director/DirectorItemManager.cpp`: `GetDensity` ya no
devuelve siempre 0 para categorías conocidas. Recupera los valores existentes
de las ConVars de densidad y los overrides por mapa. `ShouldSpawnWeapon`
consulta la misma función, respetando la exclusión de `Must Exist`, la lógica
de escasez y las demás condiciones preexistentes. Valor -1 conserva la
selección sin límite para categorías no reconocidas. Las categorías de
chainsaw (`ChainsawDensity` / `director_super_weapon_density`) y el classname
real `weapon_ammo_spawn` también se resuelven. La selección ordinaria de
montones de munición cuando `GetSupplyChance()==1` mantiene su condición
preexistente: la comparación de `CWeaponAmmoSpawn::Spawn` con la ruta
descompilada `FUN_008de6c0` / `FUN_008daab0` evidencia consulta a
`AllowWeaponSpawn`, no una eliminación incondicional cuando la densidad vale
cero. Por ello no se inventó ese filtro en los spawns authored.

- Compilación real de `DirectorItemManager.cpp` mediante `ClCompile` de
  `server_terror.vcxproj`, Release x64: EXIT 0 y `compiler_invoked=true`.
  Evidencia: `checks_vscript_entity_density_20261130_server.json`.
- `git diff --check` de esta unidad: PASS.
- No hay prueba de mapa del efecto sobre distribución de objetos, ni prueba
  de las rutas de simulación completas en esta pasada.

## Reparaciones adicionales de esta pasada

- `game/server/baseentity.cpp`: `SetContext` y `SetContextNum` ya
  consideran **cero** como duración permanente (expiración absoluta 0). El
  port anterior sumaba `curtime` a cero, haciendo expirar el contexto en el
  siguiente chequeo. El cambio coincide con el arreglo documentado por
  Valve en The Last Stand Update de 2020. Las duraciones positivas siguen
  convertidas a tiempo absoluto. `baseentity.cpp` compiló Release x64.
- `game/server/vscript_server.cpp/.h` y `game/server/client.cpp`:
  `InterceptChat(message, speaker)` consulta el ámbito del script de modo
  activo; un resultado booleano `false` suprime la retransmisión a otros
  clientes después de validar el texto. Se conserva el eco del emisor,
  mientras que ausencias de callback y retornos no booleanos permiten el
  mensaje. La interfaz se encuentra bajo `TERROR`. Compilaron
  `client.cpp` y `vscript_server.cpp` Release x64. Esta última unidad
  requiere generar primero `vscript_server_nut.h` mediante su
  `CustomBuild`; la primera comprobación aislada falló por no tener esa
  cabecera en el directorio temporal, y la repetición posterior compiló.
- `game/shared/terror/weapons/l4d_weapon_spawn.cpp`:
  `CWeaponScavengeItemSpawn::SpawnItem` aplica la skin amarilla por defecto
  solo si `weaponskin` no especifica un valor no negativo. La comparación
  del flujo nativo indica que el override del mapa se aplica después del
  enlace entre garrafa y spawner. `check_native_scavenge_skin.py`
  ejecutó una fixture C++ con los valores -1, 0, 1 y 2; PASS.
  Compilaron las unidades compartidas de cliente y servidor Release x64.
- Pasaron `check_native_scavenge_spawn_input_source.py`,
  `check_vscript_document_core_source.py`,
  `check_vscript_entity_outputs_source.py`,
  `check_all_map_preservation_source.py`,
  `check_ems_bootstrap_source.py` y
  `check_vscript_persistence_source.py` (estas últimas son pruebas
  estáticas, no ejecución de Squirrel ni mapas).
- Se añadió y ejecutó `check_l4d2_chat_context_source.py`: PASS; comprueba
  parámetros, resultado booleano, orden del filtro de envío y persistencia
  con duración cero. No sustituye una prueba de multijugador.
- **Build completo y enlace de `server_terror.vcxproj`, Release x64,
  `TerrorNoDeploy=true`: EXIT 0.** Se generó
  `game/server/build_terror/x64/Release/server.dll`. Se observaron
  advertencias antiguas de compilador; no errores de compilación ni de
  enlazador. Tras completar la correspondencia de chainsaw/ammo, se
  repitió el build incremental y el enlace también acabó con EXIT 0. No se
  copió el servidor a `../game`, no se lanzó el juego ni se ejecutaron
  campañas con los binarios nuevos.

## Verificación ampliada de NetProps, contextos y Entity I/O (30/11/2026)

Esta sección complementa los resultados anteriores: **sí** se ejecutó ahora
un runtime real aislado, pero **no** se desplegaron las DLL compiladas a la
instalación jugable `../game`.

### Corrección nativa de GetPropType

- Se corrigió `game/server/vscript_server.cpp`: el resolver conserva el tipo
  externo `DPT_Array`/`DPT_DataTable` y `GetPropType` devuelve `array`/`table`;
  para booleanos y handles devuelve `integer`, como la función original
  `FUN_0074abb0` de `server.so_ALL_decompiled.cpp` (L4D2), en vez de
  filtrar incorrectamente el tipo del elemento o introducir nombres ajenos.
- La prueba `porting/tests/check_native_netprop_type_parity.py` pasó; es
  comparación **estática** de contrato con decompilado, no ejecución retail.
- Cliente y servidor `*_terror.vcxproj` **Release x64** compilaron y enlazaron
  con código de salida 0, con `TerrorNoDeploy=true`.
  Logs: `entity_vscript_netprop_client_release_20261130.log` y
  `entity_vscript_netprop_server_release_20261130.log`.
- En runtime Coop `c1m1_hotel`, `GetPropType` devolvió `integer` para
  `m_hOwnerEntity` y `m_iTeamNum`; `array` y tamaño **2** para
  `m_flTeamRoundTime`. Pasaron lecturas `SendTable`/`DataMap`, escritura y
  restauración de bool en entidad desechable. **No** se demostró todavía
  replicación de esas escrituras en un segundo cliente remoto ni el retorno
  `table` para una propiedad datatable concreta.

### Semántica real de contextos temporales

- La lectura original `GetContextForScript` (`FUN_0060d420`, en torno a la
  línea 328110 del `server.so_ALL_decompiled.cpp`) llama a búsqueda por nombre
  `FUN_0060d3b0` y valor `FUN_0060d300`, **sin** filtrar caducidad. El test
  anterior asumía erróneamente que un `GetContext` aislado debía eliminar el
  registro al pasar el plazo de 0,25 segundos.
- `FUN_0060d360` contiene una comprobación separada de expiración. En el
  port, `ResponseCriteria.GetValue` provoca `ModifyOrAppendCriteria`,
  `AppendContextToCriteria` y `RemoveExpiredConcepts`.
- La nueva prueba en proceso real verificó: transcurre al menos un segundo
  de simulación; `GetContext` conserva el valor temporal hasta la limpieza;
  después de consultar `ResponseCriteria`, `GetContext` devuelve `null` para
  la entrada temporal y mantiene el contexto de duración cero. Por tanto,
  **no se modificó producción para ocultar contextos caducados en GetContext**.

### Runtime VScript/NetProps

- `porting/tests/probe_vscript_netprops_runtime.py` terminó con **21/21
  comprobaciones aprobadas**, `errors=[]`, `exit_code=0` y configuración
  restaurada. Evidencia:
  `porting/logs/vscript_netprops_78f43f39b49a/report.json`.
- Entre ellas se ejecutó `__CollectGameEventCallbacks` y `FireGameEvent` con
  nonce sintético, observando incremento de contador 0 a 1. Esto prueba
  **despacho de callback de script**, no el evento natural ni la lógica de
  campaña que lo produce.
- `GetInvTable` en un superviviente real devolvió un arma cuyo handle coincide
  con `GetActiveWeapon` en uno de `slot0..slot5`; no se supuso un loadout fijo.
- El probe integrado `--netprop-io-contract` en `c1m1_hotel` también aprobó
  inputs directos y encolados, registro dinámico `OnTrue` y disparo con
  retardo (`delayed_dispatch=true`), tras corregir **el test** para usar
  `logic_branch.SetValueTest` y no `SetValue` (que es silencioso por diseño).
  Evidencia: `porting/logs/parity_entity_vscript_runtime_a4a9eaa11b_coop.json`.

### Cadenas Entity I/O en mapa real

- Nuevo probe `porting/tests/probe_entity_io_runtime.py`, integrado como
  `probe_2` de `porting/tools/run_entity_io_vscript_suite.py`: runtime real
  `c1m2_streets`, modo Coop, con entidad authored
  `checkpoint_entrance` presente. **10/10 checks PASS**, sin errores.
- Se crearon cuatro `logic_branch` desechables. Tres conexiones a `OnTrue`
  mediante `EntityOutputs.AddOutput` tienen retardo de **4 s** y
  `times_to_fire=1`: nombre explícito del destino, `!activator` y `!caller`.
  Se disparó `SetValueTest` con un activador y un caller inicial distintos;
  el output mantuvo el activador original y resolvió el caller al propio
  emisor. El target y el activador cambiaron con retardo; `!caller` actuó
  sobre el emisor; una segunda activación no reenvió acciones agotadas.
- Readbacks relevantes: a `Time()=9.7` el emisor ya tenía valor `true`
  y cero acciones sin consumir; antes de los cuatro segundos los demás
  estaban `false`; a `Time()=14.7333` target y activador eran `true` y
  emisor `false`; la segunda activación no cambió los destinos.
- El primer intento del probe falló porque leyó **antes** de que el input
  encolado se procesara (sample inicial a `Time()=9.46667`), no por fallo
  confirmado de las conexiones. Se corrigió el harness para **esperar la
  activación real** antes de empezar a medir el delay. El segundo intento
  pasó con `errors=[]`, salida de proceso 0 y limpieza de las cuatro
  entidades. Evidencia: `porting/logs/entity_io_5e2bb338e81b/result.json`.
  Este caso no equivale a la ejecución de las conexiones authored del
  checkpoint ni de un finale completo.

### Restauración del runtime aislado

- Runner: `porting/tools/run_entity_io_vscript_suite.py`; permite
  `--probes 0 1 2` o un subconjunto para repetir solo pruebas necesarias.
  En la pasada general `probe_0=0` y `probe_1=0`; el `probe_2` inicial
  falló por el timing descrito arriba. Después `--probes 2` devolvió
  `exit_code=0`, `success=true`, `restored=true`.
- Informes: `porting/logs/entity_vscript_runtime_a4a9eaa11b/report.json`
  y `porting/logs/entity_vscript_runtime_a9464d698e/report.json`.
  En ambos intentos se verificó el SHA256 de los binarios del runtime tras
  restaurarlos. En la última inspección no había `left4dead3.exe` activo.
- Las siete pruebas estáticas (NetProps, documentación VScript, outputs,
  mapas, EMS, persistencia y chat/contextos) se ejecutaron de nuevo: PASS.
  Ninguna sustituye pruebas de L4D2 retail o cliente remoto.

### Porcentaje acotado por criterios observables

Esta matriz **no pretende medir todas las entidades ni las 650 firmas**.
Se evalúan dieciséis hitos representativos previamente acotados al
subsistema, con el mismo peso solo para poder contar los hitos cubiertos:

| Área | Hitos cubiertos | Pendiente | Puntuación de esta matriz |
| --- | --- | --- | --- |
| Entidades | Arranque de dos mapas reales; `logic_branch` funcional | Paridad de clases especiales; transiciones completas | 2/4 |
| Entity I/O | Input directo/encolado; `OnTrue` diferido; activator/caller y consumo único | Cadenas authored de campañas/finales | 3/4 |
| VScript | Callback sintético; expiración/criterios; inventario del jugador | Mutaciones/EMS y chat multijugador integrales | 3/4 |
| NetProps | Tipos nativos probados; readbacks SendTable/DataMap; escritura restaurada | Replicación remota y límites/tablones anidados | 3/4 |
| **Total** | **11 hitos cubiertos** | **5 hitos pendientes** | **11/16 = 68,75 %** |

**68,75 % es cobertura de esta matriz de 16 hitos, no el porcentaje de
compatibilidad de todas las entidades/I/O/VScript/NetProps del port.**
La equivalencia total no tiene un denominador cerrado de conductas y por
ello todavía no puede calcularse con rigor. Para L4D2 integral se mantiene
como hipótesis de planificación el anterior **60 % / 40 %**, no como medida.

### Restricciones vigentes

Las verificaciones no cubren todavía todas las conexiones authored de las
62 VMF, las mutaciones EMS, el cambio de capítulo, un cliente remoto ni una
comparación automatizada del mismo escenario ejecutado en L4D2 retail.
El 60/40 integral que figura abajo **no** se incrementa por estos casos.

## Estimación para planificación, no medición de paridad

Por el volumen de código, registro y cobertura estática existentes, pero
considerando scripts, secuencias I/O, modos y comparaciones jugables aún
pendientes, se estima **60 % completado / 40 % pendiente** para el objetivo
integral de restauración L4D2. El rango de incertidumbre es amplio; esta
cifra no procede de una matriz cerrada de aceptación.

Para reducir la incertidumbre se necesita ejecutar, registrar y comparar:

1. Cadenas de I/O de mapas de campaña, finales y transiciones con activador,
   caller, variantes de tipo y retardos.
2. Scripts oficiales y EMS (incluidas mutaciones) con resultado de callback,
   eventos y persistencia al cambiar de capítulo.
3. Lecturas y escrituras de netprops representativos y la sincronización
   cliente-servidor, incluyendo clases especiales y propiedades anidadas.
4. Campañas completas y todas las modalidades, contrastando estados y
   resultados con un ejecutable L4D2 de referencia.

## Segunda ronda de integración: conexiones authored y decompilado Win32 (2026-11-30)

No se repitieron las 21 pruebas VScript/NetProps ni las diez pruebas I/O
de `logic_branch` que ya habían aprobado. Esta ronda añade pruebas **de
conexiones realmente presentes en los VMF** y dos correcciones de producción.
Los nuevos harnesses solo inyectan un input de mapa cuando se indica
expresamente; no fabrican eventos para afirmar funcionamiento de campaña.

### Corrección de `info_game_event_proxy` — comprobada en juego

En el L4D2 original de Windows, `CInfoGameEventProxy::InputGenerateGameEvent`
aparece como `FUN_102362a0` en
`C:\Users\GUSTAVO POLONIO\Downloads\l4d2 decomp\Steam_Win32_20261127\server.dll.txt`,
alrededor de la línea 420300. Construye un evento, escribe `userid` cuando
hay activador jugador, añade `subject=entindex()` y lo despacha **sin leer
`StartDisabled`**. En `game/server/world.cpp` el equivalente común de CS:GO
tampoco filtra esa entrada; sin embargo, el override exclusivo de L4D3,
`game/server/terror/GameEventProxy.cpp`, devolvía inmediatamente si el proxy
estaba deshabilitado. Se eliminó ese veto de **activación manual**, conservando
la comprobación de deshabilitado en `VisibilityThink` para la activación
automática.

Caso real reproducible: `c1m2_streets.vmf`, `store_doors` (VMF id 183080)
`OnOpen` → `store_alarm_relay.OnTrigger` →
`store_item_proxy.GenerateGameEvent` → `explain_store_item`.
El primer harness buscó otro `store_doors` (hay dos puertas homónimas, ids
111896 y 183080) y falló su aserción de conexión. Se corrigió **el harness**
para seleccionar la puerta cuyo output authored coincide, sin modificar motor.
Después, tras compilar servidor con el cambio de producción, se envió un
`Disable` real al proxy authored, se comprobó
`DataMap.m_disabled==true` y **solo se abrió la puerta original**. El juego
emitió un único `explain_store_item` con `userid=2` y `subject=180`, ambos
extraídos en runtime, manteniendo el proxy deshabilitado: **14/14 checks
PASS**, `errors=[]`.

- Código: `game/server/terror/GameEventProxy.cpp`.
- Prueba: `porting/tests/probe_authored_game_event_runtime.py`.
- Evidencia JSON: `porting/logs/authored_game_event_d6d4345ce3c9/result.json`.
- Build/link `server_terror.vcxproj` Release x64: EXIT 0,
  `TerrorNoDeploy=true`. Log:
  `porting/logs/entity_authored_game_event_server_release_20261130.log`.
- Runner: `porting/logs/entity_vscript_runtime_5876782381/report.json`,
  `success=true`, `restored=true`; no binarios en `../game` modificados.

### Corrección de base de `logic_game_event` — comprobada en mapa

El RTTI Win32 de L4D2 en
`...\Steam_Win32_20261127\CLASES_L4D2.txt` establece que
**`CLogicGameEvent` deriva directamente de `CLogicalEntity`**, que a su
vez es `CServerOnlyEntity`, no de `CPointEntity`. El port usaba esta última
clase con asignación de edict innecesaria. Se corrigieron herencia y
`DECLARE_CLASS` en `game/server/terror/LogicGameEvent.cpp`, preservando los
inputs y la recepción del evento en la misma clase.

Caso real: `c7m3_port.vmf`, VMF id 2928773
`relay_advance_finale_state.OnTrigger` ejecuta cuatro conexiones authored,
incluyendo `generator_started_event.FireEvent` (VMF id 3099450) y
`button_counter_{1,2,3}.Add` con retardos **0, 0,33 y 1 s**. El harness
disparó **solo el input `Trigger` del relay authored**, registró el callback
VScript de `generator_started` y observó exactamente una ejecución, sin
fabricar `FireGameEvent`. **6/6 PASS**, `errors=[]`.

- Código: `game/server/terror/LogicGameEvent.cpp`.
- Prueba: `porting/tests/probe_authored_finale_event_runtime.py`.
- Evidencia: `porting/logs/authored_finale_event_ebf346991f85/report.json`.
- Build/link servidor Release x64: EXIT 0, sin deployment; log:
  `porting/logs/entity_logic_game_event_server_release_20261130.log`.
- Runner: `porting/logs/entity_vscript_runtime_8224265baf/report.json`,
  `success=true`, `restored=true`.
- No se ha validado con esta prueba la victoria de campaña, el rescate,
  la transición de mapa ni el resultado de los tres contadores: sí su
  configuración authored, el evento y el callback.

### Pruebas de campañas/Versus que se incorporaron

1. `porting/tests/probe_authored_intro_runtime.py` en `c1m1_hotel`
   **8/8 PASS**. Se observaron sin inputs sintéticos `info_director`
   `OnGameplayStart` y `relay_intro_start` con las conexiones nativas:
   `intro_zombie_killer.Kill` a 10 segundos y `fx_intro.Kill` a 13,9;
   ambos quedaron ausentes al pasar `Time()=23.1667`.
   Evidencia `porting/logs/authored_intro_457236979a1b/report.json`,
   runner `porting/logs/entity_vscript_runtime_f18e1b2af7/report.json`.
2. `porting/tests/probe_authored_versus_runtime.py` en `c1m2_streets`
   Versus **4/4 PASS**. `info_gamemode.OnVersus` propio del mapa ejecutó
   `vs_template.ForceSpawn` y `checkpoint_kits.Kill`: se encontró
   `vs_spawnitems` y se confirmó ausencia de `checkpoint_kits`, **sin
   activar `OnVersus` artificialmente**. Evidencia en
   `porting/logs/authored_versus_*/report.json`, runner
   `porting/logs/entity_vscript_runtime_0aac2e1a0d/report.json`.
3. `porting/tests/probe_authored_scavenge_runtime.py` en `c1m4_atrium`
   **8/8 PASS**, sin inyectar eventos ni inputs. El VMF id 942455
   `info_gamemode` tiene `OnScavenge`→`relay_scavenge.Trigger` y tres
   conexiones `OnScavengePostIO`→`point_template.ForceSpawn`. El runtime
   confirmó que se eliminaron las entidades exclusivas de Coop
   `survivor_pos_coop_start` y `door_coop_atrium`, y que
   `scavenge_position1` fue instanciada. Evidencia:
   `porting/logs/authored_scavenge_41e221bf5a4b/report.json`; runner
   `porting/logs/entity_vscript_runtime_057b1409a7/report.json`
   (`success=true`, `restored=true`). No valida puntos, overtime, halftime
   ni ronda completa.

El runner `porting/tools/run_entity_io_vscript_suite.py` acepta `--probes`
para repetir únicamente pruebas nuevas, sin relanzar las anteriores ni
hacer builds sin cambios. Todos los informes mencionados antes terminaron
con `config_restored`/`restored` y SHA256 de las DLL del runtime verificados.

### Límites NetProps en runtime: 51/51 PASS

El nuevo `porting/tests/probe_netprops_boundaries_runtime.py` validó en
`c1m1_hotel` los límites de
`SendTable.terror_gamerules_data.m_flTeamRoundTime` y la forma abreviada:
ambas rutas notificaron `array`, tamaño **2**, elementos **2** y offsets
de índices consecutivos separados por **4 bytes**. Las lecturas de índices
válidos 0 y 1 coincidieron entre rutas.

Los índices **-1, 2 y 2147483647** fueron rechazados en las lecturas,
sin mutar una tabla de metadatos previamente inicializada. También pasaron
los casos de propiedad ausente, nombre vacío y entidad `null`, además de
las escrituras booleanas inválidas sobre un `logic_branch` temporal que
dejaron el valor original intacto. **No se escribieron propiedades de
reglas ni se comprobó replicación en un segundo cliente**.

Evidencias:
`porting/logs/netprops_boundaries_69c65e3b7ebc/report.json` y
`porting/logs/entity_vscript_runtime_853dee3058/report.json`.
Resultado: **51/51 comprobaciones, `errors=[]`, `success=true`,
`restored=true`**. No se alteró el resolver C++ porque las pruebas de
límites comparadas no demostraron un defecto de producción.

No hay datos de replicación con cliente remoto, `InterceptChat` de varios
jugadores, campañas completas, mutaciones EMS completas ni comparación
ejecutada lado a lado en el binario retail de L4D2.

**Cobertura:** los 11/16 hitos antiguos eran una matriz de pruebas sintéticas
y estados básicos. Las pruebas authored nuevas documentan progreso adicional,
pero no transforman automáticamente ese **68,75 %** en cobertura de todas las
entidades o métodos. No hay un denominador de equivalencia funcional total
para estimar con rigor un nuevo porcentaje del subsistema. Se conserva el
**60 % / 40 % integral provisional**, sin certificación de paridad.

## Ronda posterior: transición de checkpoints, EMS mutation1 y ciclo Scavenge

### Corrección C++ de activación de mutaciones (L4D2 Win32)

**Archivo:** `game/server/terror/Director/DirectorChallengeMode.cpp`, método
`CDirectorChallengeMode::ActivateScriptedMode`. El decompilado original
`C:\Users\GUSTAVO POLONIO\Downloads\l4d2 decomp\Steam_Win32_20261127\server.dll.txt`,
`FUN_10279af0`, establece `m_bScriptActive` después de solicitar
`ScriptMode_OnActivate`, aunque esa llamada no devuelva un resultado de
éxito. El port condicionaba el estado activo al resultado de esa ejecución.
Se eliminó esa dependencia y se preservó una garantía adicional de L4D3:
**si el callback destruye o sustituye el ámbito, no se reactiva el ámbito
anterior ni su sucesor por accidente**.

Build y link `game/server/server_terror.vcxproj`, configuración **Release
x64**, `TerrorNoDeploy=true`, `BuildProjectReferences=false`: **EXIT 0**;
evidencia `porting/logs/entity_mutation_activation_server_release_20261130.log`.
El cliente no cambió ni necesitó reconstrucción.

La prueba `porting/tests/probe_mutation_lifecycle_runtime.py` utiliza los
archivos **originales** `mutation1.nuc` y `scriptedmode.nuc` de los VPK de
L4D2 montados por `gameinfo.txt`; no supone que existan como archivos
sueltos en el runtime privado. Extrae sus bytes con comprobación de CRC.
En `c1m2_streets`, modo `mutation1`, **9/9 PASS**:

- Se observó la carga auténtica y las referencias a ámbitos
  `DirectorScript`, `ChallengeScript`, `g_ModeScript` y `g_MapScript`.
- `DirectorOptions` registró los valores originales
  `cm_NoSurvivorBots=1`, `cm_CommonLimit=0`, `cm_MaxSpecials=2`,
  `cm_SpecialRespawnInterval=60`. `SessionOptions` reflejó sus reglas.
- Se comprobaron las firmas en el scope de los callbacks `Update` y
  `OnGameEvent_round_start_post_nav`; esto **no equivale** a verificar por
  separado la ejecución del callback de round-start.
- Un infectado común de prueba **vivo**, con 50 de salud, se creó en la
  sesión y el `Update()` **original**, sin invocación manual, lo eliminó:
  `Time=9.6` → `Time=10.5333` y conteo común 1 → 0.
- `changelevel c1m3_mall` se utilizó como estímulo **directo de motor**
  únicamente para comprobar **recreación del ámbito de mutación** tras
  el cambio; no se presenta como una transición authored de campaña.
  La nueva sesión conservó `mutation1` y sus alias de scope.

Evidencia:
`porting/logs/mutation_lifecycle_cbfe3f3ad824/report.json` y runner
`porting/logs/entity_vscript_runtime_1e2229de11/report.json`:
`exit_code=0`, `errors=[]`, `success=true`, `config_restored=true`,
`restored=true` con SHA256 de ambas DLL del runtime. El script retail no
expone marcas separadas de `ScriptMode_OnActivate` ni
`ScriptMode_OnShutdown`; esos callbacks individuales permanecen fuera de
la cobertura de esta prueba.

### Scavenge C1M4: expiración real y halftime

**Archivo nuevo:** `porting/tests/probe_scavenge_full_round_runtime.py`,
runner `--probes 11`. Se configuró el reloj de primera mitad a 20 s,
sin crear eventos ni alterar el mapa. En `c1m4_atrium` la ronda **ya había
comenzado** en `Time=8.2` cuando el netconsole de la sesión estuvo listo en
`Time=8.5`. El primer intento asumía erróneamente que el listener se
instalaría antes del comienzo; **falló por el harness** (no por una
regresión nativa demostrada), aunque observó halftime y `round_end`.
Se corrigió el test para registrar `started_before_listener=true`,
reconocer las conexiones authored ya procesadas, y **no afirmar**
haber recibido `scavenge_round_start` retroactivamente.

Segundo intento: **7/7 PASS**, sin inyección de inputs ni eventos:
`m_flRoundStartTime=8.2`, brush authored `brush_scavenge_boundary`
eliminado, expiración real `Time=28.2` con tiempo restante 0,
`m_flRoundEndTime=28.2`, eventos observados
`scavenge_round_halftime` y `round_end`, ambos en `Time=28.2`.
Evidencia `porting/logs/scavenge_full_round_5954c39d094a/report.json`
y `porting/logs/entity_vscript_runtime_f45a4dcfe8/report.json`,
`success=true`, `restored=true`, sin errores. **Esto no prueba** todavía
la entrega de garrafas, puntuación, overtime, segunda mitad o ganador.
La ruta de producción auténtica de entrega está en
`game/server/terror/terror_finale_entities.cpp`,
`CPropUseTarget::UseThink`: consume un `CGasCan`, envía
`gascan_pour_completed`, dispara `OnUseFinished` y después otorga score
mediante el Director; el debug `scavenge_increment_score` **no sirve**
como sustituto de esa prueba.

### Scavenge C1M4: vertido físico original, score y bonificación 14/14 PASS

`porting/tests/probe_scavenge_pour_runtime.py` (`--probes 12`) amplía la
cobertura a la interacción **real** con el punto de entrega authored
`pour_target` (`point_prop_use_target`, VMF id 690616, posición
`-4826,-3555,70`) y el `info_director` original (`@director`).
El harness confirmó que existían los spawners del modo, pero no pudo
resolver un `weapon_gascan` vivo vinculado al primer grupo en el momento
de la consulta; por ello usó, y dejó registrado como tal,
`pickup_path="GiveItem_fallback"`. **No se atribuye a esta prueba
la recogida natural de una garrafa del mapa**.

Con el jugador real `userid=2`, la garrafa equipada y el actor situado
frente a `pour_target` a ~43,4 unidades, se mantuvo el input de jugador
`+use` (máscara de botones 32). El evento de juego **no sintético**
`gascan_pour_completed` se observó a `Time=22.3`, seguido de la puntuación:

- `m_iScavengeTeamScore[0]`: **0 → 1** (equipo oponente 0).
- `m_flAccumulatedTime`: **180 → 200 s** (+20, bonus nativo de punto).
- `branch_gascan_used`: `false → true` mediante salida authored
  `OnTeamScored`; entidad de garrafa consumida y jugador dejó de portarla.
- No se emitió `FireGameEvent` artificial ni se usó
  `scavenge_increment_score` o mutación directa de NetProps de reglas.

Resultado: **14/14 PASS**, `errors=[]`, `success=true`, `exit_code=0`,
`config_restored=true`, runner `restored=true`, ambas DLL verificadas
SHA256 y ningún proceso ajeno tocado. Evidencias:
`porting/logs/scavenge_pour_2907bffed6e1/report.json` y
`porting/logs/entity_vscript_runtime_0c39f75a9b/report.json`.
Se conserva aún pendiente el circuito de *pickup del spawner authored*,
overtime con una garrafa en manos, segunda mitad y resultado final real.

### Scavenge C1M4: overtime real y cancelacion por vertido 18/18 PASS

La extension `porting/tests/probe_scavenge_pour_runtime.py --wait-overtime`
ejecuto el modo Scavenge real en `c1m4_atrium`, con un tiempo inicial
controlado de **45 s**. La ronda empezo en `Time()=8.2`; se observo el
evento nativo `begin_scavenge_overtime` en **Time()=53.2**, mientras el
superviviente retenia una garrafa. Con el input fisico `+use` sobre el
`pour_target` authored se produjo `gascan_pour_completed` con
`userid=2` en **Time()=57.0**, sin evento sintetico ni inyeccion de
puntuacion. La puntuacion del equipo cambio **0 -> 1**, el tiempo
acumulado **45 -> 68.8 s**, y `branch_gascan_used` cambio
**false -> true** por la conexion original `OnTeamScored`. La garrafa
fue consumida y la ronda continuo activa (`m_flRoundEndTime=0`):
`overtime_cancelled_by_score_time=true`.

El escenario suprimio la poblacion procedimental mediante `director_stop`
para aislar la interaccion y conservar el ciclo del modo. La adquisicion
se registro expresamente como `pickup_path="GiveItem_fallback"`:
**todavia no demuestra recogida desde `weapon_scavenge_item_spawn`**.
El VMF define `info_director.OnScavengeOvertimeStart` hacia
`relay_scvng_overtime_start.Trigger`, pero la entidad destino no aparece
ni en el VMF examinado ni en el runtime. El harness comprueba la conexion
authored y registra la ausencia por separado; no inventa un relay y exige
el evento overtime genuino.

Resultado: **18/18 checks PASS**, `errors=[]`, `exit_code=0`,
`config_restored=true`, `score_injected=false`, `synthetic_event=false`.
Evidencia `porting/logs/scavenge_pour_overtime_62525b69f103/report.json`.
Runner `porting/logs/entity_vscript_runtime_94e92a2846/report.json`:
`probe_14=0`, `success=true`, `restored=true` con restauracion de DLL
privadas verificada por SHA256. No se toco `../game`. Este resultado
no prueba aun overtime sin garrafa, segunda mitad ni resultado final.

### Checkpoint y cambio authored: transición observada, intermitencia pendiente

**Archivo nuevo:** `porting/tests/probe_checkpoint_transition_runtime.py`,
runner `--probes 9`. En `c1m1_hotel` el VMF id 2654373,
`info_changelevel` con `targetname=c1m1_c1m2_changelevel`, apunta a
`c1m2_streets` y existe `checkpoint_entrance` id 2653671.
Se intentó una transición real a través de la entidad authored y el
cierre de su puerta, sin emitir `map_transition` artificialmente.

El primer intento falló al consultar al host antes de que apareciera y al
utilizar dos sentencias separadas por `;` en el netconsole. Tras corregirlo,
en dos ejecuciones el warp parecía enviar al jugador a un punto erróneo
(`-3279,2482,4037`) y el chequeo de salida permanecía falso. La causa
identificada en el VMF fue **el intro cinematográfico authored de C1M1**:
las posiciones quedan controladas hasta que `relay_intro_finished` emite
`ReleaseSurvivorPositions` y `FinishIntro` aproximadamente a los 15 s.
Warp y `SetOrigin` se habían ejecutado durante el intro; eran precondiciones
incorrectas del harness, no un defecto NAV demostrado. Evidencia previa:
`porting/logs/checkpoint_transition_45fada0894fb/report.json`,
`porting/logs/entity_vscript_runtime_4280303f4f/report.json`:
`probe_9=1`, `restored=true`.

Se añadió espera explícita hasta `Time >= 25` para el final del intro.
En `porting/logs/checkpoint_transition_2fc440b87e45/report.json`
el comando `Director.WarpAllSurvivorsToCheckpoint()` ya situó al host en
el **checkpoint real** `(2029.69,4603.40,1184.03)` y
`Director.IsAnySurvivorInExitCheckpoint()==true`. Después de cerrar
la puerta y emitir **únicamente** el input authored `info_changelevel`
`ChangeLevel`, apareció `CP_AUTHORED_MAP_TRANSITION` en el log del
callback VScript original, el motor emitió `Host_Changelevel` y cargó
**`c1m2_streets`** en modo Coop. También se comprobó la eliminación del
ámbito anterior (`cpSeen` ausente en la nueva VM). El harness leyó la
identidad del jugador antes de que terminara de reaparecer en el nuevo
mapa; ese check devolvió falso en la carga y el **probe no aprobó**.

Se añadió espera de hasta 45 s por la nueva aparición del jugador, pero
en la siguiente ejecución el input authored **no realizó la transición**
aun con `IsAnySurvivorInExitCheckpoint()==true`, por lo que no se pudo
repetir de manera determinista el resultado. Evidencia:
`porting/logs/checkpoint_transition_82b9aaad777f/report.json` y
runner `porting/logs/entity_vscript_runtime_dda68ea3b1/report.json`;
`probe_9=1`, `restored=true`, ninguna DLL jugable modificada.
El estado correcto es: **transición real observada una vez, prueba de
aceptación NO ESTABLE**, con posible condición de puerta/activación
pendiente de aislar. No se alteró `InfoChangelevel`, `Director` ni el
motor sin evidencia suficiente de la discrepancia con L4D2 original.

**Nueva repetición diagnóstica (01/12/2026):** se añadieron muestras
de campos DataMap y del area NAV en
`porting/tests/probe_checkpoint_transition_runtime.py`, sin cambiar
`game/server/triggers.cpp`. En
`porting/logs/checkpoint_transition_e6bd8a49d17f/report.json`
se obtuvo **8/8 PASS**: el motor cambio realmente de `c1m1_hotel`
a `c1m2_streets`, reaparecio el superviviente y el scope previo
desaparecio. La puerta authored estaba abierta antes de `Close`
(`m_eDoorState=2`; `m_bCheckpointDoorOpen=1`); tras el cierre
se observo `m_bChanging=1` **antes** de enviar el input explicito
`ChangeLevel`. El mapa pudo cambiar durante las lecturas diagnósticas
posteriores; esas consultas no disponibles no son fallos de transicion.
Runner `porting/logs/entity_vscript_runtime_4013c8e1db/report.json`:
`probe_9=0`, `success=true`, `restored=true`, backups SHA256 intactos.
El harness se ajusto posteriormente para **omitir** el input manual
si el cierre de puerta ya inicio el cambio. Se ejecuto entonces una
**segunda prueba 8/8 PASS** en
`porting/logs/checkpoint_transition_fd5f60b0ec23/report.json`,
runner `porting/logs/entity_vscript_runtime_bcd74d4398/report.json`.
En esta repeticion `changelevel_input_sent=false`: solo se
cerro la puerta authored. Al primer muestreo inmediato
`m_bChanging=0`; unos instantes despues paso a **1**,
`m_bCheckpointDoorOpen=0`, el motor emitio `map_transition`
y cargo realmente `c1m2_streets`; host volvio a aparecer y el
scope viejo desaparecio. El campo diagnostico `trigger_path`
quedo `unresolved` porque la transicion ocurrio entre muestras,
pero el registro prueba que **no hubo input manual**.
Resultado del runner `restored=true` con SHA256 validado.
Estas dos ejecuciones reducen la incertidumbre de la ruta natural
de cierre de puerta; **no** certifican paso normal del jugador por
todo el capitulo ni todos los casos de puertas, bots y NAV.

### Cobertura y trabajo abierto

La matriz histórica de 16 hitos mantiene su significado original:
**11/16 = 68,75 % de esa matriz**, no equivalencia global del subsistema.
Las nuevas pruebas originales demuestran comportamientos específicos fuera
de esa matriz, pero no existe denominador de las 62 VMF, todos los métodos
de VScript ni todos los tipos de NetProps que permita obtener un porcentaje
global riguroso. El avance integral L4D2 se sigue **estimando
provisionalmente 60 % / 40 %**, sin validación cuantitativa ni certificación.

Persisten como objetivos: restauración y prueba de checkpoint/landmark y
finales completos, gascan físico → pour → scoring → overtime → halftime
→ resultado final; callbacks EMS de activación/apagado y persistencia
real de tablas; `SetInvTable` (solo implementarlo si es contrato nativo
demostrable); pruebas con dos clientes autenticados de `InterceptChat` y
replicación efectiva de NetProps. Las nuevas pruebas usan un solo host
listen-server, **no equivalen a un test de replicación remota**.

### VScript AddThinkToEnt: cancelar con null, reentrancia y limpieza 12/12 PASS

**Código corregido:** `game/server/vscript_server.cpp`, bajo `TERROR`.
El contrato de `AddThinkToEnt(entidad, nombre)` incluye la cancelación
`AddThinkToEnt(entidad, null)`. Antes, la función nativa aceptaba
`const char *` como segundo parámetro; el marshaller Squirrel rechazaba
`null` con `parameter 2 has an invalid type 'null'; expected 'string'`
**antes** de llegar a la rama C++ de cancelación. Una prueba real registró
que el número de callbacks continuaba aumentando después del intento.

La primera corrección probada con segundo argumento `ScriptVariant_t`
resultó incompatible con el marshaller usado por esta rama: incluso la
cadena ordinaria dejó de llegar como `FIELD_CSTRING`; **se descartó** esa
ruta. La versión final utiliza dos funciones nativas **tipadas**
`__TerrorAddThinkToEntNamed(entidad, cadena)` y
`__TerrorStopThinkForEnt(entidad)`, más un wrapper Squirrel registrado en
la VM durante el inicio de `VScriptServerInit`:
`AddThinkToEnt(entidad, nombre_o_null)`. El wrapper discrimina `null`
antes de llamar a cualquiera de las entradas nativas, sin alterar la
familia de API ajena a `TERROR`.

**Prueba nueva** `porting/tests/probe_vscript_think_lifecycle_runtime.py`,
runner `--probes 13` en mapa original `c1m2_streets`, `Coop`:

- Creación de `logic_script`, `ValidateScriptScope()` y `self` del ámbito
  original; `AddThinkToEnt` programa callback con intervalo retornado 0,1.
- Cinco timestamps sucesivos: **9,46667, 9,56667, 9,66667, 9,76667,
  9,86667**, sin invocar manualmente `ProbeTick`.
- Cancelación mediante `AddThinkToEnt(thEnt, null)`:
  **8 ejecuciones antes, 8 después** de esperar más de 1 segundo.
- Una entidad `info_target` llama a `self.Kill()` desde su callback;
  no se registra ninguna segunda invocación tras la destrucción.
- Reanudación de otro think y cambio real de mapa, mediante el motor,
  a `c1m3_mall`; se verifica eliminación de la antigua entidad y del
  ámbito root `thScope`, `thTimes` y un marcador con nonce del mapa viejo.

Resultado **12/12 checks PASS**, `errors=[]`, `success=true`, proceso
de juego terminó `exit_code=0`, `config_restored=true` y el runner verificó
`restored=true` con SHA256 de `client.dll`/`server.dll` originales del
runtime. Evidencia:
`porting/logs/vscript_think_lifecycle_02008538f994/report.json` y
`porting/logs/entity_vscript_runtime_60a7ec9b2c/report.json`.
Build/link `server_terror.vcxproj` **Release x64** PASS sin deployment:
`porting/logs/entity_vscript_think_wrapper_server_release_20261130.log`.
El cliente no tuvo cambios ni requería nuevo build.

**Defecto detectado al cerrar la ronda anterior (corregido el 01/12/2026,
como se documenta en la siguiente sección):** el mismo harness
identificó que `Convars.SetValue("sv_script_think_interval", 0.5)` no
admite ese valor mediante el binding actual de `CTerrorScriptConvars`
(`Convars.SetValue: unsupported type`), mientras que una lectura con
`Convars.GetFloat` devuelve correctamente 0,1. El comando directo
`sv_script_think_interval 0.5` también fue rechazado por el parser del
netconsole del cliente local, no por el servidor. Se separaron ambos
problemas del test de programación/cancelación para evitar falsos FAIL;
**el test de Think no afirma haber cambiado ese ConVar**. En aquel
momento faltaba contrastar el contrato original antes de cambiar
producción. La regresión independiente de Convars aparece a continuación.

### Convars.SetValue: tipos escalares nativos y restauracion 31/31 PASS (01/12/2026)

**Correccion nueva en produccion:** `game/server/vscript_server.cpp`,
exclusivamente `CTerrorScriptConvars::SetValue` bajo `TERROR`.
La ruta original Win32 `FUN_10220bb0` despacha
`bool`/`integer`/`float`/`string` y retorna `void`.
El adaptador Squirrel de esta rama no transforma `FIELD_VARIANT`
en `TranslateCall`; se utiliza `HSCRIPT` y una tabla temporal de VM
para recuperar el tipo real mediante `GetValue`. Se liberan los valores
de VM y los tipos no compatibles no escriben la ConVar. No se cambio
el wrapper de `AddThinkToEnt`.

`porting/tests/probe_convars_setvalue_runtime.py` (indice **15**)
paso **31/31 checks**, con `errors=[]`, `exit_code=0`,
`config_restored=true`, y `success=true`:
`sv_script_think_interval` fue escrito con `float 0.5`,
`integer 2`, `bool true/false`, y cadena `"0.375"`, con
`GetFloat`/ `GetStr` verificando cada valor. El retorno fue `null`
de Squirrel; nombres inexistentes no crearon ConVars y los getters
devolvieron `null`. Argumentos `null`, tabla, array, vector y
closure fueron rechazados sin alterar `0.375`; se restauro el valor
original **`0.1`**, confirmado tambien en cleanup.
La prueba adicional con un handle de jugador se marco
**no ejecutada** porque el host no estaba disponible en esa VM:
no equivale a una asercion positiva.

La primera tentativa condicionaba incorrectamente un contrato global de
servidor a la presencia inmediata de `GetListenServerHost`; la sesion
no llego al test y el proceso salio con codigo 100. Se corrigio solo
el criterio de espera, sin atribuirlo a un bug de `SetValue`.
Evidencia validada:
`porting/logs/convars_setvalue_420b555d6a12/report.json`;
runner `porting/logs/entity_vscript_runtime_46d805b887/report.json`
con `probe_15=0`, `restored=true` y SHA256 intactos.
Build servidor Release x64 sin deploy **EXIT 0**:
`porting/logs/entity_convars_scalar_server_release_20261201.log`.
El cliente no requirio cambios.

### Scavenge: spawn authored y recogida del mismo bidon 8/8 PASS (01/12/2026)

**Prueba nueva:** `porting/tests/probe_scavenge_spawn_pickup_runtime.py`,
indice **16**, mapa `c1m4_atrium` en Scavenge. El VMF original contiene
35 spawners `weapon_scavenge_item_spawn`; se selecciono concretamente
el **VMF id 943139** (nombre `scavenge_gascans_spawn`, posicion
`-6148,-3401,291.469`), correspondiente al **entindex 140** real.
Este grupo no define un `OnItemPickedUp` authored, por lo que el
test ya no exige ese output ausente ni confunde el grupo con
`gascans_scavenge`, cuyos outputs son diferentes.

Antes del input no habia `weapon_gascan` viva en el escenario. El
input **`SpawnItem` en el spawner authored** creo la entidad fisica
`weapon_gascan` **entindex 137** junto a su origen. Se comprobaron
los handles `DataMap.m_hSpawnedItem` **140 -> 137** y
`DataMap.m_hScavengeItemSpawner` **137 -> 140**. El jugador local
se situo cerca, miro al bidon y empleo **`+use`**; el **mismo
handle/entindex 137** paso a propietario jugador **entindex 1** y
se convirtio en arma activa (tambien **137**). No hubo `GiveItem`,
`scavenge_increment_score`, escritura de score ni evento artificial.
Esta prueba **si acredita la recogida real** de ese bidon concreto;
no acredita aun el vertido de *ese mismo handle* ni un round completo.

Resultado **8/8 PASS**, `errors=[]`, `success=true`,
`exit_code=0`, `config_restored=true`.
Evidencia `porting/logs/scavenge_spawn_pickup_4166d0d137a3/report.json`;
runner `porting/logs/entity_vscript_runtime_5a05fb2d28/report.json`:
`probe_16=0`, `restored=true` y SHA256 intactos.
Un intento inicial falló por exigir el nombre y output de otro grupo de
spawners; otro salio antes de llegar a la enumeracion. Ambos son
distintos de este resultado comprobado; no se corrigio produccion
basandose en supuestos del harness.

### Scavenge: un solo bidon authored, pickup → pour → score 20/20 PASS

El nuevo `--authored-pickup` de
`porting/tests/probe_scavenge_pour_runtime.py` (runner **17**)
une los dos circuitos anteriormente comprobados por separado.
Se identifica el **spawner VMF id 943139**, `scavenge_gascans_spawn`,
script entindex **140**. El input original `SpawnItem` crea una
`weapon_gascan` real **entindex 137**, con enlace directo e inverso al
spawner. El usuario la recoge mediante `+use`, verifica
`spHost.GetActiveWeapon()==spCan` y propiedad del mismo jugador,
se desplaza al `point_prop_use_target` authored `pour_target` y
completa el vertido real con `+use`.

`gascan_pour_completed` llega con `userid=2` en **Time=24.5**,
la puntuacion cambia **0 → 1**, el reloj acumulado **180 → 200 s**
y el output `OnTeamScored` actualiza `branch_gascan_used` a
`true`. La **misma entidad 137** queda consumida. En esta ruta,
`giveitem_used=false`, `synthetic_event=false`,
`score_injected=false`; no se usa `PickupObject` ni fallback
`GiveItem`. Es un escenario preparado enviando el input nativo
`SpawnItem` a un spawner original, **no** prueba que el Director
active por sí solo ese grupo en la ronda normal.

**20/20 PASS**, `errors=[]`, `config_restored=true`,
`exit_code=0`. Evidencia
`porting/logs/scavenge_authored_pickup_pour_bff919644218/report.json`.
Runner `porting/logs/entity_vscript_runtime_e3156e5d0e/report.json`:
`probe_17=0`, `success=true`, `restored=true`,
backups de `client.dll`/`server.dll` restituidos por SHA256.
La ruta por defecto sin el flag conserva el comportamiento existente.

### Scavenge: mismo bidon authored, overtime → pour → cancelacion 23/23 PASS

La nueva combinación `--authored-pickup --wait-overtime` sobre el
**mismo** `probe_scavenge_pour_runtime.py` (runner **18**) comprobo
la secuencia completa desde el spawner VMF id **943139**: input
original `SpawnItem` → `weapon_gascan` real **entindex 137** con
handles asociados al spawner 140 → adquisicion fisica del **mismo
objeto** mediante `+use` → conservacion hasta overtime →
vertido por `+use` en `pour_target` → consumo del objeto →
puntuacion y bonificacion genuinas del Director.

El motor emitio `begin_scavenge_overtime` a **Time=53.2** y
`gascan_pour_completed`, `userid=2`, a **Time=57.0667**.
Score **0→1**; reloj **45→68.8667 s**;
`branch_gascan_used` cambio **false→true** por `OnTeamScored`.
El final de ronda permanecio desactivado
(`m_flRoundEndTime=0`) tras aumentar el tiempo, acreditando
`overtime_cancelled_by_score_time=true`. Se comprobo el
consumo de la entidad física **137**, no de un nuevo `GiveItem`.
`giveitem_used=false`, `synthetic_event=false`,
`score_injected=false`. La preparacion **si** envia el input
original `SpawnItem` a una entidad authored y posiciona al
jugador para interaccion; no equivale a progreso natural sin ayuda.

Dos intentos anteriores con el mismo origen fisico fallaron porque
el bidon paso de propiedad del jugador a no tener propietario
antes del overtime: a `Time=30.1667` el handle continuaba valido,
pero el arma activa era `weapon_pistol`. No hubo evidencia
de que este comportamiento fuera un defecto de produccion:
se estaba aislando tarde la poblacion que interfiere en el
experimento. Se movio `director_stop` al comienzo del escenario
**antes del pickup**, conservando el reloj nativo de Scavenge.
No se inyecto ni reposiciono una nueva garrafa. Con esa preparacion
el escenario termino **23/23 PASS**, `errors=[]`,
`config_restored=true`, `exit_code=0`:
`porting/logs/scavenge_authored_pickup_pour_428027310229/report.json`.
Runner `porting/logs/entity_vscript_runtime_58fd19f9a1/report.json`:
`probe_18=0`, `success=true`, `restored=true`,
SHA256 de DLL de runtime privado verificados.

Sigue sin validarse el *spawn procedimental autonomo* del Director
en cada grupo, el overtime sin bidon, halftime y la resolucion
completa de ambas mitades y del ganador. Estos 23 checks son
un escenario acotado, no un porcentaje global de paridad.

## Continuación del 1 de diciembre de 2026

- Survival individual usa la muerte del anfitrión offline como condición de
  fin. La ruta normal de Survival congela el reloj, guarda el tiempo de los
  participantes y programa el reinicio. La condición de derrota colectiva
  sigue aplicándose a las sesiones en red.
- Cliente y servidor Release x64 enlazaron con `TerrorNoDeploy=true`.
  La prueba con sesión offline real en `c1m4_atrium` aplicó daño solamente
  al anfitrión. Tras su muerte, los tres bots 2, 4 y 5 seguían vivos. El reloj
  pasó de 9,8 a 17,0667 s y el récord personal y de equipo quedó en
  7,26667 s tras el reinicio. Se verificaron los hashes de restauración del
  cliente y servidor privados. Evidencia en
  `porting/logs/parity_restoration_survival_solo_verified_survival.json`
  y su archivo `.log`. La prueba local no verifica persistencia en Nakama.
- En la comparación anterior de Atrium, el port publicaba objetivo 17
  y retail objetivo 16. El VMF contiene un spawner de campaña
  `gascans_scavenge` y un output del relay competitivo que lo elimina
  con 0,5 s de demora. El port vuelve a contar los spawners no agrupados
  al abrir el juego competitivo y procesa los outputs sin demora del
  `PreRoundActivate` antes de enumerar los spawners en el reinicio.
  El probe comparativo acepta que el número restante baje si hubo un
  vertido genuino antes del vertido que mide.
