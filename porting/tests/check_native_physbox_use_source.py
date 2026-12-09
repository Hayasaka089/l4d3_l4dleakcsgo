"""Check the authored physbox flags against the retail ELF and the FGD."""

from pathlib import Path
import re
import sys
from struct import unpack_from


ROOT = Path(__file__).resolve().parents[2]
ELF = Path("C:/ReverseEngineering/L4D2/Server/Binary/server.so").read_bytes()
phoff, = unpack_from("<I", ELF, 28)
phentsize, phnum = unpack_from("<HH", ELF, 42)
segments = [unpack_from("<8I", ELF, phoff + index * phentsize) for index in range(phnum)]


def native(address, size):
    for kind, offset, start, _, filesz, *_ in segments:
        if kind == 1 and start <= address and address + size <= start + filesz:
            offset += address - start
            return ELF[offset:offset + size]
    raise ValueError(hex(address))


def check_call(address, callee):
    opcode, displacement = unpack_from("<Bi", native(address, 5))
    assert opcode == 0xE8 and address + 5 + displacement == callee


caps, use = [unpack_from("<I", native(0xCA5948 + slot, 4))[0] for slot in (0xA4, 0x1AC)]
assert (caps, use) == (0x78C230, 0x78C2C0)
assert native(0x78C254, 7) == bytes.fromhex("a9 00 00 08 00 75 45")
assert native(0x78C25B, 7) == bytes.fromhex("a9 00 00 04 00 74 0e")
assert native(0x78C279, 16) == bytes.fromhex("c744240800000043 c744240400000c42")
check_call(0x78C289, 0x79D450)
check_call(0x78C307, 0x62DF10)
assert native(0x78C312, 7) == bytes.fromhex("a9 00 00 04 00 75 27")
assert native(0x78DF6A, 7) == bytes.fromhex("f6834a01000010")
check_call(0x78DFA5, 0x62DF10)
assert native(0x78DFE2, 6) == bytes.fromhex("81e6ffffefff")
assert native(0x79D463, 7) == bytes.fromhex("80be8601000006")
assert native(0x79D488, 8) == bytes.fromhex("c744240800040000")
assert native(0x79D4D0, 7) == bytes.fromhex("ff5150a8807595")
assert native(0x79D4DF, 7) == bytes.fromhex("ff511884c07586")
assert native(0x79D522, 7) == bytes.fromhex("ff512c84c0759f")

fgd_path = Path(sys.argv[1]) if len(sys.argv) > 1 else ROOT.parent / "game/left4dead3/fgd/base.fgd"
fgd = fgd_path.read_text(encoding="utf-8", errors="replace")
box = fgd.split("= func_physbox :", 1)[1].split("@BaseClass", 1)[0]
assert re.search(r'262144\s*:\s*"Ignore \+USE for Pickup"', box)
assert re.search(r'1048576\s*:\s*"Start Asleep"', box)
header = (ROOT / "game/server/physobj.h").read_text(encoding="latin1")
terror_flags = header.split("#ifdef TERROR", 1)[1].split("#else", 1)[0]
for flag, value in (("SF_PHYSBOX_ASLEEP", 0x100000), ("SF_PHYSBOX_IGNOREUSE", 0x40000)):
    assert int(re.search(rf"^#define {flag}\s+(\w+)", terror_flags, re.M)[1], 0) == value

source = (ROOT / "game/server/physobj.cpp").read_text(encoding="latin1")
spawn = source.split("void CPhysBox::Spawn(", 1)[1].split("bool CPhysBox::CreateVPhysics", 1)[0]
assert "SF_PHYSBOX_NO_ROTORWASH_PUSH" in spawn.split("#ifndef TERROR", 1)[1].split("#endif", 1)[0]
create = source.split("bool CPhysBox::CreateVPhysics", 1)[1].split("int CPhysBox::ObjectCaps", 1)[0]
assert re.search(r"!HasSpawnFlags\(\s*SF_PHYSBOX_ASLEEP\s*\)\s*\)\s*\{\s*pPhysics->Wake\(\)", create)
caps = source.split("int CPhysBox::ObjectCaps", 1)[1].split("void CPhysBox::Use", 1)[0]
assert caps.index("SF_PHYSBOX_ENABLE_PICKUP_OUTPUT") < caps.index("SF_PHYSBOX_IGNOREUSE") < caps.index("CanPickupObject( this, 35, 128 )")
use = source.split("void CPhysBox::Use", 1)[1].split("bool CPhysBox::CanBePickedUpByPhyscannon", 1)[0]
assert use.index("SF_PHYSBOX_ENABLE_PICKUP_OUTPUT") < use.index("m_OnPlayerUse.FireOutput( this, this )") < use.index("SF_PHYSBOX_IGNOREUSE") < use.index("pPlayer->PickupObject( this )")
wake = source.split("void CPhysBox::VPhysicsUpdate", 1)[1].split("void CPhysBox::OnPhysGunPickup", 1)[0]
assert wake.index("SF_PHYSBOX_ASLEEP") < wake.index("!pPhysics->IsAsleep()") < wake.index("m_OnAwakened.FireOutput(this, this)") < wake.index("FireTargets(") < wake.index("RemoveSpawnFlags( SF_PHYSBOX_ASLEEP )")

player = (ROOT / "game/shared/baseplayer_shared.cpp").read_text(encoding="latin1")
eligible = player.split("bool CBasePlayer::CanPickupObject", 1)[1].split("float CBasePlayer::GetHeldObjectMass", 1)[0]
assert "|| defined( TERROR )" in eligible
assert re.search(r"!pList\[i\]->IsMoveable\(\)\s*\)\s*\{\s*#ifdef TERROR\s*return false;", eligible)
assert "VPhysicsGetObjectList( pList, ARRAYSIZE(pList) )" in eligible
assert "objectMass += pList[i]->GetMass()" in eligible
assert "FVPHYSICS_NO_PLAYER_PICKUP" in eligible and "IsHinged()" in eligible
assert "size.x > sizeLimit || size.y > sizeLimit || size.z > sizeLimit" in eligible

print("PASS: retail physbox flag bits, output branches, and source pickup eligibility")
