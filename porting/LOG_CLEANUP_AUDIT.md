# Auditoría del log y aislamiento de CS:GO en Terror

Se revisaron las 11.261 líneas del adjunto, conservando un índice completo de las 2.676 líneas distintas en `log_cleanup_audit.json`. Hay 672 avisos de eventos, con 77 nombres distintos; no todos son de CS:GO. La salida de carga de DLL y cierre de hilos no implica un error por sí misma. El proceso del log termina con código 0.

## Cambios en el código

- **Movimiento:** `STOP_SCAN` ya no bloquea las rutas de los infectados comunes; conserva su papel en las reglas de aparición. La persecución restaura la velocidad de carrera cuando un señuelo se aleja después de detener al infectado.
- **Bots de CS:** se excluye su activación tras cargar el NAV, la sustitución del punto de aparición por `info_player_terrorist`, el procesamiento de cuotas/escenarios al terminar cada cuadro, y sus suscripciones automáticas a eventos. Director y NextBot conservan la responsabilidad sobre Terror.
- **Eventos de CS:** se desactivan las suscripciones heredadas a Gun Game, C4, rehenes, entrenamiento, asesinato, medallas y perfiles; las estadísticas de CS dejan de iniciar sesiones y subir resultados de rondas. El registro de partidas y HLTV no solicitan los objetivos de CS. No se añaden esquemas falsos para esos objetivos.
- **Logros:** las definiciones de medallas/mapas/armas de CS quedan excluidas de Terror. Se mantiene la interfaz compartida que utiliza el menú. Esto evita instanciar los logros que buscaban iconos y traducciones de CS.
- **Compras/economía:** no se abre ni cierra el menú de compras de CS en Terror, ni se emite su notificación de esquema económico. El motor tampoco emite `cs_game_disconnected` para Terror.
- **Avisos compartidos válidos:** se definen `gameui_activated`, `gameui_hidden` y `vote_cast`, que sí tienen emisores y consumidores en el menú y la votación de Terror.
- **Sonido:** el selector acepta ondas neutras cuando un actor con género no tiene una variante específica. Se comprobó en los VPK instalados que `Zombie.Wander` y `SmokerZombie.Breathe` sí incluyen `rndwave`. El fallo podía ser la selección de género, no la ausencia de ondas.
- **Charger:** las declaraciones de velocidad de su comportamiento coinciden en la marca `FCVAR_REPLICATED`, como exige el aviso del log.

Los cambios comunes están condicionados a `TERROR`. No se borran piezas compartidas del motor ni se modifican los scripts, modelos o NAV de L4D2.

## Diagnósticos que requieren trabajo adicional

| Grupo | Evidencia del log | Estado |
|---|---|---|
| Navegación de campaña | 4 avisos sin PLAYER_START/checkpoint/inicio alcanzable | Pendiente de comprobar por mapa; no se inventó un inicio |
| VScript | 6 errores `__vrefs`, 4 de global `Director`, 2 nombres de mutación inválidos | No resueltos por quitar eventos de CS |
| Entidades L4D2 | `trigger_hurt_ghost`, `info_changelevel`, puerta checkpoint, orador, tonemap infected/ghost | Falta revisar sus implementaciones reales |
| Animaciones melee | 736 avisos de actividades ausentes | Pendiente de registrar/remapear las actividades correctas |
| Recursos/UI | 984 condiciones KeyValues desconocidas y 136 diagnósticos de fuentes | Pendiente de compatibilidad de carga |
| Misión glubtastic | 45 errores de sintaxis y 3 rechazos de la misión | No se reescribió el contenido del usuario |
| Escenas y render | Actores Coach/Mechanic no encontrados; un acceso a huesos no permitido | Pendiente de reproducir |
| Sonidos | 2.066 entradas ausentes y 1.751 avisos de selección sin onda | El selector corregido cubre el caso de género; las entradas realmente ausentes siguen pendientes |

## Validación

La prueba `porting/tests/check_terror_sound_gender.py` ejecuta las funciones reales de selección del archivo de producción. Comprueba bancos neutros para actores masculinos/femeninos, preferencia por variantes específicas, reciclado de ondas, bancos vacíos y conservación del comportamiento original sin TERROR. Ambas variantes pasan.

Las comprobaciones de compilación por archivo se registran en `porting/logs/check_log_cleanup_*.log`. Esto no equivale a enlazar y desplegar las DLL completas. El movimiento de los infectados y el resultado visual no se han verificado dentro del juego. Los errores previos de PDB durante las comprobaciones son del entorno de compilación; se repiten las comprobaciones afectadas sin usar ese PDB.
