"""Compare Director output source with inspected original ELF contracts.

No C++ compilation or runtime claim. Music side effects are still pending.
"""
from pathlib import Path
import re
import struct
import sys

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / 'porting/tools'))
from audit_l4d2_native_outputs import RETAIL, inventory

binary = RETAIL.read_bytes()
records = {row['name']: row for row in inventory()['outputs']
           if row['datamap_owners'] == ['CInfoDirector']}
folder = ROOT / 'game/server/terror/Director'
source = (folder / 'info_director.cpp').read_text()
header = (folder / 'info_director.h').read_text()
for name, record, address, reason in (
        ('PanicEvent', 0xf4e9e0, 0x865330, 'NORMAL'),
        ('ForcePanicEvent', 0xf4ea60, 0x865370, 'MAP')):
    assert struct.unpack_from('<I', binary, record + 24)[0] == address
    assert binary[address + 0x2a:address + 0x32] == bytes((
        0xc7, 0x44, 0x24, 8, 0 if reason == 'NORMAL' else 2, 0, 0, 0))
    call = address + 0x35
    assert binary[call] == 0xe8
    assert call + 5 + struct.unpack_from('<i', binary, call + 1)[0] == 0x8652d0
    handler = source.split('void CInfoDirector::Input' + name + '(', 1)[1].split('}', 1)[0]
    assert ('OnMapInvokedPanicEvent( ToTerrorPlayer( inputData.pActivator ), '
            'PANIC_EVENT_REASON_' + reason + ' )') in handler
notifications = ('GameplayStart', 'PanicEventFinished', 'CustomPanicStageFinished',
                 'TeamScored', 'ScavengeRoundStart', 'ScavengeOvertimeStart',
                 'ScavengeOvertimeCancel', 'ScavengeTimerExpired')
for call, target in ((0x8a8642, 0x8653b0), (0x8653cd, 0x66c200), (0x865416, 0x62df10)):
    assert binary[call] == 0xe8
    assert call + 5 + struct.unpack_from('<i', binary, call + 1)[0] == target
assert binary[0x8653be:0x8653c6] == bytes.fromhex('c744240400000000')
assert binary[0x8653fe:0x865403] == bytes.fromhex('0570040000')
director = (folder.parent / 'Director.cpp').read_bytes().decode('latin1')
for call, target in ((0x865577, 0x4f8460), (0x86557f, 0x8654d0),
                     (0x8654ed, 0x66c200), (0x865536, 0x62df10),
                     (0x4f84eb, 0x4f39d0)):
    assert binary[call] == 0xe8
    assert call + 5 + struct.unpack_from('<i', binary, call + 1)[0] == target
# Retail has separate survivor/infected branches and reverses the mapping on flip.
assert binary[0x4f39e6:0x4f39f0] == bytes.fromhex('83fb02742583fb037410')
assert binary[0x4f3a08:0x4f3a0d] == bytes.fromhex('f7d083c002')
assert binary[0x4f3a18:0x4f3a1b] == bytes.fromhex('83c002')
score = director.split('void CDirector::IncrementTeamScore(', 1)[1].split('void CDirector::OnGameplayStart(', 1)[0]
assert '( team == TEAM_ZOMBIE ? 1 : 0 ) ^' in score
assert '( rules->AreTeamsFlipped() ? 1 : 0 )' in score
assert score.index('rules->IncrementScavengeTeamScore( index )') < score.index('info->NotifyTeamScored( team )')
for call, target in ((0x863f4d, 0x863e70), (0x863f69, 0x66c200), (0x863fb2, 0x62df10),
                     (0x863fc0, 0x8a2e50)):
    assert binary[call] == 0xe8
    assert call + 5 + struct.unpack_from('<i', binary, call + 1)[0] == target
assert binary[0x863f5a:0x863f62] == bytes.fromhex('c744240400000000')
assert binary[0x863f9a:0x863f9f] == bytes.fromhex('0540040000')
gameplay_start = director.split('if ( !m_bMapGameplayStartFired )', 1)[1].split('UpdateTeamReadiness()', 1)[0]
assert 'FindEntityByClassname( NULL, "info_director" )' in gameplay_start
assert 'director->NotifyGameplayStart()' in gameplay_start
assert gameplay_start.index('director->NotifyGameplayStart()') < gameplay_start.index('m_pScavengeMode->OnMapLoadedNonVirtual()')
assert gameplay_start.index('m_pScavengeMode->OnMapLoadedNonVirtual()') < gameplay_start.index('m_pScavengeMode->Update()')
assert 'while (' not in gameplay_start
stage_done = director.split('void CDirector::OnCustomPanicStageFinished(', 1)[1].split('}', 1)[0]
assert 'FindEntityByClassname( NULL, "info_director" )' in stage_done
assert 'director->NotifyCustomPanicStageFinished()' in stage_done
assert 'while (' not in stage_done
assert binary[0x8a984b:0x8a9853] == bytes.fromhex('8d51fe83fa02765d')
assert binary[0x8a98b0:0x8a98b6] == bytes.fromhex('8378040775ae')
assert binary[0x8a98b9] == 0xe8
assert 0x8a98be + struct.unpack_from('<i', binary, 0x8a98ba)[0] == 0x8a9440
assert binary[0x8a98be:0x8a98c0] == bytes.fromhex('eba4')
assert binary[0xcd6045:0xcd605a] == b'panic_event_finished\0'
scripted = (folder / 'DirectorScriptedEventManager.cpp').read_text()
panic_done = scripted.split('void CDirectorScriptedEventManager::OnPanicEventFinished(', 1)[1].split('\nvoid ', 1)[0]
assert 'm_eFinaleType == FINALETYPE_SCAVENGE' in panic_done
assert panic_done.index('IncrementCustomFinaleStage();') < panic_done.index('FireSimpleEvent( "panic_event_finished" )')
for index, name in enumerate(notifications):
    code = binary[0x864f50 + index * 0x30:0x864f50 + (index + 1) * 0x30]
    assert b'\xc7\x44\x24\x04\x00\x00\x00\x00' in code  # null activator
    assert b'\x89\x44\x24\x08' in code  # this caller
    displacement = int(records['On' + name]['member_offset'], 16)
    assert b'\x05' + struct.pack('<I', displacement) in code
    method = re.search(r'void CInfoDirector::Notify' + name + r'\([^)]*\)\s*\{([^}]+)', source)
    assert method and 'm_OutputOn' + name + '.FireOutput( NULL, this );' in method[1]

setter = binary[0x8650d0:0x865155]
assert b'\xc7\x44\x24\x04\x05\x00\x00\x00' in setter  # FIELD_INTEGER
assert b'\x8d\xb3\x00\x05\x00\x00' in setter  # output member 0x500
assert 'COutputInt m_OutputOnScavengeIntensityChanged;' in header
assert 'm_OutputOnScavengeIntensityChanged.Set( nIntensity, NULL, this );' in source

scavenge = (folder / 'DirectorScavengeMode.cpp').read_text()
bands = re.search(r'static const int thresholds\[\] = \{([^}]+)\}', scavenge)
assert tuple(map(int, bands[1].split(','))) == struct.unpack_from('<11i', binary, 0xcd5b60)
# Retail UpdateMusicIntensity reads the accumulated rules clock, then rounds
# upward. Its caller updates intensity before testing that clock for expiry.
for call, target in ((0x8a31f3, 0x4f7770), (0x8a36bb, 0x8a31e0),
                     (0x8a36d4, 0x4f7770), (0x8a3783, 0x8a3540),
                     (0x8a37b3, 0x8a33a0), (0x8a3799, 0x874560)):
    assert binary[call] == 0xe8
    assert call + 5 + struct.unpack_from('<i', binary, call + 1)[0] == target
assert binary[0x4f7792:0x4f779e] == bytes.fromhex('f30f5cc1f30f5f05ecbdbe00')
assert 'ceilf( TerrorGameRules()->GetRemainingAccumulatedTime() )' in scavenge
assert 'int level = m_nIntensityLevel - 1; level >= 1; --level' in scavenge
assert 'm_nIntensityLevel = 0;' in scavenge
update = scavenge[scavenge.index('void CDirectorScavengeMode::Update()'):
                  scavenge.index('void CDirectorScavengeMode::UpdateIntensity()')]
assert update.index('UpdateIntensity();') < update.index('GetRemainingAccumulatedTime() <= 0.0f')
# Both timeout branches rejoin the scenario decision after updating the clock.
assert binary[0x8a378a:0x8a378f] == bytes.fromhex('e95effffff')
assert binary[0x8a37ba:0x8a37bf] == bytes.fromhex('e92effffff')
assert update.rindex('OnTimerExpired();') < update.index('AreAllSurvivorsIncapacitatedOrDead()')
assert 'gEntList.FindEntityByClassname( NULL, "info_director" )' in scavenge
assert 'director->NotifyScavengeIntensityChanged( level );' in scavenge
print('Source/binary contracts passed: Director output context, integer intensity '
      'payload, original clock bands and Scavenge activation path. No compiler invoked.')
