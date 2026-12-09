#include "tier0/dbg.h"
#include "filesystem.h"
#include <windows.h>
#include <stdio.h>
static int assertions=0;
class TestLogger : public ILoggingListener, public ILoggingResponsePolicy {
public:
 void Log(const LoggingContext_t *context,const tchar *message) {
  fputs(message,stderr);
  if(context->m_Severity==LS_ASSERT || context->m_Severity==LS_ERROR) {
   ++assertions;
   void *frames[24];USHORT count=CaptureStackBackTrace(0,24,frames,NULL);
   for(USHORT i=0;i<count;++i){HMODULE module=NULL;char path[MAX_PATH]={};
    if(GetModuleHandleExA(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS|GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,(LPCSTR)frames[i],&module))GetModuleFileNameA(module,path,MAX_PATH);
    fprintf(stderr,"STACK %s+0x%llx\n",path,(unsigned long long)((char*)frames[i]-(char*)module));
   }
  }
 }
 LoggingResponse_t OnLog(const LoggingContext_t *context){return context->m_Severity==LS_ERROR?LR_ABORT:LR_CONTINUE;}
};
static TestLogger logger;
int main(int argc,char **argv){
 if(argc<3)return 2;
 LoggingSystem_RegisterLoggingListener(&logger);LoggingSystem_SetLoggingResponsePolicy(&logger);SetAssertDialogDisabled(true);
 SetDllDirectoryA(argv[1]);HMODULE libraries[64]={};int loaded=0,failed=0;
 for(int i=2;i<argc;++i){char path[4096];snprintf(path,sizeof(path),"%s/%s",argv[1],argv[i]);printf("LOAD %s\n",argv[i]);fflush(stdout);
  HMODULE library=LoadLibraryA(path);
  if(!library){printf("FAIL %lu\n",GetLastError());++failed;}else libraries[loaded++]=library;
 }
 while(loaded){printf("UNLOAD %d\n",loaded);fflush(stdout);HMODULE library=libraries[--loaded];
  char path[4096];GetModuleFileNameA(library,path,sizeof(path));
  if(strstr(path,"filesystem_stdio.dll")) {
   CreateInterfaceFn factory=(CreateInterfaceFn)GetProcAddress(library,"CreateInterface");
   IFileSystem *filesystem=factory?(IFileSystem*)factory("VFileSystem017",NULL):NULL;
   if(filesystem)filesystem->Shutdown();
  }
  FreeLibrary(library);
 }
 printf("RESULT: load_failures=%d assertions=%d\n",failed,assertions);fflush(stdout);
 return failed||assertions?1:0;
}
