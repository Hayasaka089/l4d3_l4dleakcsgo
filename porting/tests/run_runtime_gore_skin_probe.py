"""Extract and exercise production skinning and impact loops, without a game session."""
from pathlib import Path
import subprocess

root = Path(__file__).resolve().parents[2]
source = (root/'game/client/terror/c_infected.cpp').read_text(encoding='cp1252')
out = root/'porting/build_validation/stutter_probe'
out.mkdir(parents=True, exist_ok=True)
start = source.index('static Vector TerrorBulletSurfaceVertex(')
end = source.index('\nstruct TerrorBulletVictim', start)
skin = source[start:end]
start = source.index('\t\tskinned.SetCount', source.index('void RecordTerrorBulletWound('))
end = source.index('\n\t\t\tfloat fraction;', start)
loop = source[start:end]
production = skin + '''
static void Optimized(const GetTriangles_MaterialBatch_t &mesh, const matrix3x4_t *skin,
                      std::vector<Vector> &output) {
 ProbeHdr header; const ProbeHdr *hdr=&header;
 CUtlVector<Vector> skinned; CUtlVector<uint8> ready;
''' + loop + '''
 for(int k=0;k<3;++k) output.push_back(world[k]);
 }
}
'''
(out/'runtime_gore_skin_production.inc').write_text(production, encoding='cp1252')
print(out)
setup = Path('C:/Program Files/Microsoft Visual Studio/2022/Community/VC/Auxiliary/Build/vcvars64.bat')
command = out/'check_gore.cmd'
command.write_text(f'''@echo off
call "{setup}" >nul
cl /nologo /std:c++17 /EHsc /O2 /MD /I"{out}" "{root / 'porting/tests/runtime_gore_skin_probe.cpp'}" /Fe:runtime_gore_skin_probe.exe /Fo:runtime_gore_skin_probe.obj
if errorlevel 1 exit /b 1
runtime_gore_skin_probe.exe
''')
result = subprocess.run(['cmd.exe', '/d', '/c', str(command)], cwd=out, capture_output=True, text=True)
(out/'gore_result.txt').write_text(result.stdout + result.stderr)
print(result.stdout + result.stderr)
raise SystemExit(result.returncode)
