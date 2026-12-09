from pathlib import Path
import ctypes,os,json
root=Path(__file__).resolve().parents[2];game=root.parent/'game'
handles=[os.add_dll_directory(str(p)) for p in [game/'bin/x64',game/'left4dead3/bin/x64']]
lib=ctypes.CDLL(str(game/'left4dead3/bin/x64/client.dll'),winmode=0x1100)
f=lib.CreateInterface;f.argtypes=[ctypes.c_char_p,ctypes.POINTER(ctypes.c_int)];f.restype=ctypes.c_void_p
results={}
for version in ['VClient018','GameUI011']:
 status=ctypes.c_int(-1);p=f(version.encode(),ctypes.byref(status));results[version]={'pointer_valid':bool(p),'status':status.value}
status=ctypes.c_int(-1);p=f(b'TerrorUnknownInterface',ctypes.byref(status));results['unknown_rejected']=not p and status.value==1
print(json.dumps(results,indent=2),flush=True)
assert all(row['pointer_valid'] and row['status']==0 for row in results.values() if isinstance(row,dict)) and results['unknown_rejected']
