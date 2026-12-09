"""Run the real launcher under Windows debug events and record module loads/startup output."""
from pathlib import Path
import ctypes as C,ctypes.wintypes as W,subprocess,time,json,os,struct,sys
ROOT=Path(__file__).resolve().parents[2];GAME=ROOT.parent/'game';k=C.WinDLL('kernel32',use_last_error=True)
if '--game-root' in sys.argv:GAME=Path(sys.argv[sys.argv.index('--game-root')+1]).resolve()
class DebugString(C.Structure):_fields_=[('address',C.c_void_p),('unicode',W.WORD),('length',W.WORD)]
class LoadDll(C.Structure):_fields_=[('file',W.HANDLE),('base',C.c_void_p),('offset',W.DWORD),('size',W.DWORD),('image',C.c_void_p),('unicode',W.WORD)]
class Payload(C.Union):_fields_=[('raw',C.c_ubyte*160),('text',DebugString),('dll',LoadDll)]
class DebugEvent(C.Structure):_fields_=[('code',W.DWORD),('pid',W.DWORD),('tid',W.DWORD),('data',Payload)]
k.WaitForDebugEvent.argtypes=[C.POINTER(DebugEvent),W.DWORD];k.WaitForDebugEvent.restype=W.BOOL
k.ContinueDebugEvent.argtypes=[W.DWORD,W.DWORD,W.DWORD];k.ContinueDebugEvent.restype=W.BOOL
k.ReadProcessMemory.argtypes=[W.HANDLE,C.c_void_p,C.c_void_p,C.c_size_t,C.POINTER(C.c_size_t)];k.ReadProcessMemory.restype=W.BOOL
k.GetFinalPathNameByHandleW.argtypes=[W.HANDLE,W.LPWSTR,W.DWORD,W.DWORD];k.GetFinalPathNameByHandleW.restype=W.DWORD
k.CloseHandle.argtypes=[W.HANDLE];k.DebugSetProcessKillOnExit.argtypes=[W.BOOL]
def save_crash_dump(process,thread_id,exception_raw):
 # Preserve the real exception context before Windows tears down the process.
 import msvcrt
 class ExceptionPointers(C.Structure):_fields_=[('record',C.c_void_p),('context',C.c_void_p)]
 class ExceptionInformation(C.Structure):_fields_=[('thread',W.DWORD),('pointers',C.c_void_p),('client_pointers',W.BOOL)]
 k.OpenThread.argtypes=[W.DWORD,W.BOOL,W.DWORD];k.OpenThread.restype=W.HANDLE
 k.GetThreadContext.argtypes=[W.HANDLE,C.c_void_p];k.GetThreadContext.restype=W.BOOL
 thread=k.OpenThread(0x48,False,thread_id)
 context_buffer=C.create_string_buffer(1264);context=(C.addressof(context_buffer)+15)&~15
 C.c_uint32.from_address(context+48).value=0x10001F
 record=C.create_string_buffer(exception_raw[:152]);pointers=ExceptionPointers(C.addressof(record),context)
 info=ExceptionInformation(thread_id,C.addressof(pointers),False)
 try:
  if not thread or not k.GetThreadContext(thread,context):raise C.WinError(C.get_last_error())
  dbg=C.WinDLL('C:/Program Files (x86)/Windows Kits/10/Debuggers/x64/dbghelp.dll',use_last_error=True)
  dbg.MiniDumpWriteDump.argtypes=[W.HANDLE,W.DWORD,W.HANDLE,W.DWORD,C.c_void_p,C.c_void_p,C.c_void_p];dbg.MiniDumpWriteDump.restype=W.BOOL
  path=ROOT/'porting/logs/launch_game_x64_crash.dmp'
  with path.open('wb') as file:
   if not dbg.MiniDumpWriteDump(W.HANDLE(int(process._handle)),process.pid,W.HANDLE(msvcrt.get_osfhandle(file.fileno())),0x1820,C.byref(info),None,None):raise C.WinError(C.get_last_error())
  return str(path)
 finally:
  if thread:k.CloseHandle(thread)

cmd=[str(GAME/'left4dead3.exe'),'-game','left4dead3','-novid','-windowed','-w','800','-h','600','-condebug','-console']
if '--diagnostic-noassert' in sys.argv:cmd.append('-noassert')
if '--trace-models' in sys.argv:cmd.extend(['+mod_trace_load','1'])
if '--show-fps' in sys.argv:cmd.extend(['+cl_showfps','2'])
if '--benchmark-background' in sys.argv:cmd.extend(['+engine_no_focus_sleep','0'])
child_env=os.environ.copy()
if '--allowmultiple' in sys.argv:
 child_env['VPROJECT']=str(GAME/'left4dead3');cmd.extend(['-allowmultiple','-port','27025','+clientport','27035'])
if '--lan' in sys.argv:cmd.extend(['+sv_lan','1'])
if '--mode' in sys.argv:cmd.extend(['+mp_gamemode',sys.argv[sys.argv.index('--mode')+1]])
if '--character-wetness' in sys.argv:cmd.extend(['+sv_cheats','1','+r_character_wetness','1','+r_character_wetness_debug','1'])
if '--map' in sys.argv:cmd.extend(['+map',sys.argv[sys.argv.index('--map')+1]])
if '--splitscreen-map' in sys.argv:cmd.extend(['+ss_map',sys.argv[sys.argv.index('--splitscreen-map')+1]])
if '--exec' in sys.argv:cmd.extend(['+exec',sys.argv[sys.argv.index('--exec')+1]])
if '--character-wetness' in sys.argv:cmd.extend(['+mat_character_wetness_report'])
r={'command':cmd,'cwd':str(GAME),'loaded_modules':[],'debug_output':[],'exceptions':[],'missing_engine_before_start':not (GAME/'bin/x64/engine.dll').is_file()}
stdout=(ROOT/'porting/logs/launch_game_x64_stdout.log').open('w',encoding='utf-8')
if '--attach' in sys.argv:
 attach_pid=int(sys.argv[sys.argv.index('--attach')+1])
 k.OpenProcess.argtypes=[W.DWORD,W.BOOL,W.DWORD];k.OpenProcess.restype=W.HANDLE
 k.GetExitCodeProcess.argtypes=[W.HANDLE,C.POINTER(W.DWORD)]
 k.DebugActiveProcess.argtypes=[W.DWORD];k.DebugActiveProcess.restype=W.BOOL
 class AttachedProcess:
  def __init__(self,pid):self.pid=pid;self._handle=k.OpenProcess(0x1F0FFF,False,pid)
  def poll(self):
   code=W.DWORD();return None if k.GetExitCodeProcess(self._handle,C.byref(code)) and code.value==259 else code.value
 p=AttachedProcess(attach_pid)
 if not p._handle or not k.DebugActiveProcess(attach_pid):raise C.WinError(C.get_last_error())
 r['attached']=True
else:
 p=subprocess.Popen(cmd,cwd=GAME,stdout=stdout,stderr=subprocess.STDOUT,creationflags=0x2,env=child_env)
r['pid']=p.pid;k.DebugSetProcessKillOnExit(False);deadline=time.monotonic()+(int(sys.argv[sys.argv.index('--timeout')+1]) if '--timeout' in sys.argv else 60);exited=False
try:
 while time.monotonic()<deadline:
  e=DebugEvent()
  if not k.WaitForDebugEvent(C.byref(e),250):continue
  status=0x00010002
  if e.code==8:
   info=e.data.text;length=min(int(info.length)*(2 if info.unicode else 1),65536)
   if info.address and length:
    buf=C.create_string_buffer(length);read=C.c_size_t()
    if k.ReadProcessMemory(W.HANDLE(int(p._handle)),info.address,buf,length,C.byref(read)):
     value=buf.raw[:read.value].decode('utf-16-le' if info.unicode else 'cp1252',errors='replace').rstrip('\0');r['debug_output'].append(value)
     if '--character-wetness' in sys.argv and 'Character v3 draw:' in value and 'enabled=1' in value and 'forced=1.00' in value:r['character_draw_verified']=True
     if 'lockCount > 0' in value and 'cache_unlock_stack' not in r:
      try:
       from capture_native_stack import capture_stack
       r['cache_unlock_stack']=capture_stack(p,e.tid)
      except Exception as error:r['cache_unlock_stack_error']=str(error)
     for signature,key in [('Network integer range:', 'network_integer_stack'), ('Invalid bone lookup:', 'invalid_bone_stack'), ('Invalid render bounds:', 'render_bounds_stack'), ('Invalid particle bounds:', 'particle_bounds_stack'), ('Invalid legacy particles:', 'legacy_particle_bounds_stack'), ('Missing weapon data:', 'weapon_data_stack'), ('too many indices for index buffer','index_overflow_stack'), ('Oversized dynamic mesh:', 'vertex_overflow_stack'), ('Queued oversized mesh:', 'queued_vertex_origin_stack'), ('Assertion Failed: *pMaxVertices <= 32768', 'mesh_builder_origin_stack'), ('Missing custom physics:', 'custom_physics_stack')]:
      if signature in value and key not in r:
       try:
        from capture_native_stack import capture_stack
        r[key]=capture_stack(p,e.tid)
       except Exception as error:r[key+'_error']=str(error)
     if 'IsBoundsDefinedInEntitySpace' in value and 'collision_bounds_stack' not in r:
      try:
       from capture_native_stack import capture_stack
       r['collision_bounds_stack']=capture_stack(p,e.tid)
      except Exception as error:r['collision_bounds_stack_error']=str(error)
  elif e.code==6 and e.data.dll.file:
   buf=C.create_unicode_buffer(32768)
   if k.GetFinalPathNameByHandleW(e.data.dll.file,buf,len(buf),0):
    r['loaded_modules'].append(buf.value)
    r.setdefault('module_bases',[]).append({'path':buf.value,'base':int(e.data.dll.base or 0)})
   k.CloseHandle(e.data.dll.file)
  elif e.code==3:
   r['main_thread_id']=e.tid
   handle=struct.unpack_from('<Q',bytes(e.data.raw),0)[0]
   if handle:k.CloseHandle(W.HANDLE(handle))
  elif e.code==1:
   raw=bytes(e.data.raw);code=struct.unpack_from('<I',raw,0)[0];first=struct.unpack_from('<I',raw,152)[0]
   if code not in [0x80000003,0x80000004]:
    address=struct.unpack_from('<Q',raw,16)[0]
    parameters=struct.unpack_from('<I',raw,24)[0]
    detail={'code':hex(code),'first_chance':bool(first),'address':hex(address)}
    if parameters>=2:
     detail['operation']=struct.unpack_from('<Q',raw,32)[0]
     detail['fault_address']=hex(struct.unpack_from('<Q',raw,40)[0])
    if code in (0xc0000005, 0xc00000fd) and first:
     try:
      from capture_native_stack import capture_stack
      detail['stack']=capture_stack(p,e.tid)
     except Exception as error:detail['stack_error']=str(error)
    r['exceptions'].append(detail);status=0x80010001
    if not first:
     try:r['crash_dump']=save_crash_dump(p,e.tid,raw)
     except Exception as error:r['crash_dump_error']=str(error)
  elif e.code==5:
   r['exit_code']=struct.unpack_from('<I',bytes(e.data.raw),0)[0];exited=True
  k.ContinueDebugEvent(e.pid,e.tid,status)
  if exited or r.get('character_draw_verified'):break
 if not exited:
  r['alive_after_timeout']=p.poll() is None
  if '--timeout-stack' in sys.argv and r.get('main_thread_id') and r['alive_after_timeout']:
   k.OpenThread.argtypes=[W.DWORD,W.BOOL,W.DWORD];k.OpenThread.restype=W.HANDLE
   k.SuspendThread.argtypes=[W.HANDLE];k.ResumeThread.argtypes=[W.HANDLE]
   thread=k.OpenThread(0x1A,False,r['main_thread_id'])
   if thread:
    k.SuspendThread(thread)
    try:
     from capture_native_stack import capture_stack
     r['timeout_stack']=capture_stack(p,r['main_thread_id'])
    except Exception as error:r['timeout_stack_error']=str(error)
    finally:k.ResumeThread(thread);k.CloseHandle(thread)
  if (r['missing_engine_before_start'] or ('--stop-after-test' in sys.argv and '--attach' not in sys.argv)) and p.poll() is None:
   p.terminate();r['test_process_stopped']=True
   end=time.monotonic()+5
   while time.monotonic()<end:
    e=DebugEvent()
    if k.WaitForDebugEvent(C.byref(e),100):
     k.ContinueDebugEvent(e.pid,e.tid,0x10002)
     if e.code==5:break
  else:
   k.DebugActiveProcessStop(W.DWORD(p.pid));r['left_running']=p.poll() is None
finally:
 stdout.close();r['engine_available']=(GAME/'bin/x64/engine.dll').exists();r['gameplay_verified']=False
 (ROOT/'porting/logs/launch_game_x64_report.json').write_text(json.dumps(r,indent=2),encoding='utf-8')
 print(json.dumps({'exit_code':r.get('exit_code'),'alive_after_timeout':r.get('alive_after_timeout'),'debug_output':r['debug_output'][-20:],'exceptions':r['exceptions'],'engine_available':r['engine_available']},ensure_ascii=True),flush=True)
