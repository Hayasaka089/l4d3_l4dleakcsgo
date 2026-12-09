"""Read-only comparison of Witch music and stop semantics with L4D2 exports."""
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
EXPORTS = Path('C:/ReverseEngineering/L4D2')
server_native = (EXPORTS / 'Server/Exports/server.so_ALL_decompiled.cpp').read_text()
client_native = (EXPORTS / 'Client/Exports/client.so_ALL_decompiled.cpp').read_text()
server = (ROOT / 'game/server/terror/Music.cpp').read_text()
client = (ROOT / 'game/client/terror/c_music.cpp').read_text()
body = (ROOT / 'game/shared/terror/ZombieBot/Infected/ZombieBotBody.cpp').read_text()
body_header = (ROOT / 'game/shared/terror/ZombieBot/Infected/ZombieBotBody.h').read_text()

def function(text, marker):
    a = text.index(marker)
    b = text.find('//===== ', a + len(marker))
    return text[a:b if b >= 0 else len(text)]

# The original scan separates presence (0x185), intense (0x186), fire (0x187).
a = server_native.index('FUN_008f0870(param_1,"Event.WitchRage",0x3f800000,0)')
scan = server_native[a:a + 4500]
for event, fade in [('WitchRageBride', '0x3f800000'),
                    ('WitchBurning', '0x40000000'), ('WitchAttack', '0x40000000')]:
    assert f'FUN_008f0870(param_1,"Event.{event}",{fade},0)' in scan
assert 'Event.WitchDead' not in scan
assert 'virtual bool IsArousal( ArousalType arousal ) const OVERRIDE;' in body_header
query = body[body.index('bool ZombieBotBody::IsArousal'):body.index('float ZombieBotBody::GetHullWidth')]
assert 'return GetArousal() == arousal;' in query and 'return true' not in query
update = server[server.index('void CBaseMusic::UpdateGameMusic'):server.index('void CBaseMusic::CheckWitchState')]
assert 'PlayEvent( "Event.WitchDead" )' not in update
for event, fade in [('WitchRage', '1.0f'), ('WitchRageBride', '1.0f'),
                    ('WitchAttack', '2.0f'), ('WitchBurning', '2.0f')]:
    assert f'StopPlaying( "Event.{event}", {fade}, false )' in update
scan_source = server[server.index('void CBaseMusic::CheckWitchState'):server.index('void CBaseMusic::CheckPZAttackState')]
assert scan_source.index('hasLivingWitch = true') < scan_source.index('NavAreaBuildPath')
assert 'body->IsArousal( IBody::INTENSE )' in scan_source
assert 'area->GetParent()' in scan_source
assert 'MUSIC_CMD_SET_VOLUME' in scan_source

# Native Start gives non-looping clips their complete wave duration. Stop
# chooses this clip's fade (0x13c), preserves PLAY_TO_END for negative/default
# requests, bypasses fades when forced, and caps to remaining non-loop duration.
start = function(client_native, '//===== FUN_007eb380')
stop = function(client_native, '//===== FUN_007eb450')
assert '*(float *)(param_1 + 0x124) + *(float *)(param_1 + 300)' in start
assert 'param_1 + 0x13c' in stop and 'param_1 + 0x138' in stop
assert "(param_2 < 0.0)" in stop and '(param_3 ^ 1)' in stop
assert 'if (fVar6 <= fVar1)' in stop
assert 'ResolveMusicStopFade' not in client
fade = client[client.index('void C_Music::UpdateFade'):client.index('void C_Music::UpdateAutoQueue')]
assert 'layer.flEndTime - layer.flFadeOut' not in fade
assert 'bForce ? 0.0f' in client
assert '!bForce && flFadeOut < 0.0f' in client
print('Passed original/source Witch presence, arousal, proximity, cue exits and music stop semantics. No compiler/game invoked.')
