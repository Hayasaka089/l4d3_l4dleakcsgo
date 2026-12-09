from pathlib import Path
import re,subprocess,json,struct
ROOT=Path(__file__).resolve().parents[2]
SRC=ROOT/'materialsystem/stdshaders'
FXC=Path(r'C:/Program Files (x86)/Windows Kits/10/bin/10.0.22621.0/x64/fxc.exe')
OUT=ROOT/'porting/shader_build/seamless_detail_tests';OUT.mkdir(parents=True,exist_ok=True)
results=[]
for variant,source,profile in [('vs30','vs20','vs_3_0'),('ps30','ps2x','ps_3_0'),('ps20b','ps2x','ps_2_b')]:
 name='terror_vertexlit_and_unlit_generic_'+variant
 header=(SRC/'fxctmp9'/(name+'.inc')).read_text()
 arrays=header[header.index('static const ShaderComboInformation_t'):]
 macros={n:int(lo) for n,lo,hi in re.findall(r'\{ "(\w+)", (\d+), (\d+) \}',arrays)}
 for detail in [0,1]:
  defs=dict(macros,SEAMLESS_DETAIL=detail,DETAILTEXTURE=1,DOPIXELFOG=1,SHADERCOMBO=0)
  defs['SHADER_MODEL_'+profile.upper()]=1
  output=OUT/(variant+'_detail'+str(detail)+'.cso')
  cmd=[str(FXC),'/nologo','/T',profile,'/E','main','/I',str(SRC),'/Fo',str(output)]
  for k,v in defs.items():cmd.extend(['/D',k+'='+str(v)])
  cmd.append(str(SRC/('terror_vertexlit_and_unlit_generic_'+source+'.fxc')))
  p=subprocess.run(cmd,stdout=subprocess.PIPE,stderr=subprocess.STDOUT,text=True)
  result={'variant':variant,'detail':detail,'exit':p.returncode,'output':p.stdout[-5000:]}
  results.append(result);print(variant,detail,p.returncode,flush=True)
  if p.returncode:print(p.stdout[-3000:],flush=True)
(ROOT/'porting/logs/test_seamless_detail_hlsl.json').write_text(json.dumps(results,indent=2))
raise SystemExit(any(x['exit'] for x in results))
