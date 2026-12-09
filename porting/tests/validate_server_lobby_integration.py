"""Read-only source checks and protocol boundary specifications; no game build."""
from source_text import SourceText
from pathlib import Path
import json
import re

root = Path(__file__).resolve().parents[2]
def read(name):
    raw = (root / name).read_bytes()
    try: text = SourceText(raw.decode('utf-8'))
    except UnicodeDecodeError: text = SourceText(raw.decode('cp1252'))
    return text.replace('\r\n', '\n')

registry = re.findall(r'\{ "(\w+)", "(\w+)", (\d+), (\d+) \}', read('public/terror_advanced_options.h'))
maximums = [int(entry[3]) for entry in registry]
defaults = [int(entry[2]) for entry in registry]
def decode(value):
    if not value.startswith('2:') or len(value) != len(registry) + 2: return None
    result = []
    for ch, maximum in zip(value[2:], maximums):
        if ch == '-': result.append(None)
        elif ch in '0123456789' and int(ch) <= maximum: result.append(int(ch))
        else: return None
    return result

valid = '2:' + ''.join(map(str, defaults))
assert decode(valid) == defaults
assert decode('2:' + ''.join(map(str, maximums))) == maximums
assert decode('2:' + '-' * len(registry)) == [None] * len(registry)
invalid = ['', valid[:-1], valid + '0', '1:' + valid[2:], valid.replace(':', ';'),
           '2:' + 'x' + valid[3:], '2:' + '9' + valid[3:], '2:' + '\x00' + valid[3:]]
for value in invalid: assert decode(value) is None, repr(value)
# Every option's maximum and unknown state, including FF mode 4, eight-player
# campaign and four-player team limits, must remain representable without truncation.
for i in range(len(registry)):
    for number in range(maximums[i] + 1):
        candidate = list(defaults); candidate[i] = number
        assert decode('2:' + ''.join(map(str, candidate))) == candidate
    candidate = list(valid); candidate[i + 2] = '-'
    assert decode(''.join(candidate))[i] is None

remote = read('game/client/terror/gameui/mod/terror_dedicated_search.cpp')
for api in ('RequestInternetServerList(', 'RequestLANServerList(', 'ServerRules(',
            'ReserveServer(', 'SetLobbyGameServer(', 'UpdateClientReservation(',
            'CancelServerQuery(', 'ReleaseRequest('): assert api in remote, api
assert remote.index('Compatible())') < remote.index('m_NetSupport->ReserveServer(')
assert remote.index('"server/reservation", CFmtStr') < remote.index('mm->SetLobbyGameServer(')
assert 'server->m_nPlayers > server->m_nBotPlayers' in remote
assert 'server->m_bPassword' in remote
assert 'slots == GetTerrorConfiguredPlayerLimit(m_Desired)' in remote
assert 'Plat_FloatTime() - m_Started > 45' in remote
assert 'GetSessionSettings() == m_Settings' in remote
assert 'm_Reservation->Release()' in remote
assert 'KeyValues *reservation = new KeyValues("settings")' in remote
assert 'm_Cookie, m_Desired, this' not in remote  # avoid oversized OOB payloads
assert 'GetClanByIndex(i).GetAccountID()' in remote
assert 'Official allocation requires a game coordinator' in remote
assert '"matchingdedicated"' in remote

launch = read('game/client/terror/gameui/mod/gameui_stubs.cpp')
assert launch.index('return StartTerrorDedicatedSearch(settings, s_TerrorNetSupport)') < launch.index('survivors.SetValue(survivorSlots)')
assert '!m_StartingListen' in launch and 'info.m_bActive' in launch
assert 'RunTerrorDedicatedSearchFrame();' in launch
assert 'CancelTerrorDedicatedSearch(); s_TerrorNetSupport = NULL;' in launch
framework = read('matchmaking/terror/mm_framework.cpp')
assert 'class ServerRulesQuery : public ISteamMatchmakingRulesResponse' in framework
assert 'MAX(0, server.m_nPlayers - server.m_nBotPlayers)' in framework
assert 'survivorSlots + infectedSlots' in framework
assert 'dedicated ? "matchingdedicated" : "loading"' in framework
assert 'GetTerrorMatchFramework()->CloseSession();' in framework
engine = read('engine/baseserver.cpp')
assert re.search(r'ConVar[^\n]*sv_allow_lobby_connect_only\([^\n]*"1",', engine)
assert '#ifdef TERROR\n    // Terror selects a compatible map already running' in engine
assert 'IsActive() ? kEReservationStatusSuccess : kEReservationStatusPending' in engine
rules = read('game/shared/terror/TerrorGameRules.cpp')
assert 'TerrorAdvanced::ServerValue(i)' in rules
assert 'PublishTerrorServerRules();' in rules
for runtime in (root.parent / 'game/left4dead3', root / 'runtime/left4dead3'):
    allowlist = SourceText((runtime / 'gamerulescvars.txt').read_text(encoding='utf-8'))
    for key in ('rules', 'mode', 'difficulty', 'dedicated', 'infected_slots'):
        assert f'"sv_terror_{key}" "1"' in allowlist
    resource = SourceText((runtime / 'resource/UI/l4d360ui/gamelobby.res').read_text(encoding='utf-8-sig'))
    button = re.search(r'"BtnAdvancedGameSettings"\s*\{(.*?)\n\s*\}', resource, re.S)[1]
    icon = re.search(r'"IconAdvancedSettings"\s*\{(.*?)\n\s*\}', resource, re.S)[1]
    assert '"allcaps" "1"' in button
    assert re.search(r'"style"\s*"DefaultButton"', button)
    assert not re.search(r'"wide"\s*"260"', button)
    assert '"226"' in button and '"226"' in icon
    assert 'icon_button_settings' in icon
caption = read('game/client/terror/gameui/mod/vgamelobby.cpp')
assert 'const wchar_t *caption = g_pVGuiLocalize->Find(captionToken);' in caption
assert 'caption ? caption : L"LOBBY"' in caption
assert 'DrawDialogBackground( szDlgCaption' not in caption
print(json.dumps({'protocol_options': len(registry), 'malformed_snapshot_cases': len(invalid),
                  'steam_source_wiring': 'passed', 'lobby_presentation_resources': 'passed',
                  'compiled': False, 'steam_runtime_tested': False}))
