"""Mounted pound markers and pair selection regression; no build or launch."""
import json
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
s = (ROOT / 'game/shared/terror/terrorplayeranimstate.cpp').read_bytes().decode('latin1')
charge = (ROOT / 'game/shared/terror/Abilities/Charge.cpp').read_text()
selector = s.split('static Activity SelectChargerPoundVictimActivity(', 1)[1].split('void CTerrorPlayerAnimState::RestartMainSequence()', 1)[0]
# Regression: no incap floor override before the attack direction is known.
assert 'if ( incapacitated )' not in selector.split('switch ( attacker )', 1)[0]
assert 'case ACT_TERROR_CHARGER_POUND_NORTH:\n\t\treturn ACT_TERROR_CHARGER_POUNDED_NORTH;' in selector.replace('\r\n', '\n')
assert 'case ACT_TERROR_CHARGER_POUND_UP:\n\t\treturn ACT_TERROR_CHARGER_POUNDED_UP;' in selector.replace('\r\n', '\n')
assert 'incapacitated ? ACT_TERROR_CHARGER_POUNDED_INCAP : ACT_TERROR_CHARGER_POUNDED_DOWN' in selector
victim = s.split('const Activity poundVictim = SelectChargerPoundVictimActivity(', 1)[1].split('return poundVictim;', 1)[0]
assert 'if ( m_eCurrentMainSequenceActivity != poundVictim )' in victim
assert 'GetCycle()' not in victim and 'IsSequenceFinished()' not in victim
sync = s.split('CTerrorPlayer *charger = GetPairedCharger( player );', 1)[1].split('CTerrorPlayer *rescued', 1)[0]
assert 'pPlayer->SetCycle( clamp( charger->GetCycle(), 0.0f, 0.999f ) )' in sync
assert 'pPlayer->SetPlaybackRate( 0.0f )' in sync
assert 'pPlayer->SetPlaybackRate( 1.0f )' in s.split(sync, 1)[0]

models = json.loads((ROOT / 'porting/logs/special_model_events.json').read_text())
charger = next(m for m in models if m['model'] == 'models/infected/anim_charger.mdl')
pounds = [seq for seq in charger['sequences'] if seq['activity'].startswith('ACT_TERROR_CHARGER_POUND')]
assert len(pounds) >= 6
for seq in pounds:
    impacts = [e for e in seq['events'] if e['name'] == 'AE_CHARGER_POUND_IMPACT']
    assert len(impacts) == 1, seq['label']
    assert .55 < impacts[0]['cycle'] < .61, seq['label']
event = charge.split('void CCharge::OnPoundAnimationEvent(', 1)[1].split('void CCharge::OnPoundImpact(', 1)[0]
assert 'FStrEq( eventName, "AE_CHARGER_POUND_IMPACT" )' in event
assert 'OnPoundImpact();' in event
assert 'owner->EmitSound( "ChargerZombie.VocalizePummel" )' in event
player = (ROOT / 'game/server/terror/TerrorPlayer.cpp').read_bytes().decode('latin1')
assert 'charge->OnPoundAnimationEvent( pszEventName )' in player
impact = charge.split('void CCharge::OnPoundImpact(', 1)[1].split('void CCharge::BeginPummel(', 1)[0]
assert 'AE_CHARGER_POUND_SOUND' in event
assert impact.index('owner->EmitSound( "ChargerZombie.Pummel" )') < impact.index('victim->TakeDamage( info )')
assert 'GetChargerPoundRenderCycle( charger )' in sync
assert 'player->SetCycle( GetChargerPoundRenderCycle( player ) )' in s
assert 'm_flChargerPoundCycleStart = gpGlobals->curtime' in s
assert 'SendPropFloat( SENDINFO( m_flChargerPoundCycleStart )' in player
client = (ROOT / 'game/client/terror/ClientTerrorPlayer.cpp').read_bytes().decode('latin1')
assert 'RecvPropFloat( RECVINFO( m_flChargerPoundCycleStart ) )' in client
print('PASS: direction survives incap, victim has no independent restart clock, attacker phase copy and mounted model impact markers. Runtime pair alignment and transitions are NOT validated by this check.')
