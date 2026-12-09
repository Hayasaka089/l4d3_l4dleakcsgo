@echo off
setlocal
pushd "%~dp0"
set "terrorPython=%USERPROFILE%\.cache\codex-runtimes\codex-primary-runtime\dependencies\python\python.exe"
if exist "%terrorPython%" (
 "%terrorPython%" porting\tools\assemble_everything_terror.py
) else (
 py -3 porting\tools\assemble_everything_terror.py
)
set "terrorResult=%errorlevel%"
popd
exit /b %terrorResult%
