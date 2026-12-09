from pathlib import Path
import ctypes,os,json
root=Path(__file__).resolve().parents[2];game=root.parent/'game'
handles=[os.add_dll_directory(str(game/'bin/x64'))]
lib=ctypes.CDLL(str(game/'bin/x64/shaderapidx9.dll'),winmode=0x1100)
f=lib.CreateInterface;f.argtypes=[ctypes.c_char_p,ctypes.POINTER(ctypes.c_int)];f.restype=ctypes.c_void_p
results={}
for version in ['ShaderDeviceMgr001','ShaderDevice001']:
 status=ctypes.c_int(-1);pointer=f(version.encode(),ctypes.byref(status));results[version]={'pointer_valid':bool(pointer),'status':status.value}
status=ctypes.c_int(-1);pointer=f(b'TerrorUnknownInterface',ctypes.byref(status));results['unknown_rejected']=not pointer and status.value==1
print(json.dumps(results,indent=2),flush=True)
assert all(row['pointer_valid'] and row['status']==0 for row in results.values() if isinstance(row,dict)) and results['unknown_rejected']
