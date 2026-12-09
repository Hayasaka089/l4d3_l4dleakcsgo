"""Execute the actual Scavenge HUD score updates against dynamic score states.

The original client.so 0x008450c0, rather than a derived goal delta, is the
reference for the displayed score and total. Steam VPK controls are inspected
without copying or rewriting the retail resource.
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
path = "resource/ui/hud/hudscavengetimer.res"
assets = {}
for layer in LAYERS:
    package = steam / layer / "pak01_dir.vpk"
    if package.exists():
        assets.update(read_pack(package, lambda key: key == path))
assert path in assets
resource = assets[path].decode("latin1")
for name in ("CurrentScoreDigits", "ItemsRemainingDigits", "ScoreToBeatDigits"):
    assert re.search(
        r'"' + re.escape(name) + r'"\s*\{\s*"ControlName"\s*"Label"',
        resource,
        re.IGNORECASE,
    ), name

native = Path(
    "C:/ReverseEngineering/L4D2/Client/Exports/client.so_ALL_decompiled.cpp"
).read_text(encoding="utf-8")
start = native.index("//===== FUN_008450c0 @ 008450c0")
end = native.index("//===== ", start + 15)
function = native[start:end]
assert "iVar5 = FUN_004f1880(DAT_00f09780,2,0xffffffff)" in function
assert "iVar4 = FUN_004f09e0(DAT_00f09780)" in function
assert "iVar5 + iVar4" in function

source = (ROOT / "game/client/terror/hud/ScavengeTimerHud.cpp").read_text(
    encoding="utf-8"
)
start = source.index("const int survivorSide = rules->AreTeamsFlipped() ? 1 : 0;")
end = source.index('SetHudNumber( this, "ScoreToBeatDigits"', start)
production = source[start:end]

program = r"""
#include <assert.h>
#include <stdio.h>
#include <string.h>
struct Rules {
    bool flipped=false;
    int score[2]{0,0};
    int remaining=0;
    int goal=0;
    bool AreTeamsFlipped() const { return flipped; }
    int GetScavengeRoundHalfScore(int side) const { return score[side]; }
    int GetScavengeItemsRemaining() const { return remaining; }
    int GetScavengeItemsGoal() const { return goal; }
};
struct HUD {
    int score=-123, total=-123;
    void SetHudNumber(HUD*,const char* control,int value) {
        if (!strcmp(control,"CurrentScoreDigits"))score=value;
        if (!strcmp(control,"ItemsRemainingDigits"))total=value;
    }
    void Update(Rules* rules) {
""" + production + r"""
    }
};
int main() {
    HUD panel;
    Rules rules;
    rules.goal=16; rules.remaining=7; rules.score[0]=3; rules.score[1]=1;
    panel.Update(&rules);
    // Native 3 / 10, not the old port's 9 / 16.
    assert(panel.score==3 && panel.total==10);
    rules.flipped=true; rules.score[1]=5;rules.remaining=2;
    panel.Update(&rules);
    assert(panel.score==5 && panel.total==7);
    rules.goal=0;rules.remaining=0;rules.score[1]=0;
    panel.Update(&rules);
    assert(panel.score==0 && panel.total==0);
    rules.remaining=3;rules.goal=99;rules.score[1]=2;
    panel.Update(&rules);
    assert(panel.score==2 && panel.total==5);
    puts("PASS: extracted Scavenge timer production score/remaining updates match client.so 008450c0");
}
"""

with tempfile.TemporaryDirectory(prefix="scavenge_timer_") as directory:
    cpp = Path(directory) / "timer.cpp"
    exe = Path(directory) / "timer.exe"
    cpp.write_text(program, encoding="utf-8")
    subprocess.run(["clang++", "-std=c++17", str(cpp), "-o", str(exe)], check=True)
    subprocess.run([str(exe)], check=True)
