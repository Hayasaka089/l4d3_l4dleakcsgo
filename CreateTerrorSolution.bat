@echo off
rem The canonical projects already contain Terror's native build settings.
rem Refresh them in place; do not overwrite them with stale single-architecture VPC outputs.
call "%~dp0CreateEverythingTerror.bat" %*
exit /b %errorlevel%
