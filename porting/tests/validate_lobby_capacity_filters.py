"""Read-only source checks and independent capacity/filter specification cases."""
from source_text import SourceText
from pathlib import Path
import json
import re

root = Path(__file__).resolve().parents[2]
def read(name):
    raw = (root / name).read_bytes()
    try:
        return SourceText(raw.decode('utf-8')).replace('\r\n', '\n')
    except UnicodeDecodeError:
        return SourceText(raw.decode('cp1252')).replace('\r\n', '\n')

registry = read('public/terror_advanced_options.h')
options = re.findall(r'\{ "(\w+)", "(\w+)", (\d+), (\d+) \}', registry)
assert len({key for _, key, _, _ in options}) == len(options)
assert ('CampaignSlots', 'campaign_slots', '0', '8') in options
assert ('TeamSlots', 'team_slots', '0', '4') in options
ui = read('game/client/terror/gameui/mod/vadvancedgamesettings.cpp')
framework = read('matchmaking/terror/mm_framework.cpp')
resolver = read('matchmaking/terror/mm_title_gamesettingsmgr.cpp')
launch = read('game/client/terror/gameui/mod/gameui_stubs.cpp')
rules = read('game/shared/terror/TerrorGameRules.cpp')
director = read('game/server/terror/Director.cpp')
for _, key, _, maximum in options:
    assert 'ui_public_lobby_filter_advanced_' + key in ui, key
assert 'for (int value = m_bSearchFilterMode ? -1 : 0;' in ui
assert 'if (!*value) return false;' in registry
assert "*p < '0' || *p > '9'" in registry
assert 'details->GetInt(key, -2) != required' in registry
assert framework.count('TerrorAdvanced::Matches(') >= 5
assert framework.count('AddAdvancedLobbyFilters(') == 3
assert 'TerrorSearchResult refreshed(m_Lobby)' in framework
assert 'GetTerrorConfiguredPlayerLimit(settings)' in framework
assert 'GetTerrorConfiguredSurvivorLimit(settings)' in launch
assert 'survivors.SetValue(survivorSlots)' in launch
assert 'infected.SetValue(infectedTeams ? survivorSlots : 0)' in launch
assert 'GetTerrorConfiguredPlayerLimit(pSettings)' not in launch
assert 'IsGenericCooperativeMode() ? 8 : 4' in rules
assert 'const bool automatic' in director and '!automatic && eCharacter' in director
assert 'expanded ? SURVIVOR_CHARACTER_COUNT : SURVIVOR_TEAM_SIZE' in director
player = read('game/server/terror/TerrorPlayer.cpp')
assert 'extern ConVar survivor_limit;' in player
assert 'static ConVar survivor_limit(' not in player
assert 's_playerSaveData[8]' in player
assert 'if (GetTeamNumber() != TEAM_SURVIVOR || !nextMap || !nextMap[0]) return;' in player
assert 'if (!player || player->GetTeamNumber() == TEAM_L4D1_SURVIVOR) return NULL;' in player
assert 'GetSurvivorVoiceNameForCharacter(iCharacter, true)' in read('game/shared/terror/terror_weapon_parse.cpp')
assert 'if (!absoluteIdentity) iCharacter = GetSurvivorCharacterIndex(iCharacter);' in read('game/shared/terror/terror_weapon_parse.cpp')

# Expected user-facing limits: mutations that declare solo cannot be expanded;
# campaigns allow 1..8, competitive teams 1..4, other modes only reduce to 1..4.
def slots(mode, campaign_count=0, team_count=0, normal=None):
    normal = normal if normal is not None else 8 if mode in ('versus', 'scavenge') else 4
    if normal == 1:
        count = 1
    elif mode in ('coop', 'realism'):
        count = max(0, min(8, campaign_count)) or normal
    else:
        maximum = 4 if mode in ('versus', 'scavenge') else min(normal, 4)
        count = max(0, min(maximum, team_count)) or (max(1, min(4, normal // 2)) if mode in ('versus', 'scavenge') else maximum)
    return count * (2 if mode in ('versus', 'scavenge') else 1)

cases = 0
for mode in ('coop', 'realism'):
    for count in range(1, 9):
        assert slots(mode, count) == count
        cases += 1
for mode in ('versus', 'scavenge'):
    for count in range(1, 5):
        assert slots(mode, 8, count) == count * 2
        cases += 1
assert slots('survival', 8, 2) == 2
assert slots('coop', 8, normal=1) == 1
assert slots('coop', 999) == 8
assert slots('coop', -1) == 4
assert slots('versus', 8, 99) == 8
assert slots('survival', 8, 4, normal=2) == 2
assert slots('coop', 0, normal=2) == 2
cases += 7

def accepts(advertised, preferences):
    for key, required in preferences.items():
        if required < 0:
            continue
        value = advertised.get(key, '')
        if not value or not value.isascii() or not value.isdigit() or int(value) != required:
            return False
    return True

assert accepts({}, {'realistic_injuries': -1})
assert accepts({'friendly_fire': '4'}, {'friendly_fire': 4})
assert not accepts({'friendly_fire': '3'}, {'friendly_fire': 4})
assert not accepts({}, {'realistic_injuries': 0})
assert not accepts({'realistic_injuries': ''}, {'realistic_injuries': 0})
assert not accepts({'realistic_injuries': 'off'}, {'realistic_injuries': 0})
assert not accepts({'realistic_injuries': '-0'}, {'realistic_injuries': 0})
assert accepts({'realistic_injuries': '0', 'magazine_ammo': '1'}, {'realistic_injuries': 0, 'magazine_ammo': 1})
assert not accepts({'realistic_injuries': '0', 'magazine_ammo': '0'}, {'realistic_injuries': 0, 'magazine_ammo': 1})

report = {'source_wiring': 'passed', 'capacity_cases': cases, 'filter_cases': 9,
          'registry_options': len(options), 'compiled': False, 'in_game_tested': False}
(root / 'porting/lobby_capacity_filters_validation.json').write_text(json.dumps(report, indent=2), encoding='utf-8')
print(json.dumps(report))
