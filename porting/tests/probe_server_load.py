import os,ctypes,json
from pathlib import Path
r=Path(__file__).resolve().parents[2];game=r.parent/'game';handles=[os.add_dll_directory(str(p)) for p in [game/'bin/x64',game/'left4dead3/bin/x64']]
lib=ctypes.CDLL(str(game/'left4dead3/bin/x64/server.dll'),winmode=0x1100)
factory=lib.CreateInterface;factory.argtypes=[ctypes.c_char_p,ctypes.POINTER(ctypes.c_int)];factory.restype=ctypes.c_void_p
results={}
for version in ['ServerGameDLL005', 'ServerGameEnts001', 'ServerGameClients004']:
 status=ctypes.c_int(-1);ptr=factory(version.encode(),ctypes.byref(status));results[version]={'pointer_valid':bool(ptr),'status':status.value}
status=ctypes.c_int(-1);ptr=factory(b'TerrorUnknownInterface',ctypes.byref(status));results['unknown_rejected']=not ptr and status.value==1
print(json.dumps(results,indent=2),flush=True)
assert all(v['pointer_valid'] and v['status']==0 for v in results.values() if isinstance(v,dict)) and results['unknown_rejected']
