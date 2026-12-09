"""Inspect the retail saliva signal and its port; does not validate rendering."""
from pathlib import Path
import struct

ROOT = Path(__file__).resolve().parents[2]
native = Path(r"C:/ReverseEngineering/L4D2/Client/Binary/client.so").read_bytes()


def read(name):
    return (ROOT / name).read_text(encoding="utf-8", errors="replace")


# Retail consumer dispatches the original effect, then clears the signal.
assert native[0x7e869f:0x7e86a2] == bytes.fromhex("c70424")
name = struct.unpack_from("<I", native, 0x7e86a2)[0]
assert native[name:native.index(b"\0", name)] == b"smoker_screen_effect"
assert native[0x7e86ab:0x7e86b5] == bytes.fromhex("c783e427000000000000")

server = read("game/server/terror/TerrorPlayer.cpp")
client = read("game/client/terror/ClientTerrorPlayer.cpp")
hud = read("game/client/terror/hud/splatter.cpp")
assert "SendPropFloat( SENDINFO( m_salivaStart ), 0, SPROP_NOSCALE )" in server
assert "RecvPropFloat( RECVINFO( m_salivaStart ) )" in client
command = server.split('!Q_stricmp( cmd, "saliva" )', 1)[1].split('!Q_stricmp( cmd, "bashed" )', 1)[0]
assert "sv_cheats->GetBool() && IsAlive() && IsSurvivor()" in command
capture = server.split("void CTerrorPlayer::OnGrabbedByTongue", 1)[1].split("void CTerrorPlayer::", 1)[0]
assert "m_salivaStart = MAX( gpGlobals->curtime, 0.001f );" in capture
signal = hud.split("const bool startSaliva", 1)[1].split("if ( UTIL_IsLowViolence() )", 1)[0]
assert "player->m_salivaStart = 0.0f;" in signal
assert "m_tongueScreenEffect->Restart()" not in signal
assert signal.index("delete m_tongueScreenEffect;") < signal.index('CreateParticleCollection( "smoker_screen_effect" )')
assert "m_tongueScreenEffect->Simulate" in signal
assert "m_tongueScreenEffect->Render" in hud
assert "RenderTerrorScreenSplatters( pSetup );" in read("game/client/terror/TerrorClientMode.cpp")
print("PASS: retail saliva name/reset, capture signal, replication and HUD dispatch. Rendering remains unverified; no compilation.")
