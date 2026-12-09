import sys,ctypes as C,json
from ctypes import wintypes as W
from pathlib import Path
sys.path.insert(0,str(Path(__file__).resolve().parent));from capture_native_stack import capture_stack
k=C.WinDLL('kernel32',use_last_error=True);k.OpenProcess.argtypes=[W.DWORD,W.BOOL,W.DWORD];k.OpenProcess.restype=W.HANDLE;k.OpenThread.argtypes=[W.DWORD,W.BOOL,W.DWORD];k.OpenThread.restype=W.HANDLE;k.SuspendThread.argtypes=[W.HANDLE];k.ResumeThread.argtypes=[W.HANDLE];k.CloseHandle.argtypes=[W.HANDLE]
class P:pass
p=P();p.pid=int(sys.argv[1]);p._handle=k.OpenProcess(0x1fffff,False,p.pid);tid=int(sys.argv[2]);t=k.OpenThread(0x5a,False,tid)
if not p._handle or not t:raise C.WinError(C.get_last_error())
k.SuspendThread(t)
try:r=capture_stack(p,tid)
finally:k.ResumeThread(t);k.CloseHandle(t);k.CloseHandle(p._handle)
Path(sys.argv[3]).write_text(json.dumps(r,indent=2));print('\n'.join(str(x) for x in r[:14]))
