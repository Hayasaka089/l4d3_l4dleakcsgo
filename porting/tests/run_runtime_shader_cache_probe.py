"""Prepare an executable regression probe from the actual production functions."""
from pathlib import Path
import subprocess

root = Path(__file__).resolve().parents[2]
source = (root / 'materialsystem/shaderapidx9/vertexshaderdx8.cpp').read_text(encoding='cp1252')
out = root / 'porting/build_validation/stutter_probe'
out.mkdir(parents=True, exist_ok=True)
include_start = source.index('class CDxInclude :')
include_end = source.index('#endif // not POSIX', include_start)
cache_start = source.index('static ConVar mat_terror_shader_disk_cache')
cache_end = source.index('\n#endif', cache_start)
(out / 'runtime_shader_cache_production.inc').write_text(
    source[include_start:include_end] + source[cache_start:cache_end], encoding='cp1252')
print(out)
setup = Path('C:/Program Files/Microsoft Visual Studio/2022/Community/VC/Auxiliary/Build/vcvars64.bat')
command = out/'check_shader.cmd'
command.write_text(f'''@echo off
call "{setup}" >nul
cl /nologo /std:c++17 /EHsc /O2 /MD /I"{root / 'thirdparty/dxsdk/include'}" /I"{out}" "{root / 'porting/tests/runtime_shader_cache_probe.cpp'}" /Fe:runtime_shader_cache_probe.exe /Fo:runtime_shader_cache_probe.obj /link "{root / 'runtime/lib/x64/sdk/d3dx9.lib'}" advapi32.lib
if errorlevel 1 exit /b 1
runtime_shader_cache_probe.exe
''')
result = subprocess.run(['cmd.exe', '/d', '/c', str(command)], cwd=out, capture_output=True, text=True)
(out/'shader_result.txt').write_text(result.stdout + result.stderr)
print(result.stdout + result.stderr)
raise SystemExit(result.returncode)
