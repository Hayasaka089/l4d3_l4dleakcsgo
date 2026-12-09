ESTADO: DESACTIVADO temporalmente por peticion del usuario.
TERROR_ENABLE_SPLITSCREEN=0 en public/tier0/basetypes.h. El juego usa un jugador;
la integracion se conserva para depurarla mas adelante. No habilitar hasta
resolver las corrupciones de registro/RecvTable y verificar una partida completa.

# Splitscreen de cuatro jugadores (Terror)

## Cache de compilacion y LNK2038

`Directory.Build.targets` invalida los `.obj` y `.pch` de cada carpeta
`build_terror` cuando cambia `public/tier0/basetypes.h`. En la primera
compilacion tras incorporar esta regla tambien se regeneran esos archivos.
Se conserva `detect_mismatch("TerrorSplitScreenClientBits", ...)`: no se deben
enlazar objetos de los layouts de uno y dos bits. Compilar la solucion completa
para mantener compatibles el cliente, el motor y sus bibliotecas. Esta regla
no habilita splitscreen ni cambia los binarios sin una compilacion posterior.

Los targets TERROR reservan cuatro slots locales (0, 1, 2, 3) y usan
los contextos nativos del engine para cada jugador. El cliente y servidor
anuncian el mismo limite. Las otras variantes del juego conservan sus limites.

## Uso

- `ss_map <mapa>` inicia un servidor local con cuatro jugadores.
- `connect_splitscreen localhost:27015 4` conecta los cuatro a un servidor local.
- Con una partida local abierta, `ss_connect` agrega un jugador al siguiente slot
  disponible. Esperar a que se conecte antes de repetir.
- `ss_disconnect 3` retira el cuarto jugador.
- `ss_splitmode 1` selecciona division horizontal para dos jugadores;
  `ss_splitmode 2` selecciona division vertical en pantalla ancha.
- Con cuatro jugadores se usa la cuadricula 2 x 2 existente; con tres, una vista
  superior centrada y dos inferiores. Las opciones de letterbox de dos jugadores
  no se aplican a tres/cuatro vistas.

El teclado/raton sigue asignado al slot 0 por defecto; los otros jugadores
requieren entradas de mando independientes. Cuatro slots no equivalen a cuatro
teclados/ratones. El sistema de entrada ya admite cuatro mandos.

## Compatibilidad y verificacion

Cambiar MAX_SPLITSCREEN_CLIENTS afecta a estructuras compartidas, audio,
ConVars por slot y al formato de demos. Recompilar y desplegar juntos todos los
modulos TERROR; no mezclar DLL anteriores ni asumir compatibilidad de demos
previas o clientes con otro limite.

Build: `everything-terror.sln`, Debug x64, con `TerrorNoDeploy=true` mientras
se valida el conjunto. Registro: `porting/logs/splitscreen4_build.log`.

Prueba de aceptacion en juego: cargar un mapa con `ss_map`, comprobar cuatro
jugadores y vistas, mover cada mando por separado, probar HUD/camara/audio por
slot, desconectar un slot secundario y volverlo a conectar. Compilar por si
solo no confirma estas pruebas.
## Consola nativa de Valve

`cmd1` a `cmd4` usan las colas de comandos del engine: jugador 1 = slot 0,
jugador 4 = slot 3. No se implementan como aliases ni comandos de servidor nuevos.
Se conserva el origen de cada orden al reenviarla para mantener los filtros.

```
ss_map vehicle_baldio
cmd1 name "Jugador 1"
cmd2 name "Jugador 2"
cmd3 name "Jugador 3"
cmd4 name "Jugador 4"
cmd3 +forward
cmd3 -forward
cmd4 say "Hola desde el jugador 4"
```

Prefijar cada orden: `cmd3 +forward; cmd3 +jump`, no solamente la primera.
`cmdN` acepta tambien configuracion por slot antes de conectar jugadores.
`ss_disconnect` usa slots 1-3, no los numeros de jugador 2-4; el slot 0
es el propietario de la conexion.

Herramientas con `sv_cheats 1`: `ss_mimic 1` copia las entradas del jugador 1,
`ss_mimic 0` desactiva; `cmd3 ss_teleport` lleva a los otros jugadores locales
al jugador 3 con posicion y orientacion en el slot correcto.
`ss_debug_draw_player 2` dibuja el slot 2; `-1` vuelve a todas las vistas.
`ss_voice_hearpartner 1` conserva el enrutamiento nativo de voz entre companeros.

Los nombres y descripciones se basan en las fuentes de Valve de esta rama y
la lista L4D2 suministrada. La integracion de cuatro jugadores es de Terror;
no es codigo publicado ni certificado por Valve. El repositorio de referencia
Hayasaka089/left4dead3-peru devolvio 404 durante esta revision.
