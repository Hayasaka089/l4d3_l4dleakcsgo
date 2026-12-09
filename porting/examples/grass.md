# Hierba sobre displacements

Conserva el VMT del suelo con `LightmappedGeneric` o `WorldVertexTransition` y añade `"$grassmaterial" "vehicle_baldio/field_blades"`. La ruta apunta a otro VMT que usa `Grass` con `"$grassblades" "1"`. Hammer sigue mostrando el material del suelo. El VMT del suelo también se puede editar en un mapa ya compilado.

| Parámetro en `Grass` | Efecto |
| --- | --- |
| `$grassdensity` | Briznas por cada cuadrado de 64 × 64 unidades. Rango de 0 a 256. |
| `$grassheight` y `$grasswidth` | Rangos mínimo y máximo de altura y ancho en unidades del mapa. |
| `$grassrootcolor` y `$grasstipcolor` | Tintes sRGB para la raíz y la punta. |
| `$grassdistance` | Distancias de densidad completa y desaparición de las briznas cercanas. Las briznas lejanas se desvanecen hasta 2,5 veces la segunda distancia, con un máximo de 3500 unidades. |
| `$grassslope` | Componente Z mínima de la normal. `1` permite suelo horizontal. |
| `$grassblend` | Intervalo de alfa pintado en Hammer, normalizado entre 0 y 1. Usa `[0.65 1]` para restringir las briznas a la segunda capa de una transición y `[0 0.35]` para restringirlas a la primera. Por defecto, `[0 1]`. |
| `$grasswind` | Intensidad del movimiento en respuesta a `env_wind`. |
| `$grassreceiveshadows` | Recibe las sombras CSM y ajusta la luz directa al sol dinámico del mapa. Activo por defecto. |
| `$basetexture` y `$grassalpharef` | Textura RGBA opcional de una brizna y su umbral de recorte. |

`vehicle_baldio_csm` usa el perfil de campo seco. En consola, `r_grass_far 0` desactiva las briznas lejanas y `r_grass_far 1` las vuelve a activar. `r_grass 0` oculta todas las briznas y `r_grass 1` las vuelve a mostrar. `cl_tree_sway_dir 30 0` permite comprobar la dirección sin un `env_wind` activo. Si el mapa tiene un `env_wind`, este volverá a publicar sus ráfagas al actualizarse.
