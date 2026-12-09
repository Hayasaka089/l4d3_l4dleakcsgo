# Compilar L4D3 en Windows

Instala Visual Studio 2022 o Build Tools 2022 con **Desarrollo de escritorio con C++**,
MSVC v143 para x64/x86 y el SDK de Windows **10.0.26100.0**. Instala también
**Left 4 Dead 2 en Steam** para que el port pueda montar su contenido.

Desde esta carpeta, ejecuta:

    BuildTerror.bat x64 Release

El comando detecta Visual Studio y Left 4 Dead 2, recupera las dependencias
externas que faltan, compila **everything-terror.sln** y copia las DLL de
arranque a la carpeta del juego. También extrae los materiales de inicio de los paquetes de Steam.
La primera
ejecución necesita Internet para descargar los paquetes. Cada descarga se comprueba
con SHA-256. El registro queda en `porting/logs/build_everything_terror_x64_Release.log`.

Para usar el IDE, abre **everything-terror.sln** después de la primera preparación.
El archivo por lotes también acepta `Win32` y `Debug`. La preparación de Win32 usa la
DLL de Steam de Left 4 Dead 2 instalado. Si la detección automática falla, define
`TERROR_L4D2_ROOT` con la carpeta de Left 4 Dead 2 antes de ejecutar el comando.

Los objetos quedan en `build_terror/<plataforma>/<configuracion>` dentro de cada
módulo. Las bibliotecas generadas quedan en `runtime/lib/<plataforma>/<configuracion>`.
La compilación publica los ejecutables y las DLL en la carpeta hermana `../game`.
Con Steam abierto, inicia `../game/left4dead3.exe` para x64 o
`../game/left4dead3_x86.exe` para Win32. El comando prepara `gameinfo.txt` la
primera vez. Si mueves tu instalación de L4D2, actualiza las rutas con
`SetupL4D2Content.ps1 -L4D2Path <carpeta de Left 4 Dead 2>`.

Las soluciones y los proyectos anteriores se conservan en
`porting/project_archive/2026-10-23-consolidation`. El estado del port se documenta en
[porting/STATUS.md](porting/STATUS.md).
