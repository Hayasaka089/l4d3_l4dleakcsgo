#ifdef TERROR
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <stdio.h>
#include <stdlib.h>

static void MapToolInvalidParameter(const wchar_t *expression, const wchar_t *function,
                                   const wchar_t *file, unsigned line, uintptr_t)
{
    fprintf(stderr,"Map tool invalid CRT parameter: %ls; function=%ls; file=%ls:%u\n",
            expression ? expression : L"(unspecified)",function ? function : L"(unspecified)",
            file ? file : L"(unspecified)",line);
    void *frames[48]={};
    const USHORT count=CaptureStackBackTrace(0,48,frames,NULL);
    for(USHORT i=0;i<count;++i) {
        HMODULE module=NULL;char path[MAX_PATH]={};
        if(GetModuleHandleExA(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS|GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
                             (LPCSTR)frames[i],&module)) {
            GetModuleFileNameA(module,path,sizeof(path));
            fprintf(stderr,"CRT trace %u: %s + 0x%llx\n",i,path,
                    (unsigned long long)((uintptr_t)frames[i]-(uintptr_t)module));
        }
    }
    fflush(stderr);
}
struct MapToolParameterDiagnostics {
    MapToolParameterDiagnostics() { _set_invalid_parameter_handler(MapToolInvalidParameter); }
};
static MapToolParameterDiagnostics s_MapToolParameterDiagnostics;
#endif
