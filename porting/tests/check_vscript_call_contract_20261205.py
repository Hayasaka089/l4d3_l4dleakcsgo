"""Retail lookup semantics + real isolated Squirrel success/failure cases.
Extract production bridge/consumer code. Scope and scheduler are minimal
engine adapters; script execution, reference acquisition and GC are real.
No game DLL, game process or deployment.
"""
from pathlib import Path
import subprocess
import tempfile

ROOT = Path(__file__).resolve().parents[2]
SQ = ROOT / "vscript/languages/squirrel"
source = (ROOT / "game/server/baseentity.cpp").read_bytes().decode("latin1")
native = Path("C:/ReverseEngineering/L4D2/Steam_Win32_20261127/export/server.dll.txt").read_text(errors="replace")
linux = Path("C:/ReverseEngineering/L4D2/Server/Exports/server.so_ALL_decompiled.cpp").read_text(errors="replace")


def extract(text, signature):
    start = text.index(signature)
    end = text.index("{", start) + 1
    depth = 1
    while depth:
        depth += (text[end] == "{") - (text[end] == "}")
        end += 1
    return text[start:end]


def section(text, marker, delimiter):
    start = text.index(marker)
    return text[start:text.index(delimiter, start + len(marker))]


win_call = section(native, "----- FUN_1005e910 @", "----- FUN_")
elf_call = section(linux, "//===== FUN_0060f240 @", "//===== FUN_")
win_think = section(native, "----- FUN_1005e9a0 @", "----- FUN_")
assert win_call.index("+ 0x50") < win_call.index("+ 0x4c") < win_call.index("return 1;")
assert elf_call.index("+ 0x50") < elf_call.index("+ 0x4c") < elf_call.index("return uVar1;")
assert 'FUN_1005e910(puVar2,local_18,0)' in win_think and 'FUN_100520b0(&local_8)' in win_think
assert 'if ((cVar2 == \'\\0\') || ((char)local_238 != \'\\0\'))' in native
assert 'if ((local_10 & 0x10000) != 0)' in win_think

input_start = source.index("if( CallScriptFunction( szScriptFunctionName, &functionReturn ) )")
input_end = source.index("\n\t\t\t\t\t\t}", input_start)
input_decision = source[input_start:input_end]

cpp = r"""
#include <cassert>
#include <cstring>
#include <cmath>
#include "squirrel.h"
#define TERROR
#define START_VMPROFILE
#define UPDATE_VMPROFILE
#define DevMsg(...) ((void)0)
#define DevWarning(...) ((void)0)
#define TICK_NEVER_THINK -1
using HSCRIPT=HSQOBJECT*;
enum { FIELD_VOID, FIELD_FLOAT, FIELD_INTEGER, FIELD_BOOLEAN, FIELD_CHARACTER, FIELD_CSTRING, FIELD_HSCRIPT };
enum ScriptStatus_t { SCRIPT_ERROR=-1, SCRIPT_DONE=0 };
struct ScriptVariant_t {
    int m_type=FIELD_VOID;
    bool m_bool=false;
    float number=0;
    HSCRIPT handle=nullptr;
    const char *string=nullptr;
    ScriptVariant_t()=default;
    explicit ScriptVariant_t(HSCRIPT h):m_type(FIELD_HSCRIPT),handle(h){}
    bool AssignTo(float *out) const {
        if(m_type==FIELD_FLOAT || m_type==FIELD_INTEGER || m_type==FIELD_BOOLEAN || m_type==FIELD_CHARACTER) {
            *out=number; return true;
        }
        return false;
    }
};
struct VM {
    HSQUIRRELVM sq=sq_open(128);
    int owned=0, released=0, contexts=0, calls=0, failures=0;
    void SetValue(const char*,ScriptVariant_t) { ++contexts; }
    void ClearValue(const char*) { --contexts; }
    void ReleaseValue(ScriptVariant_t &v) {
        if(v.m_type==FIELD_HSCRIPT) {
            assert(sq_release(sq,v.handle)==SQTrue);
            delete v.handle; --owned;
        } else if(v.m_type==FIELD_CSTRING) {
            delete[] v.string; --owned;
        }
        ++released;
        v=ScriptVariant_t();
    }
} vm,*g_pScriptVM=&vm;
struct Scope {
    bool valid=true, partialError=false;
    HSCRIPT LookupFunction(const char *code) {
        if(!strcmp(code,"absent"))return nullptr;
        assert(SQ_SUCCEEDED(sq_compilebuffer(vm.sq,code,strlen(code),"callback",SQTrue)));
        HSCRIPT h=new HSQOBJECT;
        sq_getstackobj(vm.sq,-1,h);sq_addref(vm.sq,h);sq_pop(vm.sq,1);return h;
    }
    ScriptStatus_t Call(HSCRIPT h,ScriptVariant_t *out) {
        const SQInteger top=sq_gettop(vm.sq);
        ++vm.calls;
        sq_pushobject(vm.sq,*h);sq_pushroottable(vm.sq);
        if(SQ_FAILED(sq_call(vm.sq,1,out!=nullptr,SQTrue))) {
            ++vm.failures;sq_settop(vm.sq,top);return SCRIPT_ERROR;
        }
        if(out) {
            const auto type=sq_gettype(vm.sq,-1);
            if(type==OT_BOOL) { SQBool value; sq_getbool(vm.sq,-1,&value);out->m_type=FIELD_BOOLEAN;out->m_bool=value!=0;out->number=out->m_bool; }
            else if(type==OT_FLOAT) { SQFloat value;sq_getfloat(vm.sq,-1,&value);out->m_type=FIELD_FLOAT;out->number=(float)value; }
            else if(type==OT_INTEGER) { SQInteger value;sq_getinteger(vm.sq,-1,&value);out->m_type=FIELD_INTEGER;out->number=(float)value; }
            else if(type==OT_STRING) { const SQChar *value;sq_getstring(vm.sq,-1,&value);auto n=strlen(value)+1;char *copy=new char[n];memcpy(copy,value,n);out->m_type=FIELD_CSTRING;out->string=copy;++vm.owned; }
            else if(type!=OT_NULL) { out->m_type=FIELD_HSCRIPT;out->handle=new HSQOBJECT;sq_getstackobj(vm.sq,-1,out->handle);sq_addref(vm.sq,out->handle);++vm.owned; }
        }
        sq_settop(vm.sq,top);
        // Models the bridge's post-conversion m_ErrorString failure branch.
        if(partialError) { ++vm.failures;return SCRIPT_ERROR; }
        return SCRIPT_DONE;
    }
    void ReleaseFunction(HSCRIPT h){assert(sq_release(vm.sq,h)==SQTrue);delete h;}
};
struct string_t {
    const char *s;
    string_t(const char *x=""):s(x){}
    bool operator==(const string_t &other)const{return !strcmp(s,other.s);}
    bool operator!=(const string_t &other)const{return !(*this==other);}
    const char *ToCStr()const{return s;}
};
#define NULL_STRING string_t()
#define STRING(x) (x).ToCStr()
struct Globals{float curtime=10;} globals,*gpGlobals=&globals;
struct ConVar{float GetFloat()const{return .2f;}} sv_script_think_interval;
class CBaseEntity {
public:
    Scope m_ScriptScope;
    string_t m_iszScriptThinkFunction;
    bool marked=false;
    float next=TICK_NEVER_THINK;
    bool ValidateScriptScope(){return m_ScriptScope.valid;}
    HSCRIPT GetScriptInstance(){return nullptr;}
    bool IsMarkedForDeletion(){return marked;}
    const char *GetDebugName(){return "test";}
    int GetNextThinkTick(const char*){return next==TICK_NEVER_THINK?TICK_NEVER_THINK:100;}
    void SetContextThink(void (CBaseEntity::*)(),float time,const char*){next=time;}
    bool CallScriptFunction(const char*,ScriptVariant_t*);
    void ScriptThink();
    bool AllowInput(const char* szScriptFunctionName) {
        bool bCallInputFunc=true;
        ScriptVariant_t functionReturn;
""" + input_decision + r"""
        return bCallInputFunc;
    }
};
""" + extract(source, "bool CBaseEntity::CallScriptFunction(") + "\n" + extract(source, "void CBaseEntity::ScriptThink(") + r"""
bool close(float a,float b){return std::fabs(a-b)<0.0001f;}
int main(){
    CBaseEntity e;
    ScriptVariant_t v;
    assert(!e.CallScriptFunction("absent",&v));
    assert(e.CallScriptFunction("return true;",&v) && v.m_type==FIELD_BOOLEAN && v.m_bool);
    vm.ReleaseValue(v);
    assert(e.CallScriptFunction("throw \"test\";",&v) && v.m_type==FIELD_VOID);
    assert(vm.failures==1 && vm.contexts==0);
    assert(e.CallScriptFunction("throw \"test\";",nullptr));
    e.m_ScriptScope.partialError=true;
    assert(e.CallScriptFunction("return {x=1};",&v) && v.m_type==FIELD_VOID && vm.owned==0);
    assert(e.CallScriptFunction("return true;",&v) && v.m_type==FIELD_VOID);
    e.m_ScriptScope.partialError=false;
    e.m_ScriptScope.valid=false;
    assert(!e.CallScriptFunction("return true;",&v));
    e.m_ScriptScope.valid=true;
    assert(e.AllowInput("absent"));
    assert(e.AllowInput("return true;"));
    assert(!e.AllowInput("return false;"));
    assert(!e.AllowInput("return null;"));
    assert(!e.AllowInput("throw \"input failure\";"));
    assert(!e.AllowInput("return {x=1};") && vm.owned==0);
    assert(!e.AllowInput("return \"not boolean\";") && vm.owned==0);
    e.m_ScriptScope.partialError=true;
    assert(!e.AllowInput("return true;"));
    e.m_ScriptScope.partialError=false;
    const char *codes[]={"return 0.125;","return 1;","return null;","throw \"think failure\";","return {x=1};","return \"bad interval\";","absent"};
    const float times[]={10.125f,11.f,10.2f,10.2f,10.2f,10.2f,TICK_NEVER_THINK};
    for(int i=0;i<7;i++){
        e.m_iszScriptThinkFunction=codes[i]; e.next=TICK_NEVER_THINK;e.ScriptThink();
        assert(close(e.next,times[i]) && vm.owned==0 && vm.contexts==0);
    }
    e.m_iszScriptThinkFunction="return {x=1};";e.next=TICK_NEVER_THINK;e.marked=true;
    e.ScriptThink();assert(e.next==TICK_NEVER_THINK && vm.owned==0);
    sq_collectgarbage(vm.sq);
    assert(sq_gettop(vm.sq)==0 && vm.contexts==0 && vm.failures>=5);
    sq_close(vm.sq);
}
"""
with tempfile.TemporaryDirectory(prefix="vscript_call_") as directory:
    d = Path(directory)
    src = d / "probe.cpp"
    src.write_text(cpp, encoding="utf8")
    types = d / "types.h"
    types.write_text("typedef long long int64;\ntypedef unsigned long long uint64;\ntypedef long long intp;\n")
    exe = d / "probe.exe"
    subprocess.run(["C:/Program Files/LLVM/bin/clang++.exe", "-std=c++17",
                    "-D_ALLOW_COMPILER_AND_STL_VERSION_MISMATCH", "-DPLATFORM_64BITS",
                    "-Wno-deprecated-declarations", "-Wno-format", "-include", str(types),
                    "-I", str(SQ / "include"), str(src), *[str(p) for p in (SQ / "squirrel").glob("*.cpp")],
                    "-o", str(exe)], check=True, cwd=d)
    subprocess.run([str(exe)], check=True, cwd=d)
print("PASS: retail lookup contract, actual Squirrel success/throw, input veto, think retry and return lifetime")

