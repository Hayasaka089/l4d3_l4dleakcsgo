@echo off
call "C:\Program Files\Microsoft Visual Studio\2022\Community\VC\Auxiliary\Build\vcvars64.bat" >nul
cl @"C:\Users\jeffe\Downloads\l4d3-csgo\l4d3-csgobranch\engine\build_terror\large_world_verify\CMODEL_BSP.CPP.rsp" >"C:\Users\jeffe\Downloads\l4d3-csgo\l4d3-csgobranch\engine\build_terror\large_world_verify\CMODEL_BSP.CPP.log" 2>&1
echo CMODEL_BSP.CPP %errorlevel%
cl @"C:\Users\jeffe\Downloads\l4d3-csgo\l4d3-csgobranch\engine\build_terror\large_world_verify\MODELLOADER.CPP.rsp" >"C:\Users\jeffe\Downloads\l4d3-csgo\l4d3-csgobranch\engine\build_terror\large_world_verify\MODELLOADER.CPP.log" 2>&1
echo MODELLOADER.CPP %errorlevel%
cl @"C:\Users\jeffe\Downloads\l4d3-csgo\l4d3-csgobranch\engine\build_terror\large_world_verify\CMODEL.CPP.rsp" >"C:\Users\jeffe\Downloads\l4d3-csgo\l4d3-csgobranch\engine\build_terror\large_world_verify\CMODEL.CPP.log" 2>&1
echo CMODEL.CPP %errorlevel%
cl @"C:\Users\jeffe\Downloads\l4d3-csgo\l4d3-csgobranch\engine\build_terror\large_world_verify\SPATIALPARTITION.CPP.rsp" >"C:\Users\jeffe\Downloads\l4d3-csgo\l4d3-csgobranch\engine\build_terror\large_world_verify\SPATIALPARTITION.CPP.log" 2>&1
echo SPATIALPARTITION.CPP %errorlevel%
