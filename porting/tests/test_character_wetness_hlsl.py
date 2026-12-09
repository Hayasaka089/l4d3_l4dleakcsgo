"""Compile the actual Character entry point across the affected render paths."""
from pathlib import Path
import argparse
import ctypes
import json
import re
import subprocess
from types import SimpleNamespace

parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument('--d3dx9', action='store_true', help='Use the same d3dx9_43 compiler and flags=0 as the runtime')
parser.add_argument('--shader-root', type=Path, help='Compile installed source/include files; combo metadata still comes from the source tree')
args = parser.parse_args()

ROOT = Path(__file__).resolve().parents[2]
SRC = ROOT / 'materialsystem/stdshaders'
FXC = Path(r'C:/Program Files (x86)/Windows Kits/10/bin/10.0.22621.0/x64/fxc.exe')
OUT = ROOT / 'porting/shader_build/character_wetness_tests'
if args.d3dx9:
    OUT = OUT / 'd3dx9_43'
OUT.mkdir(parents=True, exist_ok=True)
results = []


def compile_command(cmd):
    if args.shader_root:
        cmd[-1] = str((args.shader_root / Path(cmd[-1]).name).resolve())
        cmd[cmd.index('/I')+1] = str(args.shader_root.resolve())
    if not args.d3dx9:
        return subprocess.run(cmd, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True)

    class Macro(ctypes.Structure):
        _fields_ = [('Name', ctypes.c_char_p), ('Definition', ctypes.c_char_p)]

    definitions = [cmd[i+1].split('=', 1) for i, value in enumerate(cmd) if value == '/D']
    macros = (Macro * (len(definitions)+1))()
    for index, (name, value) in enumerate(definitions):
        macros[index] = Macro(name.encode('ascii'), value.encode('ascii'))
    compiler = ctypes.WinDLL('d3dx9_43.dll')
    compile_file = compiler.D3DXCompileShaderFromFileW
    compile_file.restype = ctypes.c_long
    compile_file.argtypes = [ctypes.c_wchar_p, ctypes.POINTER(Macro), ctypes.c_void_p,
                            ctypes.c_char_p, ctypes.c_char_p, ctypes.c_uint,
                            ctypes.POINTER(ctypes.c_void_p), ctypes.POINTER(ctypes.c_void_p), ctypes.c_void_p]
    code, errors = ctypes.c_void_p(), ctypes.c_void_p()
    status = compile_file(cmd[-1], macros, None, b'main', cmd[cmd.index('/T')+1].encode('ascii'),
                          0, ctypes.byref(code), ctypes.byref(errors), None)

    def buffer_bytes(pointer):
        if not pointer:
            return b''
        vtable = ctypes.cast(pointer, ctypes.POINTER(ctypes.POINTER(ctypes.c_void_p)))[0]
        address = ctypes.WINFUNCTYPE(ctypes.c_void_p, ctypes.c_void_p)(vtable[3])(pointer)
        size = ctypes.WINFUNCTYPE(ctypes.c_uint, ctypes.c_void_p)(vtable[4])(pointer)
        data = ctypes.string_at(address, size)
        ctypes.WINFUNCTYPE(ctypes.c_ulong, ctypes.c_void_p)(vtable[2])(pointer)
        return data

    diagnostics = buffer_bytes(errors).decode('utf-8', errors='replace').rstrip('\0')
    bytecode = buffer_bytes(code)
    if status >= 0:
        Path(cmd[cmd.index('/Fo')+1]).write_bytes(bytecode)
    return SimpleNamespace(returncode=0 if status >= 0 else status, stdout=diagnostics)


variants = {
    'base': {},
    'lit': {'NUM_LIGHTS': 4},
    'masked_env': {'MASKS1': 1, 'MASKS2': 1, 'ENVMAP': 1, 'BUMPALPHAENVMASK': 1, 'NUM_LIGHTS': 2},
    'anisotropic': {'ANISOTROPY': 1, 'MASKS2': 1, 'NUM_LIGHTS': 2},
    'flashlight': {'FLASHLIGHT': 1, 'FLASHLIGHTDEPTHFILTERMODE': 0, 'NUM_LIGHTS': 1},
    'flashlight_shadow': {'FLASHLIGHT': 1, 'FLASHLIGHTDEPTHFILTERMODE': 1, 'NUM_LIGHTS': 1},
    'csm': {'CASCADED_SHADOW_MAPPING': 1, 'DYN_CSM_ENABLED': 1, 'CSM_MODE': 1, 'NUM_LIGHTS': 2},
    'selfillum': {'BASEALPHASELFILLUMMASK': 1, 'NUM_LIGHTS': 1},
    'preview': {'DOPREVIEW': 1},
    'warp': {'PHONGWARPTEXTURE': 1, 'FRESNELRANGESTEXTURE': 1, 'MASKS1': 1, 'NUM_LIGHTS': 2},
    'combined': {'MASKS1': 1, 'MASKS2': 1, 'ENVMAP': 1, 'ANISOTROPY': 1,
                 'AMBIENTREFLECTION': 1, 'USEBOUNCECOLOR': 1, 'SHADOWSATURATION': 1,
                 'PHONGWARPTEXTURE': 1, 'FRESNELRANGESTEXTURE': 1, 'FAKERIM': 1,
                 'CASCADED_SHADOW_MAPPING': 1, 'DYN_CSM_ENABLED': 1, 'CSM_MODE': 3, 'NUM_LIGHTS': 4},
}
# Character's C++ implementation binds character_ps30 on every draw.
# The unused legacy ps20b source already references constants above c31.
for profile, header in [('ps_3_0', 'character_ps30')]:
    arrays = (SRC / 'fxctmp9' / (header + '.inc')).read_text()
    arrays = arrays[arrays.index('static const ShaderComboInformation_t'):]
    base = {n: int(lo) for n, lo, hi in re.findall(r'\{ "(\w+)", (\d+), (\d+) \}', arrays)}
    # The shader build defines model-excluded combos to zero as well.
    for combo in re.findall(r'//\s*(?:STATIC|DYNAMIC):\s*"(\w+)"', (SRC / 'character_ps20b.fxc').read_text()):
        base.setdefault(combo, 0)
    for name, overrides in variants.items():
        if profile == 'ps_2_b' and name not in ('base', 'flashlight', 'preview'):
            continue
        defines = dict(base, **overrides)
        defines['SHADER_MODEL_' + profile.upper()] = 1
        cmd = [str(FXC), '/nologo', '/T', profile, '/E', 'main', '/I', str(SRC),
               '/Fo', str(OUT / (header + '_' + name + '.cso'))]
        for k, v in defines.items():
            cmd += ['/D', f'{k}={v}']
        cmd += [str(SRC / 'character_ps20b.fxc')]
        run = compile_command(cmd)
        results.append(dict(profile=profile, variant=name, exit=run.returncode, output=run.stdout))
        print(profile, name, 'PASS' if run.returncode == 0 else 'FAIL', flush=True)
        if run.returncode:
            print(run.stdout[-4000:], flush=True)
# Character v3 also changes the actual skinned vertex entry point.
arrays = (SRC / 'fxctmp9/character_vs30.inc').read_text()
arrays = arrays[arrays.index('static const ShaderComboInformation_t'):]
base = {n: int(lo) for n, lo, hi in re.findall(r'\{ "(\w+)", (\d+), (\d+) \}', arrays)}
for name, overrides in {
    'rigid': {}, 'skinned': {'SKINNING': 1},
    'compressed': {'SKINNING': 1, 'COMPRESSED_VERTS': 1},
    'flashlight': {'SKINNING': 1, 'COMPRESSED_VERTS': 1, 'FLASHLIGHT': 1},
    'bounce': {'SKINNING': 1, 'USEBOUNCECOLOR': 1, 'NUM_LIGHTS': 4},
}.items():
    defines = dict(base, **overrides, SHADER_MODEL_VS_3_0=1)
    cmd = [str(FXC), '/nologo', '/T', 'vs_3_0', '/E', 'main', '/I', str(SRC),
           '/Fo', str(OUT / ('character_vs30_' + name + '.cso'))]
    for k, v in defines.items():
        cmd += ['/D', f'{k}={v}']
    cmd += [str(SRC / 'character_vs20.fxc')]
    run = compile_command(cmd)
    results.append(dict(profile='vs_3_0', variant=name, exit=run.returncode, output=run.stdout))
    print('vs_3_0', name, 'PASS' if run.returncode == 0 else 'FAIL', flush=True)
    if run.returncode:
        print(run.stdout[-4000:], flush=True)
for shader, profile in (('terror_visual_filter_ps30', 'ps_3_0'), ('terror_visual_filter_vs30', 'vs_3_0')):
    cmd = [str(FXC), '/nologo', '/T', profile, '/E', 'main', '/I', str(SRC),
           '/Fo', str(OUT / (shader + '.cso')), str(SRC / (shader + '.fxc'))]
    run = compile_command(cmd)
    results.append(dict(profile=profile, variant=shader, exit=run.returncode, output=run.stdout))
    print(profile, shader, 'PASS' if run.returncode == 0 else 'FAIL', flush=True)
    if run.returncode:
        print(run.stdout[-4000:], flush=True)

report = 'test_character_wetness_d3dx9.json' if args.d3dx9 else 'test_character_wetness_hlsl.json'
if args.shader_root:
    report = report.replace('.json', '_deployed.json')
(ROOT / 'porting/logs' / report).write_text(json.dumps(results, indent=2))
raise SystemExit(any(r['exit'] for r in results))
