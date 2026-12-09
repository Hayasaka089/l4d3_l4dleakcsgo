@echo off
call "C:\Program Files\Microsoft Visual Studio\2022\Community\VC\Auxiliary\Build\vcvarsall.bat" x64_x86
rem
set "PATH=C:\Temp\terror-build-tools\msys64\usr\bin;%PATH%"
set VSLANG=1033
"C:\Temp\terror-build-tools\msys64\usr\bin\bash.exe" "%~dp0build_ffmpeg_win32.sh"
