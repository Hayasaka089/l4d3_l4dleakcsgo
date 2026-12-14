@echo off
call "C:\Program Files\Microsoft Visual Studio\2022\Community\VC\Auxiliary\Build\vcvars64.bat" >nul
cd /d "C:\Users\jeffe\Downloads\l4d3-csgo\l4d3-csgobranch\game\server"
link.exe @terrain_link.rsp > terrain_link.log 2>&1
exit /b %errorlevel%
