@echo off
setlocal
pushd "%~dp0" || exit /b 1
set "terrorScript=porting\tools\assemble_everything_terror.py"
set "terrorPython=%USERPROFILE%\.cache\codex-runtimes\codex-primary-runtime\dependencies\python\python.exe"
if not exist "%terrorScript%" (
    echo ERROR: Missing %terrorScript%
    popd
    exit /b 1
)
if exist "%terrorPython%" (
    "%terrorPython%" "%terrorScript%" %*
) else (
    where py >nul 2>&1
    if errorlevel 1 (
        python "%terrorScript%" %*
    ) else (
        py -3 "%terrorScript%" %*
    )
)
set "terrorResult=%errorlevel%"
popd
exit /b %terrorResult%
