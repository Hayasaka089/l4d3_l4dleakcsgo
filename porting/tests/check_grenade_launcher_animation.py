"""Check native launcher activity registration, mounted MDL and production dispatch."""
from pathlib import Path
import re
import struct
import subprocess
import sys
import tempfile

import pefile

ROOT = Path(__file__).resolve().parents[2]
RETAIL = Path("C:/Program Files (x86)/Steam/steamapps/common/Left 4 Dead 2")
NATIVE = Path("C:/ReverseEngineering/L4D2/Steam_Win32_20261127")
sys.path.insert(0, str(ROOT / "porting/tools"))
from audit_l4d2_script_corpus import LAYERS, read_pack

PAIRS = [
    ("DEPLOY", 0xB3, 0x4FC),
    ("PRIMARYATTACK", 0xBF, 0x4E4),
    ("RELOAD", 0xC1, 0x4F0),
    ("MELEE", 0x4E2, 0x4E6),
    ("ITEMPICKUP_EXTEND", 0x334, 0x335),
    ("ITEMPICKUP_LOOP", 0x336, 0x337),
    ("ITEMPICKUP_RETRACT", 0x338, 0x339),
    ("HELPINGHAND_EXTEND", 0x33A, 0x33B),
    ("HELPINGHAND_LOOP", 0x33C, 0x33D),
    ("HELPINGHAND_RETRACT", 0x33E, 0x33F),
    ("PICKUP", 0xD9, 0x4E7),
]

pe = pefile.PE(str(NATIVE / "input/server.dll"))
base = pe.OPTIONAL_HEADER.ImageBase
assert pe.get_dword_at_rva(0x106C1B0C + 0x6B4 - base) == 0x103CEF40
client = pefile.PE(str(NATIVE / "input/client.dll"))
assert client.get_dword_at_rva(0x105F40EC + 0x698 - client.OPTIONAL_HEADER.ImageBase) == 0x102FBC10

registration = {}
for m in re.finditer(rb"\x68(.{4})\x68(.{4})\xe8",
                     pe.get_data(0x10002000 - base, 0x6000), re.S):
    value, address = struct.unpack("<II", m.group(1) + m.group(2))
    try:
        name = pe.get_string_at_rva(address - base)
        if name.startswith(b"ACT_VM_"):
            registration[value] = name.decode("ascii")
    except (pefile.PEFormatError, UnicodeError, AttributeError):
        pass
for name, original, translated in PAIRS:
    assert registration[original] == "ACT_VM_" + name
    assert registration[translated] == "ACT_VM_" + name + "_LAYER"
for binary, addr in (("server", "103cef40"), ("client", "102fbc10")):
    native = (NATIVE / "export" / (binary + ".dll.txt")).read_text(errors="replace")
    native = native.split("----- FUN_" + addr + " @", 1)[1].split("\n", 1)[1].split("-----", 1)[0]
    for _, original, translated in PAIRS:
        assert hex(original) in native and hex(translated) in native

model_name = "models/v_models/v_grenade_launcher.mdl"
script_name = "scripts/weapon_grenade_launcher.txt"
assets = {}
for mount in LAYERS:
    assets.update(read_pack(RETAIL / mount / "pak01_dir.vpk",
                            lambda k: k in (model_name, script_name)))
mdl = assets[model_name]
assert mdl == (ROOT.parent / "game/left4dead3" / model_name).read_bytes()
assert mdl[:4] == b"IDST"
integer = lambda pos: struct.unpack_from("<i", mdl, pos)[0]
string = lambda pos: mdl[pos:mdl.index(b"\0", pos)].decode("ascii")
assert integer(4) == 49
sequences = {}
for index in range(integer(188)):
    pos = integer(192) + index * 212
    activity = string(pos + integer(pos + 8))
    if activity:
        assert activity not in sequences
        sequences[activity] = (index, integer(pos + 24))
assert len(sequences) == 21
for name, _, _ in PAIRS[:-1]:
    assert "ACT_VM_" + name in sequences
    assert "ACT_VM_" + name + "_LAYER" in sequences
assert "ACT_VM_PICKUP" not in sequences and "ACT_VM_PICKUP_LAYER" not in sequences
assert sequences["ACT_VM_PRIMARYATTACK"][1] == 1
assert sequences["ACT_VM_PRIMARYATTACK_LAYER"][1] == 0
assert sequences["ACT_VM_RELOAD_LAYER"][1] == 4
assert sequences["ACT_VM_DEPLOY_LAYER"][1] == 1
for script in (assets[script_name], (ROOT.parent / "game/left4dead3" / script_name).read_bytes()):
    assert re.search(rb'"ReloadDuration"\s+"-1"', script)
print("PASS: both native virtual slots, 11 native mappings, 10 authored pairs and exact retail MDL")

source = (ROOT / "game/shared/terror/weapons/grenadelauncher.cpp").read_text()


def extract(signature):
    start = source.index(signature)
    end = source.index("{", start) + 1
    depth = 1
    while depth:
        depth += (source[end] == "{") - (source[end] == "}")
        end += 1
    return source[start:end]


activities = ["ACT_INVALID=-1", "ACT_VM_IDLE=1", "ACT_VM_DRAW"]
for name, _, _ in PAIRS:
    activities += ["ACT_VM_" + name, "ACT_VM_" + name + "_LAYER"]
fixture = r'''
#include <cassert>
#include <cstdio>
#include <cstring>
enum Activity {ACTIVITIES};
int pickup=-1;
int ActivityList_IndexForName(const char*) { return pickup; }
struct Desc {int numevents=0;};
struct CStudioHdr {
 Desc seq[23];
 bool available=true;
 bool SequencesAvailable(){return available;}
 int GetNumSeq(){return 23;}
 Desc& pSeqdesc(int n){return seq[n];}
};
struct CBaseViewModel {
 CStudioHdr hdr;
 int map[ACT_VM_PICKUP_LAYER+1];
 CBaseViewModel(){for(int &v:map)v=-1; MODEL_INIT}
 CStudioHdr* GetModelPtr(){return &hdr;}
 int SelectWeightedSequence(Activity a){return a>=0 ? map[a]:-1;}
};
struct CCSPlayer { CBaseViewModel vm; CBaseViewModel* GetViewModel(int){return &vm;} };
struct CTerrorWeaponInfo {char m_szFireActivity[16]={},m_szReloadActivity[16]={},m_szDeployActivity[16]={};};
struct Base {
 int last=-1, calls=0, fail=-1;
 bool SendWeaponAnim(int a){last=a;++calls;return a!=fail;}
};
struct CGrenadeLauncher:Base {
 using BaseClass=Base;
 CCSPlayer player;
 CCSPlayer* owner=&player;
 CTerrorWeaponInfo info;
 int m_nViewModelIndex=0, pairOverride=-1;
 CCSPlayer* GetPlayerOwner(){return owner;}
 CTerrorWeaponInfo& GetTerrorWeaponData(){return info;}
 void SetViewModel(){}
 int FindViewModelEventLayer(CBaseViewModel*,int root){return pairOverride>=0?pairOverride:root+1;}
 static Activity TranslateViewModelLayerActivity(Activity);
 bool SendWeaponAnim(int);
};
TRANSLATE
DISPATCH
int main(){
 CGrenadeLauncher launcher;
 CHECK_PAIRS
 assert(launcher.SendWeaponAnim(ACT_VM_DRAW) && launcher.last==ACT_VM_DEPLOY_LAYER);
 assert(launcher.SendWeaponAnim(ACT_VM_IDLE) && launcher.last==ACT_VM_IDLE);
 assert(launcher.SendWeaponAnim(ACT_VM_PICKUP) && launcher.last==ACT_VM_PICKUP);
 pickup=ACT_VM_PICKUP_LAYER;
 assert(launcher.TranslateViewModelLayerActivity(ACT_VM_PICKUP)==ACT_VM_PICKUP_LAYER);
 assert(launcher.SendWeaponAnim(ACT_VM_PICKUP) && launcher.last==ACT_VM_PICKUP);
 launcher.info.m_szDeployActivity[0]='x';
 assert(launcher.SendWeaponAnim(ACT_VM_DRAW) && launcher.last==ACT_VM_DRAW);
 launcher.info.m_szDeployActivity[0]=0;
 launcher.player.vm.map[ACT_VM_RELOAD_LAYER]=-1;
 assert(launcher.SendWeaponAnim(ACT_VM_RELOAD) && launcher.last==ACT_VM_RELOAD);
 launcher.player.vm.map[ACT_VM_RELOAD_LAYER]=8;
 launcher.pairOverride=22;
 assert(launcher.SendWeaponAnim(ACT_VM_RELOAD) && launcher.last==ACT_VM_RELOAD);
 launcher.pairOverride=-1;
 launcher.fail=ACT_VM_RELOAD_LAYER;
 assert(launcher.SendWeaponAnim(ACT_VM_RELOAD) && launcher.last==ACT_VM_RELOAD);
 launcher.owner=nullptr;
 assert(launcher.SendWeaponAnim(ACT_VM_MELEE) && launcher.last==ACT_VM_MELEE);
 puts("PASS: production activity dispatch with retail sequence/event data, root event preservation, fallback and overrides");
}
'''
model_init = "".join(f"map[{a}]={seq};hdr.seq[{seq}].numevents={events};"
                     for a, (seq, events) in sequences.items() if a in activities)
checks = []
for name, _, _ in PAIRS[:-1]:
    root = "ACT_VM_" + name
    layer = root + "_LAYER"
    selected = root if sequences[root][1] else layer
    checks.append(f"assert(launcher.TranslateViewModelLayerActivity({root})=={layer});"
                  f"assert(launcher.SendWeaponAnim({root}) && launcher.last=={selected});")
fixture = (fixture.replace("ACTIVITIES", ",".join(activities))
           .replace("MODEL_INIT", model_init).replace("CHECK_PAIRS", "\n".join(checks))
           .replace("TRANSLATE", extract("Activity CGrenadeLauncher::TranslateViewModelLayerActivity"))
           .replace("DISPATCH", extract("bool CGrenadeLauncher::SendWeaponAnim")))
with tempfile.TemporaryDirectory(prefix="launcher_animation_") as directory:
    cpp = Path(directory) / "check.cpp"
    exe = Path(directory) / "check.exe"
    cpp.write_text(fixture, encoding="utf-8")
    subprocess.run(["clang++", "-std=c++17", "-D_ALLOW_COMPILER_AND_STL_VERSION_MISMATCH",
                    str(cpp), "-o", str(exe)], check=True)
    subprocess.run([str(exe)], check=True)
