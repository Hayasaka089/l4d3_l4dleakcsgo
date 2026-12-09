"""Compile the existing Squirrel core and exercise the production VM reference transfers.
This is a standalone VM test, not the Source game DLL or engine runtime.
"""
from pathlib import Path
import subprocess
import tempfile
import re

root = Path(__file__).resolve().parents[2]
sq = root / "vscript/languages/squirrel"
source = (sq / "vsquirrel/vsquirrel.cpp").read_bytes().decode("latin1")
def block(pattern):
    m = re.search(pattern, source, re.S)
    assert m, pattern
    return m.group(0)
ret = block(r"if \( pReturn->m_type == FIELD_HSCRIPT \)\s*sq_addref\( m_hVM, &ret \);")
key = block(r"if \( pKey->m_type != FIELD_HSCRIPT \)\s*sq_release\( m_hVM, &KeyResult \);\s*if \( pValue->m_type != FIELD_HSCRIPT \)\s*sq_release\( m_hVM, &ValueResult \);")
value = block(r"if \( pValue->m_type != FIELD_HSCRIPT \)\s*sq_release\( m_hVM, &result \);")
assert source.index(ret) < source.index("sq_pop(m_hVM,2);", source.index(ret))
assert source.index(key) < source.index("sq_pop(m_hVM,2);", source.index(key))
cpp = r"""
#include <cassert>
#include <cstring>
#include "squirrel.h"
enum { FIELD_HSCRIPT, FIELD_CSTRING };
struct Variant { int m_type; };
int main() {
    HSQUIRRELVM m_hVM=sq_open(128);
    const char *code="return { answer = 42 };";
    assert(SQ_SUCCEEDED(sq_compilebuffer(m_hVM,code,strlen(code),"test",SQTrue)));
    sq_pushroottable(m_hVM);
    assert(SQ_SUCCEEDED(sq_call(m_hVM,1,SQTrue,SQTrue)));
    HSQOBJECT ret;
    sq_getstackobj(m_hVM,-1,&ret);
    Variant returned{FIELD_HSCRIPT}, *pReturn=&returned;
    """ + ret + r"""
    sq_pop(m_hVM,2);
    sq_collectgarbage(m_hVM);
    sq_pushobject(m_hVM,ret);
    sq_pushstring(m_hVM,"answer",-1);
    assert(SQ_SUCCEEDED(sq_get(m_hVM,-2)));
    SQInteger n=0;
    assert(SQ_SUCCEEDED(sq_getinteger(m_hVM,-1,&n)) && n==42);
    sq_pop(m_hVM,2);
    assert(sq_release(m_hVM,&ret)==SQTrue);
    sq_pushstring(m_hVM,"key",-1);
    sq_newtable(m_hVM);
    HSQOBJECT KeyResult, ValueResult;
    sq_getstackobj(m_hVM,-2,&KeyResult);
    sq_getstackobj(m_hVM,-1,&ValueResult);
    sq_addref(m_hVM,&KeyResult);
    sq_addref(m_hVM,&ValueResult);
    Variant k{FIELD_CSTRING}, v{FIELD_HSCRIPT}, *pKey=&k,*pValue=&v;
    """ + key + r"""
    // An extra add/release must be the sole external key reference.
    sq_addref(m_hVM,&KeyResult);
    assert(sq_release(m_hVM,&KeyResult)==SQTrue);
    sq_pop(m_hVM,2);
    sq_collectgarbage(m_hVM);
    sq_pushobject(m_hVM,ValueResult);
    assert(sq_gettype(m_hVM,-1)==OT_TABLE);
    sq_pop(m_hVM,1);
    assert(sq_release(m_hVM,&ValueResult)==SQTrue);
    sq_pushstring(m_hVM,"value",-1);
    HSQOBJECT result;
    sq_getstackobj(m_hVM,-1,&result);
    sq_addref(m_hVM,&result);
    v.m_type=FIELD_CSTRING;
    """ + value + r"""
    sq_addref(m_hVM,&result);
    assert(sq_release(m_hVM,&result)==SQTrue);
    sq_pop(m_hVM,1);
    sq_close(m_hVM);
}
"""
with tempfile.TemporaryDirectory(prefix="vscript_ref_") as directory:
    d=Path(directory)
    src=d/"probe.cpp"
    src.write_text(cpp)
    types=d/"types.h"
    types.write_text("typedef long long int64;\ntypedef unsigned long long uint64;\ntypedef long long intp;\n")
    exe=d/"probe.exe"
    subprocess.run(["C:/Program Files/LLVM/bin/clang++.exe","-std=c++17","-D_ALLOW_COMPILER_AND_STL_VERSION_MISMATCH","-DPLATFORM_64BITS","-Wno-deprecated-declarations","-Wno-format","-include",str(types),"-I",str(sq/"include"),str(src),*[str(p) for p in (sq/"squirrel").glob("*.cpp")],"-o",str(exe)],check=True,cwd=d)
    subprocess.run([str(exe)],check=True,cwd=d)
print("PASS: actual standalone Squirrel GC/reference ownership with extracted production transfer guards")


