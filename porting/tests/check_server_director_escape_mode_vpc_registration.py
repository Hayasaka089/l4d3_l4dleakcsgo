from pathlib import Path


ROOT = Path(__file__).resolve().parents[2]
VPC = (ROOT / "game/server/server_terror_native_inc.vpc").read_text(encoding="utf-8")
PROJECT = (ROOT / "game/server/server_terror.vcxproj").read_text(encoding="utf-8")
DIRECTOR = (ROOT / "game/server/terror/Director.h").read_text(encoding="utf-8")


for path in (
    'game/server/terror/Director/DirectorEscapeMode.cpp',
    'game/server/terror/Director/DirectorEscapeMode.h',
):
    assert f'$SRCDIR/{path}' in VPC, f"VPC does not register {path}"

assert '"Director\\DirectorEscapeMode.h"' in DIRECTOR
assert 'terror\\Director\\DirectorEscapeMode.cpp' in PROJECT
assert 'terror\\Director\\DirectorEscapeMode.h' in PROJECT

# The CSGO movement unit owns globals also declared by the old Terror copy.
# Keep the duplicate out of the active server VPC.
assert 'cstrike15\\cs_playermove.cpp' in VPC
assert 'terror\\terror_playermove.cpp' not in VPC

print("PASS: Director escape mode is registered in the active server VPC and generated project.")
print("PASS: duplicate Terror player-move translation unit remains excluded.")
