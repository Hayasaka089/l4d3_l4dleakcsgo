## Iluminación predeterminada de Terror - 2026-11-19

- VRAD de Terror usa Lambert y visibilidad por rayos, integra ocho muestras por
  superficie emisiva y hornea el sol como un disco. `-legacyLighting` permite
  reproducir el modelo anterior para comparaciones.
- VRAD Release x64 instalado con hash verificado. El horneado de referencia
  reprodujo los lightmaps anteriores y dos horneados predeterminados dieron el
  mismo resultado. La prueba del emisor transmitió 49,6 % de la iluminación
  al cubrirlo parcialmente. Los 18 tests de la cola de mapas pasaron.
- La copia de `destruction_district` compiló LDR y HDR con geometría,
  visibilidad y archivos empaquetados íntegros. Está en
  `porting/logs/default_lighting_game_map/`. Comparación visual en partida pendiente.

## VMT originales de Valve - 2026-11-18

- Auditados 8.304 VMT analizables de la instalación L4D2 (2.358 LightmappedGeneric), respetando update/DLC/base. Copiados 91 overrides VMT a ../game/left4dead3/materials: detalle suave en 82, normales comunes en 2 de ellos, rugosidad leve en 9 metales corrugados. Todos los valores originales se conservan.
- Sin copiar/modificar VTF; comprobados 2.050 VTF existentes, 6 VMT locales conservados, dependencias de textura presentes y procedencia/hashes/backups registrados. Sin POM/altura inferida, sin modificación de SSBump, condiciones/proxies o franjas.
- Informe, comparación de parámetros y previsualización de textura (no render del juego): porting/material_audit/README.md. Sin compilación, despliegue de DLL ni prueba visual en partida en este paso.

## LightmappedGeneric surface controls - 2026-11-18

- Optional TERROR parameters for normal strength/RNM, detail contrast/distance fade, cubemap roughness/Fresnel-Schlick and explicitly declared bump-alpha height (offset/POM). Original shader name, texture assets, lightmaps and legacy defaults preserved.
- Production HLSL: 49 representative SM3/SM2b/SM2 permutations compiled. Two modified C++ units compiled Release x64; no full link/deploy or in-game visual/performance verification.
- Separate additive flashlight pass remains legacy; GGX and micro-occlusion are not implemented. Details, limits and opt-in examples: porting/LIGHTMAPPED_SURFACE_MODERNIZATION.md.

## Ampliacion de capacidad de mapas — 2026-11-02

- TERROR: brushsides 65536 -> 262144 con cbrush_t::firstbrushside de 32 bits; worldlights 16384 -> 32768 con contador int para evitar overflow. BSP v21/v10 conservados.
- VBSP comparte listas identicas de hojas de props estaticos y rechaza overflow antes de convertir a unsigned short; no aumenta handles ni cambia visibilidad/colision.
- Prueba C++ de funciones/layout de produccion PASS con/sin TERROR; seis unidades del motor compiladas aisladamente PASS. Motor completo bloqueado por render_pch.pch ocupado (MSB6003); sin link/despliegue/launch verificados.
- Detalles y limites restantes: porting/EXPANDED_MAP_CAPACITY.md. No fusion de La Parroquia, streaming ni garantia de FPS.

# Estado de migracion — 2026-10-23

## Subtitulos: conservar tamano original — 2026-11-02

- Restaurado basemodui_scheme para captions de partida. Cambio anterior a
  esquema HUD hacia los textos mayores. Handles AA usan misma familia y
  altura real en pixeles de la fuente previa; no se modifica posicion/layout.
  Pesos normal500/bold700 e italic por variante. Suavizado FONTFLAG_ANTIALIAS.
- Compilacion/link Release x64 PASS; client.dll instalado y hashes iguales.
  Validacion visual pendiente. Correccion independiente del overlay de intros.


## FOV de TerrorClientMode — 2026-11-02

- fov_desired registrado en TerrorClientMode: 90, archive/userinfo,75..120
  como client.so original. GameRules ya propaga userinfo a DefaultFOV;
  se conserva ownership de zoom, interpolacion y camaras.
- GetViewModelFOV usa survivor51 (archive), boomer/hunter/smoker/tank50.
  Spitter/Charger/Jockey heredan survivor; espectador in-eye usa target.
  Rango seguro de viewmodel1..179; sin cambio de layouts/clases de jugador.
- cl_viewmodelsclonedasworld registrado1 como compatibilidad. No se encontro
  consumidor recuperado en decompilacion, por lo que no se inventa efecto.
- Compilacion/link x64 PASS; probe de metodo de produccion valida todas las
  clases, target in-eye/observer y jugador ausente PASS. Sin prueba visual.


## Salto Valve a L4D2 — 2026-11-02

- X ya no depende de la visibilidad/expiracion del aviso. Un nuevo press
  salta en cualquier pelicula; la tecla mantenida al cambiar de video se
  ignora hasta soltarla. Espacio muestra aviso y otro press visible salta.
- Pump false sale inmediatamente de Play: no consume el skip para luego
  entrar en la espera de audio de EOF.
- Probe de helpers de produccion PASS: transicion con X mantenida,
  soltar/repetir en segundo video, prompt expirado y doble Espacio.
  Compilacion/link Release x64 PASS; engine.dll desplegado y hashes iguales.
  Sin prueba visual en juego en esta sesion.


## Autocompletado de give — 2026-11-02

- give vuelve a registrar callback de completion bajo TERROR. Reutiliza tabla
  de armas, factories registradas, scripts adicionales y store de melee.
  Sugerencias ordenadas, sin duplicados, prefijo case-insensitive, 64 max.
  Incluye ammo_pack, health/ammo y forma weapon_ cuando se escribe ese prefijo.
- Compilacion/link Release x64 PASS; probe extrae funciones de produccion y
  valida ammo_pack, prefijos/case, scripts/melee, duplicados/orden/limite PASS.
  server.dll instalado en game/left4dead3/bin/x64 y staging, hashes iguales.
  Backup en game/deployment_backup/give-completion-*. Sin prueba visual de UI.

## HUD de muerte y cierre de trabajo de intros — 2026-11-02

- Retratos local/companeros: tinte RGBA 255,0,0,200 muerto, blanco vivo,
  recuperado de client.so FUN_00856e00 (packed 0xc80000ff). HealthPanel no
  dibuja vida permanente/temporal del superviviente muerto aunque reciba
  give health. Se mantiene el comportamiento nativo de GiveNamedItem
  FUN_0099b9c0 (health antes de comprobar vida; no es respawn).
- Prueba de SetHealth de produccion: 15 secuencias muerto/give health/respawn
  e incap PASS. Compilacion/link y despliegue client.dll x64 PASS.
- Intros se llaman tras SetMode y antes de DrawStartupGraphic. Render directo
  del material evita depender de VGUI todavia sin inicializar. Conversion RGBA
  al formato real de textura corrige rojo/azul (BGRA en DX9).
- BIK mezcla front/center/LFE/rear. Audio nativo completo comparado con amix
  de FFmpeg: 16715520 samples, diferencia max1 PCM. 42 tokens de captions
  espanoles originales disponibles. Overlay usa el recurso existente
  L4D360UI_Installer_SkipIntroduction con [X], no traduccion fija espanola.
- Espacio muestra aviso, X salta; 3s visible +0.75s fade. Prueba de edges,
  pulsaciones mantenidas, expiracion y alfa PASS. Se eliminaron los seis
  headers de movie nuevos: codigo integrado en sys_mainwind.cpp y
  vgui_movie_display.cpp. Ruta temprana de intros limitada a Windows64 TERROR.
- engine.dll compilado/enlazado/desplegado junto con client.dll. Prueba visual
  no realizada: herramienta de control no autorizada para la app left4dead3.


## Formatos de video FFmpeg — 2026-11-02

- Eliminada restriccion BIK en deteccion del servicio: se sondea contenido y
  decoder disponible. MP4/MKV/WebM/AVI y otros formatos locales del FFmpeg
  instalado son aceptados; archivos sin video o corruptos son rechazados.
- Enumeracion de sufijos de demuxers cargados (269 en esta build), sin lista
  fija de formatos permitidos. Alias BIK conservado: demuxer bink no publica
  extensions. El identificador BINK se conserva solo por compatibilidad ABI.
- Decoder recibe todas las salidas antes de enviar el siguiente paquete y
  drena fotogramas diferidos al EOF. Seek/loop limpian ese estado; fin real
  sustituye estimacion por numero de frames. Se usa PTS del frame para tiempo.
  Audio del mundo e intros tambien drenan el codec al final de entrada.
- Compilacion aislada Release x64 cliente/motor PASS. Harness extrae ctor,
  deteccion y DecodeNextFrame de produccion: MP4 H264, WebM VP9, MKV H264,
  archivo .dat renombrado: 24 frames exactos, EOF/PTS y dos loops PASS.
  BIK Valve: 303 frames y dos loops PASS. Rechazo audio-only/corrupto PASS.
  Conversion RGBA/PCM AAC/Opus de los tres contenedores PASS.
- Sin link ni despliegue de DLL y sin prueba visual en juego para esta entrega.


## Videos de inicio y vgui_movie_display — 2026-11-02

- Ruta de intros Windows Terror conectada a FFmpeg: Valve y L4D2, audio PCM,
  letterbox y salto por tecla; playlist y copia de assets desde L4D2 instalado.
- Pantallas del mundo conectadas al decoder FFmpeg existente. Registro VGUI
  faltante restaurado. Grupos comparten video/audio y no reinician al pausar.
- Opciones mute, volume, noscanline, custom_uv y UV iniciales; forceprecache
  cliente, SetMovie, takeover y displaytext. FGD opcional incluido/desplegable.
- Sonido con atenuacion por distancia/paredes; material con profundidad/niebla.
  Politica y limites documentados en MOVIE_DISPLAY_RESTORATION.md.
- Compilacion aislada Release x64 de unidades modificadas PASS. Probe FFmpeg
  nativo: ambos BIK decodifican imagen RGBA y PCM stereo y aceptan seek inicial.
  check_movie_display_contract.py PASS (16 propiedades de red coherentes).
- Sin link/despliegue de DLL ni lanzamiento validado. Prueba visual y de audio
  en mapa pendiente; no se afirma paridad ni funcionamiento completo en juego.


## Logo tenue tras captura del juego — 2026-11-02

- Captura del usuario demuestra que alfa 40 no iguala aspecto original.
  DrawSetColor pasa alfa multiplicado al color de vertices; material original
  soporta vertexalpha. Helper de UnlitGeneric permite SRGBWrite: copiar alfa
  de otro backend no prueba equivalencia visual (causa exacta no medida).
- Sustituido 40 fijo por ui_menu_logo_alpha, default 10, archivado/rango 0..255.
  Ajuste deliberado de aspecto, no replica certificada del original. Conserva
  posicion, textura y capas. Se puede afinar en consola sin recompilar de nuevo.
- diff --check PASS. Sin compilacion/lanzamiento; resultado visual pendiente.

## Opacidad logo original — 2026-11-02

- Localizado draw original CL4DBasePanel en gameui.so 0x000F1F20 por lectura
  de instrucciones: textura miembro +708, DrawSetColor RGB 255, alfa factor
  multiplicado por constante 40 (0x2D07CC) o 10 (0x2D07C8) segun handle +536.
  No se ha identificado con certeza el tipo del handle; no se replica esa
  rama ni su fundido. Estado fijo actual usa 40/255 frente a 64 anterior.
- Anclaje recuperado: x=0.95*wide-logoWide, y=0.05*tall. ApplyScheme original
  0x00103F80 usa 384x192 widescreen o 320x160 standard en escala proporcional.
  Ajustados estos valores en overlay local. Material original ya tiene
  translucent y vertexalpha, no requiere editar VMT ni textura.
- diff --check PASS; sin compilar ni lanzar. Aspecto final pendiente de prueba.

## Logo de menu L4D2 — 2026-11-02

- Comparado BaseModPanel de Reactive Drop: carga product image para startup;
  la ruta local PaintBackground de video no dibujaba marca de producto.
  Agregado overlay de logo en ese pase, detras de tarjetas/dialogos, solo fuera
  de nivel y carga (guard existente). Textura independiente de startup_loading.
- Material original montado vgui/left4dead2logo (VPK L4D2) verificado: VTF
  1024x512, translucent/vertexalpha. No se usa Left4DeadLogo local (L4D1).
  Posicion aproximada de captura arriba derecha, escala con altura, alfa 64.
  Texture ID liberado en destructor; ausencia de material omite overlay.
- diff --check PASS. Sin compilar ni lanzar por preferencia del usuario.
  Recompilar client_terror; aspecto/posicion final pendiente de prueba visual.


## Segunda pasada de trabajo por draw — 2026-10-31

- El usuario aun no ha probado la primera pasada: no hay comparacion de FPS ni
  nueva medicion de tirones. Esta pasada elimina trabajo repetido verificable.
- Binding Infected usa tokens FindVarFast y nombres preformados por hilo. No
  conserva punteros a variables/defaults entre draws; sigue capturando/restaurando
  valores en el worker. La validacion de token del material soporta recarga/cambio.
- Snapshots de binding usan el pool MT nativo del motor (128 entradas iniciales),
  manteniendo constructor/destructor y propiedad de comandos encolados intactos.
- Interiores de cabeza calculan una grilla de 231 vertices en vez de reevaluar
  1200 vertices compartidos. No cambia clipping, triangulos, UVs ni densidad.
- check_infected_render_work.py PASS: nombres unicos, reuse, campos ausentes,
  reordenacion, aislamiento TLS; 25 poses con posiciones/UV/orden bit-identicos.
  check_gore_surface_policy.py PASS. Compilacion/link/despliegue client Release
  x64 PASS. Copia previa: deployment_backup/stutter2-20261031/client.dll.
  Prueba de juego/FPS pendiente; no se afirma una mejora global medida.


## Tirones de shaders e impactos — 2026-10-31

- Registro del usuario: D3DCompiler_43.dll se carga/descarga repetidamente en
  partida. Release Terror utiliza DYNAMIC_SHADER_COMPILE: las variantes nuevas
  se compilan en el hilo de render. Se retiene el compilador hasta Shutdown.
- Cache persistente de bytecode DX9, indexada por fuente preprocesada (incluye
  defines e includes transitivos), perfil y version del formato/ruta de compilador.
  Tamaño, CRC y tokens basicos se validan; archivos dañados se recompilan.
  mat_terror_shader_disk_cache permite desactivar; mat_terror_shader_cache_stats
  informa hits/misses/writes. La primera variante nueva aun debe compilarse.
- Corregida fuga de buffers D3DX: la ruta exitosa retornaba antes de Release.
- Heridas e impactos comparten triangulos inmutables del modelo; cache limitada
  a 32 entradas, LRU, sensible a modelo/body/skin/rootLOD y vaciada al cambiar mapa.
  Cada vertice compartido se transforma una vez por impacto, conservando orden,
  proyeccion y resultado numerico. No se reducen efectos ni limites de gore.
- Pruebas ejecutables extraen funciones de produccion: cache con D3DX real y
  rechazo de cache obsoleta/dañada PASS; bucle de vertices bit-identico PASS;
  check_gore_surface_policy.py PASS. Compilacion, link y despliegue Release x64
  shaderapidx9/client PASS. Copias previas en deployment_backup/stutter-20261031.
  No se midieron frame times en partida; no se afirma eliminar todo tiron.

## Miedo facial contextual — 2026-10-30

- Colgado, caida de borde y captura por especial activan miedo maximo en lugar
  de ira. Incap activa miedo 0.8..1 segun vida restante; heridas graves, bilis y
  dano reciente aportan temor moderado. Ira por friendly fire se conserva pero
  se limita durante indefension para que no tape el miedo.
- Integracion exponencial por curtime: entrada rapida y recuperacion lenta;
  multiples render passes del mismo instante no aceleran el cambio. Reinicia
  en muerte, cambio de modelo/equipo y ghost. Overrides fear/anger conservados.
- Se usan los VCD originales exp_fear_level_1..3; si no existe escena, fallback
  a flexes fear1..3/angry1..3 del propio modelo. No se crean assets faciales.
- Compilacion individual ClientTerrorPlayer.cpp x64 Release PASS; sin link ni
  despliegue. Intensidad y compatibilidad visual por modelo pendientes en juego.


## Arte original del HUD — 2026-10-30

- Eliminados rectangulos sinteticos de vida monocroma y senal de conexion.
  Vida usa healthbar_withglow_white y healthbar_ticks_withglow_white; se respetan
  reemplazos del mod en healthbar_image_grey y healthbar_image_grey_ticks.
- Senal usa las tres celdas originales de vgui/fonts/buttons_32.vtf, comprobadas
  visualmente en el atlas instalado. Material en memoria para transparencia;
  no se generan imagenes ni se modifican .res, .vmt o .vtf.
- Progreso Versus usa texturas montadas de barra blanca/fondo; calavera original
  conservada. Compilacion individual x64 PASS y prueba de renderer texturado PASS.
  Sin link/despliegue de DLL ni verificacion visual en partida.


## HUD nativo: scoreboard, Versus y transicion — 2026-10-30

- Miniaturas de capitulos vuelven a escalar en ImagePanel desde codigo. No se
  editan .res; se mantienen limites, fuentes y posiciones del recurso activo.
- CVersusModeLevelProgressBar reemplaza el ProgressBar generico: cuatro carriles,
  distancia individual replicada, colores bar_* del recurso, calaveras de muerte,
  seleccion del equipo y progreso de animacion. Usado en TAB y resultados.
- TAB conserva filas nativas, revalida datos/nombres del jugador, retratos reales
  L4D1/L4D2, vida temporal global, indicadores de conexion y titulo localizado.
  Completion muestra puntos / maximo del equipo survivor activo, no porcentaje.
- HealthPanel respeta monochrome_color de ScoreBoardSurvivor.res: relleno neutro
  y ticks temporales; HUD normal conserva materiales/color definidos por su .res.
- Transicion no instancia otra raiz transition_stats; respeta posicion del recurso
  y desplazamiento Versus. Alterna Name/Name_NoAvatar y clasifica a todos los
  survivors antes de elegir los cuatro destacados. Nombres limitados por Score.
- Compilacion individual x64 Release PASS, sin link/despliegue ni lanzar juego.
  Prueba del renderer Versus PASS (carriles, distancias, animacion, calaveras,
  recorte, cambio de equipo); 168 casos de proyeccion/vida PASS. Visual pendiente.
- Se conserva la proyeccion de tarjetas para >3 companeros del trabajo anterior:
  transforma la tarjeta completa y mantiene recorte/solapamiento nativo. Vida
  temporal y estado de borde replicados; requiere cliente y servidor compatibles.


## Limite render data x64 con hordas — 2026-10-30

- Traza del usuario llega de DrawModelSetup/LockRenderData a CommitTo/OOM.
  Init reserva solo 2200 KiB si mod no es csgo/portal2/swarm/infested; left4dead3
  cae en ese default. Render en cola acumula matrices hasta siguiente frame.
- Correccion generica x64 de capacidad: 64 MiB por pila (dos pilas), paginas
  comprometidas bajo demanda, incremento 32 KiB intacto. -renderdatamemory N
  permite 8..512 MiB por pila. No mueve reservas ni invalida punteros en cola.
  No es rama especifica TERROR: mejora general de capacidad para render x64.
  Dedicated conserva 1 KiB, x86 conserva comportamiento anterior.
- diff --check PASS. Sin compilar por instruccion del usuario. Requiere
  reconstruir materialsystem y repetir escenario. No prueba resistencia
  ilimitada ni descarta falta real de memoria si falla VirtualAlloc: falta
  medir uso y limite en debugger para confirmar rama exacta de CommitTo.

## Animacion de escaleras survivor/infectados — 2026-10-30

- Revisado decompilado cliente CTerrorPlayerAnimState::ComputePoseParam_AimYaw
  FUN_004f4450: rama movetype 9 usa normal de escalera negada para facing.
  La exportacion es parcial; no se afirma reproduccion completa del original.
- Modelos montados auditados en logs/ladder_animation_audit.json: usan
  ACT_CLIMB_UP/Ladder_Ascend y ACT_CLIMB_DOWN/Ladder_Descend. El codigo buscaba
  Ladder_Climb_Up/Down y seleccionaba idle incluso en movimiento. Corregido
  selector compartido; al parar se usa idle authored o ultima pose de escalada.
  Louis survivor_manager incluye anim_Biker, que contiene ambas actividades.
- Escalera prevalece sobre custom main anterior, sin mezcla move_x/y/yaw de
  caminar; body_pitch neutral y facing opuesto a normal en ambas DLLs, incluso
  para modelos sin body_yaw. Playback de climb se detiene estando quieto y se
  ajusta a velocidad vertical/groundspeed authored cuando esta disponible.
- Auditoria de datos y diff --check PASS. Sin compilar ni ejecutar juego por
  instruccion del usuario; verificar subida, bajada, parada y salida tras
  recompilar client_terror/server_terror. Piernas primera persona sin cambios.

## Restauracion piernas iniciales — 2026-10-29

- Por solicitud del usuario restaurado DrawFirstPersonLegs completo desde el
  contenido leido al inicio de este chat, anterior a cualquier edicion nuestra.
  Incluye offset original desde cuello/camara y mascara original de ramas;
  eliminados planos de recorte y excepciones de visibilidad agregados aqui.
  Esta restauracion reemplaza las revisiones visuales descritas mas abajo.
- Ajustes separados de animacion, crouch/shoulder y tren conservados.
  Funcion restaurada cotejada con snapshot inicial; diff --check PASS.
  No se compilo ni se lanzo el juego, por solicitud del usuario.

## Cuerpo incap visible en primera persona — 2026-10-29

- A peticion del usuario, incap normal ya no omite DrawFirstPersonLegs.
  Conserva pose tumbada en mundo y bloqueo de yaw previo; mirar no desplaza
  ni rota los huesos. Exclusion cercana al ojo de 6 u en incap (18 de pie).
  Capturas especiales, ledge y tren mantienen visibilidad anterior.
- Sin compilar por solicitud. diff --check PASS; aspecto y distancia de
  exclusion pendientes de verificacion en partida.

## Revision piernas/incap y tren — 2026-10-29

- Sustituye el recorte pelvis-cuello y colapso de huesos anteriores, que las
  nuevas capturas muestran como cintura abierta y triangulos flotantes.
  DrawFirstPersonLegs conserva matrices originales sin offset. Recorta solo
  los primeros 18 u delante del ojo con plano de camara; resultado visual
  pendiente (pueden requerirse ajustes de distancia segun modelo).
- Omite ese draw local durante incap, ledge, captura, vehiculo y FL_ONTRAIN:
  no se ofrece cuerpo tumbado visible en primera persona en estos estados.
  Camara de incap no cambia; se evita dibujar la malla que la atraviesa.
  Tercera persona y sombras conservan rutas existentes.
- Train usa bloqueo independiente de facing y aplica delta yaw de moveparent
  o ground entity para seguir vehiculos que giran; no sigue yaw de mirada.
  Limpia captura al abandonar flag y ClearAnimationState. Requiere que mapa
  establezca FL_ONTRAIN y exponga soporte para seguir su rotacion.
- diff --check PASS. Sin compilar ni lanzar juego por solicitud del usuario.
  Verificacion visual pendiente; esta revision reemplaza afirmaciones previas
  de solucion visual basadas solo en comprobaciones geometricas.

## Postura y animacion thirdpersonshoulder — 2026-10-29

- TERROR deja de heredar 200 ms de CSTRIKE15 para agacharse: 400 ms duck y
  300 ms unduck en movimiento compartido/prediccion. Selector de postura inicia
  blend durante m_bDucking, respeta hull en aire y postura bloqueada bajo techo.
  Crossfade visual de loops de crouch usa esos tiempos sin ralentizar acciones.
- Consulta de camara shoulder local respeta modo forzado por servidor, camara
  de acciones, vehiculos, observador y entidad de vista. Animacion usa mirada
  local tambien en shoulder; suavizado exponencial visual de yaw/pitch, giro
  corto en +/-180 y reset al salir/cambiar modelo/entrar en estado restringido.
- En shoulder libre torso consume 65% del yaw y 70% del pitch; cabeza recibe
  resto limitado por rangos del modelo. Pies giran a 180 grados/s quieto,
  300 en movimiento, frente a 720 previos. Bloqueos especiales tienen prioridad.
  No cambia aim de comandos/disparos ni reduce velocidad global de ataques.
- test_posture_shoulder.py compila bloques reales con fixtures: variantes
  Terror/CS PASS; transiciones, techo bajo, aire, 30/60/144 FPS, wrap y reset.
  diff --check PASS. Sin build completo ni prueba visual; recompilar cliente y
  servidor por cambio compartido de tiempos antes de probar en partida.

## Piernas primera persona — salto e incap — 2026-10-29

- Capturas muestran cuello/chaqueta dentro de la camara al saltar y al caer
  incapacitado. El offset seguia cuello animado y yaw de camara. Ahora usa
  desplazamiento horizontal fijo relativo al cuerpo; estados restringidos
  conservan offset cero y bloqueo de giro existente.
- Recorte adicional de torso con plano pelvis-cuello animado (no altura Z
  fija), solo durante DrawFirstPersonLegs. Elimina cuello/pecho compartidos
  por skinning que no ocultaba el colapso de ramas. Huesos originales intactos;
  estado de clipping restaurado al terminar el draw. Sin cambios de camara.
- diff --check PASS; comprobacion geometrica de semiespacio de recorte en
  poses sinteticas de pie/salto/tumbado/lateral PASS. Esto no verifica la
  malla animada real. Sin compilacion completa ni validacion visual en juego;
  recompilar client_terror y comprobar ambas situaciones de las capturas.

## Velocidad de gestos — 2026-10-29

- PostThink de Terror avanza StudioFrameAdvance (incluye overlays); el estado
  multiplayer tambien sumaba frametime al ciclo del gesto. Eliminado el segundo
  avance solo en servidor TERROR. Conservados cierre de slot y fin de secuencia
  al alcanzar 1 (el motor ya limita el ciclo). Cliente respeta playback de capa.
- Afecta gestos de Tank/infectados, ataques, empujones y recargas; no cambia
  cooldowns, ventanas de dano ni velocidades globales de modelos. Revisados
  relojes de cuerpo, secuencias especiales y viewmodels; sin ralentizacion global.
- test_gesture_clock.py compila la funcion real con fixture y ejecuta cuatro
  variantes: Terror cliente/servidor y legado cliente/servidor, PASS. Comprueba
  avance unico, playback, fin y retencion de gestos sin autokill.
- Sin compilacion completa ni prueba en partida. Recompilar client_terror y
  server_terror; comparar swing del Tank y demas gestos con L4D2 en juego.

## Character — vomito y sangre corporal

- Estado IT replicado y proxies existentes correctos, pero materiales base
  Character carecian de canal de contaminacion; los _it siguen siendo otra
  familia/material y no garantizan activacion en esta ruta de dibujado.
- Agregados ITAMOUNT/BLOODAMOUNT/BITEXTURE/BLOODTEXTURE y c119, samplers14/15
  fuera de preview. 15 VMT survivors existentes conectan IT y BloodyHands;
  reutilizan survivor_it y hunter_01_detail con detalle multiplicativo x2.
- Sangre usa contador melee replicado (BloodyHands_Increment en ataques melee),
  es salpicadura distribuida UV, no impactos localizados ni restauracion exacta
  de decals originales. Respeta violence_hblood a traves del proxy existente.
- Proxies no dependen de jugador local. 15 referencias verificadas; diff check
  PASS. Sin build ni lanzamiento por preferencia del usuario. Recompilar
  stdshader_dx9_terror, reiniciar; HLSL y aspecto aun pendientes de validacion.

## Character v4 — reflejos y manchas mas visibles

- Usuario confirma que hay cambio pero tenue. Solo ediciones, sin iniciar
  compilacion ni juego por peticion de no cargar el equipo en segundo plano.
- Tela wetdarken .60, coat 1.5, env 2.2; respuesta especular textil .65 y
  cubemap mip 1.5. VMT survivors usan env_cubemap con tint seco negro; capa
  mojada consulta cubemap independientemente. Depende de cubemaps del mapa,
  no son reflejos en tiempo real/SSR. Cabezas mantienen capa moderada.
- Scorch: islas UV con borde tostado, nucleo de hollin oscuro y reflejo atenuado.
  Intensidad .72 tela/.38 piel; escala 5. Recuperacion temporal conservada.
  Apariencia de decal calculada en shader, no proyecta entidades decal nuevas.
- diff --check PASS. Ultima revision HLSL NO compilada ni probada visualmente.
  Compilar stdshader_dx9_terror y cliente si sigue pendiente revision anterior;
  reiniciar para recargar VMT/cubemap. No se reemplazaron DLL ni crearon VMT.

## Diagnostico Character automatico — 2026-10-27

- Usuario confirma material Character wetness=1 proxy=1 en informe de partida;
  bibliotecas client/shader/filesystem instaladas coinciden con builds x64.
  No asumir ya un problema de montaje. Falta respuesta a prueba forzada agua
  y scorch para separar deteccion de dibujado.
- Proxy consulta agua en ocho alturas ademas del pie; scorch incorpora delta
  de m_flBurnInjury replicado ademas de m_flBurnAmount y flag de fuego.
- mat_character_wetness_report imprime bands/scorch. Shader aplica override
  r_character_scorch directamente al draw, como el de agua. Cambios C++ aun
  sin compilar: usuario mantiene compilacion. diff --check PASS. No afirmar
  efecto reparado hasta verificar estado y salida visual.

## Fundamentos UI originales — 2026-10-27

- Solicitud: restaurar recursos base L4D sin sustituir RES de ventanas propias.
  Restaurados clientscheme/l4d360uischeme/chatscheme desde archivos originales
  instalados de L4D2 (l4d360ui del update). Sourcescheme/base/trackerscheme de
  platform L4D2 copiados a game/platform/resource. Hashes de origen verificados.
- left4dead3_english/spanish reciben token StatsAndAchievements sin condicion
  de plataforma para evitar el literal #L4D360UI en menu Win64. No se sustituyo
  ninguna ventana/UI layout. No se cambiaron codigo ni busqueda en esta fase.
- Respaldos en porting/deployment_backup/ui-original-foundations y registro
  porting/logs/ui_original_foundations.json. Reinicio/prueba visual pendiente.

## Archivos locales primero — 2026-10-27

- Por peticion del usuario eliminado el VPK generado character_v3/pak01_dir.vpk,
  sus dos copias de respaldo de acabado y el generador de paquetes. Eliminada
  la ruta character_v3 de gameinfo; paquetes originales de L4D2 intactos.
- FindFileInSearchPaths hace un pase de archivos sueltos en orden de searchpaths
  y pathID, antes del flujo VPK/ZIP existente. Usa HandleOpenRegularFile para
  conservar CRC y restricciones pure. Desactivada optimizacion de extensiones
  VPK-only en PC. FastFindFile consulta stat local antes de VPK para size.
- Las 19 mascaras VTF viven junto al VMT del survivor; nombres *_water_mask y
  *_water_material_mask. VMT existentes actualizados, generador de mascaras
  ajustado a esta ubicacion. Referencias verificadas; no VMT duplicados.
- Usuario compila: requiere filesystem_stdio_terror ademas de client_terror y
  stdshader_dx9_terror x64. Prioridad nueva NO activa hasta compilar/desplegar
  filesystem y reiniciar. Cambio de filesystem aun sin compilacion/prueba real.

## Character v4 — 2026-10-27

- Usuario compila los binarios; no se reemplazaron DLL en esta fase. Cliente
  instalado contiene r_character_scorch, shader instalado aun no contiene SCORCH.
  Init del proxy ahora tolera scorch ausente y los 29 VMT existentes declaran
  scorchstate; la humedad no debe depender de que el shader ya soporte v4.
- Quemado preparado: flags de fuego y aumentos replicados de dano acumulan
  hollin por entidad/material; recuperacion 40 s, intensidad .55 tela/.25 piel.
  Patron UV estable, sin agujeros ni cambios permanentes. r_character_scorch
  -1 automatico, 0 limpio, 1 maximo. Compilacion nativa previa al ultimo ajuste
  de compatibilidad PASS; ese ajuste necesita recompilacion del usuario.
- Agua: 15 mascaras VTF de respuesta lineal derivadas de color/relieve originales
  y cuatro mascaras UV de clases para cuerpos L4D2, inspeccionados visualmente.
  Las regiones aproximan piel/tela/cuero; no equivalen a segmentacion exacta de
  cada costura/accesorio. Albedos y normales originales no fueron sobrescritos.
  Se editaron los VMT existentes, sin duplicados. Tela absorbe mas (.78), piel
  tiene Fresnel rugoso para reducir la apariencia de pelicula plastica.
- Generador reproducible: porting/tools/build_character_water_masks.py. Paquete
  existente character_v3/pak01_dir.vpk contiene 29 VMT y 19 VTF; empaquetador
  admite payload embebido VPK v1 para las texturas. CRC, contenido, mipmaps y
  flags lineales verificados. Ninguna textura depende de archivos de trabajo PNG.
- 16 variantes HLSL PASS. Fuentes graficas preparadas en runtime y staging;
  DeployCharacterShaderSources copia PS/VS al juego al compilar stdshader_dx9_terror
  con despliegue habilitado. Recompilar cliente y shader x64 y reiniciar. Prueba
  visual del agua nuevo/quemado v4 pendiente; no declarar aspecto final validado.

## Character v3 — 2026-10-26

- Ajuste survivors tras captura: capa cabeza/pelo reducida a .45/.4, normales
  sin suavizado; pelo respuesta fibrosa, tela darken .65 y secado 45s.
  wetbones 0 en estos 15 VMT para usar bandas de altura: evita depender del
  mapeo aproximado a segmentos, a costa de retencion menos estable al cambiar
  postura. Especiales conservan configuracion previa. Paquete 29 entradas
  verificado por contenido/CRC; aspecto nuevo pendiente de prueba en juego.

- Chicken: variantes brown/white/zombie convertidas a Character, alpha test y
  nocull conservados. Respuesta fibrosa para plumas, agua/lluvia/secado.
  Paquete actualizado a 29 materiales, contenido y CRC verificados; visual pendiente.

- Pulido y especiales: 11 VMT adicionales (boomer/boomette/pelo, smoker, hunter,
  charger, jockey, spitter, tank y witch/pelo); paquete total 26 VMT CRC PASS.
  Relieve original del normal modula pelicula en fibras, sin texturas generadas
  ni mapas UV pintados. Character acepta detailblendfactor/mode y conserva
  proxies BloodyHands/BurnLevel mediante detalle UV (no proyeccion seamless
  original ni exponente por textura de VertexLitGeneric). Materiales previos
  respaldados en porting/material_backup/character-specials-before.
  Build shader x64 y 16 variantes HLSL PASS. Instalacion tras cierre del juego;
  nuevos infectados y pulido requieren prueba visual. No incluye variantes DLC
  que usen nombres de material diferentes.

- Acabado de tela menos plastico: atenuacion de especular seco .55 y rims .35
  segun humedad/clase/mascara; Fresnel rasante rugoso (.7), respuesta de capa
  textil .30 y cubemap LOD 3.5. VMT tela coat .75, env 1, normalflatten 0.
  Absorcion previa conservada. 16 variantes PASS; fuentes y VPK instalados,
  15 entradas verificadas contra VMT y CRC. Nueva apariencia aun sin verificar.

- Usuario confirma visualmente el mojado y entrega informe Character/wetness=1/
  proxy=1. Montaje correcto: carpeta character_v3 primero en gameinfo;
  pak01_dir.vpk dentro, detectado por el escaneo nativo (no ruta VPK directa).
- Acabado de tela: absorcion sqrt(wet) y pelicula wet^2, brillo reducido y
  mas ancho (exponente maximo 32), cubemap LOD 2 para tela, normales conservadas.
  VMT tela: darken .58, coat 1.2, env 1.25, normalflatten .04.
  16 variantes HLSL PASS; fuentes sincronizadas y 15 VMT reempaquetados/CRC
  verificados. Nuevo acabado requiere reinicio; su prueba visual queda pendiente.

- 2026-10-27 causa confirmada: informe del usuario muestra VertexLitGeneric,
  wetness=-1 y proxy=0 en cuerpos/cabezas preparados. FindFile de esta rama
  consulta todos los VPK antes del archivo suelto (basefilesystem.cpp 4198).
  Materiales originales de L4D2 ganaban a los VMT locales. Se empaquetaron
  los 15 VMT opt-in en ../game/left4dead3/character_v3/pak01_dir.vpk y se monto
  primero en gameinfo.txt. CRC y contenido de los 15 miembros verificados.
  Regenerar tras editar VMT con porting/tools/package_character_materials.py.
  Requiere reiniciar para montar el paquete; no modifica archivos de Steam.

- Ultimo diagnostico 2026-10-27: el usuario informa que tampoco aparece el
  mensaje del draw. No se considera resuelto el efecto. Override ampliado
  para cualquier material Character y sampler preparado desde el snapshot.
  mat_character_wetness_report enumera shader/activacion/proxy de materiales
  de survivors cargados. Build y carga PASS; DLL instalada. Prueba elevada
  conecta a Steam y carga vehicle_baldio, pero llega al limite de 100 s antes
  de obtener el informe. Instancia de prueba cerrada; falta informe del usuario.

- 2026-10-27: usuario confirma que forzar humedad tampoco cambia el aspecto.
  Agregado override directo al draw en character.cpp; evita dependencia del
  proxy/esqueleto para r_character_wetness 0/1. Diagnostico optativo
  r_character_wetness_debug 1 imprime textura, contacto, franjas y capa.
  Build x64 y ShaderDLL004 PASS, DLL instalada tras cierre del juego.
  Lanzamiento automatico aborta antes de render por Steam no disponible
  en el entorno de pruebas. Resultado visual sigue sin confirmar.

- 2026-10-27: informe del usuario sin efecto visible en vehicle baldio, c3m2
  y c6m1. DLL instaladas coincidian con build v3, pero HLSL de juego seguia
  desactualizado. Sincronizados PS/VS en game/platform, runtime y staging;
  ocho archivos verificados por SHA256. Probes client y shader PASS.
  Requiere reinicio completo y comparacion forzada seco/mojado; visual pendiente.

- Conserva `Character` y `CharacterWetness` en sus archivos originales, sin
  condicionales TERROR para estas ampliaciones, segun la peticion del usuario.
- Humedad anclada a hasta 16 segmentos del esqueleto. El proxy lee matrices ya
  calculadas y el VS asigna regiones en la pose original, antes del skinning.
  No equivale a almacenar humedad por texel ni a usar los pesos exactos del modelo.
  Props sin esqueleto conservan la aproximacion por altura de v2.
- `$wetcoat 1` activa una capa dielectrica independiente del Phong original.
  `$wetcoatior` controla Fresnel; `$wetcoatstrength` la intensidad. Hay respuesta
  a luces, linterna, cubemap y luz ambiental, sin requerir un envmap en el VMT.
- `$wetmaterialmask`: RGBA lineal = piel, tela, cuero, metal. Los canales son
  pesos normalizados; alpha es peso de metal, no transparencia. Sin mapa se usa
  `$wetmaterialweights`; `[0 0 0 0]` conserva la respuesta manual de v2.
  Los 15 VMT preparados usan pesos por material; no se han pintado mascaras UV.
- `$wetrainrate 0.2` humedece gradualmente en volumenes de lluvia del mapa,
  excluye nieve/ceniza y comprueba techos. Cero desactiva la lluvia en el material.
  `r_character_rain -1` usa los volumenes; `0` desactiva; `1` fuerza lluvia
  exterior para probar o para mapas cuya lluvia solo usa particulas.
- `r_character_wetness -1` automatico; `0` fuerza seco; `1` fuerza mojado.
  Los dos comandos son de desarrollo y requieren `sv_cheats 1`.
- Se reforzo el oscurecimiento y brillo en piel, ropa y pelo; el nivel de agua
  del jugador sirve de respaldo si la consulta del volumen no encuentra superficie.
- Pruebas: 11 variantes PS y 5 VS compilan. Los registros de build, despliegue
  y carga de bibliotecas estan en `porting/logs/character_v3_*`.
  La prueba visual dentro del juego sigue pendiente.

## Character v2 — 2026-10-26

- Extension del shader `Character` existente; conserva el nombre del shader y las
  combinaciones originales. No usa un shader ni un archivo de proxy separado.
- Parametros y proxy sin `#ifdef TERROR`, por peticion del usuario. El proxy
  `CharacterWetness` vive en `game/client/entityoriginmaterialproxy.cpp`.
- Activacion por VMT: `$wetness 1` y `Proxies { CharacterWetness {} }`.
  Funciona con entidades renderizables, incluidos jugadores, NPC, ragdolls y props
  dinamicos/fisicos. No requiere una clase de survivor. Los static props y las
  superficies del mundo sin entidad no tienen seguimiento automatico.
- `$wetdarken`, `$wetspecboost`, `$wetexponent`, `$wetnormalflatten`,
  `$wetenvboost` y `$wetdrytime` ajustan la respuesta del material. `$wetamount`
  limita su intensidad; `$wetedge` suaviza la linea del agua en unidades del mundo.
  `$wetheight 0` usa la altura de los limites de colision de la entidad.
- `$wetmask` opcional, sin sRGB: R controla oscurecimiento, G brillo/reflejos,
  B suavizado de normales. Sin textura usa blanco. No reutiliza canales alpha.
- Contacto por columna vertical en el centro de los limites del objeto, seguido
  de una linea de agua por pixel. El agua debe tener `CONTENTS_WATER`.
  No detecta por separado contactos laterales con volumenes pequenos.
- Retencion aproximada en ocho franjas de altura relativa, por entidad y material.
  Se actualiza al dibujar; no captura inmersiones completas fuera de vista.
  Cambios de postura/rotacion pueden desplazar la humedad retenida. No hay
  simulacion de gotas, tela, pelo, lluvia ni memoria por hueso/texel.
- Quince VMT de survivors en `../game/left4dead3/materials/models/survivors`
  preparados con respuestas para cuerpo, cabeza y pelo. Copias anteriores en
  `porting/material_backup/character-v2-before`. Los materiales `_it` que usan
  otro shader conservan su efecto de vomito y no reciben esta extension.
- Pruebas HLSL: `porting/tests/test_character_wetness_hlsl.py` compila once
  variantes de `character_ps30`, incluidos linterna, CSM, preview y combinacion
  de efectos. Compilacion de biblioteca de shaders x64 Release verificada.
  Cliente x64 Release compilado y desplegado junto con `stdshader_dx9.dll` y
  fuentes HLSL. Interfaces `VClient018`, `GameUI011` y `ShaderDLL004` cargan.
  Registro de despliegue: `porting/logs/character_v2_deployment.json`.
  Copias previas: `porting/deployment_backup/character-v2-before`.
  La prueba visual dentro del agua queda pendiente; las pruebas anteriores no
  demuestran todavia el aspecto del efecto dentro del juego.

## Alcance y decisiones

Origen del juego: C:/Users/jeffe/Downloads/l4d3-peru/source-sdk-2013-master/src.
Motor previo: C:/Users/jeffe/Downloads/l4d3-peru/l4d3-engine.
Destino: esta carpeta l4d3-csgobranch. El juego anterior se conserva.
Proyectos propios de Terror, sin reemplazar client/server/matchmaking/launcher de CSGO.
Los cambios comunes de Terror deben quedar bajo #ifdef TERROR.

## Hecho

- Importacion inicial de 1295 archivos de Terror y soporte CSS; cabeceras publicas
  adicionales y fuentes de referencia se agregaron despues. Ver import_manifest.json.
- Copias de las partes antiguas en porting/legacy. Hay 272 archivos comunes unicos
  por revisar en common_adaptation.csv; NO se aplicaron encima del motor CSGO.
- VPCs propios para cliente, servidor, matchmaking, launcher DLL y ejecutable.
- Solucion l4d3_terror.sln con cinco proyectos. XML validado; no implica build completo.
- runtime/left4dead3.exe compilado con VS2022/v143/Win32. Es solo el cargador.
- Ajustes aislados de CRT y cabeceras para el compilador actual, pendientes de
  validacion en todos los modulos. No se cambio memoverride.cpp original de CSGO.
- Contenido del proyecto anterior copiado por categorias al runtime. Se excluyeron
  DLL/EXE/PDB, caches, logs y shaders compilados de la rama antigua.
- Plantilla gameinfo y script de montaje de L4D2, sin exigir una ruta fija.

## Bloqueos reales

1. 145 punteros Git LFS, inventariados con OID/tamano en lfs_missing.json.
   interfaces.lib y tier1.lib son ejemplos; un linker no puede usarlos como bibliotecas.
   No sustituirlos por DLL/lib de CSS o L4D2 sin comprobar contratos y arquitectura.
   Algunos proyectos de bibliotecas se pueden recompilar desde las fuentes, otros
   componentes externos pueden requerir los archivos originales.
2. VPC suministrado (2017): termina con 0xC0000005 en algunos proyectos despues de
   escribir XML. Exito inicial de generacion parcial y fallo posterior estan en logs.
   El generador del proyecto anterior necesita sus propias DLL y no se pudo usar
   directamente junto con las DLL de herramientas de CSGO. No reemplazar las originales.
3. Matchmaking: interfaces IPlayerLocal/IPlayerFriend/IMatchTitle/IMatchSystem/
   IMatchSession/IMatchFramework difieren. No agregar stubs solo para silenciar errores.
   Adaptar title-data (enum, orden de campos), presencia, sesiones y llamada GetVoice.
4. Cliente/servidor: PCH y headers antiguos no son compatibles sin ajustes con MSVC
   moderno. Ver compile_server.log y el overlay terror_compiler_compat.h.
5. La herencia CTerrorPlayer:CCSPlayer y CTerrorGameRules:CCSGameRules aun usa el
   puente CSS importado. La nueva base de motor es CSGO, pero el gameplay NO ha sido
   convertido a las clases de cstrike15. Evitar mezclar ambas definiciones a la vez.
6. Protocolos protobuf: generados correctamente para cliente y servidor con protoc 2.5.0. El paso tambien esta integrado en Directory.Build.targets.
7. Particulas: referencia al checkout viejo sustituida por el renderer de esta rama;
   los cambios especificos antiguos estan guardados para comparacion. Revisar PCF,
   registros de operadores y evitar registrar el renderer dos veces.
8. El motor no se ha compilado ni desplegado a runtime/bin. Falta verificar vphysics,
   shaderapidx9, audio, Steam y cualquier componente externo de la rama.

## No probado

Arranque del motor, carga de mapas L4D2, materiales/modelos, IA/Director/hordas,
campanas, voz, lobbies, multijugador, rendimiento, x64 y ejecucion sin CSGO instalado.
El requisito deseado es solo L4D2 instalado para el contenido; NO esta demostrado.
El launcher nuevo aun no incorpora la comprobacion de propiedad/instalacion del
launcher anterior. Las cabeceras propias estan importadas para adaptarla despues.

## Continuacion recomendada

Resolver bibliotecas reales y estabilizar la generacion. Compilar un conjunto coherente
del motor CSGO en runtime/bin. Adaptar matchmaking y el PCH antes de portar mas sistemas.
Objetivo inicial verificable: EXE propio carga motor + client/server Terror y un mapa
pequeno. Despues validar superviviente/arma/infectado y luego Director, bots y campanas.
No declarar completada la migracion por copiar archivos o compilar solo el EXE.

## Validacion final

- Importacion verificada: 1305 archivos registrados, 0 ausentes y 2 fuentes
  importadas modificadas intencionalmente durante la adaptacion inicial.
- Launcher EXE: compilacion y enlace correctos; runtime/left4dead3.exe existe.
- Launcher DLL: llego al enlace; dinput8.lib es un puntero LFS y bloquea el enlace.
- Solucion completa: fallo real (codigo 1), registrado en logs/build_terror.log.
- Servidor: supero el PCH inicial tras el ajuste de headers; quedan conflictos de
  herencia, tipos de arma, animaciones y estadisticas de CSS frente a CSGO.
- Cliente: shim typeinfo.h preparado; compilacion completa todavia no validada.
- XML de los cinco proyectos validado; sus fuentes generadas estan presentes.
- Los scripts de importacion en tools son registros de preparacion de esta sesion,
  no una receta idempotente: NO volver a ejecutarlos sobre el port ya adaptado.
- Directory.Build.targets reemplaza el prebuild CRC del VPC antiguo solo para
  *_terror: el generador original no puede validar la solucion ensamblada.
- Quedaron copias de los scripts de preparacion en tmp del proyecto viejo. La
  revision automatica rechazo borrarlas; no se elimino ningun archivo antiguo.
- La referencia original independiente de CSGO ya no esta disponible tras el
  cambio de carpeta. csgo_integrity.json registra hashes actuales, no una prueba
  de comparacion contra una segunda copia inexistente.

## Continuacion autonoma solicitada 2026-10-23

El usuario pide trabajar sin preguntas hasta las 19:00 America/Lima de hoy.
Automatizacion heartbeat creada: continuar-port-l4d3-a-cs-go, cada 30 minutos.
Prioridad: client/server reales de Terror sobre CSGO. Steam Audio/Steam Datagram
no disponibles se posponen. No prometer arranque ni build completo sin pruebas.

Avances posteriores al informe anterior:
- Compilacion comprobada exitosa de las seis bibliotecas native core (build_core.log).
- tier0 y vstdlib compilados y publicados en runtime/bin (build_runtime_core.log).
- launcher.dll compilado y enlazado (build_launcher_dll.log).
- inputsystem.dll, filesystem_stdio.dll y vpklib compilan.
- Recuperados 44 objetos LFS EXACTOS por SHA256 y tamano desde otras copias locales;
  ver lfs_recovery_verified.json. Los restantes no se sustituyen por otros motores.
- Cliente y servidor cambiados desde el puente CSS a client_cstrike15 y
  server_cstrike15_inc nativos. Las configuraciones previas estan en porting/legacy.
- VPC nativo ahora genera client/server con exit 0 al insertar Terror en el proyecto
  principal. Verificar todos los .cpp Terror: el contador parcial inicial conto
  solo rutas /terror/ y no rutas terror/ al principio. No confundir build base con
  build completo de Terror.
- 12 operadores CSS de particulas tienen equivalentes nativos; eliminados de build
  junto con renderer duplicado y ParticleSheet duplicado. Las precargas de efectos
  de entidades se conservan. Ver particles_native_audit.md.
- Las modificaciones antiguas forzando HUD siguen en porting/legacy y no se aplican
  a hud.cpp de CSGO. Los HUD especificos de Terror si deben integrarse.
- normalize_native_projects.py normaliza proyectos propios, rutas con espacios,
  protocolos y dependencias recompiladas. No modifica proyectos originales CSGO.

Ultimas ediciones requieren RECOMPILACION fresca. Builds previos iniciados antes
pueden haber finalizado con miles de errores repetidos de cabeceras. No usar esos
logs para evaluar las ultimas firmas:
- Adaptados font flags al enum global de CSGO, isspace a V_isspace, include directos
  cstrike/ a cstrike15/, limite de arrays del recurso.
- Teleport ahora reenvia bool de contactos; GiveNamedItem acepta CEconItemView y force
  y reenvia casos econ al padre; TraceAttack usa firma nativa sin CDmgAccumulator.
- DrawModel cliente recibe RenderableInstance_t; UpdateVisibility y DoAnimationEvent
  virtuales SOLO para TERROR para conservar despacho a subclases.
- RestartGesture virtual bajo TERROR; eliminado GetGesturePlaybackRate que solo
  retornaba el default inexistente en CSGO.
- Retirado UpdateFXVolume redundante. Aun faltan hooks reales de pasos/blood y
  migracion de eventos/actividades/weapon IDs. NO simplemente quitar override a
  callbacks que deben ejecutarse; conectar sus callsites.
- Script de adaptacion inicial fallo por encoding despues de cambios de HUD; segundo
  script completo firmas preservando latin-1. Inspeccionar native_api_adaptations.json.
- matchmaking parcialmente adaptado (voz API antigua, enum titledata, presencia,
  session ID/team updates). Faltan metodos reales de perfiles/DLC/title; no stubs.
- Engine avanzaba; fopen macro en forced header corregido con push_macro/undef/pop.
  Todavia no probado despues de esa correccion. Priorizar juego por instruccion.

Antes de las 19:00 guardar informe actualizado y desactivar heartbeat.

Visual Studio confirmado: Community 2022 17.14.39, MSVC 14.44.35207/v143, SDK 10.0.26100.0. XML de proyectos *_terror ajustado a v143 y ToolsVersion Current mediante normalize_native_projects.py; se valida sin overrides CLI. Nueva recompilacion core detecto include MIN/MAX faltante en quantize.cpp, corregido bajo TERROR. Servidor build activo; consultar build_native_server.log.

Usuario agrega requisito x64 obligatorio. Proyectos x64 generados con /win64 /projsuffix x64 para no sobrescribir Win32. normalize_native_projects.py actualizado para salidas y librerias x64 separadas. Validar architecture de cada dependencia. No usar Steam import x86 para x64.

X64 verificado: seis bibliotecas core + tier0.dll + launcher EXE compilan con VS2022. Solucion l4d3_terror_x64.sln contiene 13 proyectos generados x64; core esta en l4d3_core_x64.sln. vstdlib requiere ruta ml64 de VS2022, corregida en normalizador. El EXE x64 aun requiere resolver disposicion runtime y componentes restantes; no arrancar como juego terminado.

X64 avance: vstdlib.dll enlazado con exito tras corregir normalizador que aun seleccionaba libs Win32. Todas las referencias reconstruidas usan ahora runtime/lib/x64. Servidor x64 en compilacion: build_server_x64.log. Loader Terror ajustado para localizar runtime/bin/x64 desde runtime/x64; requiere recompilar y probar.

Ultimo trabajo x64:
- Launcher EXE recompilado exitosamente tras corregir raiz runtime/x64 -> runtime; arranque completo aun no probado.
- Servidor y cliente x64 se compilan para auditar incompatibilidades reales (logs build_server_x64.log/build_client_x64.log). No estan listos: muchas APIs de juego requieren adaptacion.
- Generacion .nut quoteada para rutas con espacios en normalizador; verificar headers nuevos.
- Followups de dialogo adaptados a personajes existentes via nombres display/voice y busqueda de jugadores; sin indices inventados.
- Vision de infectados incluye Terror nav/player/querycache y mascara original bajo TERROR.
- Eventos multiplayer unificados con enum CSGO: conserva IDs nativos, agrega eventos Terror bajo TERROR; requiere verificar compilacion y despacho.
- Pasos conectados a GetOverrideStepSound y OnEmitFootstepSound, se evita cache de variantes de personaje en TERROR. Validar en juego.
- Flashlight bool overloads ahora override nativo; wrappers void no override.
- TerrorWeapon DrawModel adaptado a RenderableInstance_t.
- Pendiente prioritario DoBloodEffect: conectar override al flujo TraceAttack nativo sin doble sangre; no eliminar override para ocultar incompatibilidad.
- Builds activos al guardar: servidor sesion 45390 y cliente 63696 (consultar procesos/logs si sesiones caducan).

Heartbeat 12:27 Lima: procesos de builds previos ya terminados; se inicio recompilacion servidor x64 (sesion 6857). Integrado DoBloodEffect como callback virtual de CCSPlayer bajo TERROR, incluyendo bShouldSpark nativo. Implementacion default extraida literalmente del bloque CS:GO (armadura/helmet conservados); CTerrorPlayer usa sus particulas y decals sin ejecutar adicionalmente csblood. Pendiente validacion de build actual y prueba de juego. No se declara cliente/servidor compilados.

Heartbeat 12:57 Lima: build servidor previo terminado. Adaptados includes de nav mesh/area a clases Terror importadas; retirado include AmbientLight inexistente sin usos activos. Flags nav se consultan en TerrorNavArea donde estan definidos. Allocacion CBaseEntity bajo TERROR conserva asignador nativo y zero-init sin helper no disponible en Release. Recompilacion requerida.

Heartbeat 13:27 Lima: corregidas rutas Abilities/TerrorPlayer, nav_edit shared defs e includes InfectedBot. Mascara zombiesolid recuperada del proyecto anterior bajo TERROR. Nombres de lugares nav se copian con new[] para corresponder al delete[] nativo, sin CloneString ausente. Aun faltan campos de elevadores en nav nativo y formato de visibilidad. Recompilacion x64 iniciada para validar.

Heartbeat 13:57 Lima: anadidos campos reales de conexion de elevadores en CNavArea SOLO TERROR, inicializados y limpiados al reconstruir conexiones; accessor conforme proyecto previo. nav_edit incluye TerrorNavArea. Falta integrar serializacion de visibilidad subVersion14; no silenciar override. Build nuevo servidor x64 iniciado.

Heartbeat 14:27 Lima: serializacion de visibilidad integrada bajo TERROR: subVersion14 usa seccion custom tras atributos Terror y indices de areas; otras versiones conservan formato nativo. Portados solamente SaveVisibility/LoadVisibility propios con comprobacion de limites, no archivo completo. Hook virtual base devuelve false para formato nativo. Requiere compilacion/prueba .nav real; no afirmar carga valida aun.

Heartbeat 14:57 Lima: build anterior finalizado; primeros errores de nav antes reportados ya no aparecen (validacion parcial, no link). CBaseBackpackItem usa firma int GetWeaponID nativa; escrituras de bool replicado usan Set() del networkvar nativo por fallo de especializacion de operador= en MSVC2022. Faltan IDs Terror separados y mas APIs gameplay. Nuevo build servidor x64 iniciado.

Heartbeat 15:27 Lima: firma GetViewModel adaptada en 7 fuentes Terror compartidas (sin argumento legacy create=false; getter nativo no crea viewmodels). Evento de modelo BaseAbility deduce tipo real de pEvent() para evitar macro legacy client/server. Faltan IDs/actividades de armas y equipamiento NextBot con previous owner. Build servidor nuevo iniciado.

Heartbeat 15:57 Lima: actividades ACT_VM_RELOAD_LOOP/END/PUMP anadidas al final del enum bajo TERROR y registradas en identico orden, conservando indices CS:GO anteriores. Permite buscar secuencias reales por nombres de actividades de modelos Terror; requiere validacion visual con assets. Build servidor x64 en curso.

Heartbeat 16:27 Lima: NextBot Weapon_Equip conserva evento OnPickUp(item,giver) y obtiene giver mediante GetPreviousOwner nativo de CWeaponCSBase con helper real definido en TerrorWeapon.cpp; objetos ajenos sin historial reportan NULL. Ruta behavior de InfectedBot agregada. Recompilacion x64 iniciada, aun sin enlace cliente/servidor.

Heartbeat 16:57 Lima: NextBot ya no figura en primeros errores. Migradas 217 actividades ACT_TERROR usadas por fuentes propias y verificadas en ai_activity.h del proyecto anterior, agregadas tras IDs nativos y registradas en mismo orden bajo TERROR. Lista terror_activities_added.json. No se asignan IDs retail binarios; resolver por nombre de actividad del modelo. Build x64 iniciado.

Heartbeat 17:27 Lima: vision de infectados especiales conectada al hook IsNoticed nativo usado por IVision::IsAbleToSee (antes override inexistente IsVisibleEntityNoticed). IsGhost virtual bajo TERROR en CBasePlayer, default jugador comun false, CTerrorPlayer sobreescribe con estado replicado real. NextBot filtra fantasmas sin cast inseguro. Build servidor x64 iniciado.

Heartbeat 17:57 Lima: portado helper real IsChargerLaneBlocked del proyecto anterior con hull trace contra func_block_charge y registro de entidad en su archivo modelentities.cpp bajo TERROR. Sin reemplazar CFuncBrush nativo. Build servidor x64 iniciado.

Heartbeat 18:27 Lima: portadas consultas GetDropDownGoal/IsCommittedToDrop propias con geometria real de transicion, controles de equipo, ladder/jump y limite de caida mortal. Bajo TERROR. Falta portar sus callsites en PathFollower::Update/CheckProgress para conservar landing; no afirmar comportamiento listo. Build servidor x64 iniciado.

Reanudacion manual: IDs de armas separados en TerrorWeaponIDs.h (77 nombres con prefijo TERROR_, valores gameplay previos, enum CS:GO intacto); 24 archivos Terror migrados y firmas GetWeaponID int. Inventario terror_weapon_ids_migration.json. Build posterior ya supera errores iniciales de mochila/shotgun. Puentes economia GetCSWeaponID pendientes. Navegacion conecta objetivo de caida a direccion/Approach, tolerancia configurable real. Importado helper CollectSurroundingAreas selectivo. Infected TraceAttack usa firma nativa 3 argumentos; NextBotRetreat debug enum nativo. No hay cliente/server finales aun.

Trabajo manual posterior: 320 actividades adicionales requeridas por fuentes Terror verificadas en enum previo, registradas al final; 67 eventos de animacion adicionales (IDs CSGO intactos). GetMeleeActivity real portado a CWeaponCSBase bajo TERROR junto a visibilidad publica de API gameplay. GetType de ScriptVariant consulta m_type real sin modificar layout. Melee lagcomp usa LAG_COMPENSATE_HITBOXES nativo. Compilador cliente huerfano 24332/Tracker6072 confirmado en rsp del proyecto y detenido; cliente build limpio en sesion45845, revisar build_client_x64_resume2.log. No duplicar builds ni confiar en Get-Process dentro sandbox para inspeccionar host; usar consulta escalada.

HUD cliente: 35 fuentes usan GetHud()/GetClientMode() nativos por slot en vez de globales CSS; includes correspondientes agregados. Conexion cliente consulta interfaz real IMATCHEXT_TERROR_INTERFACE existente, no interfaz L4D externa. Linterna obtiene jugador local/observado mediante APIs base nativas. Requiere recompilar.

Cliente: retirado antiguo reset de lecciones exclusivo PressDemo sin API en branch shipping. Declarada fuente pequena real del instructor TERROR. Excluido HUD autoaim HL2 ajeno a Terror de VPC propio/proyectos cliente (requiere C_BaseHLPlayer inexistente en CS:GO; reticulo propio Terror conservado). Las primeras correcciones de linterna/interfaz matchmaking ya no figuran en primeros errores del nuevo log. Validacion total pendiente.

Validacion manual reciente:
- check_client_registration_x64.log: exit0, compilacion focalizada real de base_auto_shotgun.cpp + PCH cliente. Registro de entidades corregido, no equivale a client.dll completo.
- check_client_player_x64.log: exit1, errores restantes de APIs de particulas, contexto local y otras funciones cliente. No declarar jugador listo.
- Adaptadas firmas reales Simulate(bool resultado), UpdateAddonModels(force), ragdoll(void/matrix3x4a_t), escenas(float* pesos flex globales), hooks virtuales TERROR preservan despacho.
- Callbacks DECLARE_CLIENT_EFFECT usan tokens en esta branch, no cadenas; fuentes Terror ajustadas. GetViewModel cliente sin segundo parametro legacy.
- Reset de boss usa Reset(true) para corresponder reset de scores del padre CSS previo.
- Builds completos anteriores siguen fallando; no hay client/server DLL final ni prueba de arranque. Automatizacion borrada a solicitud del usuario; no reactivada.

Verificaciones focalizadas reales exit0: cliente base_auto_shotgun.cpp; servidor base_backpack_item.cpp, base_shotgun.cpp y nav_file.cpp. Logs check_*_x64.log e inventario manual_validation_x64.json. Esto confirma esas unidades en x64; no son enlace de DLLs ni arranque del juego.

Objetivo activo creado por solicitud expresa. ITerrorLocalPlayerContext enlaza estado real de split-screen nativo con RAII previo, sin modificar vtable engine. Capacidad MAX_SPLITSCREEN_CLIENTS actual2, codigo previo4: restaurar4 exige adaptar engine/netcode, no simular. Implementacion cdll_client_int.cpp, header public/terror_local_player_context.h; validar compilacion.

Particulas player-owned conectadas a ShouldDrawForSplitScreenUser nativo: representaciones primera/tercera persona se filtran por local/observado y camara real; no doble vomito en misma vista. Mantiene filtro slot nativo. Jugador usa render group, distancia fade, view punch y MainViewOrigin(slot) reales. Snapshot de huesos alineado matrix3x4a_t. Compilacion y prueba visual pendientes.

Validacion check_particles_owner_x64.log exit0: particles_new.cpp compila con filtro real de primera/tercera persona por slot. El jugador supera errores de contexto local/render groups/view punch/huesos; faltan GetLocalThirdPersonManager, pipeline de gestos/scene events, tonemapping y accesores de animation layers. Ultima compilacion focalizada del jugador exit1; conservar objetivo activo.

Validacion nueva exit0: ClientTerrorPlayer.cpp COMPLETO x64 (check_client_player_x64_current.log), c_baseflex.cpp, cam_thirdperson.cpp, fx_water.cpp, cdll_client_int.cpp (check_native_*_x64.log). Verificado que CL invoco fuentes seleccionadas, no checks vacios. Gestos y escenas conservan datos reales; accesores GetSequence/GetWeight nativos; tonemapping via ResetToneMapping nativo; camaras por slot reinician al cambiar propietario. Inicializacion cliente recibe bool viewmodels nativo (no enum rendergroup CSS). Splash de pasos usa FX_GunshotSplashVisuals sin audio duplicado. No implica DLL cliente enlazada ni arranque. Iniciar build cliente completo para renovar lista restante.

Usuario solicita preferir sistemas equivalentes nativos CS:GO y reescribir integraciones para preservar comportamiento; ese es el criterio actual. Adjunto de errores completo: attachments/543b3033-94f3-44a5-9acf-4f09e3d1ecd7/Texto pegado.txt:1193 filas,1043 compilacion,150 IntelliSense. Correcciones agentes guardadas en fuentes; documentacion final agente interrumpida por limite de uso. No reiniciar agentes para eludir limite; continuar root.
Avance verificado logs check_native_rewrite_client_*: terrorplayeranimstate.cpp, multiplayer_animstate.cpp, hud/splatter.cpp, cstrike15/fx_cs_blood.cpp y c_baseanimating.cpp exit0, CL invoco cada fuente. Efectos agente exit0 con objetos reales: c_infected, terror_glow_outline, terror_volumetric, hud/splatter. Votos servidor exit0 agente; repetir resource tras AvoidPlayers virtual ahora conectado al steering bot.
Protoc propio terror_usermessages.proto envelope typed ID200 agrega name/payload/bits sin tocar enum CSGO. Server UserMessageBegin/MessageEnd conserva bitstream y recipients, client TERROR_DECLARE/HOOK_HUD_MESSAGE usa binder por slot. Generacion incremental con opcion TerrorSkipProtocolGeneration para checks aislados. Validar server gameinterface y .pb.cc y HUD UI faltantes.
Agregado NextBot core faltante (17 fuentes) a vcxproj propios y fragmento VPC; multiplayer_animstate.cpp en ambos. Excluidos chicken/inferno CS server de targets propios (implementaciones Terror duplicaban entidades) mediante normalizador. Resolver otras colisiones y regeneracion antes enlace.


Actualizacion manual tras adjunto 9f53d80e-7487-41d0-9555-ad5a6f4bd6a3 (324 filas, 284 errores estructurados unicos):
- Validacion x64 real exit0: TerrorPlayer.cpp COMPLETO, Director.cpp, DirectorChallengeMode.cpp, cs_player.cpp y EnvWeaponfire.cpp. Logs check_latest_server3_* / check_latest_player2_*. Los 76 errores originales del jugador servidor ya no aparecen en esa unidad.
- Cliente exit0 comprobado: chat Terror con mensajes protobuf nativos y puente de bitstream propio, reticula con proyeccion nativa, marcador, scoreboard Survival, TerrorTeamMenu, menu de fondos con IBik nativo (FFmpeg fuera del target), parser de armas propio por ID. check_native_hud_bridge_*. Quedaba un input ambiguo en seleccion de armas, corregido ::input; repetir prueba.
- Mas cliente exit0 real: materiales Terror (Cycle/ConVar/BloomAdd delegados a proxies nativos), musica con binder propio por slot, SpawnModeMenus, ReadyCountdown, basemodpanel, Destructible, throwables cliente, melee, TerrorWeapon, SharedTerrorPlayer, TerrorSchemeCompatibility, VoteHud. check_native_systems_ui_*.
- Disparo Terror reescrito dentro de fx_cs_shared nativo con trazas/lag compensation/sonidos CS:GO y mensaje propio TerrorGunShot. IDs Terror separados de economia. Conserva pellet scatter, slug, upgrade impact y penetracion de infectados. Primeros checks native_gun cliente/server exit0; luego se agregaron flags de upgrade explicitos y penetracion, repetir comprobacion final. No probado en juego.
- CAI_ExpresserWithFollowup nativo ahora ejecuta followups de respuestas; solo fallback de radio de bots conserva cola Terror. ai_expresserfollowup.cpp y ai_speechqueue.cpp ya estaban incluidos. Referencias de scopes se conservan con tablas/valores nativos en TerrorScriptScope.h; lookup local-only verifica claves propias.
- Se corrigieron firma, identidad de entidades/autolistas y filtros de colision de NextBot; no se quitaron overrides para ocultar fallos. ShouldAttack recorre jerarquia de behavior/intention y se consulta al entrar en combate.
- Busqueda nav admite equipo en TERROR y usa IsBlocked(team); version native GetNearestNavArea compila. Visibilidad propia accede al estado nativo con API protegida; falta repetir nav Terror tras arreglar ID unsigned del binding de scripts.
- Proyectos propios excluyen tabla terror_usermessages.cpp SDK2013 (envelope real protobuf la reemplaza) y ffmpeg_video_services. Faltan verificar regeneracion/normalizador y colisiones de enlace.
- Ultima compilacion completa ClCompile terminada exit1: cliente 141 errores unicos, servidor 236, ANTES de la mayoria de estas correcciones. Logs build_*_x64_native_systems*. No repetir esas cifras como estado actual sin compilar de nuevo.
- No hay client/server DLL final ni arranque verificado. Objetivo sigue activo. Automatizacion anterior borrada a pedido del usuario. Agentes anteriores agotaron uso hasta 22:57; no reiniciarlos para eludir el limite.


Revision manual 21:15 Lima, errores adjuntos actuales:
- Build completo ClCompile latest_errors: cliente 7 errores unicos, servidor 10, frente a 141/236 del build anterior. Los errores nuevos de ese build se corrigieron despues; se ejecuta Build completo after_latest_fixes para renovar el resultado y llegar al enlace.
- Matchmaking mm_framework.cpp x64 exit0 real (check_latest_matchmaking_x64.log), ahora implementa interfaces nativas de perfil/matchmaking/DLC sobre datos persistidos y Steam real. No equivale a matchmaking.dll enlazado ni lobby probado.
- Movimiento: cabecera cs_gamemovement.h extrae la declaracion exacta nativa SOLO para TERROR; registro global de movimiento usa Terror. Mascaras const/testPlayer, view offset por referencia, view punch nativo, consultas de agua y suelo, colisiones conectadas a TryPlayerMove nativo; CheckForLadders obsoleto eliminado porque LadderMove nativo ya despacha el override propio. Compilacion TerrorGameMovement cliente y servidor exit0 real. Base gamemovement y cs_gamemovement tambien exit0 en ambos.
- GameUI interfaz completa nativa: carga, progreso, dialogos, vistas, contrasena; conserva pantallas propias VGUI. gameui_interface, rungameengine, vloadingprogress, uigamedata, vaddons y vcustomcampaigns exit0 real. No probado visualmente.
- Musica, camaras con SetViewEntity(...,true), vision NextBot, worldspawn y triggers de equipo completo portados selectivamente y verificados exit0. Se conserva logger nativo excluyendo terror_eventlog duplicado.
- FX de disparo y cs_player_shared pasan checks finales cliente/servidor x64; no prueba de gameplay aun.
- Bibliotecas x64: auditoria detecta 22 rutas ausentes cliente y 12 servidor (incluye variantes Debug). Se preparan wrappers VPC propios para recompilar dependencias nativas disponibles. No usar binarios x86 ni bibliotecas vacias. Falta enlace y arranque; L4D2 como unico contenido sigue sin verificar.


Revision 21:45 Lima:
- Cliente y servidor Release x64 completaron ClCompile y llegaron a Link en after_latest_fixes: cero errores C++, primer bloqueo cryptlib.lib ausente. Se reconstruyeron bibliotecas nativas adicionales; ahora solo gcsdk.lib no esta disponible en rutas de enlace.
- Bibliotecas reales en runtime/lib/x64: bitmap, bitmap_byteswap, bonesetup, choreoobjects, dmxloader, mathlib_extended, meshutils, raytrace, resourcefile, responserules_runtime, bzip2, vtf, vpklib, vgui_controls, matsys_controls, particles, videocfg, cryptlib (117 entradas de manifiesto original), protobuf (33 fuentes originales), JPEG y PNG.
- JPEG usa fuentes de otra copia local con jpeglib.h/jconfig.h identicos; procedencia en jpeg_source_provenance.json. Steam import AMD64 comprobado por miembros COFF; Steam DLL AMD64 comprobada por PE y exportaciones de importacion de matchmaking, procedencia separada.
- Compresion DXT adaptada a STB ya incluido en la branch, en vez de NVIDIA ausente. Soporta DXT1/onebit alpha/DXT3/DXT5, bloques parciales y strides. Prueba ejecutada dxt_native_test: PASS 48 casos con decodificador independiente y guard bytes (test_dxt_native.log).
- Matchmaking.dll Release x64 ENLAZADA y CARGADA realmente. Fabrica CreateInterface estandar agregada sin quitar export anterior; MATCHFRAMEWORK_001 devuelve puntero real/IFACE_OK y version desconocida devuelve NULL/IFACE_FAILED. test_matchmaking_load_x64.log. No se ha probado crear lobby o voz.
- Cliente Debug Win32: se reprodujo macro new en attribute_manager.h y variable cl2gc inexistente. Corregidos y checks reales entityoriginmaterialproxy.cpp y clientmode_csnormal.cpp exit0 en Debug Win32. GameUI, scoreboard y clientmode tambien exit0 Debug x64.
- Auditoria de enlace temporal omite gcsdk SOLO con TerrorAuditMissingLibraries=true para enumerar dependencias reales; no publica DLL a runtime. Encontrados y corregidos propietarios duplicados de HUD/Menu/temporizadores y clases de entidades; validacion completa de estos cambios en curso. ClCompile anterior owners tiene errores de nueva integracion de cabeceras de HUD que ya fueron ajustados, comprobar checks nuevos.
- Originales CSGO y juego anterior conservados. No hay client/server finales ni arranque; no declarar juego listo. Las fuentes de gcsdk de otra copia local difieren en 51/55 cabeceras, por eso no se usan como reemplazo binario incompatible.


Revision 23:15 Lima, consolidacion y adjuntos b2d760cf/a76b048c:
- Solucion unica everything-terror.sln: 38 proyectos Terror, Debug/Release x Win32/x64. Las soluciones anteriores y 255 archivos de metadata duplicada se archivaron con sus rutas originales en porting/project_archive/2026-10-23-consolidation. Fuentes originales y juego anterior conservados. BuildTerror.bat acepta plataforma/configuracion; CreateEverythingTerror.bat reconstruye la solucion mantenida.
- Corregidos GUIDs de carpetas de solucion y bibliotecas duplicadas tras fusionar plataformas. Verificacion REAL mediante VisualStudio.DTE.17.0: 38 proyectos C++ cargados, 4 carpetas, cuatro configuraciones cada proyecto; failed=0 en check_visual_studio_project_load.json. Primera comprobacion del probe usaba el GUID del SLN en vez de Project.Kind (COM devuelve 8BC9CEB8), ya corregida y repetida.
- Verificacion MSBuild 152 configuraciones exit0 y cuatro configuraciones de solucion exit0. Nuevo checker incorpora bibliotecas duplicadas, arquitectura Steam y prohibicion de time_t32 en x64; repetir version ampliada.
- Importaciones Steam segun arquitectura, sin usar .lib x86 en x64. inputsystem.dll y launcher.dll Debug x64 COMPILADAS/ENLAZADAS exit0 y publicadas en ../game/bin/x64; logs build_*_Debug_x64_native_steam. filesystem_stdio.dll Debug x64 tambien exit0 (454 warnings/0 errores), supera _USE_32BIT_TIME_T. Launcher EXE Release Win32 y x64 exit0 desde proyectos consolidados.
- Crypto++ usa dependencias normales de proyecto y runtime/lib/<plataforma>/<configuracion>/cryptlib.lib; compilaciones reales separadas de las cuatro variantes, Debug Win32 final exit0. Evita el build recursivo PreLink que chocaba con builds simultaneos del cliente/servidor.
- Chat Terror, centro VGUI, radial, inventario, reticula, espectador y notificaciones HLTV adaptados a sus sistemas existentes; CS conserva Scaleform fuera de TERROR. Se mantiene validacion CEG nativa al inicializar chat. GC web-resource updater sin callsites Terror queda bajo !TERROR, no se agregan CJob falsos.
- Checks ClCompile aislados Debug x64 exit0 reales: clientmode_shared, vgui_centerstringpanel, spectatorgui, terrorcrosshair, terror_hud_chat, clientmode_csnormal, radio_status, weapon_basecsgrenade, weapon_baseitem, weapon_c4, terrorweaponselection, econ_item_system, hltvreplaysystem y c_te_playerdecal. C_cs_player tuvo un error del adaptador GetCenterPrint, corregido; pendiente resultado del build completo actual. Primer intento de checks usaba slash distinto al Include y no invocaba varias unidades: NO contarlo como validacion; se corrigio a identidad XML exacta y compiler_invoked=true.
- Build cliente COMPLETO Debug x64 en curso: build_client_Debug_x64_attachment_fixes.log. Las dependencias se omiten en esta ejecucion porque las 31 bibliotecas Debug x64 reales ya existen y Visual Studio tenia una compilacion independiente activa. No duplicar builds; cl nativos del usuario HostX86/x64 no se detuvieron.
- Servidor Release x64 previamente enlazado y cargado con factories ServerGameDLL005, ServerGameEnts001, ServerGameClients004 reales (test_server_load_x64.log). Matchmaking Release x64 cargado con MATCHFRAMEWORK_001 real. DXT test PASS48, shared-object test PASS44. Son pruebas de componentes, no arranque/mapa/gameplay.
- Contenido propio 33,235 archivos copiados a ../game/left4dead3 (deployment_content.json); SetupL4D2Content.ps1 ahora actualiza staging y salida ../game. Sigue pendiente cliente final, motor y arranque jugable; NO declarar juego listo.
- Los agentes intentaron reanudar despues del reset anunciado 22:57, pero el limite nuevo se reporto hasta 24 octubre 02:21. No reiniciarlos ni cambiar modelos para eludirlo; root sigue trabajando.

Revision posterior: client.dll COMPLETO Debug x64 exit0 (build_client_Debug_x64_attachment_fixes.log, 8210 warnings/0 errores); publicado en ../game/left4dead3/bin/x64. Carga REAL en proceso Python: VClient018 y GameUI011 punteros validos/IFACE_OK; interfaz desconocida rechazada (test_client_load_Debug_x64.log). No se ha ejecutado Init/mapa.
Matsys_controls Debug x64 exit0 despues de escribir PDB directamente junto a la .lib, sin Copy del PDB abierto. PROJECTDIR ahora cadena valida; launcher_main Debug x64 exit0. Steam Audio opcional bajo TERROR_USE_STEAM_AUDIO, default Terror usa mezclador espacial Source real: ruta memoria/stream respeta canales de origen, no se selecciona CHAR_HRTF sin backend y no se compila el worker Phonon. Original CS conserva backend. Lista evaluada de enlace ya no incluye phonon3d por defecto. Motor ClCompile anterior con SDK/PDB modernos exit0, se repite despues de cambiar audio.
QuickHull: agregado proyecto propio con sus cinco implementaciones nativas, cuatro configuraciones, dependencia real de engine y ruta runtime/lib/$(Platform)/$(Configuration)/quickhull.lib. Debug x64 exit0; otras tres configuraciones en comprobacion. everything-terror.sln ahora contiene 39 proyectos. Faltaban tambien soundsystem_lowlevel.lib y steamdatagramlib.lib; no afirmar enlace total del motor hasta resolver esas dependencias.

soundsystem_lowlevel solucionado: proyecto propio con las seis fuentes Windows originales, dependiente real de engine, cuatro configuraciones. Debug y Release para Win32 y x64 compilan exit0; librerias en runtime/lib/<plataforma>/<configuracion>/soundsystem_lowlevel.lib. La API antigua XAudio2 2.7 de enumeracion fue adaptada SOLO TERROR a MMDevice/IAudioClient + XAudio2 2.9 del Windows SDK: nombres/IDs, canales reales, dispositivo predeterminado y seleccion explicita conservados. Original CS sigue con sus llamadas 2.7. Prueba ejecutable Debug x64 exit0: enumera endpoints REALES, valida sus propiedades, crea voz en el endpoint elegido, comprueba ID/estado/canales y cierra sin emitir audio (test_audio_device_native.log). Solucion everything-terror.sln ahora contiene 40 proyectos. El siguiente externo ausente del enlace del motor es steamdatagramlib.lib; no declarar arranque del juego.
QuickHull: confirmadas tambien Release x64, Debug Win32 y Release Win32 exit0 (cuatro configuraciones completas).

Prueba de arranque solicitada tras instalar DLL: desplegados 16 binarios disponibles en ../game/bin (Win32), ../game/bin/x64 (AMD64) y las carpetas propias left4dead3/bin por arquitectura; cada PE comprobado. Steam API Win32 proviene de la instalacion local L4D2, Steam API AMD64 de la procedencia ya validada. deploy_terror_binaries.py registra fuente/hash/arquitectura y rechaza staging de arquitectura incorrecta; deploy_terror_content.py ya lo usa para no volver a copiar DLL x64 en bin Win32.
EJECUCION REAL de ../game/left4dead3.exe -game left4dead3 -novid -windowed -w 800 -h 600 -condebug -console. Debug events de Windows confirman que carga launcher, tier0, vstdlib, Steam API y filesystem propios; sale con codigo 0 al fallar Create de appsystems. Mensajes: "AppFramework : Unable to load module engine.dll!" y "Unable to load interface VCvarQuery001 from engine.dll, requested from EXE." engine.dll no existe aun. Reporte completo launch_game_x64_report.json. Los eventos 0x406d1388 son nombres de hilos del depurador, no crash de acceso. Sin mapa/ventana jugable validada.
Ademas faltan modulos x64 de motor: materialsystem, datacache, studiorender, soundemittersystem, vscript, soundsystem, vguimatsurface, vgui2, valve_avi, vphysics. No se sustituyen con motores binarios L4D2 por incompatibilidad de interfaces. El siguiente trabajo es completar enlace de engine y compilar estos componentes.

Build REAL engine Debug x64 tras despliegue exit1: LINK : fatal error LNK1104: no se puede abrir el archivo '..\lib\public\x64\2015\steamdatagramlib.lib' [C:\Users\GUSTAVO POLONIO\Downloads\cstrike15_src-master\l4d3-csgobranch\engine\engine_terror.vcxproj]
El intento /t:Link aislado fue un no-op (exit0 sin invocar linker); no cuenta como enlace. Resultado valido: build_engine_Debug_x64_after_deployment.log.


Revision 24 octubre: motor engine.dll Debug x64 COMPILADO y desplegado exit0 (build_engine_Debug_x64_sdk_link_console.log). Bibliotecas DirectSound/DirectInput/DXGUID ahora provienen del Windows SDK segun arquitectura; eliminadas rutas legacy x86 DirectX en proyectos Terror mediante assembler persistente. Steam Datagram queda como capacidad opt-in real; transporte directo UDP/P2P conservado, no SDK ficticio.
Compilados/desplegados Debug x64: materialsystem, shaderlib, soundemittersystem, datacache, studiorender, vgui2, valve_avi, soundsystem, vscript y vguimatsurface. Vscript incluye $(IntDir) para init_nut.h generado y declara salida real del CustomBuild. VGUI surface usa host ActiveX existente sin llamadas CEF; retirada dependencia libcef sin consumidores, enlace real exit0.
Deploy actualizado: 26 binarios comprobados por PE/hash, vgui2/src corregido en inventario. Prueba real launcher vuelve a detenerse en vphysics.dll / VPhysics031; ya supera engine. No ventana ni mapa jugable confirmados.
vphysics no tiene implementacion en este arbol. Referencia minecraft-sourceengine contiene wrapper vphysics pero carece de directorio IVP/Havana requerido por su VPC. DLL anterior SDK2013 no instalada: misma cadena VPhysics031 no garantiza ABI; cabeceras difieren en metodos virtuales intercalados (SetSphereRadius, VPhysicsKeyParserCreate), estructuras de superficies y prediccion. Se necesita backend de fisica compatible real, ademas de completar renderizador shaderapidx9 y shaders antes de afirmar arranque completo.

Continuacion 24 octubre: hallada copia IVP/Havana completa en C:/Users/jeffe/Downloads/l4d3-peru/l4d3-engine/ivp (la busqueda anterior solo inspecciono minecraft-sourceengine). Importadas 467 fuentes/cabeceras con SHA256 en ivp_source_provenance.json sin modificar origen. Cinco proyectos propios nuevos Debug/Release Win32/x64: ivp_physics, ivp_compactbuilder, havana_constraints, hk_base, hk_math; las CINCO bibliotecas compilaron realmente Debug x64 sin errores.
Renderizador CS:GO shaderapidx9: 19 fuentes nativas compiladas, enlazadas y desplegadas Debug x64 exit0. D3DX9 real AMD64 de copia local, NVAPI64 oficial NVIDIA con commit fijado 70d337db9186e968eab622f7e786de7e437faf3d y licencia; procedencias en directx_helper_provenance.json y nvapi_sdk_provenance.json. Corregida dependencia real vstdlib. Carga REAL DLL PASS ShaderDeviceMgr001 y ShaderDevice001, desconocida rechazada; test_renderer_load_Debug_x64.log. No prueba de crear dispositivo ni dibujar frame. stdshader_dx9 pendiente, ahora incluido como faltante explicito del inventario.
Wrapper fisico real importado aparte (22 unidades) con manifiesto vphysics_source_provenance.json y proyecto propio. No se reemplazo la interfaz CSGO. Adaptados offsets escalares de datamap con mismos save/restore ops, matrices por referencia y helpers MIN/MAX. IPhysicsCollision metodos nuevos implementados con geometria/radio IVP, trazas reales, parser de keyvalues y propiedad/liberacion de userdata; physics_collide.cpp COMPLETO ClCompile Debug x64 exit0 (check_vphysics_collision_Debug_x64.log). Falta adaptar superficies, parser, objetos, player controller y environment/prediccion; vphysics.dll TODAVIA NO enlazada.
Solucion contiene 58 proyectos propios. Ultimo build completo del wrapper es solo ClCompile y falla en interfaces restantes; no confundir estado de PowerShell con exit del compilador. Juego sigue bloqueado en VPhysics031; shaders restantes y simulacion/mapa pendientes.
Prueba audio con memoverride real: enumera endpoints y crea/cierra voz, pero proceso NO termino tras imprimir PASS. Terminada solo instancia propia PID4496 mediante CIM tras verificar ruta; anotado test_audio_device_native_allocator_shutdown_note.txt. Esta variante no es prueba limpia exit0. No ocultar ni dar por resuelto el cierre del asignador.

Actualizacion posterior: usuario pide NO abrir juego mientras juega L4D2. No ejecutar probe_game_launch.py ni launcher hasta nueva autorizacion/fin de partida. Restriccion no detiene compilaciones ni pruebas de consola sin interfaz/audio.
vphysics.dll Debug x64 ya compilo y se desplego realmente (build_vphysics_Debug_x64_prediction2.log exit0), con parser de reglas/friccion de ragdoll, contactos de jugador, superficies walk/run separadas y save ops existentes. Objetos agregan radio real IVP, cambio de controlador de gravedad, hints y sincronizacion; entorno agrega controlador IVP de gravedad alternativa, replay por comando de snapshots reales de pose/velocidad/sleep con serial contra reutilizacion de punteros, correcciones de servidor y liberacion diferida de colisiones. No son funciones vacias.
physics_native_test.exe Debug x64 ejecutado SIN juego/ventana/audio, exit0: 19 checks, cero assertions. Prueba interfaces actuales, rechazo desconocida, superficies y gait por nombre case-insensitive, save-ops, ragdoll collision pairs/friccion, userdata, radio, esfera cae sobre caja (z2.478251), cambio real a gravedad ascendente, replay de snapshots y correccion de servidor, cierre de objetos/entorno. test_physics_native_Debug_x64.log/json. Primer fallo fue comparacion de mayusculas en el test, nombres de sonidos son case-insensitive; datos reales walk.left/run.left distintos. Esto NO verifica todo netcode ni gameplay.
stdshader_dx9_terror.vcxproj agregado: 146 fuentes CSGO nativas + asignador, todas compilan/enlazan Debug x64 y DLL instalada (build_stdshader_dx9_Debug_x64_first.log exit0). Solucion59 proyectos; shader bytecode VCS completo aun falta (solo4 VCS en fuente, ningun bank propio completo desplegado). No declarar render en juego validado.
Ultimo probe de arranque ejecutado ANTES de prohibicion: exit4294967295 y assertions CDbgMemAlloc::RegisterDeallocation, solo launcher/Steam/vstdlib/tier0 cargados. vphysics y shaderdll compilan despues pero ese fallo temprano de asignador requiere investigar sin arrancar juego. Prueba fisica de consola no reproduce assertions.

Usuario termino partida y autoriza de nuevo probar arranque (24 octubre). Depurador local VS se configura como proyecto anterior: comando EXE desplegado, working directory ../game y -game absoluto left4dead3; x64 left4dead3.exe, Win32 left4dead3_x86.exe. Assembler genera .vcxproj.user propios sin reemplazar otras preferencias.
Corregido fallo real de asignador debug: CMemoryStack de CKeyValuesSystem registra m_pszAllocOwner dinamico, m_StatMap_FileLine retenia pointer trasfree y perdia orden, insertando claves duplicadas. Diagnosticos verificaron nombre liberado y dos claves identicas. FindOrCreateEntry ahora interna cada nombre bajo TERROR en el almacenamiento persistente ya existente. Quitada instrumentacion temporal; assertions intactas. tier0 Debug x64 recompilada/desplegada exit0. Test stdshader load/unload ahora exit0/ceroassert; test16modulos motor carga/descarga TODOS exit0/ceroassert con Shutdown filesystem segun contrato (test_module_native_core_lifecycle.json).

Depurador local configurado mediante assembler para60proyectos en ../game/left4dead3.exe x64 y left4dead3_x86.exe Win32, workingdirectory ../game y mod absoluto. Launcher Terror ya elige left4dead3 por defecto en lugar de csgo; EXE fija cwd a su carpeta. Ambos Debugx64 compilados/desplegados exit0. Localize nativo compilado/desplegado. Probe arranque supera dependencias anteriores; detecta etiqueta literal game+mod+mod_write+default_write_path, que CSGO no divide; primer GAME externo se convertia MOD y DEFAULT_WRITE_PATH apuntaba VPK L4D2. Corregidas las cuatro rutas como entradas separadas en template/staging/deploy. No declarar arranque listo: anterior prueba produjo firstchance AV y proceso vivo, se requiere diagnostico mas preciso.
MSBuild confirma propiedades reales Debugx64 LocalDebuggerCommand=../game/left4dead3.exe, WorkingDirectory=../game y argumentos mod absoluto. No nuevo probe mientras procesos iniciados por usuario PID15400 (padre10432) y11296 activos; no se terminaron. Probe futuro registra instruccion y direccion de falta en AV para diagnostico exacto.

Error mostrado Unable to load version from steam.inf: deploy contenia steam.inf L4D2 con NetworkVersion/PatchVersion/ProductName/appID y faltaban ClientVersion/ServerVersion. Parser nativo ParseSteamInfFile requiere exactamente cinco campos. Agregado steam.inf propio Terror en staging/deploy con PatchVersion0.1.0.0,ClientVersion1,ServerVersion1,ProductNameleft4dead3,AppID480 coherente con gameinfo perfil desarrollo; anteriores respaldados. Deploy valida los5campos para evitar regresion. No alterado parser ni comprobaciones Steam ni instalacionL4D2. No repetir arranque mientras instancias previas abiertas.

Materiales inicio: extraidas26entradas materials/console de pak01 L4D2 instalado, con CRC32 y hash verificados; copiadas solo ausentes a staging/deploy, originalesSteam intactos. L4D2 NO contiene console/logo.vtf: se instala su textura startup_loading.vtf real bajo ruta logo.vtf exigida por CS:GO +VMT UnlitGeneric propio. Procedencia l4d2_boot_materials_provenance.json. Pendiente repetir arranque tras cerrar instancia con dialogo.

Revision 24 octubre, factories de arranque: confirmados registros simultaneos de weapon_molotov (MolotovGrenade nativo y CMolotov Terror) y predicted_viewmodel (PredictedViewModel nativo y CTerrorViewModel Terror). Protegidos LINK_ENTITY_TO_CLASS_ALIASED nativos y PRECACHE_REGISTER del molotov con #ifndef TERROR. Se mantienen clases, metodos y tablas de red base; CTerrorViewModel sigue heredando CPredictedViewModel. Auditadas coincidencias de registros en unidades incluidas de cliente/servidor: restantes propietarios nativos ya protegidos o comentados. Primer build Debug x64 fallo por server.pch ausente; regenerado, retry completo con CL_MPCount=2 en curso. No afirmar aun ausencia de crash ni juego listo. Logs build_server_Debug_x64_factory_owners_retry.log y build_client_Debug_x64_factory_owners.log.

24 octubre: factories corregidas y VERIFICADAS Debug x64. Build servidor/client exit0 y publicados en ../game/left4dead3/bin/x64. Prueba nativa conjunta test_client_server_factory_owners.json: exit0, load_failures0, assertions0. No quitar clases base ni tablas de red.
Cierre real capturado: faltaba scenefilecache.dll/SceneFileCache002. Agregado proyecto propio desde metadata nativa conservada, 4 configs, compilado/enlazado/deploy Debug x64 exit0 (build_scenefilecache_Debug_x64.log); solucion61proyectos, deploy inventaria modulo.
Siguiente fallo real: MATCHFRAMEWORK_001 Init exigia s_Host antes de GameUI. Corregido ciclo: Connect idempotente; Init valida conexion/filesystem, espera cliente para RunFrame; Shutdown idempotente y Disconnect limpia tiers/ConVars. Build matchmaking Debug x64 exit0/deploy; siguiente arranque supera ese fallo. No lobby/gameplay probado.
Scene image propia era v2, CSGO requiere v3. Convertidas10203escenas verificando CRC de cada VCD origen (10203/10203), conservando bytes compilados y listas de sonidos exactamente. Campo lastspeech de VCD coincidente, mismo ultimo SPEAK end/start que FindLastSpeakTime. No relajada validacion nativa. Backup v2 y hashes en scene_image_conversion.json; herramienta convert_terror_scene_image_v3.py. Nuevo indice instalado staging/deploy.
Traza usuario confirma NULL g_pScaleformUI en Host_Init. Guardas !TERROR en rutas ejecutables Scaleform de host, baseclientstate, keys, adquisicion appfactory y progreso VGUI; declaraciones/ABI conservados, VGUI ejecuta su render real. Engine Debug x64 build/enlace/deploy exit0 (build_engine_Debug_x64_without_scaleform.log). Nueva prueba de arranque en curso; no declarar menu/mapa verificado.

INCLUDE_SCALEFORM DESACTIVADO definitivamente (solicitud usuario): retirado de PreprocessorDefinitions de todos los proyectos Terror y agregado /U INCLUDE_SCALEFORM global en Directory.Build.targets con generacion persistente assemble_everything_terror.py. Motor/materiales/input antes lo definian; cliente no: IMatRenderContext tenia distinto orden de vtable y FindLookup saltaba a RenderScaleformSlot. No agregar guardas NULL para ocultar este desajuste.
Engine, materialsystem e inputsystem Debug x64 recompilados/enlazados/deploy exit0 sin macro; tlogs CL confirman /U en los tres. Adaptadas referencias restantes a slots begin/end en view/gl_screen, proveedor avatar y modos de threading. custom_material incluye explicitamente IMaterial que antes obtenia accidentalmente via Scaleform. D3DX9 real por arquitectura mapeado tambien para lib Debug en assembler. Original CS conserva sus macros y fuentes bajo guardas.
PRUEBA REAL de60segundos: supera ClientModeCSNormal::Init/FindColorCorrection, GameUI runtime inicializado e interfaz activada; proceso sigue vivo, ninguna excepcion0xc0000005 ni segunda oportunidad. Reporte launch_scaleform_disabled_verified.json y launch_scaleform_fully_disabled_console.log. Eventos0x406d1388 son nombres de hilos. Persisten dos asserts vpklib/packedstore.cpp1442 y fuentes Linux ausentes. No mapa/partida verificados; no declarar port completo.

24 octubre, copia manual juego anterior: confirmado gameinfo SDK2013 combinado sobrescribio rutas CS:GO, steam.inf antiguo sin ClientVersion y scenes.image v2. Reparadas rutas separadas, preservado pak01 propio tras loose y L4D2 montado; restaurados24DLLDebugx64 desde builds nativos y escenas v3 CRC-verificadas, respaldo completo en C:\Users\GUSTAVO POLONIO\Downloads\cstrike15_src-master\l4d3-csgobranch\porting\deployment_backup\20261024-094619-legacy-game-import. Hash cliente/motor deploy coincide con build. Cliente FFmpeg compila/enlaza/deploy exit0 en build_client_Debug_x64_view_init_diagnostic.log. Init del cliente ahora valida bInitSuccess antes de continuar; no inicializar view artificialmente tras fallo. Prueba detecto scenesv2 y se reparo; repeticion impedida por otra instancia del usuario PID35476 abierta desde VS. No cerrada. Arranque nuevo y audio/video siguen pendientes de validacion.

24 octubre, soporte BSP nativo L4D2: tomado como referencia public/l4d3_bsp_header.h del motor anterior. Nuevo public/terror_bsp_header.h decodifica tabla v21 L4D2 (version,offset,length,fourCC) a representacion CSGO en memoria, preserva compresion y valida limites. Integrado bajo TERROR en lectura mapa disco/memoria, Map_IsValid, CRC y montaje ZIP del BSP suelto/en VPK. No se modifican mapas originales. Builds completos engine y filesystem Debug x64 exit0, logs build_engine_Debug_x64_l4d2_bsp.log y build_filesystem_Debug_x64_l4d2_bsp.log, DLL desplegados.
Validacion con BSP reales Steam: cuatro mapas Dead Center, 64 lumps/mapa dentro de limites; ZIP interno legible con 1720/857/1323/450 entradas. Evidencia test_l4d2_bsp_real_maps.json. Prueba real c1m1 supera anterior bad LUMP_TEXINFO y assert bCentralDirRecord: llega a Host_NewGame y posterior inicializacion reglas/cliente. NO gameplay verificado. Persisten asserts de shaders DISTANCEALPHA/OUTLINE deshabilitados en combos CSGO, tamanos estructuras superficies x64 y VPK hashes; faltan materiales customization y GameModes CSGO. Ultimo probe PID31092 vivo al timeout55s sin AV registrada; attach posterior fallo porque instancia ya no disponible. Logs launch_l4d2_bsp_isolated.log/launch_l4d2_bsp_attach.log. Investigar cierre tardio antes de afirmar compatibilidad completa.
Audio: engine incluye reconstruccion de entradas cache Format0 cuando WAV real existe en GAME montado (antes solo BSP). Consola confirma Forced rebuild of mounted cache sound y canal musica L4D2; no validada escucha efectiva. FFmpeg propio restaurado, bibliotecas/DLL AMD64 reales desplegadas, cinco fondos Bink abren via backend FFmpeg en prueba de componente; no prueba visual definitiva de reproduccion.

24 octubre, crash Mod_LoadFaces/MSurf_FirstVertIndex: causa concreta en Hunk_AllocNameAlignedClear_: cast puntero a unsigned long (32 bits en Windows x64) trunca direccion. Reparado bajo TERROR con size_t tanto direccion como mascara, preservando Win32. Actualizadas comprobaciones de tamanos reales x64 msurface2_t48 y msurfacelighting_t40; Win32 conserva32. Motor Debug x64 COMPILA y ENLAZA (build_engine_Debug_x64_surface_pointer_retry.log), engine/build_terror/x64/Debug/engine.dll SHA256 3AC2F584119892113EA3F9B88CDC5A3C87707632FB79D7CC7FB00776A37F050D. Despliegue FALLA porque instancia usuario VisualStudio PID30968 retiene game/bin/x64/engine.dll; copia desplegada aun hash0462F401231DF680785FEEE9F7E3CD9A870EA1F6B402E51934BB7D5D1C8D6991. No terminada instancia usuario. Al cerrar depurador repetir build para publicar y probar mapa. PDB linker propio cambiado engine.surface64.pdb porque engine.audio.pdb bloqueado. No mapa probado con DLL corregida todavia.

24 octubre, auditoria fuentes proyecto anterior: audit_terror_sources.py genera terror_source_audit.json; conclusiones/reemplazos en TERROR_SOURCE_AUDIT.md. Fuentes/cabeceras propias Terror todas presentes fisicamente; FFmpeg estaba en vcxproj pero no VPC, agregado con includes/deps WIN64. Detectado func_elevator.cpp no compilado: agregado a servidor, VPC y assembler persistente; pendiente resultado build. No activar input/prediction/playermove/rootpanel/CSheet SDK2013 en paralelo con sus propietarios nativos.
Log usuario 07db34e6 confirma soundprecache full y Host_Error PrecacheSound Producer/LostCall05.wav overflow. MAX_SOUND_INDEX_BITS era13; Terror anterior usa15. Ampliado bajo TERROR a15 (32768) para motor/client/server; protocolo sonido nativo protobuf uint32. Engine y client Debug x64 builds completos exit0 (build_*_Debug_x64_sound_capacity.log); servidor en curso en esta anotacion. Compilacion con TerrorNoDeploy=true para publicar conjunto coherente despues. No prueba mapa actualizada aun.

24 octubre, continuacion: servidor Debug x64 tambien exit0 en build_server_Debug_x64_sound_capacity.log (6m31s), func_elevator.cpp compila y enlaza. Publicados engine/client/server con soundprecache32768. Prueba real c1m1 supera overflow Producer/LostCall05; posterior AV real capturada en studiorender.dll+0x1df920, simbolos locales resuelven studiorendercontext.cpp1152/GetNumBoneWeights. Log launch_l4d2_sound_capacity_followup.log. No atribuir cierre a soundprecache ya reparado.
Causa de modelos comprobada: VTX sueltos mod usan grupos25bytes y tiras27bytes; CSGO espera33/35 con campos topology. Nuevo public/terror_vtx_compat.h valida rangos y convierte arbol de cabeceras en memoria, preserva datos originales vertices/indices/bones/materiales y archivos en disco. Integrado en CMDLCache::BuildHardwareData bajo TERROR; VPC propio datacache_terror.vpc. Test C++ real test_vtx_compat.exe:1482modelos sueltos PASS, cero batches fallidos; verifica relectura nativa, preservacion bytes originales y rechazo de cabecera truncada/offsetfuera de rango. Evidencia test_vtx_compat_all_loose_models.log. DLL datacache construido por VS contiene el adaptador (comprobado string), pero mapa con adaptador aun no probado.
Usuario pide ampliar limites:18definiciones bajo TERROR en expanded_terror_limits.json. Entidades8192, modelos8192 (SPbit14/MPbit13 y effect_dispatch sincronizados), genericos4096, decals2048, escenas32768, particulas8192; BSPsubmodelos4096,brushes32768,entidades32768,texinfo32768,texdata8192,lighting64MiB,vis32MiB,worldlights16384,cubemaps4096,texturastringdata1MiB. No se alteran campos BSP16bits ni codificacion de coordenadas: no afirmar espacio coordenadas mayor ni mapas fusionados automaticamente. VS recompila modulos actualmente; pendiente validacion build propia y mapa/parroquia.

24 octubre, estado verificado posterior: build_everything_Debug_x64_vtx_expanded_limits.log exit0 solucion completa; publicados24DLLx64 con hashes en deploy_x64_vtx_expanded_limits.json. Lector VTX supera GetNumBoneWeights y precarga brazos/infectados en mapa. Prueba inicial posterior detecta fatal GetCSWpnData para garras y armas CSGO, no tier0 como causa primaria. Usuario pide eliminar mensaje normalizado: retirado DevMsg; binario datacache nuevo comprobado sin literal, coincide instalado.
Carga arma: nuevo EnsureWeaponInfoLoaded lee/parsea script real si no estuvo en manifiesto inicial, llamado desde CBaseCombatWeapon::Precache antes de consultar tracer. Mantiene fallo real si no existe archivo; sin datos ficticios. Parser acepta equipos Survivor/Zombie/Infected y claw/melee como categoria nativa cuchillo. build_everything_Debug_x64_weapon_script_final.log exit0; hashes client/server/datacache instalados coinciden. Prueba REAL launch_weapon_script_real_load.log: garras superadas; scripts ausentes exclusivamente10armas nativasCSGO (smoke/tag/inc/he/flash/decoy/c4/knives/healthshot), aun registradas para precarga automatica. Protegidos SOLO esos registros con !TERROR, conservadas clases/factories. Se compilaron primeros cambios exit0 en build_everything_Debug_x64_weapon_precache_owners.log; dos guardas c4/inc completadas despues.
Captura nativa StackWalk64 funcional en porting/tests/capture_native_stack.py. Siguiente AV cbase.cpp464 desde func_elevator.cpp154: puntero inputSource convertido a int antes de sumar fieldOffset. Reparado bajo TERROR con aritmetica de bytes de ancho nativo.
Municion faltante detectada en prueba: GetAmmoDef activo CSGO carecia del bloqueTerror del cs_gamerules.cpp anterior. Nuevo TerrorAmmoDef.h registra17tipos reales+reservas originales via CAmmoDef nativo, preserva municiones CSGO; MAX_AMMO_TYPES/SLOTS64 bajo TERROR para ambosmodulos. Integrado cs_gamerules.cpp y VPCs. En compilacion completa build_everything_Debug_x64_terror_ammo.log (sesion13880). Modelo dropped en CTerrorWeaponInfo::Parse conserva playermodel L4D en vez de sufijo CSGO inexistente. Falta terminarcompilar/publicar/volverprobar sin fatal de armas y ascensor; no gameplay verificado.
Probe admite --allowmultiple usando VPROJECT y bandera nativa del launcher, puertos27025/27035 propios, para no cerrar debugger usuario; no cambios permanentes de ambiente ni restricciones Steam. Usado ultima prueba PID6176, finalizo con AV del ascensor. No dejar otra instancia antes de comprobar procesos.

24 octubre, VERIFICACION final de esta reparacion: build_everything_Debug_x64_terror_ammo.log exit0 y pasada final build_everything_Debug_x64_terror_ammo_verified.log exit0 (0errores). Publicados24DLLx64, hashes deploy_weapon_ammo_fix_x64.json. C1m1_hotel REAL110segundos: proceso vivo al timeout, AV0, fatal_weapon_messages0, weapon_load_failures0, undefined_ammo_messages0, normalization_messages0, sceneoverflow0. Evidencia weapon_precache_fix_verification.json y launch_terror_ammo_elevator_fixed_report.json. Estadisticas del mapa:1238entidades;745/8192modelos;11096/32768sonidos;15775/32768escenas. Supera garras, precargas nativas y ascensor. Se detiene solo instancia propia26964 tras verificar PID/ruta/banderas. No se declara gameplay ni migracion completos. Persisten errores VScript __vrefs al crear ChallengeScript y falta director_base.nut, particulas/effects no reconocidos, avisos VPK/materiales. Siguiente trabajo revisar inicializacion VM y scripts del contenido L4D2. Comprobacion visual mediante skill computer-use no pudo inicializar node_repl (failed to write kernel assets, os error3); no screenshot ni mundo renderizado verificados.

24 octubre, usuario fbb37f8d: rechazo real Host_Error Overflow error writing string table baseline Scenes (no crash AV); ascensor DT ahora resuelto por nuevo cliente TerrorFuncElevator.cpp, VPC/generador y build_client_Debug_x64_elevator_receiver.log exit0/publicado. TablaScenes ampliada pero bloque conexion aun262140bytes. Se amplia bajoTERROR NET_MAX_PAYLOAD a2097148 y bits21, DELTASIZE_BITS25, temporal baseline2MiB. Ambos extremos se deben recompilar juntos; no publicar parcial. Botchicken GetHullMins/Maxs ahora OBB locales en vez WorldAlign que exige boundsworld (assertspam2712). net_chan transferencia grande usa scratchheap en vez array2MiBstack. Build completo en curso build_everything_Debug_x64_signon_capacity.log sesion45160; requiere repetir tras ultima edicion net_chan para asegurar salida coherente. Sin nueva prueba mapa validada aun. Preservar objetivoactivo.

24 octubre, compilacion solicitada por usuario: detectados builds VS y propio simultaneos; cancelados procesos compilacion (IDE conservado), build controlado /m1 CL_MPCount2. Primerbuild detecta assert compile StringTableBuff<300KiB por ampliacion red. Reparado bajoTERROR con net_scratchbuffer_t heap y longitud explicita NET_MAX_PAYLOAD. Reintento solucion completa build_everything_Debug_x64_controlled_verified.log EXIT0,0errores. Publicados24DLLDebugx64 con hashes deploy_controlled_build_x64.json. Incluye receptor DT_FuncElevator y ampliacion protocolo conexion2MiB. Falta probar conexion real y movimiento tras publicacion; no gameplayverificado. No depender de estado No responde de VisualStudio para juzgar build.

24 octubre, StackOverflow SendDatagram reportado usuario70a04e84: NET_MAX_MESSAGE ampliado2MiB seguia en arrays automaticos. Comparado motor anterior: mismo array pero payloadmenor; no funcion faltante. Movidos19arrays locales grandes (datagramas/demos/HLTV/replay/snapshot) a CUtlMemory RAIIheap, referenciasarraypreservan sizeof; estructuras persistentes LONGPACKET/steam no alteradas. Replay _alloca tambien heap. Manifest network_heap_buffers.json. Engine Debugx64 build_engine_Debug_x64_network_heap.log EXIT0, instalado. Prueba real180segundos launch_network_heap_c1m1_report.json: PID11552 vivo, excepcionesnoThreadName0 (incluye StackOverflow0 yAV0); envia signon184996/2097148 y avanza construccioncachevocescliente. No movimiento/jugabilidad confirmados; proceso propio sigue vivo construyendocache, no reiniciar mientras activo sin inspeccion. No reclamar completitud.

24 octubre, carga infinita/assert datamanager203: captura REAL en cache_unlock_stack_verified.json identifica IVP_SurfaceManager_VirtualMesh::remove_reference_to_ledge -> CDataManagerBase::UnlockResource durante simulacion. Constructor IVP_Contact_Point no tomaba referencias propias de ledges pero destructor las liberaba. BajoTERROR adquiere referencias para objetos IVP_POLYGON al construir contacto, mantiene liberacion. Compilados IVP/vphysics/datacache exit0 (build_*_contact_refs_final.log). Prueba real180s: lockCountassert0, AV0, vivo; launch_contact_refs_first_verification.json. Carga/movimiento aun NO confirmados: sigue reconstruccion cacheaudio. Retirado mensaje porvoz Forced rebuild... bajoTERROR, engine compila exit0 build_engine_quiet_sound_cache.log. Publicados engine/vphysics/datacache finales tras terminar instancia propia27316. Instrumentacion temporal modelos retirada.
Regresion physics_native_test.cpp ampliada suelo virtual compila pero NO PASA: assert worst_case_speed > max_coll_speed (ivp_mindist_event.cxx1098), posteriorAV; test_physics_virtual_contact.log. No presentar test antiguo19checks como validacion de mallasvirtuales. Pendientes prueba carga completa, caching audio y regresionvirtualmesh, VScript/particulas. Goalactivo, sin declarar juego listo.

24 octubre, auditoria arquitectura solicitada: porting/tools/audit_architecture.py inventaria2978unidades compiladas,249candidatos y avisosC4311/C4302/C4312; architecture_audit.json/ARCHITECTURE_AUDIT.md. NO revision exhaustiva completada: candidatos incluyen escalares,sentinelas y rutasconsola que requieren clasificacion. Se preservan Win32/x64 y salidas separadas EXEx86/rootEXEx64 + bin/binx64,clientserveridem. FFmpeglibsactualesAMD64solo (architecture_dependencies.json): Win32completo aunnoverificado,requiereexternosx86compatibles.
Corregido QueryCacheKey_t::ComputeHashIndex: m_nOffsetMode es array; se estaba convirtiendo SU DIRECCION a32 via size_cast. Ahora suma m_nOffsetMode[i] bajoTERROR, sin eliminar debuggerbreakglobal ni truncardirecciones. Tambien lightmaps alineacionuintp, bonesetup rangosuintp, XAudio callback indicepequeno empaquetadoviaintp y size_castchecked. Rutasoriginalespreservadas. Servidor incluye filtro dynamic_cast CCSBot para no llamar callbacksCS sobre SurvivorBot/InfectedBot. Build servidor exit0 build_server_x64_queryhash_bot_types.log; solucioncompleta exit0 build_everything_x64_pointer_width_verified.log,24DLLpublicados hashesdeploy_pointer_width_x64.json.
Prueba REAL Win32 adaptadorVTX: test_vtx_compat_x86.exe PE0x14c,1482modelos0batchesfallidos (test_vtx_compat_x86_result.json). No confundir con juegoWin32completo. Prueba mapa x64 en curso launch_pointer_width_roundstart.log sesion69286 timeout400s; no gameplayconfirmado,goalactivo.

24 octubre, segunda ronda auditoria32/64: MakeFailCode en ai_task.h truncaba direccion de texto (int)(intp); corregido bajoTERROR por CStringRegistry con IDsint conservando FIELD_INTEGER/restauracion original. TaskFailureToString consulta registro. Prefetch dospuntos en r_studiodraw y ValidStackAddress usanuintp bajoTERROR. Solucionx64 build_x64_pointer_prefetch_final.log EXIT0 y24DLL publicados deploy_x64_ai_ids_prefetch_ammo.json. Cierre REAL test23180 en C_CSPlayer::RecordAmmoForRound c_cs_player.cpp3680 por GetItemDefinitionnullptr; bajoTERROR conserva municion sin datosinventarioCSGO. Evidencia launch_pointer_width_roundstart_report.json.
Win32 buildreal en curso sesion23549 build_Win32_architecture_validation.log: primerafalla ordenbitmap_byteswap ybitmap; corregidas referencias de dependencias staticas en bitmap/particles/matsys_controls +generador (grafo revisado sin ciclos). Requiere repetirbuildtras primerapasa, no publicar32incompleto. FFmpeg32todaviaausente. Auditoriascriptahorapreserva clasificacionessemanticas.
Prueba nueva PID25976 bloqueada por instanciaunica: L4D2usuarioPID7100 activo; cerrada SOLOinstanciapropia. Relanzada opcionnativa -allowmultiple con puertosdistintos, PID11872 sesion71907 launch_x64_ai_ids_multiple.log. Captura ai_ids_map_loading_stack.json indica scr_disabled_for_loading->V_RenderVGuiOnly, NOdemuestramundovisible/movimiento. Computeruse node_repl y cuafallan kernelassets os3: noverificacionvisual. Mantenergoalactivo.

24 octubre, imagen usuario: mundo visible pero mal, fatal indices33030>32768 yNaNboundsclientleafsystem567. Prioridad render. TERROR INDEX_BUFFER_SIZE ahora98304(3*32768); vertices32768 e indices16bits se conservan; assertion CMeshBuilder usa limitecompartido. Nuevo TerrorSkyLDR.cpp desdeSky_DX9 anterior, flagsBindTextureCSGO y nullformatsafe; sky_hdr_dx9.cpp seleccionaLDR siHDRnone o materialBASEsinHDR. VPCstdshader_dx9_terror.vpc+proyectogeneradormantienenfiles. Fullx64 build_x64_render_sky_symbols_isolated.log EXIT0 usando /p:TerrorPdbSuffix=.renderfixA paraevitarPDBbloqueadosporVS; propiedadopcional en25proyectos+generador.
ShaderInfected completo trasladadodelSDKanterior:2cpp,2headers+woundsmaterialHLSL,4FXC+4indices.inc. AdaptadosBindFlags,SM3GetShadowFilterMode,compare-depthbind,constructoresindices,PI commandslighting/modulationpreservaalfa. HLSLadaptan SrgbGammaToLinearvector, profundidadcViewProj, CalcNonFixedFunctionFog y llamadasnativeDiffuse/Specular. C++DLLbuild_infected_shader_native_pi_fixed.log EXIT0. 8HLSLtestsPASS conD3DCompile real contraheadersCSGO: test_infected_native_hlsl.json. DLLregistro165shaders: Infected/Sky_DX9/Sky_HDR_DX9 presentes test_native_render_shader_registration.json. No visual/gameplayverificados.
Diagnostico clienteprimeraNaNAABB emiteentity/model/origin/bounds sinclampniocultarassert. Probeagrega capturasrender_bounds_stack/index_overflow_stack. UsergamePID22292 bajoVS13264 preservado. Pruebaaislada runtime_render_probe conbinarios24x64 nuevos; assetsGAME/MODoriginalmontados, platformjunctionalgame/platform; HLSLinfectednuevoscopiadossolo6filesen platform/shaders/src. PrimerPID16424 bloqueadoSendMessageWM_COPYDATA porqueotrojuegoenVSpausado: capturareal render_probe_startup_stack.json. CerradoSOLOnuestroPID16424. shaderdevicebase ahoraSendMessageTimeout1000ms TERROR; build_shaderapi_bounded_ipc.log EXIT0, instaladoSOLOruntime_render_probe. Nueva pruebaPID8604 sesion86908 launch_render_probe_bounded_ipc.log timeout400sec. Ya superaarranque y precarga respuesta; comprobarresultadoaldarcontinuacion. LasDLLnuevasdeestafasenosepublicaronen game/bin/x64 porqueuserinstanciasigueabierta; mantenercoherencia antesdepublicar.
Win32pausadoprioridadrender: NVAPIoficialx86descargado(commit/licencia/hash runtime/lib/Win32/sdk/nvapi-source.json),shaderapiWin32 enlazaEXIT0 build_shaderapi_Win32_official_nvapi.log. ClienteWin32falla28externosFFmpegAMD64; bibliotecasx86pendientes. MSYS2portableoficial enC:/Temp/terror-build-tools/msys64 con make/diffutils/pkgconfinstalados; FFmpegfuenteoficialABI63preparada, procedenciaporting/ffmpeg_win32_source.json. No buildFFmpegauniniciado. No eliminarcodigoWin32/x64 niresetearoriginal.

24oct continuacionrender: prueba8604 completa400s vivo sinAV, pero posterior EngineError real vertices49188>49152; quedan NaNbounds renderable sinmodelo yWeaponData invalid. Archive launch_render_first_frames_report.json y render_first_frames_console.log. Se corrige limiteanunciado de verticesDINAMICOS en GetMaxToRender/GetMaxVerticesToRender aVERTEX_BUFFER_SIZE32768 bajoTERROR; meshasestaticasconservan65535. Esto mantieneVertexIDbuffer32768 ycalcmesh coherentes con98304indices.
GetWpnData ahoraresuelve scriptREAL bajoTERROR sihandleinvalid (GetClassname/encryptionkey), GetCSWpnData realizaestaresolucionANTESdeassert/typedcast; sepreservafatalparaarchivosausentes. UltimobuildsolucionEXIT0 build_render_weapon_data_initialization.log; clienteañadediagnosticotypeid exacto build_client_renderable_type.log EXIT0. Nuevosdiagnosticos one-shot Missing weapon data classname/entity e Invalid particle bounds effectname, conservanassertsinclamp. Probe captura weapon_data_stack/particle_bounds_stack.
Prueba actual rootruntime_render_probe actualizada24DLL; PID37460 sesion13293 timeout500s launch_render_batch_weapon_corrected.log iniciada18:48:03 (revalidarprocesoreal,no reiniciarporobservaciontimeout). UsuarioahoratieneinstanciadegameprimaryPID16080; no cerrarla. Todas24DLLprimarysiguenanteriores vsstaged, nolosnuevosfixes; no fingirinstalacionprimary. Esperaresultadoprivatemapantespublicarcoherente.
TestnativoStudioMDL32/64compiladoYEJECUTADOtest_studio_disk_layout.cpp: Win32ptr4/x64ptr8, ambosmodel148,mesh116,meshvertexdata44,header408; asserts offsets108/48PASS. Evidencia test_studio_disk_layout_both.json ydoslogs. No ampliarcamposserializadosporqueestantamaniocorrecto. Goalactivo:render/gameplayNOdemostradoscorrectos.

24oct19:24 solicitud laptop: config.cfg ajustado efectos bajos/texturasmedias/anisotropico2x/60FPS, teclas preservadas y respaldo config_backup/20261024-185949 (laptop_config_adjustment.json). Clase real invalida en diagnostico: Fire Particle Singleton [sky], CFireParticle count0 radiusNaN; constructor CParticleEffectBinding llamaba setter que compara radio previo sin inicializar. BajoTERROR inicializacion directa0 sin consultar memoria anterior. UV legacy CParticleSubTexture inicializa ambos ejes (antes [0] repetido). Avisos/asserts conservados para detectar errores restantes.
Audiodemora verificada por stack main24392 en RebuildCacheData->GetCacheData->ParseDataChunk->GetDataPointer->asyncwait. ParseDataChunk ahora omite lecturaPCM solo cuando m_bIsRebuildingCache; conserva formato, ADPCM,samplecounts y recorrido RIFF de sentencechunks; reproduccionnormal mantiene carga y conversion. SetRebuildingCache ya ocurria antesGetCacheData; constructor no parsea RIFF enPC (no era el defecto).
Solucion Debugx64 build_particle_radius_audio_metadata.log EXIT0, PDBsuffix.renderfixC. Instaladas24DLL en game yrootprueba con SHA256 ybackups deploy_particle_audio_x64.json (particle-audio-20261024-192140). Antes ya instaladas24DLL rondaB (deploy_render_laptop_x64.json), classmap alias C_Name resuelve GetClassname real y fogInfectedusa fogcombo nativo. Instancia anterior18604 termino; causa final no capturada al estar probe separado. Nueva prueba aislada PID33172 timeout180s launch_particle_radius_audio_metadata.log en curso. No visual/gameplaycorrectos confirmados; Win32completo yotrosfallos pendientes.

19:29 prueba33172 180s+180s sigueviva, reportes launch_particle_radius_initial_report.json y launch_particle_radius_continued_report.json. Sin excepcionesno manejadas ni AV; consolaAPPEND separada del historico comparando prefijoexacto before_particle_radius_console.log: diagnosticosNaNradius/leafsystem/weapondata/overflows0 en tramoactual, pero todavia precarga, NO confirma desaparicionvisible. Stackmap filesystem/snd_io; startuptextureheapcheck. Resultado particle_radius_validation.json. Proceso queda vivo ydepuradordesconectado; no reiniciarpor timeout. Objetivo siguependiente: render/mapa/movimiento correctos, otrosavisosreales y Win32 completo.

24oct19:40 NUEVO fatal usuario/instancia33172: Too many verts dynamicVB51404>32768. Instancia33172 cerro antes de capturar pila (OpenProcess87); no reiniciada por timeout. Hallazgo concreto CMatQueuedRenderContext::GetMaxVerticesToRender y GetMaxToRender anunciaban65535 sin cap32k, mientrashardwareCMeshMgr ya32k. BajoTERROR ambas consultasqueuedlimit32768 yfallbackformat0 idem hardware. Preserva vertices16bits ycapacidadreal, noamplia porocultarfatal. MeshDX8 emite material/count/capacity antesdeLockoversize yprobe captura vertex_overflow_stack. Serverdiagnosticoprimeraclasecustomphysics agregado conservandoAssert0; captura custom_physics_stack. Compilacionserver EXIT0 build_server_custom_physics_identity.log ysolucioncompleta EXIT0 build_queued_dynamic_capacity.log con .renderfixD. Instaladas24DLL SHAverificado/backups deploy_queued_capacity_x64.json,game yprobe.
AnalisisBSPc1m1real Steam sololectura:1894entidades,145info_particle_system (inferno_grow25,strobe18,sparks15,steam15,inferno_wall14,etc),unfunc_elevator;sky_l4d_c1_1_hdr. Datos c1m1_hotel_entity_analysis.json. Esto no pruebaque lineas seanparticulas: aislar causante aunpendiente.
Pruebaactual PID21660 confirmadaCIM rootruntime_render_probe conparticulasactivadas, sesion55266 probe600s launch_queued_capacity_c1m1.log. SiguecargaUI/gametypes a19:40, NO render/gameplayverificados. Alcontinuar revalidarPIDysesion; noreiniciarpor timeout. ConsolaAPPEND: prefijoantesrun before_queued_capacity_console.log para separaravisosviejos. Goalactivo.

24oct nueva evidencia concluyente: launch_queued_origin_report.json PID18968 captura main CClient_Precipitation::Render c_effects.cpp556, material ___error, origen de overflow. VMF c1m1_hotel preciptype8; FGD Steam base.fgd6032 define Particle Smoke. CSGO NUM_PRECIPITATION_TYPES8 aceptaba sentinel con > en lugar >=; Precache sin material/speed, EmitParticles activo pero Simulate no envejece tipo8. Implementado bajoTERROR humo8 y bugs7 con sistemas reales rain_fx.pcf (smoke_precipitation/screen/outer, bugs_precipitation/outer), precache y routing native particle weather; legacyrain dividido en lotes. OldSDK tenia normalizacion y batching, no humo nativo. Build solucion x64 Debug .renderfixG EXIT0 build_l4d2_weather_types.log; test_precipitation_map_types.cpp compila Win32/x64 TERROR y native 4PASS. Instaladas24DLL SOLOprivate deploy_weather_private.json. Primary no instalado por instanciausuario13828 activa. Prueba23560 sesion31859 timeout700s launch_weather_smoke.log en curso; no visual confirmado.
Batchaccounting particles.cpp corregido decrementando presupuestos restantes; buildF EXIT0 incluidoG. PCF analiza45systems sinparseerrors c1m1_particle_definitions.json. Causante realoverflow era precipitation, no atribuirlo aBuildBatchList.
VPK L4D2 montados v1 verificados cabeceras. FindFileHashFraction devuelvefalse antesassert SOLOtablaausente; preservaassert tabla no vacia incompleta. filesystem build_vpk_v1_hash_lookup.log EXIT0 .renderfixH, NO desplegadoaun. 11 fuentesTerror fuera deproyecto todaspresentes; inventory terror_source_inventory_review.json, variasequivalentesnativas, no importadasciegamente. User menu_thread_sample.json captura13828/17000 en rebuild audio duranteconexion, no demuestraFPSmenu.
Ultimo usuarioadjunto4776: asserts bounds, networkingunsigned truncation, bones y SEAMLESS_DETAIL unsupported0..0. CapasTerrorViewModel presentes y compiladas: diffconold casiidentico excepto API; no asumirfileausente. Sky real VMTc1m1 HDRCOMPRESSED RGBS cargado conSRGBREAD incorrecto (shadowstate false); corregido bajoterrorNONE y linearHDRformatbind correcto; PENDIENTE build yvisual. Goalactivo, juegoNOlisto.

Continuacion rendimiento: prueba23560 llego a mapaVISIBLE real pasillohotel con arma/HUD (capturaCUA ventana1967630), luegoexit1: no darjugabilidadcompleta. Tramoactual consola0 Queuedoversizedmesh/overrun, pero physcustom func_elevator reiterado. FuncElevatorCSGO estabaMOVETYPE_CUSTOMsinimplementacion; adaptado bajoterrorMOVETYPE_PUSH+LinearMove desdeold, constructorinit, cancelaciondisable ySetMaxSpeed. BuildfullJencurso sesion99510 build_legacy_elevator_render_diagnostics.log. Mantienen tablaDT_FuncElevator youtputsCSGO. Pruebamovimientoascensorpendiente. SkybindI buildEXIT0. Diagnostico firstidentity dt_encode rango unsigned y c_baseanimating bone(model/class/index) agregado manteniendoasserts, probe capturastacks. VPKfilesystemHbuildEXIT0. NOdeployprimaryaun (ahorasinjuegoprimaryactivo); publicarfullJ cuandotermina. Hallazgo adicional snd_mixgroups.cpp parse g_cmixlayers >16 (deberia>=); L4D2audio excedecapacidad, pendienteanalisisport real mezclador, no ignorarmensajes. SEAMLESS_DETAIL declarados0..0 enFXCperoC++elige1: requierecompilar variantesreales, noclampniquitarassert. Capasviewmodel estancompiladas, rootbone/netpendiente.

FullJ EXIT0. Deployprimary falloWinError32 alprimerDLL: usuarioabrioPID4516. NO primaryactualizado. 24DLLprivate verificadas deploy_legacy_comparison_private_x64.json. No cerrarusuarioproceso.

24oct20:25 usuario solicita cerrar propia instancia yoptimizar gama baja. Cerrada SOLOprivate6908 pathverificado; primaryusuario4516 preservado. No nuevasinstanciasabiertas. terror_lowend.cfg instalado game/left4dead3/cfg +autoexec (respaldo20261024-202531):fps60/menu45,AA0,texturas1,AF2,agua/reflejoslow,shadowsbasicas; particulas/colorcorrectionpreservadas. Configpuedeserreescritoporgameabierto,autoexecmantieneperfil. Mixer CMXRMIXLAYERSMAX32 bajoterror ychequeo>= evitaoutofboundsindice16 previo; buildengineK EXIT0, instaladosoloprivate. FullJ EXIT0 previamente, primaryDLLsiguenbloqueadas4516 NOafirmaractualizado. Capturadorprobefix semanticpairsvalidado; primeroestuvomalformadodetectadoValueError, no atribuirlosealjuego. lowend_optimization_state.json. Comparacionaunpendiente: SEAMLESS_DETAIL variantesfaltan,bones/netidentidad,endtoendascensor,viewmodelyFpsmedidos. No juegoverificadolisto.

24oct C4crashusuario: C_ClientTerrorPlayer::UpdateAddonModels non-survivor heredabaCSGO, consultaHasC4 -> GameResourcesnullptr (noCSPR Terror). BajoTERROR C_CSPlayer::UpdateAddonModels retorna sinaccesoriosCS (overrideTerror supervivientesconservado) yHasC4false. Ruta Helper_CanShowPreviewDecal retornafalse siTERRORsinSCALEFORM evitandoFindElement SFHudRosettaSelector porframe. Comparado oldCSSdondeBaseUpdate no teniarecursoCSGO.
Adjuntod9f57 identifica BoneLookupsurvivor_producer bone-1; C_CSPlayer::ClientThink footcontactshadowbuscabaankle_L/RCSGO. AdaptadoTERROR ValveBiped.Bip01_L/R_Foot, bip_foot_L/R, luegoankle; solodibujasihuesosvalidos. Red prop023bits10value1025 es m_iAmmoArray; campoTerror16bits (CS10conservado). No clampmunicion.
FullbuildL EXIT1 solofatalLNK1201 serverPDBdiscolleno (211MBlibres). LimpiezasoloPDBpropiosregenerables build_terror/x64/Debug renderfixA-C libero1951MB. Reintento grafofalla copy matchmaking runtimebloqueadoporgameusuario4516. EnlaceserverconBuildProjectReferences=false dependenciasyaconstruidas EXIT0 build_server_cs_boundaries_link.log. ClienteLcompilo/enlazoantesfallo (verfullbuild), servidores corregidosenstaging. NOprimarydeploy porprocesoabierto. NingunapruebaUI nueva niinstanciacreada. No confirmarFPS/dualpistols/casquillosresueltos; pendientes.

Continuaciongoal: CIMsininstanciasjuego/cl/link -> instaladas24DLLprimaryverifyhash deploy_cs_boundaries_primary.json. Implementado TERRORguard CreateClientEffectModels: noCSmuzzle/contactprops, adjuntod9f57confirma3assetsfaltantes. AntesClientThinkintentabaInitializeAsClientEntity cadaframe ycadajugador trasfallo; Terrorusa muzzlePCF ysombrasnormales. Cliente build_client_without_cs_effect_models.log EXIT0 /BuildProjectReferences=false, instaladoprimarybinclientconrespaldo cs_effect_models/client.dll. No nuevasinstanciasabiertasporpeticionusuario.
AuditoriaREADONLYVPKreal: v_dual_pistolA sec4fire_right/6fire_left, sec5/7*_LAYER(flags20), todos31framesfps34; raíces0autolayers, capaeventoAE_CL_CREATE_PARTICLE_BRASS ciclo0.0333 effectweapon_shell_casing_9mm_L4D2_fp shell_r/l. PCFweapon_fx_newbrassejectcontienedefreal32particlesmaterialparticle/shells/particle_L4D2Shells.vmt. Esto nopruebaejecucioncorrecta; no declararcapas/casquillosarreglados. No fuenteoldalterada. RendimientoFPS15noverificadoconDLLfinales. PendientemedicionFPSycapas,enlacesWin32externos yshadercombosSEAMLESS_DETAIL.

Continuaciongoal shader: SEAMLESS_DETAIL=1 pedido porVertexLitGenericperoindicesnative0..0. NuevosTerror FXCvs20/ps2x habilitanrango0..1; 5indices INC generadosconperl nativofxc_prep -novcs. vertexlitgeneric_dx9_helper.cpp29referencias elegidasbajoTERROR a nuevafamilia shader,originalCSGOpreservado. Nuevasfuentesstaged runtime/platform ygame/platform/shaders/src, VPCterror+vcxprojregistranfuentes. build_terror_seamless_detail.log EXIT0, 6HLSLFXCreal vs30/ps30/ps20b detalle0y1PASS test_seamless_detail_hlsl.json. InstaladostdshaderprimarySHAbackup deploy_seamless_detail.json sininstanciasjuegoabiertas. No launchporpeticionusuariocerrarpropia, ningunapruebaFPS/visualconultimaDLL; goalincompleto.

Releaseoptimizacion: iniciadofull Release|x64 enstaging /m1 CL_MPCount2, sesion62107 build_release_x64_optimized.log. Revalidarprocesoypollmismasesion, no reiniciarportimeout. Debugdisponible; ReleaseNOpublicado ni afirmarexit0hasta terminal. NuevosFXCregistradosgeneradorassemble_everything_terror.py para regeneracion. Continuansininstanciaabiertaporpeticionusuario.

Nuevohallazgocapas: auditoriaREADONLYmodlocal v_modelsMDL frenteoldregistroshared muestra77ACT_VM_* usados faltantesenregistroactualyenumactual; incluyenPRIMARYATTACK_LAYER/SECONDARYATTACK_LAYER. CSGO SetActivityForSequence permite registroprivadoserver peroCLIENTno registra privado (borraSTUDIO_ACTIVITY), porloqueFindViewModelActionLayer fallaencliente. CatalogcompartidoTerrorViewModelActivities.inc77nombres añadidoaai_activity.h enumantesLAST_SHARED yActivityList_RegisterSharedActivities usando mismamacroorden bajoTERROR. Conservaregistrooriginal/order. Ficherocatalognuevo, aunNOcompilado/ejecutado. Release62107 estabavgui_controls(noai_activity.h) alincluircatalog, gameclientservertodavianocompilados; verificarbuilddependencias alfinal. Requierecliente+servidoractualizadosjuntos. Evidenciaviewmodel_missing_shared_activities.json.

77catalogoACT test_viewmodel_activity_catalog.cpp compilaWin32/x64 nativo/Terror4PASS. AunNOdeploycatalogocambiado: mantenerbinariospareadoshastaReleasecliente+servidorlink. Release62107avanzacrypto++, primerosfallosshaderapiDebugmemberm_pMaterialdiagnostic yReleasecrtdbg macrosaliasfunciones memoverride_terror. Corregido diagnosticdebugonly+undefmacrosCRT conprototipocalloc_dbg; pendientecompilarreintento. TambienMSB3107shaderproyecto: insercionNoneporreemplazotexto previo habiaanidadoItemGroupenProjectGUIDmetadata, reparadoestructuralmente6metadata yvalidadoGUIDs; scriptsgeneradoractualNone usaXML seguro. No pasardelerrorestado aexito sinbuildterminal.

Releaseallocatorverificacion: check_release_allocator_shaderapi_final.log /t:ClCompile Release x64 EXIT0. Macros restantes_CrtIsMemoryBlock/_CrtDoForAllClientObjects/_CrtReportBlockType undefenTerror allocator; no stubs nuevos, mantiene funcionesexistentes. DiagnosticoOversizedMesh esdebugonlyporm_pMaterialdebugfield. Primercheckfallo, finalpasa. FullRelease62107siguevivo compilalibprotobuf trascrypto++; no reiniciado. Reintentarfullincremental cuando terminal para shaderapi/vphysics/stdshaderfallidosantesfixes. Auncliente/servidornuevocatalogonoenlazados; noprimarypublishincompleto.

Continuacion UIspam: c_baseplayer.cpp OnDataChanged IsAlive rama !INCLUDE_SCALEFORM ponia bHideFreezePanel=true cadaactualizacion (comentarioanteriorVGUI erroneo, no haylistenerVGUIreal); unico consumidor hide_freezepanel es SFHudFreezePanelCSGO. BajoTERRORsinScaleform ya noactiva niemiteeseevento; conservafreezecamera/otrasramas yCSoriginal. Steamresourcegameevents/modevents tampococontienenevento (lecturaVPK). Cambiofuenteaunpendientecompilar: Release62107estavivoPID32808, compila game/client, vguifiles yTerror posterior. Primerapasaerroresanterioresconocidos shaderapi/vphysicsmemoverride/stdshaderrefs; fixes actualescheckshaderapiClCompileEXIT0; reintento completoincrementalrequeridotrasterminal. No nuevasinstanciasniDLLReleasepublicadas.

ComparacionClientThinkoldCSS: oldBaseClass::ClientThink+UpdateSoundEvents+UpdateAddonModels+UpdateIDTarget+pushaway, CSGOagregabaCSinventoryeffectmodels/contactshadows,Guardian,assassination,HLTVdeathmusic,CSspectatorglow yweaponinspection. ImplementadaramaTERRORClientThinkconoldwork+nativeReevauluateAnimLOD/velocitysmooth. MantieneTerroraddonoverride,sonidosyIDlocal/obstaclepush. CSoriginalentero#else. Esto evitaejecutarsistemasCSpormismoTerrorplayer, pero FPS/glowsTerrorendtoendpendiente. Fuenteactualpendienterecompilar trasprimerReleaseyaestabaclientfase.

Nuevocomparacionmovement: CTerrorGameMovement FinishDuck/FinishUnDuck usabanCGameMovement generic, pero nooverrideDuck ->heredabaCCSGameMovement CS GOstate m_flDuckAmount. Assertcs_gamemovement1119 !m_bDucked coincideTerrorFinishDuckgenericponeflagperoCSGOfraccionnoactualizada. AñadidoDuckoverridecomuncliente/server delegaCGameMovement::Duck, conservaTerror callbacks/speedcrop/posture, pendientecompilar/validartransiciones reales yfraccionanimacionCS. No saltarassertglobal. FullRelease62107clientprimerapasaenlazoEXITmensajeclient.dll pero solucionNOterminada; acabaempezarserverstdafx. Clienteprimerapasa noincluyeultimosClientThink/UIspam/Duck, requierenincrementaldespues.

Publicacioncoherente: deploy_terror_binaries.py agregastrict_configuration preflightPE24DLL+EXEconfigexacta,platformselection ydry-run, backupsDLLcambiadas. Defaultscompatibilidadanterior, --strict-configuration bloqueafallbackDebug/Release. DryrunReleasex64rechaza6modulesausentes filesystem/input/engine/shaderapi/stdshader/vphysics, nofilescopiados; launcherReleaseincluidocheckahora. Win32exeleft4dead3_x86.exe, x64left4dead3.exe; seleccionsolox86yano tocaffmpegx64. ParserastPASS, funcionalidadgame_readyfalse sepreserva. Release62107sigue primerapasa servidor. No declararReleaseverdeporpreflightsolovalidaexistenciaarquitectura; tambienexitfullbuild0ypruebasnecesarios.

Releaseprogreso21:07: check_release_latest_{c_baseplayer,c_cs_player,terrorgamemovement}.log /SelectedFiles ClCompile todosEXIT0, objetos timestamps21:05. Intento/t:Linkretorno0peronoactualizoDLL (noevidencia); build_release_latest_client_verified.log BUILDnormal EXIT0,client.dll21:06:46 incluyeultimocatalogo77/ClientThink/UIspam/Duck. Nopublicado porconfigglobalincompleta.
Reparacion6modulos Release secuencial sesion11871 (BuildProjectReferencesfalse) shaderapidx9 EXIT0 yvphysicsEXIT0, stdshaderencurso,luegofilesystem/input/engine. Fulloriginal62107PID32808siguecompilaservidorte_*; noduplicarserver. Trasambasterminalesreintentarfullincrementalparaverificarobjetivocompleto, no declararfirstpassEXIT0porfaltasreparadas. strictdeployhelperDebugx64dryrunPASS yReleasefaltantesrechazado. release_optimization_progress.json. Ningunainstanciadejuegoabierta.

ReparacionRelease11871: stdshader_dx9/filesystem_stdio/inputsystem tambienEXIT0 (cincomodosreparados), engineencursorecompila cmodel/decal/etc, procesoMSBuild27056verificadoCIM. Full62107servidor avanzatankbot/survivor_*, aunvivo32808. No terminalsinpollreal. Demoprivadasprevias6 tienenplayback_time/ticksnegativos o0 (existing_render_demo_headers.json): no sirvencomobenchmarkcompletado, noatribuirFPSapartirdeellas; requerirpruebafreshomedicionvalidada. timedemoquit nativoexistepero noejecutadoniinstanciaabierta.

25oct continuacion voz: full Release x64 build_release_x64_final_verified.console.log EXIT0 (122warnings/0errors), deploy_release_x64_cs_boundaries.json instala24DLL+EXE+Steam/FFmpeg coherentes31archivos enprimary conbackups. C4 UpdateAddonModels ahora#ifTERROR#else excluyecuerpoCS yClientTerrorPlayer no delega non-survivor. Prueba launch_release_cs_boundaries.log240s vivasinAV, cerradapropia test_process_stopped=true; gameplay_verifiedfalse (precarga, nopruebaFPS). No instanciasactivasultimaCIM.
Nuevoencargovoz: agachado/controlmovimientoraro, recoilacumula, navL4D2, recogidamelee/dual, tercerapersona/curacion yprimerapersonapiernas. Hallazgoreal oldC_BaseAnimating::DoInternalDrawModel llamabaDrawFirstPersonLegs; nuevo omitiaesehookyaexistente. AñadidoincludeClientTerrorPlayer ydispatchdynamiccast antesDrawTerrorInfectedModel bajoTERROR. CheckParametersTerror llamaCGameMovementgeneric(noDecayAimPunchAngle) peronuevoestadoCSaimseparado: agregadoCCSGameMovement::DecayAimPunchAngle despuesgeneric; CCSProcessMovementinicializam_pCSPlayer. Fuentespendientedecompilacion REALsesion33112 MSBuild12372 build_release_body_aim_decay.console.log (noerroresenultimalectura,recorrelibsdmx). NOpublicarantesEXIT0; no afirmarvisual/recoilresuelto sinprueba. GameRulesAllowThirdPersonyaoverride true igualold, condicionescuracionShouldForceThirdPersonyaimplementadas, revisarrutacamara real antescambiar. ConfigCTRL+duck, w+forward,s+back correctos; option_duck_methoddefault0, faltaleerestadoarchivo/ejecucion. NohaypermissionUIinputs trasEscape previo, screenshotsreadonlyvalidos; node_replskyfallaos3 peroCUAinventariofunciona. No preguntarusuarioausente.

25oct nuevoavancecamaraynav: TerrorClientMode::OverrideView antesdelegabaCSGOClientModeShared queCAM_GetCameraOffsetnativeignoraba g_ThirdPersonManager delTerroractioncamera. AhoraTerrorInit inicia manager, OverrideView.Update/PositionCamera aplicaoffsets+collisionfraction+anglesigualviejo; ramasnocamara/cinematicnativepreservadas. in_cameraCAMwrapperTERROR añadeSetDesiredOffset/SetOverridingThirdPerson(true), primerapersonafalse, comoold; accionesusaninputdirectoymanagerforcedsinpisarowner. Aunpendientedecompilar/prueba. NAVconcretoLoadPCReadFilefilenameMOD excluiaSteamL4D2 mientrasoldusaGAME: bajoTERRORcambiaaGAME manteniendoMODCSGO yfallbackBSP. Faltaverificarnavc1m1carga real.
Build33112vivoMSBuild12372: logbody_aim_decayrecorregraphyactualmentevphysics; cuatroLNK1201PDB shaderapi/soundemitter/soundsystem/stdshader usandoHostX86x64 alomitirsePreferredToolArchitecture; disco4.5GB libre, causanoatribuiradisconsinprueba. DefaultPreferredToolArchitecturex64agregadoDirectory.Build.props soloTerror (ambostargetWin32/x64conservados) para evitarregresarhost32desdeVS. EsperarterminalyrelanzarincrementalMISMAconfig con /p:PreferredToolArchitecture=x64 consistenteprimerReleaseexitoso; noprimarydeployconbuildfallido. UltimoprimaryReleasecompletoverdeanteriorseconserva. Ningunapruenanueva/instdeljuego. RecogidasarmasInvestigation: TerrorWeapon_CanUse/BumpWeaponpropiospresentes, CanHavePlayerItemgenerictrue; noconcluircausasintrazadeinteraccion.

## Fallos adicionales reportados por el usuario — 25 octubre

Pendientes de reproducir, comparar con el proyecto anterior y corregir; no verificados como resueltos:

- El viewmodel reproduce la animacion de caminar/moverse aun con el jugador detenido. Comprobar velocidad usada para animacion, prediccion y capas; distinguir movimiento real de bob/sway.
- Tras morir, el jugador revive o reaparece sin una accion esperada. Revisar ciclo de muerte, respawn y reglas de campana; no eliminar las reanimaciones legitimas.
- Los HUD personalizados de L4D2 se dibujan incompletos: en la pantalla de muerte aparece la calavera, pero falta el resto del panel/texto You Are Dead. Comparar recursos, fuentes, controles VGUI y condiciones de visibilidad con la version anterior.

Se suman a los pendientes anteriores de movimiento/agachado, camaras, navegacion, recogidas melee/dual y validacion real del render.

25oct usuario prioriza integrar codigo, compilar AL FINAL. No iniciar nuevasbuilds mientrasrevisamos. Compilacionpropia12372 detenidaSOLOsuarbolalconfirmarVSuser19104ysus11MSBuild+40clsimultaneos (evidenciaCIM), usuarioVSconservado; noatribuirLNK1201aldiscocon4.5GBlibres. Fuentescorregidas: TerrorClientModeOverrideView ::input explicito(C2872); TerrorViewModel GetPoseParameter actualCSGOdevuelveStudio_GetPoseParameterenunidadesmodelo, oldCSSdevolvianormalizado: retiradosLerpduplicadosmovex/verticalaim, causaobservablemezclaerronea/pitch.
Auditoriaconcretaoldgameinterface: ZombieManager::ServerActivate faltabaANTESSetAllowPrecachefalse; agregadoinclude yllamada. Eventosround_start_pre_entity antesActivate yround_start_post_nav trasNavLoad/OnServerActivate faltaban; restauradossoloTERROR. FaltabanNextBots.OnMapLoaded y.Update (rgnootrasllamadasgame/server); restauradosTERROR&&NEXT_BOT conheader. IsAbleToInstantRespawnCSGO daba truewarmup/DM yStateDeath entraGUNGAME_RESPAWN; ahoraTERRORreturnfalsepreserva rutas propiasTerror (round/rescue/ghost), CSoriginal#else. TodoPENDIENTEcompilar/pruebareal, no declararresueltovisualmente. Auditoriaheaderscommonold/nuevosejecutandosesion10252 outputlegacy_common_integration_audit.json (candidatos,no pruebaausenciaporinclude). Objetivopendientejuegocompleto; seguirconHUD,recogidas,remaininghooksantesbuildfinal.

25oct ultimo adjunto4568bde6: Countererrores874NoSuchSoundError, KVDECK518/X360HIDEF260/X360WIDE240, watersplash/slime82c/u, eventlistenersGungameC4unknown yUnhandledAE_HIDE_WEAPON14; navflowPLAYER_START3. Noclausurarestoserrorescomoarreglados. Hallazgoscomparadosold concretos: faltabaIGameSystem::Add(MeleeWeaponInfoSystem()) clienteYserver, yInstallMeleeWeaponsStringTableCallback cliente -> restauradosconincludesTERROR (melee_weapon_info.h defineclasegameSystemheredada porloqueAddvalido). FaltabaSetIdealActivityTERRORenbasecombatweapon_shared: nuevoselectWeightedSequenceusabamodeloWORLD+transitiongraph ymandabaindiceaVIEWMODEL, explica disparo deploy; trasladadobloqueoldconsultaownerVM,sequence,hdr,timing sinSetSequenceworld, adaptadoGetViewModel1argumento. PreserveCSoriginalfueraTERROR.
IN_DuckDown/Up TERROR usanKeyDown/KeyUp eIN_ClearDuckToggle, eliminaconversion+duck a toggleporoption_duck_method (comandoexplicittoggleduckpermanece). ClientTerrorPlayerDrawModel/ShouldDraw localvivonoghostyC_BasePlayerShouldDrawLocalPlayer delegaaC_BaseAnimatingevitandoCSAnimLODoutsidefrustumprimerapersona. PatchinicialPythonfalloValueErrorultimobloqueporindentacion;primeros4filesSIescritos, verificadosyultimoplayerpatchcompletadoseparado. CambiosNOcompilados/publicadosaun. Usuario pidearreglarintegracionesprimero/buildalfinal. Todaviafaltareprodual/meleereal, sonidos,KeyValuesHUD,AEhide,flow yendtoend. No nueva compilacion ni instancia propia iniciada.

25oct continuacionHUD: comparacionoldhud.cpp/vgui_int.cpp revela2hooksfaltantes. game/client/hud.cpp ahoraTERRORincludeTerrorControlResource yReadTerrorControlResourceHudLayout(reemplazaLoadFromFilesoloTERROR); normalizacionplataforma/idiomaimagenesenmemoriayaimplementadaenheader. game/client/vgui_int.cppTERRORincludeTerrorHudFonts yRegisterTerrorFontsANTESVGui_OneTimeInit, igualold(queusabaTERROR_DLL; nuevoTERRORcorrecto). Esto recuperafontfacesTTFqueSDKnoabreVFONT ycondicionesHUD, aunNOpruebavisualtextoYouAreDead. NOcompileporinstruccionusuariointegrarprimero. SonidosError874sigueninvestigacion, noignorarnisuprimirmensajes: GetWeaponSoundaShootSoundsParsepresente, aunfaltaidentificarorigenreal. BusquedasfallidaspathTerrorWeaponSounds.hen game/shared/terror, headerresuelvincludeotrofolder; usar rg--filesantesleer. Objetivonoacabado.

25octcrashGetDecoratedPlayerName: callerinclientmode_sharedFireGameEventdesconexion/joinCSTRIKE15 hacecastGameResourcesaCSResourceycallincondicional. C_TerrorPlayerResourceheredaC_PlayerResourcenoCS; noañadirthisnullptrguardUB. BajoTERRORclientmode_sharedusaramagenericanombrepPlayercomoyaexiste#else. hud_basechat2rutasENTNAMEantescastCSrecursoTerrornon-null: nuevasramasTERRORGameResourcesIsConnected/GetPlayerNameUnicode,sincsfields. GetCSResourcesTERRORahoradynamic_castdevuelvenullsinreinterprettipo (callersdebenchequear, rgencuentracshudchatquestcondicional). cdll_utilCanControlSpectatedTargetTERRORfalse(noCSbot/C4, TerrorownTakeOverBotpreservado); listaPlayersdumpusaC_PlayerResourcegenericunderTERROR.
HUDFontsotrohookfaltante: RegisterTerrorFontssoloTTF, oldbaseviewportApplyTerrorHudFontsschemeestabaomitido. AhoraTerrorViewport::ApplySchemeSettings yTerrorSpectatorGUI::ApplySchemeSettings aplicanfontfamiliesANTESBaseApply/recurso paraLabeldeath. ArchivosnativoscomunifdefTERRORpreservaCS. Nocompiladoporinstruccionintegrarprimero; requerirbuildcliente/servidorcoherente+pruebaeventplayerdisconnect/names/chats ypantallamuertetrasconjuntofixes. Nodeclararcrashendtoendresuelto.

25octfunc_vehicleusuario: entidadcpp/hclient/serverexistian yregistradosvcxproj+server_terror_native_inc.vpc461-462/terror_native_sources106-107 yclientVPC420, pero hookscommonfaltaban. Restauradodesdeoldplayer.cppHandleFuncTrain ramaCFuncVehicleground/parent ->validacontrol/alive,velocitylocal0siattach,Drive,m_iTrainflags/velocidad. Baseplayer_shared ItemPostFramebloqueoataquerecarga yWeapon_SwitchBlocksDriverWeapons (server/clientreal),PlayerUseTrainGetMaxSpeeddynamiccast sininterpretarCFuncTrackTrain. GamemovementPlayerMoveMOVETYPE_NONEparentconductor saltafisicawalk/duck/ground yconservavelpadre, input0/fall0 igualold. CalcPlayerViewdriverGetDriverEyeOriginancladoParent; evitaSmoothViewOnStairs/errorpredictionsmoothingpropioswalkingcuandoanclado. IncludeC/servercondicionalTERROR, originalesconservados. PENDIENTEbuildconjuntoypruebavehiculoreal, no declararconduccionlista. Nocompileiniciada usuariointegraantesbuildfinal.

25oct10:15validacionreal: cliente build_client_gameplay_integration.console.log EXIT0 (10.66s) yserver build_server_gameplay_integration.console.log EXIT0(8.64s), Release x64 /BuildProjectReferences=false/TerrorNoDeploytrue/PreferredHostx64/PDB.gameplayFix2. Incluyefixesnames,VMsequence,melee,HUDfonts,vehiclehooks,NextBotsactivate/update ynavGAME. Evidenciaoldprimaryclient10:08:50hash81ff vsstaged10:12:42hash3157; nuevobuildclient10:14:53 yserver10:15:27. Usuariojuego13104activo pathprimary (VScrashstack), preservado; NOinstalarDLLsobreeseproceso. gameplay_integration_pending_install.json dosSHA ydestinosinstalacionpendiente. NuevapilaGetDecoratedenClientModeShareddemuestraDLLvieja, fuente1131ya#ifdefCSTRIKE15&&!TERRORsinllamadaparaTerror.
PistolaGiveDefaultItemsyaGiveNamedItemalspawnyswitch, grantresuelveownResolveTerrorGiveItemName (sinCSGiveNamedItemsalvoeconitemexplicito), scriptsTeamSurvivorcorrecto2. No nuevasmodificacionesaquiaparentandocausa; falta probarporquenoaparececonDLLcoherentes. Infectados:NextBots.Update/OnMapLoadedrestaurados ycompilados, NBDoThinknormaldependeBeginUpdate/scheduler; navflowlogsinPLAYER_START siguependiente. No declararIA/pistolajugableshasta prueba.

25octsourceuncompiledfirstperson/scoreboard: firstpersonglobalwrapperResetExternalView+managerForcedfalse/Overridefalse/offset0+cl_thirdpersonpreference0(cambiosreentradaConVarcallbacksoloenvalordistinto);IN_ScoreDown/UpTERRORahoraShowPanel(PANEL_SCOREBOARD,true/false) viaTerrorViewportdynamiccast (FindPanelByNamevirtualredirigefullscreen). Nocompile.
Adjuntocf3db249particulas: auditorialocalPCFoldDev yTODOSSteamL4D2*/pak01_dir.vpk reportmissing_particle_asset_audit.json:27nombresCSGOmissingningunodefinidoenL4D2. TreeVPKnombreslatin1(noUTF8), primerintentoUnicodeDecodeErrorcorregidosinmutacionSteam. NoinstalarCSGO/descargarassetsniVPKdup. fx_waterTERRORrecuperaFXWaterRipple yFXSplashWithSoundold(scale/color/lighting/spritesreal) yslimelegacybranchactivado(era#if0old,enable1soloTERROR), precachematerialeffects/splashwake1; originalesCS#else. PRECAECswater/slimeexactossolo!TERRORmantienerutarealTerrornorequestsabsentes. fx_cs_bloodTERRORusa4defsREALESblood_fx.pcfPRIMARYverificadasporparserDMXpreventNameLookup0:heavyred01backspray/mediumred01/lightred01cheap/headshotheadshot01. Registeredmatching4,CSoriginal#else. l4d2_particle_reuse_validation.jsonPASS4existencia+namebasedlookup,0bytesassetsnuevos. Nocompilacion/runtimeconestoscambiosporpedido. RestanotrasparticulasCSspecificcuyosownersdebenadaptarse,instructor/sound/hud/navflow. Gameplaygoalpendiente.

25oct fixcompilacionfx_water: dosIsXbox() dellegacy slimebranch sustituidosporIsX360() nativoplatform.h402. ConservapathPCfalse/360true ybboxoriginal. VerificadoningunaIsXboxrestanteenarchivo; nocompilacioniniciada.

25octvvideoimagenes_res0: PrepareResolutionListyaGetVideoModes+GetResolutionNamecorrectos, peroFlyoutMenuOpenMenureloadResLoadControlSettings(m_resFile)reiniciabatodoslabels/visibilityalosplaceholders_res0..>alabrir. ResolutionflyoutahoraSetDynamicContents(true)igualadvancedqualityexisting, preservaGetreslabels/hiddenrows. SetFlyoutButtonTextSetEnabledtrue recuperaitemstrascambioaspect. Empty0modesdeshabilitaresolutionmantieneultimoWxHsinleerarray0;OnCommand_resvalidacount/rango/longitudsinclampqueaceptainvalid. IDsonechar0..>siguencontratorecurso15slots, noincorrectoatoi rompa10..14. No compilacioniniciada niUI/runtimeverificados.

25octuserCharacterVMT: editados12VMTprincipales8survivorsyaCharacter conperfilskin/clothing/mixed/leather, phongmoderado/neutro, fresnelnormalizado0.05/0.25/1, rimsoft0.18-0.22,reflection0.015-0.025,metalness0. SourcesCPPshaderparamsvalidados,braces ybase/normalpathspreservados. BackupC:\Users\GUSTAVO POLONIO\Downloads\cstrike15_src-master\l4d3-csgobranch\porting\material_backup\character-20261025-103651; reportcharacter_material_polish.json. OjosEyeRefract/pelo/IT/Infectedpreservadospornecesitartransparencias/woundproxies. No nuevatexturaniinstalacionCSGO/nobuild. VisualnofueverificadonoprometerresultadoFPS.

25octflashlightuser: servergame.cpp mp_flashlightdefault0CSGO,mientrasold1; CTerrorPlayerTurnOnrechaza<=0, Fbindimpulse100correcto. TERRORdefault1preservaCS0, listenserver.cfgmp_flashlight1conbackupporting/config_backup/flashlight(configrealaplicaproximomapa); noUIcommandinjection. ClientUpdateFlashlightdeadineyeescogepFlashlightPlayerperoorigin/directionusabathis; fixTERRORusaobservadoEyeVectors+GetRenderOrigin/GetViewOffset. Sincompile/pruebaactual; r_flashlightdepthtexture0lowendconservadosoloquitashadowdepthnolaluz.

25octConVarsrefd3e6afe4: mp_gamemodeYAimplementadaambosDLLTerrorGameRulesstaticcoopFCVAR_REPLICATED usadaGetModeData/Base+Director/UI. tier1/convar.cpp1128CULL_ALL_CVARS_NOT_FCVAR_RELEASEmarcaDEVONLYsi noCHEAT/ARCHIVE/RELEASE/USERINFO; mp_gamemodefaltabaRELEASE. AñadidoFCVAR_RELEASEaambasdefpreservareplication/default/logica. Auditoriareference-tabnames->sourceConVarpotentialhidden reportl4d2_convar_visibility_audit.json; candidatosrequierenrevision, noaltafalsaconvarsniquitarCHEATglobal. Nocompileporinstruccionusuario, runtimependiente.

ConVarscontinued:200declaraciones35files,181RELEASE19CHEATsegunrefL4D2;18restrictedpreserved. Backup/reportl4d2_convar_flags_restored.json. Validacion200lineascontraoriginalignoraespaciosPASSsoloflags, defaults/callbackspreservados. Primeroschecksrechazaronwhitespaceantesparentesis,noerrorC++; finalvalidacionexplicitaPASS. Nocompile/runtimependiente.

25octcontinueduserhaircut: nocompile. nav_fileLoadignorabaareaLoadreturn(restabaoldguard); restoredTERRORcomprobarNavError+buffer,DestroyAreaactual+Resetprevios yreturnerrorantesAddToTail, CSelseconservado. Noafirmamejoranavvalidaporocultarerror; requiereNAVreal. OtrohookoldcdllRegisterTerrorCoreEventsdespuesConVarRegisterfaltaba; includeheaderexistente ycallTERRORrestaurados(teleport/player_connect_client/client_disconnectlocaldefinitions existentes, sinfakeCSGOhudevents). Nuevoscambiossourcependientebuild/prueba. IA/navigation/gameplayfullincompleto,goalactivo.

25octsoundcontinued: oldSoundEmitterSystemLoadTerrorSoundBankshelperfaltaba; patchbanksphysics_patch/world_patch noestanenmanifestlocal. RestauradohelperGAMEFileExists+manifestcheck, AddSoundOverridesoldAPInoespublicCSGO ->AddSoundsFromFile(filename,false,false,true)publicinterface307. CallsInit yLevelInitPreEntityantesPreloadSounds, sinModInitold (CSGOlifecycle distinto), sinborrarmapsounds. Sinassetscopiados/compile/noprometersonidosresueltoshastarealtest.

25octsoundlifecycleaudit: AddSoundsFromFileaddsSoundKeyValuesfileeverycall yoverridearchivestatesnoMapLifecontrolwhenpubliccalleddirect. Corregidorecientehelperoldport: retiradoLoadTerrorSoundBanksgame/sharedInit/LevelInit; movidobanksTERRORaCSoundEmitterSystemBase::BaseInitantesmanifestdelete/CRCfinal, soloNodeclared/FileExistsGAME, AddSoundsFromFilefalsefalse(nooverride), checksumsincluidos. Preservaprioridadmap yFlushnativebaselife, nocargaduplicadaentreclient/serverymapas. APIinspeccionada987+1793. Nocompile/runtimependientes.

25octstepsaudit: mainbaseplayerPlayStepSoundyaGetOverrideStepSoundTERRORrealprefixSurvivor/Infected. OtraMaterialFootstepSoundc_baseanimatingemitiarawDirt.RunLeft, bajoTERRORahoraplayerdynamiccastGetOverrideStepSoundantesCPASlookup; evitaemptyghostnames. LookupAttachment0fallo(originalchequeaba-1) -><=0 ycheckGetAttachmentsuccessnooriginbasura. Noprometerresuelto874ErroroNPCcommonsrawbeyondplayer. Nocompile/runtimependiente.

25octcommonfootsteps:MaterialFootstepSoundademasTerrorPlayeroverride, classnameinfectedrawsurface ->Infected.prefixsoloifnofueprefixado;stackbuffer128viveCPAS+EmitSoundinvocacion. Validados4nombresrealgame_sounds_physicsInfectedDirtRunLeft/RightWalkLeft ySurvivorDirtWalkLeft. NoNPCotroscambiosnocapturarsoundsErrorgen. No compilacion/launch.

25octinventoryaudit: CTerrorPlayerWeaponEquip stillenteredCCSPlayerEquip economicclassification/CSWeaponDrop andRecalculateEquipmentValue. Terrorweaponsnowownslot0/1replacementviaWeaponDrop plus existingconsumables/carryables, thenCBasePlayerWeaponEquiprealinventory/team/Equip; preserveownerflags/worldmodelvisibility, nonTerrorfallbackCSunchanged. Dualmerge nowrequiresmatchingclassname andremovedobsolete recursive-secondweapon branch(actualEquipSecondWeapononlysetsdualstate/model). No compilation/runtimeverification; do notclaimpickupresolved.

25octreserveammo: oldCSSCSWeaponDrop2970-3012 transfersplayerreserve todroppedweapon; CSGOcorrespondingSetExtraAmmoCount7082commented. CTerrorPlayerWeaponDropnowcapturesprimaryCTerrorGunreserveonlywhenowned/nootherweaponsharingammotype, normalBaseDropthenifdetachedsetsExtraAmmoandclearsplayerreserve. ExistingWeaponEquiprestoresExtraAmmo/clampsMaxCarry, preventingreplacementfromdiscardingreserve. Sharedammootherweaponsnotcleared, sidearm/consumableexcluded. Sourceuncompiled/runtimepending.

25octswitchcallback: CBasePlayerWeaponSwitchcallsvirtualOnSwitchWeapons, previouslyinheritedCSGOimplementationusespaintkit/economy/CSpreferredgrenade+CSdeploy/catchanimationevents. OldCSShasdefaultemptycallback; TerroralreadyemitsCHANGE_SLOTafteractualswitch. AddedTerroroverrideupdatesactualequipageandpreservesitem_equipnotificationwithweapondata, noeconomy/CSgesture; nonTerrorweaponfallsbackoriginal. No compilation/runtimeclaim.

25octHUDlocaleordering: verifiedSteamVPKspectatorsurvivor.resDeathMessageLabeluses#L4D_pz_spectator_title+TransitionTitle, iconsindependent; tokenpresentprimaryleft4dead3_english, fontaliaspresentClientScheme. ExistingclientlocalizationonlyTargetID/ProgressBarApplySchemeAFTERLoadControlResourceorGameUImenuconstructor, leavingHUDdependingonpanelinitorder. AddedTERRORvguiStartupenglishfallback+languageAddFileBEFOREVGuiOneTimeInit/panelcreation; removedtwoHUDperApplyduplicateAddFilecalls. Noassetscopied; no runtimeclaimdeathtextfixed. NativeC_impact_effectsPRECACHEGLOBALalreadyownsFXCacheMaterialHandles, do notimportoldclientprecachesystemduplicate. AlphaProxyoldunreferencedbylooseTerrorVMT, deferredratherthanblindimport.

25octNextBotlifecycleordering: verifiedNextBotManagerOnMapLoaded483callsReset, ResetUTILRemoveallIsRemovedOnReset(truebydefaultcommoninfected; playerbotsfalse). PreviousrestoredhookServerActivateAFTERTerrorNavMeshOnServerActivate/PrepareInitialWanderingPopulationmarkednewpopulationfordeletion. MovedsoleTERROR&&NEXT_BOThooktoLevelInitbeforeMapEntityParse/LoadGameState, retainingrestoredandmapplacednewbotsandnavseededpopulation. Navposteventunchanged, CSnativeunchanged. Sourcependingcompile/runtimeAIvalidation.

25octintegrationBatch3: REALbuildsoundemittersystem/client/serverReleaseX64 ALLexit0 session16519terminalexit0. Includesallrecentflags/soundbase/waterblood/firstperson/scoreboard/vvideo/HUDlocale/inventory/reserve/NextBotordering changes. All3PE0x8664checked; factorysmokeclientVClient018+GameUI011/serverServerGameDLL005+Ents001+Clients004 PASS, unknownrejected. Newreportintegration_batch3_pending_install.jsonSHA3 exactstagedDLL. PrimarygamePID34108underuserVS19104lastCIMpreserved, noDeploytrue soNOprimaryinstall. No gameplay/FPS/navigation/audio/visualverificationyet; oldpending10:15reporthistoricalsupersededbybatch3. SeparateclientbareDLLprobeConVarRefsv_glowenablewarning(servernotloadedthere), notproofofruntimebug. ActualSteamupdateVPKcontainsbothsoundpatchbanksverifiedsound_patch_bank_presence.json,0assetscopied. Goalnotcomplete.

25octREALprivatebatch3startupFAILED0xC0000005CHLClientConnectcdll_client_int1463RegisterTerrorCoreEvents. NewearlierhookafterConVarRegisterwasConnect(notInitlikeoldCSS), gameeventmanageronlyassignedInit1525. MovedcallAFTERsuccessfulfilesystem+gameeventmanagerfactoryinitializationinsideInit, noNULLskipstub. PreservedfailureJSONlaunch_integration_batch3_startup_failure; batch3pendingmanifestnowexplicitfailed/supersededclientrequired. PrimaryPID34108untouched. Needclientincremental+repeatrealprivatetest; wholegoalnotcomplete.

25octprivateafterstartupfix: clientincrementalEXIT0, 180sprivateprobecompleted(noAV), but CUAreadonly6366036 showedloadingposter+SFUIOnClientInsecureBlocked_init_cmdmodal, NOTingame. SourceClientModeCSFullscreenOnEvent3942alwaysRestoreTopLevelMenuonengineinitsecuritynotice; TERRORnowmarkssecureeligibilityfalsebutreturnsforreasoninitonly, retainsactualconnectrejection/engineSteamchecks(signatureunchanged). ThisfixUIreactionnotsecuritybypass. Freshconsoleoffset5143672only84730newbytes, noprintedshaderassertsinfreshsegment(oldlogappendconfoundedearliersearch). FreshrawDirtsteps16eachprovedserverInfectedHandleAnimEventrawEmitSound; addedrealInfected.prefix+surfacedatanullcheck, samevalidatedbanks. Needclient+servercompileandnewprobe. Primary34108preserved.

25octbatch4private180sendedalive/noAV, menumodalremovedCUA10230330verifiedbutstillloadingposter; DONOTclaimingame. Nativeownmainthreadstackbatch4_loading_main_thread.jsonshowedSetSound->SPrecacheSound->AudioCreateMemoryWave->CacheGetInfo->GetStartupDataRIFFfilesystemread; oldSoundEmitterSystem1619TERROR&&GAME_DLLusesPrecacheSound(name,IsX360()), nativeCSGOalways true marksall11096voicesRES_PRELOAD. RestoredexactoldguardPCfalseonserver/consoletrue, client/CSoriginaltrue unchanged; actualregisterednetworkslotsretainedplaybackloadsrealwave, nofakeorremovedsounds. Needclient/serverincremental+privatetest. Freshbatch4rawDirtstepmessagesabsentafterserverprefixfix. No primaryinstall.

25octbatch5REALclient/serverReleaseX64bothEXIT0 (soundbasebatch3alreadyEXIT0), privateupdatedsha manifestintegration_batch5_pending_install.json. Own180stestterminalsession67914EXIT0harness, gamealive/test_process_stoppedtrue,nounhandledAV; reportlaunch_integration_batch5_audio_policy.json. CUAreadonly2444166screenafteraudiofixleftloadingposterbutBLACKworld+63FPSoverlaymaps/c1m1_hotel.bsp, NOTvisualmap/gameplayproof, DONOTclaim63FPSperformanceforblackframe. Primary34108untouched; ownwindowremovedonboundedend(noinputsent). Runtimefresherrors includeTerrornavnoPLAYER_START/checkpoint/reachableinfo_player_start(flowinvalid),VScript__vrefs missingChallengeScript,missingdirector_base.nut,sceneintroProduceractorabsent,CSlisteners. NextinvestigateactualNAVLoadreturn/nativeformatagainstoldworkingbranch+ClientActivepopulationandVScriptbootstrapbeforedeploy. Currentmanifestexplicitmap_visual_verifiedfalse/gameplayfalse. SoundrawDirtspamabsentafterInfectedserverprefixfix; residualError/T_DefaultSuitandCSassetsunresolved. Goalactive, no primaryDLLdeployment.

25octNextBotuserinvestigation: realSteamc1m1_hotel.nav545129bytes independentlyparsedv16/sub14,1582areas,43PLAYER_START,fogcount0allfogindex0,validvisibilityand8trailerbytes. ThereforeinvalidflowNOTevidenceNAVabsent/oldNextBotAPI. AddedpreciseNAVLoadfailurediagnosticareaindex/byteoffset/versionandTerrorLoadreturn beforedecidingrepair; noforcepath/fakeNAV. Neednewserverbuild/runtimefailureoffset. Currentusergame32852active,MSBuildnodesactiveobserved, noprocesskilled.

25octNextBotNAVcurrentturn: build_server_nav_diagnostic.console.logREALexit0session36569. Two boundedprivateattempts ended terminal:49912crashed0xC0000005tier0mem_helpers134throughdatacache+engine+serverbeforeNAVactivation(savedlaunch_nav_diagnostic_cache_crash.json);29671SteamAPIInitcreatepipefailed, GetProcesssteamabsent, savedlaunch_nav_diagnostic_steam_unavailable.json. NoSteamcheckbypass/nooriginalprocesskill. ActualindependentNAVvalidationreportc1m1_nav_format_validation.json1582areas43starts confirmsdiskfileexistsandparses; runtimearea/failurediagnosticsnotreachedsoNOclaimNextBotmovementfixed. EarlierNextBotresetorderingfixcompiledbatch3remains. NeedresolveprecedingcachecrashandrepeatwithSteamrunningtoreadNAVfailureoffset. Goalactiveunproven, primaryDLLunchangedthisturn.

25octuserhealcamera/inventory/HUD: EnsureWeaponInfoLoadedacceptedvalidhandlewithoutbParsedScript; nowchecksparsedflag, PrecachealwaysEnsure, lazyGetWpnDataalsohandlesunparsedrecordsavoidingdefaultslot0/ammo/model. DirectorAddSurvivorBotafterfinalteam/characterGiveDefaultItemsonlyaliveSurvivor,preservesexistingsecondary,notrespawn. NativeCWeaponCSBaseDrawCrosshairTERRORreturnsbecauseexistingrealCHudTerrorCrosshairownsrender. ThirdpersonOverrideViewanchorsXYGetThirdPersonViewPositionpreservingincomingeyeZasoldClientModeShared; managercollisionusesAbsOriginunderTERROR(parenttransformsconsistent). Thesearesourcefixes,notprovenuserreportedissuesresolved; pendingcompile/runtime. SpecialsNAV/movementstillunresolvedpriorreport; nofakefullmigrationclaim.

25octcameraInventory validation: initialclientC2248privateCSGetThirdPersonViewPositionfixedviaC_BasePlayerpublicvirtualdispatch(noaccessmodifierchange). Retrybuild_client_camera_inventory_hud_verified.console.log andserverequivalentbothEXIT0session77881. NoSteamprocessavailableforruntime(now), nosecuritybypass/noDLLinstallprimary. Camera/heal/slot/bot/HUDchangescompiledbutgameplayunverified, specialsNAVstillpending. camera_inventory_hud_changes.jsonrecordsactualscopeandlimits.

25octNAVbindingaudit: CNavMeshPostLoadignoredvirtualareaPostLoaderror(includingTerrorvisibilityindexreject), nativeCNavAreaPostLoadreportednullconnectionthenimmediatelydereferencedGetCenter. TERRORnowpropagatesareaerrorwithIDandnevermarksbadbindingNAV_OK; nullconnectionrecordsNAV_CORRUPT_DATAwithoutdereference. Notfakeconnection/skipmissingNAV. Sourcependingcompile/runtime; noassertsuppression, originalCSbranchesretained. Earlierturnprogresssource+successfulclientserverbuild; goalnotcomplete.

25octHUDscreensuser: PanelApplySettings4899assignsGetColor(namedWhite)->transparent immediately; namedoverrideonlyresolvednextschemePerformApply4337. TerrorstateLoadControlSettingsafterApplySchemecausesmissingnames/deathtext/backgrounduntilnextscheme. AddedResolveTerrorControlColorsknownfg/bgaliastocurrentpanelISchemeRGBAinmemorybeforeload, leavesunknown/numericunchanged, noresrewrites. Team/localhealthApplySchemenowreloadactiveauthoredresourceatcorrectschemeproportion, preserveincapstate. SpectatorbaseOnThinkreenablesgenericplayerlabel/bars; ownOnThinkhideslegacyownersafterbaseeachframewhileTerrorresourcepanelsremain. Sourcependingcompile/visualverification; notclaimimagesfixeduntiltest.

25octspectatorinputuser: TerrorClientCommandspec_modeignoredexplicitnumericargumentandcycledalways; nowhonorsrequestedeye/chase/allowedroam, noargcyclesasbefore. spec_next/prevpreservedeath/freezecameraphaseinsteadprematuretargetschange. NativeCSoriginaluntouched. UserHUDscreensstillneedsvisualproof; sourcechangesnotdeclareL4D2identical.

25octHUDspectatorvalidation: client/serverbuild_hud_color_spectator.console.logbothReleaseX64exit0(session72155terminal), sourceincludesnormalizedcolors/current-schemehealthlayouts/legacySpecpanelhide/inputmodehandling. Reporthud_spectator_resource_fixes.jsonvisualfalse. Noprimarydeploymentorvisualsuccessclaim. PriorNAVbindingruntimefailurearchivedlaunch_nav_binding_shutdown_failure.jsonactualstackmm_framework53/904/801duringDLLshutdown(afterServerShuttingDown), separatefromloadNAV; flowwarningstillobservedneedsfurtherwork. Goalnotcomplete.

25octshutdowncrashfix: realNAVbindingruntimeAVstackTerrorEventsBroadcast53<-CloseSession904<-TerrorFrameworkdestructor801duringCRT/DLLunload. DestructorunconditionallyCloseSessionbroadcastsevenafterm_InitializedShutdownalreadyclosed/unloadedclientlisteners. Destructor nowonlydeletesremainingownedTerrorSessionKeyValues; actualShutdownstillCloseSession/LeaveLobby/voicecallbacksrichpresencecleanupwhilesystemsvalid. No fakeeventfiltersorSteamshutdownbypass. Needsmatchmakingcompile/repeatshutdownverification.

25octusermeleeondeath: CTerrorMeleeWeaponGetWorldModeloverridesper-meleeinfo,butGetWorldDroppedModelinheritedFileWeaponInfofallbackgenericweapon_melee placeholder. NativeCWeaponCSBaseDropcallsVerifyAndSetContextSensitiveWeaponModelwhichswitchestoGetWorldDroppedModelafterownerNULL. AddedmeleevirtualGetWorldDroppedModelreturnsownGetWorldModelsharedclient/server; basePrecachealsoprecachesmatchingdroppedindexautomatically. Realper-meleemodel,nostubornewasset. Handattachment/thirdpersonanimationrequeststillunderinvestigation, notdeclaredfixed. Sourcependingbuild.

25octmeleeworldanimationaudit: CBaseWeaponWorldModelHoldsPlayerAnimationsnativeNumSeq>2enablesBaseAnimatingOverlayweapon-drivenplayerbonepath; TerrorL4D2meleeusesownTerrorPlayerAnimState, nowTERRORmeleeparentreturnsfalse(actualplayeranimationsretained). SetOwningWeaponbeforeonlyrefreshedonparentpointerchange, nowTERRORalsorefresheswhenmodelpathchanges+resetcapabilitycache; meleeOnDataChangedafterresolvedscriptupdatesexistingworldentity. Preventsstalegenericworldmodelwhenm_hMeleeWeaponInfoarriveslate. Sourcependingcompilevisualtest, do notclaimallmeleeanimationsfixed.

25octmeleevalidation: selectedClCompile4realchecksclient/serverbasecombatweapon_sharedandterror_melee_weaponallEXIT0session48902. InitialmultiSelectedFilescommandMSB1006semicolonargumentfailedbeforecompile, correctedonefilepercall. Headers/override/worldrefreshandTerrorclassanimationbranchcompile; NOTfullDLLlinkorruntimeverified. IsMeleeWeaponnonvirtualreadsGetWpnData.m_bMeleeWeapon, newanimationguardusesdynamic_castactualCTerrorMeleeWeapontoavoidCSclassificationassumptions. Allnewchangesremainstagedsource, fullrebuildrequiredafterheaderchangebeforedeploy. Actualthirdpersonattackposeanddeathphysicsnotyetverified.

25octuserpreserveL4D2scriptsNextBotport: actualdiffoldworkingNextBotInterfaceinitializes4lazycomponents/updateflag/debugstate, CSGOomitted; restoredTERROR. Olddestructorintentionfirstbeforebody/locomotionrestoredTERROR(actiondestructorsquerycomponents). NextBotManagerconstructorzeroaccumulatedtimersandShouldUpdateusesactualaccumulatedbudgetforunflaggedsliders (CSGOsum0permitsalloverbudget), restoredTERROR. GroundLocomotioncollisionfilterusesbodycollisiongroupandIsPositionAllowedbeforeSetPositionasold, CSoriginal#elsepreserved. NoL4D2script/resource/NAVedits, noentirecommonfilecopy. Needcompileandruntimebotpathproof. Neighborcrowdavoidanceoldalsoabsent(SKIPMEnative), stillpendingadaptation.

25octNextBotportvalidation: Interface/ManagerselectedcompileEXIT0; GroundLocomotioninitialC2039oldIBodyGetCollisionGroupAPIabsent, migrateddeclaration+inlineTERRORexactolddefaultCOLLISION_GROUP_NONE(implementationsmayoverride), compiledgroundverifiedEXIT0. Inlineplacedinsideincludeguardafteraudit. AddingvirtualIBodychangesTerrorvtable=>FULLserverrebuildmandatorybeforedeploy,noobjectpartiallink. Scripts/resources/NAVuntouchedthisbatch. Endtoendbotmovementstillnotproven.

25octuserNOCOMPILE: verifiedownMSBuild30384suffix.nextbotMeleeanddescendantsonlystopped(4176,12744,25580,37204,27712,30384), userVS19104nodesuntouched. SourcefixdistantTpose: ReevauluateAnimLOD400unitmaskexcludedBONE_USED_BY_VERTEX_MASK; C_BaseAnimating3263intersectsrequestedmask->novertexboneupdates. TERRORmaskincludesvertexbits+hitbox/attachments, originalCS#else, selectedmeshLODstillrequestedbyrendernotforcedhighLOD. RestoredoldworkingResolveZombieCollisionsbodyTERRORbounded3unitweightedneighborrepulsion+Touchpipelinecommononly(excludesWitch/dead/climbing), originalSKIPMECSretained. NoL4D2asset/scriptchanges; nocompileperuser. Needheadersignatureaudit/runtimeproof; previousfullserverbuildstoppedNOTgreen.

25octdistancefollowupNOCOMPILE: weaponworldSetupBonesnativeoverwritesrequestedmeshLODmaskwithLOD0exceptattachments. TERRORkeepsrendererrequestedmask(sameoldweaponmodelprinciple), avoidsforcinghighLODandmissingbonesotherLOD. RestoredoldTerrorUpdatePositionearlyreturnwhennewPosequalscurrentbeforecrowd/collisiontracesreducesidlebotworkwithoutchangingmotion. ResolveZombieCollisionheaderexistingunconditionalverified/GetNeighborsCUtlVectorEHANDLEmatchesrestoredbody. No compilation/testsorDLLdeploymentafteruserstop. Needfullcoherentrebuildlater, stoppedserverlognotgreen.

25octlatestlogSOURCEONLY: c03a25da log shows stamina ~1300 clamped into CS 0..100. Terror movement uses legacy milliseconds (jump sets1315.8, infected threshold2500): TERROR SendProp now NOSCALE, recovery1000ms/sec as old CSS, native CS unchanged. Observer mode lacked attack edges: added LMB next/RMB previous through existing filter, preserving AFK retake and death/freezecam lock. Found definite color pipeline bug: Terror submitted weights in DoPostScreenSpaceEffects AFTER manager Commit; next-frame Reset discarded them. Added OnColorCorrectionWeightsReset override before Commit, excludes unrelated CS death/freeze lookups. Player postprocess parameters also prepared there before DoEnginePostProcessing (previously set after draw). No scripts/resources edited, no compilation/deployment/runtime proof per user. Dark L4D1 maps, Boomer splatter and font failures still require investigation.

25octf1aacSOURCEONLY: existing cl_obs_interp_enable0 saved primary config with backup and Terror default0 (CSdefault1 retained). Actual Steam VPK index confirms mapspawn/director_base only .nuc in update and c8m1_apartment.nuc DLC2, target loader .nut-only. Ported legacy VScriptCompileScript function guardedTERROR including ICE key SDhfi878/plaintext-first/null-termination. NativeCS loader preserved. Intro hospital_intro_survivors_01.vcd ALREADY exists primary/runtime as authored trigger scene but absent image: ported old server CopySceneFileIntoMemory+LoadScene fallback/parser and client loose-source fallback. No need duplicate/rewrite L4D2 assets. BSP c8m1 version21 rotatedheader verified LIGHTING0bytes vs HDR3978784/worldlights6500: Map_CheckForHDR TERROR permits supported HDR when LDR absent despite optional mat_hdr_level<2. Not universal brightening/gamma override. New report observer_scene_hdr_audit.json; no compile/deploy/runtimeproof per user, full coherent rebuild needed.
`n25octCasterCameraUI: added DrpCasterCamera/FlmCasterCamera in advancemultiplayer.res with dropdowncastercamera.res, CPP UpdateSelections and command handlers set cl_obs_interp_enable 1/0; native host_writeconfig on NavigateBack persists. Localized English/Spanish/Latam label and tooltip explain smooth versus instant target switching. Staging and playable resources updated, button/navigation adjusted to fit new row. Resource braces checked; no compilation or visual runtime validation per user.

25octVScriptDirectorcrashSOURCEONLY: user stack LookupTerrorScriptFunction33 -> GetKeyValue1356 -> SQTableNext163. Helper initialized iterator=-1 but native API pushes integer unchanged; TranslateIndex and SQTableNext use -1 as _nodes index. Correct initial iterator0 (matches native FromScript_AddBehavior and other Terror DirectorOptions loop), retain returned-1 exit sentinel. Added invalid scope/empty name checks before lookup. SQObjectPtr AddRef/Release untouched; no exception swallowing. Audited both Terror GetKeyValue callers. Report vscript_director_iterator_fix.json. No compilation/DLLdeployment/runtimeverification per standing user instruction.

25oct74b4POLISHSOURCEONLY: log fatal weapon_m3 has no L4D2 script. Guarded22 native weapon entity registrations in cstrike15 weapon CPPs under !TERROR; original classes and project dependencies retained. TerrorWeaponIsAllowedForPlayer rejects nonCTerrorWeapon before accessing missing CS data. GetSlot now canonical retail IDs primary0/secondary1 (Steam update weapon_pistol bucket1/pumpshotgun+smg bucket0 independently audited), belt/carry custom masks unchanged. BaseViewModel new action resets playback1 before reload-specific rate, avoids retained prior action multiplier. Client wound dispatch now loads mounted blood_fx PCF on absent definition and refuses error-effect substitution for genuinely absent wounds; actual Steam bank contains gore_wound and infected/headshot/red effects. No new assets/scripts. Ground constraint uses same body collisiongroup as collision sweep, matching old source. Expanded existing opt-in terror_infected_animation_report with desired/actual velocity,ground,mobile,frozen/updateinterval to diagnose unresolved common immobility without default spam. AI root NOT proven, no forced movement or NAV bypass. Checked preprocessor balances; no compilation or runtime verification per user.

25octLEGACYLIFECYCLEauditSOURCEONLY: compared old/new gameinterface/cdll_client_int/NextBot lifecycle. NextBots perframeUpdate/NAVUpdate/Load/Activate/ZombieManagerprecache hooks already present (not missing AI tick). Verified ResetToneMapping exists current client; externalview runs player update. Definite omission server particle builtin simulation/render operators after Init before ParseParticleEffects restored TERROR as old; particles Init itself registers only children, does NOT register builtins. Restored old client postentity decalprecache residency+CacheUsedMaterials. Original CS paths retained. legacy_lifecycle_audit.json records actual client/server project inclusion candidates requiring review, not blindly appended. No compile/runtime proof, common infected motion remains unresolved.

25octCOMMONPATHprioritySOURCEONLY: focused diff old/new PathFollower (locomotion core already substantially matches old). Restored old CheckProgress function only under TERROR, preserving originalCS else: candidate pSkipToGoal+no uphill skip+commit only after IsAtGoal. Native IsAtGoal had lowheight OR clearcontinuation, legacy requires AND; TERROR restored safe AND. Preserved infected ledge/jump ownership and committed-drop avoids generic Avoid steering as old. No behavior tree changes, teleport, direct-origin fallback, collision bypass, or NAV generation. report common_path_progress_audit.json. Preprocessor balance checked before final small conditional; full rebuild+runtime movement verification still outstanding, no compilation per standing instruction. These are real route progression bugs but do not prove complete root cause of all common immobility.

25octSTEAMsourceaudit: CHLClientConnect already InitSafe+ClientSteamContextActivate, engine callbacks present, net_ws calls frameworkRunFrame. Definite missing caller TerrorGameUIConnectMatchmaking left mm s_HostNULL=>Steam()NULL=>RunFrameearlyreturn; added bridge invocation in CHLClientInit after native tier globals/SteamConnect before Terror framework checks. Existing SetTerrorMatchHostV3 version check and shutdown lifecycle retained. LauncherMain now SteamAPI_Init before creating app systems/D3D device (WindowsTERROR client only, dedicatedexcluded); failure warning leaves existing engine error handling. AppID480 unchanged/no fake auth/install. No compilation/runtimeoverlayoronlineproof. report steam_host_overlay_audit.json.

25octUSERLOG11261: full unique-line audit in LOG_CLEANUP_AUDIT.md/log_cleanup_audit.json. TERROR guards exclude CS player objective/GG/training listeners, clientmode/stats/ranks/achievement definitions, eventlog/HLTV CS objectives, bot-manager auto listeners+ServerActivate spawn-name override+EndGameFrame quota processing, native buy menu/econ schema/disconnect notifications. Shared menu/vote SDK schemas added with actual callers. Common path no longer rejects SPAWN_STOP_SCAN; chase restores Run after moving lure. Sound selector prefers requested gender then neutral bank when absent (real VPK banks audited); production-function regression TERROR/original both pass. Charger behavior speed declarations align replicated flags. Selected client/server/engine/sound compilation validated; initial server PDB conflicts resolved by source checks without PCH/PDB (/Y- /Z7), no PDB deletion. Retail L4D2 data/scripts/NAV untouched. Full coherent link/deploy/runtime NOT done; common movement root not completely proven, VScript/missing entities/NAV flow/activity/UI diagnostics explicitly pending in report.

25octUSERDROPBOT: fixes for dropped weapon physics and first-spawn survivor pistols. SurvivorBot InitialSpawn now performs CBasePlayer InitialSpawn and full Spawn while preserving support-team assignment; EquipWeapon can select existing primary/secondary with no active weapon. Terror world/dropped getters bypass inherited economy model overrides, respecting explicit dropped models and derived dual/melee variants. CS model-path classifier misses L4D v_models/w_models: TERROR drop explicitly selects dropped model, resets idle/cycle, detaches/clears merge flags before FallInit. TERROR FallInit uses authored SOLID_VPHYSICS (existing gravity fallback retained), throw velocity assigned once/woken. CS economy DropPhysicsMag excluded. Per-camera first-person legs no longer authorize body addons or separate held worldmodel. Retail data/scripts/NAV untouched. Details/compile checks in drop_spawn_fix.json and check_drop_spawn logs. Full coherent link/deploy/runtime still required; do not claim physics visually verified.

25octUSERMAPCAMERA: removed live fall estimate camera activation+invented fallback camera; authored deathfall entity retained after fatal fall. Imported old owning-file implementations for trigger_hurt_ghost/info_changelevel/checkpointdoor/infected+ghosttonemap/func_orator/caralarm+carglass/relativeteleport/impulsetrigger/scriptphysicsclip (11 registrations), adapting real trigger PointIsWithin and door Unlock/OnUse hooks under TERROR. Bone merge must request matched control bones, player LOD retains BONE_USED_BY_BONE_MERGE; fireaxe/Bill MDL matching L_weapon_bone verified. CS precache skipped, CS menu music event removed, teammate death uses real SurvivorDied response concept and fabricated voice precache names removed. Missing-sound original diagnostic retained; no Error sound substitution. 12 selected source checks passed, no link/deploy/runtime claims. Full coherent server rebuild required for door virtual additions. Audit MAP_ENTITIES_CAMERA_SOUND.md/map_entities_camera_sound_audit.json/entity_source_inventory.json lists remaining common entity/content/VScript/NAV work. Wiki blocked automated access; supplied catalogue+old local source used. Retail data untouched.

25octUSERTHIRDPERSONAIM: ClientTerrorPlayer UpdateClientSideAnimation no longer overwrites predicted local view angles from engine camera. Local animation uses latest valid CUserCmd aim, local aim before first command; normalize pitch/yaw, same direction drives flex eye target and Terror animstate. Remote actors retain network EyeAngles. Prevents render camera/view entity from owning live body/head orientation. Bill pose ranges inspected -90..90; no asset changes. Selected compile log check_thirdperson_aim_camera.log, no runtime proof/full link deployment. See thirdperson_aim_camera_fix.json.

2026-10-25 PS4: user explicitly requested a game-independent _PS4/PLATFORM_PS4/COMPILER_PS4 platform following PS3 conventions, without TERROR guards. Local OpenOrbis 0.5.4 + LLVM 18.1.8 installed in ../ps4tools. Native platform probe compiled/linked/converted/packaged and PKG validation passed without TERROR; threadtools compiled as a PS4 object with legacy warnings. Full tier0/engine/game port, original-platform rebuilds and console execution remain unverified. See ps4/README.md and ps4/build/validation.log.

2026-10-25 PS4 modules: traced PS3 PRX load/factory/unload through tier1/interface.cpp and tier0/dynfunction.cpp. Added native _PS4 module backend with /app0 paths, .sprx extension, signed kernel errors, ID-zero-safe opaque handles, borrowed loaded-module enumeration and kernel symbol lookup. Real InterfaceReg/CreateInterface fixture compiles/links/converts to SPRX and packages with probe EBOOT; PKG hashes/signatures pass. Production loader host tests zero failures with mocked kernel only. Full engine links, native runtime lifecycle and original-platform builds remain unverified. See ps4/MODULES.md, modules_report.json and build/modules_validation.log.

2026-10-25 PS4 engine sweep: added repeatable audit-engine.ps1 covering representative core/filesystem/appframework/input/material/studio/network/engine units and PS3-boundary inventory. Fixed PS4 SysV VECTORCALL selection, real TSC calibration using monotonic kernel time (no /proc), isolated native PS4 timers from POSIX duplicates, 64-bit OS classification and /app0/eboot.bin path, explicit no-debugger-query behavior, and CUtlBuffer PutFloat pointer truncation under _PS4. CPU object included in probe EBOOT; package+module+thread checks passed (build/engine_milestone.log). Eight units pass syntax in the broad diagnostic sweep; twelve fail; two selected paths absent. This is not full module configuration/linking or a runnable engine. Full original-platform builds and PS4 execution unverified. See ps4/engine_audit.json.

2026-10-25 PS4 bootstrap/base milestone: user supplied real shadPS4 crash at tier0 base+0xa53d mapped to Plat_Alloc allocator virtual call. Fixed DT_INIT module_start plus actual linker-defined constructor bounds (installed CRT tentative arrays had landed in BSS). Own common/ps4/module_startup.cpp, priority-sorted constructor layout, module finalization, metadata regression check 37 constructors. In shadPS4 observed allocation_clock_benchmark_cpu=1 and real fixture factory=1; find_loaded failed due internal libname duplicate .sprx suffix, fixed packaging; subsequent two replays failed emulator host backing allocation before guest, cannot claim full probe pass. StopUnloadModule stubbed means unload not verified. 39 tier0 units strict-linked/converted; 45 tier1 units archived; 33 mathlib units archived; vstdlib partial. Whole engine NOT finished. All native additions remain _PS4 without TERROR requirement. See ps4/BOOTSTRAP_FIX.md and base_libraries_report.json.

2026-10-25 PS4 system/vstdlib: new _PS4 system language mapping (30 native enum values, native error output) plus atomic session-owned game-user/guest setter-getter boundary. KeyValues now uses PS4 APIs, active count published by cl_splitscreen init/shutdown/add/remove source hooks (full engine compile/runtime still pending); native profile-manager guest publication remains unfinished. Both production host regressions passed with mocked OS boundary. 40 tier0 units strict-link + constructor metadata + SPRX conversion; real tier0.so import view hides private static CRT exports (fixes dependent protected __uflow collision). Nine vstdlib units and real interface registry strict-linked against tier0 + tier1/mathlib and converted to vstdlib.sprx; extended package integrity passed. New runtime not verified; emulator retry skipped after current available commit ~5.7GiB below threshold. Whole engine NOT complete. See ps4/SYSTEM_SERVICES.md and system_services_report.json.

2026-10-25 PS4 local devices: added production tier0/ps4/ps4_devices.cpp + public API, native UserService initial identity/name, explicit per-slot logged-in user selection with duplicate rejection and acquire-before-release, owned Pad handles (including zero), neutral disconnected reports, native sticks/triggers/rumble, logout cleanup; native 256-frame stereo float 48k AudioOut transport with signed errors and idempotent close. 41 tier0 units compiled, strict-linked both ELF and shared import view, converted SPRX. Device lifecycle host tests exercise production source with mocked SDK. This is a device boundary, NOT completed engine integration: CInputSystem event mapping, profile UI/save ownership/guest discovery, IAudioDevice2 queue and 44.1->48k conversion remain pending. No claim of console audio/controller runtime.

2026-10-25 PS4 connected devices: CInputSystem now starts/stops native users, polls PS4 pads into Source per-slot button and X/Y/U/R/Z events, releases disconnected/disabled controls and routes rumble. Distinct PS4 input platform/gamepad capability. Explicit ps4_users/ps4_select_user commands and native login-list/name API; engine profile names publish before userinfo connection and split-screen requires selected profile (large engine units still blocked in older headers). IAudioDevice2 PS4 backend has bounded worker queue, 44.1->48k continuous rational stereo conversion, normalized/clipped float output, focus/silence/error/cancel/drain/shutdown; selected via PS4 audio subsystem. 13 production/test-fixture units strict-linked and converted to source_devices.sprx, included in validated PKG. Host loader/system/device/audio-stream/timing tests pass. shadPS4 run 20261026-005225-432 loaded actual module, real input factory passed, native AudioOut opened 48k stereo, worker queue drained/closed, integration result0; vstdlib probe passed. Later global wait test exited1 at 19666us vs requested20ms; fixed native deadline recheck preserving interruption errors and host-tested. Two later executions failed host backing-memory allocation BEFORE guest, so latest full CInputSystem Init/poll/profile probe and global exit0 NOT verified. No full engine/game/renderer/hardware claim. See ps4/DEVICES_INTEGRATION.md and devices_integration_report.json.

2026-10-25 PS4 autonomous goal started: integrated guest probe must finish exit0. Extracted shared production PS4_MapInput mapping and added host regression using actual engine enums (four slots, simultaneous triggers, correct R pitch, disconnect/disable releases). Six host suites pass; rebuilt 13-unit strict-linked SPRX and validated PKG. Added integration stage markers, per-component runtime observations and module hash, read-only host memory diagnostic. Latest emulator attempt 20261026-005804-023 failed before guest; available host commit measured6.16GiB then5.86GiB; extra emulator dmem/fmem0. Runtime goal active, no new native-input or whole-probe success claim.

2026-10-25 PS4 autonomous goal ACHIEVED (2026-10-26 UTC): current integrated probe run20261026-010145-518 executed all checks and guest exited0. Real CInputSystem factory/Connect/Init/PollInputState/StopRumble/Shutdown/Disconnect completed; native emulator profile1000/shadPS4 with connected pad, pollcount1/joysticks1/events0. Actual AudioOut float stereo48k worker queue drained/closed; vstdlib KeyValues/state/random, tier0 allocation/clock/benchmark/CPU and module factory/find-loaded/error checks passed. Deadline sleep measured20580us after20ms request. Runner observations verify EBOOT+module hashes match current artifacts, 13-unit strict link+SPRX+PKG validation and six host suites remain passed. Host resource blocker happened intermittently, now cleared for this run. Hardware/full renderer/game remain unverified; emulator UserServiceInitialize dummy and StopUnloadModule stub prohibit native lifecycle/unload claims. See ps4/DEVICES_INTEGRATION.md, devices_integration_report.json and build/emulator-runs/20261026-010145-518/observations.json.

2026-10-25 PS4 engine dependency goal active: native imageformat enum shared with existing PS3/GL declarations, PS4 NO_STEAM CSteamID typedef collision avoided, desktop-free engine input/window branches, native direct-memory capacity query for engine sizing/reporting; material uses shader-factory hardware config, studio counters explicit unsigned casts. Improved audit actual protobuf/generated/audio include paths and corrected real source paths;20/22 syntax passed, failures vphysics IVP include configuration and net_ws native FIONBIO/Crypto++ config. Protobuf2.5.0 upstream runtime34units +3actual engine generated schema units compile, runtime/message archives, CNETMsg_Tick roundtrip module strict-linked/converted. Extended PKG validates, six host suites passed. New package attempt20261026-012152-679 failed emulator backing allocation before guest; no network roundtrip runtime proof. Goal remains full engine build/link/startup, NOT completed. See ps4/ENGINE_DEPENDENCIES.md and engine_dependencies_report.json.

2026-10-25 PS4 physics/network stage: all194 physics sources from six existing projects compile without TERROR (hk_base9,hk_math18,havana15,IVP87,compact43,VPhysics22); actual VPhysics module strict-linked and SPRX converted. Standalone POSIX/64bit settings, native alloca include, LP64 datamap int conversions, custom-pointer map offsets, collision helper export-name clashes and assertion macro fixed underPS4. Actual current-branch interface implementations previously TERROR-only now shared via TERROR||_PS4 in physics owning files, without defining TERROR or adding empty virtuals. NET_OpenSocket native fcntl nonblocking setup preserves flags and fails closed; Crypto++ include config corrected.22/22 representative syntax checks pass (not fullengine). Added compiled/linked sphere gravity/environment teardown probe and native UDP protobuf loopback test. Enlarged PKG validates; attempt20261026-013444-845 failed emulator host backing before guest, so physics+UDP runtime NOTverified. Six host suites passed. User expanded goal through full PS4 port and requested future-platform documentation: added ps4/MULTIPLATFORM_HANDOFF.md. Fullengine/game/renderer/other-target builds remain incomplete; goalactive. See PHYSICS_NETWORK.md and physics_network_report.json.

2026-10-25 PS4 filesystem/engine objects: actual filesystem_stdio+VPK10sources plus5real dependencies/bootstrap+integrationfixture compile and strict-link; native SPRX produced. Fixed PS4 pak size LP64 cast preserving>32bit. Packaged native FS read/searchpath/write/read/remove/shutdown fixture; attempt20261026-014150-396 failed host backing beforeguest (FS runtime NOTverified). Original engine VPC condition/source-continuation inventory310selectedexisting/32excluded/0unknown; not fullVPCgeneration/includeintegration. Actual engine fullpass284/310, refined fullpass299/310, targeted repairs compose304/310 objects with logs; no enginelinkclaim. Proper PS4 POSIX/64bit/console/SPRX flags, profile bound constant, ACKcasescope, explicitgeometry/SIMDcasts, CPU/socketheaders, game OS label, real RCONboundedpeek/fragment/wouldblock/close handling, POSIXenv/binpath, genericvoice route, realbugfilecopy, quitdelegation and materialconfig/VGUI dimensions. Remaining6selectedfailures curl, host/profile-storage, nativewindow/display. Sixhostsuitespass. Goalactive throughfullPS4port; see ps4/ENGINE_OBJECTS.md and engine_objects_report.json; MULTIPLATFORM_HANDOFF guide retained.

2026-10-25 PS4 native display/HTTP: tier0 native VideoOut open/query/close reference ownership added, 42 core units compiled and strict-linked; seven host suites pass including actual display source with mocked SDK. No display runtime/render/flip claim. Official curl8.23.0 target build196steps complete with genuine target-linked feature checks; all archive members strict-linked with SDK libc/kernel/SceNet and converted source_http.sprx. Scoped HTTP only; TLS/HTTPS and runtime request pending. SDK Linux-option and incompatible stropts header handled by separate platform configuration, SDK/upstream files untouched. Actual engine downloadthread compiles; composed305/310 engineobjects, fullengine linkage/game still incomplete. See ps4/DISPLAY_HTTP.md; goal remains unfinished.

2026-10-25 PS4 complete selected-engine object pass:310/310 rebuilt from current headers and archived libengine_ps4.a (response-file archiving avoids Windows command length). Native CGame display ownership/input/actual dimensions/shutdown and logical mode viewport branches compile; core display probe observed in shadPS4 run20261026-025239-604 open/query/close0,1280x720,refreshenum3/59.940060Hz,guestexit0. Not CGame or renderer runtime proof. Session per-slot guest roles isolated/tested, explicit API not native OS guest classification; legacy PS4 user-count delegates session state. Real ConVarUtilities used, unsupported Steam secure access disabled; Xbox-only voice route excluded, native microphone/voice extension explicitly unavailable and NOT registered as success stub. Seven host suites passed, core42 rebuilt/strict-linked. First complete strict engine dependency link1212undefined/0duplicate; actual tier2 original21+interfaces1 compile/archive, native fcntl sockets and connect SO_ERROR verification; second strict link1115undefined/0duplicate. No engine ELF success/runtime claim. Larger diagnostic attempts025555-518 and030206-660 failed host backing beforeguest. Fullport remains incomplete: real module/UI/render dependencies, native persistence, microphone, TLS, full integrated startup/hardware. See ps4/DISPLAY_HTTP.md and engine_objects_report.json.

2026-10-25 PS4 UI dependency integration: original vgui_controls79 unconditional sources and original dmxloader6 compile/archive from their VPC source lists. Added separate reproducible build scripts, preserving original VPCs and other targets. DMX metadata offset conversion to existing int ABI guarded _PS4 using size_cast; engine replayhistorymanager owning consumer rebuilt and archive refreshed. Actual full strict engine link now191 undefined/0duplicate, down from1115 with tier2. No engine link success or UI rendering/runtime claim. Real unresolved names exported in ps4/build/engine/missing_symbols.txt: Crypto++, bitmap/VTF, appframework/tier3/matsyscontrols, native engine audio/capture and proprietary Steam/phonon routes remain. Goalactive; full game/render/storage/TLS/hardware requirements still incomplete.

2026-10-25 PS4 support dependency stage: reviewed direct original VPC sources bitmap14,vtf2,tier3=5,appframework3,quickhull5,matsys_controls24 compile/archive; PS4-only explicit VTF uint16 dimensions and particle unsigned kill-list fields preserve legacy routes. Crypto++ original GNUmakefile library source selection122units compiles/archive using portable C++03 and CRYPTOPP_DISABLE_ASM; dependent-base lookup fixes guarded_PS4, original other-target lines retained. Complete portable pass had only Panama lookup failure, repaired/recompiled then complete archive produced; no cryptographic/RNG runtime proof, /dev random route unverified. Actual strict engine link43undefined/0duplicates after real libraries, down from191. Missing symbols saved build/engine/missing_symbols.txt. Remaining VTF methods/audio/voice/Steam/SteamAudio/BZip2/movieframework dependencies unresolved; no engine module success/fullgame claim. See ps4/SUPPORT_LIBRARIES.md.

2026-10-25 PS4 BZip2: all8 original utils/bzip2 VPC C sources compile and archive through new build-bzip2.ps1; actual archive integrated into strict engine link. Undefined symbols43->40, zero duplicates; engine not linked. Native compression/download runtime remains unverified. VTF remaining console methods originate separate PS3/X360 packed-format loaders, cannot treat their source as PS4 texture-format support. Continue real VTF/native audio/Steam routes. Goalunfinished.

2026-10-25 PS4 lowlevel audio dependency: original shared device selector/null, actual mix.cpp and simple_filter.cpp plus existing native device_ps4.cpp compile4/4 with target console/POSIX flags and archive via build-audio-lowlevel.ps1. Real library added to strict whole-engine link resolves8symbols including device lifecycle selection and ScaleBuffer; remaining32undefined. Native playback from fullengine still NOTverified, microphone/mixercontrols/phonon routes incomplete. Earlier native silent device fixture is separate evidence. No engine link success.

2026-10-25 PS4 startup dependency fixes: sys_dll2 avoids desktop Steam relaunch only on_PS4+NO_STEAM, actual startup source compiled and engine archive refreshed. Explicit supplementary original engine/movieplayer_matchframework.cpp compiled/linked with target console/POSIX flags, existing CGame video startup dependency resolved (original VPC only selected Xbox/PS3). This is original implementation, not a new success shim. Strict engine link now30 unresolved; no fullengine success. VTF native data contract remains pending. See build/engine/movieplayer.log and link.log.

2026-10-25 PS4 transport configuration repair: SOURCE_HAS_STEAM_DATAGRAM is now0 only for_PS4+NO_STEAM, preserving original PC/PS3/Xbox/TERROR selection. Existing direct networking retained; Steam transport not claimed. Four direct macro consumers net_ws/net_support/baseclientstate/sv_steamauth compiled and archive members refreshed; actual strict link24undefined, no SteamDatagram/SteamNetworkingUtils unresolved. Shared net.h transitively includes feature config: fresh fullengine rebuild is required before claiming current integrated ABI consistency. Fullport still incomplete, engine not linked. See SUPPORT_LIBRARIES.md.

2026-10-25 PS4 verification in progress: fresh fullengine build-engine.ps1 launched after transport header repair; active process handle32557, progress recorded build/engine_transport_full.log and compilation_in_progress.json. Not yet a completed fresh pass. Seven host suites pass current_regressions.log. Native voice_PS4+NO_STEAM now skips CSteamAPIContext initialization, preserving other-target code; microphone backend still pending and full pass/link validation pending. Do not use prior24-symbol count as a new post-rebuild result until process completes and link-engine.ps1 runs.

2026-10-25 PS4 fresh verification completed: process32557 exited0; entire310-source engine pass compiled and complete archive produced after transport/voice fixes, log engine_transport_full.log. Strict engine link repeated against refreshed archive and supplemental original movie framework:21undefined/0duplicates. Missing SteamAPI context getters/internalcreate resolved by correct_PS4+NO_STEAM voice initialization guard; capture remains unimplemented. Seven current host suites passed. Not fullengine linkage/startup, not gamecomplete. Structured report/archivehash refreshed, transport full-rebuild pending flagcleared.

2026-10-25 PS4 AudioIn boundary: added production ps4_audio_input.h/cpp native open/read/close ABI checked against public shadPS4v0.20.0 audioin.h (installed OpenOrbis headers have untyped placeholders). Native voicechat monoS16 512samples/16kHz, caller-owned handle/capturethread, buffer capacity validation and native errors propagated. Core43 sources rebuilt strict-linked SceAudioIn. Eight host suites passed incl production boundary mockedcalls, validhandle0, failedopen/read/close, undersized/nullbuffer rejects/canary. No native capture runtime/IVoiceRecord/resampling/mixer/headset integration claim. Existing21 engine symbols unresolved, fullportactive.

2026-10-25 PS4 AudioIn initialization: actual sceAudioInInit added before first open on serialized capturethread; negativeinit preventsopen and remainsretryable, subsequentopens reuse successfulinit. Mockboundary suite extended to check initfailure/retry/openfailure/one-timesuccess. All8host suites pass and core43 strictrebuild/link pass. Official shadPS4v0.20.0 audioin.cpp verified: Init isSTUBBED success; Open does backendallocation and Read invokesbackend, so init alone can never prove capture. IVoiceRecord/captureworker/resampling/runtime stillpending.21engine unresolved unchanged.

2026-10-25 PS4 IVoiceRecord production adapter: engine/audio/private/voice_record_ps4.cpp added native profile0 AudioIn capture worker, bounded latestsample32768 queue, persistent rational linear16k->requested8k..48k conversion, start/stop/join/release and nativeerror reporting. Actual voice.cpp routes_PS4 to newfactory and retains desktop routes; focusedowning voicecompile passed/archive refreshed. Adapter compiled as explicit supplement in strictlink (VPC targetintegrationpending), source logvoice_record_ps4.log. Link20undefined/0duplicates; DirectSoundcapture dependency removed via actual implementation. Runtimecapture/streamcontinuity/threadfailure/unplug/resampling tests stillpending; do not claim working mic. No new successstubs. Fullportactive.

2026-10-25 PS4 voice worker host verification: ninth suite compiles actual production voice_record_ps4.cpp with host std::thread/mutex boundary adapter and mockAudioIn/profile. Five rates8k/16k/22.05k/44.1k/48k tested with constant and ramp signals: exactoutputcounts/interpolatedvalues across native512sampleblockboundary, consume semantics, boundedoverrun latest128/canary, invalidrequests, profile/open/readfailures and join/close/release. All9host suitespass voice_worker_regressions.log. HostonlyusesC++17/MSVC STLversionoverride with Clang18; targetproductionremainsC++11. Native miccapture, pthreadcreatefailure, failedcloseownershipcleanup/unplugtiming and hardware stillunverified; no fullenginecompleteclaim.

2026-10-25 PS4 voice failure lifecycle: production factory now rejects failedpthreadmutexinit, neverlocks/destroysfailedmutex. Expanded ninthsuite injects mutexinitfailure, pthreadcreatefailure, nativeclosefailure, no-reopenwhileportowned and successfulclose-retry; all9host suitespass. Production nativevoiceobject recompiled by strictlink and has no own unresolvedAPI; fullengine still20 missing. Permanentnativeclosefailure on finalRelease/unplugblocking/runtime remainunverified, not claimedcomplete.

2026-10-25 PS4 VTF reader validation: original linear Unserialize now rejects zero storedmips/negative skip/skip>=storedmipcount under_PS4 before dimension/countreduction or imageallocation; existing otherplatformroutespreserved. Actual VTF2sources rebuilt/archivepassed vtf_mip_validation.log. No native runtime/negativefixtureproof yet. Audited materialssystem consolecaller uses originalplatformspecificheader/version/textureextension and preloadcontracts; nine VTF consolevirtuals cannot be filled by importing PS3 packedloader. FullnativeVTF integration remainspending, engine20unresolved unchangeduntilnextstrictlink.

2026-10-25 PS4 fullobjective completion audit: added ps4/COMPLETION_GATES.md mapping actual evidence to each required finalcondition. Current strictlinkfails, consoleVTF assetcontract unresolved, no PS4 shaderbackend identified in shaderapidx9 sourceaudit, native VideoOut isnotrenderingproof. Fullgame/module startup/assets/persistence/microphone/spatialaudio/TLS/originaltargetregressions remainrequired. Symbolcount mustnot be presented as percentcomplete. Goal remainsunfinished; this audit preserves fullscope ratherthan marking partialcompile ascompletion.

2026-10-25 PS4 linear VTF backend: new vtf_ps4.cpp implements9consolevirtuals using original littleendian linearVTF parser/ownedcopies, originalmappingdimensions/mipskip, actualthumbnailRGBAaverage validity, imagerelease, fullresidencypreloadpolicy/file-size. Offlineconversion returns original UOC_NOT_CREATED (no fakeconvertedfile). PS4private metadata resetconstructor/Init, proceduralmappingfallback. OriginalVPC unchanged; targetbuildexplicitlysupplementsPS4source,3/3VTFcompile/archivepass. Strictengine link11undefined/0duplicates vs20prior. Materialfilename/headerversion path, nativefixtures/thumbnail/mips/preloadbehavior/GPUupload stillpending; noclaimtexturesrender. See VTF_LINEAR_PS4.md.

2026-10-25 PS4 VTF nativefixture verified: synthetic7.2header+RGBthumbnail+threeRGBA mip payloads, actual IVTFTexture factory/deserializer. Initialrun20261026-042158-714 failedresult2 exposed sizehelper notcountingPOSIXreader's PCdiskpadding;_PS4VTFFileHeaderSize now+1for7.0/1,+15for7.2 (existingother-targetcodepreserved). VTF3sources/probemodule rebuilt strictlinkedconverted and staged; correctedrun20261026-042313-589 VTFresult0/displaypass1/guestexit0. Fixture checks all3mips/mappingdimensions/thumbnailbytes/imageoffsets/negativeandequalsmip-skips/truncateddatarejection. PKGbuiltbeforepaddingfixcontainspriorprobe; corrected module verifiedusingapp0staging, needrepackagebeforePKGdelivery. NativeVTFupload/materialintegrationstillpending; nofullgameclaim.

2026-10-25 PS4 material texture caller: original ctexture.cpp now selectsVTF_MAJOR_VERSION forPS4 at3headerreadsites; platformextensionalreadyempty so existing .vtfpathsretained. Two bakedconsoleformatrejects excludePS4 so actualshared CPUformatconversion permitted; consoleTexImage2D volume-depth branch includesPS4 withlinear/unpretileddata. Dedicated build-material-texture.ps1 compiles original ctexture.cpp with materialVPCdefines, producesrealobject/archive. Compilepass; no fullmaterialmodulelink or GPUupload/runtimeclaim. Queued/fullpreload memory/path/headers/formatconversionstillneedintegrationtests. OriginalPC/PS3/Xboxbranchespreserved.

2026-10-25 PS4 materialmodule milestone: direct originalmaterialVPC inventory27selected/1excluded/0unknown, all27compiled. Firststrictlink2unresolved(GetShaderDLLInternal,g_pHardwareConfig) tracedoriginalshaderlib; includedreal3sourcegroup BaseShader/ShaderDLL/shaderlib_cvar, fresh30/30compilearchivepassed. Strictmaterialmodulelink0undefined/0duplicate, native materialsystem.sprx converted5126096bytes. Scripts material-source-inventory.ps1/build-materialsystem.ps1/link-materialsystem.ps1 reproducible. No emptyshaderbackend/stubsuccess; moduleload/factory/init/render unverified, no PS4 shaderAPIyet. Fullengine11unresolved remainsseparate, gameunfinished.

2026-10-25 PS4 material nativefactory runtime verified: CheckMaterial+CheckVTF diagnostic PKGbuild95482 completed0/validated. Run20261026-043742-799 loaded real materialsystem.sprx and factory VMaterialSystem080 successcode0, missinginterface NULL/code1; VTFfixture0/displaypass1/guestexit0. ArchivedmoduleSHA256recorded. Module constructors/load/factory evidenced, NOT Connect/Init/renderer/device/draw/presentation. StopUnloadModule remains emulatorstub. Goalfullportunfinished, engine11unresolved remainsseparate.

2026-10-25 PS4 softwarevoicecontrols: actual IMixerControls implementation supplies atomic Q16volume0..1 andmute appliedpernativecapturedsample beforecodecresampling; invalid/nonfinite/outofrange values rejected, unsupportedhardwareboost/routing returnfalse. Owning init/shutdown reset/delete realcontrolobject. Native supplementary mixer+record sourcescompile, strictengine8undefinedvs11prior. Ninehostsuitespass including actualcontrolgainnegative/positive/mute/outofrange/unsupported/reset andexistingworker tests. No OSheadsetcontrols/nativecapture/gameplayclaim.

2026-10-25 PS4 demoHTTP sendfailure lifecycle: initializehCall invalidbeforefailedsend; new request-ownedFailToSend removespendingregistration beforeOnFailure/reentrantcallbacks then selfdeletes, afterexternalHTTP handlerelease. Existingotherplatformfailurepathretained. Owningdemostreamhttp.cpp targetcompilepass/archive refreshed. Nativecurltransport/callbackreplacement/runtimefailuretestremainpending;8unresolved unchangednotrelinkedthisstep.

2026-10-25 PS4 demoHTTP ownership followup: requestdestructor now owns releaseofvalidHTTPrequesthandle, covering successful/errorcompletedrequests previouslyunreleased. Sendfailure/Cancel directrelease retainedonlynonPS4 topreventdoublefree; PS4FailToSend removespendingbeforereentrantOnFailure+selfdelete. Owningdemostreamhttp.cpp targetcompile/archivepass. Runtimecallbackownershipregression/nativecurltransportreplacementremainpending, notclaimedtested. EightmissingSteamHTTPcallbacks+phonon symbolsunchanged.

2026-10-25 PS4 integrateddiagnostic refresh: build-platform CheckPhysics/NetworkMessages/FileSystem/Devices/Vstdlib/Material/VTF Package completedexit0, allrealmodule rebuilds/strictlinks and PKGhash/signaturevalidationpassed; integrated_current_package.log. Actualrun20261026-044611-541 failedhostbackingallocationbeforeguest; no newphysics/filesystem/UDP/device runtimepass inferred. Previousindividualmaterial/VTF/displayruntimeevidenceretained. Nativefullengine/game/render stillunfinished. Process92553 terminal0; no buildleftawaiting.

2026-10-25 PS4 VTF preload contract fixture expanded: FileSize(consoleoverload) rejectsnegative/equalmipcountskips before sharedsizecalculation. ActualVTFfixture checksheader-onlyfullsize matchesfilelength, full/preloadsizeagreement, invalidsizes0 andpreloadtrue withmipskip1 ownedimage/mapping. VTF3sources/fixturestrictlink/convertedmodule anddiagnosticPKGvalidationpassed; vtf_preload_package.log. Run20261026-044800-665 hostbackingfailurebeforeguest; expandednewassertions NOTobservedruntime. PriorVTFfixture runtime20261026-042313-589 remainshistoricalscoped. Fullportactive, engine8missing.

2026-10-25 PS4 realspatialaudio dependency acquisition: official ValveSoftware/steam-audio source pinned480dd64f513cc8a6437e7d5b9eb0d3f1d30c2fac downloaded/extracted under../ps4tools/steam-audio-source. ZIP SHA256 2FAC93A5DBBCFF162FCE6A6596BE9E4C31332EE15547DA80B2B4FCF6BA1A7390. CurrentofficialCMake4.8.1 APIiplBinauralEffectCreate/Apply differsoldengineiplCreate3DContext/CreateBinauralEffect; needactualAPIadapter andnativePFFFT/MySOFA/Zlib/FlatBuffers dependencies, PS4platformconfig beforecompile. No binaryELF reuse/Linuxalias/fakeHRTFsupplied. Eightenginesymbolsremain. Sourcepresentbutnotcompiled.

2026-10-25 PS4 SteamAudio foundation targetaudit: pristineofficialsource preserved; copiedcore/src/core to build/steam_audio/source with explicit_PS4->IPL_OS_PS4 detection (noLinuxalias). Fiveactualsourceunits log/memory_allocator/math_functions/air_absorption/distance_attenuation compilewithOpenOrbisC++14target; base_compilation.json/logs. NotcompleteSteamaudiobuild/link, noHRTF/FFT/MySOFA/FlatBuffers oroldAPIadapterproof. Eightengineundefined unchanged.

2026-10-25 PS4 SteamAudio reproducibletargetaudit: newbuild-steam-audio-foundation.ps1 verifiespinnedZIPchecksum, refreshesworkcopy/explicitPS4identity andcompiles10selectedrealunits. Ninepassinclbinaural_effect/hrtf_database/overlap_add_convolution_effect/panning_effect; PFFFTbackendfailsmissingpffft.h asactualdependency. foundation_compilation.json/perunitlogsrecord9/10, scriptfailsclosedwithoutlibrary. No completeHRTFlink/runtime/oldAPIadapter, engine8undefinedunchanged.

2026-10-25 PS4 PFFFT dependency targetbuild: officialSteamAudio dependencies.json pinsmarton78/pffft e0bf595c98ded55cc457a371c1b29c8cab552628; downloaded/extractedunderps4tools, ZIP SHA25624F7EDDD43C50769AA849DEC290D0932C9A279AA9DEA21DDCCA52C39218ECA85. build-pffft.ps1 verifieshash andbuildsactualfloatpffft.c+pffft_common.c (no doubles/benchmarkextras asupstreamflags),2/2compile/archivepass. Foundation includesnativeheader,10/10SteamAudiounitscompileinclpffft_fft. NoFFT/HRTFruntime/link/fullAPIadapterclaim,8engineundefinedunchanged.

2026-10-25 PS4 nativeFFT runtimepass: newfft_probe.cpp actualPFFFTfixture impulse/DC/sine,64/2048/4096sizes, independentimpulse/DCspectralchecks andnormalizedinversefinitetolerance1e-4. build-fft-probe.ps1 strictlink/converts, CheckFFT packagevalidated. Run20261026-045946-354 all3size result0/nativeFFTintegration0/guestexit0, archivednativeFFTmodulehash. RealFFTverifiedinemulator, notfullSteamAudio/HRTF/engineadapter.8engineunresolvedremain.

2026-10-26 PS4 MySOFA targetdependency: officialSteamAudio pin dd315a8ec1fee7193d40e4a59b12c5590a4a918c downloadedcompletearchiveSHA256524E7A28D83EDDC8E48A50B1C8146B929C2B2FC23DFB74F3F92387C9E11A64A9; selectivelyextractsrc/build/licenseunderps4tools (largeupstreamtestdatasetsretainedarchive). build-mysofa.ps1 hashchecks/parsesoriginal20unitCMakegroup, config1.3.3/staticexportheaders, sys/endian.h forwardertoactualSDKendian.h.20/20realCunitscompile/archivepass withbundledzlibheaders; Zlibtargetlink/runtimeSOFAfixturesstillpending. FullSteamAudio/HRTFadapter/gameunfinished,8engineundefinedunchanged.

2026-10-26 PS4 Zlib/MySOFA strictlink: upstreamSteamAudiopin Zlib51b7f2abdade71cd9bb0e7a373ef2610ec6f9daf downloadedZIP SHA2568BE92F276C1280AA4F46A878008C7BF295B6CA8DA0EB27B41E3666D894F0D32C; build-steam-audio-zlib.ps1 original15sourcegroup allcompile/archivepass. Upstreamzlibpatchonlyinstalltargetnotneededmanualstaticbuild. MySOFA20sourcesrebuiltwithpinnedheaders andallmembersstrictlinkedwithactualnativeZlib/libc/kernel,0undefined. build-mysofa.ps1 nowreproducestargetstartup+strictlink, noexternalprobeobjectdependency. NoSOFAload/HRTFruntimeyet, completeSteamAudioadapterpending, engine8unresolved.

2026-10-26 PS4 CPU binaural core: build-steam-audio-foundation.ps1 now builds 23 real upstream units, including context, SIMD array math, ambisonics panning, built-in HRTF, SOFA loader, convolution and FFT. Explicit IPL_OS_PS4 detection and PS4 SOFA compilation guard are applied only to generated work copy. All 23 compile; all selected objects strict-link with actual PFFFT/MySOFA/Zlib and target libc/libc++/kernel, zero undefined, producing spatial_core.elf and libsteam_audio_spatial_ps4.a. This is the required spatial subset, not the entire Steam Audio SDK API.

Native spatial fixture: build-spatial-probe.ps1 produces source_spatial_probe.sprx; build-platform -CheckSpatial -Package validates its diagnostic package. Actual shadPS4 run 20261026-051020-508 reports measurements=1250, samples=200, opposite lateral ear-energy ratios=36.812378 and 0.019262, native spatial integration result=0 and guest exit=0. Fixture processes 3 blocks per direction at the engine's 44100/2048 settings, checks finite samples, positive energy and directional change. This proves real built-in CPU HRTF/convolution processing, not SOFA-file loading, audible hardware output or game startup. The old engine API adapter and four Steam callback symbols remain unresolved; full engine still unfinished.

Diagnostic packaging fix: removed duplicate FFT/Material/VTF rebuild blocks from the package file-list stage and explicitly registers their SPRX files; added spatial module staging/file entry. Corrected invalid 6spectrum token in FFT fixture source; historical FFT pass is retained only as historical evidence, no new FFT run claimed. Spatial package and runtime above validate the new package path.

2026-10-26 PS4 engine Phonon integration: engine/audio/private/phonon_ps4.cpp implements the engine's actual legacy Create3DContext/CreateBinauralEffect/Apply/Destroy entry points over the real CPU HRTF core. Guarded _PS4, legacy PC/console implementation unchanged. Supports the engine's default HRTF, interleaved mono-to-stereo path; unsupported custom opaque data/callbacks and invalid DSP/formats return initialization failure. Effect retains shared context ownership; runtime work buffers allocated at creation. Engine strict link now compiles the explicit C++14 bridge and uses real spatial/PFFFT/MySOFA/Zlib archives. Phonon four undefined references are resolved; exactly four Steam callback references remain, with no successful engine link/game startup claimed. Current link_report.json/link.log contain the failed four-symbol audit.

Expanded spatial fixture now calls the legacy bridge, checks nonzero finite impulse output, context lifetime retained by effect, repeated destroy and invalid frame rejection. It compiles/strict-links/converts and its CheckSpatial PKG validates. First attempt with these new assertions (20261026-051321-602) failed host backing memory before guest execution; do not count it as bridge runtime success. Run 20261026-051244-171 exercised the direct HRTF fixture only (the new helper was not called then). Prior direct HRTF success remains valid. Full engine objective active; native bridge runtime/HTTP migration/renderer/game remain outstanding.

2026-10-26 PS4 Steam avatar dependency: cl_main.cpp excludes only Steam-specific avatar callback class/registration under _PS4, preserving all previous platform paths. Native profile/avatar integration is separate and not claimed. Owning cl_main source compiles, real engine archive updated and strict link rerun: exactly two undefined symbols remain (SteamAPI_RegisterCallResult/UnregisterCallResult in demo HTTP/HLTV). This excludes unsupported Steam service subscription rather than adding empty callback functions. Native Phonon bridge runtime retry 20261026-051353-672 also failed host backing memory before guest; helper remains compiled but runtime-unverified. Full engine remains unlinked; HTTP request backend/callback lifetime migration next.

2026-10-26 PS4 HTTP completion migration and engine link milestone: native engine/http_ps4.cpp/.h replace demo/HLTV transport and callback registration only under _PS4, with real libcurl multi transfers pumped by _Host_RunFrame. POST/body/header ownership, 32-request capacity, aggregate logical POST/response budget64MiB, one-shot callback dispatch, recursive cancellation/reentry serialization and actual IO/status reporting implemented. Unsupported HTTPS explicitly fails because target TLS/trust backend is still absent. Previous PC/console Steam paths retained. Original demostreamhttp/hltvbroadcast/host sources compile; real archive updated; link-engine.ps1 compiles explicit PS4 transport/Phonon supplements and strict-links all engine objects/dependencies with zero undefined. Engine converts successfully to engine.sprx (~36MB); link_report.json true is link evidence only. No successful engine load/Connect/Init/game startup claimed.

Native fixture coverage: CheckHTTP packages actual loopback GET/POST/404, copied POST, body access, callback release/reentry, cancellation/protocol tests; CheckEngine packages real VEngineClient014/unknown factory checks. HTTP attempt20261026-052010-359 and engine factory attempt20261026-052223-073 both failed shadPS4 host backing allocation before guest startup. Combined CheckEngine/HTTP/Spatial package builds and validates in engine_http_spatial_package.log, but execution of new HTTP/bridge/engine assertions remains unverified. Host snapshot later had5.28GiB available commit/1.16GiB RAM; no user applications or paging settings changed.

Actual HTTP host regressions: real upstream curl8.23.0 built196 Ninja steps as a separate Windows static library in build/curl-host-ninja. Earlier VS build canceled explicitly (session95684 exit1), replacement Ninja session68275 completed0. test-http-host.ps1 compiles the SAME native transport source for host and executes against a Python server bound only127.0.0.1. Sandbox loopback was denied; authorized escalated run passes GET, copied POST/auth header,404, server drop, inactivity timeout, single dispatch/reentry/release, cancellation,32-request capacity, HTTPS rejection and64MiB aggregate budget exhaustion/reuse. http_host_tests.log records allpasses; expected drop/timeout diagnostics are deliberate fixture errors. This is host transport evidence, not positive native HTTP runtime evidence. HTTP_TRANSPORT_PS4.md records contract, limits and remaining TLS/lifecycle/game integration work.

2026-10-26 native TLS dependency progress: downloaded the official Mbed TLS3.6.7 release asset (not GitHub auto-generated source snapshot), metadata downloads/mbedtls-release.json, tar.bz2 SHA256 A7E8BCBEC0E6F761B4AF24F25677626B35F762F68EEF79C08677A363212D11F6 verified against release API digest. Pristine extracted source ../ps4tools/mbedtls-3.6.7 retained. build-mbedtls.ps1 reuses explicit OpenOrbis target toolchain, pins Python interpreter to avoid host alias discovery, builds all118 upstream steps with programs/tests disabled, includes PS4 user config and actual entropy adapter. Entire mbedtls/x509/crypto archives strict-link --whole-archive with target libc/kernel/SceNet, zero unresolved, native mbedtls.elf1.16MB. Earlier configure sessions57710/27227 canceled explicitly; source compile attempt38809 failed missing FreeBSD sys/sysctl.h; corrected PS4-specific entropy configuration rebuilt successfully.

Entropy audit: OpenOrbis libc getentropy.lo calls getrandom.lo; actual getrandom implementation unconditionally sets errno78 and returns-1. Do not use that declaration as evidence of randomness. mbedtls_config_ps4.h selects explicit hardware entropy callback; mbedtls_entropy_ps4.c reads native /dev/urandom without stdio buffering, requires complete reads/close and returns MBEDTLS_ERR_ENTROPY_SOURCE_FAILED on failure. Device availability and quality are NOTruntime verified, no weak/deterministic fallback exists. TLS is NOTyet connected to curl/engine; current HTTPS creation continues to fail explicitly. Trust bundle/provisioning, certificate/hostname/rejection fixtures and native RNG/TLS execution remain required. Engine link success and full-port incompleteness unchanged.

2026-10-26 TLS integration continuation: added build-curl-tls.ps1, separate native TLS curl build directory, explicit Mbed TLS3.6.7 include/archive paths and matching PS4 user configuration. Initial configure failed on a generated Windows path escape; corrected path generation. Native TLS primitive fixture tls_probe.cpp strict-links/converts successfully; SHA256 known-answer check plus actual entropy/CTR_DRBG initialization/output checks (nonzero/distinct are only simple failure checks, not an entropy quality claim). build-platform -CheckTLS -Package validates diagnostic PKG in tls_package.log. Run20261026-112232-168 failed before guest with Windows paging-file-too-small assertion; no entropy/DRBG/nativeTLS pass. run-emulator.ps1 now recognizes both insufficient-resources and paging-file-too-small messages as host resource failure, and records independent TLS/HTTP/engine/legacyPhonon markers. No paging changes or user process termination performed. curl TLS configure/build remains a tracked live operation, not an achieved HTTPS feature; engine continues using proven HTTP-only archive until verification.

2026-10-26 native curl+TLS build result: tracked session48362 completed exit0. curl-tls-native/configure.log reports MbedTLS3.6.7, enabled SSL backend mbedTLS; build.log completes196/196. Entire real curl archive strict-links with actual native Mbed TLS/x509/crypto plus libc/kernel/SceNet, link.log empty, source_http.sprx converted. Separate curl-tls-native preserves engine's existing HTTP-only library and behavior. Matching MBEDTLS_USER_CONFIG_FILE was supplied through an explicit platform header. Reproducible script now generates that header in its build directory with normalized local paths instead of embedding a machine path in target code. No native handshake/trust/entropy execution is proven; engine HTTPS remains intentionally unavailable until CA provisioning and actual certificate rejection/success fixtures are implemented. TLS/HTTP module link evidence is progress, not full engine startup completion.

2026-10-26 native TLS certificate evidence: generate-tls-fixtures.py creates disposable local CA, valid/wrong-host/expired/untrusted leaves and a generated header using cryptography; private keys stay in build fixtures, not production assets. tls_probe.cpp calls real Mbed TLS parse/verify with localhost and checks expected flags. All native fixture sources strict-link/convert, CheckTLS PKG validates. Actual shadPS4 run20261026-112803-864: case0 result0 flags0; case1 -9984 flags4 (name mismatch); case2 -9984 flags1 (expired); case3 -9984 flags8 (untrusted); certificate integration result0. SHA256 check also reached/passed before DRBG. Then actual /dev/urandom readv was explicitly STUBBED by emulator and DRBG seed failed-0x34; guest exit26. Overall native TLS success is FALSE, but certificate validation is positively verified. Do not hide failure or infer working handshake. tls_report.json updated to retain separate certificate evidence.

The attempted optional host Mbed TLS build (session96850) terminated1: upstream detects MSVC simulation and sends /W3 /utf-8 /WX to clang GNU driver. No host TLS test success is claimed; native certificate execution above supplies stronger scoped certificate evidence. Official shadPS4 random API source was inspected: sceRandomGetRandomNumber currently loops over std::rand(), so switching the TLS entropy callback to that emulator API would not establish cryptographic entropy and was not done. Source: https://github.com/shadps4-emu/shadPS4/blob/main/src/core/libraries/random/random.cpp. Native console randomness and emulator entropy remain unresolved; no weak fallback added.

2026-10-26 REAL ENGINE MODULE LOAD/FUNCTIONAL FACTORY PASS: build-platform -CheckEngine -Package rebuilt tier0, strict-linked/converted engine and validated diagnostic PKG (engine_factory_current_package.log). Actual shadPS4 run20261026-113031-429 loads /app0/bin/engine.sprx, logs Module started, actual CreateInterface returns VEngineClient014 nonnull/code0 and unknown interface NULL/code1; native engine factory integration result0 and guest exit0. Evidence engine_factory_current_runtime.log and archived run observations/module logs. This proves native engine static initialization/load/factory, not engine Connect/Init, full launcher/game/render/session startup. Fullport objective remains active and incomplete. Engine module still uses HTTP-only transport; TLS entropy/handshake unresolved.

2026-10-26 required engine startup dependency soundemittersystem: inspected CEngineAPI::Connect actual requirements (filesystem, material hardware/debug interfaces, studio render/datacache/mdlcache/VGUI/input/physics/sound emitter). Extended reviewed direct VPC library builder for original soundemittersystem.vpc2units soundemittersystembase.cpp and public/SoundParametersInternal.cpp, with owning export/include/protection flags only for that target. Both real original units compile. link-soundemittersystem.ps1 validates actual2unit inventory and strict-links all archive objects against existing native dependencies without undefined allowances; module converts1.5MB. CheckSoundEmitter builds/stages/registers the actual module and validates diagnostic PKG. Actual run20261026-113358-411 loads/starts soundemittersystem.sprx, factory returns VSoundEmitter003/code0 and rejects unknown/code1, logs native sound emitter factory integration result0 and guest exit0. This proves module load/factory only; filesystem Connect/Init, actual manifest/script parsing, engine audio event playback and full engine startup remain outstanding. No fake service or renderer added. Existing PC/PS3/Xbox source files unchanged by this dependency build.

2026-10-26 sound emitter/filesystem lifecycle fixture: soundemitter_probe.cpp uses actual filesystem_stdio dynamic factory and actual VSoundEmitter003 interface. Connects/initializes filesystem, adds isolated /app0/soundemitter_fixture GAME path, connects/initializes emitter using the real KeyValues manifest/script reader, checks exactly one named registry entry and invokes normal shutdown/disconnect. Fixture has no audio playback claim and no fake filesystem/emitter. Native fixture compiles, entire emitter strict link/conversion passes. CheckSoundEmitter now builds/stages real filesystem module and isolated scripts/game_sounds_manifest.txt plus ps4_fixture_sounds.txt. Initial PKG build failed because nested GP4 directories absent; build-platform now registers fixture/scripts directories and de-duplicates package file entries. Existing generated GP4 repaired/rebuilt/validated (soundemitter_manifest_repackage.log).

Native runtime attempt20261026-113753-049 passed emitter factory, loaded/started filesystem_stdio.sprx, then did not reach a reported test exit before20s bounded stop; manifest/Connect/Init success NOT proven. Added explicit flushed phase markers to narrow exact stalled boundary; rebuilt/relinked/staged real emitter diagnostic. Follow-up20261026-113906-924 failed host memory allocation before guest, so no new phase evidence. Staged module newer than last validated package until package refresh; prior validated package evidence retained separately. soundemitter_manifest_runtime.log and archived runs contain scoped failures. Full engine Connect/Init/game still incomplete; no success substitution.

2026-10-26 sound manifest hang narrowed with native evidence: retry20261026-114058-418 confirms actual filesystem Connect and Init return successfully before AddSearchPath stalls. Added PS4_FILESYSTEM_TRACE-gated phase diagnostics to original basefilesystem.cpp (async drain, symbol registration, pack scan) and basefilesystemasync.cpp (mutex/pool). build-filesystem.ps1 now offers explicit -TraceSearchPaths; ordinary builds omit diagnostics. Real16-source filesystem rebuild/strictlink/convert passes, staged traced module. Actual run20261026-114447-712 logs waiting for async jobs, acquiring mutex, then executing pool jobs=0; no return/registry/packscan marker, bounded guest timeout. Thus mutex is acquired, and ExecuteToPriority/SuspendExecution is next concrete blocking boundary, not filesystem interface acquisition or init. vstdlib/jobthread.cpp currently suspends worker threads even for an empty job count; zero count alone is not grounds to bypass synchronization. No successful manifest parsing claimed and no no-op wait supplied. Trace run logs and report scoped evidence retained; full game objective active.

2026-10-26 worker suspension narrowed: PS4_JOBPOOL_TRACE-gated original vstdlib/jobthread.cpp markers plus build-vstdlib -TraceJobPool. All9 vstdlib units and16 filesystem units compile/strictlink; trace archive statically incorporated into filesystem module. Attempt20261026-114809-027 failed host resources; actual retry20261026-114824-331 logs SuspendExecution mutex threads1, sends worker0, awaits worker0 and times out. It never reports reply/IsSuspended confirmation. No empty-queue shortcut introduced.

PS4 event wait semantics change (tier0/threadtools.cpp, scoped_PS4): Wait(0) now polls event predicate without entering native timed wait; finite waits keep a single deadline across spurious wakes; infinite waits use pthread_cond_wait; native errors return instead of looping indefinitely; auto-reset consumes predicate only on success. Manual-reset Set broadcasts all waiters, other platforms keep original code. All43 native core sources compile/strictlink/convert in events_ps4_build.log. Real manifest retry20261026-115033-537 with rebuilt core STILL waits worker0 reply and times out15s. Therefore this patch is NOT a proven fix for filesystem startup, and its full event regressions remain pending. Next boundary is worker-side receipt/dispatch of control events and wait primitives; retain no full initialization/game success claim. Diagnostic staged artifacts are newer than the last validated manifest PKG until next package refresh.

2026-10-26 control-event investigation: native worker trace run20261026-115240-060 shows worker0 shared-queue timed wait returns false repeatedly, but no control dispatch marker despite main thread sending TPM_SUSPEND. Thus worker is alive and timed wait does return; do not claim a permanently blocked condition wait. Added gated control-event address/set/PeekCall diagnostics on worker and sender sides; vstdlib9 and filesystem16 source rebuild/strictlinks pass. Attempts20261026-115613-601 and115630-815 fail host resource allocation before guest, so new address comparison remains unobserved. CWorkerThread event is intended manual-reset, GetCallHandle returns m_EventSend and PeekCall uses Check->Wait(0); continue checking actual event state/ownership rather than assuming receipt.

Target ABI size audit compiled actual threadtools.h twice (default and -DNDEBUG), actual ELF symbol sizes in build/thread_abi_sizes.log: CThread0x158, CWorkerThread0x230, CThreadEvent0x68, CThreadMutex0x38 match in both objects. This rules out that specific release/default size mismatch only, not all compiler-definition/offset/ABI possibilities. No new functional fix or manifest success claimed. Existing PS4 event wait patch remains compiled but full regressions pending; full objective active.

2026-10-26 native control event evidence run20261026-115811-109: main sends worker0 event0x20042c5b8, CallWorker(timeout0) returns-2 (timeout) while worker IsAlive1. Worker sees SAME event pointer, Wait(0) returns1 immediately followed by PeekCall0, then subsequent polls0. This positively narrows to signal persistence/manual-reset state or an intervening reset, not different event addresses or a dead worker. Added optional -TraceEvents to build-core and gated PS4_EVENT_TRACE successful poll mode/object logs; all43 core units strictlink/convert with trace. Actual follow-up attempts115947-469 and120015-654 fail host resources before guest; manual mode marker not observed yet. Do not infer m_bManualReset value from the paired reads alone. Existing default/release size audit remains scoped. No control-event workaround, skipped drain or manifest success supplied. Full goal active; native factory passes remain valid independently.

2026-10-26 isolated native control regression fixture: soundemitter_probe now first checks real tier0 manual-reset persistence across Wait(0)/Check/repeated polling, Reset behavior, auto-reset single consumption, finite unsignaled timeout and real two-thread manual request/reply. Uses actual CreateSimpleThread ABI uintp result, bounded waits, static exchange lifetime for failed join and releases joined native handle. Compiles/strict-links/converts successfully. New attempts20261026-120529-219,120559-313,120655-251 fail host memory before guest, so no isolated event pass is claimed. No live emulator process remains. Last observed native event loss115811-109 remains authoritative. Production code still contains only scoped PS4 event semantics changes and opt-in trace markers; original platform branches preserved. Full engine startup and event regression success remain unproven.

2026-10-26 independent engine dependency progress while emulator host allocation fails: extended reviewed direct VPC builder for datacache/datacache.vpc10original C++ units (cache, mdlcache, mdlcombine, vtfcombine, resourceaccesscontrol, precachesystem, studio, virtualmodel, studiobyteswap, datalinker). Owning MDLCACHE_DLL_EXPORT from VPC retained, original source files unmodified. All10 compile/archive after export flag correction. New link-datacache.ps1 validates matching source/results inventory and strict-links every datacache archive member with actual existing support dependencies; zero undefined, link_report.json module_linked true, module converts to datacache.sprx. Session48059 completed0. No native factory/Connect/Init/model parsing/render success claimed. This advances actual CEngineAPI required cache interfaces without bypassing pending filesystem/event work. Control event fixture attempt20261026-121532-416 again failed host allocation before guest; event/manifest tests remain unverified. Full engine/game initialization remains incomplete, goal active.

2026-10-26 datacache native factory fixture prepared: build-platform -CheckDataCache rebuilds reviewed10unit original source group, strictlinks/converts actual datacache.sprx, stages it and registers it in validated diagnostic PKG. platform_smoke checks actual VDataCache003 and MDLCache004 pointers/code0 and unknown interface NULL/code1. Package validation passed datacache_package.log, session80887 terminal0. Actual attempt20261026-122153-095 failed host backing allocation before guest; no factory pass or init claimed. run-emulator records datacache factory marker separately. Original CMDLCache Connect examined: it consumes material callbacks and physics-surface interface; model/cache initialization still requires actual shared filesystem/material/physics/studio-render lifecycle. Full goal active; pending control event diagnosis unchanged.

2026-10-26 studio renderer dependency: reviewed original studiorender.vpc12unit C++ group added to build-support-libraries, with original STUDIORENDER_EXPORTS/PROTECTED_THINGS_ENABLE flags and own include directory. All12 actual sources compile/archive without source replacements. link-studiorender.ps1 checks matching inventory/results, strictlinks entire original archive with actual native support libraries (zero undefined), converts studiorender.sprx3.64MB. Original CStudioRenderContext::Connect/Init inspected: explicitly requires material system, hardware config and IStudioDataCache; native GPU backend still absent, so no render/Connect/Init success claim. CheckStudioRender staging/factory fixture added for VStudioRender026 and unknown-interface rejection, alongside CheckDataCache. Combined diagnostic package is currently tracked build session95261; not yet runtime-proven. Full engine/game goal unchanged.

2026-10-26 studio/datacache fixture final result: tracked combined build session95261 completed0, actual12studio/10datacache rebuilds strictlinked/converted, both staged and PKG hash/signature validation passed studio_datacache_package.log. Actual attempt20261026-122923-151 failed host backing allocation before guest. No VStudioRender026/VDataCache003/MDLCache004 runtime pass inferred. Module interface-load fixtures ready; engine Connect/Init/GPU rendering and control-event repair remain outstanding. Independent factory result markers added to emulator observations. Full objective active, not complete.

2026-10-26 VGUI startup dependency audit: reviewed vgui2/src/vgui_dll.vpc23direct sources, PS4 selects19 (shared console/POSIX InputWin32 explicitly included; desktop HTML/Surface/System and OSX input excluded). Builder now records actual selections, own includes and original DONT_PROTECT_FILEIO_FUNCTIONS flag. Initial17/19pass; Scheme.cpp fails native font type selection and system_posix.cpp fails Linux statfs64. Added explicit_PS4 statvfs branch using available-user blocks with double operands before multiplication, failure0 per existing interface; PC code preserved. Rebuild31995 terminal1 reports18/19success, only Scheme.cpp font dependency. statvfs runtime not claimed. No VGUI archive/module success produced.

Font investigation: real Linux backend exists vgui2/vgui_surfacelib/linuxfont.cpp and depends FreeType plus desktop fontconfig; cannot alias Linux to PS4. Trial opaque CPS4Font declaration insufficient because CBitmapFont inherits font_t; trial26451 fails incomplete-base and has been removed. Actual PS4 font class/native font discovery/rasterization and surface library remain implementation work; no empty font backend added. Full goal remains active. Previous engine module load/factory passes retained; complete engine startup/UI/render still unproven.

2026-10-26 FreeType dependency for real PS4 fonts: official freetype/freetype mirror tag VER-2-15-0 downloaded under ../ps4tools/downloads/freetype-2.15.0-source.zip, SHA256603A6A7A87FF68751256D434851E5DDD3C4F3B4F9DAB8736A560D40C2AFB8AEC recorded and enforced by build-freetype.ps1. Extracted pristine source ../ps4tools/freetype-source/freetype-VER-2-15-0, upstream licenses retained. All44 native CMake build steps pass. Entire libfreetype.a strictlinked --whole-archive against real OpenOrbis libc/kernel with zero undefined (freetype.elf1.0MB); no allowed unresolved/fake rasterizer. Optional Zlib/BZip2/PNG/HarfBuzz/Brotli/HVF disabled explicitly in this configuration: TrueType/OpenType rasterization dependency milestone only, no claim to those optional formats/shaping features. Actual glyph raster/metrics fixture, CPS4Font class, font asset discovery/ownership, VGUI surface library and render texture integration still required. VGUI remains18/19 compilation, not linked. Source release verified via official https://freetype.org and official mirror; no Linux platform alias or fontconfig desktop dependency added. Full port active and incomplete.

2026-10-26 native PS4 font implementation: complete CPS4Font declaration common/vgui_surfacelib/ps4font.h and real FreeType implementation vgui2/vgui_surfacelib/ps4font.cpp added under_PS4. Owns copied font-memory bytes plus FT face/library; destructor/recreation releases face before bytes/library. Explicit supplied asset paths supported; unresolved family names fail instead of aliasing host fontconfig. Unicode charmap/pixel sizing, metrics/ABC widths, kerning, mono/grayscale RGBA rasterization, synthesized bold/italic and original shadow/outline/blur/scanline/rotary effects implemented. Input dimension/font-data/effect bounds and mutex protect mutable face. Bitmap-font inheritance sees complete native type through_PS4 branch in vguifont.h; previous PC/PS3/OSX/Linux paths unchanged.

build-ps4font.ps1 compiles actual backend and original FontEffects.cpp then strictlinks whole font archive against real native FreeType/tier1/mathlib/tier0/libc/libc++, zero undefined. Initial header-order failure selected old bundled FreeType ftconfig; fixed by prioritizing pinned actual dependency include. All2units/strictlinkpass. VGUI build90588 terminal0 now records19/19originalselected units/archive; this is NOTa linked VGUI module nor font glyph runtime proof. Surface font-data callback family-name mapping, VGUI surface library registration/native link, font assets/metrics/raster/kerning/bounds/ownership regression fixtures and GPU upload remain required. Flags/read/render behavior needs actual verification; no font/runtime UI/fullgame success claimed. Objective active.

2026-10-26 VGUI complete native module strictlink: original vgui_surfacelib.vpc6sharedunits selected explicitly (desktop font backends excluded) allcompile. PS4-specific font data callback declared/stored in CFontManager, initializedNULL and checked before callback use; CreateOrFindWin32Font routes supplied bytes through actual CPS4Font::CreateFromMemory; direct asset path fallback retained. Existing Linux callback and all other platform paths preserved. Actual ps4font backend/library built separately and linked with real FreeType. link-vgui2.ps1 validates19unit VGUI inventory and strictlinks all original VGUI objects against actual surface/font/FreeType/control/tier dependencies; zero undefined, vgui2.sprx1.795MBconverted. Header-dependent original19VGUIunits rebuilt after callback change (session46382 terminal0), final strictlink/conversionpass. No actual factory/Connect/Init/UI draw/glyph raster runtime pass claimed. Surface family-to-asset callback provisioning and native material surface/GPU rendering still required. Fullportgoalactive.

2026-10-26 VGUI factory diagnostic added: build-platform -CheckVGUI builds native font backend, original6surface+19VGUIsources and strictlinks actualvgui2.sprx; stages module and registers package entry. platform_smoke checks VGUI_ivgui008, VGUI_Panel009, VGUI_Input005 nonnull/code0 plus unknownNULL/code1, without claiming Connect/Init/UI rendering. run-emulator records independentVGUI factory marker. Tracked build session56331 remains live at original VGUI source rebuild; final package validation/runtime not yet observed. Font asset provider located in vguimatsurface/MatSystemSurface.cpp, SetFontDataHelper and provider currentlyLINUX-only; PS4 provider integration still pending, do not claim family-name font resolution operational. FONTS_PS4.md opening status updated to distinguish completed compile/link work from unverified raster/UI/GPU behavior.

2026-10-26 VGUI diagnostic build finalized: resumed original live session56331 (no duplicate restart); it completed0. Actual native core/font/surface/VGUI rebuild, strict module link/conversion and diagnostic PKG hash/signature validation pass in vgui2_package.log. Actual attempt20261026-165212-259 failed host backing allocation before guest. No VGUI interface/Connect/Init/UI rendering pass claimed. Current font provider audit confirms MatSystemSurface AddCustomFontFile Linux branch performs FreeType name lookup and owns detached source bytes; PS4 requires its own checked provider/registration/lifetime path, not changing LINUX globally. Full objective stillactive.

2026-10-26 native surface font provider: MatSystemSurface_PS4 AddCustomFontFile branch reads supplied GAME font bytes, enforces32MiB source cap, decodes existing Valve font format, uses real local FreeType face/library to read PostScript/family name then releases face/library. Copies name before release; absentnamesfail. Retains detached source bytes in PS4 font registry; duplicate name replaces/frees old source safely because CPS4Font owns its own copy. Registers PS4 FontDataHelper callback and releases source registry/clears callback on Shutdown; Linux and all other platform branches preserved, no fontconfig_PS4 dependency. Header's registry/helper declarations enabled explicitly_PS4.

Original vguimatsurface.vpc7selectedsources added to reviewed builder with owning compiler flags and actual pinnedFreeType include priority. Native build79845terminal1:6/7sources compile including actualMatSystemSurface.cpp/provider; Cursor.cpp explicitly fails its unsupported-platform branch. No surface archive/linkedmodule/UIorfont-runtimeclaim. Final nullnameguard added after compilation and still requires owning source rebuild. Cursor implementation, native GPU/materialsurface integration, realfontasset/rasterfixtures, eventfix and wholeportstartup remain required. Full goal active.

2026-10-26 font native regression fixture: porting/ps4/font_probe.cpp exercises actual CPS4Font memory-copy ownership (zeroes/frees original source), native face metrics and ABCadvance, real A raster pixels, blankspace alpha, 16byte output canaries and invalidfont recreation/cleanup. build-ps4font now compiles that actual fixture and includes its exported function in strict native font ELF; compile/wholefont strictlinkpasses after correcting global FONTFLAG enum namespace. Requires explicit /app0/font_fixture.ttf provided by diagnostic staging; no proprietary font downloaded or success asserted without asset/runtime. No glyph/runtimepass yet. Cursor audit confirms current VGUI path uses inputstack cursor handles; PS4 still needs actual rendered cursor/backend instead of empty platform branch. Original7surface inventory remains6pass/1cursorfailure. Fullgoalactive.

2026-10-26 native font runtime staging: build-ps4font now converts its strict linked actual backend+fixture into source_font_probe.sprx. build-platform -CheckFont requires explicit existing -FontFixturePath, stages a private copy as font_fixture.ttf and registers module/file in PKG. Fixture invoked before platform checks; emulator records independent raster marker. Current diagnostic uses existing C:/Windows/Fonts/arial.ttf for local test only, no font redistribution/release claim. Tracked build46558 is live rebuilding native core/fixture/package; no package validation or runtime outcome inferred yet. Fullportactive.

2026-10-26 NATIVE FONT RASTER PASS: tracked build46558 completed0, actual font/core/module conversion and CheckFont PKG validation succeeded font_package.log. Actual shadPS4 run20261026-170141-931 loads/starts source_font_probe.sprx, opens supplied /app0/font_fixture.ttf, reports native font ownership/metrics/raster integration result0 and guest exit0. Fixture verifies copied face data survives original source zero/free, positive metrics/ABC advance, real A ink, blankspace noalpha, output canaries and invalidfont recreation returnsfalse/invalid. Uses existing local Arial asset only for private diagnostic. This is real FreeType-backed CPU raster/ownership evidence, not a GPU glyph texture/presentation/UI rendering pass, nor all styles/kerning/languages/shaping. Fullsurface cursor/GPU integration, event repair and engine/game startup remain pending. Fullportgoalactive.

2026-10-26 event diagnostic follow-up: font_probe now reports actual protected manual-reset constructor modes and native event/sync sizes, rejects incorrect constructor modes before polling, then verifies manual persistence/reset and auto-reset consumption. Actual backend/fixture compilation, strict link and SPRX conversion completed successfully. Correct new build/ps4font/source_font_probe.sprx staged to build/bin. Native attempt20261027-000430-112 failed shadPS4 host backing allocation (paging file too small) before guest; no constructor/event regression result exists. Earlier attempt000401-303 also failed before guest and had stale staging due a corrected copy path. Existing font-only native pass remains scoped to earlier fixture. Filesystem job suspension hang remains unresolved; full engine/game startup incomplete. Goal remains active; emulator resource failures do not block independent engine implementation work.

2026-10-26 worker protocol isolation: inspected actual tier0 ELF instructions (manual flag at0x60, signal at0x5c, constructor writes supplied mode, successful polls clear only automatic events), and matching SHA256197ABEDB6B3BFFEF883C59E5350CB463B2395832D3EF93C72FA1B04D70AADD3B for generated/staged tier0 SPRX. No stale-tier0 explanation established. Expanded font native fixture with actual CWorkerThread subclass executing the real filesystem control sequence: CallWorker(timeout0), bounded call-event wait, PeekCall command validation, repeated manual poll/peek, Reply37, WaitForReply and bounded Join. Static storage survives failed join. Actual fixture/backend compile, strict link and conversion passed font_worker_probe_build.log; new SPRX staged correctly. Attempt20261027-000748-192 failed host paging allocation before guest, so no worker-protocol result asserted. This fixture distinguishes standalone events from actual worker construction/protocol without changing production logic or bypassing filesystem suspension. Engine startup and graphics remain incomplete; full objective active.

2026-10-26 native VGUI material surface progress: added explicit_PS4 software cursor state/selection, standard pointer/ibeam/wait/crosshair/up/resize/prohibited/hand line geometry, visible flag propagation to actual input system and root PaintTraverseEx draw after popup traversal/stencil disable. Cursor drawing uses actual ISurface DrawLine and native input coordinates with root paint-state push/pop; no desktop cursor handles or empty console branch. Unsupported custom handles report warning and hide; custom CUR/ANI loading remains unsupported. All7 original vguimatsurface units now compile/archive (surface_cursor_build.log), including rebuilt font provider/nullnameguard. New link-vguimatsurface.ps1 verifies inventory/results and strict-links all owning objects with actual existing support/FreeType/DMX dependencies; zero undefined, conversion produces actual vguimatsurface.sprx. No embedded vgui2 archive required; interfaces remain supplied through existing lifecycle. Native cursor draw/appearance, root coordinate/depth behavior and surface Connect/Init remain runtime-unverified; GPU backend still required. Not a UI/gameplay pass. Earlier worker diagnostic remains pending emulator memory availability. Full PS4 objective active and incomplete.

2026-10-26 NATIVE SURFACE FACTORY PASS: new build-platform -CheckSurface selects actual7surface sources plus real font/surfacelib, strict-links/converts/stages vguimatsurface.sprx and includes it in diagnostic GP4/PKG. Package hashes/signatures validated (surface_factory_package.log, session50979 exit0). Native run20261027-001551-262 loads/starts actual surface module, VGUI_Surface031 and SchemeSurface001 return nonnull/code0, unknown interface returnsNULL/code1, guestexit0. Observations and runtime_report.json record scoped factory proof only; no surface Connect/Init/cursor/GPU drawing or game-startup claim. Package builder insertion initially caused an unnecessary second dependency rebuild within packaging; duplicate removed, final script parse/branch audit passes. Full objective active.

2026-10-26 native event root cause and fix: run20261027-001654-737 actually executes font/event fixture and reports manual=false for CThreadEvent(true), guest40/result14. Official shadPS4 v.0.20.0 mutex.cpp downloaded to tools/reference confirms posix_pthread_mutexattr_init writes an allocated pointer through attribute argument, whereas bundled OpenOrbis pthread_mutexattr_t is only4bytes. Tier0 constructor disassembly has4byte local attribute adjacent saved boolean, explaining overwrite. PS4-scoped union storage reserves8bytes for local event attr; CThreadMutex member union also reserves full native handle and prevents derived tail-padding reuse. Otherplatform typedef/storage unchanged. Full tier0+font/fixture rebuild strictlinks/converts (font_worker_attrfix_build.log). First run002011-389 hostallocationfailure; retry20261027-002028-696 guestexit0. Consult font_worker_attrfix_retry.log for actual constructor/manual/worker regression markers. Full filesystem load/engine startup still requires rerun; not claimed from isolated event fix. Official source: https://github.com/shadps4-emu/shadPS4/blob/v.0.20.0/src/core/libraries/kernel/threads/mutex.cpp . Fullgoalactive.

Verified002028-696 markers: constructor manual=1 automatic=0, sizeof event/sync104/104; manual regression initial0 first1 second1 third1; actual CWorkerThread protocol sent-2(expectedzero-timeout) reply37 joined1 observed0; native font ownership/metrics/raster result0. This proves scoped constructor/manual/auto event and actual worker communication repair in emulator. Filesystem manifest rerun remains next required integration gate.

2026-10-26 filesystem integration after attr repair: actual002234-679 now receives worker suspend request/reply and passes AddSearchPath; previous job-pool hang is resolved in this integration. Next failure is missing manifest because FindFileInSearchPaths applies old console DVD-only pack filter. PS4-specific !IsPS4 policy retains existing platforms and allows normal mounted loose/pack iteration. Actual002535-598 opens manifest but count0. Actual byte fixture002646-387 reports filesystem Size1 despite Read77 and real77byte text. Pinned emulator file_system.h confirms120byte native stat, sizeoffset72; SDK mode_t is4bytes vs native2, shifting fields. Added filesystem/ps4_stat.h explicit native metadata conversion via sceKernelStat, with compile-time size/offset checks, error propagation and field-by-field translation. FS path stats, open-file size acquisition and POSIX find helpers now use conversion only_PS4. Initial002920-722 still used stale POSIX macro due a duplicate include replacement; corrected the selection, preserving Linux includes. Rebuild/runtime tracked20764, no corrected stat/manifest success claimed yet. Fullgame/GPU init still incomplete.

2026-10-26 metadata repair runtime evidence: actual003148-664 now reports manifest Size77/Read77 after corrected metadata adapter, but emitter has0sounds. Actual003243-152 differentiates direct and filesystem parsing: both parse successfully, direct child name precache_file, cross-module child name manifest with same value. This proves independently static-linked KeyValues symbol dictionaries reinterpret symbol IDs across modules. Added real vstdlib.so shared import view with original vstdlib objects/startup and strict dependencies; filesystem and sound emitter now import it instead of embedding libvstdlib archive, filesystem duplicate cvar.o removed. Native loader diagnostics preload actual vstdlib before dependent modules; CheckSoundEmitter/CheckFileSystem build/package dependencies include vstdlib. Reviewed9vstdlib/16filesystem sources and soundemitter strictlinks/conversion succeeded in shared_build logs (tracked41394 terminal0). Full diagnostic rebuild/package/runtime tracked37804; no cross-module manifest pass yet. Other engine modules still require shared-vstdlib migration; do not infer global singleton correctness from isolated links. Full objective active.

2026-10-26 NATIVE FILESYSTEM/SOUND MANIFEST INTEGRATION PASS: actual run20261027-003942-374 after full CheckSoundEmitter shared-dependency rebuild/package (37804 terminal0, emitter_shared_package.log validates all PKG hashes/signatures). Real tier0 event regression elapsed0.020441/manual persistence/auto consumption/two-thread exchange passed. Actual filesystem Connect/Init/AddSearchPath now completes; native metadata adapter yields Size77/Read77. Direct and cross-module KeyValues parsing both report child precache_file and value scripts/ps4_fixture_sounds.txt. Actual emitter Connect/Init loads scripts/ps4_fixture_sounds.txt, resolves PS4Fixture.Test index0/count1/result0, emitter/filesystem shutdown completes, guestexit0. observations.json sound_emitter_manifest_passed true; scoped runtime_report.json saved. This validates real event repair, loose mounted-path policy, stat-size conversion and shared vstdlib symbol dictionary across owning modules; not actual sound playback, full save/config persistence, engine startup or rendering. Other native module builders still embed static vstdlib and must migrate before fullengine initialization. Fullobjective remainsactive.

2026-10-26 shared process-service migration extended: all remaining native PS4 builders/linkers now import vstdlib.so instead of embedding libvstdlib_ps4.a; duplicate cvar.o injection removed from device module. Migration covers engine/materials/datacache/studio/VGUI/surface/physics/devices/FFT/VTF probes; filesystem/emitter already migrated. build-platform automatically builds/stages/packages vstdlib for affected diagnostics and platform_smoke preloads tier0/vstdlib before consumers. Actual seven strict module relinks/conversions passed in tracked86868 terminal0, including full engine and physics (link-*.shared.log). New reproducible audit-shared-services.ps1 inspects actual DT_NEEDED and defined symbols, records ELF SHA256;9modules pass shared_vstdlib_needed and no private KeyValuesSystem definition. This is import-ownership evidence only, not full engine initialization. Combined engine/material/surface/VGUI/cache/studio/emitter package/runtime tracked32043 still live. Full objective active.

2026-10-26 localization dependency: reviewed original localize.vpc3unit source group added to build-support-libraries (localize.cpp, registry.cpp, UnicodeFileHelpers.cpp). Initial2/3pass exposed console branch calling Xbox-only XBX_GetLanguageString. Added scoped_PS4 native PS4_GetLanguageString selection with existing -language override, OS error retains preloaded English fallback; original otherplatform branch retained. All3units compile/archive. New link-localize validates exact selected inventory and strictlinks whole owning archive against real native tier1/tier2/tier3/math/bitmap/VTF/sharedvstdlib/tier0, zero undefined, converts actual localize.sprx1.37MB (83529 terminal0). Native Unicode table/UTF8/missing/removal fixture prepared and build-platform -CheckLocalize staging/package/loader outcome marker added; fixture link tracked26197, runtime not yet claimed. Combined previously-started32043 build still live and has advanced through originalVGUI/studio/cache groups; do not restart or infer runtime pass. Full engine objective active.

2026-10-26 combined shared-vstdlib diagnostic result: tracked32043 is now terminal. Full selected original engine/material/surface/VGUI/studio/cache/sound/filesystem module stages and package hash/signature validation passed shared_modules_package.log. Actual shadPS4 attempts20261027-010605-592 and010642-812 both fail host backing allocation (paging file too small) before guest startup; no combined module execution pass. Do not restart original32043 (terminal), and do not infer failure of module logic from allocation failure. Localization fixture compile/strictlink/conversion tracked26197 completed0; execution pending. Build-platform combined Surface+VGUI now avoids duplicate font/surfacelib build; script parser passed, changed combined branch still needs a future run. Fullengine Connect/Init requires actual material hardware configuration from unfinished graphics backend; no bypass added. Goal remainsactive.

2026-10-27 localization runtime follow-up: prior56983 handle is missing; authoritative localize_package.log confirms successful PKG hash/signature validation, and native011028-881 actually loads localize.sprx then reports unicode0/missing1/removed1, guest46. Scope: table operations execute but Unicode conversion fails. Original _V_UnicodeToUTF8 uses POSIX wcstombs dependent on C locale. Added scoped_PS4 path using existing Valve Q_UTF32ToUTF8 with compile-time32bit wchar check, preserving Windows/otherPOSIX routes. Actual full45tier1 source rebuild/archive and localization fixture strictlink/conversion passed23393 build stages; updated SPRX staged. Fixture now prints separate wide/UTF8 assertions and byte sequence. Actual163305-277 and163334-540 both fail host paging allocation beforeguest, so corrected Unicode runtime remains unverified. Current PKG predatesfix; next CheckLocalize -Package must regenerate it before distribution. Combined module execution still pending; fullengine/GPU startup not achieved. Goalactive.

2026-10-27 GPU memory foundation: added public/ps4/ps4_gpu_memory.h and tier0/ps4/ps4_gpu_memory.cpp over actual sceKernelAllocateDirectMemory/MapDirectMemory/Munmap/ReleaseDirectMemory. Explicit noncopyable ownership, checked power-of-two16KiBminimum alignment/size overflow/capacity, CPU+GPU read/write access, Onion/Garlic selection, unmap-before-free and retained cleanup state for failed release/rollback. Caller must quiesce GPU/display before release; no fence/render success implied. Actual native source compiles gpu_memory_native.o (SDK services, no fake syscalls); build-core registers real new source and full core link tracked21142. Host regression compiles production source against explicitly mocked kernel boundary and passes validation/no-native-call-on-invalid-input, rounding, busy allocation, unmap failure, release failure/retry, idempotent cleanup, allocation failure, map rollback failure/retry and cache-type selection (gpu_memory_host_test.log). No native GPU allocation/presentation/draw pass yet. Corrected localization runtime retried before this work and still fails host paging allocation before guest; no Unicode pass claimed. Fullobjective active.

2026-10-27 GPU allocation integration build result: full core21142 terminal0, new native GPU allocator compiles within core and strictlinks/converts tier0. Actual ELF exports PS4_AllocateGPUBuffer/PS4_ReleaseGPUBuffer. Added -CheckGPUMemory native fixture: real32769byte request rounds49152, checks16KiB mapping alignment, writes/reads first/last requested byte, frees and verifies idempotent cleanup. No GPU commands/fences/draw inferred. Combined -CheckGPUMemory -CheckLocalize -Package tracked81588 terminal1 only because native attempt163953-241 fails host paging allocation beforeguest; all builds, strictlinks/conversions and diagnostic PKG validation passed gpu_localize_package.log. PKG now includes corrected Unicode converter and real GPU allocation fixture; utf8_fix_report package_contains_fix updatedtrue. Host production allocator lifecycle regression passed. Native GPU allocation and Unicode fix runtime still unverified. Fullgraphics/shaders/engine/game start remains pending, goalactive.

## Splitscreen nativo de cuatro jugadores — 2026-10-27

- TERROR usa cuatro slots en engine, cliente/servidor y GameUI; guardas de
  contexto nativas activas. Root panels enumerados/creados por el mismo arreglo,
  comprobacion de limites y validacion antes de cambiar visibilidad.
- Se conservan cmd1/cmd2/cmd3/cmd4 originales de engine/cvar.cpp y sus colas
  por jugador; se preserva el origen de la orden para mantener filtros.
- ss_connect/ss_disconnect disponibles sin desarrollo en TERROR. Validacion de
  slots secundarios tanto en consola como en el receptor del servidor.
- ss_mimic, ss_teleport y ss_debug_draw_player mantienen FCVAR_CHEAT sin
  FCVAR_DEVELOPMENTONLY en TERROR, siguiendo la lista L4D2 aportada.
- ss_teleport extiende la seleccion a los otros tres jugadores y prefija tanto
  setpos como setang para no aplicar la orientacion al jugador equivocado.
- Ver porting/SPLITSCREEN.md. Referencia GitHub del usuario devolvio 404;
  no se afirma haber auditado su contenido remoto. Build/ejecucion de la
  adaptacion de comandos en verificacion; registros splitscreen_valve_commands*.
## Arranque cliente / enlace completo — 2026-10-27

- Reproducido salto desde ConVar_Register a OnPublishedFileUnsubscribed con
  gameeventmanager nulo. No se aplico un parche de nullptr a Workshop.
- Reenlazado client.dll con LinkIncremental=false. La prueba posterior no
  reprodujo 0xc0000005. Una captura de inicializacion registrada en console.log
  muestra CViewRender size=2640 y referencias white/translucent nulas, con
  direcciones coherentes con el constructor; cmd1/cmd2/cmd3/cmd4 imprimieron
  sus marcadores. No prueba una partida completa ni cuatro controles reales.
- Directory.Build.targets fuerza enlace completo para client_terror. Retirados
  mensajes temporales del constructor/Init. Build final x64 Debug PASS y DLL
  instalada en ../game y runtime; SHA256 coincide con el build.
- Prueba adicional de 240s: proceso vivo al limite, sin infraccion de acceso;
  cerrado solo el proceso creado por la prueba. Seguimiento de recursos lento
  (captura anterior en lectura de scripts de sonido). No se declara validada
  una partida ni la correccion de MTU en ejecucion.
- MTU: ruta loopback de TERROR permite el limite interno NET_MAX_PAYLOAD;
  la ruta UDP conserva MAX_ROUTABLE_PAYLOAD. Buffer de conexion ampliado
  para cuatro userinfo. Build engine PASS, instalacion completada.
- Registros: splitscreen_client_full_link*, splitscreen_clean_client_startup*,
  splitscreen_final_client_build.log y splitscreen_loopback_build.log.
## SendConnectPacket stack overflow — 2026-10-27

- Causa: el buffer local NET_MAX_PAYLOAD ocupaba 2,097,148 bytes en la pila.
  Sustituido por CUtlMemory<byte> y bf_write con capacidad explicita en TERROR;
  buffer original conservado para otras variantes. Agregada comprobacion de
  IsOverflowed antes del envio.
- Verificacion del objeto compilado: prologo SendConnectPacket `sub rsp,288h`
  (648 bytes), sin reserva de 2 MB ni __chkstk en la entrada de esa funcion.
  Ver porting/logs/splitscreen_connect_disassembly.txt.
- Engine x64 Debug compilado e instalado en game/bin/x64 y runtime/bin/x64.
  SHA256 del build y copia de juego identicos. Respaldo en
  porting/deployment_backup/connect-stack-overflow.
- Reconstruccion completa con sello de ABI sigue separada de esta correccion;
  no se considera resuelto el fallo intermitente de registro de Workshop.
## Splitscreen desactivado temporalmente — 2026-10-27

Peticion explicita del usuario tras fallo FindRecvProp con nombre nulo:
volver al comportamiento previo de un jugador sin borrar la integracion.
TERROR_ENABLE_SPLITSCREEN=0 por defecto. Restablece MAX_SPLITSCREEN_CLIENT_BITS=1,
MAX_SPLITSCREEN_PLAYERS=1 y SPLIT_SCREEN_STUBS del engine/cliente. Root panels
siguen MAX_SPLITSCREEN_PLAYERS cuando la opcion esta apagada. La alternativa
de cuatro slots queda conservada y requiere habilitacion explicita y rebuild.
No se oculta el fallo de RecvTable saltando campos de red nulos. Build conjunto
x64 Debug en curso, sin despliegue parcial; log splitscreen_disabled_build.log.
## Dependencias FFmpeg Win32 instaladas — 2026-10-27

Compiladas unicamente las dependencias FFmpeg x86, sin compilar el juego.
Instaladas avcodec/avformat/avutil/swresample/swscale.lib en
thirdparty/ffmpeg/Win32/lib. Verificadas mediante dumpbin: machine 14C (x86).
DLL x86 avcodec-63, avformat-63, avutil-61, swresample-7 y swscale-10
instaladas en ../game/bin y runtime/bin; PE machine verificado 0x14c.
El instalador MSVC de FFmpeg colocaba las import libs en Win32/bin;
build_ffmpeg_win32.sh ahora las copia tambien a Win32/lib al instalar.
Log de generacion: porting/logs/ffmpeg_win32_install_resume.log.
## chooseteam — 2026-10-27
- Causa: registro en cstrike/VGUI/counterstrikeviewport.cpp, ausente del proyecto Terror; cstrike15 viewport se excluye con TERROR.
- Registro movido al propietario compilado TerrorTeamMenu.cpp; chooseteam y alias CSGO teammenu abren ShowTerrorTeamMenu. Registro legacy protegido para evitar duplicados. Bind M existente conservado.
- Build Release x64 intentado con MSBuild normal, serial, endpoint aislado y entorno vcvars64. Bloqueado por C1902 (administrador de base de datos de programa incompatible), incluso en fuentes ajenas al cambio. No se instalo DLL ni se verifico en juego.
- Logs: chooseteam_console_serial.log, chooseteam_build_isolated.log, chooseteam_native.log.

## Tonemap controller — 2026-10-27

- c_env_tonemap_controller.cpp bajo TERROR consulta el handle de DT_TerrorPlayer, que oculta el de C_BasePlayer. Limpia tambien el minimo personalizado al perder controlador.
- VMF c8m1_apartment_d: exposicion survivor .25..9; no se alteraron mapas ni gamma global.
- Compilacion y enlace Release x64 completados con TerrorPdbSuffix=.tonemapfix. Despliegue inicial bloqueado por juego abierto; usuario cerro el juego y se copio client.dll a game/left4dead3/bin/x64 y runtime.
- SHA256 compilado/instalado: 13C48E0450600CC7A481E30C2F6F5348935AE50D07177267FDC978FB26E61F2F. Backup porting/client_before_tonemap_fix.dll.
- Nueva captura oscura era anterior a la instalacion. Resultado visual de esta correccion pendiente; no se afirma causa unica ni solucion visual confirmada.

## Viewport console access — 2026-10-27
- Comparada lista L4D2 aportada por usuario: showpanel/hidepanel y showinfo ya pertenecen a controles base; motd a CTerrorPlayer. No se portan cvars de motor/gameplay al viewport.
- TerrorViewport.cpp registra spec_menu/spec_gui/specgui (banners Terror, solo apertura en observador, respeta panel interactivo), spec_help, togglescores/hidescores (marcador fullscreen y cierre de modo voz) y hide_message_panel (message_box).
- Mantiene chooseteam/teammenu en TerrorTeamMenu.cpp. specmenu generico sigue excluido por el contrato Terror existente; spec_menu abre specgui.
- Build Release x64 exit0 con OutDir=build_viewport_commands/ y TerrorPdbSuffix=.viewportcommands. Log viewport_commands_isolated_build.log. La salida normal estaba bloqueada (LNK1104).
- DLL aislada carga VClient018 y GameUI011 con status 0. Comprobadas cadenas de los nueve comandos en DLL; no equivale a prueba funcional en juego.
- Copiada a runtime/left4dead3/bin/x64/client.dll. Instalacion en ../game/left4dead3/bin/x64/client.dll bloqueada porque otro proceso usa el archivo. Backups en porting/deployment_backup/viewport_commands/. No se cerro el juego. Pendiente instalar en playable y verificar UI.


## Character — local body, legs and viewmodel arms (2026-10-28)
- CharacterWetness now resolves its rendered entity to the owning Terror player before indexing moisture history or sampling water/rain/fire. Body and arms sharing a material also share player exposure. No fallback to an unrelated local player.
- Existing contamination proxies share the same bounded owner/moveparent traversal, including addon chains; cycles are deduplicated.
- Viewmodel draws use owner arm-height moisture (bands 4/5), suppress world waterline and world-skeleton data for camera-space arms. World body and first-person legs keep height-based contact.
- Inspected eight survivor arm MDLs: all already reference existing Character body VMTs with wetness/IT/BloodyHands. No VMT duplication.
- Scoped diff whitespace check passed. No native/HLSL compilation, game launch or visual validation. Rebuild client_terror and stdshader_dx9_terror for pending shader changes; actual in-game result remains unverified.

## Map compiler efficiency — 2026-10-28
- VRAD TERROR: exact thread-local Halton direction cache (indirect props, sky, sun, AO), per-prop transform hoisting, large-model-first local scheduling, empty blocker trace fast path. No ray/sample/resolution reduction in final profile.
- Generated native VRAD build succeeded; staged DLL SHA256 1b99f18319ed6e87a772cbf086465f3c3350585e5dc881a859bf65cf0da6bd47. Previous maptools DLL backed up. Game DLLs and installed maps unchanged.
- Small mixed-model/blocker fixture ABBA test: mean CPU -18.81%, wall -28.98%; LDR/HDR and 24 VHV payloads byte-identical. No large campaign-map timing claim. Report porting/maptools_efficiency_report.json; full notes MAP_BUILD_EFFICIENCY.md.
- Build pipeline now saves verified VBSP/VVIS/LDR/HDR checkpoints, reuses geometry/PVS for lighting-only edits via onlyents, hashes tool/profile/source inputs, defaults to final quality and idle priority with four CPUs on this host. Builds stay isolated; deployment opt-in and deferred with game open. Explicit asset cache revision needed for external model/material edits.
- Nine mocked integration tests passed; native fixture verified full build, repeat cache, and light-only update. Native child resource probe verified affinity and idle priority. Exact vertex-result caching trial excluded after inconsistent added benefit.
- User pause remains in effect; no campaign queue resumed. Appearance in game is not established by these compiler tests.

## Viewmodel handedness and comic filter revision — 2026-10-29
- User screenshots: left-hand viewmodel still malformed; Walking Dead ink overemphasized distant terrain and facial shading.
- Removed reflection of persistent animation/bone-merge caches. DrawTerrorMirroredViewmodel submits a reflected CMatRenderData palette; gun/arms animation, IK and follower setup keep authored transforms. Shared owner-viewport reflection also formats muzzle/shell attachments before FOV correction. Native winding retained; common changes guarded by TERROR.
- Walking Dead ID 35: directional gradient coherence rejects fine alternating texture; removed isolated-pixel crease ink. Ink .90 -> .55, 720-line stroke reference, softer eight-band paint and lighter shadows/tints. Both platform shader-source copies synchronized; gallery shares the effect.
- Handedness, gallery and shoulder/filter validators PASS, including 116 catalogs. Synthetic flat/checker/contour/noise math fixtures PASS; these do not establish real GPU appearance or performance. No C++/HLSL compilation, game launch or in-game verification of this revision.
- Details: VIEWMODEL_HANDEDNESS.md and FILTER_GALLERY.md. User continues to handle builds.

## Walking Dead character materials — 2026-10-29
- User comparison: screen filter softened faces/clothing rather than matching the illustrated reference. Added Character PS3.0 lighting bands, matte dry specular/rims, derivative-sized mesh contours and limited normal-map crease ink. Skin material weights keep facial strokes lighter; projected world-space footprint fades unresolved fine detail. Original albedo, contamination, wet film, alpha and fog paths retained.
- Client records per-view ID 35 strength as scoped FLOAT_RENDERPARM_TERROR_CHARACTER_COMIC during the existing model draw and clears it afterward. Character shader binds c120; default zero/preview off, TERROR-only enabling assignment and source/DLL tag. No new shader permutations or extra model passes.
- Neutral/comic preview textures are separate to avoid baking the character layer into other cards; map/slot/rect validation retained. Before a matching capture exists, cards use neutral/bundled fallback; see FILTER_GALLERY.md.
- New read-only character binding/HDR/ink-distance validator and existing gallery/shoulder/handedness checks pass. Both runtime Character shader sources synchronized. No native or HLSL compilation or in-game validation. User must rebuild client_terror AND stdshader_dx9_terror, then restart.

## Map compiler revision 2 and c1m2 installation — 2026-10-29
- Installed verified c1m2_streets after confirming game closed, with prior BSP backed up. Playable SHA256 5824c5e62e02eafda853577b485c6375c28368b75f171a1e46c34ea07558e7de. Source/hash/LDR/HDR verified; in-game appearance untested. Campaign pause retained, no automation resumed.
- TERROR VRAD: coherent static-prop sun ray packets with original accumulation order and mixed-octant fallback; skip AO for exactly-zero light/sun terms; log slowest model instances. Stress/forced-alpha fixture lightmaps and VHV payloads byte-identical. Alpha CPU -22.38%, wall 98.06 ->95.38s on small paired fixture; not a large-map claim.
- TERROR VVIS: exact portable 64-bit population count, 80k scalar-equivalent cases; real hotel PVS byte-identical. Whole VVIS timing unchanged within test variance. Manual SSE intersection trial excluded.
- Staged VRAD SHA256 320a4c5a252d0cb7de794c7ac9a5b3fdb6ec7aecbfab09d255dfcdbc2882f273; VVIS 8ae7236a923d67f5f876ba28ea3e44aba9d08884dc6a8581556c865301e6ba82. Backups/report: porting/compiler_optimization_v2/release.json and NOTES.md. Native builds succeeded.
- Pipeline auto resource mode: below-normal priority and CPU max while no game, idle/max4 CPU affinity while game visible; 15s updates. Native child transition probe verified. Adds sleep-excluding clock, PID/resource heartbeat and prior-attempt log archives. Start-MapBuild.ps1 launches a hidden explicitly selected queue with persistent logs and respects the pause guard.
- Ten pipeline tests and launcher parse passed. No gameplay FPS guarantee and no new full-campaign-map timing measurement at this revision.

## Navigation, wounds and shoulder camera — 2026-10-29

- Navigation compared with the SHA-verified Peru snapshot at 9374b90 and public
  Source SDK 2013 at be57e3d01ac7d7aa6a2cacbfef187c0b46616db0. The signed-in
  Chrome session subsequently confirmed Peru master is still 9374b90; the
  GitHub connector cannot access this private repository.
- Restored CBaseCombatCharacter::UpdateLastKnownArea under TERROR even with
  CSTRIKE_DLL defined. Its previous empty body left non-player infected without
  a starting navigation area. Forced empty-area rechecks no longer force-block
  Terror areas; direct and nearest-area queries retain the entity's team;
  blocked-area iteration survives removal. Original CS policies are preserved.
- Production-function native fixtures reproduced the missing NPC area and
  force-block failures before the fixes, then passed for Terror and CS:GO.
  Server Release x64 compiled/linked and its exported interfaces loaded.
- Active CS:GO FireBullet retained DMG_NEVERGIB; the old CSS adaptation was not
  compiled. Terror firearm flags now allow the infected's wound policy, identify
  buckshot and keep explosive shotgun slugs distinct. Server/client/CS policy
  fixtures passed; both Release x64 targets compiled and linked.
- Valve GDC 2010 wound slides 9/10/16/17/28 were reviewed: pose-space clipping,
  separate wound mesh, consistent shadow/depth clipping. No survivor VMT edits.
- The CS:GO batch model path bypassed DrawTerrorInfectedModel, rendering intact
  source MDLs as detached parts. Infected bodies, registered corpses, fragments
  and fitted wound caps now select their existing per-entity draw path.
- C_ClientRagdoll::ImpactTrace now dispatches to ImpactTerrorInfectedCorpse before
  physics/collision early-outs and uses the existing bounded impulse policy.
  FX_AffectRagdolls no longer drops all infected corpse hits whenever multiple
  bodies simulate; ordinary debris keeps its former crowd policy.
- Production hook tests passed for Terror and original CS:GO. All eight existing
  SM2/SM3 Infected vertex/pixel shader test variants compiled. Native client
  build_gore_client_complete.log succeeded. Runtime visual dismemberment and
  common movement have not yet been established by an in-game observation.
- Shoulder view previously replaced camera angles immediately from each eye
  ray hit. Moving the crosshair between near cover and distant background could
  snap the parallax correction. Only that correction is now exponentially
  smoothed; raw mouse/controller angles remain immediate. Camera collision
  retracts instantly and recovers smoothly, once per frame and per local owner.
  The action-camera manager no longer performs an unused shoulder collision pass.
  Authoritative bullet origins and damage directions are unchanged. A brief
  visual convergence transition is intentional; game feel still needs observation.

## Filters window naming and description — 2026-10-29

- Renamed the dialog sources to vfilters.cpp/vfilters.h, the frame to Filters,
  the window type to WT_FILTERS and both runtime resources to filters.res.
  Registration, button commands/navigation, VPC/Visual Studio projects and the
  project assembly script use the new names; renderer preset IDs are unchanged.
- Spanish/Latam description and menu hint now read "Elige una nueva manera visual
  para jugar el juego". Equivalent descriptions cover all 29 base/TU languages
  in both runtime trees, preserving each catalog's existing encoding.
- Existing gallery and shoulder/filter validators passed, including all 116
  catalogs and project/resource references. This rename has not been compiled
  or launched; the client must be rebuilt together with the renamed resources.

## c5m1 compiler audit completed — 2026-10-30

- Only c5m1_waterfront rebuilt/installed and independently verified (SHA256 7570ebdb8e5e9930dede4e2c939254a5a027ada73ae1a2becdb82eb5c5f1e907); source/native tool hashes and both lighting lumps match. Final 4x/full VVIS/both modes retained; CSM appearance untested. Queue/compilers stopped; PAUSED_BY_USER restored.
- Successful stages: 56m19s awake; interrupted HDR adds at least18m59s. About6h59m40s suspension excluded. No elapsed acceleration demonstrated against historical VRAD; mixed game/resource load prevents controlled A/B attribution.
- Static prop lighting is about60.3% of successful VRAD awake time. Audit notes prioritize tracing/alpha CPU instrumentation, deterministic model-data reuse/work subdivision and memory-residency measurements. Reports preserve failed-attempt cost: porting/l4d2_maps/audits/c5m1_20261029-112849/{report.json,NOTES.md}.

## Shared BaseModUI input and crosshair preview — 2026-10-30

- Hybrid buttons now use controller A press/release policy for Enter/Space and consume typed confirmation to prevent duplicate child-window actions. Horizontal adjustment from internal slider/dropdown buttons is forwarded to their owning row. Steam controller up/down maps to existing directional navigation. Authored skip-disabled traversal and parent-return focus remain in place.
- Advanced multiplayer crosshair preview uses the existing concert scenario image instead of flat two-color rectangles; crosshair renderer and settings remain shared with gameplay. Texture handle is released with the panel.
- Production input fixture passed (confirmation, no typed duplicate, adjustments, Steam directions). Inventoried 214 resource files with 2538 directional links; this count is not an interactive test of every window. Client Release x64 compiled/linked; installation receipt: logs/menu_navigation_deployment.json. Physical controller interaction and in-game UI appearance remain unverified.

## Corpse low-energy impact response — 2026-10-30

- Small firearm impacts on retained corpse anatomy now emit blood before the major-wound energy gate returns; response no longer depends on streaming triangle data or spare mesh wound slots. Non-severing damage flags do not suppress all corpse feedback. Ordinary pistol remains non-amputating.
- Existing predicted precision/arc corpse melee dispatch uses MeleeWeaponData cutting/decapitates/penetration values, with per-swing deduplication. Production gore policy and Terror/original-CS corpse hook fixtures passed. Release x64 client compiled/linked. Installation receipt: logs/corpse_impact_deployment.json. In-game appearance and physical controller tests remain unverified.

## Map compiler revision 3 installed — 2026-10-29 (Lima)

- TERROR VRAD now groups nearby ambient directions with exact ordered sums and alpha/mixed-octant fallbacks; shares exact model-vertex reuse indices; caches immutable indirect sky windings and eligible leaf-face lists before workers. Removes millions of shared winding allocator lock calls. Cache caps retain the original computation at overflow.
- Native Release x64 linked. Staged VRAD SHA256 111b758a4634c22860cf88d5bef5e6d0e60e8a8653cf0b39639f081a3cb83c33; prior DLL backed up under porting/compiler_optimization_v3. Final sampling, geometry, alpha shadows, CSM channels and BSP limits retained. VVIS/VBSP native algorithms were not changed in revision 3.
- Frozen-binary ABBA fixtures: CPU -9.53% skybox / -13.25% alpha / -32.75% expensive retail props. All lightmap/VHV payloads byte-identical. Positive detail-face regression also identical. Wall timings variable (alpha regressed); no full large-map duration claim or in-game appearance claim.
- Pipeline now separates geometry/visibility identities, includes upstream/executable dependencies for lighting, and migrates verified old checkpoints. Eighteen tests plus native exact-key/collision tests pass. Installed maps and queue/pause hashes unchanged; campaigns remain paused. Evidence: porting/compiler_optimization_v3/{release.json,verification_matrix.json,NOTES.md}.

## Expanded cooperative lobby character choices — 2026-10-29 (Lima)

- Campaign/realism lobbies configured above four survivor slots expose both casts in Change Character. Four optional resource rows use existing localized captions, commands, portrait handling and cyclic keyboard/controller navigation. Normal four-slot and versus menus retain their existing cast.
- Steam lobby reconciliation and mission metadata normalization preserve explicit opposite-cast identities only in expanded cooperative sessions. Reducing slots restores normal cast conversion/duplicate reservation rules. Server bot possession now matches the requested physical identity across all eight slots, including Louis/Francis ordering.
- Production avatar conversion fixture passes for all eight choices and normal cast conversion. Both runtime character resources verified. Client, server and matchmaking Release x64 compiled/linked. Installation details: logs/expanded_cast_deployment.json; loaded DLLs may require closing the game before replacement. Multi-player lobby/gameplay observation remains unverified.

## Cooperative character resource correction — 2026-10-29 (Lima)

- Corrected the actual lobby dependency: GameLobby loads DropDownCoopCharacters.res, not the generic DropDownCharacters.res. Moved optional rows into the cooperative resource in both runtime trees; removed unrelated generic rows. OnDropDown_Character now refreshes avatar availability after the menu exists, including settings received before layout. Updated regression to verify actual GameLobby resource dependency.
- Production avatar fixture passed; client Release x64 compiled/linked. Client/server/matchmaking installed in staging AND playable trees, all six hashes verified. Prior playable-copy denials were resolved with approved filesystem access; they did not establish that the game was holding DLLs. In-game menu appearance remains unobserved.

## c4m1 final build installed — 2026-10-29 (Lima)

- Only c4m1_milltown_a compiled at revision3 with full VVIS, LDR/HDR and4x samples. Installed BSP SHA256 1d44cd539fad09980e94860062878979ec0b811132fd94b9eeb8cb714c369931; independent VMF/tool/stage/lump/hash checks passed. In-game CSM appearance untested.
- Session wall1h40m38s; successful stage awake1h40m26s: VBSP16.72s, VVIS155.21s, LDR2521.69s, HDR3332.00s. CPU38875.16s accumulated across workers. No interrupted stages; no material suspension. Mixed automatic4/10CPU budgets; no previous complete same-map reference, so no old-vs-new speedup claim.
- Logs confirm revision3 caches active. Props account for56.6% of VRAD awake time; HDR props2278s vs LDR1038s remain the main follow-up target. Reports: porting/l4d2_maps/audits/c4m1_20261030-024122Z/{report.json,NOTES.md}. All campaigns paused after the selected map.

## Character flyout row overlap — 2026-10-30 (Lima)
- Replaced per-row index-times-height positioning with cumulative actual scaled heights. Optional resource rows and original buttons can differ in proportional height; Random previously landed on Bill. Cooperative resource Random baseline moved below all eight survivors in both trees. Five-row normal layout remains compact through code.
- Expanded cast fixture and unequal-height layout regression passed. Release x64 client linked and installed with matching hashes in staging/playable. In-game appearance remains unverified.

## Minecraft filter — 2026-10-30 (Lima)
- Appended persistent ID37 (38 choices including Off), gallery/localization generator and all116 base/TU catalogs updated. Effect24 uses crisp viewport-scaled pixel cells,32-channel pigment levels, enhanced green/blue and gentle hue-preserving light bands. No ink/grain or artificial geometry, HUD unchanged; cannot replace L4D meshes with voxel models.
- Gallery/shoulder validation passed; SDK FXC compiled actual ps_3_0 entry point. Client Release x64 linked and installed in staging/playable with matching hashes. In-game appearance remains unverified.

## Minecraft material pixel sampling — 2026-10-30 (Lima)
- Removed full-screen cell scaling, RGB posterization and luminance stepping from preset37. Native scene resolution/light values preserved. Scoped split-screen world render parameter enables64-cell material UV sampling in LightmappedGeneric SM3 (both base layers, normals/detail); CSM fast and standard dynamic paths bind the parameter with default zero for original CS. Seamless projection remains unchanged; model materials are not pixelated by this revision. Material capture is excluded from neutral gallery buffers; gallery fallback cannot preview the new per-material treatment.
- Production source/deployment/UV-bound checks passed. Actual world pixel shader compiled with and without bump mapping; scene shader compiled ps_3_0. Client and stdshader_dx9 Release x64 compiled/linked and installed in staging/playable with hashes verified. Actual in-game appearance remains unverified.

## Minecraft character/model and flashlight material sampling — 2026-10-30 (Lima)
- Character survivor/special materials, Infected SM3 packed common materials and Terror vertex-lit/unlit model materials now use matching64-cell material UV sampling while world filter scope is active. Generic dynamic and CSM fast routes bind c121, default zero outside Terror. Character wet-response coordinates remain unmodified to preserve gradient legality; primary albedo/normal/mask samples are pixelated. Wound clipping/body geometry and HUD unchanged.
- Dedicated SM3 flashlight pass samples matching base/normal/detail UV cells; light projection/shadows are not quantized. Seamless projections and SM2 retain former sampling. World render scope does not include the separate first-person viewmodel pass.
- Native stdshader_dx9 Release x64 compiled/linked and installed in staging/playable with matching hashes. Character18 SDK and18 runtime D3DX variants, Infected8 variants and generic6 variants passed; dedicated flashlight SM3 compiled with and without normal maps. Eight deployed source copies verified. In-game visual comparison remains unverified.

## Flashlight fence shadow detail — 2026-10-30 (Lima)
- Existing brush/model depth pass already respects alpha-tested material coverage; no authored opacity changed. Terror PC standard shadow-map default increased1024 to2048. Both flashlight update routes use archived bounded r_flashlightshadowfiltersize (default1 shadow texel, range0.5..4), normalized for actual resolution despite engine's historical1024 reference. Shadow quality set1; original CS defaults preserved. Cinematic fill unchanged.
- Release x64 client compiled/linked and installed in staging/playable with matching hashes. Filter footprint math checked512..4096. This improves resolvable masked openings but does not create alpha holes in opaque/mis-authored materials, and very distant thin wire remains resolution-limited. In-game fence lighting remains unverified.

## Minecraft snapshot null API crash — 2026-10-30 (Lima)
- Startup UnlitGeneric snapshot construction supplies pShaderShadow with null pShaderAPI. Guarded newly added dynamic c121 reads/writes in VertexLitGeneric and Infected, retaining snapshot Draw calls. Character binding moved after SetDefaultState so it survives reset. Flashlight already guards null API; CSM fast routes only run dynamically.
- Production-block native regression passes null snapshot API and live dynamic bindings. Release x64 stdshader_dx9 compiled/linked, staging/playable hashes verified. Real launcher remained alive20s without0xc0000005 and progressed past startup material initialization; probe stopped only its own child. This is bounded startup evidence, not gameplay/filter appearance verification. logs/build_minecraft_snapshot_fix.log, tests/check_minecraft_snapshot.py and logs/launch_game_x64_report.json.

## Map item pose and spawner I/O preservation — 2026-10-30 (Lima)
- Compared original decompiled weapon-spawn family (DT_WeaponSpawn initialization FUN_008d7df0, selection FUN_008d81a0) and installed L4D2 FGD WeaponSpawnSingle/weapon_item_spawn. The FGD explicitly identifies flag1 as Enable Physics. Prior ApplySpawnSettings floor-traced render bounds for ALL pickups and then froze them, changing authored shelf poses; now frozen pickups retain authored entity pose, physics body is explicitly synchronized, and only physics-enabled items simulate/settle. No fallback body uses MOVETYPE_NONE.
- Registered existing working SpawnWeapon/KillWeapon/SpawnAmmo/SpawnMelee and player GoAwayFromKeyboard handlers previously omitted from datadesc. Added spawner OnPlayerPickup output with player activator and spawner caller, fired after successful matching-child pickup. Existing output event serialization/queues, delays and max-fire counts left intact.
- Production-placement native fixture passed; Release x64 server compiled/linked and installed in staging. Playable server.dll replacement is blocked by a live process (explicit Windows sharing violation); no user process stopped. Receipt: logs/map_item_io_deployment.json. c4m1 VMF SHA256 remains6ce989a99e4f9b778f6f1d9ed759b223044b031ea28a072579739bb6caf5d48a; no VMF/BSP/NAV or campaign build queue changed. Actual shelf appearance and multiplayer map-event execution remain unverified.
- Added static map I/O inventory tool and scanned62 VMFs. Candidate report logs/l4d2_typed_io_audit.json is an initial triage list, not proof of absent behavior: macro/field-input inheritance, scripts, wildcard targets and deliberately disabled outputs can yield false positives. Tool now recognizes DEFINE_INPUT fields too. Full retail/community parity is NOT established; remaining candidates include prop outputs/glow, particle control, intro/finale and legacy connections and require semantic implementation/validation rather than inert aliases.

## Original decompiled VMF I/O restoration — 2026-10-30 (Lima)
- Used user-supplied left_4_dead_2__decompiled_maps-master originals read-only. Static I/O scanner accepts source directory and recognizes DEFINE_INPUT fields, eliminating skin/timer/elevator false positives. Candidate report is not a parity guarantee; wildcard/shared-name resolution still needs runtime checks.
- Terror prop_dynamic StartGlowing/StopGlowing now dispatch existing CS dynamic-prop replicated glow handlers (original L4D2 base.fgd Glow inputs). trigger_push SetPushSpeed now updates both base speed and cached force including alternate-tick scaling, and saves the cached value. Original CS behavior guarded/preserved.
- Restored player_weaponstrip StripWeaponByClassname used twice by c1m2 cola delivery. Uses player activator and original non-deathmatch local fallback, removes only owned matching weapon without dropping an objective back into the map; remaining weapon selected if necessary. Decompiled string inventory independently contains InputStripWeaponByClassname.
- Native production-handler fixtures passed push normal/alternate/zero/reverse and cola removal/idempotence/unknown weapon/invalid activator. Server Release x64 compiled/linked. Deployment state: logs/original_map_io_restore_deployment.json; playable update may be blocked by user's running game. Actual map event execution unverified. Earlier item-pose fixes included; original VMF/BSP/NAV untouched.

## Continued map preservation, source only — 2026-10-30 (Lima)
- User explicitly requested no compilation. Added no builds, launches or deployment after that instruction.
- Added Terror-only CBreakableProp OnHitByTank output with actual direct positive Tank melee dispatch after minimum-damage/damage-filter checks; inherits into physics/car props. Original decompiled-map examples c1m2 cola_car_clip_vphysics Kill and c14m1 estuarycar_blocklos Kill independently demonstrate map usage. Output activator is Tank, caller struck prop; regular damage remains unchanged.
- Added Terror-only player_weaponstrip StripActiveWeapon, documented in installed L4D2 FGD. Copies selected item classname into existing classname-strip handler with original activator/caller context, preserving other inventory. Existing input supports null/invalid activator checks.
- Read-only source checks passed declaration/registration, filtered direct-melee dispatch and inventory path reuse. No native compile/runtime verification for this revision, per user request. Earlier StartGlowing/StopGlowing, SetPushSpeed and classname cola removal restoration is retained. Full community/retail I/O parity is still under restoration.

## All supplied original VMFs: preservation pass — 2026-10-30 (Lima)
- Completed static traversal of62 original VMFs (182603 entities,21585 connections), including wildcard target lookup, field inputs and shared-entity registration aliases. Per-map report/hash/candidates: logs/l4d2_all_maps_preservation.json and ALL_MAPS_PRESERVATION.md. All original VMF SHA256 rechecked unchanged. No builds, launches, deployment or BSP/NAV edits.
- Recovered stationary prop_wall_breakable from the archived port adaptation/installed L4D2 FGD and current staged breakable-door implementation. Shared damage-model initializer preserves existing door path; walls initialize static physics at authored pose, staged models, no door use/hinge or closed-door portal behavior, Start Unbreakable flag19 and inherited SetBreakable/SetUnbreakable/OnBreak. Code remains in props.cpp/BasePropDoor.h; no extra entity header/project.
- Added info_particle_system SetControlPointValue(vector) using existing replicated CP1 setter. Archived port confirms CP1 RGB semantics used by Dark Carnival strings. Added explicit info_zombie_spawn OnStartled dispatch after valid Witch/victim command; natural startle notification requires further propagation review.
- Read-only structural checks passed tests/check_all_map_preservation_source.py. No native compile/runtime validation per instruction. Static unknown-runtime entity list is empty after alias recognition and wall restoration, but this is NOT full behavior parity: remaining I/O candidates and runtime/saved-game semantics are explicitly listed in ALL_MAPS_PRESERVATION.md.

## Active fidelity goal: original FGD outputs and later mode restoration — 2026-10-30 (Lima)
- Explicit user goal active: complete original outputs including unused/hidden FGD contracts, then full Versus/Scavenge/Survival and class/entity behavioral fidelity, including original quirks/bugs. Do not mark goal complete for declaration coverage. No compilation remains in force.
- Added tools/audit_l4d2_fgd_outputs.py; parsed443 FGD classes with369 direct output declarations from installed base.fgd/left4dead2.fgd including inherited base definitions. logs/l4d2_fgd_outputs.json. Global missing-name count reduced4 to1, but global presence is NOT per-entity or behavior parity. First inheritance scan yielded454 candidates largely OnKilled plus template/AI alias ambiguity; preserve report logs/l4d2_fgd_output_entity_candidates.json until corrected typed resolution.
- Base CBaseEntity already contained unused m_OnKilled; registered it under TERROR and dispatched during UpdateOnRemove, excluding global Clear teardown. Caller/activator self. Need compare exact retail removal timing and event context against decompiled function/event dispatch; current semantics are FGD-derived, not yet proven byte-for-behavior.
- Added original func_tracktrain OnNext alias to existing m_OnNext storage/real next-node FireOutput (next track activator, train caller), retaining OnNextPoint.
- trigger_standoff UseCancel now has actual duration-based use lifecycle: UseDuration key; saved timed-user/start-finish/recent-use context; continuous-use capability; context think cancels on invalid player/release/disabled/state change/no refreshed use, or completes through existing finale Use without duplicate UseStart. No duration keeps prior path. Native compile and runtime fidelity not verified; exact original progress UI/cancel timing remains to compare.
- Source-only checks passed tests/check_retail_output_source.py. Remaining globally undeclared OnDemoMapSpawn requires original demo-mode predicate; do not alias it to normal map spawn merely to satisfy inventory.

## Retail spawner context and Witch startle restoration — 2026-10-30 (Lima)
- Binary inspection corrected all nine info_zombie_spawn OnSpawn outputs to retain the SpawnZombie input activator, spawner caller, zero delay; last-spawn handle recorded afterward. Prior source used spawned zombie as activator.
- Removed provisional OnStartled: absent from original FGD and native datamap/binary. StartleZombie now retains input activator for empty/unresolved names instead of selecting nearest survivor; uses native witch_rage_ramp_duration default5.0/flags2 and pending harasser. Restored monotonic elapsed-time ramp and OnCommandAttack dispatch; Idle/Wander accept full rage and suspend into existing WitchAttack at important priority. Replaced custom startle command string.
- Native output inventory now derives owners from datamap initialization writes and array/count/class metadata. All334 records resolve uniquely; prior nearest-adjacent-class heuristic incorrectly labeled e.g OnReachedFloor/OnShowMessage/OnGameplayStart and has been removed. Per-owner source candidates still require class-name normalization and semantic review, not blanket registration.
- Read-only source/binary checks passed; no builds, deployment, or game launch. Full Witch behavior, output payload/event context and complete modes remain pending. Evidence: OUTPUT_NATIVE_EVIDENCE.md and tests/check_retail_witch_startle_source.py.

## Unused native script item investigation and queued combat fixes — 2026-10-30
- Native CScriptItem registration/data/output/vtable behavior recovered for scripted_item_drop: OnPlayerPickup is distinct from ordinary touch; the original successful-touch override retains the item, and Spawn stores requested movetype (not collision group). Native extra solid flag0x1000 still needs its engine meaning recovered before faithful implementation; no speculative flag or entity stub added. Full evidence appended to OUTPUT_NATIVE_EVIDENCE.md.
- User queued after preservation: melee arcs/traces per MeleeWeaponData preserving current impact feel, unwanted hits on teammates behind attacker, excessive special-infected shove displacement, and Smoker tongue spontaneously cutting/releasing during grabs. Latest Smoker clarification replaces earlier ambiguous standing-still wording. Goal verified active after user resume. No compilation, deployment, or launch.

## Director notification fidelity and Scavenge intensity output — 2026-10-30
- Native CInfoDirector wrappers prove NULL activator/self caller/zero delay for eight gameplay/panic/team/Scavenge void outputs; source corrected. Restored OnScavengeIntensityChanged integer payload (native FIELD_INTEGER Set at ELF0x8650d0) instead of discarded argument.
- Restored native Scavenge activation: ceil remaining clock; original eleven fixed thresholds; lazy level11; urgency can only increase; notify first info_director on new band. Mode reset clears stage and active update evaluates before expiry. Source/binary inspection test passed.
- Original per-player Music::OnScavengeLevelChange runs before Hammer output and is still pending; raw player state filter must be identified. music_dynamic_scavenge_beat and level cue table recovered, not yet claimed integrated. No builds, deployment or launch. Goal remains active.

## Soundtrack priority and Scavenge delivery — 2026-10-30 (Lima)
- User reprioritized the entire soundtrack/dynamic music before remaining preservation and queued combat repairs. MUSIC_RESTORATION.md records full pending scheduler/listener/combat/campaign/mode scope; no compilation remains in force.
- Added native music_dynamic_scavenge_beat and music_manager default1/CHEAT. Original constructor bytes correct earlier flags0 inference for the beat. Clock invokes music before Hammer output; connected-state filter proven equivalent to PlayerDisconnected2. Cue table1..10 retained. Native common team4 playback gate preserved for the dedicated Scavenge transport.
- Current personal music controllers exist only for survivors, so Scavenge uses per-recipient reliable MusicCmd delivery directly. Client scavengeLevel engagement retained for infected/spectator listeners; complete observed-player music ownership remains pending. music_manager gates standard play/positional source paths as well.
- Read-only catalog audit covers507 music events across47 tracks in local mounted-content catalogs; reports unresolved Event.ScavengeOvertimeEnd autoqueue Event.Zombat without silently replacing it. All referenced master-track names resolve locally. Wave/VPK existence and playback not proven.
- Source/binary Scavenge music and Director tests passed; diff whitespace check passed. No builds/deployment/launch/audio-listening validation. Full soundtrack restoration remains active and incomplete.

## Witch arousal/proximity and native stop/fade semantics — 2026-10-30

- Found actual spawn-attack cause: ZombieBotBody implements Set/GetArousal but
  inherited IBody::IsArousal, which always returns true. Added its state-aware
  override. WitchIdle/Wander NEUTRAL now differs from attack/burn INTENSE.
- Compared original server Update scan (export FUN_008f0b90 region
  0x8f0e27..0x8f1c9c). Presence is independent of nav distance and intense state;
  calm cue starts with nav-route gain, including zero outside max distance.
  Preserved separate attack/burning transitions and native per-event exits:
  WitchRage/Bride1s, Attack/Burning2s. Removed invented WitchDead on range exit
  and full witch-track stop on every state change. Intro heuristic no longer
  prevents the Witch scan. Bride selection currently recognizes model name;
  native uses subtype19, whose complete population mapping remains pending.
- Original client MusicMasterClip::Start export FUN_007eb380 sets natural end
  to start+duration (loops -1). Stop FUN_007eb450 uses its own authored fade,
  preserves non-loop PLAY_TO_END on negative/default stops, caps explicit fades
  to remaining duration and bypasses fade when forced. Removed guessed fade
  inheritance from future autoqueue clips and premature natural-tail fade.
- tests/check_retail_witch_music_source.py checks original export conditions
  against source and guards the inherited-always-true regression. That check,
  existing Scavenge binary/source check and whitespace inspection passed.
  No compilation, deployment, launch or audio-listening validation. Full
  soundtrack/listener/scheduler/mode fidelity remains incomplete; do not mark
  the preservation goal complete from these changes.

## Scavenge lifecycle music and checkpoint interference — 2026-10-30

- Recovered Music vtable slots0x68/6c/70/74/78 -> export
  FUN_008f4630/46c0/4750/47e0/4870. All stop all tracks with1s/default
  force=false before requesting RoundStart/Halftime/End/OvertimeStart/
  OvertimeTimeAdded. Dedicated transport now visits connected players without
  survivor/alive/bot filtering, retaining native manager/team4 play gates.
- Connected mode call sites from exports FUN_008b32f0,3430,3dd0 and native
  start ELF0x8a37d0. False noreturn truncation hides its helper call in the
  decompilation: ELF0x8a3902 directly calls0x8a5050, then start game event,
  then first info_director output. Restored event round/firsthalf fields.
  Overtime order is game event, music, then first Hammer director. Halftime
  and intermediate-round end request music before events. Match completion
  uses a separate original path; no incorrect RoundEnd cue added there.
- Client keeps Scavenge lifecycle cues engaged for infected/spectators as
  well as scavengeLevel. Current local/observed ownership elsewhere is pending.
- Native OnLeaveCheckpoint FUN_008f38b0 skips LeavingSafety in Scavenge;
  FUN_00506670 resolves the scavenge mode predicate. The generic source exit
  could instantly stop the newly submitted ScavengeRoundStart (checkpoint
  track); source now leaves that transition to Scavenge.
- Initial self-tag concern narrowed by actual catalog: levels9/10 explicitly
  comment out MusicTagTrack. Default90s startslevel9, establishing the master
  for8..1. Do not invent a silent bootstrap. Custom initial clocks that skip
  9/10 still need native behavior comparison. OvertimeTimeAdded remains an
  original requested name absent from local catalogs; preserve the mismatch
  rather than silently redirecting it to OvertimeEnd/Event.Zombat.
- Expanded check_retail_scavenge_music_source.py verifies original vtable,
  connected dispatch, hidden native call target, stop/play and event/output
  order, mode guard and authored initial cue. It and Witch/Director source
  checks passed. No compiler, deployment or game/audio validation. Entire
  soundtrack and preservation goal remain active and incomplete.

## Survival start music: player callback and real horde activation — 2026-10-30

- Original Music::OnSurvivalStart export FUN_008f3820, vtable0x2c, stops all
  with1s/forcefalse then plays Event.SurvivalStart. Source previously played
  directly from the mode with no stop, after the start event, and selected
  only living survivors.
- Restored the owning player callback: export FUN_009aa1b0 marks participation
  (field0x3ff0), then unconditionally tail-calls Music at0x3ab4/vslot0x2c.
  ELF0x99a1eb..0x99a202 confirms this beyond decompiler partial warnings.
  Native helper export FUN_008c0e80 visits connected players with no alive,
  team or bot restriction. Actual start ELF0x8afbab calls helper0x8b0e80,
  then emits survival_round_start. Source now follows that ownership/order.
- Shared the already verified one-second transport as CBaseMusic::PlayModeEvent
  (renamed from PlayScavengeEvent). Player OnSurvivalStart owns the one call;
  removed duplicate mode playback. SurvivalStart remains globally engaged on
  client for connected non-survivor recipients too.
- Removed synthetic MusicBanks::OnMegaMobSpawned from round-start notification.
  The original start dispatches participation/music and survival_round_start,
  not a fabricated spawn notification. Actual horde generation retains its
  notification in the real spawn path. Other horde/intensity rules pending.
- Native Music::StopPlaying export FUN_008f0870 explicitly gates on
  music_manager as well as playback. Corrected manager gate before explicit
  StopPlaying, event stops and the shared mode/Scavenge-level transports.
- check_retail_survival_music_source.py inspects native vtable, player tail
  callback, recipient helper, hidden native start call target, source order
  and absence of invented start horde. It, Scavenge and Witch checks passed.
  Whitespace inspection passed. No compilation/deployment/launch/listening.
- Next soundtrack fidelity: checkpoint_0/checkpoint_2 native track-instance
  naming and3s exits; original EnterCheckpoint GameOver sound/SafeRoom path;
  observed-player ownership and personal-state events; other scheduler,
  combat/finale/mode gaps remain in the earlier full checklist. No full
  soundtrack or entity/mode parity claimed; preservation goal remains active.

## Music StopCommand routing and checkpoint exits — 2026-10-30

- Corrected an earlier interpretation: native Music::StopPlaying's final
  bool is stopTrack, NOT clip force. Client export FUN_007e7fd0 branches to
  STOPTRACK -> FUN_007edcf0, otherwise event stop -> FUN_007edc40; both pass
  false as the underlying MusicMasterClip force argument. Previous notes
  describing the caller bool as force are superseded by this evidence.
- Added separate SDK MUSIC_CMD_STOP_TRACK7 without renumbering existing
  commands. Server StopPlaying selects command from bStopTrack and sends
  clipforcefalse. StopTrack uses the track command; ambient_music preserves
  its prior resolved-track stop selection explicitly. Client event stops
  match the event only, track stops match the actual track only; neither
  accidentally stops a different event or a different track's tag master.
  The all sentinel belongs to event/all routing, not a track named all.
- Tank defeat's native (..."tank",2s,true) now means track exit with2s fade,
  not forced immediate silence. MusicMasterClip's separate internal force
  still bypasses fades as verified earlier; the two bools are distinct.
- Checkpoint names are logical commands, not authored tracks/instances.
  Server exports FUN_008f3590/38b0 request checkpoint_0/_2 with3s; client
  FUN_007e7fd0 detects Checkpoint and calls FUN_007edd50 on the resolved
  opening with5s, which resolves its MusicTrack and stops that track.
  Source remembers the actual MissionStart/CheckPointIntro authored track
  (including campaign variants) and implements this5s override; source exit
  now emits the native checkpoint request rather than default StopTrack.
- EnterCheckpoint FUN_008f5220 stops all with1s; MissionWon FUN_008f5150 and
  MissionLost FUN_008f52f0 stop all with-1/authored fade. Corrected source
  chapter transition/win and both existing loss paths. StopPlaying preserves
  negative fade instead of clamping to zero. Credits handling/client global
  cleanup and the native GameOver command are still separate pending work;
  do not claim those reproduced merely from fade parameter restoration.
- check_retail_music_stop_source.py compares original command dispatch,
  false clip-force arguments, checkpoint special resolution/constants and
  mission/boss requests with source transport/target matching. It and Witch,
  Scavenge, Survival and Director checks passed; diff whitespace check passed.
  No compiler, deployment, launch or audio validation. Entire fidelity goal
  and full soundtrack restoration remain active and incomplete.

## GameOver command, end-state gates and HUD audio ownership — 2026-10-30

- Recovered client GeneralCommand export FUN_007e8400: GameOver sets Music
  field0x3c true only. It is neither a sound nor a global sound mute command;
  earlier notes calling it a GameOver sound are superseded. PlayCommand
  FUN_007e85b0 tests this state together with MusicParameters. Server native
  Win/EnterCheckpoint/Loss callbacks issue stop -> GameOver -> authored cue.
- Added SDK GameOver command8, retaining other opcode values. Source now sends
  the end-state signal in both mission-loss paths and win/chapter transition,
  after the original stop request and before playback. Client marks ended;
  AFTER_MISSION_END metadata governs requests, including SafeRoom variants.
  Removed the server's extra blanket post-win PlayEvent exclusion (automatic
  scanning remains stopped at mission end as before).
- Removed invented credit-audio ownership from StatsCrawl. Original message
  wrapper export FUN_0084dbc0 -> FUN_0084db50 opens/updates the crawl UI; it
  does not submit ScenarioWin or globally enumerate/stop all active sounds.
  The HUD no longer starts/restarts music or stops it in ClearCrawl. Removed
  unused credit audio API/globals: no forced StopAllMusic/one-song gate from
  opening the crawl, no suppression of later native stop commands, no global
  StopSoundByGuid sweep killing unrelated audio. Win music belongs to server
  request and authored clip lifetime; campaign credits UI remains unchanged.
- SoundEmitter fallback entries without GameData use default flags0, so now
  honor dead/mission-ended gates too. Emit the exact resolved rndwave sample
  used for duration, loop and volume metadata instead of choosing a second
  random wave through script emission; normalize sound prefixes for duration.
- check_retail_music_gameover_source.py compares native general state/order
  with source transport, client metadata gate, removed HUD coupling and
  consistent fallback wave selection. It and five previous checks passed;
  changed-file diff whitespace check passed. No compiler/deploy/launch/audio
  proof. Remaining full soundtrack work includes observed ownership, dynamic
  per-track capacity versus current8-layer cap, scheduler/queue details,
  other dynamic combat/finale/mode rules and end-to-end sound availability.
  Goal is active and incomplete; these changes do not prove full parity.


## Dialogue, chainsaw and same-map retry corrections — 2026-10-31

- Registered survivor expressers, canonical follow-up names and contextual map
  speech inputs. Map orators now use the survivor catalogue and are recognized
  for distance dispatch. Added func_orator to immediate comeback routing and
  preserved replacement follow-ups during synchronous self replies.
- Death reactions carry actual victim/distance and transient friendly-killer
  criteria into the original response rules. Friend sighting state now covers
  all eight characters, resets at spawn, and idle remarks rotate all eight.
- Chainsaw remains CTerrorWeapon with fuel/state machine: blocked owner states
  interrupt damage and motor loops including BusyFrame; corpse cuts use wound
  metadata; cutting damage avoids firearm difficulty reduction. Hunter bots
  now share airborne damage-interruption budget with human Hunters.
- Restored original common Infected VMT; L4D1 Hunter uses conservative Phong
  compatibility overrides because this branch lacks original shinyblood mask.
  Reduced added wound blood bursts. Exact retail Hunter shading remains pending.
- Removed teammate-peril text rendering. round_start clears wound-owned local
  corpses, untracked local ragdolls, model/world decals, screen splatters and
  local postprocess state. Server restart no longer preserves hidden corpses.
- Earlier Release binaries compiled/deployed; subsequent source changes above
  are NOT compiled per user's instruction to compile themselves. Earlier
  dialogue adapter probe passed. Startup test could not reach a map because
  Steam was not running. No in-game dialogue/visual/retry validation claimed.


## Campaign defeat policy correction — 2026-10-31

- Modified existing AreAllSurvivorsIncapacitatedOrDead only; no new functions.
  Connected standing survivors include bots regardless of sb_all_bot_game.
  All dead/downed/hanging loses in either setting. In coop/realism with
  sb_all_bot_game=0, last human survivor death also loses despite standing bots.
  A living downed human can still be rescued by bots. With =1, standing bots
  continue after human death. Existing mission_lost and six-second restart
  paths remain the owners of defeat and restart. director_no_death_check is
  preserved. No compilation performed per user instruction; diff check passed.

## Mode map lifecycle and spawn routing — 2026-10-31

- User reprioritized game-mode spawns/events before remaining soundtrack and
  preservation. No compilation remains authorized. Worktree includes unrelated
  Oct31 dialogue/defeat work; preserved those changes.
- Original CInfoGameMode export FUN_008d5270 Activate only fires OnNavAnalyze
  for -navforceanalyze/-navanalyze, NULL activator/self caller. Replaced guessed
  delayed ModeThink/PostThink with native three inputs PostSpawnActivate,
  PreRoundActivate, FireScavengeMatchStart. Mode outputs use survival/versus/
  generic-coop/scavenge predicates, NULL/self. Unknown base emits nothing;
  realism routes generic coop. MatchStart input is self/self without mode guard.
- Native PostSpawnActivate FUN_008d53b0 fires output then EventQueue::ServiceEvents
  (FUN_0063cb50) and entity CleanupDeleteList(FUN_0067bd80). Implemented same
  zero-delay I/O/removal barrier. PreRoundActivate FUN_008d5320 emits post output
  independently, rather than waiting a guessed0.1s.
- Native rules FUN_00505c80/5d00 broadcast those inputs after map spawn and
  after round_start respectively. Restored both phases to initial-map rules
  and restart. Restart emits round_start_pre_entity before cleanup, then
  PostSpawnActivate before player RoundRespawn, PreRoundActivate after
  round_start. Dispatch takes EHANDLE snapshots because relays may delete
  other mode routers. Full initial-map/Director/item discovery order still
  requires comparison beyond these restored lifecycle barriers.
- Scavenge now queues real FireScavengeMatchStart input on all routers in
  first half/round0 (port is zero indexed). Removed automatic entity-Activate
  first-map assumption. Native FUN_008b2e50 checks native round1/firsthalf and
  an extra Director state!=18; the exact state18 equivalent remains unresolved
  in this port and is NOT claimed restored. Native caller FUN_00873f40 also
  has wider item/discovery work still pending comparison.
- Restored registered info_player_coop point marker and source fallback before
  info_player_start (retail EntSelectSpawnPoint fallback); retained existing
  custom info_survivor_spawn compatibility path. Does not claim full mode spawn
  parity: current NAV placement can override authored positions, native
  unnamed info_survivor_position distribution is missing, and the first-point
  fallback/occupancy/late join/round swap paths need restoration.
- Read-only inventory of62 supplied VMFs:106 info_gamemode routers and437
  info_survivor_position entities.20 maps each have survival/scavenge-specific
  positions; no info_player_coop markers in these62. JSON records mode-output
  connections, position GameMode/Order/name/origin, spawn marker counts and
  original SHA256: logs/l4d2_mode_map_spawn_inventory.json. c5m2_park is concrete
  evidence: OnSurvival keeps four unnamed survival_spawnpoints, OnCoop/Versus
  kills them, PostIO configures blockers. Marker registration alone cannot
  fix these maps; this is the next spawn distribution task.
- check_retail_gamemode_lifecycle_source.py compares original inputs/contexts,
  dispatch sequencing and source routes. It, Scavenge music and Director
  checks passed, as did changed-file whitespace checks. No compiler/deploy/
  launch/runtime validation. Full modes/entity preservation goal remains active.

## Named and unnamed survivor position distribution — 2026-10-31

- Confirmed native Director placement export FUN_0088a780 (ELF0x87a780):
  split positions by nonempty SurvivorName (getter export FUN_004f7520),
  qsort unnamed positions by original comparator FUN_00870e90, visit player
  roster, process named matches, otherwise consume one unnamed position.
  Actual code past the incorrectly noreturn-marked dynamic_cast was checked
  at ELF0x87a82f/0x87a9c3. Named matches do not consume the generic index;
  later named matches win. Original comparator returns bool(b.order<a.order),
  not a conventional -1/0/1 comparator: retained that original quirk.
- ForceSurvivorIntroPositions previously invoked each point's Assign, which
  required matching an explicit character name. Every unnamed Survival and
  Scavenge point failed that comparison. Restored named/ordered list dispatch,
  existing inherited mode filter and forced-cast campaign-role adapters.
  Each unnamed point is consumed once; excess players are left unplaced,
  not stacked on the last marker. Existing Passing support-cast handling
  remains. New helpers stay in existing SurvivorCamera.cpp/class, no new header.
- Centralized existing teleport/facing/freeze/intro-sequence code in
  CInfoSurvivorPosition::PlacePlayer, also used by explicit Teleport input and
  SetViewControl fallback. Assign preserves an existing valid assignment and
  does not steal an already-positioned actor for an unnamed camera point.
- Prevented authored position loss in both generic GameRules spawn and NAV
  ServerActivate relocation. GameRules returns an existing survivor position
  before writing a fallback marker origin. NAV skips actors already owned by
  a position. Ordinary survivors still use the existing NAV placement fallback.
- Concrete map check: c5m2_park has four distinct unnamed survival positions,
  all Order1, alongside separately scoped Scavenge positions. Static inventory
  and native/source placement check cover this failure. Full automatic spawn
  routing/late-join/roster assignment timing, other SurvivorConcept/HideWeapons
  behavior and native position-mode filtering lifecycle still need work.
  This is restoration of the ForceSurvivorPositions path, not proof every
  mode initially invokes it correctly or that all modes are playable.
- check_retail_survivor_positions_source.py checks original list split/branch
  bytes/comparator against source, real map positions and ownership guards.
  It, mode-lifecycle/Scavenge/Director checks passed. Campaign role integration
  check passed (1152 source-model cases); updated its assertion for equivalent
  positive predicate after refactor. Changed-file diff checks passed.
  No compiler/deploy/game launch or gameplay validation. Goal remains active.


## Explosive props consumed once; mode-authored spawns — 2026-10-31

- Prioritized user's gascan/propane repeated-explosion report. Recognized
  explosive prop_physics now use existing shared carryable effects instead
  of the generic HL2 explosion/break-model path. Preserve break_prop/OnBreak,
  commit dead/non-solid/hidden state before callbacks, and remove once.
- Carried proxy destruction now consumes its hidden backing map prop through
  the original prop death path, preserving map outputs and preventing
  UpdateOnRemove from restoring an intact explosive. CGasCan OnKilled has a
  saved one-shot guard. Shared precache covers placed and carried objects.
- See CARRYABLE_DESTRUCTION_RESTORATION.md for diagnosis/limits: the existing
  immediate pipe-bomb tank blast is retained; native tank fuse/damage/effect
  parity is not established. No claims of runtime validation.
- Resumed modes: native GetPlayerSpawnPosition export00901150 prefers
  info_survivor_position with GameMode matching mode-definition base; only
  falls back to unscoped points whose nearest NAV checkpoint status equals
  !IsSurvivalMode. Named actor match wins, otherwise increment shared cursor
  before cycling available points. Restored this selection in GameRules and
  NAV OnServerActivate before their generic refuge fallbacks. This path does
  not freeze actors or create intro ownership. ForceSurvivorPositions remains
  separate. Existing forced-cast campaign-role/Passing adapters retained.
- Native evidence includes mode resolver export00871cf0 reading the "base"
  key (ELF string0xd44a59) and spawn routine's nearest-area flags0/radius10000,
  checkpoint0x800, mode-scoped/generic lists and preincremented cursor.
- Source checks passed: carryable destruction with supplied c1m2 map models,
  native/source survivor positions, mode lifecycle and 1152 campaign-role
  cases. Changed-file diff checks passed. No compilation/deploy/launch.
  Full mode and output preservation goal remains active.


## Survivor-position concepts and weapon hiding — 2026-10-31

- Previous turn made concrete source changes (explosive destruction and authored
  ordinary spawns); classified as progress. Re-read authoritative source/status.
- Corrected an earlier guessed restriction: native ForceSurvivorPositions
  export0088a780 collects every info_survivor_position and divides by name,
  without calling GameMode getter004f7550. Removed mode gating from the force
  collection/player matcher and explicit Teleport input. Ordinary spawn's
  GameMode/NAV filters remain. SetViewControl and escape helpers still need
  their own native comparison; no broad claim that all map I/O is exact.
- Recovered the hidden native sequence/concept branch beyond bad noreturn
  annotations: named matches call setter, then use authored intro sequence;
  only absent sequences dispatch SurvivorConcept. Unnamed and explicit
  teleport use setter only. PlacePlayer now has explicit named-intro dispatch;
  invalid authored sequences do not fall back to speech. Registered original
  SurvivorConcept keyfield and route via existing response system.
- Resolved native speech virtual call using RTTI: "13CTerrorPlayer" at
  ELF0xd0b36f -> typeinfo0xd0b380 -> vtable0xd0b6a8, slot0x7b4 is ELF0x9e5010
  (export009f5010), whose diagnostic identifies SpeakIfAllowed. Native call
  passes priority3; this port's speech API has no native priority argument yet.
  Concept trigger restored, but native speech-priority arbitration remains
  incomplete and must not be described as full dialogue parity.
- Restored HideWeapons keyfield and original named player network state
  m_bSurvivorPositionHidingWeapons. Apply at every forced point assignment;
  clear on release, spawn and assignment to other kinds of position entity.
  Save field and bot/human snapshot transfer included. Client guards held
  world weapons, legacy weapon models, viewmodels/arms and equipment addons;
  replicated state permits normal drawing again on release. Common files
  changes guarded TERROR. No new files/classes or project metadata required.
- Native evidence: getter004f7560 reads position+0x458; setter009af990 copies
  it to player+0x33a8 and clears it on null assignment. Also confirmed native
  setter's helper007b2430 toggles flag32 (FL_FROZEN) in real assembly; did not
  misapply its separate mask0x77b as entity flags. That HUD-mask behavior and
  the broader setter use-entity lifecycle still require native restoration.
- Extended native/source position check passed, along with 1152 campaign
  cast cases, existing map preservation subset and explosive source checks.
  Changed-file whitespace checks passed. No compile, deployment or launch.
  Full outputs/modes preservation goal remains active.


## Native position I/O and survivor camera transition — 2026-10-31

- Previous goal turn was progress (concept/hiding implementation and native
  evidence). Current turn re-read source, AGENTS/status/manifest before edits.
- Datamap addresses corrected from authoritative records: position SetViewControl
  record ELF0xf0cea0 points to0x4e71f0; player Teleport record0xf51f00 to0x99fd10;
  Release record0xf51f40 to0x99fe60. Earlier notes citing009afb30/009afc80 as
  input entry points were wrong: those addresses fall inside the setter.
- SetViewControl now sends Enable to any named entity, assigned actor as
  activator, null caller and empty variant. Native does not assign a new actor,
  restrict the destination to CSurvivorCamera or filter GameMode. Removed
  unused Assign helper rather than retain the guessed fallback.
- Correction to previous entry: explicit Teleport DOES play authored intro
  sequence/concept (real assembly0x99fd9a..0x99fe59), just like named Director
  placement. Restored it and removed invented team/cast/domination restrictions
  from the explicit map input. Generic unnamed Force placement remains setter-only.
- Position setter lifecycle restored in owning feature: clear prior point's
  player, detach, teleport to point with zero angles/velocity, freeze, parent
  player to point, apply HUD mask0x77b and HideWeapons, then record ownership.
  Valid sequence sets actor absolute facing; ForceView/ViewAngles remain a
  documented port extension. Release detaches, unfreezes, teleports to the
  point's current transform, clears mask/position/hiding and stops intro sequence.
  Global intro release routes owned points through this same release path.
- Restored original CSurvivorPosition class / DT_SurvivorPosition identity and
  unsigned 4-bit m_order. Native send-table initializer0x4e7657..0x4e7686 proves
  bit width/flags. Added matching client entity in client/terror/SurvivorCamera.cpp,
  registered in Terror client VPC and current VS project/filter (no generation
  or compilation). The previous CPointEntity inherited base transforms already;
  this restores missing position-specific client type/property metadata.
- Camera datamap0xf52140: Enable is FIELD_STRING, not void. Named input resolves
  player then falls back to activator. Spawnflag1 is disable-on-arrival, not
  hide-HUD. Camera hides/restores viewmodel, releases frozen flag on disable,
  restores FOV using authored fov_rate; camera FOV ownership can supersede other
  survivor/multiplayer camera owners via ClearZoomOwner. Default fov90/rate1
  confirmed in native constructorELF0x9f79d0, not just FGD.
- Camera movement restored from native actual instruction stream: detach,
  MOVETYPE_NOCLIP, one-second duration, actor EyePosition destination, position
  Bias(t,0.15), velocity=(desired-current)/frametime, quaternion Slerp for rotation
  with raw progress, then snap to destination/current actor local angles.
  Without disable-on-arrival it continues tracking. Removed guessed smoothstep,
  Euler blend and StartMovement FOV reset. Native evidence: CSurvivorCamera
  vtable0xd0ea48 slots324/328/330 -> ELF9f6630/9f6520/9f62c0; Think9f6ca0
  calls quaternion Slerp and position helper9f6a70 beyond bad noreturn marking.
- Extended position/camera native/source checks passed, including datamap
  ownership, I/O context, metadata, shared movement policy and project XML.
  Mode lifecycle, campaign roles (1152 cases), prior map-preservation subset
  and changed-file whitespace checks passed. No compiler/deploy/game invoked.
- Remaining gaps include native speech priority3 arbitration, camera base
  enable/moving-state persistence and separate target handle, global Director
  release/FinishIntro lifecycle, escape helper parity, broader modes/outputs
  and gameplay validation. These changes do not prove full camera or mode parity.
  Preservation goal remains active.


## Independent Director intro/release and Scavenge setup — 2026-10-31

- Previous goal turn was progress (native position/camera changes). Revalidated
  current source and native datamaps before proceeding; no live wait/blocker.
- Native info_director inputs: StartIntro datamapELF0xf4eba0->0x8654b0;
  FinishIntro0xf4ebe0->0x868a40; ReleaseSurvivorPositions0xf4eb20->0x874d40.
  Release collects survivors then calls export008745c0. That helper only
  invokes player null-position setter009af990, not sequence stop or cameras.
- Separated ReleaseSurvivorPosition helper from explicit player release input.
  Global Director release now only clears positions for connected playable-team
  survivors. It no longer disables every survivor camera, sweeps every marker,
  or stops every intro animation. Explicit player release still clears position
  then stops that player's sequence, matching export009afe60.
- FinishIntro no longer invokes global position release. Native008789e0 calls
  ForEachSurvivor wrapper00891020; real assembly atELF0x88125a..0x881290
  resolves its player and calls StopSpecificMainSequence0x505190, without
  position setter. Director now stops survivor sequences before Scavenge callback,
  leaving authored release and camera inputs independent.
- Original ForEachSurvivor excludes disconnected state2 at player+0x1f6c,
  not dead actors. Verified field2 via ClientDisconnect export0046e890:
  game_playerleave then state=2. SDK IsConnected uses corresponding enum.
  Force/named placement and global release now use connection eligibility
  rather than invented IsAlive gating. Existing Passing support-cast adapters
  remain separately documented port behavior.
- Original Scavenge ready and FinishIntro callbacks (008b3d70/008b3da0) both
  call shared008b3cb0, unconditionally restart setup timer from the ConVar and
  show countdown. Removed guessed active/finished/already-started guards and
  duration clamp from OnSurvivorTeamReady; new OnFinishIntro forwards there.
  Director FinishIntro no longer gates this on session readiness state.
- Removed unsupported direct StartIntroMusic loop from Director OnStartIntro.
  Native00875420 does not dispatch music there; existing music Think retains
  its pending opening request and active-listener logic.
- Concrete supplied c1m1 evidence: camera StartMovement outputs at0s, and
  separate ReleaseSurvivorPositions and FinishIntro at1s. Code now preserves
  those independently scheduled actions rather than making either close cameras.
- Added check_retail_intro_lifecycle_source.py: original datamap pointers,
  release/sequence separation, native disconnect state, Scavenge shared restart,
  source hooks and actual c1m1 authored timing. Passed, alongside native/source
  position/camera checks, mode lifecycle, Scavenge music and1152 cast cases.
  Changed-file whitespace checks passed. No compiler, deploy or game execution.
- Still pending: FinishIntro's conditional ForEachPlayer callback00890d60
  (not guessed as release), StartIntro branch_zoey-specific state, native full
  music scheduling, camera state persistence, speech priorities, other mode
  setup/outputs and runtime validation. Full preservation goal remains active.


## Survivor camera activation/movement state — 2026-10-31

- Previous turn was progress (Director lifecycle/Scavenge restart). Re-read
  authoritative files and original methods before this continuation.
- Identified pending FinishIntro ForEachPlayer action: native vtable0xd0b6a8
  slot0x778 ->IsBot (flag bit8), slot0x82c ->WantsMOTD export00996d50;
  callback00890d60 calls ShowHostDetails export009a3ce0 for eligible humans.
  This is not release, respawn or camera cleanup. Native Director flag0x4e5
  gates it and has competitive-restart state writes. That state lifecycle and
  WantsMOTD's Versus/map-number guard still need careful mapping before wiring
  the entire callback; did not substitute a guessed safe-area condition.
- Restored separate assigned player and movement-target handles for survivor
  camera. Explicit Disable clears movement target, keeps assigned player and
  current movement phase. Automatic arrival Disable retains movement target.
  Enable assigns both handles and resumes a suspended moving think without
  resetting its original clock. Arrival clears moving only after Disable.
- Added enabled/moving state and Spawn-cached disable-on-arrival policy.
  Native caches flag1 once; later spawnflag edits do not change that instance's
  policy. Spawn uses noclip, transparent rendering/alpha0 and inactive state.
  Active camera transmits ALWAYS; inactive DONTSEND. Update state explicitly
  on Spawn/Enable/Disable; Enable FOV/viewmodel and Disable think/player order
  now follow native methods. Survivor camera now directly derives CBaseEntity
  while retaining native moveable-camera behavior in its existing owner.
- Native evidence: Spawn helper export00a067f0 and realELF0x9f6870..0x9f6887
  reset active/moving and cache flag1; base Enable00a061d0 sets active0x440,
  clears velocity and reinstalls moving think if0x442; explicit Disable00a06120
  clears target0x464 while actor0x468 persists. Base Disable00a06240 stops think
  and angular velocity, retaining assignment/phase. UpdateTransmit00a062e0 uses
  active?8:16, matching SDK FL_EDICT_ALWAYS/DONTSEND. Movement0x9f6a70 clears
  moving only after optional virtual Disable at arrival.
- Removed invented saved-field records from camera datamap to match native
  six records: fov/fov_rate keys, Enable/Disable/StartMovement inputs and think.
  Runtime state remains initialized by constructor/Spawn like original rather
  than adding a new saved-game contract. Position ForceView/ViewAngles still
  remain separately documented compatibility extensions.
- Extended native/source position/camera checks passed, plus intro lifecycle
  and mode lifecycle. Changed-file whitespace checks passed. No compilation,
  deployment or game launch. UpdateOnRemove parity, full multiplayer camera
  behavior, FinishIntro host-info state, escape placement, speech priorities,
  remaining entities/outputs/modes and runtime verification remain incomplete.
  Full preservation goal remains active.


## Reported camera alpha API compile error — 2026-10-31

- Fixed user-reported C3861/E0020 at SurvivorCamera.cpp28: this server branch
  exposes SetRenderAlpha(byte), not SetRenderColorA. The declared inline
  implementation calls m_clrRender.SetA, preserving intended alpha0 behavior.
- Corrected the source regression assertion and added a check against the
  actual CBaseEntity API declaration. Position/camera source check and changed
  file whitespace check passed. Checked other newly used camera member APIs
  against server/player headers. No compilation or launch.
- Before the interruption, point_script_template investigation found native
  CPointScriptTemplate RTTI0xcb0b44, primary vtable0xcb1088, baseCPointTemplate
  RTTI0xcb0b20/vtable0xcb0cc8. CreateInstance slot0x324 overrides base007e0570
  with007e09d0. Native script methods AddTemplate007e0400 and
  SetGroupSpawnTables007df210 retain scopes. Archived owning implementation
  exists in porting/legacy/game/server/point_template.cpp around517 onward;
  compare it against native before adapting. Current source lacks the class
  and ScriptCreateEntityFromTable helper (legacy vscript_server.cpp1304).
  Native name-fixup call uses MAP_SCRIPT1 via00875830, not the archived
  challenge-level selection. Existing ReferenceTerrorScriptScope helper can
  adapt missing IScriptVM::ReferenceScope without changing the VM ABI.
  No point_script_template implementation added yet. Full goal remains active.


## Survival timer/results and explosive resupply loop — 2026-10-31

- User reports clock not updating after trigger_finale, missing human/time on
  the results, campaign defeat music/fade in Survival, and replacement gas cans
  or propane tanks repeatedly exploding until memory exhaustion.
- Moved the Survival timer to CHudElement::Think, reached by the actual
  CHud::DoElementThink dispatcher in hud_redraw.cpp. Start/stop times remain
  authoritative GameRules state; no client-side invented round start clock.
- Inspected original installed pak01 resources: FullscreenSurvivalModeScoreboard
  names its child block CSurvivalModeScoreboard, fieldName SurvivalModeScoreboard.
  SDK BuildGroup matches the block key before applying fieldName. It therefore
  created a second scoreboard over the constructor-owned instance that Update
  was refreshing. Normalize that block to the owned child's name before loading.
  Preserve the retail resource layout. Refresh records for the same ended round
  so a later player-resource snapshot can populate initially absent rows/times;
  preserve avatar binding when identity is unchanged.
- Survival loss now branches before campaign OnFinaleLost/music/fade, including
  repeated loss notifications during ENDING. Removed the Survival black-screen
  timer and ScenarioLose request; retain combat-layer stop, results delay,
  records and round restart. Original connected-participant callback evidence
  FUN_008c0e80/start and FUN_008c0da0/record update was rechecked. This does not
  assert all Survival population and competitive variants are fully preserved.
- Found another destruction owner missed by the earlier one-shot fix:
  CWeaponSpawn re-dispensed when its spawned handle disappeared, while only
  pickup consumed m_remaining. Added a destruction notification before explosive
  effects, consumes finite supply without faking OnPlayerPickup, and defers
  explicitly infinite replenishment by at least one second. Actual map prop
  outputs/backing-prop destruction and Scavenge's separate delayed lifecycle
  remain with their existing owners. Stop destroyed weapon think/touch first.
- Source checks passed: Survival results/HUD dispatch, carryable destruction
  (including c1m2 map props), original Survival music callback and game-mode I/O
  lifecycle. Changed-file diff whitespace check passed. No compilation,
  deployment, game launch or runtime memory/visual confirmation. Full
  preservation goal remains active; runtime reproduction is still needed.


## Native script-template instancing/output restoration — 2026-10-31

- Previous goal turn changed authoritative Survival state (progress). Resumed
  the previously evidenced missing point_script_template entity; read owning
  files, actual VM/API headers, archived implementation and native functions.
- Added CPointScriptTemplate in existing point_template.{h,cpp}, guarded TERROR.
  Own child datamap matches18 native records; own output fires(this,this) after
  successful group creation/PostSpawn. Added script AddTemplate and
  SetGroupSpawnTables, scoped references and destructor cleanup using current
  VM adapter. No new entity files, no project regeneration required; both owners
  already belong to server_base.vpc and server_terror.vcxproj.
- Base CreateInstance/CreationComplete dispatch virtual only in TERROR so the
  existing env_entity_maker pointer reaches script-template instancing. Native
  uses MAP_SCRIPT1 for InstanceTemplateSpawnTables, not archive challenge scope.
  Preserved relative transforms, hierarchical creation, optional create time,
  failure withholding output and no map-template PreSpawn hook in this class.
- Added ScriptCreateEntityFromTable in existing vscript_server.{h,cpp}, guarded
  TERROR: native numeric/vector/string/bool key parsing, repeated nested output
  keys, challenge spawn accounting, no premature DispatchSpawn. Current VM lacks
  QAngle variants; its vector form handles angle keys as supported by this API.
- Native records0xf41560, vtable0xcb1088 slot324, functions007e02c0/007e09d0,
  007e0400/007df210/007df950,00b46a70/00b46ce0/00b46d40 inspected. Contract test
  check_retail_script_template_source.py passed; diff whitespace check passed.
  No compilation, deployment or launch. Adapter lifetime behavior documented in
  OUTPUT_NATIVE_EVIDENCE.md. Native script execution, save/restore, remaining
  entities/outputs and full modes remain unverified/incomplete. Goal active.


## Native script spawn entry points — 2026-11-01

- Previous goal turn added script-template entity/dispatch (progress). Inspected
  current source and native wrapper functions after resuming. Found that the
  public SpawnEntityFromTable and SpawnEntityGroupFromTable globals were absent
  even though the preceding revision restored the internal table parser.
- Added both registrations under TERROR in existing vscript_server.cpp. Single
  native00b46d80 calls00b46d40, virtual Precache0x6c, DispatchSpawn00b2de80,
  virtual Activate0x94, and entity script handle0060e3d0. Current wrapper now
  follows that order, including original no rollback policy on spawn result.
- Group native00b47410 obtains each outer value, reads its first classname/table
  pair, creates entries with00b46d40 and runs SpawnHierarchicalList006f0e70 after
  collection. Retained partial-success/empty-group true result, no synthetic
  output, no premature activation. Current branch's fourth deferred-parent
  attachment field initialized; references released on both success/failure.
  Uses CUtlVector rather than dynamic stack allocation as branch storage adapter.
- Verified actual VM GetKeyValue starts at0, returns-1 only on failed iteration;
  current GetNumTableEntries/GetKeyValue accepts Squirrel tables only, not arrays.
  "Output arrays" in prior notes means indexed nested connection tables. General
  Squirrel array support is not restored or claimed. Installed director_base is
  encrypted scripts/vscripts/director_base.nuc in pak01_007.vpk; existing loader
  already supports .nuc/ICE. Did not rewrite game content or launch it.
- Rechecked pending CScriptItem prerequisite: native0x1000 solid-bit semantics
  remain unresolved. Current item_world.cpp successful-touch path consumes the
  item directly; needs original virtual post-touch hook and physics hook before
  faithful scripted_item_drop can be claimed. Do not add a superficial factory.
- Extended check_retail_script_template_source.py with original single/group
  order, public registration, reference cleanup, deferred-parent fields and
  partial-failure contract. Passed it plus check_retail_output_source.py and
  check_retail_director_output_source.py; whitespace check passed. No compilation,
  deployment or game execution. Full output/mode preservation goal active.


## logic_auto multiplayer dispatch and restart predicate audit — 2026-11-01

- Previous turn restored script public entry points (progress). Continued native
  output behavior audit rather than treating existing name declarations as parity.
- Verified native logic_auto Think006e6700: global-state check, load-specific
  output, OnMapSpawn, optional press-demo output, multiplayer query(vtable88),
  then restart query(vtable90). False selects OnMultiNewMap(+4d0), true selects
  OnMultiNewRound(+4e8); contexts null activator/self caller/zero delay.
  Native Activate006e66b0 calls base Activate and schedules Think at+0.2; no
  round_start listener. Current source always fires OnMultiNewMap in Think and
  additionally fires OnMultiNewRound from round_start outside global-state gate.
  Confirmed three missing/mismatched contracts, not restored by output names.
- Resolved actual CTerrorGameRules native RTTI16CTerrorGameRules atELF0xc1ba16,
  type0xc1ba2c, primary vtable0xc1bfa8; slot90 ->ELF0x4f3cf0/export00503cf0.
  It returns true for Director008727a0, else tests00872780 plus strict
  curtime<rulesfield244+1.0. Native constantELF0xbeb0ac is1.0. Need recover exact
  transition restoration state/timestamp lifetime before changing source routing.
- Corrected an investigation assumption: current inheritance is CTerrorGameRules
  ->CCSGameRules->CTeamplayRules->CMultiplayRules->CGameRules, NOT the separate
  CTeamplayRoundBasedRules hierarchy. None overrides InRoundRestart, so its
  current inherited result is always false. Simply switching logic_auto to that
  query would suppress round outputs instead of restoring their behavior.
- Native Director00882780 sets global0xffdb68 and inversely sets0xffdb69;
  OnMapLoaded00873a00 transfers prior global into+28e then clears it. Process
  transition restoration00878370 uses+28c and clears it after restored players;
  debug labels confirm transition-restoration provenance. Existing IsInTransition
  based on scenarioEnding/map-transition is not proven equivalent. Do not guess.
- Native RestartRound00505d80 compares current time against rulesfield244 during
  actual restart before round_start_pre_entity/CleanUpMap/PostSpawnActivate/
  Director round restart/round_start/PreRoundActivate. Getter00503d50 also uses
  that timestamp for another time gate. Its exact owner remains pending.
- Added read-only audit_logic_auto_dispatch.py and generated explicit unresolved
  report porting/logs/logic_auto_dispatch_audit.json. Tool verifies binary RTTI,
  vtable/function/constant evidence and actual source inheritance before writing;
  successful execution reports differences, NOT passing parity. No gameplay
  implementation changed this turn; evidence now identifies the prerequisite
  that must be restored before removing the extra round event listener. No
  compilation, deployment or game launch. Full preservation goal remains active.


## Restart epoch identified from native network tables — 2026-11-01

- Previous turn produced verified logic_auto mismatch evidence (progress), not
  a gameplay fix. Re-read native/source before proceeding with its prerequisite.
- Identified rulesfield0x244 unambiguously as m_fLevelStartTime, not the inherited
  CS m_fRoundStartTime or gameplay/Survival m_flRoundStartTime. Native string
  ELF0xbfe624; two send-table call sites0x425329 and0x4fad91 pass offset0x244,
  size4, 32bits immediately before that name. Adjacent m_flGameStartTime is248.
- Inspected native RestartRound instructions:0x4f5e69 loads globals.curtime;
  4f5e73 compares rules244; mismatched branch4f6180 notifies rules network change,
  4f6194 stores same current time at244 then rejoins before player cleanup/map
  I/O. Restored m_fLevelStartTime=gpGlobals->curtime in accepted source
  RestartRound before reset/recreation/CleanUpMap. Terminal match paths retain
  early returns; gameplay clocks remain separate. No guessed reset convar/time.
- Extended audit_logic_auto_dispatch.py to verify both original send-table
  argument sequences, exact native timestamp store, and source write before
  cleanup. Regenerated unresolved report, now lists timestamp as restored
  prerequisite. Three output/predicate differences remain; no claim of fixed
  logic_auto dispatch yet.
- Additional native Director writes recovered by binary scan, beyond truncated
  Ghidra functions: OnMapLoaded ELF863b80 tests28e, calls861a70 iffalse;
  863d28 sets28c=true for either resumed-transition state, else863bab clears28c.
  During scenario-restart method8877c0, ELF877a46 sets globalpending;877a4d
  sets28e=true;877a5b sets28c=true; after native round restart call(vtable40),
  ELF877ae6 clears28c, but28e persists. Transition-restoration8878370 clears
  28c later only after its restored-player condition. Thus28c and28e cannot be
  replaced by one persistent scenarioEnding flag or game mode condition.
- Source/native audit passed, plus game-mode lifecycle and Survival result
  source checks; changed-file whitespace check passed. No compilation,
  deployment or game launch. Director restoration/transition flags and
  logic_auto route still need implementation; full preservation goal active.


## Transition-state queries and logic_auto route restored — 2026-11-01

- Previous turn restored native reset epoch (progress). Re-read native transition
  helpers and current player snapshot/spawn paths before connecting the query.
- Added separate Director pending/current/prior transition state. Cross-level
  pending marker is set by the actual OnBeginChangeLevel and consumed at level
  init into prior/current state; Reset leaves these states intact. IsInTransition
  now follows pending||current rather than scenarioEnding. WasInTransition follows
  pending||prior. Native28c/28e lifecycle already proved by byte writes; source
  OnRoundRestart/BeginRoundRestart/EndRoundRestart retain prior state after the
  synchronous reset while clearing current only at completion.
- Bracketed accepted GameRules RestartRound around map cleanup, player reset,
  round_start and PreRoundActivate so synchronous callbacks see native current
  state. Terminal result early returns occur before Begin. Director's internal
  reset no longer ends this enclosing scope prematurely.
- Connected current saved KeyValues roster to native008f60d0-style counting:
  matching teamNumber records, total plus restoreState!=0 count, while current
  transition is active. ProcessTransitionRestoration clears current on completed
  records, preserving native four-controller competitive fallback. Rechecked
  native00878300/00890ad0 assembly: team count subtracts connected survivor bots
  without a valid attached human. Used existing bot spectator handles and team
  counts; ordinary infected bots in coop cannot satisfy competitive fallback.
- Added server CTerrorGameRules::InRoundRestart override: active transition true;
  otherwise prior transition and strict curtime<m_fLevelStartTime+1.0. This
  restores the previously absent query without a mode/round-number heuristic.
- logic_auto TERROR class now inherits only CBaseEntity, no game-event listener.
  Native initial Think selects OnMultiNewRound or OnMultiNewMap exclusively
  through the restored query, under its existing global-state check, with null
  activator/self caller. Non-TERROR CSGO listener code remains guarded/preserved.
- Updated audit to preprocess only its TERROR branches. Previously identified
  three dispatch differences are now absent; report explicitly retains full
  transition roster recreation/infected snapshots and runtime verification as
  pending. This is not full Director/transition parity: native recreation of
  missing saved players, complete infected save data and other restoration
  callback side effects are not supplied by merely updating transition states.
- Passed native/source transition state and strict one-second boundary checks,
  retail output contexts, game-mode lifecycle and Survival results checks;
  changed-file whitespace passed. No compilation/deployment/game execution.
  Full entity/output/mode goal remains active; compare actual transitions and
  restore remaining native roster creation before claiming complete behavior.


## Mode HUD wiring and common attack reach — 2026-11-01

- Continued the user's expanded mode/HUD/common-infected request without building,
  launching or deploying. This is a verified source restoration step, not full
  mode parity or completion of the preservation goal.
- Original VPK fullscreen resources use class-name block keys and different
  fieldName values (CVersusModeScoreboard/VersusModeScoreboard, CVersusModeResults/
  VersusModeResults, CScavengeModeScoreboard/ScavengeModeScoreboard). SDK BuildGroup
  matches the block key, so existing programmatic children could be duplicated.
  Shared Terror resource loader now aliases a block only to an existing direct
  child with the authored fieldName, leaving factory-only controls unchanged.
  Survival uses this same loader instead of a separate one-screen workaround.
- Scavenge timer, map-driven pour progress and scripted mutation HUD now update
  through CHudElement::Think, reached by CHud::DoElementThink. Progress remains
  enabled by its replicated map entity in campaign as well as Scavenge.
- Added the missing fullscreen Scavenge result owner in existing compiled
  scoreboard files, registered in the shared viewport. Loads original resources,
  updates five round columns and match totals relative to the local team, leaves
  unplayed halves blank, formats original localized labels independently, and
  handles map-cleared/time-expired/wipe/round/match messages. Director shows it
  after completing the half, hides it before restart, and sends it to late
  joiners. Captures final time BEFORE invalidating the round timer; overtime
  ends with zero. No copied or fabricated .res artwork and no project additions.
- Common reach difference: native InfectedAttack::OnPunch export00a2dc00 reads
  z_attack_max_range parent at ELF01015cdc and calls secondary INextBot vslot114
  at ELFa1dd1a. Infected secondary vtable ELF00d1243c selects ELF00743c70, whose
  body computes nearest point on the bot hull then distance from the target hull
  and strictly compares computedRange<range. Source already has this query, but
  common attack selection/contact used center-to-target-hull instead. Restored
  GetRangeTo in selection and IsRangeLessThan in animation-event contact, retaining
  facing, obstacle traces, cooldown and damage logic. No enlarged hitboxes.
- Checked original ZombieBotLocomotion vtable ELF00d19a08: run slot79 reads
  cached membera8 (ELFa47290), walk slot80 ELF0052e440 reads75 at ELF00c09df8.
  Constructor ELFa42d04..a42d2e uses RandomFloat(0.9,1.1)*z_speed. Existing
  source values match; did not tune speed to disguise the reach error.
- Passed check_retail_mode_hud_source.py (includes original ELF contracts),
  check_survival_results_source.py, check_retail_gamemode_lifecycle_source.py,
  check_retail_output_source.py, check_retail_transition_state_source.py and
  check_carryable_destruction_source.py; changed-file whitespace check passed.
- Still pending: Scavenge original timed score-count/tiebreak animation and
  per-round winner highlights, original match state/tie/rotation verification,
  full Survival wave and Versus lifecycle parity, remaining map entities/I/O,
  further common behavior/animation/attack tracing, and all runtime validation.
  The new Scavenge result panel currently presents final scores directly; it
  does NOT reproduce the original timed result animation yet.


## Scavenge result sequence and tie rules restored — 2026-11-01

- Previous goal turn made source changes and recovered native contracts (progress).
  Revalidated current worktree and native code, then continued the actual full
  preservation goal; no narrowing of completion criteria or status change.
- Recovered original client score-step arrays ELF data (exact ranges:
  e48ac0, e48ae0, e48b20, e48b60, e48b80). Five distinct sequences: match,
  match with equal cans, round with equal cans, round, and first half.
  Compared complete action/delay pairs byte-for-byte with current C++ tables.
- Existing Scavenge score owner now advances counters on original VGUI ticks:
  250 ms ordinarily, 20 ms during time comparisons, back to250 at termination.
  Original score effect0.25, time effect delay0.05, duration3.0 and sound0.1
  ConVars with native names/flag2 (DEVELOPMENTONLY), verified at initializer
  ELF003c3864..003c3939. One score increment per eligible tick; original strict
  now>deadline comparison, phase hold after count, no fast-forward loop.
- Restored TieBreakerPanel with original scavengetiebreakerpanel.res, original
  timings/labels, zero/singular/plural descriptions, both time counters, winner
  colors and final reveal. Scoped parent label lookup to direct children to
  avoid changing the nested tie-panel title. Start_score_animation fires once
  per ended-half snapshot. Resource reload preserves the animation state.
  Original sounds: ZeroScore/RoundScoreIncrement, RoundTimeIncrement,
  OpenTiePanel, DisplayChange, MatchScoreIncrement, MatchScoreFinal.
- Native server008b3dd0 revealed earlier source logic was wrong: a true tied
  round awards BOTH match teams; it is not replayed. Equal nonzero can counts
  compare last-pour elapsed time (lower wins); zero cans compare survival
  duration (higher wins), defaulting ordinary no-can timeout to initial time.
  Restored these decisions, both point awards and consuming every played pair.
  Equal-cans halves retain tied restart delay even if time decides the winner.
- Native client004f0990/server005078d0 store/query a winner per round using
  persistent match-team numbers1/2 (zero tie), not physical survivor/infected
  team2/3. Kept existing five-element netprop; fixed both client/server queries,
  server write, per-round highlights and persistence across team flips. Explicit
  round query adapts the port's existing zero-based indices, -1 means current.
- Restored original match-termination predicate: early majority except an equal
  match score before the final allotted round; ties may finish the last round.
  scavenge_round_finished now also reports fully played tied rounds;
  scavenge_score_tied belongs to the pour which catches the opposing score.
  Match-finished event uses native forced creation and winners0/1/2 payload.
- Verification: new check_retail_scavenge_results_source.py compares all five
  binary tables, native ConVar defaults/flags and source decision expressions
  across seven scored/zero-can tie cases. Existing HUD, Survival results,
  Scavenge music, mode lifecycle and transition source checks all passed.
- Verification caveat: check_native_versus_progress.py was mistakenly invoked
  before inspecting its implementation; it compiled and ran an isolated test
  executable in a temporary directory. It did NOT build/deploy/launch the game.
  Acknowledged this to the user; all subsequent checks were read-only Python.
  Do not run this compiler-backed test under the user's no-compilation request.
- Still pending: full Scavenge match-end/session rotation and full native mode
  lifecycle comparison, complete Survival waves/Versus state parity, remaining
  entity/I/O restoration, common behavior, and runtime verification. Passing
  source checks or reproducing data tables does not prove full-game parity.


## Hard Rain arrival landmark and campaign preservation investigation — 2026-11-01

- User explicitly steered active goal to NAV attribute semantics, c4m1->c4m2
  arrival outside map, Hard Rain revisitable supplies and community campaign
  preservation. Read both supplied attachments as documentation/log evidence,
  NOT commands to execute (no script_execute, -dev or addon scripts executed).
- Mission attachment describes revisitable and revisit_source, exact transforms
  for supplies, templates for new return-map supplies, and Director journals.
  Console attachment is original Left4Dead2 build10097 on c4m2_sugarmill_a;
  it records checkpoint bounds,22 spawn snapshots and their recreated origins.
  These logs are reference evidence, not a runtime test of this port.
- Revalidated actual VMFs: c4m1 info_changelevel targets c4m2_sugarmill_a with
  landmark_c4m1 at4032,-1600,296.25; c4m2 contains the corresponding landmark
  at3776,-1728,296.5. It has no info_player_start/info_player_coop/survivor_spawn
  and no entrance changelevel pointing to itself. Outgoing trigger_changelevel
  uses a different landmark c4_truckstop for c4m3. Thus earlier NAV fallback
  that searched an entrance brush targeting the current map cannot recover
  this arrival anchor from c4m2. Original log x/y recreation delta=-256,-128
  independently agrees with these actual landmark coordinates.
- InfoChangelevel calls engine ChangeLevel(map,NULL), intentionally avoiding
  changelevel2/singleplayer save-restore. That loses the engine levelInfo
  landmark. Added SDK adapter TerrorSetTransitionLandmark in existing NAV owner:
  copy destination/name into process-lifetime char buffers before transition
  save callbacks and again at commit. A nextlevel override to another map
  explicitly clears the unrelated landmark. Common triggers include/calls
  remain within their existing TERROR guard; CSGO behavior unchanged.
- FindInitialCheckpointAnchor now checks this explicit arrival before inferred
  incoming brushes, after native engine save-data landmark. Requires both
  Director WasInTransition and exact current destination, and resolves only
  an info_landmark. Nav Reset/string-pool turnover cannot invalidate the copied
  strings; manual map loads cannot reuse the stale anchor. No map-name special
  case, no guessed coordinate or fallback teleport. Existing PLAYER_START vs
  CHECKPOINT policy is unchanged pending its complete native audit.
- Passed read-only check_campaign_entry_landmark_source.py against both actual
  VMFs plus source guards/delivery order. Also passed retail transition state,
  mode lifecycle and output source checks; changed-file whitespace clean.
  No compiler, generated executable, game launch or deployment this turn.
  Runtime placement is NOT verified, nor is this proof of all NAV semantics.
- Concrete missing campaign systems: matchmaking already reads revisitable and
  revisit_source into mission metadata; DirectorItemManager OnBeginChangeLevel
  merely Reset()s, and no manager consumer uses these keys. Native008a6990 tests
  revisitable then calls008a64e0 to record a map snapshot;008a4ba0 looks up a map
  name in0x94-byte entries (128-byte name plus vector). Native008a6cc0 detects
  revisit_source (or same map in second versus half); a found snapshot suppresses
  newly authored weapon_spawn population, including an empty saved snapshot.
  Recover full snapshot gather/restore instead of implementing only pickup IDs
  or a random-density approximation. ELF008964e0..00896990 disassembly confirms
  gather helper00896200 for multiple native classname/type tables followed by
  append helper0089b4e0. Decompiler falsely marks string-copy as noreturn, hiding
  most of this body; assembly is required for faithful restoration.
- Original checkpoint inventory recreation is separate from revisit snapshot:
  native exported008640xx uses serialized classname/pos/angles/positionFixedUp
  and landmark fixup before entity recreation. Must preserve selected weapon,
  counts, loose weapons/props and rollback behavior, not just mark used origins.
- Journal functions were previously restored but CDirector::Reset currently
  clears the journal on every level and round. Still need native cross-level
  ownership and restart rollback before claiming campaign journal preservation.
- Next requirements retained: all NAV bit meanings and actual consumers, full
  revisit supplies/direct loading/round-retry behavior, complete checkpoint
  item/prop transition, journals and mods/community campaign I/O. Scavenge,
  Survival, Versus and full entity/output preservation goal remain active.


## Revisitable item snapshots connected — 2026-11-01

- Previous turn was progress: arrival-landmark adapter plus actual c4m1/c4m2
  VMF/log evidence. Revalidated current worktree, then restored campaign item
  state paths rather than adding only metadata names or a used-item blacklist.
- Assembly recovered beyond false Ghidra noreturn annotations:
  exported008a64e0/ELF008964e0 gathers17 fixed spawn classes from ELF00cd4c60
  through00cd54df, four prop models from00cd4a60..00cd4c5f, generic weapon_spawn
  and weapon_melee_spawn. Gather helper ELf00896200 classifies kind0=classname,
  kind1=prop model, kind2=configurable weapon, kind3=melee. Corrected record
  detail: entries are0x24 (36) bytes: six floats plus three scalar fields,
  NOT just a position or Hammer ID. Count comes from CWeaponSpawn+144c;
  configurable type uses virtual3cc, melee uses1468 plus entity spawnflags148.
  Map entry is128-byte name plus a vector (0x94 total); groups are0x1c bytes.
- Native008a74d0/ELF008974d0 looks up revisit_source, deletes original item
  population on a found snapshot, recreates the groups at saved transforms and
  returns before density placement. ELF00897df0 ORs spawnflags32768;00897e28
  restores count before Spawn, configurable selection at00897fc8, melee state
  and flags at00897f20. Native table list and bit instruction independently
  checked in new read-only source/binary test.
- Added map-keyed, owning KeyValues snapshots to existing DirectorItemManager.
  SaveRevisitItems reads the current mission's revisitable key and runs before
  OnBeginChangeLevel Reset. History is distinct from map entity handles and
  survives ordinary Director Reset and level string-pool turnover. It owns
  copied class/model/weapon/script names, transforms, remaining quantities and
  melee flags. Empty snapshots are valid, replaced by later captures of the
  same map, and retained after restoration for retries. Destructor and fresh
  nontransition scenario load release history. No Hard Rain/map-name special
  cases: community campaigns use their existing mission metadata.
- RestoreRevisitItems uses revisit_source after map entities exist, both at
  ServerActivate and round recreation. Missing history returns BEFORE removing
  anything, retaining ordinary placement for direct map loads. Found history
  removes native-table supplies, creates saved entries, installs transforms,
  model/selected weapon/count/melee state BEFORE DispatchSpawn, then rebuilds
  manager handles. Newly created template supplies later in the round remain
  with Hammer/VScript owners. No pointers/string_t from the old level retained.
- SDK adapters: CWeaponSpawn is a hidden dispenser with a separate visible gun;
  remaining quantity uses m_remaining, cached weapon ID uses its selected class
  string, melee subtype uses its script name rather than a level-local index.
  Its native restore flag32768 bypasses another density decision. Spawn removal
  already removes its unowned visible gun, so both halves of the SDK dispenser
  are cleaned together. Hidden portable-prop backings already carried through
  SDK carryable proxies are excluded from uncollected physical supplies to
  avoid duplicating carried inventory. Laser supply uses this port's upgrade
  entity owner; no new class stubs or project files were introduced.
- OnMapLoaded now excludes marked-for-deletion spawns when rebuilding registry.
  A developer log uses the native REVISIT source-found message, without hiding
  unrelated console diagnostics or invoking any attachment commands.
- Passed check_revisit_items_source.py: all19 native class names/four models,
  remaining counts/selection/transforms, empty captures, missing-source fallback,
  save-before-reset, replay-on-retry lifetime, pre-Spawn setup and original flag.
  Also passed read-only arrival-landmark, transition state, carryable destruction
  and mode lifecycle checks. Changed-file whitespace check passed. No compiler,
  generated executable, game launch or deployment in this continuation.
- Not yet full native campaign preservation: actual Hard Rain roundtrip/retry
  remains untested in game; checkpoint inventory/loose weapon/prop transfer and
  landmark-position fixup are separate missing systems. Versus's initial-layout
  snapshot timing is still unrecovered (must NOT snapshot depleted first-half
  end state), as are complete native session/campaign-reset ownership, journal
  rollback/cross-map persistence and every NAV attribute consumer. The existing
  game-mode/entity/output goal stays active; static checks do not prove parity.

### Director map journal lifetime and category replacement — 2026-11-01

- Continued active NAV/campaign preservation work without compiling, launching or
  deploying. This is a journal fix, not completion of all NAV attribute consumers.
- Recovered full native ExecuteJournal via disassembly: exported0087eb80 is
  ELF0086eb80. Ghidra incorrectly truncates it after Msg as noreturn. Native
  finds every named target (call0086ec28 ->0066c780), dispatches virtual
  AcceptInput at0086ec80 with empty variant and null activator/caller, then
  removes matching tasks (call0086eca2 ->00881560). Existing port detaches tasks
  before dispatch for reentrancy; this ordering is an SDK adaptation, not proof
  of identical native recursive-I/O semantics.
- Native CreateNewJournal exported0087ed20 / ELF0086ed20 compares categories
  (0086ed83 ->00b6ad80), removes matching old entries (0086eda3 ->00881560),
  then copies active category at Director+0521 (0086edbb). Replaced port's
  append-only category switch with replacement of that category, preserving
  other categories. Copy name before removal/assignment to avoid aliased input.
- Native journal vector is embedded at Director+0508, count+0514; constructor
  initialization atELF00875cc3 and00875ce1, invoked from global static init
  0036596a ->00875710. Journal deletion found in Director destructor, not
  ordinary round reset. Removed unconditional m_pJournal->Reset() from port's
  CDirector::Reset, retaining copied strings/tasks across map/round resets.
  No speculative automatic category rollback or campaign-name special case.
- Actual c4m1_milltown_a VMF creates BarricadedHouses on OnMultiNewMap AND
  OnMultiNewRound; case outputs record blocker:kill and template:Forcespawn.
  c4m4_milltown_b executes that category on both events at0.1 seconds without
  recreating it. Previously Director Reset erased the outward map's journal
  before the return map could execute it. Correct category recreation also
  avoids accumulating incompatible house choices on a retry of the source map.
- Passed new READ-ONLY check_director_journal_source.py against native binary
  call targets/initialization, actual Hard Rain VMF inputs and source lifetime.
  Also passed existing read-only revisit items, arrival landmark and native
  transition state checks. No C++ execution, compiler, build or game invoked.
- Pending: in-game Hard Rain outward/return/retry validation; exact native
  recursive journal execution/consumption quirks; checkpoint loose item/prop
  transfer, initial Versus layout snapshot, and all remaining NAV consumers
  (including bot use of BATTLESTATION). Active full preservation goal remains.

### BATTLESTATION production bot consumer restored — 2026-11-01

- Previous goal turn made concrete journal source changes with binary/VMF
  evidence and passed read-only checks: progress. Continued goal remains active.
- Existing SurvivorLegsBattleStations was unreachable from either production
  legs policy and never read BATTLESTATION. It duplicated main-stack aiming/fire
  and retreated a fixed200 units instead of navigating to a marked station.
- Recovered native collector exported00953b90 / ELF00943b90: traverse connected
  unblocked TEAM_ANY floor/ladder areas only while spawn role has0x140
  (BATTLEFIELD|FINALE); collect0x20 BATTLESTATION areas. A bare station does not
  allow traversal across an unmarked corridor. Reused common surrounding-area
  search with identical default options in existing action owner, no new files
  or VPC registration. Actual candidate selection now reads these attributes.
- Native legs dispatcher ELF009505ce tests0x140;0095062c supplies500 radius;
  compares each station's flow at0095066a against bot flow00950685 before action
  creation00950698..00950760. Its scan timer usesRandomFloat(3,5) at00950513.
  Connected both existing StayClose and MoveOn callers, after their movement
  ownership and rescue-vehicle gates, with a dedicated scan timer each.
- Native selector ELF00942670 waitsRandomFloat(.5,2); no human chooses a random
  candidate. Human branch waits body stillness and sb_battlestation_human_hold_time,
  rejects unblocked/damaging/crowded candidates, uses human-area potential
  visibility and sb_max_battlestation_range_from_human, retaining an existing
  visible station with .5 squared-distance hysteresis (ELF00942c18).
  Existing shared CTerrorPlayer IsStill/GetStillTime supports native body-only
  query. Nearest living human is the SDK team-situation adapter.
- Native full-station helper009525f0 / ELF009425f0 uses integer capacity
  max(1,areaXY*0.00017777778) and excludes own area occupancy. Native float
  atELF00cfb8f4 is1/5625 (75x75); hysteresis float00bebe00 is.5. Existing registered
  convars maxrange750/giveuprange1500/holdtime4 verified from original constructor
  ELF003b36c9..003b3770 and original string data cfbcA4/cfbcCC/cfbd64. No duplicate
  convars added. station pointers are action-scoped, not across level loads.
- Replaced generic retreat/fire loop with real PathFollower/SurvivorBotPathCost
  navigation. Invalid/full/damaging/too-distant stations reselect; off-mesh,
  failed route, Tank arrival and completed defense yield to the parent policy.
  Scripted-event getter reproduces native no-finale suppressed&&!specialRespawn
  or active-finale stage6 predicate (ELF0095029c and00942cb0). Main owns combat;
  legs no longer releases its fire button. Existing player hurry command retains
  SDK priority and yields out of this action.
- Important limits: this is not full native SurvivorBot parity. PathFollower
  route goal currently uses the station center and a1s replan adapter; precise
  native intra-area positioning, pose/crouch/minigun reactions, pace selection,
  complete root priority order, native team-situation leader choice and all
  alternate L4D1 NPC legs policy still require comparison. No runtime proof.
- Passed new READ-ONLY check_battle_stations_source.py: independent native
  instruction constants, original convar strings, collector boundary, occupancy,
  both live callers, movement ownership and absence of legs fire ownership.
  No compiler, generated C++ execution, build, game launch or deployment.
  All other NAV attributes and broader entity/mode preservation remain active.


## 2026-11-01 - map setup, HUD corrections and VScript descriptor repair
- User reported C2912 at CTerrorScriptConvars: its script descriptor macro was
  inside an anonymous namespace. Moved the class/descriptor to global scope,
  leaving event helpers private. The macro explicitly specializes the global
  GetScriptDesc function template, including ScriptNoBase_t. Added a read-only
  lexical scope check; no compiler was run.
- Explicit CTerrorWeapon::Use now calls CBaseCombatWeapon::Use rather than CS's
  event-only implementation. Existing Terror BumpWeapon/Weapon_Equip owns target
  selection, slot replacement, dual pistols and spawn pickup accounting.
- Inspected installed c2m1_highway BSP: OnSurvivalPostIO -> relay_setup_survival
  -> ptemplate_survival ForceSpawn -> survival_props/survival_brush. Barricades
  are authored props/brushes, not invented replacement geometry. Flush zero-delay
  post-I/O work during initial LevelInitPostEntity before engine closes precache.
- Restored original embedded Squirrel event callback bootstrap, typed server
  event dispatch and listener teardown before VM destruction. Registered readonly
  Convars queries and developer() before mapspawn. This restores the registration
  route used by shipped anv_mapfixes; does not claim complete VScript API parity.
- Added env_physics_blocker and env_player_blocker to existing modelentities owner,
  with original box/initialstate/BlockType/input keys, native role masks and a
  matching predicted client collider in c_func_brush. No new VPC files.
- HUD: preserve authored custom controls instead of replacing them by generic
  Labels; Scavenge opponent score labels are second-half-only; unplayed embedded
  half scores stay blank; Survival uses the record icon after gold. Original
  materials/resources inspected read-only; no texture or VMT replacements.
- Scavenge now publishes its normalized one/three/five round limit to rules/HUD,
  uses that same value for winner decisions, and emits native round_end reasons
  9 (half/round), 10 (tied cans) or 12 (match). Removed generic count-as-seconds
  termination: mode Directors own their clocks, including Survival and overtime.
- Passed read-only checks: check_survival_map_setup_source.py,
  check_scavenge_round_limit_source.py, check_retail_gamemode_lifecycle_source.py,
  check_retail_script_template_source.py, check_carryable_destruction_source.py,
  check_retail_mode_hud_source.py, check_survival_results_source.py and
  check_retail_scavenge_results_source.py. No compilation, launch or deployment.
- Still NOT full mode parity: Scavenge match post-round PZEndGame flow is missing
  (native reason12 -> DirectorScavengeMode 008b2f80 -> Director00876e50 ->
  env_outtro_stats.PZEndGame); current RestartRound match-complete branch holds
  results. Native end-game voting/client panel needs restoration, not a forced
  campaign restart. Versus item-layout equality, complete campaign inventory
  transfer, other NAV consumers, all common behavior and actual multiplayer/HUD
  rendering verification remain pending. Do not mark the broad goal complete.


## 2026-11-01 continuation - Scavenge competitive post-match vote
- Previous turn was progress: repaired C2912 and authoritative Scavenge round
  limit/reason publication. Continued after the user reactivated the full goal.
- Supersedes the previous PZEndGame-missing note for Scavenge: match-complete
  RestartRound now enters the native env_outtro_stats.PZEndGame input, creating
  the entity if absent and marking Director scenario ending, rather than holding
  the score window forever or restarting a campaign half.
- Native server ELF00677340: start 12s sv_pz_endgame_vote_period, reset ballots,
  send PZEndGamePanelMsg byte1 and an eight-byte team snapshot. ELF00676d60 counts
  potential/yes/no/finished separately for current survivor and infected roles.
  A fully-voted rejected/tied team before expiry resolves both; expiry resolves
  both regardless of abstentions. Each existing team must have yes>no to rematch.
  Preserved even the original zero-population edge cases in scalar checks.
- ELF00677560 waits sv_pz_endgame_vote_post_period5 after resolution; sends panel
  byte0; result1 calls Director00884a60 (reload current competitive map), result2
  FinishScenarioExit. Implemented same-map reload versus existing DisconnectToLobby
  adapter. No OnOuttroStatsDone event is fabricated for this separate PZ input.
- Existing TerrorPlayer swallowed PZEndGameYes/No. They now reach the first stats
  entity, acknowledge one ballot per eligible human, then publish native stats.
  EHANDLE ballot identity prevents a reused slot inheriting a departed vote.
  Counted players update when disconnecting/changing role. Late-join snapshots
  and immutable resolved stats are explicit SDK adapters; not proven native
  late-join/savegame parity. Save fields/think and timers registered in owner.
- Added CPZEndGamePanel in existing VoteHud owner with existing original
  PZEndGamePanel.res/HudLayout, original state panels, mode artwork and vote boxes.
  Registered all three native usermessages, including their 1/1/8 byte lengths,
  local-HUD hooks, F1/F2 or vote bindings and controller A/B. Uses authored fonts
  and materials; no content files replaced. Each local viewport owns its vote.
  A true single-window native split-screen legend remains to compare.
- Connected vote input to TerrorClientMode (ordinary CHudVote was also missing
  this input route). PZ state takes priority over a stale ordinary vote.
- Restored Scavenge results freeze/invulnerability/hidden HUD using named SDK
  flags; native and SDK flag bit positions differ. Next half's Spawn clears
  actor flags, mode OnRoundStart clears those presentation HUD bits.
- Passed nine read-only checks including new check_pz_endgame_source.py. It
  inspects original datamap handler, native post-round arm, constructor defaults,
  actual comparison instruction bytes, message order, nine decision scenarios
  evaluated from production expressions, input route, slot identity and reset.
  git diff --check passed. No compilation, script/game execution or deployment.
- Full goal remains ACTIVE/unfinished. Native PZ end-game flow is now connected
  to Scavenge but still needs the final Versus chapter handoff; chapter selection
  on double wipes, native matchmaking/lobby preservation, cameras/weapon/ability
  cleanup and exact native late-join/vote rendering need further comparison.
  Broader entity output/NAV, campaign inventory and common infected fidelity and
  actual multiplayer/runtime proof remain pending. Do not mark mode parity done.


### 2026-11-01 - reported PZ compilation errors corrected, broad goal paused
- MAX_PLAYERS_ARRAY_SAFE is declared only by client TerrorPlayerResource.h;
  replaced server ballot arrays with MAX_PLAYERS+1 and DEFINE_AUTO_ARRAY so
  array declarations and save counts agree. RtlpNumberOf errors were cascading
  from invalid array declarations, not a reason to replace ARRAYSIZE globally.
- CountdownTimer in shared/util_shared.h has no DECLARE_DATADESC. Replaced the
  two end-vote timers with absolute float deadlines saved as FIELD_TIME;
  retained the SDK timer's strict greater-than expiry and existing durations.
- Updated existing PZ read-only regression checks; it and mode lifecycle check
  passed, as did git diff --check. No compilation, launch or deployment.
- This targeted repair does not resume or complete the paused broad objective.


## Votaciones: protocolo nativo y politica Terror — 2026-11-01

- VoteHud de Terror registra los cinco protobufs nativos CS_UM_CallVoteFailed/VoteStart/VotePass/VoteFailed/VoteSetup (45..49), coincidiendo con los envios del controlador compartido. No interpreta protobuf como bf_read legacy.
- Respuesta F1/F2 usa Vote Option1/Option2, sin ID legacy inexistente. Contadores llegan del C_VoteController replicado y se filtran por equipo; las votaciones globales usan TEAM_INVALID (-1).
- Reiniciar habilitado por defecto solo bajo TERROR. CBaseIssue conserva permisos/equipos y cooldown, pero excluye warmup y restricciones de matchmaking competitivo CS bajo TERROR. No se sobreescriben opciones del administrador en ejecucion.
- CallVoteFailed distingue deshabilitado, cooldown, transicion, jugador invalido y fallo generico; registra codigo/tiempo en consola.
- Build/link/despliegue Release x64 client_terror y server_terror PASS. Logs: porting/build_validation/vote_native_client_build.log y vote_native_server_build.log. Verificacion en partida pendiente; reiniciar el proceso para cargar las DLL nuevas.


## Manos tras respawn y postura de salto — 2026-11-01

- CTerrorPlayer::Spawn reconstruye viewmodels de superviviente antes del spawn base y restaura el arma retenida al terminar personaje/equipo; SetViewModel vuelve a resolver las manos actuales. Prueba con bloques reales extraidos: ocho muertes/reinicios, arma retenida/nueva/ausente e infectado PASS (check_survivor_viewmodel_respawn.py).
- LocalPlayerDisplay distingue FL_DUCKING del hull temporal de salto mediante m_duckUntilOnGround. El icono no debe representar ese ajuste como un agachado voluntario.
- CTerrorGameMovement::Duck limpia el latch temporal al aterrizar, tocar escalera o perder el hull agachado. Se conserva CGameMovement::Duck y sus pruebas de espacio; compartido por prediccion cliente y servidor.
- Revisados exports Ghidra locales: CTerrorGameMovement/CGameMovement/CCSGameMovement y dump completo. Confirmadas rutas pequenas de CheckWaterJump (server 0x004f8720), PlaySwimSound (0x004f8620), GetPlayerViewOffset (0x004f84c0) y CanStayOnGround (0x004f89e0). Los grupos por clase no contienen una recuperacion completa de CheckJumpButton/CheckForDuckJump; no se afirma equivalencia completa con el movimiento original ni se renombran variables sin evidencia.
- Antes de la instruccion de no compilar, cliente HUD y servidor manos completaron compilacion/enlace, pero el despliegue fallo con MSB3021/MSB3027 porque left4dead3.exe bloqueaba las DLL. Correccion final de Duck no compilada, por instruccion explicita del usuario, quien compilara. Sin despliegue ni prueba en partida de estos cambios. git diff --check PASS.


## Comunes/Tank: persecucion y puertas — 2026-11-01

- Reparadas familias prop_door*/func_door*, animacion de golpes sobre checkpoint cerrado sin habilitar dano/destruccion, y manejo de obstaculos durante LostVictim.
- Eliminado limite accidental de ~3162 unidades en busqueda de superviviente sin rango explicito.
- TankIdle reevalua agresion de evento/modo y acepta OnCommandAttack. TankAttack conserva ChasePath fuera de melee; UpdateCombat permite actualizar roca sin emitir navegacion rival. Defaults de otros especiales conservados.
- Referencias, limites y validacion en porting/INFECTED_PURSUIT_RESTORATION.md. Revision de fuente/diff PASS. Sin compilar/desplegar ni pruebas en partida, por instruccion del usuario. No se afirma equivalencia completa con retail.


## 2026-11-01 - mode publishers, Atrium VM and CS gameplay boundary (ACTIVE)
- User resumed the broad preservation/modes goal and requested removing CS:GO
  gameplay interference; do not interpret shared Source code or class names as
  evidence of CS gameplay. No compilation, game launch or deployment authorized.
- Found the inherited round cleanup using the CS preservation list: deleted
  terror_gamerules and terror_player_manager (runtime-created, not BSP entries),
  while preserving func_brush. Restored the exact 38 names at native server.so
  ELF00f0d0a0..00f0d138 under TERROR; both deletion and recreation use that list.
  This restores publisher lifetime across round restarts and brush recreation.
  It is a source-level cause consistent with reported frozen HUD/results, not
  a runtime proof that every timer or scoreboard now works.
- CPropUseTarget accepts gas if neither item spawnflag is set, as native Spawn
  ELF0051f804..0051f922 does. Installed c2m1/c5m2 points omit the flags. Explicit
  cola-only and gas+cola choices retained. Input-independent Terror HUD Think
  moved from ProcessInput to UpdateHud, avoiding duplicate input-frame ticks.
  Reverted an unnecessary base viewport NeedsUpdate change: the fullscreen
  Survival/Scavenge panels already override it; it was not the root cause.
- Atrium's original NUC line23 calls NavMesh.UnblockRescueVehicleNav. The global
  did not exist. TerrorNavMesh now registers before mapspawn and exposes eight
  native method names: unblock, area ID, area under position, nearest area,
  count, all areas, radius and attribute query. Table keys use areaN. No fake
  success methods were added for the remaining unported API (ladders, paths,
  rays and obstruction/avoidance queries still require restoration).
- Native UnblockRescueVehicleNav sets mesh byte10 (Ghidra0073a190); added mesh
  flag initialized/reset with NAV and consumed by TerrorNavArea::UnblockArea.
  Native00985590 protects RESCUE_VEHICLE areas until explicit override/escape.
  Generic UnblockArea dispatch is virtual only under TERROR. Escape uses this
  port's existing ready-phase helper; exact native escape-state/delay parity
  remains to compare. Physical blockers are never removed by this script call.
- Atrium's unnamed column69 parser failure corresponds to the second `if` in
  our one-line Director scope bootstrap. This Squirrel IfStatement consumes the
  inner semicolon, leaving no end delimiter for the outer statement. Braced
  statements with explicit newlines now separate the bootstrap operations.
- Native CTerrorGameRules vtable at ELFc1bfa8 slot31 ->004f2490 returns f995c0.
  Decoded its 27 C7 absolute float stores at ELF0037648f..00376593. Restored
  view62, standing hullmax71, duck hullmax55, duck view44, width32 and unchanged
  observer/dead vectors on BOTH client and server. Previously these delegated
  to CS:GO64/72/54/46. This corrects collision/prediction dimensions; no claim
  that c1m1 windows have been verified traversable.
- Terror ClientDisconnected now calls generic CTeamplayRules cleanup after
  Director notification, bypassing CS suicide rewards, nemesis, clan updates
  and nonvirtual CS win conditions. Settings use generic identity update plus
  Terror help/FOV settings; identity policy no longer consults CS tournament data.
- Terror GetIntoGame owns its respawn-policy/active-versus-observer decision,
  bypassing CS C4 distribution, escape counts, late-join economy and win checks.
  TERROR CCSPlayer::PreThink retains generic player tick and an existing
  death/observer adapter only; skips CS active/welcome tick, quest lookup,
  domination, idle kick and 1000-unit NAV-place overwrite. These state adapters
  and other inherited player/weapon/movement calls still need native audit.
- New read-only check_terror_round_publishers_and_navscript.py compares the
  actual original preservation table, fallback instruction bytes, four item
  flag cases, shared cleanup predicate, VM order, script separators, dispatch,
  original vtable and all 27 view-vector stores, plus CS bypass call routes.
  Passed, along with existing mode lifecycle, Survival and Scavenge results
  checks and targeted git diff --check. None compile or execute game/scripts.
- Broad goal ACTIVE and uncompleted. Remaining: exhaustive inherited gameplay
  audit, complete NavMesh VScript API, native state-machine/escape parity,
  c1m1 collision reproduction, scoring in actual network snapshots, all other
  output/entity/NAV/mode fidelity and runtime verification. Do not assert that
  all CS:GO gameplay is removed or all L4D2 modes are complete.


## Especiales y escalada — 2026-11-01

- SelectVictim conserva objetivo valido durante preparacion de habilidad. Recuperacion de rutas separada de ResetCombat; assault stuck/failure no borra timers de ataque, saltos de recuperacion solo desde suelo y fuera de traversal. Fallo de ruta reintenta en 0.1s, rutas validas conservan 0.5s.
- Tank rechaza actores y props parentados a actores como obstaculo, suelo inicial y apoyo final de escalada. Guardas en SIBotLocomotion realmente utilizado por TankBot.
- Comunes exigen apoyo real transitable al escalar, rechazan actores/props sujetos a actores y conservan animacion de escalada contra cambios a correr/golpear (incluido el mismo tick en que PathFollower inicia la escalada). Wander/Alert/AmbientMob/LostVictim respetan traversal.
- Revisado lifecycle NextBot y exports nativos; temporizadores de acciones suspendidas conservados para no bloquear reevaluacion. Detalles/limites en INFECTED_PURSUIT_RESTORATION.md. Sin compilar ni desplegar por instruccion del usuario. Revision de fuente/diff PASS, comportamiento en partida pendiente.


## Gore postmortem — 2026-11-01

- ImpactTerrorInfectedCorpse requiere TerrorHighGore antes de agregar heridas/desmembramientos postmortem; impulso fisico sigue independiente. No cambia las heridas recibidas en vida.
- Balas registran huecos proyectados sobre geometria antes del umbral de herida mayor, incluso con contexto del arma predicho. Piezas desprendidas reciben huecos sin generar copias de miembros del esqueleto original. La deduplicacion existente evita duplicar huecos del mismo impacto.
- Explosiones apuntan al punto cercano del hull del cadaver en vez de su origen; conservan radio/caida/oclusion y aportan contexto de impacto. Melee/motosierra conservan rutas predichas existentes, sujetas al mismo nivel alto.
- Revision de fuente y git diff --check PASS. Sin compilar, desplegar o verificar visualmente, por instruccion del usuario. Huecos conservan limite existente de 32 y distancia de proyeccion de 1000 unidades.


## Ammo pack restaurado — 2026-11-01

- CItemAmmoPack deja de ser stub: ID 22, slot 3, hold attack 4s, rellena clip y reserva de primaria finita, consume solo al completar. Cancelacion usa lifecycle backpack y valida superviviente/suelo/estado/municion. M2 empuja.
- Modelos/iconos originales existentes, animacion upgrade pack, sonido AmmoPackUse, progreso y textos ingles/espanol/latam. Entidades weapon_ammo_pack y weapon_ammo_pack_spawn ya registradas; FGD opcional ammo_pack.fgd en ambas carpetas de juego. No se agrega a loot aleatorio.
- Detalles/limites en porting/AMMO_PACK_RESTORATION.md. Sin compilar/desplegar DLL o probar en partida, por instruccion del usuario.


## Melee/motosierra/explosiones postmortem — 2026-11-01

- Melee incluye this como arma explicita en ambos caminos de CTakeDamageInfo, para conservar politica de corte/decapitacion de su script.
- Motosierra cliente usa el mismo abanico 3x3 y fallback hull de 4 unidades que contra vivos, deduplicado por cuerpo y solo en primera prediccion. Conserva oclusion/rango/intervalo.
- Herida de explosion postmortem tiene prioridad sobre DMG_CLUB/SLASH combinados y respeta DMG_NEVERGIB. Motosierra con energia suficiente puede dividir torso usando su bit dedicado, igual que el caso letal en vivo. Melee contundente conserva aplastamiento, no se transforma en cuchilla.
- Gore postmortem sigue limitado a alto. Revision de fuente y git diff --check PASS; sin compilar ni verificar en partida por instruccion del usuario.


## Audio de heridas/desmembramientos — 2026-11-01

- c_infected emite sonidos originales Melee.HitHead/Melee.HitLimb y Blood.Spurt al recibir una herida mayor nueva, incluidos cortes de explosion. Heridas menores usan Zombie.BulletImpact o Blood.Spurt para cortes. Cadaveres usan el mismo helper al confirmar la nueva herida y para impactos pequenos de bala.
- Presupuesto separado por entidad para contacto/rotura (0.10/0.12s), evita que primer perdigon o multiples miembros de una explosion silencien/saturen el audio; limpia handles eliminados y al salir del mapa. No se emite desde draw ni por cada actualizacion de particulas.
- Reutiliza scripts existentes game_sounds_infected_common, game_sounds_player y game_sounds_weapons. Sin assets nuevos. Sin compilar ni prueba auditiva en partida por instruccion del usuario.


## Detalles de audio infectado — 2026-11-01

- Auditoria de nombres explicitos del dump server.so y proyecto: faltaban BecomeEnraged, ClawScrape y HeadlessCough; AttackMiss solo existia para Witch. Restaurados gruñido inicial de persecucion, muerte sin cabeza segun heridas instaladas, zarpazo fallido por evento de animacion y roce sobre obstaculo no puerta.
- Precarga central incluye contactos/gore originales que faltaban. No se crean WAVs ni se duplican sonidos por tick de particulas. Evidencia por funcion/limites en porting/INFECTED_SOUND_AUDIT.md.
- Revision fuente/diff PASS. Sin compilar ni prueba auditiva; cobertura de nombres de especiales no demuestra paridad completa de eventos/timing.


## 2026-11-01 - native death sequence and reported firing/speech regression
- Previous turn was progress (publisher lifetime, Atrium VM and original hulls).
  Goal remains ACTIVE; user additionally reported a runtime firing crash with
  SWeaponShotData -> econ item and c5m1 voice without mouth movement.
- Located exact original player-state table at ELFf1d680: death anim row4
  enter643790/leave640ea0/think64a3b0, wait row5 enter642790/leave640ec0/
  think64a520, observer row6 enter6412a0. Pseudocode addresses add0x10000.
  Restored six-second death-anim deadline (original float ELFbfd950=6),
  zero-velocity dead-body tick, automatic wait->observer on next tick, optional
  StartReplayMode(8,8,target) from native64a520. This path does not consult CS
  freeze timing, input skip, instant respawn, respawn waves or Gun Game.
- TERROR death entry preserves world transform around generic deathcam and
  does not apply CS mp_forcecamera blackouts/headshot post effects. Remaining
  native death-entry bookkeeping/actor animation should still be compared;
  not a claim of full original state machine replacement.
- Original virtual replay slot0x684 at TerrorPlayer vtable ELFd0b6a8 points to
  650c00; inspected real assembly confirms mode4 and two entity bytes, and
  original literal Kill Cam Replay exists (so retained that text). TERROR
  Start/StopReplayMode now send three legacy bytes through Terror's existing
  message bridge, rather than unbound CS protobuf IDs. Added client binding,
  prediction toggle and map teardown/init reset. Per-local-player replay
  presentation and actual engine replay behavior remain runtime-unverified.
- Restored observer preference cl_ideal_spec_mode, default5, USERINFO plus
  SERVER_CAN_EXECUTE, limits4/6 from native client startup ELF3b0fd5/fe5.
  Observer entry uses it rather than CS cl_spec_mode. Terror mode choices
  update that preference; removes CS forcecamera fade from this entry path.
- Reported crash confirmed: shared FireBullet called CCS_GameStats.Event_ShotFired,
  whose SWeaponShotData reads GetEconItemView()->GetItemIndex. Terror weapons
  intentionally have no econ item. Excluded that CS call, CS firing counters
  and firing/penetration achievements under TERROR; did not fabricate econ
  inventory or suppress weapon damage. CSGO branch retains original behavior.
- c5m1 asset inspection: eight original Gambler worldc5m1b WAVs contain 199
  authored VDAT phoneme tags; deployed generic phonemes.vfe is byte-identical
  to installed retail. Existing actor C_BaseFlex viseme pipeline is present.
  These facts do not identify a single proven runtime mouth failure yet.
- Found asymmetric scene recovery: server retries authored text on undecodable
  scene images but client only retried when entry was absent. Client now retries
  missing data/undecodable binary via original VCD with callbacks, and terminates
  text buffers before tokenization. Keeps all non-TERROR logic guarded.
- Audio cache can have playable PCM/header without Sentence(); GetSentence
  previously marked absent permanently. Under TERROR recover missing/invalid
  cached sentence from mounted GAME WAV VDAT once per source, keeping sentence
  lifetime on source. Skips sample chunks using RIFF lengths/padding, validates
  bounds and caps VDAT to1MB, no whole audio read/cache purge/content rewriting.
  No jaw-envelope substitute: original phoneme codes/timing feed existing flexes.
  Whether this resolves user's actual c5m1 case needs runtime evidence.
- Passed read-only check_native_death_lifecycle_source.py (real original table,
  constants, timing boundary, native client registration, protocol routes),
  check_terror_shot_and_speech_source.py (econ call guard, authored recovery paths,
  actual c5m1 WAVs), publisher/NavMesh check and mode lifecycle check. Targeted
  git diff --check clean. No compile, launch, deployment or Squirrel execution.
- Pending full goal unchanged: output/entity coverage and behavioral parity,
  remaining inherited movement/player/weapon calls, complete NavMesh APIs,
  mode/network-score runtime checks and exact c1m1 collision reproduction.


## Fondo de avisos de muerte — 2026-11-01

- DamageRecordHud asociaba label4background a m_records[4], que puede contener premios como compartir adrenalina. Dump client.so FUN_0083a5c0 vincula fondo y alpha al primer registro (indice 0); FUN_0083cd30 confirma nombre del control.
- Fondo ahora sigue visibilidad/alpha del registro principal; Reset lo oculta. Posicion usa padding original respecto a recordlabel4 del recurso y se aplica al label0 de muertes; conserva imagen escalable, dimensiones, esquinas y zpos originales. Recurso original inspeccionado desde VPK de L4D2 instalado, sin modificarlo.
- Revision API Panel::GetPos y git diff --check PASS. Sin compilar ni verificar visualmente por instruccion del usuario.

## Rescue interruption and glow fade — 2026-11-01

- Ground revive rejects attack/shove, stagger, airborne helper, blocked visibility, invalid distance/team before starting; attack/shove and eligibility are rechecked before completion. Real positive damage interrupts either rescue participant, excluding world poison incap decay. Existing StopBeingRevived/StopRevivingSomeone clear both handles, progress, animation and revive_end.
- Medkit/backpack actions cancel when the opposite attack button is pressed, including teammate ammo use.
- Glow fade previously stored the health-pulsed alpha, subtracting the pulse cumulatively each frame. Store the unmodulated fade envelope and apply pulse only to rendered alpha; preserves configured LOS fade and explicit glow disable settings.
- Consulted original server.so_ALL_decompiled.cpp rescue cancellation around 0x009a88xx (revive_end, ReviveMeInterrupted); these changes are targeted port corrections, not a claim of full retail parity. Source/API review and targeted diff whitespace check only; no compilation or runtime validation per user request.


## 2026-11-01 - continuation: Versus event identity and switch boundary
- Previous turn classified as progress: guarded exact firing-crash telemetry
  and implemented authored speech recovery, with no runtime claim. Broad goal
  remains ACTIVE; no compile, launch, deployment or game-script execution.
- Inspected remaining FireBullet econ/stat calls. The removed firing telemetry
  is the only Event_ShotFired call in this shared firing function; the remaining
  tracer/econ lookup belongs to the generic CS MakeTracer implementation.
  Terror clients already override MakeTracer, so did not blindly replace it or
  delete generic damage/penetration behavior without native evidence.
- Server CTerrorPlayer::Weapon_Switch still called the CCS wrapper, which
  executes taunt/weapon-inspection stops and clears bomb-plant duck state.
  Now calls CBasePlayer::Weapon_Switch directly after existing Terror permission,
  incapacitation/capture, viewmodel and carryable checks. Generic Source still
  holsters/deploys, updates last weapon and visibility, resets autoaim and calls
  Terror OnSwitchWeapons. Custom addon non-Terror weapon fallback in that hook
  uses generic Source, not CS item_equip/econ classification and catch animation.
  Did not replace Weapon_CanSwitchTo with generic ammo checks (would change
  empty/consumable weapon selection). Weapon_Drop resolves to generic Source,
  not CS HandleDropWeapon, so it was not changed merely because of BaseClass.
- Original Versus completion ELF008b4914 stores reason5, calls874440 at491f.
  Port used reason0. OnRoundComplete now passes existing enum value5 through
  TerminateRound -> round_end.reason, preserving its scoring commit ordering.
  This restores observable event identity for scripts/listeners, not proof of
  full original scenario-exit timing/transition behavior.
- Decoded native versus_force_start_time constructor ELF003aabf9..003aac40:
  default90, min10 enabled, max10000 VALUE present but maximum flag is FALSE.
  Restored min with no upper clamp, and native flags0/description. Existing
  restart defaults15/10 match original strings at c7b375/d46ade. No fabricated
  maximum. New test checks the actual constructor boolean immediates.
- Inspected native Versus reason5 jump arm ELF00878248 ->8b4c40 (Ghidra8c4c40).
  It has scenario-exit/transition logic beyond this port's second-half return.
  That full handoff remains pending; did not assume a forced PZ vote is native
  for final Versus, since this original arm differs from Scavenge reason12.
- Read-only official-script NavMesh call inventory (loose installed originals
  and project mounted NUC) found UnblockRescueVehicleNav/GetNearestNavArea/
  GetNavAreasInRadius/GetNavArea; existing bindings cover these names. This is
  NOT proof of their complete native semantics or of community-script API parity.
- Added/passed check_native_versus_round_event_source.py: real original reason
  instruction/call target, event propagation, timer flags/bounds and retained
  generic switching route. Existing shot/speech, publishers/NavMesh and PZ checks
  also pass; targeted diff whitespace clean. No compiler invoked.
- Remaining full objective unchanged: all entity outputs and actual fire sites,
  remaining inherited player/movement/weapon policies, native navigation API,
  Versus chapter/final handoff, network-score behavior and actual runtime proof.

## 2026-11-01 - Scavenge refuge, Tank recovery, Versus bars and pickups

- Shared CBasePlayer::PlayerUse still executed the CSTRIKE15 slot-drop branch
  for Terror: it could discard a single pistol before Terror's dual merge, or
  process the pickup twice through Touch followed by Use. Excluded that CS
  block from TERROR; generic entity Use and CTerrorPlayer::BumpWeapon now own
  explicit pickup. Original CS path retained for its own build.
- Original Director enumeration ELF008826e6..008826fc skips null nav areas and
  checks CHECKPOINT bit0x800 on the current area. IsInSafeArea used only the
  campaign initial checkpoint, misclassifying other Scavenge starting refuges.
  Restored current-area attribute check and null-area exclusion. Existing
  Scavenge setup deadline still forces start; the shared leave-area path still
  starts gameplay/event/music once. No invented safe-zone radius.
- TankAttack kept an OnStuck timer after locomotion recovered. Invalidate it
  when no longer stuck; ghost/stagger/get-up states clear it before suicide
  evaluation. Retained native-configured unseen and genuine stuck fail-safes.
  This addresses a concrete premature-death path, not proof all Survival Tank
  spawning/pathfinding failures are resolved.
- Native CVersusModeLevelProgressBar paint (Ghidra008984b0, ELF00888603/0088867f)
  uses DrawFilledRect, minimum fill2 pixels, and HudIcons icon_skull. Replaced
  stretched health/progress textures with that drawing route, disabled the
  inherited ProgressBar border, retained resource geometry/team colors.
- Spawned static weapons restore the spawner transform after Spawn/Activate,
  select a fixed idle pose and invalidate bones before freezing physics.
  Physics-enabled items still wake; no floor snap overriding shelf placement.
  Actual floating-model reproduction still needs in-game comparison.
- Passed read-only check_mode_interaction_regressions_source.py against original
  binary bytes and source routes; existing shot/speech, lifecycle, c2m1 setup,
  mode HUD checks pass. Updated the optional C++ renderer harness for flat fills
  and HudIcons but DID NOT execute it (it invokes a compiler). No compilation,
  game launch, deployment or game-script execution. Full preservation goal
  remains ACTIVE; runtime mode, rendering and pickup validation remain pending.

## 2026-11-01 - Versus second-half chapter/final handoff

- Previous goal turn classified as progress: authoritative changes to +use,
  checkpoint recognition, Tank stuck recovery, score rendering and spawn poses,
  with read-only source/native checks. Broad objective remains ACTIVE.
- Native FUN00507090 reads the selected matchmaking session, increments its
  mission chapter and queries the next mode-specific map. Scenario-exit reason6
  ELF00873747 calls it; no next chapter branches to ELF0087425d ->00866e50,
  the original PZEndGame path. This supersedes the earlier uncertainty recorded
  under the Versus event-identity entry: final Versus does use PZEndGame.
- Replaced the second-half unconditional return in RestartRound with chapter
  resolution or the existing native-backed competitive final vote. Prefer the
  selected campaign and its actual mode order, including addons reusing stock
  BSPs; direct launches can resolve from the current BSP. Retain valid explicit
  nextlevel for authored transition overrides. Missing installed BSP logs an
  error and leaves results rather than incorrectly declaring a campaign final.
- Carry campaign totals/team identity into the next rules instance via existing
  Versus transition cache. First-half swap and Scavenge completion stay on their
  existing routes. No nextlevel requirement after a double wipe.
- Native reason6 next-map branch prepares for four seconds: original constant
  ELF00bfa534=4, add at0087377c. Native helper009abc00 sends reliable ShowStats
  (actual instruction/string checked). The port freezes non-observers, sends
  ShowTransitionStats and schedules the handoff. Think still services this
  deadline while m_bIsTransitioningToNextMap suppresses gameplay updates.
- Added/passed check_native_versus_handoff_source.py (read-only binary/source
  audit); existing PZ, native Versus event5 and transition-state checks pass;
  targeted diff whitespace clean. No compilation, launch or game-script execution.
- Not complete: the intermediate native reason6 round_end event and its exact
  metadata still need restoration/comparison; selected-session chapter updates,
  rematch resets and full runtime transition/network behavior need validation.
  Full output/entity and game-mode preservation objective remains unfinished.

## 2026-11-01 - Native Versus phase5/6 event metadata

- Previous goal turn was progress: restored chapter/final handoff and obtained
  direct native evidence for four-second preparation. Goal remains ACTIVE.
- Compared actual StartScenarioExit instructions, not just truncated pseudocode:
  native event winner0, time0 and empty default message are independent of the
  scenario timer. Reason5 assigns #L4D_Scenario_Restart in a continuation hidden
  by the decompiler's incorrect noreturn annotation; reason6 keeps message empty.
- Added enum RESTART_VERSUS_ADVANCE=6 and local shared event writer in the
  existing server GameRules owner. Restore phase6 round_end after chapter
  preparation or PZEndGame preparation. Correct phase5 payload without invoking
  TerminateRound twice or re-running score commits. Other modes keep their
  existing event routes pending their separate native metadata comparison.
- Audited existing session update route: TerrorClientMode::LevelInit calls
  ClientModeShared::LevelInit, which emits client-side game_newmap; mm_title
  subscribes and updates campaign/chapter. This is source wiring evidence only;
  selected-campaign ambiguity and Steam/dedicated runtime behavior remain open.
- PZ accepted rematch already reloads the current map. LevelInitPostEntity clears
  scores and only restores campaign totals for a nonempty intentional Versus
  next-map cache; the final-vote route does not populate that cache. No new
  duplicate rematch reset was introduced. Runtime proof remains absent.
- Extended/passed check_native_versus_handoff_source.py with actual metadata
  initializer bytes, message assignment, source payload and ordering; existing
  native Versus event5, PZ, transition-state and lifecycle audits pass. No build,
  launch, deployment or game-script execution.
- Remaining native mismatch discovered: first-half reason0 performs one second
  of preparation and changes Director half state before cleanup, whereas the
  port immediately swaps/restarts after reason5. Next step is restoring that
  full phase/state order, not just inventing an extra event. Full entity/output,
  NAV/campaign and game-mode/runtime parity remain unfinished.

## 2026-11-01 - Versus reason0 preparation and refreshed FGD inventory

- Previous turn classified as progress: restored native phase5/6 event data,
  identified actual first-half timing and checked session/rematch source routes.
- Confirmed native reason0 timer1 (ELF00beb0ac, load0087398e), restart message
  and early half-state change00873a07. Replaced the single pending-changelevel
  boolean with explicit NONE/HALF/MAP phases in the existing GameRules owner.
  First-half completion now prepares, marks secondhalf and emits reason0;
  cleanup, team identity flip and respawn wait for one-second expiry. Finishing
  HALF bypasses the completed-second-half advance route and does not toggle
  the half twice. Level init resets the phase; MAP retains four-second handoff.
- Followed native player preparation beyond truncated pseudocode:009aa300
  ->008feb70 ->008feaa0 finds/removes the saved record. Added a small player
  method in TerrorPlayer.cpp/.h that deletes only FindPlayerSaveData(this)'s
  snapshot, preserving other records and current inventory; called before half
  state changes. Existing identity/map-filter adapter parity remains pending.
- Extended/passed read-only handoff audit: original timer/message/state bytes,
  preparation call targets, record unlink route, production predicate evaluation
  for initial/prepared/second-half states and ordering before map cleanup.
  Existing native event5, PZ, lifecycle, transition and interaction audits pass;
  targeted whitespace check clean. No compile, launch or game-script execution.
- Refreshed original installed base.fgd/left4dead2.fgd inventory:443 classes,
  369 direct output declarations,2513 inherited concrete contracts,443 source
  declaration candidates. Global missing names0 does NOT prove entity coverage.
  357 candidates are FGD Targetname-derived OnKilled, while the native binary
  declares that output only on CGasCan. Do not fabricate CBaseEntity::OnKilled.
  Other candidates include unresolved editor/legacy classes and outputs whose
  native owner differs from the FGD inheritance; semantic review stays pending.
- Full output/entity preservation, native record ownership/identity, all mode
  state sequences and runtime/network/HUD fidelity remain unproven. Goal ACTIVE.

## 2026-11-02 - Explosion wound sound build error and native-only output audit

- Previous goal turn was progress (reason0 preparation and refreshed inherited
  FGD inventory). Continued from the current worktree; no compile/launch.
- C_Infected::SpawnExplosionFragments referenced selected, a local variable of
  another function. Replaced it with woundIndex, obtained by FindRootSeverWound
  and validated by BuildDetachedState in this branch. Sound group/kind now come
  from the same catalog record used for the detached fragment. EmitTerrorWoundSound
  retains its three-argument signature; the reported overload error was a
  follow-on diagnostic from the invalid argument expressions.
- Read-only scope/order check verified the validated index before sound and
  fragment emission, and three parameters in the declaration/four call sites.
  Did not execute existing gore tests that invoke C++ compilers/runtime probes.
- Extended audit_l4d2_native_outputs.py to retain every extracted native output
  in l4d2_native_output_source_contracts.json, independent of FGD usage. Joins
  exact datamap owner/name declarations and collects lexical FireOutput/Set
  review locations; these locations do NOT prove ownership, contexts or behavior.
- Inventory result:334 extracted native records,27 exact-owner/name unresolved.
  Unresolved does not mean missing: port class aliases, moved declarations,
  indexed dispatch and conditional source ownership still require review.
  Examples: original CPointPropUseTarget versus port CPropUseTarget; native
  CVersusRandom array versus named port outputs. No blanket stubs were added.
- Python audit syntax, complete record accounting, no behavior-complete report
  statuses, existing native/source output audit and targeted diff whitespace
  checks pass. Full output dispatch/payload/context, entity and mode fidelity
  remain unfinished; goal ACTIVE. No compilation or game-script execution.

## 2026-11-02 - point_prop_use_target native output contexts

- Previous goal turn classified as progress: corrected the invalid explosion
  sound index and added native-only output/source inventory. Goal stays ACTIVE.
- Reviewed three of its27 exact-owner unresolved rows. Native owner is
  CPointPropUseTarget; source owner is existing CPropUseTarget, registered as
  point_prop_use_target. This is a class-name difference, not three missing
  output registrations. No duplicate entity/header was introduced.
- Compared native datamap offsets450/468/480 and actual FireOutput call sites:
  OnUseStarted/OnUseCancelled/OnUseFinished all use target/target, delay0.
  Corrected source player/target contexts to this/this at the actual dispatch
  sites. Retained item consumption, event/scoring paths and action conditions;
  their entire original sequencing/eligibility is still a separate parity audit.
- Read c1m2_streets_d cola door/relays/WhoDidIt consumers and lighthouse counter.
  Native instruction evidence takes precedence over inferred map-author intent.
- Added/passed read-only check_native_prop_use_outputs_source.py against actual
  record offsets and all three instruction call targets/contexts. Existing
  output, publishers/NavMesh and Scavenge results audits pass. Targeted diff
  whitespace clean. No compilation, launch or game-script execution.
- Full output inheritance/payload/fire-site coverage, other native-only rows,
  class/action behavior and all game-mode/runtime fidelity remain unfinished.

## 2026-11-02 - Mounted output trigger ownership

- Previous goal turn was progress: restored prop-use target contexts against
  original calls. Continued original output behavior audit without compilation.
- Reviewed original CPropMinigun/CPropMountedGun output records and actual
  helpers/callers. SDK's shared base owns the declarations, explaining four
  exact-owner inventory mismatches; both concrete classes inherit them.
- Found real minigun trigger mismatch: port used bullet-firing boolean for
  OnFireStart/Stop; native emits from changed barrel speed, reaching positive
  target or leaving full speed toward0. Moved rotary dispatch to existing
  UpdateSpinAndHeat with native predicates/self contexts; a protected virtual
  SetFiring override records bullet state without duplicate base output calls.
  .50cal base output route retained. No new files/classes for production code.
- Verified actual original helpers0053b5a0/0053b5d0 and barrel callsites0053bfd0/
  0053bfab; .50cal start/invalid-operator stop route also inspected. Stock rooftop
  minigun light and bridge finale relay consume these outputs. Full thermal,
  bullet simulation, operator animation, disable/removal event order still open.
- New read-only check_native_mounted_output_source.py passes four datadesc
  records, helper contexts, actual callers and eight production predicate cases.
  Existing output and prop-use context audits pass; targeted whitespace clean.
  No compile, launch/deploy or game-script execution. Full goal remains ACTIVE.

## 2026-11-02 - Wound sound compile report and timed-button dispatch

- Rechecked reported c_infected.cpp:3477: explosion path uses woundIndex,
  validated by BuildDetachedState, rather than another function's selected.
  Bound its TerrorWoundDef locally; EmitTerrorWoundSound receives entity,
  hitgroup and kind. Inspected every declaration/call for three arguments.
- Continued output preservation against native CButtonTimed datamap/vtable and
  actual instructions. Corrected completion to strict time > deadline;
  OnTimeUp(user,this) precedes release, OnUnpressed(NULL,this), auto-disable.
  Corrected external output capitalization to OnUnpressed. Successful scripted
  use calls the base release directly, retaining its separate success callback
  rather than sending the derived cancellation callback.
- Added/passed read-only check_native_timed_button_outputs_source.py; existing
  retail output audit and targeted whitespace checks pass. No compile, game
  launch or script VM execution. Original continuous-use admission/refresh,
  missing-user release, all inherited button behaviors and full game-mode/map
  preservation remain unfinished. Broad goal remains ACTIVE.

## 2026-11-02 - Versus random output selection/replay

- Previous goal turn was progress: corrected timed-button native dispatch order
  and reviewed the reported wound sound compile error. Goal remains ACTIVE.
- Inspected CVersusRandom's 16 original output records and actual Spawn/new
  choice/replay/PickRandom calls. CLogicVersusRandom is the existing source
  owner: these inventory rows are a class alias, not missing registrations.
- Replaced the global HammerID/name/call history with per-instance choice
  vector and replay cursor. The entity is already preserved by Terror cleanup.
  Removed synthetic mode/round/half resets; native input branches on the
  second-half byte alone and records all first-half choices after dispatch.
- Candidate outputs are captured at Spawn, not rebuilt at each input. This
  preserves original behavior with exhausted fire-once outputs and runtime
  connection changes. Missing/exhausted replay warns and selects a fresh
  candidate without extending history, matching the native fallback.
- Added/passed read-only check_native_versus_random_source.py against all16
  native records, actual contexts/calls, replay order and source ownership.
  Existing native Versus handoff and retail output audits pass; targeted diff
  whitespace clean. No compilation, game or script VM execution.
- Full entity restart/save lifecycle, all native/FGD output contracts, runtime
  map/mode fidelity and the broad preservation objective remain unfinished.

## 2026-11-02 - Physics prop Tank-hit output

- Previous goal turn was progress: restored CVersusRandom candidate/history
  ownership and actual selection/replay routes. Full objective remains ACTIVE.
- Native CPhysicsProp OnHitByTank record f44820/member1628 and helper7e0df0
  prove self/self contexts. Actual call55201a lies in CTankClaw after damage
  dispatch and ApplyMultiDamage, gated by its physics-object classifier and
  successful CPhysicsProp cast. It is not a generic damage notification.
- Moved declaration/registration from CBreakableProp to existing CPhysicsProp;
  removed Tank-attributed DMG_CLUB dispatch from generic OnTakeDamage. Added
  existing-owner helper and call after claw MultiDamage for native prop_physics*
  /prop_car_alarm classifier and damage>=1 branch. No duplicate entity/files.
- Read-only check_native_tank_prop_output_source.py passes original record,
  helper operands, actual call ordering/classifier and source owner/fire route.
  Existing retail output audit passes. Native output inventory refreshed.
- Full Tank prop force/scaling, door handling, related damage filters, hidden
  FGD/native output routes, mode/map fidelity and runtime remain unfinished.
  No compilation, launch or game-script execution. Goal stays ACTIVE.

## 2026-11-02 - Script item pickup and player virtual
- Previous goal turn was progress: restored physics-prop Tank-hit output.
- Restored missing CScriptItem/scripted_item_drop in existing item_world.cpp,
  guarded TERROR, with model precache, native MyTouch=true and physics pickup
  output player/item. Native recordf2d940/member1448 and interface thunk6d3530
  prove this event is OnPhysGunPickup, distinct from inherited OnPlayerTouch.
- CTerrorPlayer's one-argument PickupObject hid the base's two-argument virtual.
  Fixed signature + OVERRIDE so CItem::Use reaches it. Successful known-model
  carry now notifies pickup interface for non-CPhysicsProp items; existing
  physical prop direct output remains, avoiding duplicates.
- New read-only script-item record/vtable/thunk/context/virtual-path check and
  existing mode-interaction audit pass. Inventory now334 records,25 exact-owner
  unresolved rows (includes known aliases; not25 proven missing outputs).
- Full CItem spawn/touch/rest fidelity, arbitrary script model carry, all output
  contracts and game-mode/runtime fidelity remain pending. No compile, launch
  or game-script execution. Broad goal ACTIVE.

## 2026-11-02 - Zombie spawner death notification
- Previous goal turn was progress: restored missing scripted-item output owner
  and actual player virtual/callback path. Full goal stays ACTIVE.
- Inspected nine CInfoZombieSpawn records and actual dynamic class-indexed
  dispatch8c4f7d: input activator/this,delay0, before last-spawn handle write.
  Source contexts/order already match. Population selection, failed-spawn
  handle clearing and exact class-gating behavior still require deeper audit.
- Native commentary spawner uses DeathNotice slot104 ->3d1da0 and assigns
  spawned entity owner via slot50 at3d19d6. Native Infected slot50 ->5f2720
  is owner-handle220 setter. Replaced global entity_killed listener/vector
  with original owner/DeathNotice route in the existing owning file.
- Native DeathNotice suppresses EFL_KILLME then emits victim/spawner,delay0.
  Restored guard/contexts; source Infected death reaches NextBot owner notice.
  This avoids depending on global entity_killed, which NextBot death does not
  publish through its normal base implementation. Removed synthetic save array.
- New read-only zombie-spawner record/call/vtable/owner/source route check and
  existing Witch-startle audit pass; targeted diff whitespace clean. No build,
  launch or game-script execution. Special-player owner notice timing, parser,
  all remaining output/map/mode/runtime fidelity remain pending.

## 2026-11-02 - Scavenge explicit item input and unresolved output dispatch
- Previous goal turn was progress: restored commentary-spawner owner/death
  callback and verified all nine info_zombie_spawn records/contexts.
- Audited CWeaponScavengeItemSpawn input recordf50b40 ->8c7300 and output
  OnItemPickedUp recordf50c00/member1470. Native SpawnItem resolves/validates
  weapon class then unconditionally creates a fresh entity, replacing tracked
  handle146c on success. It does not reject because an older item exists.
- Removed that port-only admission check. Explicit repeated input now leaves
  previous item in world and tracks the new item. Reset existing per-item
  pickup latch after creation; automatic ItemThink still checks missing handle.
- New read-only native input/actual instruction/source admission test passes;
  retail Scavenge result source audit passes. Targeted whitespace clean.
- IMPORTANT unresolved contract: native output registration is proven, but
  no native OnItemPickedUp fire site was recovered in this audit. Existing
  source polling/FireOutput is NOT validated by the descriptor or this input
  correction. Did not remove/change it based only on negative direct-call
  searches. Backpointer/callback tracing remains required before parity claim.
- Native SpawnItem also sets item spawn-owner through virtual728, handles
  placement/floor/glow/skin; port parity of these paths and respawn remains
  unfinished. Full output/game-mode goal ACTIVE. No compilation/game/script VM.

## 2026-11-02 - Attached VScript reference integration
- User paused prior output/mode goal, then requested full attached VScript API.
  That new request is unfinished; prior goal not resumed/completed.
- Inventoried650 tabular signatures/hash/lines with binding-name candidates;
  all behavior-pending,470 with no candidate (not470 proven missing APIs).
- Restored native table TraceLine and added real think/inventory/pickup/event/
  physics/client-print/server query functions, Convars writes/client reads,
  six-method EntityOutputs singleton. Existing owners; TERROR guards.
- Native trace b38620 and EntityOutputs descriptors/GetOutputTable/removal
  helper62bcd0 inspected. Original empty-input target matching retained.
- Fixed Terror action unlink predecessor/head logic, with caller deletion
  ownership intact. Confirmed old bug is loss of linked actions, not a loop.
- New core and EntityOutputs source/native checks plus existing publisher/NAV
  and template audits pass. No compile/game/script VM. Full reference pending;
  scope/limitations in VSCRIPT_PRESERVATION.md and generated API inventory.

- Same VScript pass: added ResponseCriteria singleton GetValue/GetTable/
  HasCriterion against native handlersb34a20/b35370/b34970. Uses actual entity
  criteria and original64-byte string copy. Expanded source/native check passes.
  Refreshed inventory650 signatures,467 without name candidates; all behavioral
  parity still pending. Full request unfinished; older broad goal stays paused.


2026-11-02: EMS continuation (preservation goal active).
- Fixed V_strchr compile blocker using available V_strstr. No compilation.
- Added missing ClearGameEventCallbacks and scripthelp_ help registration used
  by shipped ScriptMode_Init. Restored four EMS HUD bindings against existing
  replicated state/client HUD; references released on EndScript/VM teardown.
- Recorded prior native-backed SaveTable/RestoreTable/file persistence work,
  empty-name/recursion guards and remaining parity limits in VSCRIPT_PRESERVATION.md.
- EMS bootstrap, persistence, core VScript and retail script-template source/native
  audits pass. No VM/game execution; full EMS and mode preservation unfinished.

## 2026-11-02 - Destruction render and collision repair

- User reported intact facade plus repeated oversized blocks, delayed lag, and
  CMeshDX8 vertex-buffer lock failure. User explicitly prohibited launching game.
- Runtime destructibles now opt out of brush batching, which bypassed their
  custom DrawModel. Custom geometry bounds, BSP materials and UVs retained.
- Removed per-fragment static GPU mesh allocation/deletion. Cached CPU triangles
  stream through queued-context-compatible uncompressed dynamic batches bounded
  by actual hardware vertex/index capacities and 1536 vertices per submission.
- Added bounded collapse subdivision, volume centroid, exact anchor proximity,
  area-weighted multiple support paths, resting-body freezing and debris budgets.
  Moving rubble no longer invalidates attached-building structural signatures.
- Client/server units compiled and DLLs linked x64 Release. Geometry and render
  route regressions pass. Native VPhysics production collision tests pass with
  48/48 debris bodies stable after20 simulated seconds; no native assertions.
- No game launch or GPU visual validation. See DESTRUCTION_REPAIR.md for limits.

2026-11-02: supplied startup console / chat / pickup fixes.
- Terror client no longer executes server mapspawn (Director is server-only).
- Challenge managed scope uses private bookkeeping name; public aliases kept.
  Fixes delegate lookup of inactive table lacking __vrefs. Added real global
  HasPlayerControlledZombies used by anv_mapfixes95.
- Explicit TextEntry focus/keyboard input and29 translated L4D chat prompts;
  Terror bot names bypass CS fake-name token lookup.
- Successful Terror Deploy cancels pending hide context. Native player handler
  9cde30 ignores AE_HIDE_WEAPON56; removed synthetic first-person hide/show
  from player body animation events and restored that native ignore.
- Six read-only source/native audits pass (details VSCRIPT_PRESERVATION.md).
  No compile, game or Squirrel execution. Full VScript/mode parity unfinished.

2026-11-02: native gascan destruction respawn route restored.
- Gascan OnKilled now queues SpawnItem on its persistent generator with the
  original delay/default20 and this/this contexts, then calls base death.
- Removed arbitrary missing-item/pour respawn polling; explicit SpawnItem
  still replaces only the generator's tracked handle, leaving prior cans alive.
- Native instructions528fcc..5290b4 and convar registration3ad67b..3ad68b
  checked. Extended native/source test +3 relevant source regressions pass.
- Initial cluster population remains provisional; recovered native callers
 863f31 and8a441b identify further Director work. Goal remains active/incomplete.
  No compilation, game launch or Squirrel execution.

2026-11-02: single-cluster Scavenge mutation support restored in existing owners.
- Native cm_SingleScavengeCluster gate, squared-distance nearest-head groups,
  first-half selection history/second-half replay and real generator spawning.
- Native default scavenge_cluster_remove_on_pour1 honored: advancement on pour,
  optional pickup advancement at0. OnItemPickedUp output remains independent.
- Initialize items after mutation scripts; ordinary mode spawns all and uses
  actual total, including0. Removed Scavenge eager initial spawner think.
- Native/source cluster audit plus5 relevant source regressions pass. No build.
- Remaining original announcement, pre-start bonus, exact native lifecycle
  callback, save/load and campaign initialization documented in output evidence.
  No complete mode or runtime parity claim; goal remains active/incomplete.

2026-11-02: native Scavenge accumulated clock and cluster announcement.
- Shared client/server remaining-time formula now subtracts clamped round
  duration from accumulated seconds; removed client0 and server round-count
  formulas. Existing replicated fields drive the client HUD continuously.
- Initial/score/cluster budgets use original script options and convar fallback.
  Gameplay start keeps preparation bonuses. Overtime score clears expired
  budget and restores elapsed duration plus score bonus.
- Newly spawned clusters announce to connected players after1 second before
  adding bonus, matching native connection-state test (not a team filter).
- Removed duplicate Director round countdown. End snapshot precedes the common
  TerminateRound path, which freezes clock AND schedules restart. An early end
  setter would cause that path to return without scheduling; avoided explicitly.
- Six read-only native/source audits pass, including new clock audit and updated
  results timing regression. No compile, game launch or Squirrel execution.
- Exact Director initialization callback, group save/load and native round-end
  setter side effects remain open. Full outputs/modes/EMS goal still incomplete.

2026-11-02: native round-duration storage / end setter continuation.
- Recovered original SetRoundEndTime machine writes after falsely noreturn
  NetworkStateChanged. End setter stores raw end-start in persistent survivor
  team's slot, then max(existing best, survivor GetRoundDuration).
- Restored GetRoundDuration(team), live survivor query while active and recorded
  team query otherwise, plus explicit OverrideRoundDuration(team,time). Existing
  GetVersusTeamFor supplies persistent mapping for competitive modes / slot0 coop.
- Removed per-frame first/second-half duration writes. TerminateRound now calls
  the actual end setter; Scavenge overtime score uses team-aware duration getter.
  IsCurrentRoundActive uses native start!=0 on client and server.
- Native-backed clock audit extended with actual setter stores, SendProp name,
  mapping and production close path. Four relevant inspections pass after final
  edits. No build, game launch or VM execution. Full preservation remains active.

2026-11-02: info_zombie_spawn actual creation/failure dispatch restored.
- Native fixed1..100 cumulative population selection replaces normalization
  for map generators. Population loading no longer clamps or zeroes authored
  weights when models are unavailable. Precache availability warnings retained.
- Distinguish invalid/incomplete population (keep prior handle) from actual
  entity-creation failure (clear prior handle). Successful out-of-range classes
  no longer fire OnSpawnNormal; common dispatch requires actual Infected.
- Native/source spawner audit extended with null-creation branch, indexed class
  guard and cumulative native algorithm. It passes with map preservation checks,
  c2m1 Survival/map setup and EMS bootstrap inspections. No build/game/VM.
- Setup audit's comparison now selects the callback section on both sides;
  separate EMS audit still covers the restored preceding reset/help functions.
- Remaining: original Tank offer flow, exact population subtype/movement and
  special-player death timing, scripted-item movement, complete output/mode
  runtime preservation. Full goal remains active/incomplete.

2026-11-02: Tank offer prerequisite audit (implementation still pending).
- Verified real map input offers original spawned Tank without replacing its
  pointer. Existing immediate random ReplaceTank contradicts native lifecycle.
- Recovered native pending handle190, entry timer178, selection timer184, clear
  and stage helpers, and Tank-specific reversible damage/dormancy suspension.
- Original entry time0.1, selection time4, single-human entry0.01 recovered from
  actual registrations/instructions. Force-offer forces timed entry even without
  multiple humans; source consumable bool helper is not that contract.
- Added reproducible read-only tools/audit_native_tank_offer.py and generated
  logs/native_tank_offer_audit.json. Original call/RTTI/timer assertions pass;
  report explicitly retains3 unresolved lifecycle contracts and no runtime claim.
- No production Tank change in this audit: current MakeDormant destroys think
  state and lacks the original reversible/time-field-adjustment path. Must restore
  that dependency and native lottery/tickets before replacing map input route.
- Full preservation goal remains active. No compilation/game/VM execution.

2026-11-02: reversible native dormancy prerequisite restored.
- Added TERROR-only CBaseEntity::SetDormant(bool). Reuses existing native-style
  RebaseThinkTicks; rebases inherited scalar FIELD_TIME/FIELD_TICK entries with
  original zero/sentinel rules, preserves think callbacks, suspends scheduling
  with EFL_NO_THINK_FUNCTION, saves/restores movement and toggles not-solid.
- SDK MakeDormant retains existing destructive contract; Terror IsDormant also
  recognizes new reversible state. New fields are not serialized into datamap
  (original internal fields have no recovered corresponding datamap records).
- Original flag400000 is NO_THINK_FUNCTION, not EFL_DORMANT or EF_NODRAW.
  No hiding/freezing substitute introduced. All additions guarded by TERROR.
- New native/source dormancy inspection passes; Tank offer audit now records
  primitive restored but integration incomplete. No compile, game or VM.
- Remaining: pending-Tank stage/clear wiring, two-phase lottery, tickets, exact
  bot/physics runtime behavior and full mode/output preservation. Goal active.

2026-11-03: Tank ticket counter/resource prerequisite.
- Original player3088 damage counter is m_tankTickets (native save key and actual
  lottery read86f5b6), not a second abstract survivor-damage score. Renamed existing
  plain counter without duplicating accumulation; AddSurvivorDamage and its reset
  retain capped damage ordering. Added GetTankTickets for real consumers.
- Restored signed16 m_iTankTickets resource property on server and client. Native
  infected-human publication uses counter; infected bots publish-1. Initialization
  and disconnected-slot cleanup included, existing extended player capacity kept.
- New native/source ticket inspection, dormancy and Scavenge results inspections
  pass. Tickets are not yet connected to native entry/selection/acceptance phases;
  reset/save/transfer lifecycle remains open. No build/game/VM execution.

2026-11-03: user priority - redo revive interruption from original, exempt bots.
- Removed earlier broad OnTakeDamage interruption of either participant. Original
  OnTakeDamage_Alive9c7310..9c73e1 targets only a grounded downed survivor with a
  valid human revive owner; excludes ledges, radiation/acid, burn/drown, pure
  poison, null attacker and survivor teams2/4. Damage must actually be positive.
- Restored this scoped rule in the downed-health path after actual damage/pool
  update. Standing helper damage no longer directly tears down both handles.
- User-specific extension: bot victim exempt as well as original bot helper gate.
  Death, invalid rescue state, voluntary attack/use release still cancel normally.
- Native-backed revive policy audit passes, evaluating actual source condition
  across hostile/friendly/environmental/zero/mixed-mask and both bot-role cases.
  Four read-only inspections pass after final edits. No compile/game/VM.
- This supersedes STATUS3002's broad damage cancellation; complete revive/mode
  runtime parity remains unverified. Preserve full active goal after this fix.

2026-11-03: user priority - restore original incapacitated camera behavior.
- Removed synthetic5-degree rendered roll clamp and pre-revive roll fading.
  Base camera now retains the actual predicted survivor_incapacitated_roll20.
- Recovered original ClientMode OverrideMouseInput ELF52b6f0: live incapacitated
  player receives retained independent X/Y offsets, renewed on >=timer deadline.
  Restored in TerrorClientMode with per-local-player state; radial/transition
  input handling still precedes gameplay input.
- Dizzy severity2.0/time2.5 moved from unused server-only variables into shared
  replicated cheat ConVars, matching native client registration. Timer reset on
  local view owner lifecycle; existing third-person/height policies untouched.
- New native camera inspection and revive policy inspection pass. Existing
  compiling shoulder fixture updated to drop removed artificial roll helper,
  but NOT executed (no compilation permitted). No game/visual validation.
- Pending full-goal work retained: Tank stage/clear helper code added just before
  interruption (Director SetTankToOffer/ClearTankOffer, handle, Reset/dtor cleanup)
  is not yet audited/wired to lottery entry or map input. Validate before use.

2026-11-03: user priority - common infected wander speed and smooth movement.
- Ambient path following had overwritten Walk()/shamble speed with the generic
  run/curvature policy. Added a per-path TERROR cap for Wander, Shamble, Alert
  and AmbientMob; mob orders remove the cap. Uncapped chase and required gap
  jump/air speed retain the existing policy. Native walk getter remains75.
- Ground steering now limits acceleration to the requested gait and brakes
  when a Terror bot returns from running to walking. CSGO branch is unchanged.
- MOVETYPE_CUSTOM had advertised per-tick simulation despite NextBot scheduling
  at0.1s. Common Spawn/OnRestore now advertise scheduled movement/animation.
  A networked scheduling horizon (update frequency+slide allowance+one tick)
  supplies a common interpolation floor for origin, angles, cycle, poses and
  overlays. Client refreshes mappings when that interval changes; client-only
  entities and ragdolls keep base interpolation. Server cycle/events still own
  gameplay animation; no extra per-frame AI work or client cycle advancement.
- Read-only native/source audit and numerical 30/60/64-tick regressions pass,
  along with existing native reach/speed/mode audit and scoped diff check.
  No compilation, deployment or launch. Actual visual/network parity unverified.
  Broad map/mode preservation goal remains paused at the user's request.

2026-11-03: user priority - jointeam1, observer target selection and infected observers.
- Explicit team1 joins now enter STATE_OBSERVER_MODE from any prior team,
  cancel autojoin, clear abandoned incap/hang state, dismiss spawn/retake bars
  and release intro camera ownership. Infected human joins also use the full
  observer state before their existing ghost deadline. AFK now enters the state.
- Recovered native spec_filter(any), spec_filter_infected(any),
  spec_filter_survivors(survivor), director_spectate_specials0 and team admission.
  Infected observers can watch survivors; special targets obey the original
  competitive-mode/director exception. Native death-animation target grace and
  reserved survivor bot lock are retained, with null target release allowed.
- Restored client USERINFO|ARCHIVE spec_allowroaming0, replacing the wrong server
  replicated variable. Restored mp_forcecamera0 only under TERROR. Explicit
  restrictions still apply. Next/previous and jump/spec_mode share one policy.
- No valid targets now selects temporary free movement, preserving requested
  chase/in-eye mode and recovering it when a valid target returns. Real FIXED
  intro/finale cameras are preserved. Empty-server initial placement uses map
  survivor/start markers; shared observer speed/eye admission ignores old incap.
- Added original-binary/source audit plus policy matrix; passes with incap
  camera audit and scoped diff check. No compilation/deployment/game launch.
- Exact full observer parity is NOT claimed: native CTransitioningPlayer
  nonplayer targets and reserved BossZombiePlayerBot spectator ownership have
  no corresponding source owners yet. Live camera/HUD/network behavior untested.
  The broad preservation goal was reactivated by the user and remains incomplete.

2026-11-03: The Passing support actors and campaign outro.
- Retail InputSpawnSurvivor (ELF 0x8c59e0) resolves the actor by character after
  spawning. For c6m1/c6m3, resolve the three support aliases by their map spawn
  role, including a forced-cast replacement, and keep absent actors from
  resolving to a playable survivor.
- Audited 8 actor connections and 2 referenced positions in c6m1, plus 30
  connections and 8 positions in c6m3. The maps own the support actors' start,
  battle stations and outro. Separate these points from playable placement
  and honor the replicated support sequence during frozen scenes after intro.
- Credits and stats remain drawable under the cinematic HUD lock. A decoded
  legacy user message with an invalid payload reports its actual name and
  no longer rejects subsequent messages in the same network packet.
- Native/source placement audit and scoped diff check passed. No build, game
  launch or map edits. Forced-cast sequence availability and the end-to-end
  credits dispatch symptom are unverified. The existing music audit still
  expects the variable name pMusic in DirectorSurvivalMode, which uses music.

2026-11-03: user priority - Hunter pounce animation and Smoker capture rewrite.
- Hunter launch selection now persists on the player through send/recv/save
  state. The live flight selects its authored launch and then airborne idle;
  capture takes priority and EndLunge clears only the flight animation.
- ComputeSequences no longer discards a matching special-ability custom body.
  Jump events/overlays cannot restart an active ability or dominated victim.
  Reviewed Hunter, Jockey, Charger, Spitter and Smoker arbitration.
- Rewrote tongue acquisition/flight/contact into the existing CTongue owner.
  Acquisition and extension share the native eye-height/absolute-XY target
  and geometry test. Smoker bot aims at the same height. Flight uses elapsed
  update time, keeps LOS grace, and checks blade interception before capture.
  Capture sets reciprocal ownership before player callbacks; release enters
  its terminal state before callbacks, avoiding recursive teardown.
- Bend stepping tests the actual endpoint once, with surface-normal fallback
  for degenerate deflection. Duplicate coincident bends do not fill capacity.
  Client mouth attachment failure falls back to eye position. Existing
  pull/choke, damage and rescue mechanisms remain the source owners.
- Read actual mounted anim_hunter/anim_smoker MDLs from installed retail VPK:
  verified Pounce_01, Lunge variants, Melee_Pounce and tongue_attack_grab_survivor.
  New source/flight-step audit, spectator/placement audits and diff check pass.
  No compilation, deployment, map edits or game launch. Live capture/contact,
  network animation timing and full original ability fidelity remain unverified.
  Broader output/entity/mode preservation remains active and incomplete.

2026-11-04: user priority - stalled tongue, Hunter flight posture and wall techniques.
- Corrected the previous tongue-flight adapter: LOS loss now continues extension
  during forgiveness instead of returning every update with an unmoving tip.
  Collision still clips the tip, and an obscured victim cannot be captured.
- Restored separate retail target LOS (0x42006081, no-ghost campaign/versus
  filters) and advancing-tip geometry (0x02006003). Launch uses absolute X/Y
  and eye Z; an animated mouth behind a railing no longer blocks a clear shot.
- Smoker AI attack checks now share CTongue's visibility policy rather than
  treating player clips as tongue obstacles. Existing capture/pull/choke/rescue
  state ownership remains in CTongue, TerrorPlayer and TerrorGameMovement.
- Native m_isAttemptingToPounce is now sent/received/saved and initialized.
  Competitive launches select pounce even for an unducked wall kick; campaign
  AI running lunges retain their separate body. Restored horiz_vel/vert_vel
  velocity poses from original instructions and mounted anim_hunter autolayers.
- World contact records its actual plane before the fast-impact gate, including
  ordinary/slow airborne jumps. Repeat-wall readiness bypasses ground charging
  while retaining life/ghost/stagger/suppression restrictions. Capture still
  requires a live lunge. Ground/owner lifecycle clears obsolete contact flags.
- Repeated launch events explicitly select the launch before resetting its cycle;
  a matching ID/previous airborne idle no longer swallows the next wall kick.
  Existing pins have priority over late flight events and velocity posing.
- Source ownership inspection, direct original ELF constants/LOS branch checks,
  mounted Hunter sequence/pose/autolayer inspection and scoped diff check pass.
  No compilation, deployment, native/game/script execution or map edits.
  End-to-end tongue capture and full Hunter/Smoker parity, including all original
  techniques, require game testing. Broader preservation goal remains incomplete.

2026-11-04: shared survivor/special-infected stagger recovery.
- The SDK stagger slot now finishes on sequence completion or its authored
  duration, in addition to the native cycle > .99 check and timer deadline.
  This is an SDK clock adapter: a missed final-cycle sample must not keep
  directional movement active until the six-second infected safety timeout.
- Stagger wish movement respects the existing movement maximum and player
  MaxSpeed instead of replacing both with GetRunTopSpeed. Original ELF
  0x004eb160 scales directional input by player member 0x1ff8.
- Read mounted original anim_hunter/smoker/boomer/spitter/jockey/charger/hulk
  MDLs: all inspected directional shoved sequences have flags 0 (non-looping).
  Changes apply to the shared animation/movement path, not just Charger impact.
- Scoped diff whitespace check and source/API inspection passed. No build,
  deployment or game launch. Actual displacement, timing under prediction and
  complete stun/knockdown parity still require runtime verification.

2026-11-04: continued native CDynamicProp output clock comparison.
- Re-read original ELF7dfd00..7dffb3. Terror completion ignores CSGO-only
  HoldAnimation/AnimateEveryFrame overrides and accepts transition direction
  zero in its debug assertion. Finished goals keep null/self done dispatch,
  random scheduling and default restoration in native order.
- Both preprocessor paths inspected; scoped diff check passed. No compilation,
  native/game/script execution, deployment or map edits. Broader output/entity
  preservation and full modes remain active and incomplete.

2026-11-04: native car alarm output contexts.
- CCarProp start/chirp-start now use car/car I/O contexts as the original,
  preserving !activator resolution. Verified all four typed records and six
  original self/self dispatch sites with a new read-only native/source check.
- Check passed; no build/game/deployment/map changes. Complete car alarm
  lifecycle and broader entity/mode preservation remain unfinished.

2026-11-04: car alarm/chirp clock preservation.
- Restored original duration15, chirp interval3 and chirp duration1 convars
  with native flags0. Separated chirp-end callback from next-chirp eligibility.
- Original constructor bytes/defaults and production consumers checked by
  check_native_car_output_contexts.py; passed, scoped diff check passed.
  No compile/launch/deployment. Complete alarm lifecycle and global output/
  mode preservation remain pending; goal stays active.

2026-11-04: native car alarm output lifecycle corrections.
- Disable no longer prematurely emits alarm-end/cancels its timer. Completed
  alarms remain triggered instead of rearming. Alarm activation ends any
  pending chirp first, with saved SDK chirp state and callback cancellation.
- Verified original Disable body, trigger latch and interruption call order;
  native/source check and scoped whitespace check passed. No compile/game.
  Complete car policy/save lifecycle and broader goal remain unfinished.

2026-11-04: car alarm survivor damage policy/radius.
- Added native custom-damage -1/burn exclusions and original750 activation
  radius convar. Confirmed damage field identity from original datamap to
  avoid mistaking DamageCustom for AmmoType; native/source check passes.
- Tank/Director/ghost/full callback policy remains pending. No build/game;
  complete output/entity/mode preservation goal remains active.

2026-11-04: car alarm Tank damage dispatch preservation.
- Added original separate broken latch and untriggered Tank end-output
  branch, including repeated hits and disabled-car behavior. Broken cars
  no longer accept survivor/chirp activation; pending SDK contexts cancel.
- Native instruction/field/call-context check passed, scoped diff check
  passed. No compile/launch/deployment. Full entity/mode goal remains active.

2026-11-04: original weapon-fire car chirp route.
- Replaced reconstructed bullet-impact swept ray with original weapon_fire
  shooter-radius policy (350, strict inside), delayed .1 chirp and pending
  flag. Saved SDK callback state; alarm/Tank cancel pending chirps, Disable
  leaves them scheduled as in original. Original event registration and
  constructor/default/callback operands verified; native/source check passes.
- No compile/game/deploy/maps. Full car and broader preservation incomplete.

2026-11-04: car activation native virtual-slot identity.
- Confirmed IsBot at originalslot778 and reject bots on survivor alarm
  activation. Slot16c is player identity, not alive; removed extra Tank-life
  restriction from prior reconstruction. Native/source check passes.
- Director panic permission route identified as executing tri-state Survival
  then scripted-event dispatch, still pending integration. No compile/game;
  full output/entity/mode objective remains active.

2026-11-04: Director map-panic acceptance before car outputs.
- Added bool Director route with Survival-first ownership and campaign
  scripted-event acceptance. Car now requests reason1 before trigger latch
  and output, removing its unconditional late StartPanicEvent call.
- Added separate90s map-request timer; reasons1/2 bypass rejection and
  refresh it; custom-finale path retained. Existing3s horde timer preserved.
- Original call/branch/constants and source ordering check passes. No compile,
  deploy or game. Survival internal flags/full modes/output goal incomplete.

2026-11-04: Survival repeated map-panic behavior.
- Removed invented extra mega mob on repeated map PanicEvent while active.
  Native8afd20 returns for active gameplay. Legacy command/info_director
  callers now share guarded start with Director car-request route.
- Native/source check and scoped diff check passed; no compile/game. Full
  Survival, other modes and output/entity preservation remain incomplete.

2026-11-04: car glass alarm-output damage exclusions.
- Parent-car alarm activation now excludes burn and custom -1 for glass,
  matching original7efb6b/7efb71. Base glass damage still runs afterwards.
- Extended native/source check and scoped diff check passed. No build/game;
  complete glass/car and overall entity/mode preservation remain unfinished.

2026-11-04: original car touch eligibility and arming.
- Replaced broad VPhysicsCollision activation with original dominated
  survivor/playercontrolledzombies touch route; Enable/Disable manage saved
  touch callback. Tank break and alarm completion clear it as original.
- Native mode/dominated targets and source check pass; scoped diff passes.
  No build/game/maps. Standing polling/native player route and full car/
  entity/mode goal remain pending.

2026-11-04: original player-owned car standing input route.
- Connected server Terror SetGroundEntity changes to existing OnGroundChanged
  virtual callback. Survivor new-ground car receives SurvivorStandingOnCar
  with player/player contexts. Removed synthetic per-car StandingThink.
- Original AcceptInput string/argument operands and source route checks
  pass; scoped diff check passes. No compile/game. Ground-transition/ledge
  runtime and complete entity/mode fidelity remain unverified/incomplete.

2026-11-04: original triggered_car_alarm gameplay event.
- Car activation now emits triggered_car_alarm with responsible userid after
  map output and end scheduling. Existing modevents schema confirmed;
  original string/key/source-order check and scoped diff check passed.
- Identified separate Director car registry add/remove omitted from source;
  not substituted with this event. No build/game. Full goal remains active.

2026-11-04: cars connected to existing Director forbidden-target registry.
- Native vector+474 identified as shared forbidden targets, not a separate
  car-only list. Typed registry owners now serve VScript wrappers and car
  Spawn/activation. Existing bot consumers see the same collection.
- Native helper calls/vector offsets and source sharing/order verified;
  static check passes. Constructor-vs-Spawn/save/reset timing still pending.
  No compile/game. Full preservation and mode objective remains active.

2026-11-04: refreshed complete FGD declaration inventory and owner triage.
- Read-only audit regenerated2513 inherited contracts across443 FGD classes;
 438 source-index candidates grouped into42 review tasks by new summary tool.
- Report preserves same-name native owners and all entities, input/native
 hashes, branch-indexing limits and explicit incomplete/unverified flags.
- Count consistency check passed. No behavior claim from declaration coverage,
 no compile/game/maps. Full native dispatch and modes remain unfinished.

2026-11-04: user priority - crouch animation and missing model parameters.
- Removed premature IN_DUCK activity switching during physical duck transition;
  visual crouch follows committed hull posture, including blocked unduck.
- Read mounted8 original survivor animation MDLs. Inventory records local pose
  ranges; native cache45c627 confirms missing local dismount/tongue/jockey
  pose lookups. Update formulas/reset/sequence timing still pending, not filled
  with guessed values. Added animation restoration evidence/remaining ledger.
- Source posture check,8-model inventory and scoped diff check pass. No build,
  game/deploy/maps. Complete animation restoration and broad goal unfinished.

2026-11-04: user priority - Charger victim/attacker drift and incap switch.
- Server re-notifies victim at each completed pound, rather than entry only.
  Incap victim variant retains normalized cycle on ongoing attachment instead
  of restarting mid-impact. Client/server phase path shared; damage unchanged.
- Server-only event ownership/source-phase check and diff check pass. No build/
  game. This is an SDK sync fix; full retail/runtime animation parity pending.
- Also retained prior tongue_angle implementation from original formula; model
  cache/reset and active attachment gate inspected. Other poses still pending.

## Auditoria de OnUser1 a OnUser4

- El datamap original de CBaseEntity registra FireUser1 a FireUser4 como
  FIELD_STRING (registros 0xf17360 a 0xf17420) y sus salidas correspondientes
  en 0xf17520 a 0xf175e0, con miembros en 0x304, 0x31c, 0x334 y 0x34c.
- Las cuatro funciones originales en 0x5f1330, 0x5f1360, 0x5f1390 y
  0x5f13c0 llaman al mismo FireOutput (0x62df10) sin valor ni demora, con
  inputdata.pActivator como activador y la entidad receptora como caller.
  El datamap y los cuatro handlers de CBaseEntity del port coinciden.
- Las filas pendientes del FGD no requieren duplicar salidas en clases
  derivadas. point_push y commentary_dummy tienen referencias de registro
  de fábrica en el binario (0x39c918 y 0x3661c1), pero no se encontró
  registro de sus classnames en game/server ni game/shared del port.
  Queda por restaurar y verificar la entidad real antes de acreditar
  herencia y dispatch para esas ocho filas. Las otras seis entidades
  candidatas carecen de literal de classname exacto en este binario.
- Verificacion por datamap, desensamblado y lectura de fuente. Sin compilar.

## Restauracion de commentary_dummy

- Registro nativo en 0x3661c1, datamap en 0xf046e0. La inicializacion
  en 0x3cff10 enlaza al datamap 0xf154a0 de CBaseCombatCharacter.
  El input SetAnimation (0x3d0b20) busca la secuencia y cambia la
  animacion solo si el indice es valido.
- Entidad restaurada en CommentarySystem.cpp bajo TERROR. Tiene modelo
  de mapa, StartingAnim, SetAnimation y seguimiento por pose parameters.
  OnUser1 a OnUser4 llegan por CBaseEntity, sin duplicar el datamap.
- StartingWeapons y la temporizacion exacta de la mirada quedan pendientes.
  La logica de mirada se adapto del port anterior; no es paridad probada.
  Sin compilacion ni validacion en juego.

2026-11-06 PS4 VideoOut presentation path. Tier0 now exposes single-slot linear RGBA8 sRGB registration over native direct memory, VSYNC submission, status with flip tag/count, and retirement before unregister. The diagnostic fills a 720p test pattern on CPU and checks the tagged display flip followed by a blank flip before freeing. The native tier0 strict link and combined GPU memory/localization diagnostic PKG validation passed. Run 20261106-120536-063 failed during host paging allocation before guest entry. Native presentation and Unicode execution remain unverified. Shader execution, engine rendering and full game startup are pending.
PS4 VideoOut now registers two independent linear buffers in one group. The smoke probe alternates two 720p CPU-filled patterns and requires the tagged blank flip before unregister/free. Native compile/link and PKG validation passed (videoout_double_package.log). Run 20261106-120710-546 failed host paging allocation before guest entry. Frame presentation and full engine startup remain unverified.
PS4 backend selection now uses shaderapips4.sprx in both launchers and by default in materialsystem. CMaterialSystem::Connect rejects a missing module/factory before base connection, and an explicit retry releases the old diagnostic name. Rebuilt original material sources and strict-linked/converted materialsystem.sprx successfully (material_shader_select_compile.log and material_shader_select_link.log). Launcher edits remain uncompiled in the full launcher. VideoOut retry 20261106-120618-964 again failed during host paging allocation before guest entry. The shader backend itself and full engine startup remain pending.
PS4 original launcher and launcher_terror now compile and strictly link with real appframework, tier libraries and shared vstdlib/tier0. Both SPRX variants generated by build-launchers.ps1. PS4 uses /app0 as its package base and omits desktop instance-lock paths under the console application lifecycle. Runtime LauncherMain, dependency staging, shader backend and full startup remain pending.

2026-11-09 PS4 real launcher bootstrap. CheckLauncher builds both launcher variants and stages the production inputsystem module under its requested name. The diagnostic eboot preloads tier0 and vstdlib and invokes LauncherMain with -game csgo. PS4 LauncherMain returns the app-system result. The VScript builder compiled 26 original units selected from vscript.vpc, generated init_nut.h from the real script and strictly linked and converted vscript.sprx. The package validated with inputsystem and VScript present. Run 20261109-144749-785 started launcher, inputsystem and VScript and reached VMaterialSystem080 CONNECTION. The required shaderapips4.sprx was absent (0x80020002) and LauncherMain returned -1. Shader backend and full engine/game startup remain pending.
2026-11-09 PS4 linear texture staging. PS4_CopyLinearGPUTexture copies bounded packed rows and slices into a GPU-visible allocation with independent destination pitch and zero padding. Its native diagnostic verifies data placement and rejects truncated source and out-of-bounds destination. Strict tier0 link and diagnostic package validation passed. Run 20261109-144935-220 exited 0 after the allocation/copy checks and the two-buffer VideoOut presentation and retirement checks. GPU texture descriptors, texture sampling, shader backend and full engine startup remain pending.
PS4 StageTextureMip now accepts Source ImageFormat and translates RGBA/BGRA and BC1–BC5 mip dimensions into bounded linear row copies, including partial edge blocks and slices. Host regression verifies 7x5 BC1 rows, zero padding and no writes for truncated input. Native compile/link and PKG validation passed. Runs 20261109-145101-167 and 20261109-145106-601 failed during host paging allocation before guest entry. Texture descriptors, shader sampling and shaderapips4.sprx remain pending.
PS4 linear mip layout now computes aligned per-level offsets, row pitch, depth and allocation extent for Source RGBA/BGRA and BC formats. PS4_StageTextureMip shares its validated geometry. Host checks passed for odd-sized BC1 volume mip chains, overlong chains and overflow. Native tier0 link and diagnostic PKG validation passed. Run 20261109-145233-486 failed host resource allocation before guest entry. Hardware descriptor encoding, GPU sampling and the material backend remain pending.
PS4 GNM submission diagnostic added to CheckGPUMemory. The executable links libSceGnmDriver and submits one PM4 WRITE_DATA packet into a mapped allocation. It requires a GPU-written marker and preserves the backing allocation through process exit if polling times out. Strict compilation and PKG validation passed. shadPS4 attempts 20261109-145432-751 and 20261109-145447-125 failed host memory allocation before guest entry. This is a command processor check. A GPU draw, hardware synchronization for rendering, and shaderapips4.sprx remain pending.
Run 20261109-145509-645 executed the original GNM WRITE_DATA diagnostic and both VideoOut flips in shadPS4, observed the written marker and exited 0. GNM submission then moved into the exported tier0 PS4_SubmitDrawCommands boundary. Host tests verify range/alignment validation before native calls and native error propagation. Rebuilt tier0 and diagnostic PKG passed strict link and validation. Runs 20261109-145555-250 and 20261109-145611-871 failed host memory allocation before executing the new wrapper. Renderer fences, draw pipeline and full startup remain pending.
PS4 graphics submission now has a reusable EVENT_WRITE_EOP encoder with a cache flush/invalidate timestamp event and 32-bit completion token. The diagnostic submits the encoded packet through tier0. Host checks verified packet words and rejection of invalid capacity/alignment. Strict link and package validation passed. Attempts 20261109-145636-849 (previous wrapper), 20261109-145735-488 and 20261109-145753-921 failed host memory allocation before guest entry. The EOP path still needs native execution, and full graphics and engine startup remain pending.
PS4_EncodeGraphicsFence and new PS4_PollGraphicsFence share signal address validation. Poll distinguishes pending, matching token and invalid memory. Host regression passed. Native run 20261109-145904-623 linked the shared tier0 path, observed the EOP token, completed both VideoOut flips and exited 0. The diagnostic submits a fence-only command buffer. Shader draw retirement, sampling and engine startup remain pending.

2026-11-11: The PS4 GNM probe submits WRITE_DATA and EVENT_WRITE_EOP in the same buffer, then requires the payload to be visible after the completion marker before releasing the allocation. Native build and PKG validation passed. shadPS4 run 20261111-003413-074 verified write visibility and exited with status 0 in Null GPU mode. Real rendering and shaderapips4.sprx remain pending.

2026-11-11: shadPS4 run 20261111-003536-364 (GPU isNullGpu: false) confirmed the GNM write followed by a completion marker and passed VideoOut presentation with guest status 0. The presented test buffers were CPU-filled. A shader-backed draw and shaderapips4.sprx remain pending.

2026-11-11: The GNM WRITE_DATA encoder is exported by PS4 tier0 and shares address validation with the graphics fence. The probe now rejects short packet capacity, an unaligned offset, and a write past the requested range before submitting a valid packet. Build, strict link and PKG validation passed. Emulator runs through 20261111-003904-188 failed host backing allocation before guest entry, so the updated probe still needs a successful guest run.

2026-11-11: The GNM probe resolves frame submission completion from tier0 and links the diagnostic executable without a direct GnmDriver dependency. Build and PKG validation passed. Run 20261111-004142-353 failed host backing allocation before guest entry.

2026-11-11: The GNM probe resolves PS4_EncodeDrawAuto from tier0 and checks short/zero-count rejection and three-vertex packet creation. The packet is overwritten before submission until render state is available. Build and package validation passed. Run 20261111-004343-574 stopped before guest entry because Vulkan reported ErrorIncompatibleDriver while creating the instance.

2026-11-11: CheckGPUMemory now submits 256 dwords of native GNM default graphics state before WRITE_DATA and EVENT_WRITE_EOP. Build and package validation passed. shadPS4 run 20261111-004539-616 generated the three-vertex draw packet, confirmed write visibility after the fence and exited with status 0. The draw packet itself was overwritten by the state setup before submission.

2026-11-11: The GPU probe submits default graphics state, embedded shader setup packets, WRITE_DATA and EVENT_WRITE_EOP in sequence. Build and package validation passed. Run 20261111-004753-697 reported shader packet encoding status 0 and write visibility after the fence, and exited 0 with Null GPU enabled. Shader execution and pixel output remain unverified.

2026-11-11: Render-enabled run 20261111-004826-996 stopped before guest entry at host backing allocation. The runner now archives separate draw-packet and shader-packet encoding observations and recognizes the host Vulkan incompatible-driver signature.

2026-11-11: shadPS4 run 20261111-005420-101 executed the three-vertex GNM draw into a 32x32 linear RG32F target with renderer and linear readback enabled. It changed 992 of 2048 sentinel words, observed the graphics fence and exited 0. Native build and PKG validation passed. This is an offscreen draw with driver-provided shaders. The Source material backend remains pending.

2026-11-15: Added PS4_StageGraphicsProgram for bounded uploads of native shader code and GNM address word encoding. PS4_EncodeGraphicsShaders accepts explicit per-stage register records. CheckGPUMemory native build, strict link and PKG validation passed. The draw probe still uses embedded shaders. Source shader translation and the material backend remain pending.

2026-11-15: CheckGPUMemory submits DRAW_INDEX_2 using native 16-bit indices after selecting INDEX_TYPE. The probe also checks program staging and register packet encoding separately. Native build and package validation passed. Render-enabled runs through 20261115-063535-105 failed at Windows paging allocation before guest entry. Indexed pixel readback remains pending.

2026-11-15: LLVM AMDGPU assembles the original graphics_probe_gfx7.s vertex and pixel programs for gfx700. Symbol offsets and relocation-free text were inspected. The binaries still need GNM register metadata and a renderer-enabled execution. LLVM objdump cannot disassemble this subtarget.

2026-11-15: CheckGPUMemory now assembles and extracts the original GFX7 programs on each build, embeds their instruction words and exercises upload plus GNM binding using distinct vertex and pixel entry addresses. Strict link and PKG validation passed. The probe still submits the embedded driver shaders for rasterization pending native program register setup.

2026-11-30: L4D3 Coop/Realism/Versus/Scavenge/Survival integration remains INCOMPLETE. Evidence and exact checks: porting/INTEGRAL_MODE_PARITY_20261130.md. Two actual HUD Scavenge discrepancies against Steam client.so (0x008450c0 and 0x00844370) fixed: timer and progress now use the real survivor-side can score, while the timer's total is score plus remaining and progress retains the authored goal. Original .res controls and rendering preserved. Both source-derived C++ fixtures and selective MSVC Release x64 compilations passed. Real Survival start/end/record/restart, Versus two-half scoring, Scavenge two-half/score/winner/tiebreak, mutation convar apply/restore and vote restart methods executed in deterministic C++ harnesses; these are not full game tests. Full client/server Release x64 builds and 14/14 selected regressions passed before the latest ScavengeProgress correction, which passed selective compile but still needs full client re-link. A user-owned game process (PID 47168 when last checked) blocks safe deployment/runtime; a guard rejected copying to its live game root. Separately staged isolated runtime produced early 0xC0000005 in engine.dll_unloaded/tier0.dll before map initialization. No visual HUD screenshots, audible playback, actual game-round completions or checkpoint/finale parity proved; preserve the active session and concurrent changes.

2026-11-30: Experience correction phase (see appended evidence in porting/INTEGRAL_MODE_PARITY_20261130.md). Campaign defeat event/restart ownership, Character moisture epoch on round_start, native Versus breakdown category visibility, infected observer clock and orator completion callback corrected and checked. Both Release x64 DLL builds EXIT 0 after client/server crawl-cast compatibility fix; 18/18 selected regressions EXIT 0. Guarded primary deployment copied verified server.dll and retail HudLayout block, retained matching client.dll, and backed up changed installed files. Actual Survival c1m4_atrium start, VScript mode query and survival_round_start event PASS with rendering enabled. Full gameplay rounds, visual/audio comparisons, actual bridge dialogue, Boomer collision and ghost movement parity remain OPEN.

2026-11-30: Remaining-defect pass: native-style Boomer secondary ray and per-recipient THEN ALL concept/derived criteria corrections. Two executable source-derived fixtures and one relevant static regression EXIT 0; both affected production translation units compiled isolated MSVC Release x64 EXIT 0. No new DLL link/deploy/runtime claimed. External build briefly exhausted disk/paging resources and user L4D3 PID 45636 is active. Preserved installed files and concurrent changes. See integral parity ledger and integral_remaining_validation_20261130.json. Visual/audio and full-mode runtime parity remain OPEN.

2026-11-30: Spectator layout + user revive/dialogue defects pass. Native Win32 spectator split/Scavenge overlap branch and SpectatorTarget font wired to original resources; ground revive now exempts only bot helper (not bot recipient), per revised user instruction and native ELF branch; dead survivor followup admission/instant comeback/final dispatch fixed while retaining PlayerDeath and orator speech. Three tests PASS plus git diff --check; 4 selected production translation units compile MSVC Release x64; full client/server link EXIT 0, then server relink for added fixes EXIT 0. Guarded initial pair backup and deployment logged; final installed hashes match latest builds. PID 46684 active, no runtime/visual/audio verification this phase. New open validation items: actual revive interruption with human/bot helper and C1M2 Whitaker replies only from living eligible actors. See integral parity ledger and integral_revive_validation_20261130.json.

2026-11-30: AFK admission restored. The native console registration points to ELF 0x991fd0 -> 0x991f30 and current Steam Win32 0x102fc530 -> 0x102fbc00. Both reject playercontrolledzombies modes (ELF helper 0x4f6790 reads that metadata field), count human team 2/3 seats via ELF 0x41dd80 / Win32 0x102512f0 with alive-only=false, and refuse the sole human survivor when no human infected exists. Added equivalent authoritative admission before StopUseActions/ReplaceWithBot in TerrorPlayer.cpp; explicit connected/fake-client exclusions protect port slots. The existing automatic timeout and map input also reach this gate. InGameMainMenu mirrors admission using replicated team resource and engine player info; BtnGoIdle updates on layout/think, and direct menu command rechecks eligibility. This UI is a port adaptation, not recovered native menu code. Existing tooltip/resource unchanged. check_native_idle_admission_executable.py PASS (native bytes, extracted C++ server/client policy, solo/bots/spectator/disconnect/second human/dead human/competitive cases). Both production units selectively compiled MSVC Release x64 EXIT 0; scoped diff --check EXIT 0. Concurrent external cl/MSBuild appeared; no new full link or deployment initiated, no runtime verification. Prior installed DLL hashes remained unchanged at last check. Full restoration remains open.

2026-11-30: Individual pause and last-human AFK now verified in actual primary L4D3 runtime. Recovered native match-session offline detection, preserved authored mode maxplayers and 32 engine slots, removed inherited CS:GO pause toggle for TERROR, and corrected native Versus Paint two-pass skull order and proportional lane spacing. Full incremental Release x64 engine/client/server builds EXIT 0, guarded engine/client deployment with matching server retained, backups and readback hashes verified. Actual Coop offline pause/resume and menu/console/map-input AFK rejection (1 human + 3 bots) PASS; Coop LAN menu does not pause, Realism offline and mutation1 offline pause/resume PASS. All four final owned game executions EXIT 0; first offline test's harness semicolon issue corrected and retried. Earlier c1m1_hotel startup timeout cause remains unresolved. Source-derived pause and four integration regressions PASS, full diff check EXIT 0. No screenshot, audible synchronized A/V, two-human/dedicated runtime or full multi-mode round/campaign parity claimed. Evidence in INTEGRAL_MODE_PARITY_20261130.md and integral_pause_* logs. Full restoration remains OPEN.

2026-11-30: Actual audiovisual, campaign defeat and Survival integration advances. Reconciled prior ghost/HUD client/server deployment and post-deployment ghost lifecycle/two-half diagnostic Versus results. New actual Coop/Realism wipe, single mission_lost, visible fade and restart with 100HP survivors PASS. Actual MP4/BIK client playback, EOF/interruption, six WASAPI captures, decoded-source correlation and master mute/restoration PASS; full visual synchronization/hardware output parity still OPEN. Removed nonnative survival_round_end emission and corrected Survival deferred restart inflating team best by results delay. Two production regressions/selective builds and two full server links EXIT 0; guarded exclusive deployments backed up and SHA256 verified. Latest actual Survival end/restart PASS: both records9.43333 preserved, clock reset0, screenshots final 00:09.43 and restarted team best00:09.43. Current server 4bb404e5792c80be6aefb7411ac414703b3fab96ce73a65ebadeb69f807c67c4; client28ee788073da2f783f141eaa579784055f52980d9d2c21f71501213c3b8298f3, engine b3ed03031ec5ba2e57f45cd6c964dfde40c9ba4566a1bd2c2cebfa83e11696a0 retained. Actual ghost lane measurement port450 maximum/standing71/crouch55; Steam comparison retry pending. Evidence/limitations in INTEGRAL_MODE_PARITY_20261130.md. Full integral parity remains OPEN.

2026-11-30: Paired actual atrium ghost movement found native +speed85/crouch75 caps versus port450 for both. Restored native movement posture calls in SharedTerrorPlayer.cpp/terrorgamemovement.cpp; speed450/friction1.5 unchanged, ghost stamina exemption retained. Native-byte/extracted executable fixture and four selective builds PASS; complete server/client x64 builds EXIT0. Installed hashes already match new binaries (client99c10c3c03afcc396d20d3cf6fe7378b58e95dad0fa7173dacf5fd74583fc076, serverb57cc907907c3c700280da8ed888f5708150d4f8b7e2b384af9a07f349482440); no additional manual overwrite or pre-copy backup claimed. First runtime connection closed; second verified ghost, 11 lane traces, hull71/cap450 but strict reposition failed before posture trials. Third run with bounded reposition retry documented in ledger. Actual HUD captures reveal unresolved differences; not identical state comparison. Full integral parity remains OPEN.
2026-11-30: Final ghost posture runtime retry reached ghost and all 11 matching traces, then player materialized before measurement; bounded reset failed, EXIT1. The latest 85/75 caps are fixture/build-verified, not yet live-verified. Do not infer gameplay parity from the patch or earlier uncorrected samples.

2026-11-30: Weapon/melee follow-up: native Win32 melee origin/aim (0x102fc570, 0x1007a890, 0x103ecc80), four interpolated samples and first-sample initialization (0x103ebe90), inclusive hit-window expiry (0x103ec570), sequence-derived M1 and separate 0.7s M2 deadlines (0x103ec150) and positive combo reset (0x103eb000) reconciled. Removed the extra pre-sweep precision trace; server lag compensation and predicted swing timer added. Backpack M1/M2 admission centralized (0x103c1eb0/0x103c1f30 -> 0x103c1ff0); item flag/timer now require accepted server use action; confirmed full-body action recovery in animstate. Geometry, native deploy/chain-saw, grenade-launcher and backpack executable fixtures PASS. All four production units selectively compiled for both Release x64 DLLs; full incremental client/server builds exit 0, zero errors. Build and installed hashes match: client 0d97672d34194b00201674d1a67a7744ee4b2318677a80146cdafb006757166c, server 1155a76fce60cb0f06dc2cedda6b47869e47a9f81dc10837c7dd2e41bda833f3. Concurrent build installed these files; no additional copy claimed. Temporary owned isolated compiler intermediates removed after disk exhaustion; retries passed. User game process PID 21728 active at last check; no additional launch, actual hit/animation/visual comparison, or exact collateral/hitgroup parity claimed. Logs weapon_integral_client.log, weapon_integral_server.log and check_native_backpack_admission_retry_*.log. Full weapon parity remains OPEN.

2026-11-30: Classic incap HUD and Passing support actor fix. CSurvivorPortrait now queries current VGUI material mapping dimensions instead of cached Bitmap draw dimensions, and only bypasses aspect-fit when the actual image and authored panel are square. All eight mounted/fallback classic incap VTFs are 256x256. UpdateIntroSequence keeps frozen TEAM_L4D1_SURVIVOR actors parented to the replicated CSurvivorPosition marker in the scripted facing path even when the named body sequence is invalid. Reuses a valid idle variant, falls back to body-sequence idle lookup, or holds the existing pose at rate 0; normal and released actors are excluded. Existing authored sequences, speech and weapon action code retained. check_classic_incap_passing.py passes extracted C++ painter/animation tests for client/server (including 100 consecutive updates, valid sequence transition, missing idle hold, release, L4D2 bypass). Four selected MSVC x64 translation units compiled and latest shared source recompiled both sides, scoped diff check PASS. First full server link LNK1201 writing server.pdb; unique TerrorPdbSuffix retry succeeded (0 errors); full client build succeeded (709 warnings, 0 errors). New build SHA256 client 60d8af891cb1156638252dcd11931fd98880fa32e01f50800d2f264d9e96cbab, server 547eadb0a0da8a290e7be37059cc47272c98bcacc8475823f6a4b13a98badd66. Installed DLL hashes remain previous pair 0d97672d34194b00201674d1a67a7744ee4b2318677a80146cdafb006757166c / 1155a76fce60cb0f06dc2cedda6b47869e47a9f81dc10837c7dd2e41bda833f3; no deployment or live verification because user game PID 5200 remains active. Actual visual and map behavior still require a safe runtime test. Logs classic_incap_passing_client.log and classic_incap_passing_server_retry.log. Only owned isolated build intermediates removed to reclaim space; logs retained.
`r`n2026-11-30: Imported actual local Steam L4D1 base/DLC3 HUD corpus (49 resources, 80 material files, 22 weapon glyph definitions; hashes in porting/l4d1_hud_import.json). Five decoded original VFONTs byte-identical to existing TTFs. Native root layout merged by shared owner, legacy [$!LANGUAGE] condition supported, isolated classic scheme and native animation precedence. Health colors/ticks/thresholds restored from original ELF; selection renderer uses original ToolBox glyphs and screenshot-derived box growth, preserves extension icons. Final full Release x64 client build EXIT 0 (672 warnings, 0 errors); scoped diff check clean; guarded installed/stage hashes E929FAF09C65A642CF57334C8DB84CACC65AE531385D25BC1782C1B72F8DAF7E. Existing matching server retained. Original retail screenshots in porting/logs/l4d1_steam_reference. Final live c8m2_subway classic probe PASS (four engine captures: rifle, pistol, teammate incap, host+teammate incap; health/state/model checks before/after, owned process exited and HUD style restored) in porting/logs/classic_incap_ae428249d003/report.json. Earlier cross-style probe captured normal L4D1/L4D2/Arcade and classic teammate incap, but bot revival invalidated full incap matrix. Visual comparison still shows remaining differences in frame glow/weapon glyph extent and health border treatment; not pixel-identical. Other resolutions, all modes and splitscreen not validated.
2026-11-30: L4D1 HUD visual refinement after user rejected approximate parity. Inspected original installed Win32 client.dll 0x1022a1dc..0x1022a37f and inset registration 0x1022a3f0 (proportional_int default 2). Restored single conditional outline, resource inset, effective-health colors and state-colored local scratches. Imported original ScalablePanel_bgMidGrey_glow VTF/VMT (82 total material files now); 9-slice with original holdout resource 16/8 corners replaces incorrect mirrored equip frame. Font ink metrics corrected; rifle silhouette above ammo, pistol glyph enlarged. Glow asset/corner mapping and glyph sizes are visual adaptations, not recovered exact weapon drawing code. Final client x64 build 0 errors, 11 warnings; deployed guarded with matching server retained and backups, hash 92E9EC773C8B6A12344A0FEB0E1F6A99EF8D100BE3650A693AE420E8266724D1. Final real c8m2_subway classic-only probe PASS four screenshots in porting/logs/classic_incap_604dc83de759/report.json, verified states and clean exit. Comparison visibly closer to original but active-frame outer bounds, teammate background/item icons, different scene and full HUD/mode parity remain unverified. Do not claim pixel-perfect. Other styles preserved in source but not rerun this pass.

### 2026-11-30 - HUD styles L4D1/L4D2 continued
- Imported native L4D2 resources, isolated schemes, health/incap materials, spectator layouts and original loading resources. L4D3 main menu retained. Weapon selection uses original HudLayout values and retail outlinegreen/outlinegrey textures via ScalableImagePanel; corner sizing is adapted, not proven byte-exact native geometry.
- Runtime c1m2_streets L4D2 cast: nine captures across styles 1/2/3 and normal/teammate-incap/local-incap states passed (porting/logs/classic_incap_c134ddf605ea/report.json). This run preceded the final outline-material change. Cross-cast classic incapacitation still has visual discrepancies; infected death/countdown and loading parity require real in-game verification.
- Final client Release x64 link succeeded, 0 errors, 107 warnings; installed and runtime DLL SHA256 4DBF83307C44A6DC09C8F6A44AEC687775629B35E405D78E8B0F8054425C0262. Backup: porting/deployment_backup/l4d_styles_frames_20261130_194239. Server DLL unchanged by deployment. Final frame change not visually retested.

### 2026-11-30 - HUD resolution validation
- Physical monitor mode 1920x1080 (Intel display controller); also tested 1280x720. Eight real captures per resolution, L4D1/L4D2 styles with L4D2 cast: rifle, pistol, teammate incap, local + teammate incap. 720p files in porting/logs/classic_incap_bf902ca5f06f; run captured every state but cleanup reporting failed on existing read-only video.txt. 1080p JPEG attempt yielded zero bytes; lossless TGA retry converted to PNG in porting/logs/classic_incap_e8d2882fa900. Retry report success, config bytes restored, owned process exit 0.
- Visual review: overall HUD anchors/scale consistent at 16:9 (e.g. classic teammate bar about 144px at 720p, 216px at 1080p). Remaining common layout defects: classic cross-cast incap art overlaps health background; L4D2 selection glyph/clip count touches upper frame edge and some item icons overflow their frames. Not specific to 1080p. No production layout change or new DLL deploy in resolution check. Harness now accepts resolution/style/pistol/TGA options and skips unchanged read-only configs.

### 2026-11-30 - HUD native styles, cross-cast and mode integration (continued)
- L4D1/L4D2 resource isolation retained; no L4D3 MainMenu replacement or resource2. Verified nine repaired retail VTFs, eleven imported mode/infected resources and four 256x256 derived cross-cast portraits with check_hud_style_assets.py. Derived portraits (Nick, Rochelle, Coach, Ellis) are explicit compatibility edits of retail artwork, not original L4D1 assets. Provenance: porting/resources/l4d1/materials/vgui/hud/l4d1/crosscast_portraits.json. Fixed stale portrait image/tint/background, health panel layering and ghost-panel child visibility on hot style switch. Proportional progress bar border/inset and type-safe controls implemented.
- Survival root/row/fullscreen stale child visibility fixed without resetting snapshots. L4D1 Holdout resources aliased to existing owners. Classic Versus fullscreen uses adapted native compact resources; preserves actual L4D2 scoring, not historical L4D1 health multiplier. Eleven imported mode resources do not by themselves prove behavioral parity. DeathInfected side statistics owner remains unimplemented.
- Native equipment pointer/tint evidence (0085cdd0) and decoded zero-alpha selected atlas regions establish why selected medkit, pipe bomb and pills disappeared. Style2 now uses visible original standalone art, selected tint; font-backed fallback icons fit the original atlas quad. Frame padding 5 proportional units per side from native VTF outline profile and 16/8 mapping; gap +2 units from retail screenshot measurements. Frame layout is evidence-based reconstruction, not recovered exact native routine.
- Selective actual MSVC Release x64 builds: hud_crosscast_ghost_20261130 (7 TUs), hud_modes_glyph_20261130 (3), hud_weapon_alpha_fix_20261130 (1), hud_classic_tab_20261130 (1), all exit 0 and compiler_invoked true. Extracted classic incap/Passing fixture repaired for production API and all cases PASS; native infected, survival identity, Versus paint order and asset checks PASS. Scoped git diff --check clean. Full client logs l4d_styles_crosscast_modes_full.log (671 warnings/0 errors), l4d_styles_weapon_alpha_full.log (11/0), l4d_styles_classic_tab_full.log (36/0). No server rebuild required; installed and build server unchanged 76FFAE41A4DE67505DFFD72F1A9117E9EB1B4ADA4406903906F43F23F1CDE513.
- Guarded client deployments, backup/readback SHA-256 verified: 8439F2DF2A0B9F0AA38C58887147B460EB8F03113132C9029254F2B2173C8582, then 1F187AD9B2AD43894F12E9F932F4E54C3FDA02EC2B89278A18E561C9BABE8C42, then 27D21F4F6B3FD750D42E2DA43101648F37B8023A1BE0C03808B1479621B67E5A (current installed/build/staged). Deployment JSONs porting/logs/l4d_styles_*_deployment.json, latest backup porting/deployment_backup/l4d_styles_classic_tab_20261130_202320. No user-owned process terminated or overwritten while active.
- Real Coop c1m2_streets L4D2 cast 1280x720, both styles: 14 PNGs, active weapon classname and survivor state verified before/after, report classic_incap_a0b1ab6351ee/report.json PASS, configs restored, exit0. Initial harness attempt classic_incap_76c3cff9747c failed because semicolon split VScript; fixed query and reran. Visual review confirmed classic cross-cast art no longer overlays health with orange modern card; observed selected item icon bug and undersized frames, then corrected code as above. Final weapon build 1920x1080 L4D2 cast: classic_incap_b9e57ecd87a3/report.json PASS 14 captures, config restored, exit0; inspected green selected pipe bomb/medkit/pills, ammo inside frame, classic Coach/Nick incap artwork separated from segmented health bars. Not pixel-exact native HUD.
- Owned 720p mode harness PASS 36 captures across Coop/Versus/Survival/Scavenge, verified map/mode/host/team/style, config restoration and exit0. Reports hud_modes_coop_d6befc66aa0f, hud_modes_versus_1701d299d544, hud_modes_survival_dcc623118f57, hud_modes_scavenge_c6f53ab710b3. TAB and Versus chooseteam visually inspected; Survival/Scavenge setup captures, not full round-end/fullscreen results parity. L4D1 predates Scavenge, compatibility presentation only. Mode run used 8439... client. Retail comparison showed classic TAB green health vs native gray outline, missing equipment and campaign subtitle; corrected in TerrorClientScoreBoardDialog.cpp and nested scoreboardsurvivor.res, original gray/white art and outline overlay, native-script equipment glyphs and localized title/description. Glyph font selection is adaptation, L4D2-only equipment coverage incomplete. Latest patch compiled/deployed; final runtime review pending.
- Real heal probe hud_progress_heal_5fd180f4f55e FAIL: after actual damage health65, use action never became active, no verified progress screenshot. Real transition probe hud_progress_transition_0bd5f915f52d FAIL: actual checkpoint open and exit occupied capture succeeded, closing/changing precondition timed out; no actual next chapter arrival. Both owned games exited0 with config bytes restored. New infected state harness and progress/transition harness are syntax-checked, not proof of visual parity. Loading poster, revive, death/respawn visuals, complete round results, all eight identities in both cast/resolution combinations and final scoreboard retest remain OPEN.
- Final installed client 27D21F4...: real c8m2_subway L4D1 cast 1280x720 both styles PASS 14 captures, verified weapon/state readbacks, configs restored and exit0; porting/logs/classic_incap_da7a875149a1/report.json. Visual style2 incap shows original Bill/Francis portraits and health card correctly; no reverse-cast 1080p run this pass. Infected runtime and final TAB visual retest still pending. Restoration remains OPEN.

### 2026-11-30 - Live HUD progress, spectator and chapter transition integration
- Started with matching installed/build client 27D21F4F6B3FD750D42E2DA43101648F37B8023A1BE0C03808B1479621B67E5A and server 76FFAE41A4DE67505DFFD72F1A9117E9EB1B4ADA4406903906F43F23F1CDE513. Exclusive process guard; removed only completed owned isolated compiler intermediate folders to recover space, retaining all logs and deployment backups.
- progressbar.cpp: render native L4D2 progressbar_fill at full authored width under VGUI panel clip; preserve and restore IImage dimensions, leave classic/addon/fallback paths intact. Retail mod_textures.txt atlas rects verified from installed VPKs: L4D1 heal (64,256,64,64), L4D2 heal (128,320,64,64), revive (192,192,64,64) both. Decoded both 512x512 DXT5 atlases with nonempty icon alpha. Registered isolated style1/2 aliases with existing fallback. No procedural replacement art.
- TransitionStats.cpp/h: hide stale children absent from style resources, including nested panels; invalidate style/scheme/layout on hot change while retaining chapter snapshots and existing panel ownership. TerrorSpectatorGUI.cpp: native survivor ready countdown controls from actual replicated state; preserve beep latch during layout reload. ghostpanel.cpp: clear stale spawn controls/text during reset and scheme changes. DeathPanel per-life stats remain OPEN: separate native KeyValues class/damage/counters payload not replicated by port; no fake stats. Native death lifecycle preserved (ELF row4 think 0x64a3b0, six-second float at 0xbfd950; row5 0x64a520 enters state6).
- Actual selective Release x64 compilation PASS for progressbar (hud_progress_crop_20261130, hud_progress_atlas_20261130), TerrorSpectatorGUI, ghostpanel and TransitionStats (hud_spectator_transition_20261130); check_native_infected_hud.py, check_hud_style_assets.py and check_native_death_lifecycle_source.py PASS; scoped diff check clean. Full client Release x64 TerrorNoDeploy=true link 165 warnings, 0 errors, exit0, porting/logs/l4d_styles_progress_spectator_transition_full.log. Installed/build/staged client SHA256 5E85C696AE90CB8261AFDD003B7ECF6DF6D804853254AFFFA49CC3E4BD0747E8. Server unchanged. Deployment record porting/logs/l4d_styles_progress_spectator_transition_deployment.json and backup porting/deployment_backup/l4d_styles_progress_spectator_transition_20261130_203613. Guarded copy only, no user process termination.
- Previous 27D21F4 client: classic_incap_ff872a66e4c8 report PASS 14 real 1080p L4D1-cast captures at styles1/2 (normal, pistol, throwable, medkit, pills, teammate incap, host+teammate incap); actual states and weapon verified, config restored/exit0. hud_modes_coop_c1ca17da9e65 1080p mode probe PASS 9 images; reviewed classic TAB combined title, subtitle and gray health artwork. Gear glyphs not demonstrated because no gear equipped.
- On 5E85C696 client: genuine self-heal at both 720p (hud_progress_heal_333311d3baa8) and 1080p (hud_progress_heal_2530a42abf2a), both styles, actual attack bit1/action1/duration5/owner and target host, health65->93 and58->91, action resets; config restored and exit0. Reviewed 720p white classic and cropped yellow modern bar plus original medkit icons. Earlier hud_progress_heal_a07c59e1e3f6 failed because active weapon pistol; corrected separate give and slot4 selection + ground readback. 1080p images captured/state verified, visual review not yet completed. Receiving revive 1080p hud_progress_revive_09ca4ea5e520 failed: actual host incapacitated but no bot revive owner/duration. No fabricated use action.
- Authentic checkpoint transition 720p PASS: hud_progress_transition_9ab49e86288e/report.json. Earlier probes isolated door jam, then exit occupancy loss, then insufficient distinct NAV centers. Actual BSP model18 bounds (-7720,-4800,384)..(-7192,-4592,624), hinge (-7504,-4584,438), actual NAV232687 450x175. Test-only SetOrigin to four separated interior points with native GetZ, last area/attributes verified. Real Close input, door0/open false/changing true/exit occupied true. 25s test-only chapter pause; rejected near-black initial TGA, then actual style1_transition_retry1.png and style2_transition_hot.png during transition and destination.png after real c1m3_mall arrival, Coop host team2 health100; config restored/exit0. Visual review found overlapping classic tip/header and modern chapter Label placeholder; functional PASS not pixel parity. Prior hud_progress_transition_1849b59fd3af reached changing but aborted on near-black capture. No forced changelevel or synthetic game-state flags.
- Actual 720p infected initial matrix hud_infected_6ca33d0f06c7: both styles ghost and materialized TGA/PNG with before/after state, real death and respawn observed. Death state4 reservation ~5.1s legitimately expires before native six-second deathcam, so no state6 death screen capture; both processes exit0/config restored. Harness now adjusts real z_ghost_delay_min/max only inside owned session, restores originals, and rejects too-short effective reservations rather than altering native lifecycle. No production timer change. Remaining: per-life death stats, full results/ability-specific parity, all portraits/gear/resolutions and loading poster visual parity. Restoration OPEN.
- Actual longer-reservation infected matrix PASS 720p both styles on 5E85C696: porting/logs/hud_infected_7de227aa3dff/report.json, eight state-verified captures including ghost, materialized, YOU ARE DEAD/countdown, respawn_ghost. Test-only z_ghost_delay_min/max=80, population-scaled reservation ~19.87s; native state6 observed, actual death countdown visibly rendered in both styles, actual respawn, config restored and exits0. No server timing patch. Separate per-life DeathPanel, class-specific ability animations and 1080p infected matrix remain OPEN.
- Visual inspection of 1080p modern healing frame also confirms unclipped icon and cropped native yellow progress texture. This is not an exact retail pixel comparison.
- Follow-up TransitionStats.cpp/h: cache localized NextMap wchar caption across ApplySchemeSettings and preserve parent-applied tip bounds during nested scheme load. Selective MSVC x64 actual compile hud_transition_header_20261130 PASS; full Release x64 TerrorNoDeploy=true link EXIT0 (95 warnings, 0 errors), porting/logs/l4d_styles_transition_header_full.log. Guarded deployment: installed/build/stage SHA256 35798445EFB58AA51AA1BDFD0509A22B9881C3701F2CF0B17C2E7A5C4D56EFC5, server unchanged 76FFAE41A4DE67505DFFD72F1A9117E9EB1B4ADA4406903906F43F23F1CDE513; backup porting/deployment_backup/l4d_styles_transition_header_20261130_205420 and porting/logs/l4d_styles_transition_header_deployment.json.
- Final actual 1080p transition PASS porting/logs/hud_progress_transition_5348020718eb/report.json (four captures, real close and arrival c1m3_mall, exit0 and configs restored). Reviewed style2_transition_hot.png: correct localized next-map caption preserved, no Label placeholder. Reviewed style1_transition_retry1.png: tip still overlaps header despite bounds correction; not visually fixed. Classic statistics portrait/art and tip layout still need native parity work. No claim of final complete restoration.
- Human-helper revive probe hud_progress_revive-helper_a633dfeb3f15 FAIL: genuine bot incap, then bot recovered (1HP) before confirmed reciprocal human revive ownership and active progress; readback at 25.2667s owner/target false, duration0, distance60. Earlier console command argument clamping and a setpos into world were logged. No valid revive screenshot or attribution claimed. Owned game exited0, config restored. Harness is present for a more controlled retest, not evidence of revive parity.
- Final exclusivity check found no game/build processes. Installed, staged and built client hashes all 35798445EFB58AA51AA1BDFD0509A22B9881C3701F2CF0B17C2E7A5C4D56EFC5; installed server unchanged. Final scoped git diff --check and Python AST checks below. Overall restoration OPEN: classic tip/hero presentation, actual receiving/helper revive, per-life death stats, full class ability and end-of-mode results, equipped classic TAB glyphs, remaining resolution/cast matrix and loading-poster parity not closed.
- Final scoped diff check PASS; final Python AST PASS using utf-8-sig (initial AST read with utf-8 exposed existing BOM, not an executable syntax defect).

### 2026-11-30 - Transition tips, native Survival results and infected ability HUD (OPEN)
- Reconciled shared workspace against installed 35798445EFB58AA51AA1BDFD0509A22B9881C3701F2CF0B17C2E7A5C4D56EFC5 and unchanged server 76FFAE41A4DE67505DFFD72F1A9117E9EB1B4ADA4406903906F43F23F1CDE513. No destructive git operations or user-process termination.
- Real human-helper revival PASS: porting/logs/hud_progress_revive-helper_e6c4218f6ef6/report.json, 1280x720 both styles; actual +use button mask32, grounded, reciprocal owner/target true, matching 5-second progress on host/bot and identical starts (20.6667/32.6333), then target alive, incap false, owner/target cleared, duration0, health1 (temporary health system). Both PNGs reviewed, cleanup config_restored true/exit0. Supersedes previous failed attribution attempt; receiving-revive and 1080p not yet proven.
- TransitionStats.cpp/h now preserve original classic TipPanel parent anchor xpos4/ypos r50/wide500/tall100 and reassert during PerformLayout and OnThink after deferred layout. Imported exact retail nested resource/ui/tippanel.res for both styles, SHA256 6169ca652e57b2f9f03fe6e1bc5e449e9cdec9eab3fb309c92c7b442530a60f1 (L4D1 loose) and c52d323676a79fc682646d8c89faa996bbd9d72ae82db4a6211cb9bc2f6a4ac6 (L4D2 VPK). Manifest hud_transition_tip_import.json. Previous valid actual chapter change remains evidence only for older client; new overlap fix needs visual retest.
- Real Survival results PASS on preceding client: porting/logs/hud_mode_results_survival_1359db7fcd8f/report.json, actual survival_round_start and genuine wipe, start13.2333/end22.4, team/personal records 9.16667 seconds, both-style TGA/PNG, real restart and record retention, config restored/exit0. Visual comparison against L4D1 retail survival_death.jpg found unresolved HoldoutScoreboard tokens, wrong timer/scoreboard fonts and normal death banner obscuring timer. SurvivalModeScoreboard.cpp now resolves native scheme aliases for rows/results; classic survivalmodescoreboard.res maps four obsolete localization keys to existing Survival equivalents, updated hud_mode_additions.json with exact compatibility mapping and installed hash. TerrorSpectatorGUI.cpp suppresses normal survivor death banner only when actual fullscreen Survival results owner is visible. SurvivalTimerHud.cpp retires stale children and binds native font aliases, original Holdout layout imported with owner/animation-compatible names and localized KeepGoing; three stock VTFs and isolated VMTs installed. Seven file hashes in hud_holdout_timer_import.json; staged originals/adapted files under porting/staged_l4d1_survival_timer. Original resource SHA256 1108b939010aa7d436a90906a0ea9020ee6d10cbf91549d729418f202571df92. No scoring or timer gameplay change. Corrected visual results need retest.
- abilitytimerhud.cpp/h: verified both retail AbilityTimerHud.res byte-identical and shared PZ_charge material bytes; native Win32 1028b430 Charger returns pz_charge_charger_charge, 10293650 applies shared state tint to icon/meter, 10293460 direction1. Implemented those changes, transparent ring background and stale class/progress reset/rebind on live scheme change. Independent native suppression-state parity and actual ability-specific execution remain unverified. DeathPanel per-life statistics still has no validated payload producer; kept hidden instead of displaying sample counters.
- 1080p infected probe hud_infected_c77382535a1b/report.json FAIL: real ghost captures for both styles but no valid materialization location; no claim of death/respawn parity at this resolution. Prior 720p cycle remains valid. No gameplay state fabricated.
- Scavenge result probe hud_mode_results_scavenge_633b64808d20/report.json FAIL: actual auto-start at8.2, first half ended68.0333 with 30.1667 remaining after wipe; harness incorrectly required manual setup and non-native events. New probe_hud_mode_results_runtime.py accepts auto-start clock, real round_end event reason/score/time, roster and committed halftime/match readbacks, genuine second-half team flip; added optional Versus genuine wipe case. Syntax PASS; revised Scavenge/Versus runtime pending. New probe_hud_loading_runtime.py uses owned HWND capture during actual synchronous map load, style/map readbacks, exact dimensions and hashes, syntax PASS; loading candidates need actual launch and visual classification. No fabricated results or synthetic NetProps writes.
- Real selective MSVC Release x64 compiler_invoked=true and exit0: hud_tip_final_20261130 TransitionStats.cpp; hud_ability_results_20261130 TerrorSpectatorGUI.cpp, abilitytimerhud.cpp, SurvivalModeScoreboard.cpp; hud_holdout_timer_20261130 SurvivalTimerHud.cpp. Scoped git diff --check PASS. check_hud_style_assets.py now verifies tip and Holdout manifests; resource/VTF, infected native materials, Survival ownership and Scavenge native animation/scoring fixtures PASS. Updated stale Survival fixture to assert LoadSurvivalPresentation delegates actual LoadTerrorControlResource and retires stale children; no deleted functional assertion. Python syntax PASS for two new harnesses.
- Full build attempt with TerrorNoDeploy=true was BLOCKED by concurrent link PID14972 and MSBuild nodes (11). Another task built and installed client at21:08:39: build, live and staged SHA256 all BC361DEBA6E1F4040E6721A7E9965F1007BC013EA5DBB5BF129FD518DF58B067, 23177728 bytes; server build/live still 76FFAE41A4DE67505DFFD72F1A9117E9EB1B4ADA4406903906F43F23F1CDE513. Do not claim this concurrent build/deployment or its backup as ours; no independent full link log or backup attributable to this attempt. No copy or overwrite by prime. Idle node-reuse processes left untouched.
- Post-concurrent-build 1080p transition test hud_progress_transition_f228761c958d/report.json FAIL with no captures/samples: State precondition timed out, cleanup quit timed out after10s, owned PID12032 exited1 and config_restored true. Windows PowerShell emitted 0x800705AF paging file too small loading System.Transactions.dll while game active; disk free 268435456 bytes during test. After owned process exit disk free 1467359232 bytes, no game/cl/link/lib process remained. Memory pressure and limited disk are concrete environment blockers, not proof of a transition rendering defect; no further runtime started in that condition. No user process killed or persistent graphics config changes. Remaining OPEN: final visual validation of latest tip/Survival/ability patches, new full build provenance or safe guarded deployment if needed, real Scavenge/Versus end results, loading poster, death stats payload, specific abilities and remaining cross-cast/resolution matrix. Do not claim overall parity.
### 2026-11-30 - Classic transition and death: retail screenshot comparison and fixes (OPEN)
- Fresh installed retail L4D1 comparison at 1280x720: l4d1_hud_corpus_1f3620c097/report.json (actual subway -> sewers, checkpoint_closing_006.jpg and transition_contact.png reviewed; one clock, gray outlined bars, local last, illustrated tip, no top-right spinner during live awards). Retail client SHA256 5b43ece7cd0ab24f77386bf678f9581f07589a85b921e389e6399f59aabd7cfb. Fresh death-only corpus l4d1_hud_corpus_61bfa7927c/death.jpg reviewed: native footer; death_spectator.jpg was already restarted gameplay, excluded. Prior native Survival death reference retains footer. Fresh prepatch port hud_progress_transition_4739e6445403 success on BC361DEB...; visual four-clock atlas, green bars, no tip illustration, blank cross-cast hero, local first, red spinner.
- Installed 32 isolated style1 resources with guarded installer porting/tools/install_classic_transition_art.py; exact CRC-checked original clock/tip VTFs, remapped VMTs, adapted classic row RES and 27 retail localization files with scoped tokens. Manifest porting/hud_classic_transition_art.json, backup classic_transition_art_20261130_213952. Added resource manifest validation. TransitionStats: dedicated original UV aliases, real tip selection, local-last footer separately from awards ranking, hide dead HP, gray outlined material path, live classic spinner/label hidden (synchronous stage retained), cross-cast portrait fallback. Fallback paint bug identified by inspecting ImagePanel::PaintBackground and corrected; no fake artwork. L4D2 cast portrait adaptation is not retail L4D1 artwork.
- TerrorSpectatorGUI: native manual row owner, actual player state/health/avatar, real local dead gate, native info square from iconsheet (128,192,64,64), original localized friendly-fire tip, local last, dead portrait/name dim, hide dead health. Local/team normal HUD suppresses only while classic death footer owns presentation. Modern spectator and normal teammate death art retained. Dead tints are visual estimates; Survival fullscreen footer remains admitted, its new runtime visual retest pending. HealthPanel: authored monochrome SurvivorStatsHealth path now uses classic 2-unit inset, original bed/outline/white fill, actual HP, no duplicate outline panel, normal color path preserved.
- Selective MSVC actual Release x64 checks hud_classic_transition_death_20261130 (5 TUs), hud_classic_row_outline_20261130 (3), hud_classic_hero_paint_20261130 (1) all compiler_invoked true/exit0. Asset, native dead, infected, Survival, Scavenge, incap/Passing, checkpoint dispatch tests PASS; scoped diff check clean before hero one-line followup. Full client links with TerrorNoDeploy=true: l4d_classic_transition_death_full.log 235 warnings/0 errors; l4d_classic_row_outline_full.log 65/0; l4d_classic_hero_paint_full.log 28/0. Guarded deployment hashes 25836BC30A5B96F76A088C430FE6460696B193D932F5C86D75D403EBE275D66C -> 204FD75C19B600213C8F6799F435937E516E8CCD74303387D6FD162BDE07B75E -> F0900971AE544F957B61512AE352626EBF1F13E0D4704E5D878AFA85D1B72A30. Live/staged/built readback match; server unchanged 76FFAE41A4DE67505DFFD72F1A9117E9EB1B4ADA4406903906F43F23F1CDE513. Deployment JSONs l4d_classic_*_deployment.json and verified backups classic_transition_death_20261130_214319, classic_row_outline_20261130_215206, classic_hero_paint_20261130_215525.
- Initial new transition probe c9c19bdc4214 failed because actual automatic close occurred before optional open capture, not a HUD failure. Updated probe to arm real 40s delay/style before warp and handle observed actual close, strict pending state and arrival remain; report records DLL hashes. Next hud_progress_transition_4f61c7b0de3b PASS (204FD...): actual Close, style1 and hot style2 transition, actual c1m3_mall destination, exit0/config restored. Visual clock one face, illustrated tip, classic gray inset bars and local last, no extra spinner; cross-cast hero still blank at this build, fixed in final F090... .
- New owned actual death harness probe_classic_death_runtime.py: no synthetic death state, real damage/kill, four roster/player/model/HP checks, style1 -> 2 -> 1, TGA/PNG hashes/config bytes. classic_death_fab4f1877b43 PASS on 25836..., Bill dead and three teammates 100HP, native footer visible, but gray fill lacked inset and developer text overlaid top. Followup classic_death_2ad65f4bc381 PASS on final F090..., Louis actual dead HP0, Bill/Zoey/Francis 100HP, all style captures verified readbacks, config_restored true, no errors. Reviewed style1_dead.png, style2_dead.png, style1_dead_return.png: native footer anchors, outlined gray bars, dark fourth card DEAD/no bar, info tip, clean banner (developer off); classic footer correctly disappears in modern style and returns. Different spectator scene/characters and rescue message; not pixel-exact. Native avatar smaller, portrait tint approximate. Report visual_verified flags are harness defaults, this note records manual review.
- Final transition hud_progress_transition_656387d4aa16/style1_transition.png reviewed: actual cross-cast Rochelle portrait now visible, single clock, correct gray bars, local last and illustrated advice. Final report/exit still to reconcile. Remaining OPEN: actual final 1080p affected-layout comparison, all casts/award categories, exact original clock animation, background blur/brightness, avatar/tint parity, full mode/results/loading and infected ability/death stats matrix. No changes to main menu, scripts/gameplay, user-owned process or server DLL.
- Final F090... transition report hud_progress_transition_656387d4aa16 PASS, actual destination c1m3_mall, configuration restored, exit0; reviewed both style1 and style2 transition PNGs. Style2 retains modern award artwork, next-map text, loading indicator and illustrated tip, no stale classic footer. Final asset/death source tests PASS. Final classic restoration remains OPEN as noted above.

### 2026-11-30 - Weapon selection alignment follow-up (OPEN)
- User reported misaligned weapon selection. Compared real native/port inventory crops in porting/logs/weapon_selection_compare_before.png and weapon_selection_modern_before.png. Classic selected glow compressed relative to native; rifle/pistol silhouettes undersized; fixed slot offsets ignored actual selected/pulsing height. Updated terrorweaponselection.cpp: cumulative logical row heights, preserved empty primary/pistol row space, original glow nine-slice padded by 3 proportional units, actual ToolBox atlas glyph fit with observed rifle/pistol scaling, bounded/centered extension icons, style2 icon content rectangle derived from current frame and ammo column instead of stale placeholder bounds. Dimensions/scales are evidence-based visual adjustments, not exact recovered native constants. No gameplay/resource/menu changes.
- Selective actual MSVC Release x64 compilation hud_weapon_alignment_20261130 PASS compiler_invoked true/exit0; scoped git diff --check PASS. Full link guarded and blocked by active left4dead3.exe PID19808; no game termination, no live DLL overwrite. Latest installed client remains F0900971AE544F957B61512AE352626EBF1F13E0D4704E5D878AFA85D1B72A30. Full build/deploy and actual after-patch inventory screenshots pending safe idle window.

### 2026-11-30 - L4D1 loading poster cast credits (OPEN)
- User reports missing character names and as-name/Himself/Herself credits in vloadingprogress. Reviewed actual native No Mercy frame l4d1_hud_corpus_4c9206fe78/loading_window_016.jpg and original campaign-specific coordinate resources. vloadingprogress.cpp/h now cache localized two-line character credits during poster setup and composite text in the same PaintBackground pass as the original poster, without reliance on deferred Label visibility during synchronous loading. Original per-campaign x/y anchors, native FrameTitle/Default font aliases, shadow, bot gender role and real assigned lobby name are retained. No fabricated assignment for random/unassigned players. basemodpanel.cpp aligns original/modern avatar aliases to canonical natural order, uses existing mission cast resolver and ignores empty/duplicate slot names. No artwork changes, no main-menu or gameplay changes. Direct text rendering is a compatibility implementation; exact native rendering method and pixel match remain unverified.
- Selective MSVC Release x64 compiler_invoked true, exit0 both vloadingprogress.cpp and basemodpanel.cpp (hud_loading_credits_20261130); scoped diff check and loading probe AST PASS. Full client Release x64 TerrorNoDeploy=true build exit0, 78 warnings/0 errors, l4d_loading_credits_full.log. Includes previously pending weapon alignment source changes. Guarded backup porting/deployment_backup/loading_credits_20261130_221107; installed/staged/built SHA256 3C6A6353669A893A0681AB156A6012A73EBFAB27F80F01CE82EAC2EAC3B24E02, previous F0900971..., server unchanged 76FFAE41A4DE67505DFFD72F1A9117E9EB1B4ADA4406903906F43F23F1CDE513, deployment record l4d_loading_credits_deployment.json.
- Updated probe_hud_loading_runtime.py to support c8m1_apartment and record DLL hashes. Actual owned process PID9104 verified style1 and current DLL hash, but run hud_loading_1_91c379aa178e failed before map command: no visible owned HWND matching 1280x720. No valid poster capture, not a demonstrated rendering failure. Config bytes restored, exit0. Free disk ~1.9 GB after test; no additional launch under this condition. Visual proof of credits and final weapon alignment remains OPEN.

### 2026-11-30 - Native tip atlas parity, classic roster identity and loading capture (OPEN)
- Continued from verified installed 3C6A6353... client (loading credits + weapon alignment). Recovered only six own completed isolated compiler intermediate directories, retaining logs and backups; no user data or other worker artifacts removed. At latest check disk free 2.43 GiB, physical free 2.95 GiB, virtual free 3.34 GiB. Previous actual game runs suffered Windows memory pressure, so no further heavy runtime launch in this state.
- TransitionStats.cpp: exact retail L4D2 tip table now binds each of the nine advice categories to its correct 64px or 192px atlas cell, rather than using Hunter for unrelated tips. Added isolated original L4D2 tipgraphic VTF (CRC-verified VPK, SHA256 03ebfce5b9b9bfe4ff752c74429f754f930285f9c56c2201e769724bab01805f) and VMT with only base texture path remapped. Staged porting/staged_l4d2_transition_art, installed under materials/vgui/hud/l4d2, provenance porting/hud_l4d2_transition_art.json. No existing assets overwritten. Style 1 retains original 128px cells and clock_1 (0,0,64,64); no speculative clock animation added. New check_transition_tip_atlas.py compares both actual production tables with installed retail mod_textures and passes all 18 rectangles plus clock. Background blur fidelity remains unverified.
- TransitionStats.cpp classic footer reserves local survivor slots before filling teammates, clears stale avatar identity when row empties or changes, restores living tints and matches existing spectator dead tints. TerrorSpectatorGUI.cpp reserves fourth slot for actual dead local even with >4 survivors and clears hidden row avatar identity. Tints remain visual estimates, no change to scoring or gameplay. Extended roster runtime validation pending.
- probe_hud_loading_runtime.py now enumerates owned visible HWND and reports measured client/window/capture dimensions and requested-resolution match, rejects unstable or ambiguous windows, captures only owned HWND without scaling, records memory/disk and rejection diagnostics. Previous failure was no exact-size window; exact cause not proven by old logs. No claim of new visual validation. Syntax and diff checks PASS.
- Selective actual MSVC checks TransitionStats.cpp + TerrorSpectatorGUI.cpp (hud_transition_roster_tips_20261130) both compiler_invoked true, exit0. Full client Release x64 TerrorNoDeploy=true l4d_transition_roster_tips_full.log: 61 warnings, 0 errors, exit0. Installed/compiled/staged SHA256 37C4178C6811A4157FDB1F85379A899ADDD1BCC21770717FC30A20A26060E9FB; verified old backup porting/deployment_backup/transition_roster_tips_20261130_221750, deployment record l4d_transition_roster_tips_deployment.json. Server unchanged 76FFAE41A4DE67505DFFD72F1A9117E9EB1B4ADA4406903906F43F23F1CDE513. Both style asset checks, native dead/ability source checks, Survival/Scavenge source checks, atlas coordinate test and scoped git diff --check PASS. New binary runtime capture remains OPEN due disk/virtual memory headroom. Previous loading/weapon visual checks, 1080p affected layouts, full result modes and native background comparison remain pending. No main menu/carousel/gameplay changes.

### 2026-11-30 - Loading poster mission coordinates and actual parser failure (OPEN)
- User reported credits still absent and suggested mission metadata; public mapper references confirm poster character_order and character-specific player_name_x/y. Live campaign13.txt has all four x/y pairs 9999 (L4D2 sentinel); original No Mercy isolated RES supplies Bill (-22,-95), Zoey (22,8), Francis (-105,-60), Louis (95,-30). Original L4D1 English localization contains Loading_As_Bill/Zoey/Francis/Louis/Himself/Herself, no Loading_As_Yourself. Do not fabricate character assignments or modify gameplay mission files.
- basemodpanel.cpp: recognized campaign launched from actual menu background is LT_POSTER, not LT_MAINMENU (which intentionally omits credits). vloadingprogress.cpp: original authored coordinate resource remains authoritative when swapping retail artwork; custom non-fullscreen poster supports actual mission poster coordinate pairs for both original casts and localized role tokens. Fullscreen modern posters with only 9999 coordinates retain their existing presentation rather than invented placement. Diagnostic DevMsg [ClassicPoster] reports valid credit count without player names. Initial compile hud_mission_poster_credits_20261130 both TUs PASS; full build 39 warnings/0 errors, installed 3CAAD939... .
- Actual owned load hud_loading_1_20be3fb63650 on 3CAAD... reached c8m1_apartment and engine logged two KV Conditional Evaluation Error messages for resource/hudstyles/l4d1/resource/ui/l4d360ui/loadingscreen_nomercy.res. This exposes bypass of existing L4D resource compatibility reader: native [$!ENGLISH] syntax cannot be evaluated by plain KeyValues loader. Corrected SetupClassicPoster to use existing CBaseModFrame::LoadL4DResourceSettings (existing SchemeReader handles legacy negated language conditions). Preserves original RES bytes, coordinate metadata and language semantics; no new resource resolver. Final selective actual MSVC hud_poster_conditional_20261130 PASS, full l4d_poster_conditional_full.log 11 warnings/0 errors. Deployed final built/staged/live SHA256 B49F60A96AE4899BBA7C6BAFFBC239F539A9DE1CAB93AF25D2AC5E38A02F2136; verified backup poster_conditional_20261130_223907, record l4d_poster_conditional_deployment.json. Server unchanged 76FFAE41A4DE67505DFFD72F1A9117E9EB1B4ADA4406903906F43F23F1CDE513.
- Loading harness no longer requires menu HWND before real map; retains map/credit readbacks if image capture fails. Actual diagnostic run was stopped by capture budget at 429461504 bytes free; Pillow returned 1280x720 for owned 853x480 measured window, all frames rejected, config restored, owned exit0. No visual claim. Final parser fix not yet rerun under heavy game load because free disk ~3.45GB and previous launch consumed ~3GB of headroom. User-visible final credits still OPEN until actual screenshot. Earlier latest weapon build A894... run classic_incap_b194894e1579 collected three genuine full HD images but failed style2 pistol actual active weapon readback, do not claim full after-patch matrix PASS.
- Follow-up requested actual image verification: probe_hud_loading_runtime.py now requests per-monitor DPI awareness before HWND measurements/Pillow capture and preserves credit readbacks on any failure. Actual run hud_loading_1_446627bb2c8a on installed B49F60A9... captured six exact 1920x1080 owned-window PNGs; manually inspected loading_0002.png showing Bill, Francis and Louis 'como el mismo' and Zoey 'como ella misma' (localized Spanish), aligned to original characters. Compared native loading_window_016.jpg: same authored anchors and poster, some text size/line spacing differences remain. Log confirms '[ClassicPoster] LoadingScreen_NoMercy: 4 valid cast credits (loading type 3, retail layout 1)' and no KV Conditional Evaluation Error for this load. Full harness success=false because disk budget reached 461205504 bytes before destination verification; owned exit0, config_restored true, no active game after cleanup. Visual credit rendering is proven for this specific No Mercy load, not the whole campaign/multiplayer matrix. Final installed DLL hash verified unchanged. Native role text and assigned human names still need wider matrix. Restoration OPEN.
