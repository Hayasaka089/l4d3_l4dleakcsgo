# Compatibilidad L4D2: primera auditorÃ­a

Objetivo: conservar el contrato de L4D2 para mods y mapas, con funciones de L4D3 adicionales. Esta revisiÃ³n NO certifica compatibilidad completa.

## Cambios comprobables

Se registran GetPlayerFromUserID, GetPlayerFromCharacter, PlayerInstanceFromIndex e IsPlayerABot en VScript del servidor Terror. Los Ã­ndices/IDs no vÃ¡lidos devuelven null; la consulta de personaje distingue el rol del equipo jugable de la identidad absoluta del equipo de apoyo. check_l4d2_player_script_api.py ejecuta las funciones extraÃ­das del cÃ³digo real contra casos de Ã­ndices, IDs, bots y reparto mixto.

## Inventario reproducible

porting/tools/audit_l4d2_mod_api.py compara las dos referencias adjuntas con los identificadores del cÃ³digo. Produce l4d2_mod_api_inventory.json. Una referencia encontrada NO prueba registro, firma, compilaciÃ³n activa ni equivalencia. El inventario incluye fuentes CS y ramas inactivas; toda coincidencia requiere revisiÃ³n manual.

## Trabajo pendiente para mods originales

1. Verificar cada funciÃ³n/clase/constante de VScript: firma, valor devuelto, excepciones, Ã¡mbito y comportamiento. Prioridad: SpawnEntityFromTable, TraceHull, NetProps, DirectorScript y opciones de mutaciones.
2. Verificar callbacks y orden de scripts de mapa/modo/mutaciÃ³n. La ausencia de errores de compilaciÃ³n no demuestra compatibilidad de los scripts.
3. Revisar montaje VPK y carpetas: filesystem_engine.cpp aÃ±ade addons a PATH_ADD_TO_TAIL. Probar sustituciÃ³n de un recurso base, orden de conflictos, activaciÃ³n/desactivaciÃ³n y recarga. No se cambiÃ³ el montaje en esta revisiÃ³n.
4. Revisar entidades/I/O, modelos MDL y eventos, scripts de armas/melee, sonidos/escenas, partÃ­culas y materiales contra los contratos originales. No crear funciones vacÃ­as ni convars que no afecten al juego.
5. Diferenciar mods de contenido/VScript de plugins binarios: cambiar la rama de motor no conserva automÃ¡ticamente ABI de DLL, SourceMod o extensiones nativas.
6. Compilar/enlazar mÃ³dulos completos y probar mapas originales y mods representativos (modelo, arma, sonido, partÃ­culas, campaÃ±a y mutaciÃ³n). Registrar resultados y versiÃ³n de cada mod.

## Uso del decompilado

Se revisaron los exports locales de Server/Client para localizar nombres y funciones. Las funciones nuevas se basan en las firmas del documento suministrado y los contratos existentes del motor; sus implementaciones exactas no se identificaron en el export. No se afirma equivalencia binaria con L4D2.
