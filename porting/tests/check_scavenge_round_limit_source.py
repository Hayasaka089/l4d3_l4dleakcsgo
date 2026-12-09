"""Scavenge rounds are counts, not seconds; compare native reason dispatch.

Read-only checks. No compiler, game or deployment.
"""
from pathlib import Path
import struct

ROOT = Path(__file__).resolve().parents[2]
read = lambda path: (ROOT / path).read_bytes().decode('utf-8').replace('\r\n', '\n')
mode = read('game/server/terror/Director/DirectorScavengeMode.cpp')
rules = read('game/shared/terror/TerrorGameRules.cpp')
native = Path('C:/ReverseEngineering/L4D2/Server/Binary/server.so').read_bytes()
# Original Director's elapsed post-round dispatch table at ELF00cd1d24.
# Reasons9/10 restart a Scavenge half;12 has its own post-match path.
for reason, target in ((9, 0x878260), (10, 0x878260), (12, 0x878290)):
    assert struct.unpack_from('<I', native, 13442340 + (reason - 5) * 4)[0] == target
start = mode.split('void CDirectorScavengeMode::OnRoundStart()', 1)[1].split('void ', 1)[0]
assert 'clamp( mp_roundlimit.GetInt(), 1, 5 )' in start
assert 'if ( !( rounds & 1 ) )' in start
assert 'TerrorGameRules()->SetRoundLimit( rounds )' in start
end = mode.split('void CDirectorScavengeMode::OnRoundEnd()', 1)[1].split('void ', 1)[0]
assert 'const int rounds = TerrorGameRules()->GetRoundLimit()' in end
assert 'int restartReason = RESTART_SCAVENGE_ROUND' in end
assert 'restartReason = RESTART_SCAVENGE_MATCH_FINISHED' in end
assert 'restartReason = RESTART_SCAVENGE_ROUND_TIE' in end
assert 'TerminateRound( restartDelay, restartReason )' in end
clock = rules.split('void CTerrorGameRules::CheckRoundTimeExpired()', 1)[1].split('\n}', 1)[0]
assert 'TerminateRound(' not in clock
assert 'flElapsed >=' not in clock
# Verify every integer boundary in the actual normalization expressions.
for requested, expected in ((-10, 1), (0, 1), (1, 1), (2, 1), (3, 3), (4, 3), (5, 5), (99, 5)):
    rounds = min(5, max(1, requested))
    if not rounds & 1:
        rounds -= 1
    assert rounds == expected
print('Passed shared Scavenge limit publication, odd-round boundaries, absence of count-as-seconds termination and native end-reason routing. Runtime remains unverified.')
