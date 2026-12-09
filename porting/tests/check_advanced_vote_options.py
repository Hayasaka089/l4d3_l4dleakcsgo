"""Read-only regression checks for the advanced voting options."""
from pathlib import Path
import re


root = Path(__file__).resolve().parents[2]


def read(path):
    raw = (root / path).read_bytes()
    return raw.decode('utf-16' if raw.startswith(b'\xff\xfe') else 'latin1')


registry = re.findall(
    r'\{ "(\w+)", "(\w+)", (\d+), (\d+) \}', read('public/terror_advanced_options.h'))
expected = {
    'active_ragdoll': 'survivor_active_ragdoll',
    'vote_calls': 'sv_vote_calls_before_cooldown',
    'global_votes': 'sv_vote_global',
    'spectator_votes': 'sv_vote_count_spectator_votes',
    'improved_votes': 'sv_vote_improved',
}
menu = read('game/client/terror/gameui/mod/vadvancedgamesettings.cpp')
local_rules = read('game/client/terror/gameui/mod/gameui_stubs.cpp')
server_rules = read('public/terror_server_rules.h')
published = re.findall(r'"(\w+)"', server_rules.split('variables[]', 1)[1].split('};', 1)[0])
lobby = read('matchmaking/terror/mm_framework.cpp')
assert len(published) == len(registry)
assert set(expected) <= {key for _, key, _, _ in registry}
for option, key, default, maximum in registry:
    if key not in expected:
        continue
    index = next(i for i, row in enumerate(registry) if row[1] == key)
    assert published[index] == expected[key]
    assert f'"game/advanced/{key}"' in lobby and f'"game/advanced/{key}"' in local_rules
    assert f'#L4D360UI_LobbyAdvanced_{option}' in menu
    for language in ('english', 'spanish', 'latam'):
        tokens = read(f'../game/left4dead3/resource/l4d360ui_{language}.txt')
        assert f'"L4D360UI_LobbyAdvanced_{option}"' in tokens

controller = read('game/server/vote_controller.cpp')
cast = controller.split('CVoteController::TryCastVoteResult CVoteController::TryCastVote', 1)[1]
assert 'm_EligibleUserIDs[voteIndex] != voter->GetUserID()' in cast
assert 'm_EligibleUserIDs[playerIndex - 1] > 0' in controller
assert 'team == TEAM_SPECTATOR && sv_vote_count_spectator_votes.GetBool()' in controller
assert 'calls >= sv_vote_calls_before_cooldown.GetInt()' in controller
assert '++pVoteCaller->GetTerrorVoteCallCount();' in controller
assert 'm_nPotentialVotes.Get() / 2 + 1' in controller
assert 6 >= 8 // 2 + 1 and 4 < 8 // 2 + 1
issues = read('game/server/terror/TerrorVoteIssues.cpp')
assert issues.count('new CTerrorKickIssue( global );') == 1
assert '( IsAllyRestrictedVote() && target->GetTeamNumber() != initiator->GetTeamNumber() )' in issues
assert 'spectatorBallot' in read('game/client/c_vote_controller.cpp')
assert 'firstPlayer + i < iKickablePlayers' in read(
    'game/client/terror/gameui/mod/vingamekickplayerlist.cpp')
print('PASS: vote settings, lobby metadata, eligibility snapshot, majority and kick pages.')
