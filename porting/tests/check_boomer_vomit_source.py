"""Check the replicated Boomer spray and single emitter per active view."""
from pathlib import Path
import re

ROOT = Path(__file__).resolve().parents[2]
CLIENT = ROOT / "game/client/terror"
SERVER = ROOT / "game/server/terror"

client = server = (ROOT / "game/shared/terror/Abilities/Vomit.cpp").read_text(encoding="utf-8", errors="replace")
player = (CLIENT / "ClientTerrorPlayer.cpp").read_text(encoding="utf-8", errors="replace")
server_player = (SERVER / "TerrorPlayer.cpp").read_text(encoding="utf-8", errors="replace")

assert "IMPLEMENT_NETWORKCLASS_ALIASED( Vomit, DT_AbilityVomit )" in client
assert re.findall(r"RECVINFO\( (\w+) \)", client) == re.findall(r"SENDINFO\( (\w+) \)", server)
for source in (client, server, player):
    assert '"startvomit"' not in source and '"stopvomit"' not in source

transmit = server_player.split("void CTerrorPlayer::SetTransmit(", 1)[1].split("int CTerrorPlayer::ShouldTransmit(", 1)[0]
assert transmit.index("BaseClass::SetTransmit") < transmit.index("ability->SetTransmit")
assert "GetZombieClass() == ZOMBIE_CLASS_BOOMER && !IsLeaker()" in transmit

selection = client.split("C_Vomit::SelectEmitter(", 1)[1].split("void C_Vomit::RemoveSpray(", 1)[0]
assert "!viewer->ShouldDrawLocalPlayer() && !owner->ShouldForceThirdPerson()" in selection
assert "GetObserverMode() == OBS_MODE_IN_EYE" in selection
assert "return model;" in selection and "return owner->LookupAttachment" in selection
think = client.split("void C_Vomit::ClientThink()", 1)[1]
assert "m_isSpraying && gpGlobals->curtime < m_flSprayEndTime" in think
assert "slot != 0 && !splitScreen" in think
assert "if ( active && emitter && !spray.effect )" in think
assert think.count('Create( "boomer_vomit"') == 1
assert think.index("spray.emitter.Get() != emitter") < think.index('Create( "boomer_vomit"')
assert "SetDrawOnlyForSplitScreenUser( slot )" in think
assert "SHOULDTRANSMIT_END" in client and "RemoveSprays();" in client

stun = server.split("void CVomit::OnStunned", 1)[1].split("void CVomit::StopSpraying", 1)[0]
assert stun.index("InterruptSpray();") < stun.index("BaseClass::OnStunned")
assert "drop->GetOwnerEntity() == owner" in stun
assert "FL_EDICT_DONTSEND" in server

print("PASS: replicated spray, per-view emitter selection, cleanup and cancellation ownership. Static checks only.")
