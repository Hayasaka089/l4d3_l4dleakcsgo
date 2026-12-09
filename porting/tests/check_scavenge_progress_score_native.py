"""Execute the actual Scavenge progress HUD score block versus retail L4D2.

The mounted Steam VPK and original client.so 0x00844370 define the two
values independently: actual survivor-side score and authored item goal.
"""
from pathlib import Path
import re
import subprocess
import sys
import tempfile

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "porting/tools"))
from audit_l4d2_script_corpus import LAYERS, read_pack

steam = Path("C:/Program Files (x86)/Steam/steamapps/common/Left 4 Dead 2")
resource_path = "resource/ui/hud/hudscavengeprogress.res"
mounted = {}
for layer in LAYERS:
    pack = steam / layer / "pak01_dir.vpk"
    if pack.is_file():
        mounted.update(read_pack(pack, lambda key: key == resource_path))
assert resource_path in mounted, resource_path
res = mounted[resource_path].decode("latin1")
for control in ("ItemsCollectedDigits", "ItemsGoalDigits"):
    assert re.search(
        r'"' + re.escape(control) + r'"\s*\{\s*"ControlName"\s*"Label"',
        res,
        re.IGNORECASE,
    ), control

decompiled = Path(
    "C:/ReverseEngineering/L4D2/Client/Exports/client.so_ALL_decompiled.cpp"
).read_text(encoding="utf-8")
address = decompiled.index("//===== FUN_00844370 @ 00844370")
end = decompiled.index("//===== ", address + 15)
native = decompiled[address:end]
assert "iVar1 = FUN_004f1880(DAT_00f09780,2,0xffffffff)" in native
assert "iVar1 = FUN_004f09f0(DAT_00f09780)" in native
assert "FUN_00844190" in native and "FUN_008442c0" in native

source = (ROOT / "game/client/terror/hud/ScavengeProgressHud.cpp").read_text(
    encoding="utf-8"
)
start = source.index('SetHudNumber( this, "ItemsCollectedDigits"')
end = source.index('SetHudNumber( this, "ItemsGoalDigits"', start)
end = source.index(";", end) + 1
production = source[start:end]

cpp = r"""
#include <assert.h>
#include <stdio.h>
#include <string.h>
struct Rules {
    bool flipped=false;
    int score[2]{},remaining=0,goal=0;
    int GetScavengeRoundHalfScore(int side) const{return score[side];}
    bool AreTeamsFlipped() const{return flipped;}
    int GetScavengeItemsRemaining() const{return remaining;}
    int GetScavengeItemsGoal() const{return goal;}
};
struct HUD {
    int collected=-1,goal=-1;
    void SetHudNumber(HUD*,const char* name,int value){
        if(!strcmp(name,"ItemsCollectedDigits"))collected=value;
        if(!strcmp(name,"ItemsGoalDigits"))goal=value;
    }
    void Update(Rules* rules){
""" + production + r"""
    }
};
int main(){
    Rules rules;
    HUD panel;
    rules.score[0]=3;rules.score[1]=1;rules.remaining=7;rules.goal=16;
    panel.Update(&rules);
    assert(panel.collected==3&&panel.goal==16); // not old goal - remaining = 9
    rules.flipped=true;rules.score[1]=5;rules.remaining=2;
    panel.Update(&rules);
    assert(panel.collected==5&&panel.goal==16);
    rules.score[1]=0;rules.remaining=0;rules.goal=10;
    panel.Update(&rules);
    assert(panel.collected==0&&panel.goal==10); // no false 10 collected
    rules.score[1]=2;rules.goal=0;rules.remaining=5;
    panel.Update(&rules);
    assert(panel.collected==2&&panel.goal==0);
    puts("PASS: extracted Scavenge progress HUD uses real survivor score and separate goal");
}
"""

with tempfile.TemporaryDirectory(prefix="scavenge_progress_") as directory:
    cpp_file = Path(directory) / "progress.cpp"
    exe = Path(directory) / "progress.exe"
    cpp_file.write_text(cpp, encoding="utf-8")
    subprocess.run(["clang++", "-std=c++17", str(cpp_file), "-o", str(exe)], check=True)
    subprocess.run([str(exe)], check=True)
