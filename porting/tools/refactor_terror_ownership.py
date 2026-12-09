"""One-shot ownership cleanup; does not build or change matchmaking behavior."""
from pathlib import Path
import re

ROOT = Path(__file__).resolve().parents[2]


def read(path):
    raw = path.read_bytes()
    try:
        return raw.decode('utf-8'), 'utf-8'
    except UnicodeDecodeError:
        return raw.decode('cp1252'), 'cp1252'


def edit(name, transform):
    path = ROOT / name
    text, encoding = read(path)
    newline = '\r\n' if '\r\n' in text else '\n'
    path.write_bytes(transform(text.replace('\r\n', '\n')).replace('\n', newline).encode(encoding))


folder = ROOT / 'game/client/terror/gameui/mod'
header = folder / 'terror_dedicated_search.h'
implementation = folder / 'terror_dedicated_search.cpp'
assert not implementation.exists(), 'Ownership refactor has already been applied.'
text, _ = read(header)
text = text.replace('\r\n', '\n')
start = text.index('class CTerrorDedicatedSearch')
body = text[start:]
body = body.replace('s_TerrorNetSupport', 'm_NetSupport')
body = body.replace('    HServerListRequest m_List;', '    INetSupport *m_NetSupport;\n    HServerListRequest m_List;', 1)
body = body.replace('CTerrorDedicatedSearch() : m_List(NULL)', 'CTerrorDedicatedSearch() : m_NetSupport(NULL), m_List(NULL)', 1)
body = body.replace('bool Start(KeyValues *settings) {\n        Cancel();', 'bool Start(KeyValues *settings, INetSupport *netSupport) {\n        Cancel();\n        m_NetSupport = netSupport;', 1)
assert 'bool Start(KeyValues *settings, INetSupport *netSupport)' in body
prefix = '''// Steam server discovery and native reservation lifecycle.
// Owned by the client GameUI target; no implementation/state in public headers.
#include "cbase.h"
#include "terror_dedicated_search.h"
#include "engine/inetsupport.h"
#include "matchmaking/imatchframework.h"
#include "matchmaking/terror/matchext_terror.h"
#include "matchmaking/terror/mm_title_gamesettingsmgr.h"
#include "steam/steam_api.h"
#include "terror_server_rules.h"
#include "cdll_client_int.h"
#include "tier1/fmtstr.h"
#include "tier1/utlvector.h"
#include "tier0/memdbgon.h"

extern IMatchFramework *g_pMatchFramework;

namespace
{
'''
suffix = '''
} // namespace

bool StartTerrorDedicatedSearch(KeyValues *settings, INetSupport *netSupport)
{
    return s_TerrorDedicatedSearch.Start(settings, netSupport);
}

void CancelTerrorDedicatedSearch()
{
    s_TerrorDedicatedSearch.Cancel();
}

void RunTerrorDedicatedSearchFrame()
{
    s_TerrorDedicatedSearch.RunFrame();
}
'''
implementation.write_text(prefix + body + suffix, encoding='utf-8')
header.write_text('''#ifndef TERROR_DEDICATED_SEARCH_H
#define TERROR_DEDICATED_SEARCH_H
#pragma once

class KeyValues;
class INetSupport;

// The GameUI host owns the engine interface. The search owns Steam callbacks
// and its settings snapshot until completion or cancellation.
bool StartTerrorDedicatedSearch(KeyValues *settings, INetSupport *netSupport);
void CancelTerrorDedicatedSearch();
void RunTerrorDedicatedSearchFrame();

#endif // TERROR_DEDICATED_SEARCH_H
''', encoding='utf-8')


def host(text):
    text = text.replace('#include "terror_dedicated_search.h"', '#include "terror_dedicated_search.h"\n#include "engine/inetsupport.h"\n\nstatic INetSupport *s_TerrorNetSupport = NULL;', 1)
    return text.replace('s_TerrorDedicatedSearch.Start(settings)', 'StartTerrorDedicatedSearch(settings, s_TerrorNetSupport)').replace('s_TerrorDedicatedSearch.Cancel()', 'CancelTerrorDedicatedSearch()').replace('s_TerrorDedicatedSearch.RunFrame()', 'RunTerrorDedicatedSearchFrame()')


edit('game/client/terror/gameui/mod/gameui_stubs.cpp', host)
for name in ('game/client/client_terror.vcxproj', 'game/client/client_terror.vcxproj.filters'):
    def register(text):
        at = text.rfind('</Project>')
        return text[:at] + '  <ItemGroup>\n    <ClCompile Include="terror/gameui/mod/terror_dedicated_search.cpp" />\n  </ItemGroup>\n' + text[at:]
    edit(name, register)
edit('game/client/client_terror.vpc', lambda text: text + '\n$Project\n{\n $Folder "Terror GameUI"\n {\n  $File "$SRCDIR/game/client/terror/gameui/mod/terror_dedicated_search.cpp"\n  $File "$SRCDIR/game/client/terror/gameui/mod/terror_dedicated_search.h"\n }\n}\n')


def generator(text):
    needle = "  source='terror\\\\gameui\\\\video_services\\\\ffmpeg_video_services.cpp'"
    assert needle in text
    return text.replace(needle, '''  dedicated_source='terror/gameui/mod/terror_dedicated_search.cpp'
  if not any(x.get('Include','').replace('\\\\','/').lower()==dedicated_source for x in root.findall('.//m:ClCompile',N)):
   E.SubElement(E.SubElement(root,Q('ItemGroup')),Q('ClCompile'),{'Include':dedicated_source})
''' + needle, 1)


edit('porting/tools/assemble_everything_terror.py', generator)


def advanced(text):
    # Keep the reset transaction out of the command decoder.
    start = text.index('    if (!Q_stricmp(command, "Defaults")) {')
    body_start = text.index('\n', start) + 1
    end = text.index('    for (int i = 0; i < ARRAYSIZE(options); ++i)', body_start)
    block = text[body_start:end]
    assert block.endswith('    }\n')
    block = block[:-len('    }\n')]
    helper = '''void AdvancedGameSettings::RestoreDefaults()
{
    IMatchSession *activeSession = g_pMatchFramework ? g_pMatchFramework->GetMatchSession() : NULL;
    const bool lobbyAvailable = m_bSearchFilterMode || (!m_pOfflineSettings && HasMatchLobby(activeSession));
''' + block + '}\n\n'
    replacement = '''    if (!Q_stricmp(command, "Defaults"))
    {
        RestoreDefaults();
        return;
    }
'''
    text = text[:start] + replacement + text[end:]
    at = text.index('void AdvancedGameSettings::OnCommand(')
    text = text[:at] + helper + text[at:]
    # These unused tokens duplicate the category flyout resource's labels.
    text = re.sub(r'const char \*categoryTokens\[\] = \{.*?\};\n', '', text, count=1, flags=re.S)
    return text


edit('game/client/terror/gameui/mod/vadvancedgamesettings.cpp', advanced)
edit('game/client/terror/gameui/mod/vadvancedgamesettings.h', lambda text: text.replace('private:\n', 'private:\n    void RestoreDefaults();\n', 1))
print('Moved dedicated search implementation to its CPP; registered native projects; extracted advanced reset transaction.')
