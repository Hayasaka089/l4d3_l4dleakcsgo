"""Original binary contracts and mode HUD wiring; never builds or launches."""
from pathlib import Path
import struct

ROOT = Path(__file__).resolve().parents[2]
BINARY = Path('C:/ReverseEngineering/L4D2/Server/Binary/server.so').read_bytes()


def read(name):
    return (ROOT / name).read_bytes().decode('utf-8').replace('\r\n', '\n')


def native_u32(address):
    # These read-only/text ELF virtual addresses map directly to file offsets.
    return struct.unpack_from('<I', BINARY, address)[0]


# The original infected's secondary INextBot vtable selects the entity-hull
# range query. OnPunch passes z_attack_max_range's parent ConVar value to it.
assert native_u32(0xd1243c + 0x114) == 0x743c70
assert BINARY[0xa1dcf6:0xa1dd02] == bytes.fromhex('8b15dc5c01018db33c1a0000')
assert BINARY[0xa1dd1a:0xa1dd20] == bytes.fromhex('ff9014010000')
assert BINARY[0x3bc595:0x3bc59c] == bytes.fromhex('c70424c05c0101')
# Native strict comparison is range > computed hull distance, not >=.
assert BINARY[0x743ce7:0x743ced] == bytes.fromhex('0f2fc10f97c0')
bot = read('game/server/NextBot/NextBotInterface.cpp')
query = bot.split('bool INextBot::IsRangeLessThan( CBaseEntity *subject', 1)[1].split('\n}', 1)[0]
assert 'bot->CollisionProp()->CalcNearestPoint( subject->WorldSpaceCenter(), &botPos )' in query
assert 'subject->CollisionProp()->CalcDistanceFromPoint( botPos )' in query
assert 'return computedRange < range;' in query
common = read('game/shared/terror/ZombieBot/Infected/Infected.cpp')
hit = common.split('void Infected::HandleMeleeHit( const animevent_t &event )', 1)[1].split('void ', 1)[0]
assert 'IsRangeLessThan( target, z_attack_max_range.GetFloat() )' in hit
assert '( closest - WorldSpaceCenter() ).Length()' not in hit
attack = read('game/shared/terror/ZombieBot/Infected/InfectedAttack.cpp')
assert 'const float distToVictim = me->GetRangeTo( m_victim );' in attack

# Walking and randomized run speeds already match the original; avoid fixing
# reach by tuning speeds. Verify the actual original getters and constructor.
assert native_u32(0xd19a08 + 80 * 4) == 0x52e440
assert native_u32(0x52e443) == 0xc09df8
assert struct.unpack_from('<f', BINARY, 0xc09df8)[0] == 75.0
assert BINARY[0xa42d04:0xa42d13] == bytes.fromhex('c7442404cdcc8c3fc704246666663f')

# Both mode clocks now participate in the engine's HUD dispatcher even while
# their panels are inactive. Map-authored progress remains available in coop.
assert 'pElement->Think();' in read('game/client/hud_redraw.cpp')
for name in ('ScavengeTimer', 'ScavengeProgress', 'ScriptedMode'):
    assert f'void CHud{name}::Think()' in read(f'game/client/terror/hud/{name}Hud.cpp')
    assert 'virtual void Think() override;' in read(f'game/client/terror/hud/{name}Hud.h')
progress = read('game/client/terror/hud/ScavengeProgressHud.cpp')
assert 'return IsScavengeProgressDisplayActive() && CHudElement::ShouldDraw();' in progress
assert 'void SetActive(' not in read('game/client/terror/hud/ScavengeProgressHud.h')
scavenge_timer = read('game/client/terror/hud/ScavengeTimerHud.cpp')
assert 'ListenForGameEvent( "scriptedmode_reloadhud" );' in scavenge_timer
assert '(int)floorf( remaining )' in scavenge_timer
survival_timer = read('game/client/terror/hud/SurvivalTimerHud.cpp')
setup, running = survival_timer.split('Goal next = ', 1)[1].split('const Goal goals[] = {', 1)
assert '#L4D_SurvivalTimer_TeamBest' in setup and '#L4D_SurvivalTimer_YourBest' in setup
assert 'GetSurvivalMedalTime( SURVIVAL_MEDAL_BRONZE )' in running
assert 'elapsed >= m_flTargetTime' in running
assert 'IsScavengeMode()' not in progress

# Fullscreen results must be an owned viewport panel with reliable server
# delivery, hidden on restart and sent to late joiners after the half ends.
viewport = read('game/client/terror/TerrorViewport.cpp')
assert 'return new CFullscreenScavengeModeScoreboard( this );' in viewport
assert '"PANEL_FULLSCREEN_SCAVENGE_SCORES"' in viewport
server = read('game/server/terror/Director/DirectorScavengeMode.cpp')
end = server.split('void CDirectorScavengeMode::OnRoundEnd()', 1)[1].split('void ', 1)[0]
assert end.index('const float finalTime') < end.index('TerminateRound( restartDelay, restartReason )')
assert 'SetRoundEndTime(' not in end  # TerminateRound must not hit its already-ended guard
assert 'SetScavengeTimeRemaining( finalTime )' in end
assert end.index('TerminateRound( restartDelay, restartReason )') < end.index('ShowRoundScoreboard( true )')
assert 'if ( m_bRoundFinished ) ShowRoundScoreboard( true, player );' in server
assert 'ShowRoundScoreboard( false );' in server
score = read('game/client/terror/TerrorClientScoreBoardDialog.cpp')
assert 'rules->GetScavengeTeamScore( i * 2 + scoreTeam )' in score
assert 'else SetHudText( column, digits, "" )' in score
assert '"resource/UI/FullscreenScavengeModeScoreboard.res"' in score
loader = read('game/client/terror/TerrorControlResource.h')
assert 'panel->FindChildByName( fieldName, false )' in loader
assert 'settings->SetName( child->GetName() )' in loader

print('Passed native common hull reach/speed contracts, Scavenge HUD dispatch, results ownership/delivery, unplayed-score handling and pre-stop clock preservation. Compilation and runtime parity remain unverified.')
