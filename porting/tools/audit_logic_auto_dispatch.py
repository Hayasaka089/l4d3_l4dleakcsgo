"""Compare logic_auto lifecycle against retail without compiling or executing it.

This reports known behavior differences; a successful audit run is NOT a parity
test. Native addresses below are checked before the report is written.
"""
from pathlib import Path
import json
import struct

ROOT = Path(__file__).resolve().parents[2]
RETAIL = Path('C:/ReverseEngineering/L4D2/Server')


def terror_source(source):
    """Select this file's TERROR-only branches without running a compiler."""
    active = [True]
    result = []
    for line in source.splitlines():
        directive = line.strip()
        if directive in ('#ifdef TERROR', '#ifndef TERROR'):
            active.append(active[-1] and directive == '#ifdef TERROR')
        elif directive == '#else':
            active[-1] = active[-2] and not active[-1]
        elif directive.startswith('#endif'):
            active.pop()
        elif active[-1]:
            result.append(line)
    assert len(active) == 1
    return '\n'.join(result)


def audit():
    binary = (RETAIL / 'Binary/server.so').read_bytes()
    native = (RETAIL / 'Exports/server.so_ALL_decompiled.cpp').read_text(encoding='utf-8')
    source = terror_source((ROOT / 'game/server/logicauto.cpp').read_bytes().decode('cp1252'))
    rules_header = (ROOT / 'game/shared/terror/TerrorGameRules.h').read_text(encoding='utf-8')

    def function(name):
        start = native.index('//===== FUN_' + name)
        return native[start:native.find('//===== ', start + 15)]

    think = function('006e6700')
    activate = function('006e66b0')
    predicate = function('00503cf0')
    # Primary RTTI and slot resolve the actual rules query, rather than
    # identifying a predicate from a suggestive function/string name.
    type_name = b'16CTerrorGameRules\0'
    assert binary[0xc1ba16:0xc1ba16 + len(type_name)] == type_name
    assert struct.unpack_from('<I', binary, 0xc1bfa4)[0] == 0xc1ba2c
    assert struct.unpack_from('<I', binary, 0xc1bfa8 + 0x90)[0] == 0x4f3cf0
    assert '+ 0x88' in think and '+ 0x90' in think
    assert think.index('param_1 + 0x440,0,param_1,0') < think.index('+ 0x88')
    assert 'param_1 + 0x4d0,0,param_1,0' in think
    assert 'param_1 + 0x4e8,0,param_1,0' in think
    assert 'FUN_008727a0' in predicate and 'FUN_00872780' in predicate
    assert 'param_1 + 0x244' in predicate
    assert struct.unpack_from('<f', binary, 0xbeb0ac)[0] == 1.0
    # Two independent send-table initializers supply offset0x244 immediately
    # before the m_fLevelStartTime name argument. This identifies the field;
    # the runtime store comes from RestartRound, not a guessed clock alias.
    name_address = binary.index(b'm_fLevelStartTime\0')
    for reference in [0x425329, 0x4fad91]:
        assert struct.unpack_from('<I', binary, reference)[0] == name_address
        assert binary[reference - 12:reference - 4] == bytes.fromhex('c7 44 24 08 44 02 00 00')
    assert binary[0x4f6194:0x4f619c] == bytes.fromhex('f3 0f 11 87 44 02 00 00')
    rules_source = (ROOT / 'game/shared/terror/TerrorGameRules.cpp').read_text(encoding='utf-8')
    restart = rules_source.split('void CTerrorGameRules::RestartRound()')[1].split('void CTerrorGameRules::RunVersusTieBreaker')[0]
    assert restart.index('m_fLevelStartTime = gpGlobals->curtime;') < restart.index('CleanUpMap();')
    assert 'FUN_00615d50(param_1)' in activate
    assert 'ListenFor' not in activate and 'round_start' not in activate

    # Confirm which default this branch actually inherits. It is not the
    # unrelated CTeamplayRoundBasedRules::GR_STATE_PREROUND implementation.
    cs = (ROOT / 'game/shared/cstrike15/cs_gamerules.h').read_bytes().decode('cp1252')
    team = (ROOT / 'game/shared/teamplay_gamerules.h').read_bytes().decode('cp1252')
    multi = (ROOT / 'game/shared/multiplay_gamerules.h').read_bytes().decode('cp1252')
    base = (ROOT / 'game/shared/gamerules.h').read_bytes().decode('cp1252')
    assert 'class CCSGameRules : public CTeamplayRules' in cs
    assert 'class CTeamplayRules : public CMultiplayRules' in team
    assert 'InRoundRestart' not in cs + team + multi
    assert 'virtual bool InRoundRestart( void ) { return false; }' in base

    findings = []
    if 'g_pGameRules->InRoundRestart()' not in source:
        findings.append(dict(
            status='confirmed_mismatch', contract='multiplayer initial output selection',
            current='Think always fires OnMultiNewMap when multiplayer',
            native='Think selects exactly one of OnMultiNewMap / OnMultiNewRound through rules slot0x90',
            evidence=['006e6700', 'CTerrorGameRules vtable0xc1bfa8 slot0x90 ->00503cf0']))
    if 'ListenForGameEvent( "round_start" )' in source:
        findings.append(dict(
            status='confirmed_mismatch', contract='round output owner and global-state gate',
            current='round_start listener fires OnMultiNewRound outside the Think global-state test',
            native='Activate schedules Think; native Think owns both multiplayer output branches',
            evidence=['006e66b0', '006e6700']))
    if 'bool InRoundRestart( void ) OVERRIDE;' not in rules_header:
        findings.append(dict(
            status='confirmed_missing_override', contract='GameRules::InRoundRestart',
            current='inherits CGameRules default false',
            native='00503cf0 uses Director008727a0, then00872780 and curtime < m_fLevelStartTime +1.0'))
    else:
        query = rules_source.split('bool CTerrorGameRules::InRoundRestart')[1].split('void CTerrorGameRules::TerminateRound')[0]
        assert 'TheDirector->IsInTransition()' in query
        assert 'TheDirector->WasInTransition() && gpGlobals->curtime < m_fLevelStartTime + 1.0f' in query
        assert restart.index('BeginRoundRestart();') < restart.index('CleanUpMap();')
        assert restart.index('ActivateMapGameMode( "PreRoundActivate" )') < restart.index('EndRoundRestart();')
        branch = source.split('if ( g_pGameRules->IsMultiplayer() )')[1]
        assert branch.index('InRoundRestart()') < branch.index('m_OnMultiNewRound.FireOutput(NULL, this)') < branch.index('else') < branch.index('m_OnMultiNewMap.FireOutput(NULL, this)')
        assert 'ListenForGameEvent' not in source and 'FireGameEvent' not in source
        assert 'CGameEventListener' not in source
    return dict(entity='logic_auto', parity_established=False,
                compiled=False, executed=False,
                restored_prerequisites=['m_fLevelStartTime reset epoch identified by two native send-table initializers and RestartRound store',
                                        'separate Director pending/current/prior transition states and restart scope',
                                        'GameRules restart override and exclusive Think output selection'],
                remaining_verification=['full native transition roster recreation and infected snapshots',
                                        'runtime chapter transitions, round retries, load saves and community map I/O'],
                findings=findings)


if __name__ == '__main__':
    report = audit()
    destination = ROOT / 'porting/logs/logic_auto_dispatch_audit.json'
    destination.parent.mkdir(parents=True, exist_ok=True)
    destination.write_text(json.dumps(report, indent=2) + '\n', encoding='utf-8')
    print(f"Native evidence verified; {len(report['findings'])} previously identified dispatch differences remain. Full transition/runtime parity NOT established.")
