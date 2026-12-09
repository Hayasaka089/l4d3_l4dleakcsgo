"""Original Director intro/release separation and Scavenge setup hooks.

Inspects original binary, decompilation, supplied map I/O and current source.
Does not compile, execute the game or prove runtime parity.
"""
from pathlib import Path
import re
import struct

ROOT = Path(__file__).resolve().parents[2]
native = Path('C:/ReverseEngineering/L4D2/Server/Exports/server.so_ALL_decompiled.cpp').read_text(encoding='utf-8')
binary = Path('C:/ReverseEngineering/L4D2/Server/Binary/server.so').read_bytes()

def original(name):
    start = native.index('//===== FUN_' + name)
    return native[start:native.index('//===== ', start + 15)]

def section(source, start, end):
    return source.split(start, 1)[1].split(end, 1)[0]

def calls(start, end):
    return [address + 5 + struct.unpack_from('<i', binary, address + 1)[0]
            for address in range(start, end - 4) if binary[address] == 0xe8]

# Input entry points are recovered from original datamap inputFunc records.
for record, target in ((0xf4eba0, 0x8654b0), (0xf4ebe0, 0x868a40), (0xf4eb20, 0x874d40)):
    assert struct.unpack_from('<I', binary, record + 0x18)[0] == target
assert 'FUN_008745c0(DAT_01000f08,&local_20)' in original('00884d40')
release_native = original('008745c0')
assert 'FUN_009af990(*(undefined4 *)(*param_2 + iVar1),0)' in release_native
assert 'FUN_00515190' not in release_native
finish_native = original('008789e0')
assert finish_native.index('FUN_00891020') < finish_native.index('FUN_008b3da0')
assert 0x505190 in calls(0x881020, 0x8812d0)  # StopSpecificMainSequence
assert 0x99f990 not in calls(0x881020, 0x8812d0)
# ForEachSurvivor uses connected state, not life/observer state. Original
# ClientDisconnect emits game_playerleave and sets that exact field to2.
assert 'piVar2[0x7db] != 2' in original('008928f0')
disconnect = original('0046e890')
assert 'game_playerleave' in disconnect and 'piVar1[0x7db] = 2' in disconnect
player_header = (ROOT/'game/server/player.h').read_text(encoding='utf-8')
assert 'return m_iConnected != PlayerDisconnected;' in player_header

positions = (ROOT/'game/server/terror/SurvivorCamera.cpp').read_text(encoding='utf-8')
release = section(positions, 'void ReleaseSurvivorIntroPositions()', 'int ForceSurvivorEscapePositions')
assert 'player->IsConnected()' in release
assert 'player->GetTeamNumber() == TEAM_SURVIVOR' in release
assert 'ReleaseSurvivorPosition( player )' in release
for forbidden in ('Disable();', 'SetSurvivorIntroSequence', 'InputReleaseFromSurvivorPosition', 'IsAlive()'):
    assert forbidden not in release
player_release = section(positions, 'void CTerrorPlayer::InputReleaseFromSurvivorPosition', 'void ReleaseSurvivorIntroPositions()')
assert player_release.index('ReleaseSurvivorPosition( this )') < player_release.index('SetSurvivorIntroSequence( -1 )')
force = section(positions, 'void ForceSurvivorIntroPositions()', 'void CTerrorPlayer::InputTeleportToSurvivorPosition')
assert 'IsConnected()' in force and 'IsAlive()' not in force

director = (ROOT/'game/server/terror/Director.cpp').read_text(encoding='utf-8')
finish = section(director, 'void CDirector::OnFinishIntro()', 'float CDirector::GetMobSpawnTimeRemaining')
assert 'ReleaseSurvivorIntroPositions' not in finish and 'Disable()' not in finish
assert 'player->IsConnected()' in finish and 'IsAlive()' not in finish
assert finish.index('SetSurvivorIntroSequence( -1 )') < finish.index('m_pScavengeMode->OnFinishIntro()')
start = section(director, 'void CDirector::OnStartIntro()', 'void CDirector::OnFinishIntro()')
assert 'StartIntroMusic()' not in start
assert 'StartIntroMusic();' in (ROOT/'game/server/terror/Music.cpp').read_text(encoding='utf-8')
inputs = (ROOT/'game/server/terror/Director/info_director.cpp').read_text(encoding='utf-8')
finish_input = section(inputs, 'void CInfoDirector::InputFinishIntro', 'void CInfoDirector::InputBeginScript')
assert 'ReleaseSurvivorIntroPositions' not in finish_input

# Both native Scavenge callbacks tail-call the same unconditional restart.
assert 'FUN_008b3cb0()' in original('008b3da0')
assert binary[0x8a3d98:0x8a3d9d] == bytes.fromhex('e913ffffff')
assert 0x571fd0 in calls(0x8a3cb0, 0x8a3d70)
scavenge = (ROOT/'game/server/terror/Director/DirectorScavengeMode.cpp').read_text(encoding='utf-8')
scav_finish = section(scavenge, 'void CDirectorScavengeMode::OnFinishIntro()', 'void CDirectorScavengeMode::OnSurvivorTeamReady()')
assert 'OnSurvivorTeamReady();' in scav_finish
ready = section(scavenge, 'void CDirectorScavengeMode::OnSurvivorTeamReady()', '\n}')
assert 'm_PrepareTimer.Start( scavenge_round_setup_time.GetFloat() )' in ready
assert 'ShowReadyCountdown( true )' in ready
# Port callback ordering can deliver FinishIntro after round start; keep
# native timer restart for preparation but do not reopen a running half.
assert 'if ( m_bRoundActive || m_bRoundFinished )' in ready
assert ready.index('m_PrepareTimer.Invalidate()') < ready.index('m_PrepareTimer.Start(')
assert 'MAX(' not in ready

# Real c1m1 authors camera movement at0s and separate release/finish at1s.
maps = Path('C:/Users/GUSTAVO POLONIO/Downloads/left_4_dead_2__decompiled_maps-master/left_4_dead_2__decompiled_maps-master')
vmf = (maps/'c1m1_hotel_d.vmf').read_text(encoding='utf-8')
timing = {command: re.search(r'"director\x1b' + command + r'\x1b\x1b([^\x1b]+)\x1b', vmf).group(1)
          for command in ('ReleaseSurvivorPositions', 'FinishIntro')}
assert timing == {'ReleaseSurvivorPositions': '1', 'FinishIntro': '1'}
assert 'camera_intro_survivor_01\x1bStartMovement\x1b\x1b0\x1b' in vmf
print('Passed native/source independent release, animation stop, camera control, connected roster, Scavenge timer restart and supplied c1m1 timing checks. No compiler/game invoked.')
