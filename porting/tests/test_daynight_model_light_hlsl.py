from pathlib import Path
import sys,re,json,ctypes
sys.path.insert(0,str(Path(__file__).parent))
from test_daynight_baked_light_hlsl import Macro,compile_file,buf,SRC
OUT=Path.cwd()/'porting/shader_build/daynight_model_light'
OUT.mkdir(parents=True,exist_ok=True)
results=[]
for name,file in [('terror_vertexlit_and_unlit_generic_vs30','terror_vertexlit_and_unlit_generic_vs20.fxc'),('vertexlit_and_unlit_generic_vs30','vertexlit_and_unlit_generic_vs20.fxc'),('vertexlit_and_unlit_generic_bump_ps30','vertexlit_and_unlit_generic_bump_ps2x.fxc'),('phong_ps30','phong_ps20b.fxc')]:
    vs='_vs30' in name
    p=SRC/file
    inc=(SRC/'fxctmp9'/(name+'.inc')).read_text(encoding='latin1')
    inc=inc[inc.index('static const ShaderComboInformation_t'):]
    base={k:int(lo) for k,lo,hi in re.findall(r'\{ "(\w+)", (\d+), (\d+) \}',inc)}
    for k in re.findall(r'//\s*(?:STATIC|DYNAMIC):\s*"(\w+)"',p.read_text(encoding='latin1')): base.setdefault(k,0)
    base.update({'SHADER_MODEL_VS_3_0' if vs else 'SHADER_MODEL_PS_3_0':1,'DYNAMIC_ENVIRONMENT_SUN':1})
    if name=='phong_ps30': base.update(TERROR_MODEL_REFLECTION_FILTER=1,DECAL_BLEND_MODE=2)
    if 'bump_ps30' in name: base.update(TERROR_DECAL_RELIEF=1,DIFFUSELIGHTING=1)
    variants=[]
    if vs:
        for static in range(3):
            for dynamic in range(2):
                for blend in range(2):
                    variants.append(dict(STATICLIGHT3=static,DYNAMIC_LIGHT=dynamic,CSM_BLENDING=blend))
        variants.extend([dict(STATICLIGHT3=1,DYNAMIC_LIGHT=1,TREESWAY=1),dict(STATICLIGHT3=0,DYNAMIC_LIGHT=1,SKINNING=1,COMPRESSED_VERTS=1)])
    else:
        for static in range(2):
            for csm,mode in [(0,0),(1,0),(1,1),(1,2),(1,3)]:
                for num in [0,3]:
                    variants.append(dict(STATICLIGHT3=static,CASCADED_SHADOW_MAPPING=csm,CSM_MODE=mode,NUM_LIGHTS=num,AMBIENT_LIGHT=1))
        variants.append(dict(FLASHLIGHT=1,FLASHLIGHTSHADOWS=1,STATICLIGHT3=0,NUM_LIGHTS=0))
    for i,variant in enumerate(variants):
        defs=dict(base,**variant)
        macros=(Macro*(len(defs)+1))()
        for j,(k,v) in enumerate(defs.items()): macros[j]=Macro(k.encode(),str(v).encode())
        code,errors=ctypes.c_void_p(),ctypes.c_void_p()
        hr=compile_file(str(p),macros,None,b'main',b'vs_3_0' if vs else b'ps_3_0',0,ctypes.byref(code),ctypes.byref(errors),None)
        bytecode=buf(code); diag=buf(errors).decode('utf8','replace')
        if hr>=0: (OUT/(name+'_'+str(i)+'.cso')).write_bytes(bytecode)
        else: print(name,i,diag[-1800:],flush=True)
        results.append(dict(shader=name,variant=variant,hr=hr,diagnostics=diag))
    print(name,sum(r['hr']>=0 for r in results if r['shader']==name),'/',len(variants),flush=True)
(OUT/'results.json').write_text(json.dumps(results,indent=2))
print('TOTAL',sum(r['hr']>=0 for r in results),'/',len(results),flush=True)
sys.exit(int(any(r['hr']<0 for r in results)))

