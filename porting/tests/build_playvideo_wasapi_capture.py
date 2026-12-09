import subprocess
from pathlib import Path

def build():
    root=Path(__file__).resolve().parents[2]
    out=root/'porting/build_validation/playvideo_wasapi'
    out.mkdir(parents=True,exist_ok=True)
    source=Path(__file__).with_name('playvideo_wasapi_capture.cpp')
    setup=Path('C:/Program Files/Microsoft Visual Studio/2022/Community/VC/Auxiliary/Build/vcvars64.bat')
    exe=out/'capture.exe'
    cmd=out/'build.cmd'
    cmd.write_text(f'@echo off\ncall "{setup}" >nul\nif errorlevel 1 exit /b 1\ncl /nologo /std:c++17 /EHsc /O2 /MD "{source}" /Fe:"{exe}" ole32.lib uuid.lib\n')
    subprocess.run(['cmd.exe','/d','/c',str(cmd)],cwd=out,check=True)
    return exe

if __name__=='__main__':
    print(build())
