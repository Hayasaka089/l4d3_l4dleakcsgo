# Auditoría Terror — 24 octubre 2026

Comparación reproducible: `porting/tools/audit_terror_sources.py`; inventario: `porting/terror_source_audit.json`.

- No faltan físicamente fuentes/cabeceras en las carpetas propias Terror comparadas con el proyecto anterior.
- Detectado FFmpeg compilado en vcxproj pero ausente del VPC. Añadidos fuente, cabeceras, includes y dependencias AMD64 al VPC. No se ha validado FFmpeg Win32.
- Detectado `func_elevator.cpp` fuera del servidor. Añadido a proyecto, VPC y generador persistente; compilación pendiente de resultado.
- `terror_in_main.cpp`, `terror_prediction.cpp`, `terror_playermove.cpp` no deben añadirse junto a los propietarios nativos: duplican input, prediction, g_pMoveData y PlayerMove. Se conservan cs_in_main/cs_prediction/cs_playermove.
- `terror_rootpanel.cpp` duplica los entry points VGUI; mantener propietario actual.
- `hud/targetid.cpp` es explícitamente una unidad de compatibilidad sin implementación; TargetIDHud.cpp conserva el panel.
- `Effects/ParticleSheet.cpp` implementa el ABI SDK2013 de CSheet. CS:GO ya tiene bitmap/psheet.cpp con estructuras distintas; no enlazar ambas clases.
- `Effects/particle_operators.cpp` contiene sustitutos SDK2013 de operadores ya presentes en particles/builtin_*. Pendiente comparación semántica de nombres/tipos para identificar extensiones exclusivas; no activar ambos registros a ciegas.
- ZombieBot/Infected y Witch compartidos son lógica servidor: su ausencia del cliente es esperada y están incluidos en el servidor.
- `terror_usermessages.cpp` y `terror_eventlog.cpp` están excluidos expresamente por normalize_native_projects.py para mantener los propietarios CS:GO. Esto no demuestra que todos los mensajes/eventos Terror estén migrados: requiere auditoría de protocolo y consumidores.
- Opciones Portal, almacenamiento de consola, replay, HUD compra/C4 y herramientas SDK2013 no se consideran automáticamente funcionalidades requeridas de Terror.

Fallo actual confirmado en log usuario: soundprecache lleno en Producer/LostCall05.wav. La branch tenía 13 bits (8192); anterior Terror usa15 (32768). Aplicado15 bajo TERROR en soundflags.h; motor, cliente y servidor deben recompilarse juntos. Los mensajes nativos de sonido CS:GO usan protobuf uint32 para sound_num, sin recorte de13 bits. No se ignora el error de overflow ni se omiten voces.

Esta auditoría estática no valida jugabilidad ni equivalencia completa de sistemas. No declarar el port terminado.

Hallazgo de comportamiento posterior: el bloque de tipos y reservas de munición Terror estaba en cs_gamerules.cpp antiguo pero no en el GetAmmoDef nativo activo. Se migró a game/shared/terror/TerrorAmmoDef.h y se integra bajo TERROR; ampliar MAX_AMMO_TYPES y MAX_AMMO_SLOTS a64 conserva ambos conjuntos. Esto demuestra por qué la presencia física o coincidencia de basename no prueba que se hayan migrado los bloques Terror de archivos comunes.
