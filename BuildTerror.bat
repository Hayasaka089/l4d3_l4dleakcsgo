@echo off
setlocal
pushd "%~dp0"

set "terrorPlatform=%~1"
set "terrorConfiguration=%~2"
if not defined terrorPlatform set "terrorPlatform=x64"
if not defined terrorConfiguration set "terrorConfiguration=Release"

if /i not "%terrorPlatform%"=="Win32" if /i not "%terrorPlatform%"=="x64" goto usage
if /i not "%terrorConfiguration%"=="Debug" if /i not "%terrorConfiguration%"=="Release" goto usage

set "terrorVS="
set "vswhere=%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe"
if exist "%vswhere%" (
    for /f "usebackq delims=" %%I in (`call "%vswhere%" -latest -products * -version "[17.0,18.0)" -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath`) do set "terrorVS=%%I"
)
if not defined terrorVS (
    echo Instala Visual Studio 2022 o Build Tools con Desarrollo de escritorio con C++.
    popd
    exit /b 1
)
set "buildTool=%terrorVS%\MSBuild\Current\Bin\MSBuild.exe"

call "%~dp0CreateTerrorSolution.bat"
if errorlevel 1 (
    popd
    exit /b 1
)

call "%~dp0CreateEverythingTerror.bat"
if errorlevel 1 (
    popd
    exit /b 1
)

"%SystemRoot%\System32\WindowsPowerShell\v1.0\powershell.exe" -NoLogo -NoProfile -NonInteractive -ExecutionPolicy Bypass -File "porting\tools\prepare_terror_dependencies.ps1" -Platform "%terrorPlatform%" -Configuration "%terrorConfiguration%" -VisualStudioInstall "%terrorVS%"
if errorlevel 1 (
    popd
    exit /b 1
)

"%SystemRoot%\System32\WindowsPowerShell\v1.0\powershell.exe" -NoLogo -NoProfile -NonInteractive -ExecutionPolicy Bypass -File "SetupL4D2Content.ps1" -PreserveExisting
if errorlevel 1 (
    popd
    exit /b 1
)

if not exist porting\logs mkdir porting\logs
set "terrorBuildLog=porting\logs\build_everything_terror_%terrorPlatform%_%terrorConfiguration%.log"
"%buildTool%" everything-terror.sln /m:2 /nr:false /nologo /p:Configuration=%terrorConfiguration% /p:Platform=%terrorPlatform% /p:CL_MPCount=2 /verbosity:minimal /fl "/flp:logfile=%terrorBuildLog%;verbosity=normal;encoding=UTF-8"
set "terrorResult=%errorlevel%"
echo Registro: %terrorBuildLog%
popd
exit /b %terrorResult%

:usage
echo Uso: BuildTerror.bat [Win32^|x64] [Debug^|Release]
popd
exit /b 2
