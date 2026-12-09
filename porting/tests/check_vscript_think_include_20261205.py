"""Exercise extracted production scheduler and path guard in an isolated C++ executable.

The engine timing model consumes the pending tick before calling ScriptThink.
This probe validates cancellation/rescheduling and path filtering; it is not
an in-game execution or an assertion of complete native API parity.
"""
from pathlib import Path
import json
import subprocess
import tempfile

ROOT = Path(__file__).resolve().parents[2]


def source(path):
    return (ROOT / path).read_bytes().decode("latin1")


def extract(text, signature):
    start = text.index(signature)
    end = text.index("{", start) + 1
    depth = 1
    while depth:
        depth += (text[end] == "{") - (text[end] == "}")
        end += 1
    return text[start:end]


server = source("game/server/vscript_server.cpp")
client = source("game/client/vscript_client.cpp")
shared = source("game/shared/vscript_shared.cpp")
base = source("game/server/baseentity.cpp")
physics = source("game/shared/physics_main_shared.cpp")
dispatch = extract(physics, "bool CBaseEntity::PhysicsRunSpecificThink(")
assert dispatch.index("SetNextThink( nContextIndex, TICK_NEVER_THINK )") < dispatch.index("PhysicsDispatchThink( thinkFunc )")
for realm in (server, client):
    include = extract(realm, "bool DoIncludeScript(")
    assert include.index("VScriptIsRelativeIncludePath") < include.index("VScriptRunScript")
assert 'VScriptRunScript( paths[i].Get(), hScope, false )' in shared

cpp = r"""
#include <cassert>
#include <cstring>
#include <cmath>
#include <cstdio>
#include <cstddef>
#define TERROR
#define MAX_PATH 260
#define TICK_NEVER_THINK -1
#define V_strlen std::strlen
#define DevWarning(...) ((void)0)
using std::size_t;
bool V_IsAbsolutePath(const char *p) {
    return p[0]=='/' || p[0]=='\\' || (p[0] && p[1]==':');
}
struct string_t {
    const char *s;
    string_t(const char *x=""):s(x){}
    bool operator==(const string_t &o) const { return std::strcmp(s,o.s)==0; }
    bool operator!=(const string_t &o) const { return !(*this==o); }
    const char *ToCStr() const { return s; }
};
#define NULL_STRING string_t()
#define STRING(x) (x).ToCStr()
string_t AllocPooledString(const char *s) { return string_t(s); }
struct Globals { float curtime=10; } globals, *gpGlobals=&globals;
struct ConVarRef {
    explicit ConVarRef(const char*){}
    float GetFloat() const { return 0.2f; }
} sv_script_think_interval("sv_script_think_interval");
enum { FIELD_VOID, FIELD_FLOAT, FIELD_INTEGER, FIELD_BOOLEAN, FIELD_CHARACTER };
struct ScriptVariant_t {
    int m_type=FIELD_VOID;
    bool assigned=false;
    float value=0;
    bool AssignTo(float *out) const { if(assigned)*out=value; return assigned; }
};
struct VM { void ReleaseValue(ScriptVariant_t &r) { r.m_type=FIELD_VOID; } } vm, *g_pScriptVM=&vm;
class CBaseEntity {
public:
    using Think = void (CBaseEntity::*)();
    string_t m_iszScriptThinkFunction;
    Think think=nullptr;
    float next=TICK_NEVER_THINK;
    bool marked=false;
    bool (*callback)(CBaseEntity&,ScriptVariant_t*)=nullptr;
    bool IsMarkedForDeletion() const { return marked; }
    const char *GetDebugName() const { return "test"; }
    int GetNextThinkTick(const char*) const {
        return next==TICK_NEVER_THINK?TICK_NEVER_THINK:std::lround(next*100);
    }
    void SetContextThink(Think fn,float time,const char*) {
        think=fn;
        if(time!=0)next=time;
    }
    bool CallScriptFunction(const char*,ScriptVariant_t *r) { return callback(*this,r); }
    void ScriptThink();
    void Tick() { assert(think); next=TICK_NEVER_THINK; (this->*think)(); }
};
using HSCRIPT=CBaseEntity*;
CBaseEntity *ToEnt(HSCRIPT h) { return h; }
""" + extract(server, "static void TerrorAddThinkToEnt(") + "\n" + extract(
    server, "static void TerrorStopThinkForEnt(") + "\n" + extract(
    base, "void CBaseEntity::ScriptThink(") + "\n" + extract(
    shared, "bool VScriptIsRelativeIncludePath(") + r"""
bool close(float a,float b) { return std::fabs(a-b)<0.0001f; }
int main() {
    CBaseEntity e;
    e.callback=[](CBaseEntity&,ScriptVariant_t *r){r->m_type=FIELD_FLOAT;r->assigned=true;r->value=0.1f;return true;};
    TerrorAddThinkToEnt(&e,"first");
    assert(close(e.next,10.2f));
    e.Tick();
    assert(close(e.next,10.1f));
    e.callback=[](CBaseEntity&,ScriptVariant_t *){return true;};
    e.Tick();
    assert(close(e.next,10.2f));
    e.callback=[](CBaseEntity& e,ScriptVariant_t *r){
        TerrorStopThinkForEnt(&e);r->m_type=FIELD_FLOAT;r->assigned=true;r->value=0.1f;return true;
    };
    e.Tick();
    assert(!e.think && e.next==TICK_NEVER_THINK && e.m_iszScriptThinkFunction==NULL_STRING);
    TerrorAddThinkToEnt(&e,"first");
    e.callback=[](CBaseEntity& e,ScriptVariant_t *r){
        TerrorAddThinkToEnt(&e,"replacement");r->m_type=FIELD_FLOAT;r->assigned=true;r->value=0.1f;return true;
    };
    e.Tick();
    assert(e.m_iszScriptThinkFunction==string_t("replacement") && close(e.next,10.2f));
    e.callback=[](CBaseEntity& e,ScriptVariant_t *r){
        TerrorAddThinkToEnt(&e,"replacement");r->m_type=FIELD_FLOAT;r->assigned=true;r->value=0.1f;return true;
    };
    e.Tick();
    assert(close(e.next,10.2f));
    e.callback=[](CBaseEntity& e,ScriptVariant_t *r){e.marked=true;r->m_type=FIELD_FLOAT;r->assigned=true;r->value=0.1f;return true;};
    e.Tick();
    assert(e.next==TICK_NEVER_THINK);
    e.marked=false;
    TerrorAddThinkToEnt(&e,"first");
    TerrorStopThinkForEnt(&e);
    assert(!e.think && e.next==TICK_NEVER_THINK);
    TerrorAddThinkToEnt(nullptr,"first");
    TerrorStopThinkForEnt(nullptr);
    const char *valid[]={"mapspawn","rocketdude/rd_events","folder\\script.nuc","./foo.nut","my folder/script.nut"};
    for(const char *s:valid)
        assert(VScriptIsRelativeIncludePath(s));
    const char *invalid[]={"","/tmp/file.nut","\\\\host\\file.nut","C:foo.nut","C:\\foo.nut","../foo.nut","foo/../../bar.nut",
                       "foo/.. /bar.nut","foo/.../bar.nut","foo//bar.nut","foo/","file.nut:stream"};
    for(const char *s:invalid)
        assert(!VScriptIsRelativeIncludePath(s));
    assert(!VScriptIsRelativeIncludePath(nullptr));
    char longPath[261]; std::memset(longPath,'x',260); longPath[260]=0;
    assert(!VScriptIsRelativeIncludePath(longPath));
}
"""

with tempfile.TemporaryDirectory(prefix="vscript_think_include_") as directory:
    src = Path(directory) / "probe.cpp"
    exe = Path(directory) / "probe.exe"
    src.write_text(cpp, encoding="utf-8")
    subprocess.run(["C:/Program Files/LLVM/bin/clang++.exe", "-std=c++17",
                    "-D_ALLOW_COMPILER_AND_STL_VERSION_MISMATCH", "-Wall",
                    "-Wextra", "-Werror", str(src), "-o", str(exe)], check=True)
    subprocess.run([str(exe)], check=True)

report = ROOT / "porting/logs/worker7_vscript_corpus_20261205.json"
if report.exists():
    data = json.loads(report.read_text(encoding="utf-8-sig"))
    assert data["official_packed_count"] == 314
    assert not data["missing_literal_includes"]
    assert not data["singleton_binding_name_gaps"]
    for script in data["scripts"]:
        for include in script["includes"]:
            path = include["literal"]
            if path is not None:
                assert not path.startswith(("/", "\\")) and ":" not in path
                assert ".." not in path.replace("\\", "/").split("/")
print("PASS: actual extracted production scheduler, self-cancel/replace/remove and relative IncludeScript guard; no game DLL or runtime claim")
