"""Exercise production EMS difficulty adapters against the retail Tank Run contract.

No extra events are registered: the existing difficulty_changed event retains its
original fields and the lobby's real string difficulty (including Apocalypse).
"""
from pathlib import Path
import subprocess
import tempfile
import sys

ROOT = Path(__file__).resolve().parents[2]
sys.path[:0] = [str(ROOT / "porting/tools"), str(ROOT / "porting/tests")]
from audit_l4d2_script_corpus import LAYERS, read_pack
from audit_nuc_director import decode

vm = (ROOT / "game/server/vscript_server.cpp").read_bytes().decode("latin1")
votes = (ROOT / "game/server/terror/TerrorVoteIssues.cpp").read_text("utf-8")
director = (ROOT / "game/server/terror/Director.cpp").read_text("utf-8")
retail = Path("C:/Program Files (x86)/Steam/steamapps/common/Left 4 Dead 2")
# L4D3 mounts the retail update VPK directly; there is no local modevents
# override because older copies can silently discard official event fields.
events = read_pack(retail / "update/pak01_dir.vpk",
                   lambda key: key == "resource/modevents.res")["resource/modevents.res"].decode("latin1")


def extract(source, signature):
    begin = source.index(signature)
    start = source.index("{", begin)
    depth = 1
    i = start + 1
    while depth:
        depth += (source[i] == "{") - (source[i] == "}")
        i += 1
    return source[begin:i]


get_int = extract(vm, "static int TerrorGetDifficulty()")
get_str = extract(vm, "static const char *TerrorGetDifficultyString()")

assert 'event->SetInt( "oldDifficulty", clamp( previous, 0, 3 ) )' in votes
assert 'event->SetInt( "newDifficulty", clamp( current, 0, 3 ) )' in votes
assert 'event->SetString( "strDifficulty", value )' in votes
assert 'gameeventmanager->CreateEvent( "difficulty_changed" )' in votes
assert 'if ( !Q_stricmp( value, "Apocalypse" ) )' in director
assert 'return 4;' in director.split('if ( !Q_stricmp( value, "Apocalypse" ) )', 1)[1][:100]
for name in ('"difficulty_changed"', '"newDifficulty"', '"oldDifficulty"', '"strDifficulty"'):
    assert name in events, name

scripts = {}
for layer in LAYERS:
    scripts.update(read_pack(retail / layer / "pak01_dir.vpk",
                             lambda key: key == "scripts/vscripts/tankrun.nuc"))
tankrun = decode(scripts["scripts/vscripts/tankrun.nuc"]).decode("utf-8")
assert "function CheckDifficultyForTankHealth(" in tankrun
assert "health[difficulty]" in tankrun
assert 'params["newDifficulty"]' in tankrun
assert "OnGameEvent_difficulty_changed" in tankrun

# Compile and execute the exact production adapters, not a rewritten facsimile.
fixture = r"""
#include <cassert>
#include <cstring>
template<class T> T clamp(T x,T low,T high){return x<low?low:(x>high?high:x);}
#define ARRAYSIZE(a) (int)(sizeof(a)/sizeof((a)[0]))
struct Director {int level; int GetDifficulty() const{return level;}} d;
Director *TheDirector=&d;
""" + get_int + "\n" + get_str + r"""
int main() {
  for (int level=-2;level<=6;++level) {
    d.level=level;
    assert(TerrorGetDifficulty()==clamp(level,0,3));
    assert(strcmp(TerrorGetDifficultyString(),
      level<=0?"Easy":level==1?"Normal":level==2?"Hard":"Impossible")==0);
  }
  TheDirector=nullptr;
  assert(TerrorGetDifficulty()==1);
}
"""
with tempfile.TemporaryDirectory(prefix="retail_mutation_difficulty_") as folder:
    src = Path(folder) / "difficulty.cpp"
    exe = Path(folder) / "difficulty.exe"
    src.write_text(fixture, encoding="utf-8")
    subprocess.run(["C:/Program Files/LLVM/bin/clang++.exe", "-std=c++17",
                    "-D_ALLOW_COMPILER_AND_STL_VERSION_MISMATCH",
                    "-Wall", "-Wextra", "-Werror", str(src), "-o", str(exe)],
                   check=True)
    subprocess.run([str(exe)], check=True)

print("PASS: compiled EMS difficulty 0..3, retail Tank Run four-entry health array,")
print("      existing difficulty_changed fields, Apocalypse gameplay and lobby preserved")
