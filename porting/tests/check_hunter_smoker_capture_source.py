"""Inspect launch/capture ownership without building or running the game."""
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]


def read(path):
    return (ROOT / path).read_text(encoding="utf-8", errors="replace")


def section(text, start, end):
    return text.split(start, 1)[1].split(end, 1)[0]


server = read("game/server/terror/TerrorPlayer.cpp")
client = read("game/client/terror/ClientTerrorPlayer.cpp")
lunge = read("game/shared/terror/Abilities/Lunge.cpp")
anim = read("game/shared/terror/terrorplayeranimstate.cpp")
tongue = read("game/shared/terror/Abilities/Tongue.cpp")
bot = read("game/server/terror/InfectedBot/behavior/smoker_tongue_victim.cpp")

camera = section(client, "float C_ClientTerrorPlayer::GetSpecialInfectedExternalViewDistance()", "bool C_ClientTerrorPlayer::ShouldForceThirdPerson()")
lunge_view = lunge
leap_view = read("game/shared/terror/Abilities/Leap.cpp")
charge_view = read("game/shared/terror/Abilities/Charge.cpp")
tongue_view = tongue
for getter in ("GetLungeViewDistance", "GetLeapViewDistance", "GetChargeViewDistance", "GetTongueViewDistance"):
    assert getter + "()" in camera
assert "m_pounceVictim.Get() ? 86.0f : 0.0f" in lunge_view
assert "m_jockeyVictim.Get() ? 86.0f : 0.0f" in leap_view
assert "if ( m_bIsCharging || m_carryVictim.Get() )\n\t\treturn 240.0f;" in charge_view
smoker_camera = tongue_view.split("float C_ClientTerrorPlayer::GetTongueViewDistance() const", 1)[1]
assert "tongue ? tongue->GetVictim() : m_hTongueVictim.Get()" in smoker_camera
assert "IMPLEMENT_NETWORKCLASS_ALIASED( Tongue, DT_AbilityTongue )" in tongue
assert "m_tongueState != TONGUE_IDLE && m_tongueState != TONGUE_RELEASING" in tongue_view
assert "tongue->GetAbilityOwner() == this" in tongue_view
assert "victim && ( victim->m_bTongueChoking ||" in smoker_camera
assert "victim->m_flTonguePullStartTime + tongue_start_pull_delay.GetFloat()" in smoker_camera
assert "gpGlobals->curtime < m_flTongueRecoveryEndTime && gpGlobals->curtime < m_TimeForceExternalView" in smoker_camera
move = read("game/shared/terror/terrorgamemovement.cpp")
jockey = read("game/shared/terror/Abilities/Leap.cpp")
base_move = read("game/shared/gamemovement.cpp")
assert "IMPLEMENT_NETWORKCLASS_ALIASED( Lunge, DT_Lunge )" in lunge
assert "lunge->GetAbilityOwner() == this" in lunge_view
assert "IMPLEMENT_NETWORKCLASS_ALIASED( Leap, DT_Leap )" in jockey
assert "leap->GetAbilityOwner() == this && leap->IsLeaping()" in leap_view
recovery = section(lunge, "void CLunge::SetLungeRecovery", "void CLunge::OnOwnerLeaveActiveState")
assert "MAX( readyAt, m_flCrouchStartTime + z_pounce_crouch_delay.GetFloat() )" in recovery
ending = section(server, "void CTerrorPlayer::OnLungeEnd()", "void CTerrorPlayer::UpdatePounce()")
assert '"HunterZombie.Pounce.Cancel"' in ending and '"HunterZombie.Pounce.Miss"' in ending
jump_button = section(move, "bool CTerrorGameMovement::CheckJumpButton", "void CTerrorGameMovement::OnJump")
assert jump_button.index("if ( CheckLungeButton() )") < jump_button.rindex("return CheckTerrorJumpButton();")
lunge_button = section(move, "bool CTerrorGameMovement::CheckLungeButton()", "// GROUND / POSITION")
assert lunge_button.index("m_bCheckedLungeButton = true") < lunge_button.index("ability->OnButtonPressed()")
assert lunge_button.index("lunge->BeginLunge( velocity )") < lunge_button.index("DoJump( velocity )")
item_frame = section(read("game/shared/terror/SharedTerrorPlayer.cpp"), "void CTerrorPlayer::ItemPostFrame()", "bool CTerrorPlayer::IsWeaponBlockedByLadder()")
assert "GetZombieClass() != ZOMBIE_CLASS_HUNTER &&" in item_frame and "GetZombieClass() != ZOMBIE_CLASS_JOCKEY" in item_frame
leap_queue = section(jockey, "void CLeap::ActivateAbility()", "float CLeap::GetLeapUp()")
leap_begin = section(jockey, "void CLeap::BeginLeap()", "bool CLeap::TryToRide")
assert "SetLeapRecovery" not in leap_queue and "SetLeapRecovery" in leap_begin
assert "TryToRide( ToTerrorPlayer( other ), &position )" in jockey
assert "if ( player->GetMoveType() == MOVETYPE_NONE )\n\t\t\t\treturn blocked;" in base_move
assert "terrorPlayer->GetZombieClass() == ZOMBIE_CLASS_HUNTER && terrorPlayer->IsLunging()" in base_move
assert "pVictim->m_flTonguePullGroundZ = GetTonguePullDestinationGround().z;" in tongue
assert "tongue->GetTongueVictim() != m_pTerrorPlayer" in move
params = section(move, "void CTerrorGameMovement::CheckParameters( void )", "const Vector &CTerrorGameMovement::GetPlayerViewOffset")
assert params.index("mv->m_flClientMaxSpeed = mv->m_flMaxSpeed") < params.index("CGameMovement::CheckParameters()")

assert "SendPropInt( SENDINFO( m_nHunterLungeSequence ) )" in server
assert "RecvPropInt( RECVINFO( m_nHunterLungeSequence ) )" in client
assert "DEFINE_FIELD( m_nHunterLungeSequence, FIELD_INTEGER )" in server
assert server.count("m_nHunterLungeSequence = -1;") == 2
assert "pOwner->m_nHunterLungeSequence = sequence;" in lunge
assert "pOwner->m_nHunterLungeSequence = -1;" in lunge

launch = section(move, "void CTerrorGameMovement::DoJump", "void CTerrorGameMovement::")
assert "PerformTerrorJump( &vecVelocity, pLunge ? pLunge->GetLungeUp() : pLeap->GetLeapUp() )" in launch
shared_jump = section(move, "void CTerrorGameMovement::PerformTerrorJump", "// Retail CGameMovement::CheckForDuckJump")
assert "mv->m_vecVelocity = *launchVelocity;" in shared_jump and "mv->m_vecVelocity.z += launchUp;" in shared_jump
queue = section(lunge, "void CLunge::ActivateAbility", "bool CLunge::HandleCustomCollision")
assert "SetLungeRecovery" not in queue and '"ability_use"' not in queue
lunge_update = lunge.split("void CLunge::UpdateAbility()", 1)[1]
assert "HasAttackContact( pOwner, pVictim, 0.0f )" in lunge_update
assert "OnLanded(" not in move and "CTerrorPlayer::OnLanded(" not in server
pin = section(server, "void CTerrorPlayer::OnPouncedOnSurvivor", "void CTerrorPlayer::OnLeptOnSurvivor")
assert pin.index("m_hPounceVictim.Get() != pVictim") < pin.index("z_pounce_stumble_radius.GetFloat()")
assert "nearby != pVictim" in pin and "nearby->OnShovedByPounceLanding( this );" in pin
assert server.count("->OnShovedByPounceLanding( this );") == 1
contact = section(lunge, "bool CLunge::HandleCustomCollision", "void CLunge::OnTouch")
assert contact.index("if ( move && contacted )") < contact.index("move->SetAbsOrigin")
cancel = section(server, "void CTerrorPlayer::OnLungeEnd", "void CTerrorPlayer::UpdatePounce")
assert "target->m_queuedPounceHunter = NULL;" in cancel
assert "target->m_queuedPounceTime = 0.0f;" in cancel
confirm = section(server, "void CTerrorPlayer::UpdatePounce()", "CTerrorPlayer *pVictim = m_hPounceVictim.Get()")
assert "hunter->IsLunging()" in confirm and "!hunter->IsStunned()" in confirm
assert confirm.count("hunter->IsLunging()") == 2

flight_pose = section(anim, "static int GetHunterFlightSequence", "Activity CTerrorPlayerAnimState::CalcMainActivity")
assert "ACT_TERROR_HUNTER_POUNCE_IDLE" in flight_pose
assert "ACT_TERROR_HUNTER_LUNGE_IDLE" in flight_pose
assert "player->IsSequenceFinished()" in flight_pose
main = section(anim, "Activity CTerrorPlayerAnimState::CalcMainActivity()", "bool CTerrorPlayerAnimState::HandleJumping")
assert main.index("HandleActivity_SpecialInfectedAttacker") < main.index("GetHunterFlightSequence")
assert main.index("GetHunterFlightSequence") < main.index("Jumping / airborne")
compute = section(anim, "void CTerrorPlayerAnimState::ComputeSequences", "void CTerrorPlayerAnimState::PlayFlinchGesture")
assert "desired != m_eSpecificMainActivity" in compute
assert "sequence = hunterLaunch;" in compute
assert "ResetGestureSlot( GESTURE_SLOT_JUMP )" in compute
jump = section(anim, "case PLAYERANIMEVENT_JUMP:", "case PLAYERANIMEVENT_DIE:")
assert jump.index("GetHunterFlightSequence") < jump.index("RestartMainSequence")
whitelist = section(anim, "static bool IsSpecialInfectedVictimizerActivity", "bool CTerrorPlayerAnimState::IsPersistentSpecificActivity")
for activity in ("ACT_JOCKEY_POUNCE", "ACT_TERROR_SPITTER_SPIT", "ACT_TERROR_CHARGER_CHARGE",
                 "ACT_TERROR_SMOKER_SENDING_OUT_TONGUE"):
    assert activity in whitelist

activate = section(tongue, "void CTongue::ActivateAbility", "void CTongue::ReleaseVictim")
flight = section(tongue, "void CTongue::UpdateFlight", "void CTongue::UpdateAbility")
attach = section(tongue, "void CTongue::AttachVictim", "void CTongue::UpdateFlight")
release = section(tongue, "void CTongue::ReleaseVictim", "void CTongue::OnOwnerTakeDamage")
assert "FindTongueContactPoint" in activate and "FindTongueContactPoint" in flight
assert "point.x = player->GetAbsOrigin().x;" in tongue
assert "Vector aim = victim->EyePosition();" in bot
assert "speed, now - lastUpdate" in flight
assert "destination = source + extension * m_flTongueRange;" in flight
assert "target && visible && withinRange" in flight
assert flight.index("InterceptsTongue") < flight.index("if ( trace.DidHit() )")
assert flight.index("if ( trace.DidHit() )") < flight.index("AttachVictim( owner, target )")
assert attach.index("pOwner->m_hTongueVictim = pVictim;") < attach.index("pVictim->OnGrabbedByTongue")
assert release.index("m_iTongueState = TONGUE_RELEASING") < release.index("pVictim->OnReleasedByTongue")
assert "m_hTongueVictim = NULL;" in release and "pOwner->m_hTongueVictim = NULL;" in release
assert "ownsVictim && gpGlobals->curtime >= m_flTongueHitTime + tongue_start_pull_delay.GetFloat()" in release

# Numerical bounds of the actual scalar flight step, not a collision/runtime test.
assert "return tip + direction * MIN( distance, MAX( 0.0f, speed ) * MAX( 0.0f, dt ) );" in tongue
for hz in (30, 60, 64, 100, 128):
    for distance in (0, 1, 4.9, 75, 750):
        for elapsed in (0, 1 / hz, .15):
            step = min(distance, max(0, 1000) * max(0, elapsed))
            assert 0 <= step <= distance

print("Passed launch-to-pin, ability/jump arbitration, capture/release ownership and flight-step inspection. No build or runtime validation.")
