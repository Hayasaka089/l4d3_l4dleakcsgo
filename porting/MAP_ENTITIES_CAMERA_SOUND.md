# Cámara, entidades, sonido y armas flotantes

Se retiró la activación automática de una vista externa al caer y la creación de cámaras de emergencia no definidas por el mapa. Se mantiene `point_deathfall_camera` del mapa para una muerte por caída, sin crear cámaras adicionales.

Se importaron desde los archivos propietarios del proyecto anterior las implementaciones de 11 entidades: `trigger_hurt_ghost`, `info_changelevel`, `prop_door_rotating_checkpoint`, `env_tonemap_controller_infected`, `env_tonemap_controller_ghost`, `func_orator`, `prop_car_alarm`, `prop_car_glass`, `trigger_teleport_relative`, `trigger_apply_impulse` y `script_clip_vphysics`. Las puertas conservan el ciclo de uso, desbloqueo, barra y salidas; la transición de capítulo espera al checkpoint y conserva las reglas de versus. No se añadieron entidades vacías para ocultar avisos.

El arma flotante se abordó en la actualización de los huesos usados para sujetarla. Se comprobaron los MDL locales: el hacha y Bill comparten `ValveBiped.L_weapon_bone`. La mezcla ahora pide esos huesos al superviviente y su máscara de detalle los conserva. Esto aún necesita prueba visual.

En sonido se excluyó la precarga heredada de CS (clases, guantes, armaduras, música de rondas y objetivos), se retiró la emisión de `Music.StopMenuMusic`, y las reacciones a la muerte usan el concepto `SurvivorDied` de los talkers de L4D en lugar de nombres sintéticos de grabaciones. La búsqueda de un sonido ausente conserva su diagnóstico original y ya no lo sustituye por el sonido `Error` de CS que L4D no tiene. Los bancos realmente ausentes, como los sonidos del pollo, no se inventaron.

La wiki enlazada rechazó el acceso automatizado; se usó el catálogo adjunto y el código local. La comparación completa de registros está en `entity_source_inventory.json`. Aún aparecen diferencias de entidades comunes y de otros juegos del SDK; no se afirma que las 202 entradas del catálogo estén verificadas.

## Validación y límites

Las comprobaciones por archivo de cliente, servidor y sonido terminaron sin errores. Se revisó el equilibrio de condiciones de compilación en 14 fuentes modificadas. No se enlazaron ni desplegaron DLL completas y no se probó el juego. Los cambios en funciones virtuales de puertas requieren una reconstrucción coherente del servidor antes de desplegar.

Los scripts, modelos, sonidos y NAV de L4D2 no se editaron. El nuevo log se conserva como índice de líneas únicas en `map_entities_camera_sound_audit.json`; los errores de VScript, el flujo NAV sin inicio válido y el contenido ausente siguen identificados como pendientes.
