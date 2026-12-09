from pathlib import Path
import ctypes, re, json, os, sys
ROOT=Path.cwd()
SRC=ROOT/'materialsystem/stdshaders'
OUT=ROOT/'porting/shader_build/daynight_baked_light';OUT.mkdir(parents=True,exist_ok=True)
class Macro(ctypes.Structure):
    _fields_=[('Name',ctypes.c_char_p),('Definition',ctypes.c_char_p)]
dll=ctypes.WinDLL('d3dx9_43.dll')
compile_file=dll.D3DXCompileShaderFromFileW
compile_file.restype=ctypes.c_long
compile_file.argtypes=[ctypes.c_wchar_p,ctypes.POINTER(Macro),ctypes.c_void_p,ctypes.c_char_p,ctypes.c_char_p,ctypes.c_uint,ctypes.POINTER(ctypes.c_void_p),ctypes.POINTER(ctypes.c_void_p),ctypes.c_void_p]
def buf(pointer):
    if not pointer: return b''
    vt=ctypes.cast(pointer,ctypes.POINTER(ctypes.POINTER(ctypes.c_void_p)))[0]
    addr=ctypes.WINFUNCTYPE(ctypes.c_void_p,ctypes.c_void_p)(vt[3])(pointer)
    size=ctypes.WINFUNCTYPE(ctypes.c_uint,ctypes.c_void_p)(vt[4])(pointer)
    data=ctypes.string_at(addr,size)
    ctypes.WINFUNCTYPE(ctypes.c_ulong,ctypes.c_void_p)(vt[2])(pointer)
    return data
def compile_variant(file, name, variant, defs):
    macros=(Macro*(len(defs)+1))()
    for i,(k,v) in enumerate(defs.items()):
        macros[i]=Macro(k.encode(),str(v).encode())
    code,errors=ctypes.c_void_p(),ctypes.c_void_p()
    hr=compile_file(str(file),macros,None,b'main',b'ps_3_0',0,ctypes.byref(code),ctypes.byref(errors),None)
    bytecode=buf(code); diag=buf(errors).decode('utf8','replace')
    if hr>=0: (OUT/(name+'_'+variant+'.cso')).write_bytes(bytecode)
    print(name,variant,'PASS' if hr>=0 else 'FAIL',flush=True)
    if hr<0: print(diag[-1600:],flush=True)
    return {'shader':name,'variant':variant,'hr':hr,'diagnostics':diag}
def main():
    results=[]
    for name,file in [('lightmappedgeneric_ps30','lightmappedgeneric_ps2x.fxc'),('lightmapped_4wayblend_ps30','lightmapped_4wayblend_ps20b.fxc')]:
        p=SRC/file
        inc=(SRC/'fxctmp9'/(name+'.inc')).read_text(encoding='latin1')
        inc=inc[inc.index('static const ShaderComboInformation_t'):]
        base={k:int(lo) for k,lo,hi in re.findall(r'\{ "(\w+)", (\d+), (\d+) \}',inc)}
        for k in re.findall(r'//\s*(?:STATIC|DYNAMIC):\s*"(\w+)"',p.read_text(encoding='latin1')):
            base.setdefault(k,0)
        base.update(SHADER_MODEL_PS_3_0=1,DYNAMIC_ENVIRONMENT_SUN=1,DETAIL_BLEND_MODE=12)
        if name.startswith('lightmappedgeneric'): base['TERROR_WORLD_RANGE_FOG']=1
        for csm,mode in [(0,0),(1,0),(1,1),(1,2),(1,3)]:
            for bump in [0,1,2]:
                for blend in ([0] if not csm else [0,1]):
                    variant=f'csm{csm}_mode{mode}_bump{bump}_blend{blend}'
                    defs=dict(base,CASCADED_SHADOW_MAPPING=csm,CSM_MODE=mode,BUMPMAP=bump,CSM_BLENDING=blend)
                    results.append(compile_variant(p,name,variant,defs))
    for mode in range(4):
        results.append(compile_variant(SRC/'grass_ps30.fxc','grass_ps30',f'mode{mode}',{'SHADER_MODEL_PS_3_0':1,'CSM_MODE':mode}))
    (OUT/'results.json').write_text(json.dumps(results,indent=2))
    print('TOTAL',sum(r['hr']>=0 for r in results),'/',len(results),flush=True)
    return int(any(r['hr']<0 for r in results))
if __name__=='__main__': raise SystemExit(main())

