@echo off
call "C:\Program Files\Microsoft Visual Studio\2022\Community\VC\Auxiliary\Build\vcvars64.bat" >nul
cl /nologo /O2 /MT /EHsc /std:c++14 /DNDEBUG /DCOMPILER_MSVC64 /DCOMPILER_MSVC /DPLATFORM_64BITS /DWIN32 /D_WIN32 /DWIN64 /D_WIN64 /D_CRT_SECURE_NO_WARNINGS /Ipublic /Ipublic/mathlib /Icommon porting/tools/benchmark_indirect_samples.cpp mathlib/halton.cpp /Fe:porting/benchmark_indirect_samples.exe /Fo:porting/ /link /MACHINE:X64

