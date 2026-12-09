@echo off
call "C:\Program Files\Microsoft Visual Studio\2022\Community\VC\Auxiliary\Build\vcvarsall.bat" %1 >nul
if errorlevel 1 exit /b 1
if "%1"=="x64" (set "taskCompiler=/DCOMPILER_MSVC64 /DCOMPILER_MSVC /DPLATFORM_64BITS") else (set "taskCompiler=/DCOMPILER_MSVC32 /DCOMPILER_MSVC")
cl %taskCompiler% /nologo /EHsc /std:c++17 /DTERROR /DWIN32 /D_WINDOWS /D_CRT_SECURE_NO_WARNINGS /I"C:\Users\GUSTAVO POLONIO\Downloads\cstrike15_src-master\l4d3-csgobranch\public" /I"C:\Users\GUSTAVO POLONIO\Downloads\cstrike15_src-master\l4d3-csgobranch\common" /I"C:\Users\GUSTAVO POLONIO\Downloads\cstrike15_src-master\l4d3-csgobranch\public\tier0" /I"C:\Users\GUSTAVO POLONIO\Downloads\cstrike15_src-master\l4d3-csgobranch\public\tier1" "C:\Users\GUSTAVO POLONIO\Downloads\cstrike15_src-master\l4d3-csgobranch\porting\tests\test_studio_disk_layout.cpp" /Fo"C:\Users\GUSTAVO POLONIO\Downloads\cstrike15_src-master\l4d3-csgobranch\porting\tests/studio_layout_%1.obj" /Fe"C:\Users\GUSTAVO POLONIO\Downloads\cstrike15_src-master\l4d3-csgobranch\porting\tests/studio_layout_%1.exe"
if errorlevel 1 exit /b 1
"C:\Users\GUSTAVO POLONIO\Downloads\cstrike15_src-master\l4d3-csgobranch\porting\tests/studio_layout_%1.exe"
