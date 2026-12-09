# Ampliacion de mapas Terror — 2026-11-02

Cambios de esta entrega, bajo `TERROR`:

| Recurso | Antes en esta rama | Ahora |
| --- | ---: | ---: |
| Caras de brushes, incluidos bevels | 65.536 | 262.144 |
| Worldlights exportadas por VRAD | 16.384 | 32.768 |
| Referencias de hojas de props estaticos | Una lista por prop | Listas identicas compartidas |

El indice `cbrush_t::firstbrushside` del motor pasa a 32 bits. Subir solamente
el limite del compilador truncaria los indices de colision por encima de
65.535, incluso antes de comprimir las cajas AABB. El formato en disco
`dbrush_t` ya almacena `firstside` como `int`: no cambia BSP v21 ni el layout
de sus lumps. El cache de luces conserva indices `short` 0..32767, pero su
contador de recorrido usa `int` para terminar correctamente con 32.768 luces.

VBSP comparte exclusivamente listas de hojas exactamente iguales, incluido
su orden. No elimina props, hojas, colisiones, sombras ni visibilidad. El
formato de props v10 conserva `m_FirstLeaf` y `m_LeafCount` de 16 bits. Se
comprueba el espacio antes de estrechar indices: una tabla nueva que exceda
65.536 referencias produce un error explicito, no un BSP con indices truncados.
La mejora depende de cuantas listas se repitan; no elimina el limite del
formato ni los limites de handles de props del motor. El cache se reinicia
al emitir otro mapa.

## Limites anteriores que siguen vigentes

- 8.192 edicts compartidos por triggers, props dinamicos, jugadores, infectados
  y otras entidades de red; no son 8.192 por categoria.
- 32.768 brushes y 4.096 submodelos BSP. Los triggers de brush consumen
  geometria/submodelos y, cuando corresponda, entidades de ejecucion.
- 32.768 entidades de entrada del compilador: no equivale al numero de
  entidades simultaneas que admite el servidor.
- Coordenadas de mundo de -16.384 a +16.384. Los nodos/hojas BSP usan bounds
  `short`; no se han ampliado coordenadas ni alterado mensajes de red.
- Caras, vertices y referencias de hojas siguen condicionados por campos
  BSP de 16 bits. Mas caras de brushes no significa mas caras renderizadas.
- 32 luces dinamicas de mundo simultaneas. Sus mascaras de 32 bits requieren
  otra implementacion para ampliarlas; worldlights no son luces dinamicas.
- `MAX_MAP_LIGHTING` conserva su declaracion previa de 64 MiB. VRAD usa un
  vector dinamico para lightdata; cambiar esa macro no prueba una ampliacion
  efectiva ni establece un presupuesto de memoria de renderizado.

## Validacion

`porting/tests/check_expanded_map_capacity.py` compila y ejecuta el helper
de produccion y la estructura de colision extraidos de sus archivos propietarios.
Valida offsets hasta 262.143, cajas AABB, 100.000 solicitudes de una lista
repetida, orden distinto, las 65.536 posiciones direccionables, reutilizacion
con la tabla llena, rechazo de listas demasiado grandes y reinicio. Ejecuta
la declaracion del bucle de luces real hasta el limite. Otro ejecutable sin
`TERROR` comprueba que se conservan los limites/layout originales de CSGO.

Compilacion aislada Release x64 de cmodel, cmodel_bsp, enginetrace,
debug_leafvis, paint y lightcache: PASS. Logs y objetos separados bajo
`porting/build_validation/expanded_maps_*`, sin instalar DLL.

El intento de motor completo con proyecto de comprobacion sin referencias
recursivas fallo con MSB6003: `engine/build_terror/x64/Release/render_pch.pch`
estaba ocupado por otro proceso. No se borro el archivo ni se detuvieron
procesos ajenos. No hay validacion de enlace completo ni de lanzamiento para
esta entrega. Las herramientas se construyen sin despliegue; consultar los
logs `expanded_maps_vbsp.log`, `expanded_maps_vrad.log` y `expanded_maps_vvis.log`.

## Campana continua

Esta entrega no fusiona La Parroquia y no acredita FPS ni ausencia de tirones.
Una fusion necesita geometria editable, un NAV continuo recalculado, conexion
de eventos/Director y finales, y adaptacion de transiciones, landmarks y scripts.
La geometria combinada aun debe caber en las coordenadas y campos BSP vigentes.
Se necesita particion de visibilidad, distancias de props y presupuestos de
simulacion para no mantener activa toda la campana a la vez. No se implemento
streaming de sectores en este cambio. Hace falta medir CPU, GPU, memoria y
tiempos de frame con ese mapa real antes de atribuir mejoras de rendimiento.
