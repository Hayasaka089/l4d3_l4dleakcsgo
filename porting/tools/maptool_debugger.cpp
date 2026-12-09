#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <dbghelp.h>
#include <cstdio>
#include <string>

int main(int argc, char **argv)
{
    if(argc<2) return 2;
    std::string command;
    for(int i=1;i<argc;++i) { if(i>1) command+=' '; command+='"'; command+=argv[i]; command+='"'; }
    STARTUPINFOA si={sizeof(si)}; PROCESS_INFORMATION pi={};
    if(!CreateProcessA(NULL,&command[0],NULL,NULL,FALSE,DEBUG_ONLY_THIS_PROCESS,NULL,NULL,&si,&pi)) {
        printf("CreateProcess failed: %lu\n",GetLastError()); return 3;
    }
    SymSetOptions(SYMOPT_UNDNAME|SYMOPT_LOAD_LINES|SYMOPT_DEFERRED_LOADS);
    SymInitialize(pi.hProcess,NULL,TRUE);
    DWORD64 invalidParameterBreakpoint=0;
    DEBUG_EVENT ev={};
    while(WaitForDebugEvent(&ev,INFINITE)) {
        DWORD disposition=DBG_CONTINUE;
        if(ev.dwDebugEventCode==CREATE_PROCESS_DEBUG_EVENT && ev.u.CreateProcessInfo.hFile) {
            SymLoadModuleEx(pi.hProcess,ev.u.CreateProcessInfo.hFile,argv[1],NULL,(DWORD64)ev.u.CreateProcessInfo.lpBaseOfImage,0,NULL,0);
            CloseHandle(ev.u.CreateProcessInfo.hFile);
        }
        if(ev.dwDebugEventCode==LOAD_DLL_DEBUG_EVENT && ev.u.LoadDll.hFile) {
            char path[2048]={};GetFinalPathNameByHandleA(ev.u.LoadDll.hFile,path,sizeof(path),0);
            const char *modulePath=strncmp(path,"\\\\?\\",4)==0 ? path+4 : path;
            SymLoadModuleEx(pi.hProcess,ev.u.LoadDll.hFile,modulePath,NULL,(DWORD64)ev.u.LoadDll.lpBaseOfDll,0,NULL,0);
            if(strstr(path,"ucrtbase.dll")) {
                HMODULE local=LoadLibraryA("ucrtbase.dll");
                FARPROC function=GetProcAddress(local,"_invalid_parameter_noinfo_noreturn");
                if(function) {
                    invalidParameterBreakpoint=(DWORD64)ev.u.LoadDll.lpBaseOfDll+(DWORD64)function-(DWORD64)local;
                    BYTE trap=0xcc; SIZE_T written=0;
                    WriteProcessMemory(pi.hProcess,(void*)invalidParameterBreakpoint,&trap,1,&written);
                    FlushInstructionCache(pi.hProcess,(void*)invalidParameterBreakpoint,1);
                }
            }
            CloseHandle(ev.u.LoadDll.hFile);
        }
        if(ev.dwDebugEventCode==EXCEPTION_DEBUG_EVENT) {
            const DWORD code=ev.u.Exception.ExceptionRecord.ExceptionCode;
            if(code!=EXCEPTION_BREAKPOINT && code!=EXCEPTION_SINGLE_STEP) disposition=DBG_EXCEPTION_NOT_HANDLED;
            const bool invalidParameter=(DWORD64)ev.u.Exception.ExceptionRecord.ExceptionAddress==invalidParameterBreakpoint;
            if(invalidParameter || code==0xc0000409 || code==0xc0000005 || !ev.u.Exception.dwFirstChance) {
                printf("Exception 0x%08lx firstChance=%lu address=%p\n",code,ev.u.Exception.dwFirstChance,ev.u.Exception.ExceptionRecord.ExceptionAddress);
                for(DWORD k=0;k<ev.u.Exception.ExceptionRecord.NumberParameters;++k)
                    printf("Exception parameter %lu: 0x%llx\n",k,(unsigned long long)ev.u.Exception.ExceptionRecord.ExceptionInformation[k]);
                IMAGEHLP_MODULE64 module={sizeof(module)};
                if(SymGetModuleInfo64(pi.hProcess,(DWORD64)ev.u.Exception.ExceptionRecord.ExceptionAddress,&module))
                    printf("Fault module: %s + 0x%llx\n",module.ImageName,(DWORD64)ev.u.Exception.ExceptionRecord.ExceptionAddress-module.BaseOfImage);
                HANDLE thread=OpenThread(THREAD_ALL_ACCESS,FALSE,ev.dwThreadId);
                CONTEXT ctx={};ctx.ContextFlags=CONTEXT_FULL;
                if(thread && GetThreadContext(thread,&ctx)) {
                    if(invalidParameter) --ctx.Rip;
                    STACKFRAME64 frame={};frame.AddrPC.Offset=ctx.Rip;frame.AddrStack.Offset=ctx.Rsp;frame.AddrFrame.Offset=ctx.Rbp;
                    frame.AddrPC.Mode=frame.AddrStack.Mode=frame.AddrFrame.Mode=AddrModeFlat;
                    for(int n=0;n<50;++n) {
                        char memory[sizeof(SYMBOL_INFO)+1024]={}; SYMBOL_INFO *symbol=(SYMBOL_INFO*)memory;
                        symbol->SizeOfStruct=sizeof(SYMBOL_INFO);symbol->MaxNameLen=1023;DWORD64 displacement=0;
                        if(SymFromAddr(pi.hProcess,frame.AddrPC.Offset,&displacement,symbol)) printf("%02d %s + 0x%llx",n,symbol->Name,displacement);
                        else printf("%02d 0x%llx",n,frame.AddrPC.Offset);
                        IMAGEHLP_LINE64 line={sizeof(line)};DWORD lineDisplacement=0;
                        if(SymGetLineFromAddr64(pi.hProcess,frame.AddrPC.Offset,&lineDisplacement,&line)) printf(" (%s:%lu)",line.FileName,line.LineNumber);
                        printf("\n");
                        if(!StackWalk64(IMAGE_FILE_MACHINE_AMD64,pi.hProcess,thread,&frame,&ctx,NULL,SymFunctionTableAccess64,SymGetModuleBase64,NULL)) break;
                        if(!frame.AddrPC.Offset) break;
                    }
                }
                if(thread) CloseHandle(thread);
                fflush(stdout);
                if(invalidParameter) TerminateProcess(pi.hProcess,99);
            }
        }
        if(ev.dwDebugEventCode==EXIT_PROCESS_DEBUG_EVENT) {
            printf("Process exit: 0x%08lx\n",ev.u.ExitProcess.dwExitCode);break;
        }
        ContinueDebugEvent(ev.dwProcessId,ev.dwThreadId,disposition);
    }
    SymCleanup(pi.hProcess);CloseHandle(pi.hThread);CloseHandle(pi.hProcess);return 0;
}
