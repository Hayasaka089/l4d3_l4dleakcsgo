import ctypes as C
from ctypes import wintypes as W

def capture_stack(process,tid):
 k=C.WinDLL('kernel32',use_last_error=True);d=C.WinDLL('C:/Program Files (x86)/Windows Kits/10/Debuggers/x64/dbghelp.dll',use_last_error=True)
 k.OpenThread.argtypes=[W.DWORD,W.BOOL,W.DWORD];k.OpenThread.restype=W.HANDLE;k.GetThreadContext.argtypes=[W.HANDLE,C.c_void_p];k.GetThreadContext.restype=W.BOOL;k.CloseHandle.argtypes=[W.HANDLE]
 thread=k.OpenThread(0x48,False,tid);buf=C.create_string_buffer(1264);ctx=(C.addressof(buf)+15)&~15;C.c_uint32.from_address(ctx+48).value=0x10001f;h=W.HANDLE(int(process._handle))
 d.SymInitializeW.argtypes=[W.HANDLE,W.LPCWSTR,W.BOOL];d.SymInitializeW.restype=W.BOOL;d.SymCleanup.argtypes=[W.HANDLE]
 rows=[]
 try:
  if not thread or not k.GetThreadContext(thread,ctx):raise C.WinError(C.get_last_error())
  if not d.SymInitializeW(h,None,True):raise C.WinError(C.get_last_error())
  frame=C.create_string_buffer(4096);fa=C.addressof(frame)
  for off,reg in [(0,248),(32,160),(48,152)]:C.c_ulonglong.from_address(fa+off).value=C.c_ulonglong.from_address(ctx+reg).value;C.c_uint32.from_address(fa+off+12).value=3
  d.StackWalk64.argtypes=[W.DWORD,W.HANDLE,W.HANDLE,C.c_void_p,C.c_void_p,C.c_void_p,C.c_void_p,C.c_void_p,C.c_void_p];d.StackWalk64.restype=W.BOOL
  class Line(C.Structure):_fields_=[('size',W.DWORD),('key',C.c_void_p),('line',W.DWORD),('file',C.c_char_p),('address',C.c_ulonglong)]
  d.SymGetLineFromAddr64.argtypes=[W.HANDLE,C.c_ulonglong,C.POINTER(W.DWORD),C.POINTER(Line)]
  for n in range(48):
   if not d.StackWalk64(0x8664,h,thread,fa,ctx,None,C.cast(d.SymFunctionTableAccess64,C.c_void_p),C.cast(d.SymGetModuleBase64,C.c_void_p),None):break
   pc=C.c_ulonglong.from_address(fa).value
   if not pc:break
   row={'pc':hex(pc)};line=Line();line.size=C.sizeof(line);delta=W.DWORD()
   if d.SymGetLineFromAddr64(h,pc,C.byref(delta),C.byref(line)):row.update(file=line.file.decode('cp1252'),line=line.line)
   rows.append(row)
  return rows
 finally:
  d.SymCleanup(h)
  if thread:k.CloseHandle(thread)
