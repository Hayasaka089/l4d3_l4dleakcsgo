"""Compile representative production LightmappedGeneric permutations; no deployment."""
from pathlib import Path
import ctypes as C
import json
import re
R = Path(__file__).resolve().parents[2]
S = R / 'materialsystem/stdshaders'
class Macro(C.Structure):
    _fields_ = [('name', C.c_char_p), ('value', C.c_char_p)]
d = C.WinDLL('d3dcompiler_47.dll')
d.D3DCompileFromFile.argtypes = [C.c_wchar_p, C.c_void_p, C.c_void_p, C.c_char_p, C.c_char_p, C.c_uint, C.c_uint, C.POINTER(C.c_void_p), C.POINTER(C.c_void_p)]
d.D3DCompileFromFile.restype = C.c_long
F = C.WINFUNCTYPE
def blob(p):
    if not p: return b''
    vt = C.cast(p, C.POINTER(C.POINTER(C.c_void_p))).contents
    ptr = F(C.c_void_p, C.c_void_p)(vt[3])(p)
    size = F(C.c_size_t, C.c_void_p)(vt[4])(p)
    data = C.string_at(ptr, size)
    F(C.c_ulong, C.c_void_p)(vt[2])(p)
    return data
source = S / 'lightmappedgeneric_ps2x.fxc'
base = {n: lo for n, lo in re.findall(r'//\s*(?:STATIC|DYNAMIC):\s*"([A-Z_0-9]+)"\s*"(\d+)\.\.\d+"', source.read_text())}
base.update(_WIN32='1', BUMPMASK='0', PIXELFOGTYPE='0', DETAIL_BLEND_MODE='12', FASTPATH='1', FLASHLIGHTSHADOWS='0', SHADER_SRGB_READ='0')
variants = [('plain', {}), ('normal', {'BUMPMAP': '1'}), ('reflection', {'BUMPMAP': '1', 'CUBEMAP': '1'}), ('ssbump', {'BUMPMAP': '2', 'CUBEMAP': '1'}), ('seamless', {'SEAMLESS': '1', 'BUMPMAP':'1'})]
variants += [('detail' + str(mode), {'BUMPMAP':'1', 'DETAIL_BLEND_MODE':str(mode)}) for mode in [0,7,10,11]]
variants += [('dual_normal', {'BUMPMAP':'1','BUMPMAP2':'1','ADDBUMPMAPS':'1','CUBEMAP':'1'}), ('layered', {'BUMPMAP':'1','BUMPMAP2':'1','BASETEXTURE2':'1','FANCY_BLENDING':'1','DETAIL_BLEND_MODE':'0'}), ('mask', {'BUMPMAP':'1','CUBEMAP':'1','NORMALMAPALPHAENVMAPMASK':'1'}), ('envmask', {'BUMPMAP':'1','CUBEMAP':'1','ENVMAPMASK':'1'}), ('anisotropy', {'BUMPMAP':'1','CUBEMAP':'1','ENVMAPANISOTROPY':'1'}), ('csm_phong', {'BUMPMAP':'1','CUBEMAP':'1','CASCADED_SHADOW_MAPPING':'1','CSM_MODE':'1','CSM_BLENDING':'1','PHONG':'1'}), ('preview', {'BUMPMAP':'1','LIGHTING_PREVIEW':'1'}), ('slowpath', {'BUMPMAP':'1','CUBEMAP':'2','FASTPATH':'0'})]
variants += [('detail2', {'BUMPMAP':'1','BUMPMAP2':'1','BASETEXTURE2':'1','DETAIL_BLEND_MODE':'0','DETAIL2':'1'}), ('csm_max', {'BUMPMAP':'1','BUMPMAP2':'1','BASETEXTURE2':'1','FANCY_BLENDING':'3','DETAIL_BLEND_MODE':'0','DETAIL2':'1','CUBEMAP':'2','ENVMAPMASK':'1','CASCADED_SHADOW_MAPPING':'1','CSM_MODE':'3','CSM_BLENDING':'1','PHONG':'1'}), ('encoded_detail9', {'DETAIL_BLEND_MODE':'9'})]
results=[]
for profile in ['ps_3_0', 'ps_2_b', 'ps_2_0']:
    for name, overrides in variants:
        if profile != 'ps_3_0' and name in ['csm_phong','envmask','detail2','csm_max']: continue
        if profile == 'ps_2_0' and name in ['dual_normal','layered','anisotropy']: continue
        values = dict(base, **overrides)
        values['SHADER_MODEL_'+profile.upper()] = '1'
        arr = (Macro*(len(values)+1))(*[Macro(k.encode(),v.encode()) for k,v in values.items()],Macro(None,None))
        code=C.c_void_p(); err=C.c_void_p()
        hr=d.D3DCompileFromFile(str(source),arr,C.c_void_p(1),b'main',profile.encode(),1<<15,0,C.byref(code),C.byref(err))
        errors=blob(err).decode(errors='replace'); binary=blob(code)
        passed=hr>=0 and bool(binary)
        results.append(dict(profile=profile,variant=name,passed=passed,bytes=len(binary),errors=errors))
        print(profile,name,'PASS' if passed else 'FAIL',errors[:1600] if not passed else '',flush=True)
out=R/'porting/logs/lightmapped_surface_hlsl.json'
out.parent.mkdir(exist_ok=True)
out.write_text(json.dumps(results,indent=2))
raise SystemExit(0 if all(x['passed'] for x in results) else 1)
