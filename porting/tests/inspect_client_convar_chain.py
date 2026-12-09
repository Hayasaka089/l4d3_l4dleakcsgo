import ctypes as c, os
from pathlib import Path
client_path=Path.cwd()/'game/client/build_terror/x64/Release/client.dll'
root=Path.cwd().parent/'game'
os.chdir(root)
paths=[root/'bin/x64',root/'left4dead3/bin/x64',root/'bin']
dirs=[os.add_dll_directory(str(p)) for p in paths if p.exists()]
k=c.WinDLL('kernel32',use_last_error=True)
k.SetErrorMode(3)
print('loading client',flush=True)
m=c.WinDLL(str(client_path))
print('loaded',hex(m._handle),flush=True)
d=c.WinDLL(str(Path('C:/Program Files (x86)/Windows Kits/10/Debuggers/x64/dbghelp.dll')))
k.GetCurrentProcess.restype=c.c_void_p;proc=k.GetCurrentProcess()
d.SymInitialize.argtypes=[c.c_void_p,c.c_char_p,c.c_bool];d.SymInitialize(proc,None,False)
d.SymLoadModuleEx.argtypes=[c.c_void_p,c.c_void_p,c.c_char_p,c.c_char_p,c.c_ulonglong,c.c_ulong,c.c_void_p,c.c_ulong];d.SymLoadModuleEx.restype=c.c_ulonglong
base=d.SymLoadModuleEx(proc,None,str(client_path).encode(),b'client',m._handle,0,None,0)
class SI(c.Structure):
 _fields_=[('SizeOfStruct',c.c_ulong),('TypeIndex',c.c_ulong),('Reserved',c.c_ulonglong*2),('Index',c.c_ulong),('Size',c.c_ulong),('ModBase',c.c_ulonglong),('Flags',c.c_ulong),('Value',c.c_ulonglong),('Address',c.c_ulonglong),('Register',c.c_ulong),('Scope',c.c_ulong),('Tag',c.c_ulong),('NameLen',c.c_ulong),('MaxNameLen',c.c_ulong),('Name',c.c_char*1024)]
s=SI();s.SizeOfStruct=88;s.MaxNameLen=1024
d.SymFromName.argtypes=[c.c_void_p,c.c_char_p,c.POINTER(SI)]
r=d.SymFromName(proc,b'client!ConCommandBase::s_pConCommandBases',c.byref(s));print('symbol',r,hex(s.Address),flush=True)
if r:
 d.SymFromAddr.argtypes=[c.c_void_p,c.c_ulonglong,c.POINTER(c.c_ulonglong),c.POINTER(SI)]
 def symbol(addr):
  out=SI();out.SizeOfStruct=88;out.MaxNameLen=1024;delta=c.c_ulonglong()
  if d.SymFromAddr(proc,addr,c.byref(delta),c.byref(out)): return str(out.Name)+ '+' +hex(delta.value)
  return '?'
 import struct
 raw=c.string_at(m._handle,0x2000000)
 heavy=SI();heavy.SizeOfStruct=88;heavy.MaxNameLen=1024
 d.SymFromName(proc,b'client!damage_impact_heavy',c.byref(heavy))
 target=heavy.Address+24
 print('target',hex(target),flush=True)
 for pos in range(len(raw)-7):
  if raw[pos] in (0x48,0x4c) and raw[pos+1]==0x8d and (raw[pos+2]&0xc7)==5:
   dest=m._handle+pos+7+struct.unpack_from('<i',raw,pos+3)[0]
   if target-32<=dest<=target+8:print('REFERENCE',hex(dest),hex(m._handle+pos),symbol(m._handle+pos),flush=True)
 node=c.c_void_p.from_address(s.Address).value
 for i in range(15000):
  if not node:break
  try:
   v=c.c_void_p.from_address(node).value;n=c.c_void_p.from_address(node+8).value;print('node symbol',symbol(node),'vtable',symbol(v or 0),flush=True);name=c.c_char_p.from_address(node+24).value
   print(i,hex(node),hex(v or 0),hex(n or 0),repr(name),flush=True);node=n
  except Exception as e:print('bad',e,flush=True);break
os._exit(0)
