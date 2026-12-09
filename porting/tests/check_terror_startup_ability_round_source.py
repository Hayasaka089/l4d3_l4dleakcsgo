"""Regression checks for the startup stack overflow and ability/HUD ownership fixes."""
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]


def read(path):
    return (ROOT / path).read_text(encoding='latin1')


rules = read('game/shared/cstrike15/cs_gamerules.cpp')
guard = '#if defined( CLIENT_DLL ) && !defined( TERROR )'
competitive = rules.split('void EnforceCompetitiveCVar(', 1)[0]
assert competitive.rsplit(guard, 1)[1].count('#endif') == 0
convar = rules.split('static ConVar sv_competitive_minspec(', 1)[1].split(');', 1)[0]
assert '#ifdef TERROR\n                                     "0",' in convar
assert guard in convar and ',sv_competitive_minspec_changed_f' in convar
assert rules.split('static ConVar sv_competitive_minspec(', 1)[1].split(');', 1)[1].lstrip().startswith(guard)

smoker = read('game/shared/terror/Abilities/Tongue.cpp')
assert 'return m_tongueState != TONGUE_IDLE ? 0.0f : -1.0f;' in smoker
movement = read('game/shared/terror/terrorgamemovement.cpp').split('void CTerrorGameMovement::ApplyMovementFatigue()', 1)[1].split('\n}', 1)[0]
assert 'ability->GetSpeedOverride() >= 0.0f' in movement
assert 'm_flTongueRecoveryEndTime' in movement

hud = read('game/client/terror/hud/ScavengeTimerHud.cpp')
assert 'm_bRoundEnded = true;' in hud.split('FStrEq( name, "round_end" )', 1)[1].split('}', 1)[0]
assert 'FStrEq( name, "begin_scavenge_overtime" ) && !m_bRoundEnded' in hud
assert 'const bool running = !m_bRoundEnded &&' in hud
assert 'if ( running && !m_bTimerWarning' in hud

ability = read('game/shared/terror/Abilities/BaseAbility.cpp')
assert 'SendPropString( SENDINFO( m_szHudIcon ) )' in ability
assert 'RecvPropString( RECVINFO( m_szHudIcon ) )' in ability
assert 'pAbility->GetHudIcon()' in ability.split('CBaseAbility *CBaseAbility::CreateForPlayer(', 1)[1]
timer = read('game/client/terror/hud/abilitytimerhud.cpp')
assert 'GetTerrorHudAbility( player )' in timer
assert 'ability->GetHudIcon()' in timer
assert 'ability->GetTimerBaseTexture()' in timer
assert 'ability->GetTimerProgressTexture()' in timer
assert 'm_progress->SetFgImage( progressTexture )' in timer
assert 'ability->GetCooldown( start, end )' in timer
assert 'switch ( zombieClass )' not in timer
leaker = read('game/shared/terror/Abilities/SelfDestruct.cpp')
boomer = read('game/server/terror/Abilities/Boomer/Vomit.h')
assert '"HUD/PZ_charge_boomer_fill"' in leaker
assert '"HUD/PZ_charge_boomer"' in boomer
print('PASS: Terror startup, tongue speed, ability-owned HUD icon and Scavenge timer contracts.')
