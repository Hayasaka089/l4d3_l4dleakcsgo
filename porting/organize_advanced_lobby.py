from pathlib import Path
import re
root=Path(__file__).resolve().parents[1]
def edit(name, transform):
 p=root/name; raw=p.read_bytes()
 try:s,enc=raw.decode('utf-8'),'utf-8'
 except UnicodeDecodeError:s,enc=raw.decode('cp1252'),'cp1252'
 newline='\r\n' if b'\r\n' in raw else '\n'
 p.write_bytes(transform(s.replace('\r\n','\n')).replace('\n',newline).encode(enc))
def ui(s):
 s=s.replace('const int pageCount = (ARRAYSIZE(options) + optionsPerPage - 1) / optionsPerPage;', '''// Registry order remains stable for the Steam rules protocol.
const int categoryOptions[][optionsPerPage] = {
    {3,4,7,14,17,18,-1}, // Combat and equipment
    {8,9,10,11,12,13,19}, // Survivor health
    {0,1,2,-1,-1,-1,-1}, // World
    {15,16,-1,-1,-1,-1,-1}, // Communication
    {5,6,20,21,22,-1,-1} // Lobby/team configuration
};
const char *categoryTokens[] = { "#L4D360UI_AdvancedCategory_Combat", "#L4D360UI_AdvancedCategory_Health",
    "#L4D360UI_AdvancedCategory_World", "#L4D360UI_AdvancedCategory_Voice", "#L4D360UI_AdvancedCategory_Lobby" };
const int pageCount = ARRAYSIZE(categoryOptions);
COMPILE_TIME_ASSERT(ARRAYSIZE(options) == 23);
int CategoryForOption(int option) {
    for (int c=0; c<pageCount; ++c) for (int row=0; row<optionsPerPage; ++row)
        if (categoryOptions[c][row] == option) return c;
    return -1;
}
bool HasMatchLobby(IMatchSession *session) {
    return session && session->GetSessionSettings() &&
        !Q_stricmp(session->GetSessionSettings()->GetString("game/state"), "lobby") &&
        Q_stricmp(session->GetSessionSettings()->GetString("system/network", "offline"), "offline");
}''')
 s=s.replace('    const bool editable = m_bSearchFilterMode || m_pOfflineSettings || CanEditAdvancedSettings(session);', '''    const bool lobbyAvailable = m_bSearchFilterMode || (!m_pOfflineSettings && HasMatchLobby(session));
    if (m_nPage == pageCount - 1 && !lobbyAvailable) m_nPage = 0;
    const bool editable = m_bSearchFilterMode || m_pOfflineSettings || CanEditAdvancedSettings(session);
    if (DropDownMenu *categories = dynamic_cast<DropDownMenu *>(FindChildByName("DrpCategory")))
        categories->SetCurrentSelection(CFmtStr("Category%d", m_nPage));
    if (FlyoutMenu *categories = dynamic_cast<FlyoutMenu *>(FindChildByName("FlmCategory")))
        if (Panel *lobby = categories->FindChildByName("Btn4")) lobby->SetEnabled(lobbyAvailable);
    if (Panel *reset = FindChildByName("BtnDefaults")) reset->SetEnabled(editable);''')
 s=s.replace('const bool visible = i / optionsPerPage == m_nPage;', 'const bool visible = CategoryForOption(i) == m_nPage;')
 s=s.replace('            menu->SetVisible(visible);', '''            menu->SetVisible(visible);
            if (visible) {
                int row=0; while (row<optionsPerPage && categoryOptions[m_nPage][row] != i) ++row;
                menu->SetPos(menu->GetXPos(), scheme()->GetProportionalScaledValue(112 + row * 23));
                const int previous = row ? categoryOptions[m_nPage][row-1] : -1;
                const int next = row+1 < optionsPerPage ? categoryOptions[m_nPage][row+1] : -1;
                menu->SetNavUp(FindChildByName(previous < 0 ? "DrpCategory" : CFmtStr("Drp%s", options[previous].name).Get()));
                menu->SetNavDown(FindChildByName(next < 0 ? "BtnDefaults" : CFmtStr("Drp%s", options[next].name).Get()));
            }''')
 a=s.index('    if (Label *page ='); b=s.index('\n}\n\nvoid AdvancedGameSettings::OnCommand',a)
 s=s[:a]+'''    if (Label *page = dynamic_cast<Label *>(FindChildByName("LblPage"))) page->SetVisible(false);
    if (Panel *notice = FindChildByName("LblLobbyOnly")) notice->SetVisible(!lobbyAvailable);
    if (Panel *back = FindChildByName("BtnBack")) back->SetNavUp(FindChildByName("BtnDefaults"));
''' +s[b:]
 a=s.index('    if (!Q_stricmp(command, "NextPage")'); b=s.index('    for (int i = 0; i < ARRAYSIZE(options); ++i)',a)
 s=s[:a]+'''    IMatchSession *activeSession = g_pMatchFramework ? g_pMatchFramework->GetMatchSession() : NULL;
    const bool lobbyAvailable = m_bSearchFilterMode || (!m_pOfflineSettings && HasMatchLobby(activeSession));
    if (!Q_strncmp(command, "Category", 8) && command[8] >= '0' && command[8] < '0' + pageCount && !command[9]) {
        const int category = command[8] - '0';
        if (category == pageCount - 1 && !lobbyAvailable) { CBaseModPanel::GetSingleton().PlayUISound(UISOUND_INVALID); return; }
        m_nPage = category; OnThink(); return;
    }
    if (!Q_stricmp(command, "NextPage") || !Q_stricmp(command, "PrevPage")) {
        const int available = lobbyAvailable ? pageCount : pageCount - 1;
        m_nPage = (m_nPage + (!Q_stricmp(command, "NextPage") ? 1 : available - 1)) % available;
        OnThink(); return;
    }
    if (!Q_stricmp(command, "Defaults")) {
        if (!m_bSearchFilterMode && !m_pOfflineSettings && !CanEditAdvancedSettings(activeSession)) return;
        if (m_bSearchFilterMode) {
            for (int i=0; i<ARRAYSIZE(options); ++i) {
                ConVarRef preference(CFmtStr("ui_public_lobby_filter_advanced_%s", options[i].key), true);
                if (preference.IsValid()) preference.SetValue(-1);
            }
        } else {
            KeyValues *current = m_pOfflineSettings ? m_pOfflineSettings : activeSession->GetSessionSettings();
            KeyValues *defaults = current->MakeCopy();
            for (int i=0; i<ARRAYSIZE(options); ++i)
                if (CategoryForOption(i) != pageCount-1 || lobbyAvailable)
                    defaults->SetInt(CFmtStr("game/advanced/%s", options[i].key), options[i].initial);
            if (GetTerrorConfiguredPlayerLimit(defaults) < current->GetInt("members/numPlayers", 1)) {
                defaults->deleteThis(); CBaseModPanel::GetSingleton().PlayUISound(UISOUND_INVALID); return;
            }
            KeyValues *update = new KeyValues("update");
            for (int i=0; i<ARRAYSIZE(options); ++i)
                if (CategoryForOption(i) != pageCount-1 || lobbyAvailable) {
                    const CFmtStr key("game/advanced/%s", options[i].key);
                    if (m_pOfflineSettings) m_pOfflineSettings->SetInt(key, options[i].initial);
                    else update->SetInt(CFmtStr("update/%s", key.Get()), options[i].initial);
                }
            if (!m_pOfflineSettings) activeSession->UpdateSessionSettings(update);
            update->deleteThis(); defaults->deleteThis();
        }
        OnThink(); return;
    }
''' +s[b:]
 s=s.replace('            if (Q_stricmp(command, candidate)) continue;', '''            if (Q_stricmp(command, candidate)) continue;
            if (CategoryForOption(i) == pageCount-1 && !lobbyAvailable) return;''')
 s=s.replace('"DrpSurvivorRagdolls" : "BtnBack"', '"DrpCSSWeapons" : "BtnBack"')
 return s
edit('game/client/terror/gameui/mod/vadvancedgamesettings.cpp',ui)
def lobby(s):
 s=s.replace('#include "matchmaking/terror/mm_loading_metadata.h"','#include "matchmaking/terror/mm_loading_metadata.h"\n#include "terror_advanced_options.h"',1)
 needle='\tBaseClass::DrawDialogBackground( NULL, caption ? caption : L"LOBBY", pMinor, pFormattedMinor, NULL, true, m_iTitleXOffset );'
 assert needle in s
 return s.replace(needle,'''    wchar_t formattedCaption[512];
    Q_wcsncpy(formattedCaption, caption ? caption : L"LOBBY", sizeof(formattedCaption));
    if (TerrorAdvanced::IsModified(m_pSettings)) {
        const wchar_t *suffix = g_pVGuiLocalize->Find("#L4D360UI_Lobby_Modified");
        Q_wcsncat(formattedCaption, L" - ", sizeof(formattedCaption));
        if (suffix) Q_wcsncat(formattedCaption, suffix, sizeof(formattedCaption));
    }
    BaseClass::DrawDialogBackground(NULL, formattedCaption, pMinor, pFormattedMinor, NULL, true, m_iTitleXOffset);''',1)
edit('game/client/terror/gameui/mod/vgamelobby.cpp',lobby)
