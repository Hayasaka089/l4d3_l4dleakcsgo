from pathlib import Path
import ctypes,re,json,sys
sys.path.insert(0,str(Path(__file__).parent))
from test_daynight_baked_light_hlsl import Macro,compile_file,buf,SRC
OUT=Path.cwd()/'porting/shader_build/daynight_model_light_followup';OUT.mkdir(parents=True,exist_ok=True)
results=[]
for name,file in [('terror_vertexlit_and_unlit_generic_vs20','terror_vertexlit_and_unlit_generic_vs20.fxc'),('vertexlit_and_unlit_generic_vs20','vertexlit_and_unlit_generic_vs20.fxc'),('vertexlit_and_unlit_generic_bump_vs20','vertexlit_and_unlit_generic_bump_vs20.fxc'),('phong_vs20','phong_vs20.fxc')]:
    p=SRC/file
    inc=(SRC/'fxctmp9'/(name+'.inc')).read_text(encoding='latin1')
    inc=inc[inc.index('static const ShaderComboInformation_t'):]
    base={k:int(lo) for k,lo,hi in re.findall(r'\{ "(\w+)", (\d+), (\d+) \}',inc)}
    for k in re.findall(r'//\s*(?:STATIC|DYNAMIC):\s*"(\w+)"',p.read_text(encoding='latin1')): base.setdefault(k,0)
    base.update(SHADER_MODEL_VS_2_0=1,DYNAMIC_ENVIRONMENT_SUN=1)
    variants=[]
    if name.startswith('terror_') or name=='vertexlit_and_unlit_generic_vs20':
        for csm in [0,1]:
            for static in range(3):
                if not csm and static: continue
                for dyn in range(2):
                    for blend in range(2):
                        variants.append(dict(CASCADED_SHADOW_MAPPING=csm,STATICLIGHT3=static,DYNAMIC_LIGHT=dyn,CSM_BLENDING=blend))
        variants.append(dict(SKINNING=1,COMPRESSED_VERTS=1,DYNAMIC_LIGHT=1))
    else:
        for static in range(2 if name=='phong_vs20' else 3):
            for csm in [0,1]:
                variants.append(dict(STATICLIGHT3=static,CASCADED_SHADOW_MAPPING=csm))
    for i,v in enumerate(variants):
        defs=dict(base,**v); macros=(Macro*(len(defs)+1))()
        for j,(k,val) in enumerate(defs.items()): macros[j]=Macro(k.encode(),str(val).encode())
        code,errors=ctypes.c_void_p(),ctypes.c_void_p()
        hr=compile_file(str(p),macros,None,b'main',b'vs_2_0',0,ctypes.byref(code),ctypes.byref(errors),None)
        bytecode=buf(code);diag=buf(errors).decode('utf8','replace')
        if hr>=0: (OUT/(name+'_'+str(i)+'.cso')).write_bytes(bytecode)
        else: print(name,v,diag[-1600:],flush=True)
        results.append(dict(shader=name,variant=v,hr=hr,diagnostics=diag))
    print(name,sum(r['hr']>=0 for r in results if r['shader']==name),'/',len(variants),flush=True)
(OUT/'results.json').write_text(json.dumps(results,indent=2))
print('TOTAL',sum(r['hr']>=0 for r in results),'/',len(results),flush=True)
sys.exit(int(any(r['hr']<0 for r in results)))

