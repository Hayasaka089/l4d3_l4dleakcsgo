"""Execute the production GameRules vote-restart methods with deterministic sinks.

In native Source a voted same-map restart must produce one RestartRound call;
repeating it increments competitive rounds/halves a second time. This test
extracts the real methods rather than accepting a textual count of symbols.
"""
from pathlib import Path
import subprocess
import tempfile

ROOT = Path(__file__).resolve().parents[2]
source = (ROOT / "game/shared/terror/TerrorGameRules.cpp").read_text(
    encoding="utf-8"
)


def method(name):
    start = source.index(f"void CTerrorGameRules::{name}(")
    opening = source.index("{", start)
    cursor, depth = opening + 1, 1
    while depth:
        if source[cursor] == "{":
            depth += 1
        elif source[cursor] == "}":
            depth -= 1
        cursor += 1
    return source[start:cursor]


cpp = r"""
#include <assert.h>
#include <string.h>
#include <stdio.h>
typedef const char* string_t;
#define NULL_STRING nullptr
#define STRING(value) (value)
string_t AllocPooledString(const char* value){return value;}
struct Engine {
    int transitions=0;
    char lastMap[128]{};
    void ChangeLevel(const char* map,void*){
        ++transitions;
        strcpy_s(lastMap,sizeof(lastMap),map);
    }
} state,*engine=&state;
struct MockBase {
    int ticks=0;
    void EndGameFrame(){++ticks;}
};
class CTerrorGameRules : public MockBase {
public:
    typedef MockBase BaseClass;
    bool m_bRestartFromVote=false;
    bool m_bResetSurvivorInventory=false;
    string_t m_iszRestartFromVoteMap=NULL_STRING;
    int roundRestarts=0;
    void QueueRestartFromVote(const char*);
    void EndGameFrame();
    void RestartRound(){++roundRestarts;}
};
""" + method("QueueRestartFromVote") + "\n" + method("EndGameFrame") + r"""
int main(){
    CTerrorGameRules rules;
    rules.QueueRestartFromVote(nullptr);
    rules.EndGameFrame();
    assert(rules.roundRestarts==1); // old source performed two
    assert(rules.m_bResetSurvivorInventory);
    assert(state.transitions==0);
    rules.EndGameFrame();
    assert(rules.roundRestarts==1 && rules.ticks==2);

    rules.m_bResetSurvivorInventory=false;
    rules.QueueRestartFromVote("c1m2_streets");
    rules.EndGameFrame();
    assert(state.transitions==1 && strcmp(state.lastMap,"c1m2_streets")==0);
    assert(rules.roundRestarts==1 && !rules.m_bResetSurvivorInventory);
    rules.EndGameFrame();
    assert(state.transitions==1);

    // Last vote wins; empty map requests one same-map restart.
    rules.QueueRestartFromVote("c1m4_atrium");
    rules.QueueRestartFromVote("");
    rules.EndGameFrame();
    assert(rules.roundRestarts==2 && state.transitions==1);
    assert(rules.ticks==5);
    puts("PASS: production GameRules vote restart runs exactly once; map vote changes level once");
}
"""

with tempfile.TemporaryDirectory(prefix="vote_round_") as directory:
    source_file = Path(directory) / "vote.cpp"
    executable = Path(directory) / "vote.exe"
    source_file.write_text(cpp, encoding="utf-8")
    subprocess.run(
        ["clang++", "-std=c++17", "-O0", str(source_file), "-o", str(executable)],
        check=True,
    )
    subprocess.run([str(executable)], check=True)
