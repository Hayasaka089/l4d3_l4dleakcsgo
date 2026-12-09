from pathlib import Path
import shutil,json,hashlib,re
N=Path(r'C:\Users\GUSTAVO POLONIO\Downloads\cstrike15_src-master\l4d3-csgobranch')
O=Path(r'C:\Users\jeffe\Downloads\l4d3-peru\source-sdk-2013-master\src')
def put(rel,text):
 p=N/rel;p.parent.mkdir(parents=True,exist_ok=True);p.write_text(text,encoding='utf-8')

# Load modern CRT headers before Source's forbidden-functions macros. No engine
# behavior changes and no weakening of those checks after the system headers.
put('public/terror_compiler_compat.h','''#pragma once
#if defined(TERROR) && defined(_MSC_VER) && _MSC_VER >= 1930
#include <cctype>
#include <cstdlib>
#include <cstring>
#include <cmath>
#include <limits>
#include <type_traits>
#endif
''')
for rel in ['Directory.Build.props','Directory.Build.targets']:
 p=N/rel;t=p.read_text();t=t.replace('</Project>',''' <ItemDefinitionGroup Condition="$([System.String]::Copy('$(MSBuildProjectName)').EndsWith('_terror'))">
  <ClCompile>
   <ForcedIncludeFiles>$(MSBuildThisFileDirectory)public/terror_compiler_compat.h;%(ForcedIncludeFiles)</ForcedIncludeFiles>
  </ClCompile>
 </ItemDefinitionGroup>
</Project>''');p.write_text(t)

# Preserve the previous renderer source as a reference, but compile the branch's
# own particle renderer. It must not depend on an external old-engine checkout.
legacy=Path(r'C:\Users\jeffe\Downloads\l4d3-peru\l4d3-engine\particles\builtin_particle_render_ops.cpp')
if legacy.exists():
 dst=N/'porting/legacy/particles/builtin_particle_render_ops.cpp';dst.parent.mkdir(parents=True,exist_ok=True);shutil.copy2(legacy,dst)
p=N/'game/client/client_terror.vpc';t=p.read_text()
t=t.replace('$SRCDIR\\..\\..\\l4d3-engine\\particles\\builtin_particle_render_ops.cpp', '$SRCDIR\\particles\\builtin_particle_render_ops.cpp')
p.write_text(t)
p=N/'game/client/client_terror.vcxproj';t=p.read_text(encoding='utf-8-sig')
t=t.replace('..\\..\\..\\..\\l4d3-engine\\particles\\builtin_particle_render_ops.cpp','..\\..\\particles\\builtin_particle_render_ops.cpp')
p.write_text(t)
src=O/'game/client/hl2/hud_autoaim.cpp';dst=N/'game/client/hl2/hud_autoaim.cpp'
if src.exists() and not dst.exists():dst.parent.mkdir(parents=True,exist_ok=True);shutil.copy2(src,dst)

# Correct the reference check: the user moved/renamed the original CSGO tree,
# so it is no longer available as an independent byte-for-byte baseline.
p=N/'porting/csgo_integrity.json';data=json.loads(p.read_text())
for row in data:
 rel=row['path'];f=N/rel
 row.pop('identical_to_supplied_csgo',None)
 row['sha256_current']=hashlib.sha256(f.read_bytes()).hexdigest()
 row['independent_reference_available']=False
 row['note']='Original CSGO target/source not edited by migration; hash recorded for future verification. Independent original tree is unavailable.'
put('porting/csgo_integrity.json',json.dumps(data,indent=2))

# Stage all authored/content files; exclude executable code, caches and compiled
# shaders so binaries from the CSS engine cannot contaminate the new runtime.
oldgame=O.parent/'game/left4dead3'
inventory=json.loads((N/'porting/content_inventory.json').read_text())
for row in inventory:
 name=Path(row['folder']).name
 if (oldgame/name).exists():
  shutil.copytree(oldgame/name,N/'runtime/left4dead3'/name,dirs_exist_ok=True,
   ignore=shutil.ignore_patterns('*.dll','*.exe','*.pdb','*.obj','*.log','*.cache','*.bak','*.lnk'))
 row['status']='copied to runtime/left4dead3/'+name+'; engine compatibility unverified'
put('porting/content_inventory.json',json.dumps(inventory,indent=2))
put('runtime/left4dead3/gameinfo.template.txt', '''"GameInfo"
{
 game "Left 4 Dead 3"
 title "Left 4 Dead 3"
 type multiplayer_only
 GameData "left4dead2.fgd"
 FileSystem
 {
  SteamAppId 480 // Development profile inherited from previous project.
  SearchPaths
  {
   game+mod+mod_write+default_write_path "|gameinfo_path|."
   gamebin "|gameinfo_path|bin"
   platform "|gameinfo_path|."
   platform "|gameinfo_path|../platform"
   platform "@L4D2@/platform"
   platform "@L4D2@/hl2"
   game "@L4D2@/update/pak01_dir.vpk"
   game "@L4D2@/update"
   game "@L4D2@/left4dead2_dlc3/pak01_dir.vpk"
   game "@L4D2@/left4dead2_dlc3"
   game "@L4D2@/left4dead2_dlc2/pak01_dir.vpk"
   game "@L4D2@/left4dead2_dlc2"
   game "@L4D2@/left4dead2_dlc1/pak01_dir.vpk"
   game "@L4D2@/left4dead2_dlc1"
   game "@L4D2@/left4dead2/pak01_dir.vpk"
   game "@L4D2@/left4dead2"
  }
 }
}
''')
put('SetupL4D2Content.ps1', r'''param([Parameter(Mandatory=$true)][string]$L4D2Path)
$ErrorActionPreference = 'Stop'
$l4d2Root = (Resolve-Path -LiteralPath $L4D2Path).Path
if (-not (Test-Path -LiteralPath (Join-Path $l4d2Root 'left4dead2/pak01_dir.vpk'))) {
 throw 'Expected an installed Left 4 Dead 2 folder containing left4dead2/pak01_dir.vpk.'
}
$template = Join-Path $PSScriptRoot 'runtime/left4dead3/gameinfo.template.txt'
$gameinfo = Join-Path $PSScriptRoot 'runtime/left4dead3/gameinfo.txt'
$text = [IO.File]::ReadAllText($template).Replace('@L4D2@', $l4d2Root.Replace('\','/'))
[IO.File]::WriteAllText($gameinfo, $text, [Text.UTF8Encoding]::new($false))
Write-Output 'L4D2 content paths configured. This does not validate engine startup or ownership.'
''')

put('START_HERE.md','''# L4D3 — migracion a la rama de CS:GO

## Estado real

Esta carpeta contiene el inicio del port, no un juego funcional terminado.
El ejecutable de arranque `runtime/left4dead3.exe` compilo con Visual Studio 2022.
No se ha iniciado el motor ni probado mapas o multijugador.

Abrir `l4d3_terror.sln`: contiene Launcher Main, Launcher, Matchmaking,
Client y Server separados para Terror. Los proyectos originales de CSGO se conservan.

Leer primero `porting/STATUS.md`, luego `porting/NEXT_WORK_PROMPT.md`.

## Carpetas

- `game/{client,server,shared}/terror`: codigo de L4D3 importado.
- `game/*/cstrike`: puente heredado de CSS; aun requiere adaptacion.
- `game/*/cstrike15`: codigo original de CS:GO.
- `runtime`: salida separada y contenido del proyecto anterior, sin sus DLL.
- `porting/legacy`: referencias para fusionar cambios; no se compilan automaticamente.
- `porting/logs`: pruebas reales de generacion y compilacion.
- `porting/tools`: herramientas de preparacion y ensamblado de solucion.

## Compilacion

Usar `BuildTerror.bat` o Visual Studio 2022, Release/Win32. Se eligio Win32
para iniciar con el conjunto de bibliotecas de esta copia; el proyecto anterior
era x64. No mezclar binarios de ambas arquitecturas. La migracion a x64 queda pendiente.

`CreateTerrorSolution.bat` conserva el error real del VPC antiguo: no oculta un fallo.
El generador suministrado escribe XML pero falla con access violation al finalizar
algunos proyectos. La solucion actual se ensamblo con
`porting/tools/assemble_solution.py` despues de validar los cinco XML.

Para preparar rutas de contenido, ejecutar `SetupL4D2Content.ps1 -L4D2Path <carpeta>`.
No iniciar el EXE como si fuera una version jugable: faltan componentes del motor.
''')
put('porting/STATUS.md','''# Estado de migracion — 2026-10-23

## Alcance y decisiones

Origen del juego: C:/Users/jeffe/Downloads/l4d3-peru/source-sdk-2013-master/src.
Motor previo: C:/Users/jeffe/Downloads/l4d3-peru/l4d3-engine.
Destino: esta carpeta l4d3-csgobranch. El juego anterior se conserva.
Proyectos propios de Terror, sin reemplazar client/server/matchmaking/launcher de CSGO.
Los cambios comunes de Terror deben quedar bajo #ifdef TERROR.

## Hecho

- Importacion inicial de 1295 archivos de Terror y soporte CSS; cabeceras publicas
  adicionales y fuentes de referencia se agregaron despues. Ver import_manifest.json.
- Copias de las partes antiguas en porting/legacy. Hay 272 archivos comunes unicos
  por revisar en common_adaptation.csv; NO se aplicaron encima del motor CSGO.
- VPCs propios para cliente, servidor, matchmaking, launcher DLL y ejecutable.
- Solucion l4d3_terror.sln con cinco proyectos. XML validado; no implica build completo.
- runtime/left4dead3.exe compilado con VS2022/v143/Win32. Es solo el cargador.
- Ajustes aislados de CRT y cabeceras para el compilador actual, pendientes de
  validacion en todos los modulos. No se cambio memoverride.cpp original de CSGO.
- Contenido del proyecto anterior copiado por categorias al runtime. Se excluyeron
  DLL/EXE/PDB, caches, logs y shaders compilados de la rama antigua.
- Plantilla gameinfo y script de montaje de L4D2, sin exigir una ruta fija.

## Bloqueos reales

1. 145 punteros Git LFS, inventariados con OID/tamano en lfs_missing.json.
   interfaces.lib y tier1.lib son ejemplos; un linker no puede usarlos como bibliotecas.
   No sustituirlos por DLL/lib de CSS o L4D2 sin comprobar contratos y arquitectura.
   Algunos proyectos de bibliotecas se pueden recompilar desde las fuentes, otros
   componentes externos pueden requerir los archivos originales.
2. VPC suministrado (2017): termina con 0xC0000005 en algunos proyectos despues de
   escribir XML. Exito inicial de generacion parcial y fallo posterior estan en logs.
   El generador del proyecto anterior necesita sus propias DLL y no se pudo usar
   directamente junto con las DLL de herramientas de CSGO. No reemplazar las originales.
3. Matchmaking: interfaces IPlayerLocal/IPlayerFriend/IMatchTitle/IMatchSystem/
   IMatchSession/IMatchFramework difieren. No agregar stubs solo para silenciar errores.
   Adaptar title-data (enum, orden de campos), presencia, sesiones y llamada GetVoice.
4. Cliente/servidor: PCH y headers antiguos no son compatibles sin ajustes con MSVC
   moderno. Ver compile_server.log y el overlay terror_compiler_compat.h.
5. La herencia CTerrorPlayer:CCSPlayer y CTerrorGameRules:CCSGameRules aun usa el
   puente CSS importado. La nueva base de motor es CSGO, pero el gameplay NO ha sido
   convertido a las clases de cstrike15. Evitar mezclar ambas definiciones a la vez.
6. Protocolos protobuf generados faltan hasta ejecutar sus pasos de generacion.
7. Particulas: referencia al checkout viejo sustituida por el renderer de esta rama;
   los cambios especificos antiguos estan guardados para comparacion. Revisar PCF,
   registros de operadores y evitar registrar el renderer dos veces.
8. El motor no se ha compilado ni desplegado a runtime/bin. Falta verificar vphysics,
   shaderapidx9, audio, Steam y cualquier componente externo de la rama.

## No probado

Arranque del motor, carga de mapas L4D2, materiales/modelos, IA/Director/hordas,
campanas, voz, lobbies, multijugador, rendimiento, x64 y ejecucion sin CSGO instalado.
El requisito deseado es solo L4D2 instalado para el contenido; NO esta demostrado.
El launcher nuevo aun no incorpora la comprobacion de propiedad/instalacion del
launcher anterior. Las cabeceras propias estan importadas para adaptarla despues.

## Continuacion recomendada

Resolver bibliotecas reales y estabilizar la generacion. Compilar un conjunto coherente
del motor CSGO en runtime/bin. Adaptar matchmaking y el PCH antes de portar mas sistemas.
Objetivo inicial verificable: EXE propio carga motor + client/server Terror y un mapa
pequeno. Despues validar superviviente/arma/infectado y luego Director, bots y campanas.
No declarar completada la migracion por copiar archivos o compilar solo el EXE.
''')
put('porting/NEXT_WORK_PROMPT.md','''Continua la migracion de mi L4D3 desde CSS a esta carpeta de CS:GO.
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
''')
print('Staged content and wrote START_HERE, STATUS and NEXT_WORK_PROMPT.')
