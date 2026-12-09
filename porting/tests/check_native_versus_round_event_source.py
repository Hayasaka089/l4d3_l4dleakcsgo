"""Read native Versus round-end instructions and verify the port's event route.
Never invokes a compiler, game or script VM.
"""
from pathlib import Path
import re
import struct
ROOT = Path(__file__).resolve().parents[2]
binary = Path("C:/ReverseEngineering/L4D2/Server/Binary/server.so").read_bytes()
def read(file):
    return (ROOT / file).read_bytes().decode("latin1").replace("\r\n", "\n")
# DirectorVersusMode completion calls scenario-exit with reason5.
assert binary[0x8b4914:0x8b491c] == bytes.fromhex("c744240405000000")
assert binary[0x8b491f] == 0xe8
assert 0x8b4924 + struct.unpack_from("<i",binary,0x8b4920)[0] == 0x874440
# Original force-start ctor: min10 enabled, max10000 disabled, default90.
# The boolean max flag is 0; retaining a fabricated upper clamp is not parity.
assert binary[0x3aac11:0x3aac19] == bytes.fromhex("c744241401000000")
assert binary[0x3aac01:0x3aac09] == bytes.fromhex("c744241c00000000")
assert struct.unpack_from("<I",binary,0x3aac2d)[0] == 0xc45d4d
assert binary[0xc45d4d:0xc45d50] == b"90\0"
assert struct.unpack_from("<f",binary,0x3aac0d)[0] == 10.0
mode = read("game/server/terror/Director/DirectorVersusMode.cpp")
convar = mode.split("static ConVar versus_force_start_time",1)[1].split(");",1)[0]
assert '"90", FCVAR_NONE' in convar
assert "true, 10.0f, false, 10000.0f" in convar
complete = mode.split("void CDirectorVersusMode::OnRoundComplete",1)[1].split("void CDirectorVersusMode::ShowRoundScoreboard",1)[0]
assert "RESTART_VERSUS_SOMETHING1" in complete
assert complete.index("FinalizeVersusScore") < complete.index("UpdateChapterScores") < complete.index("TerminateRound")
assert "RESTART_VERSUS_SOMETHING1 = 5" in read("game/shared/terror/TerrorSharedDefs.h")
rules = read("game/shared/terror/TerrorGameRules.cpp")
terminate = rules.split("void CTerrorGameRules::TerminateRound",1)[1].split("void CTerrorGameRules::RestartRound",1)[0]
assert 'event->SetInt( "reason", reason )' in terminate
# Existing holster/deploy path remains after bypassing the CS switch wrapper.
player = read("game/server/terror/TerrorPlayer.cpp")
switch = player.split("bool CTerrorPlayer::Weapon_Switch",1)[1].split("void CTerrorPlayer::OnSwitchWeapons",1)[0]
assert "Weapon_CanSwitchTo( pWeapon )" in switch
assert "IsHangingFromLedge()" in switch and "IsDominatedBySpecialInfected()" in switch
assert "CBasePlayer::Weapon_Switch( pWeapon, viewmodelindex )" in switch
assert "BaseClass::Weapon_Switch" not in switch
assert "previous->IsDroppedWhenHolstered()" in switch and "Weapon_Drop( previous )" in switch
base = read("game/shared/baseplayer_shared.cpp").split("bool CBasePlayer::Weapon_Switch",1)[1].split("void CBasePlayer::SelectLastItem",1)[0]
assert "OnSwitchWeapons( pWeapon )" in base and "pViewModel->RemoveEffects( EF_NODRAW )" in base
print("PASS: original reason5 instruction/call target, Director event propagation, original force-start min/default with disabled max, and Terror switch retains holster/deploy/transport policy while bypassing CS wrapper. Runtime unverified.")
