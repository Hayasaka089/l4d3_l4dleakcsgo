Continua la migracion de mi L4D3 desde CSS a esta carpeta de CS:GO.
Lee AGENTS.md, START_HERE.md y porting/STATUS.md antes de editar.

Quiero proyectos separados de Terror: launcher EXE, launcher DLL, matchmaking,
client y server. Conserva los proyectos originales de CSGO. No reemplaces el motor
CSGO por archivos comunes de CSS. Usa #ifdef TERROR para adaptaciones compartidas.

La solucion inicial es l4d3_terror.sln. El ejecutable de arranque compilo, pero
el juego aun NO funciona. Hay 145 archivos Git LFS faltantes, diferencias reales
en las interfaces de matchmaking y 272 archivos comunes pendientes de fusion.
Consulta los inventarios y logs; no repitas la importacion completa.

Primero estabiliza la generacion/compilacion y las dependencias del motor; lleva
Terror hasta cargar un mapa y un superviviente. Despues adapta armas, infectados,
Director, bots, campanas y multijugador. No rellenes interfaces con stubs que
aparenten funcionar. Verifica cada avance con compilacion y pruebas concretas.

Mi objetivo final es que el usuario solo necesite L4D2 instalado para el contenido,
sin instalar CSGO. Eso todavia debe comprobarse. No uses DLL viejas de CSS o L4D2
como sustituto automatico de componentes del motor CSGO.

Origen conservado: C:/Users/jeffe/Downloads/l4d3-peru.
