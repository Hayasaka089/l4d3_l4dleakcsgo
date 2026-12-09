"""Verify retail melee trails, their MDL attachments and model-switch cleanup.

Every retired first-person model must release its attachment-following effects
before the new studio header replaces the previous attachment index table.
"""
from pathlib import Path
import struct
import sys

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "porting/tools"))
from audit_l4d2_script_corpus import LAYERS, read_pack

source = (ROOT / "game/shared/terror/TerrorViewModel.cpp").read_text("utf-8")
dispatcher = (ROOT / "game/client/c_baseanimating.cpp").read_bytes().decode("latin1")
on_new = source.split("CStudioHdr *CTerrorViewModel::OnNewModel()", 1)[1].split(
    "static int SelectWeaponIdleSequence", 1
)[0]
assert on_new.index("ParticleProp()->StopEmissionAndDestroyImmediately()") < on_new.index(
    "BaseClass::OnNewModel()"
)
assert "if ( ViewModelIndex() == 0 )" in on_new
assert "m_pEjectBrassEffect = NULL" in on_new

# The generic Source dispatcher used -1 as the missing-attachment test.
# Terror/Source returns zero for a failed name lookup. Both the initial trail
# and secondary control points must reject zero before the particle renderer
# attempts to resolve the attachment (or warns every frame).
create = dispatcher.split("case AE_CL_CREATE_PARTICLE_EFFECT:", 1)[1].split(
    "case AE_CL_STOP_PARTICLE_EFFECT:", 1
)[0]
control = dispatcher.split("case AE_CL_ADD_PARTICLE_EFFECT_CP:", 1)[1].split(
    "case AE_CL_PLAYSOUND:", 1
)[0]
assert "if ( iAttachment <= 0 )" in create
assert "iAttachment > studio->GetNumAttachments()" in create
assert "if ( iAttachmentCP1 <= 0 )" in create
assert "iAttachmentCP1 > studio->GetNumAttachments()" in create
assert "StopEmissionAndDestroyImmediately( pEffect )" in create
assert "if ( !pEffect )" in create
assert "if ( iAttachment <= 0 )" in control
assert "iAttachment > studio->GetNumAttachments()" in control


def integer(data, pos):
    return struct.unpack_from("<i", data, pos)[0]


def cstring(data, pos):
    return data[pos:data.index(b"\0", pos)].decode("ascii", errors="replace")


retail = Path("C:/Program Files (x86)/Steam/steamapps/common/Left 4 Dead 2")
models = {}
for layer in LAYERS:
    models.update(read_pack(
        retail / layer / "pak01_dir.vpk",
        lambda key: key.startswith("models/weapons/melee/v_") and key.endswith(".mdl"),
    ))

trails = {}
for name, data in models.items():
    assert data[:4] == b"IDST" and integer(data, 4) == 49
    attachment_count, attachment_table = struct.unpack_from("<ii", data, 240)
    attachments = {
        cstring(data, attachment_table + i * 92 +
                integer(data, attachment_table + i * 92))
        for i in range(attachment_count)
    }
    count, table = struct.unpack_from("<ii", data, 188)
    for sequence in range(count):
        base = table + sequence * 212
        for event_idx in range(integer(data, base + 24)):
            event = base + integer(data, base + 28) + event_idx * 80
            options = cstring(data, event + 12)
            if not options.startswith("weapon_melee_blur"):
                continue
            parts = options.split()
            assert len(parts) == 3 and parts[1] == "follow_attachment", (name, options)
            assert parts[2] in attachments, (name, parts[2], attachments)
            trails.setdefault(name, set()).add(parts[0])

assert len(trails) == 11, sorted(trails)
assert "weapon_melee_blur" in set().union(*trails.values())
assert "weapon_melee_blur_machete" in set().union(*trails.values())
print(f"PASS: {len(trails)} retail melee viewmodels have authored valid trail attachments; "
      "VM0 model swap immediately destroys old attachment-following effects")
