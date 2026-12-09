from pathlib import Path
import ctypes as C,re,json
R=Path(__file__).resolve().parents[2];S=R/'materialsystem/stdshaders';O=R/'porting/shader_build/infected_tests';O.mkdir(exist_ok=True)
class Macro(C.Structure):_fields_=[('name',C.c_char_p),('value',C.c_char_p)]
d=C.WinDLL('d3dcompiler_47.dll');d.D3DCompileFromFile.argtypes=[C.c_wchar_p,C.c_void_p,C.c_void_p,C.c_char_p,C.c_char_p,C.c_uint,C.c_uint,C.POINTER(C.c_void_p),C.POINTER(C.c_void_p)];d.D3DCompileFromFile.restype=C.c_long
F=C.WINFUNCTYPE
def blob(p):
 if not p:return b''
 vt=C.cast(p,C.POINTER(C.POINTER(C.c_void_p))).contents
 ptr=F(C.c_void_p,C.c_void_p)(vt[3])(p);size=F(C.c_size_t,C.c_void_p)(vt[4])(p);data=C.string_at(ptr,size);F(C.c_ulong,C.c_void_p)(vt[2])(p);return data
results=[]
for name in ['infected_vs30','infected_ps30','infected_vs20','infected_ps20b']:
 source=S/(name+'.fxc');text=source.read_text();base={n:str(lo) for n,lo in re.findall(r'//\s*(?:STATIC|DYNAMIC):\s*"([A-Z_0-9]+)"\s*"(\d+)\.\.\d+"',text)}
 profile='vs_3_0' if 'vs30' in name else 'vs_2_0' if 'vs20' in name else 'ps_3_0' if 'ps30' in name else 'ps_2_b'
 base['SHADER_MODEL_'+profile.upper()]='1';base['_WIN32']='1'
 for variant in ['base','wounded']:
  values=dict(base)
  if variant=='wounded':
   for k,v in [('WOUNDS','1'),('SKINNING','1'),('COMPRESSED_VERTS','1'),('NUM_LIGHTS','1')]:
    if k in values:values[k]=v
  arr=(Macro*(len(values)+1))(*[Macro(k.encode(),v.encode()) for k,v in values.items()],Macro(None,None));code=C.c_void_p();err=C.c_void_p();hr=d.D3DCompileFromFile(str(source),arr,C.c_void_p(1),b'main',profile.encode(),1<<15,0,C.byref(code),C.byref(err));errors=blob(err).decode(errors='replace');binary=blob(code);passed=hr>=0 and bool(binary)
  if passed:(O/(name+'_'+variant+'.cso')).write_bytes(binary)
  results.append({'shader':name,'variant':variant,'pass':passed,'hresult':hex(hr&0xffffffff),'errors':errors,'bytes':len(binary)});print(name,variant,'PASS' if passed else 'FAIL',errors[:1500])
(R/'porting/logs/test_infected_native_hlsl.json').write_text(json.dumps(results,indent=2));raise SystemExit(0 if all(x['pass'] for x in results) else 1)
