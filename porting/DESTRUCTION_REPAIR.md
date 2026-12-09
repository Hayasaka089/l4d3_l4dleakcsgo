# Reparación de la destrucción de paredes

La corrección conecta la geometría fracturada con el dibujo real del cliente. El renderizado rápido de brushes omitía `C_Destructible::DrawModel`: podía mostrar la fachada intacta y dibujar el brush completo en cada fragmento, aunque su colisión ya estuviera cortada. Las piezas de destrucción en ejecución ahora excluyen esa ruta y usan límites de dibujo calculados para su geometría real.

El error `failed to lock vertex buffer in CMeshDX8::LockVertexBuffer` se aborda eliminando las asignaciones gráficas estáticas por fragmento. Se conservan triángulos en CPU y se envían mediante el contexto de renderizado, compatible con su cola. Los envíos contienen como máximo 1536 vértices y respetan también la capacidad que informa el motor para vértices e índices. Se usa formato sin compresión y se restaura el estado de huesos después del dibujo. Las actualizaciones de red no crean ni destruyen búferes gráficos.

Las superficies exteriores usan las texturas y coordenadas del BSP. Si una cara física cruza dos materiales, la reconstrucción la divide donde cambia la textura. Los cortes proyectan la textura del brush más cercano, salvo que el mapper especifique otra. Las caras originales que siguen en su sitio interpolan la luz horneada del BSP y añaden la luz dinámica muestreada. Las caras nuevas toman parte de la luz de la superficie próxima. Los escombros heredan la luz de origen al desprenderse y pasan gradualmente a la luz ambiental de su posición y orientación actuales. El color de los vértices se codifica en gamma para el shader y el material recupera el brillo HDR. CSM y SSAO reciben la geometría actual mediante su pasada de profundidad.

Las grietas se dibujan sobre la superficie que recibe el daño y crecen al acercarse al umbral de resistencia. Durante ese intervalo el brush sigue firme con la misma colisión. Tras una fractura, los trozos salen con un margen pequeño entre sí para que empiecen a caer sin estar encajados.

Los cálculos usan volumen y centro de masa de poliedros cerrados, contactos entre caras y distancia real a los anclajes. La carga se reparte entre caminos hacia distintos apoyos, ponderados por área de contacto. Es una aproximación de cargas tributarias, no un cálculo completo de tensiones de ingeniería. Las caídas completas y los segmentos aislados se subdividen, incluyendo elementos largos con poco volumen. El giro añadido durante una caída es pequeño y distinto del giro provocado por una explosión.

Para controlar el coste, el movimiento de escombros no invalida el grafo del edificio fijo. Los contactos se calculan en tandas y se reutilizan hasta que cambie la estructura. Hay límites predeterminados de 48 cuerpos despiertos y 128 fragmentos persistentes. Se reciclan primero los restos en reposo con vida limitada. Los fragmentos conservan colisión con el jugador mientras duermen y vuelven a caer si pierden el contacto que los sostenía. Los restos pendientes caducan por defecto tras 0,4 segundos, así el sistema no vuelve a generar trozos en un hueco antiguo. La construcción de geometría visible tiene un presupuesto suave de 2 ms por fotograma. Si se agota, la malla en espera puede ocultarse temporalmente para que la cara anterior no tape el nuevo hueco.

## Distrito y configuración en Hammer

`destruction_district` ocupa 32 000 × 32 000 unidades, con 16 edificios, calles, escaleras exteriores y paneles de prueba. La plaza tiene un pabellón y ocho mandos numerados. Pulsa **Usar** para leer qué hace cada uno. El BSP y el VMF editable están en `game/left4dead3/maps`. El distrito es un mapa de pruebas sin malla de navegación para los bots.

1. **Fuego.** Prende una tabla al norte. Observa cómo el fuego alcanza las tablas contiguas y se frena en el espacio abierto.
2. **Apagar.** Apaga el frente de las tablas. Los cortes ya hechos permanecen.
3. **Explosión.** Activa las cargas de ladrillo y yeso.
4. **Colapso.** Retira los apoyos de la torre de madera.
5. **Carga.** Abre la losa del banco de carga al noreste. La caja física pierde su apoyo.
6. **Brechas.** Muestra el comando para probar varios puntos de la misma fachada. Con `sv_cheats 1`, apunta y usa `destruction_breach [radio energia]`. Los escombros físicos siguen presentes pero el comando los omite al buscar la pared.
7. **Lluvia.** Alterna la lluvia sobre el patio de fuego. Al activarla, prende dos tablas para comparar cómo arden al aire libre y bajo techo.
8. **Grietas.** Aplica 24 puntos de daño al panel de yeso al norte. Las primeras cuatro pulsaciones dejan el panel firme. La quinta supera su resistencia de 100 y desprende el panel.

Si Hammer ya tiene `left4dead2.fgd`, agrega `game/left4dead3/fgd/Destruction.fgd` a los archivos de datos. También puedes cargar el conjunto `left4dead3_destruction.fgd` como archivo principal. Usa `func_destructible` para los brushes que deben romperse. Define un `structuralgroup` por edificio, con anclajes en la base y un `logic_destruction` para el grupo.

| Propiedad | Qué ajusta |
| --- | --- |
| `structuralmaterial` | `concrete`, `brick`, `wood`, `metal`, `glass` o `plaster`. Cambia resistencia base, densidad, respuesta al daño y tamaño de las piezas. |
| `hardness` | 0 a 1000. 25 es débil, 100 aplica la resistencia normal del material y 300 la triplica. 0 deja la resistencia mínima. |
| `resistance` | 0 usa material y dureza. De 1 a 10000 fija el umbral de daño de forma directa. |
| `minimumdamage` | Descarta impactos cuyo daño, después del multiplicador del material, quede por debajo del umbral. |
| `crackstart`, `crackscale` | Porcentaje de daño que abre la primera grieta y tamaño de la grieta. `crackstart=0` desactiva el efecto. La escala va de 0.25 a 4. `OnCracked` se dispara al abrir un nuevo foco. |
| `breakmode` | −1 aplica el perfil automático, 0 abre huecos y 1 desprende todo el panel al superar el umbral. El vidrio usa el modo de panel completo por defecto. |
| `fragmentsize` | De 0.25 a 4. Reduce o aumenta el tamaño de los trozos dentro de los límites del sistema. |
| `fragmentcount` | De 1 a 32 fragmentos por corte. 0 deja decidir al perfil y al tamaño. Si el corte ya tiene más partes separadas, prioriza las grandes. El presupuesto físico y las piezas pequeñas pueden reducir el total. |
| `woodgrain` | Elige la veta automática o el eje local X, Y o Z para separar tablas y vigas. |
| `interiormaterial` y `exteriormaterial` | Materiales opcionales del corte y de la superficie exterior tras romperse. Con los campos vacíos se usan las texturas del brush. |
| `fracturephysics` | 0 quita material sin escombros físicos, 1 simula los fragmentos y 2 conserva la sección desprendida como cuerpo físico. |
| `burntime` | Duración base de un foco, de 8 a 240 segundos. La madera usa 50 segundos por defecto. `firescale` y `burndamage` ajustan el ritmo. `IgniteAt` permite prender el brush en una coordenada de mundo. |
| `burninterval`, `burnerosion`, `burnspread` | Controlan el intervalo entre cortes, cuánto crece cada corte y hasta dónde prende el fuego otras piezas del grupo. Con `burnspread=0` una pieza encendida no propaga su fuego estructural. |
| `burnweakening`, `waterextinguishes` | Ajustan cuánto reduce el fuego la carga soportada cuando se configura `supportmass` y si el agua apaga la pieza. `OnIgnited`, `OnExtinguished` y `OnBurned` permiten conectar acciones del mapa. |
| `rainresponse` | De 0 a 2. Ajusta cómo la lluvia de `func_precipitation` frena la propagación, reduce la erosión y apaga el foco. Un techo sólido protege la madera. 0 desactiva esta reacción. |
| `impactminmass`, `impactminspeed`, `impactradius`, `impactcooldown` | Umbrales y radio para choques físicos. El daño usa la masa y la velocidad normal del choque. `impactscale` ajusta la sensibilidad. |
| `tankscale`, `tankradius` | En Terror, ajustan el daño y el radio base de un puñetazo real del Tank. `tankscale=0` lo desactiva sin cambiar los golpes ordinarios. |

La madera favorece astillas alargadas, el yeso trozos pequeños y más polvo, y el metal trozos grandes. El fuego enciende y erosiona cerca de un frente visible, con una breve exposición continua para prender piezas cercanas si el camino está despejado. Si se acaba el combustible o se pierde el contacto local, se apaga y queda el material que aún tiene soporte. Los explosivos aplican `DMG_BLAST` por la ruta de daño de área del juego. Una explosión fuerte respecto a la resistencia del brush puede abrir una brecha de mayor radio. `destruction_breach` actúa sobre la superficie estructural alcanzada. Cambiar de blanco usa una pausa corta y repetir sobre el mismo punto conserva la pausa habitual.

El distrito pasó VBSP, VVIS y VRAD con iluminación LDR y HDR. Las pruebas aisladas verificaron los seis perfiles, 512 impactos repetidos, la repetición del mismo corte y la conservación del volumen al soltar una sección entera. El mapa y el FGD están instalados. Los últimos cambios de código esperan la compilación del usuario para quedar activos en el juego.

## Validación sin abrir el juego

- Prueba de geometría: conservación de material, convexidad y orientación de caras, reproducción determinista, límites de fragmentación, elementos largos, centroides lejos del origen, contactos girados, anclajes en esquinas, apoyos múltiples y eliminación de caras internas.
- Prueba de la ruta de dibujo: exclusión del renderizado rápido del brush intacto y ausencia de asignaciones gráficas estáticas en la entidad.
- Prueba con la biblioteca VPhysics real y el mismo constructor de colisión usado por el juego: pared intacta, hueco para disparos y cuerpo del tamaño del jugador, colisión del material restante y espacios entre piezas.
- Simulación de 48 fragmentos de losa y pared durante 20 segundos simulados: 48 en reposo, sin penetración del suelo superior a la tolerancia de prueba, sin valores inválidos y sin aserciones nativas. Error máximo del centro de masa frente a VPhysics: 0.0392 unidades.

Los registros están en `porting/build_validation/destruction`. No se abrió el juego durante esta reparación, por instrucción del usuario. La apariencia final, el comportamiento del controlador gráfico y los FPS dentro del juego siguen pendientes de una prueba visual del usuario. La prueba nativa no mide el coste completo del juego ni garantiza paridad visual con las fotografías o THE FINALS.
