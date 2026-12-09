"""Execute production Director getter bodies against typed VM values."""
from pathlib import Path
import subprocess
import tempfile
ROOT = Path(__file__).resolve().parents[2]
s = (ROOT / 'game/server/terror/Director.cpp').read_text(encoding='latin1')
def function(sig):
    start = s.index(sig)
    b = s.index('{',start)
    depth,end=1,b+1
    while depth:
        depth += (s[end]=='{')-(s[end]=='}')
        end+=1
    return s[start:end]
assert 'slotValue.GetType() == FIELD_VOID' in function('bool CDirector::ReadScriptOption(')
fixture = r"""
#include <cassert>
#include <cmath>
#include <climits>
#include <cstdlib>
#include <cstdio>
#include <cstring>
#include <string>
#include <limits>
using std::isfinite;
#define IsFinite isfinite
struct Vector {float x,y,z;}; const Vector vec3_origin{0,0,0};
enum {FIELD_VOID,FIELD_INTEGER,FIELD_BOOLEAN,FIELD_FLOAT,FIELD_CSTRING,FIELD_VECTOR,FIELD_HSCRIPT};
struct ScriptVariant_t { int type=FIELD_VOID,i=0;float f=0;const char* str="";Vector v{};int GetType()const{return type;}explicit operator int()const{return i;}explicit operator bool()const{return i!=0;}explicit operator float()const{return f;}explicit operator const char*()const{return str;}explicit operator const Vector&()const{return v;} };
struct VM {int released=0;void ReleaseValue(ScriptVariant_t&){++released;}} vm,*g_pScriptVM=&vm;
struct CUtlString {std::string s;const char* Get()const{return s.c_str();}void operator=(const char* x){s=x;}};
template<class T,class I>struct CUtlDict {T v;bool has=false;int Find(const char*){return has?0:-1;}int InvalidIndex(){return -1;}T& operator[](int){return v;}};
struct CDirector { bool found=true;ScriptVariant_t option;CUtlDict<CUtlString,int> m_ScriptOverrides;mutable CUtlString m_ScriptStringValue;bool ReadScriptOption(const char*,ScriptVariant_t& v)const{v=option;return found;}int GetScriptValue(const char*,int)const;float GetScriptValue(const char*,float)const;Vector GetScriptValue(const char*,const Vector&)const;const char* GetScriptValue(const char*,const char*)const;};
"""
for sig in ['int CDirector::GetScriptValue(', 'float CDirector::GetScriptValue(', 'Vector CDirector::GetScriptValue(', 'const char *CDirector::GetScriptValue(']:
    fixture += function(sig)+'\n'
fixture += r"""
int main(){CDirector d;Vector fallback{7,8,9};
 assert(d.GetScriptValue("x",9)==0);assert(d.GetScriptValue("x",9.f)==0);assert(d.GetScriptValue("x",fallback).x==0);
 d.option.type=FIELD_CSTRING;d.option.str=" -27foo";assert(d.GetScriptValue("x",9)==-27);assert(d.GetScriptValue("x",9.f)==9.f);assert(d.GetScriptValue("x",fallback).x==0);
 d.option.str="1 2 3";assert(d.GetScriptValue("x",fallback).z==3);assert(!strcmp(d.GetScriptValue("x","default"),"1 2 3"));
 d.option.type=FIELD_FLOAT;d.option.f=-3.9f;assert(d.GetScriptValue("x",9)==-3);assert(d.GetScriptValue("x",9.f)==-3.9f);
 d.option.f=std::numeric_limits<float>::infinity();assert(d.GetScriptValue("x",9)==9);assert(d.GetScriptValue("x",9.f)==9.f);
 d.option.type=FIELD_BOOLEAN;d.option.i=1;assert(d.GetScriptValue("x",9)==1);assert(d.GetScriptValue("x",9.f)==1);
 d.option.type=FIELD_INTEGER;d.option.i=23;assert(d.GetScriptValue("x",9)==23);assert(d.GetScriptValue("x",9.f)==23);
 d.option.type=FIELD_VECTOR;d.option.v={4,5,6};assert(d.GetScriptValue("x",fallback).y==5);
 assert(vm.released==17);d.found=false;assert(d.GetScriptValue("x",9)==9);assert(d.GetScriptValue("x",fallback).x==7);d.m_ScriptOverrides.has=true;d.m_ScriptOverrides.v="12";assert(d.GetScriptValue("x",9)==12);
}
"""
with tempfile.TemporaryDirectory(prefix='director_values_',dir=ROOT/'porting/tests') as folder:
    p=Path(folder);(p/'test.cpp').write_text(fixture)
    (p/'test.cmd').write_text('@echo off\ncall "C:/Program Files/Microsoft Visual Studio/2022/Community/VC/Auxiliary/Build/vcvars64.bat" >nul\ncl /nologo /EHsc test.cpp /Fe:test.exe\nif errorlevel 1 exit /b 1\ntest.exe\n')
    r=subprocess.run(['cmd','/d','/c',str(p/'test.cmd')],cwd=p,capture_output=True,text=True)
    print(r.stdout+r.stderr);assert r.returncode==0
print('PASS: extracted production typed Director getters')
