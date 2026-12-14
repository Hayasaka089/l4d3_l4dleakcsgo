@echo off
call "C:\Program Files\Microsoft Visual Studio\2022\Community\VC\Auxiliary\Build\vcvars64.bat" >nul
cl @"C:\Users\jeffe\Downloads\l4d3-csgo\l4d3-csgobranch\engine\build_terror\large_world_verify\writebsp.rsp" >"C:\Users\jeffe\Downloads\l4d3-csgo\l4d3-csgobranch\engine\build_terror\large_world_verify\writebsp_compile.log" 2>&1
echo utils/vbsp/writebsp.cpp %errorlevel%
cl @"C:\Users\jeffe\Downloads\l4d3-csgo\l4d3-csgobranch\engine\build_terror\large_world_verify\detailobjects.rsp" >"C:\Users\jeffe\Downloads\l4d3-csgo\l4d3-csgobranch\engine\build_terror\large_world_verify\detailobjects_compile.log" 2>&1
echo utils/vbsp/detailobjects.cpp %errorlevel%
cl @"C:\Users\jeffe\Downloads\l4d3-csgo\l4d3-csgobranch\engine\build_terror\large_world_verify\ivp.rsp" >"C:\Users\jeffe\Downloads\l4d3-csgo\l4d3-csgobranch\engine\build_terror\large_world_verify\ivp_compile.log" 2>&1
echo utils/vbsp/ivp.cpp %errorlevel%
cl @"C:\Users\jeffe\Downloads\l4d3-csgo\l4d3-csgobranch\engine\build_terror\large_world_verify\staticprop.rsp" >"C:\Users\jeffe\Downloads\l4d3-csgo\l4d3-csgobranch\engine\build_terror\large_world_verify\staticprop_compile.log" 2>&1
echo utils/vbsp/staticprop.cpp %errorlevel%
cl @"C:\Users\jeffe\Downloads\l4d3-csgo\l4d3-csgobranch\engine\build_terror\large_world_verify\WaterDist.rsp" >"C:\Users\jeffe\Downloads\l4d3-csgo\l4d3-csgobranch\engine\build_terror\large_world_verify\WaterDist_compile.log" 2>&1
echo utils/vvis/WaterDist.cpp %errorlevel%
cl @"C:\Users\jeffe\Downloads\l4d3-csgo\l4d3-csgobranch\engine\build_terror\large_world_verify\leaf_ambient_lighting.rsp" >"C:\Users\jeffe\Downloads\l4d3-csgo\l4d3-csgobranch\engine\build_terror\large_world_verify\leaf_ambient_lighting_compile.log" 2>&1
echo utils/vrad/leaf_ambient_lighting.cpp %errorlevel%
cl @"C:\Users\jeffe\Downloads\l4d3-csgo\l4d3-csgobranch\engine\build_terror\large_world_verify\trace.rsp" >"C:\Users\jeffe\Downloads\l4d3-csgo\l4d3-csgobranch\engine\build_terror\large_world_verify\trace_compile.log" 2>&1
echo utils/vrad/trace.cpp %errorlevel%
cl @"C:\Users\jeffe\Downloads\l4d3-csgo\l4d3-csgobranch\engine\build_terror\large_world_verify\vismat.rsp" >"C:\Users\jeffe\Downloads\l4d3-csgo\l4d3-csgobranch\engine\build_terror\large_world_verify\vismat_compile.log" 2>&1
echo utils/vrad/vismat.cpp %errorlevel%
cl @"C:\Users\jeffe\Downloads\l4d3-csgo\l4d3-csgobranch\engine\build_terror\large_world_verify\vrad.rsp" >"C:\Users\jeffe\Downloads\l4d3-csgo\l4d3-csgobranch\engine\build_terror\large_world_verify\vrad_compile.log" 2>&1
echo utils/vrad/vrad.cpp %errorlevel%
cl @"C:\Users\jeffe\Downloads\l4d3-csgo\l4d3-csgobranch\engine\build_terror\large_world_verify\vraddetailprops.rsp" >"C:\Users\jeffe\Downloads\l4d3-csgo\l4d3-csgobranch\engine\build_terror\large_world_verify\vraddetailprops_compile.log" 2>&1
echo utils/vrad/vraddetailprops.cpp %errorlevel%
cl @"C:\Users\jeffe\Downloads\l4d3-csgo\l4d3-csgobranch\engine\build_terror\large_world_verify\vraddisps.rsp" >"C:\Users\jeffe\Downloads\l4d3-csgo\l4d3-csgobranch\engine\build_terror\large_world_verify\vraddisps_compile.log" 2>&1
echo utils/vrad/vraddisps.cpp %errorlevel%
cl @"C:\Users\jeffe\Downloads\l4d3-csgo\l4d3-csgobranch\engine\build_terror\large_world_verify\vbspinfo.rsp" >"C:\Users\jeffe\Downloads\l4d3-csgo\l4d3-csgobranch\engine\build_terror\large_world_verify\vbspinfo_compile.log" 2>&1
echo utils/vbspinfo/vbspinfo.cpp %errorlevel%
cl @"C:\Users\jeffe\Downloads\l4d3-csgo\l4d3-csgobranch\engine\build_terror\large_world_verify\scratchpad_helpers.rsp" >"C:\Users\jeffe\Downloads\l4d3-csgo\l4d3-csgobranch\engine\build_terror\large_world_verify\scratchpad_helpers_compile.log" 2>&1
echo utils/common/scratchpad_helpers.cpp %errorlevel%
