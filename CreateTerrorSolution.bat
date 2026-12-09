@echo off
setlocal
pushd "%~dp0"

if not exist porting\logs mkdir porting\logs
"%SystemRoot%\System32\WindowsPowerShell\v1.0\powershell.exe" -NoLogo -NoProfile -NonInteractive -ExecutionPolicy Bypass -File "porting\tools\generate_terror_vpc.ps1"
set "terrorResult=%errorlevel%"
if exist porting\logs\generate_terror_vpc.log type porting\logs\generate_terror_vpc.log

popd
exit /b %terrorResult%
