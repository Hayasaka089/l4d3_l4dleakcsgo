# CampaignStats: lectura del mensaje de estadísticas

Registro revisado: adjunto `26d2b194-4b13-4e7e-8a3f-57d3b824aaed`, línea 3218:
`Terror user message CampaignStats read past its 64-bit payload`.

El emisor en `game/server/terror/terror_finale_entities.cpp` escribe un float
de duración y un entero de reinicios, en ese orden: 64 bits en total.
El receptor en `game/client/terror/hud/StatsCrawl.cpp` pasaba `ReadFloat()` y
`ReadLong()` directamente a `MAX`. La macro de `public/tier0/basetypes.h`
evalúa de nuevo el argumento elegido. La lectura usada en la comparación
ya había avanzado el cursor; la segunda consumía otro campo o desbordaba.

Se leen ahora ambos campos una vez, a variables locales, antes de limitar
los valores negativos a cero. Se conserva el formato del mensaje, el orden
del emisor y la comprobación inicial de longitud.

Verificación autorizada: inspección del emisor, receptor y macro; cinco
paquetes de referencia de ocho bytes (cero, positivos, negativos y dos casos
mixtos) y comprobación de una única lectura por campo en el receptor.
No se compiló ni ejecutó el juego. Pendiente confirmar el resultado en partida.

Esto no demuestra corregido el error separado de `GasCanPoured`, ni las caídas
de FPS de los finales; esas rutas requieren su propia evidencia.
