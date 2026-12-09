"""Source contracts for mutation options, explicit panic queues and escape ownership.

This test does not establish C++ compilation, real VM execution or gameplay parity.
"""
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]


def read(path):
    return (ROOT / path).read_text(encoding="latin1")


def body(text, signature):
    start = text.index(signature)
    start = text.index("{", start)
    depth = 1
    end = start + 1
    while depth:
        depth += (text[end] == "{") - (text[end] == "}")
        end += 1
    return text[start:end]


director = read("game/server/terror/Director.cpp")
challenge = read("game/server/terror/Director/DirectorChallengeMode.cpp")
zombies = read("game/server/terror/ZombieManager.cpp")
events = read("game/server/terror/Director/DirectorScriptedEventManager.cpp")
finale = read("game/server/terror/Director/FinaleTrigger.cpp")
positions = read("game/server/terror/SurvivorCamera.cpp")
rules = read("game/shared/terror/TerrorGameRules.cpp")
player = read("game/server/terror/TerrorPlayer.cpp")
think = read("game/server/terror/terrorplayerthinks.cpp")

common = body(director, "int CDirector::GetCommonInfectedLimit(")
assert common.index('"BileMobSize"') < common.index('"cm_CommonLimit"') < common.index('"CommonLimit"')
assert "challenge >= 0" in common
assert '"cm_TankLimit"' in body(director, "int CDirector::GetTankLimit(")
assert '"cm_WanderingZombieDensityModifier"' in body(director, "float CDirector::GetWanderingZombieDensityModifier(")
assert '"cm_NoSurvivorBots"' in challenge and '"cm_ShouldHurry"' in challenge
assert "m_pChallengeMode->NoSurvivorBots()" in body(director, "void CDirector::PopulateSurvivorBots(")
assert "m_pChallengeMode->NoSurvivorBots()" in body(director, "void CDirector::OnPlayerDisconnected(")

queue = body(zombies, "void ZombieManager::SpawnMob(")
assert "!explicitMegaMob" in queue
assert queue.index("!explicitMegaMob") < queue.index("m_bMegaMobPending = true")
assert "SpawnMob( megaSize, true )" in body(zombies, "void ZombieManager::UpdateMegaMob(")
reset = body(zombies, "void ZombieManager::SetPendingMobCount(")
assert "m_bMegaMobPending = false" in reset and "m_bITMobPending = false" in reset
update = body(director, "void CDirector::Update( void )")
assert update.index("m_pScriptedEventManager->Update()") < update.index("IsFinaleEscapeCommitted()") < update.index("TheZombieManager->StartFrame()")
assert "IsFinaleEscapeCommitted()" in body(events, "void CDirectorScriptedEventManager::StartPanicEvent(")

# Readiness and actual departure remain different boundaries.
ready = body(finale, "void CFinaleTrigger::InputFinaleEscapeVehicleReadyForSurvivors(")
assert "SetFinaleEscapeCommitted" not in ready
departure = body(positions, "int ForceSurvivorEscapePositions(")
assert departure.index("survivors.Count() > 0") < departure.index("SetFinaleEscapeCommitted( true )") < departure.index("PlacePlayer(")
assert "SetFinaleEscapeCommitted( true )" in body(finale, "void CFinaleTrigger::InputFinaleEscapeFinished(")
assert "RecvPropBool( RECVINFO( m_bFinaleEscapeCommitted ) )" in rules
assert "SendPropBool( SENDINFO( m_bFinaleEscapeCommitted ) )" in rules
assert rules.count("m_bFinaleEscapeCommitted = false;") >= 3
for signature in ("CTerrorPlayer::OnTakeDamage(", "CTerrorPlayer::OnTakeDamage_Alive(", "CTerrorPlayer::IsInvulnerable(", "CTerrorPlayer::CanBecomeGhost(", "CTerrorPlayer::MaterializeFromGhost("):
    assert "IsFinaleEscapeCommitted()" in body(player, signature), signature
assert "!escaped && IsZombie()" in think and "m_flBecomeGhostAt = -1.0f" in think
assert "SetAbsVelocity( vec3_origin )" in think
assert "IsFinaleEscapeCommitted()" in body(director, "void CDirector::UpdateTankOffer(")

for file in ("game/client/terror/hud/ghostpanel.cpp", "game/client/terror/TerrorSpectatorGUI.cpp", "game/server/terror/vocalizer.cpp", "game/shared/terror/ZombieBot/Infected/Infected.cpp", "game/server/terror/Music.cpp", "game/client/terror/c_sound_mix_layer.cpp"):
    assert "IsFinaleEscapeCommitted()" in read(file), file

audit = body(read("game/shared/vscript_shared.cpp"), "static void AuditTerrorScripts(")
assert "FindFirstEx" in audit and "VScriptCompileScript" in audit and "ReleaseScript" in audit and "FindClose" in audit
assert "ExecuteFunction" not in audit and "VScriptRunScript" not in audit
movement = read("game/shared/terror/terrorgamemovement.cpp")
parts = movement.split("void CTerrorGameMovement::PlayerMove( void )")
assert len(parts) == 3
for part in parts[1:]:
    assert "IsFinaleEscapeCommitted()" in part[:1000] and "m_vecVelocity.Init()" in part[:1000]
for signature in ("CTerrorPlayer::OnIncapacitatedAsSurvivor(", "CTerrorPlayer::CommitSuicide(", "CTerrorPlayer::UpdateSurvivorRespiration("):
    assert "IsFinaleEscapeCommitted()" in body(player, signature), signature
chainsaw = read("game/shared/terror/weapons/chainsaw.cpp")
assert '"cm_InfiniteFuel"' in chainsaw and "if ( !m_bInfiniteFuel )" in chainsaw
for prop in ("RecvPropBool", "SendPropBool"):
    assert prop in chainsaw and "m_bInfiniteFuel" in chainsaw
infected = read("game/shared/terror/ZombieBot/Infected/Infected.cpp")
assert '"cm_HeadshotOnly"' in infected and "0x20200002" in infected and "0x41000040" in infected
assert "RejectHeadshotOnlyDamage" in body(infected, "int Infected::OnTakeDamage(")
emitter = read("game/shared/SoundEmitterSystem.cpp")
assert emitter.count("SuppressTerrorEscapeEmission(") == 3
assert "IsFinaleEscapeCommitted()" in body(emitter, "static bool SuppressTerrorEscapeEmission(")
print("PASS: mutation options, panic queue provenance, escape ownership, HUD/audio gates and compile-only VM audit (source only).")
