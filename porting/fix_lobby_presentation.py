from pathlib import Path
helper = Path(__file__).with_name('integrate_server_options.py').read_text()
exec(helper[:helper.index('def ui(')])
def lobby(text):
    needle = '\tCFmtStr szDlgCaption( "#L4D360UI_Lobby_Title_%s", szGameMode );'
    assert needle in text
    text = text.replace(needle, '''    // Resolve the localized caption before drawing it. Unknown/custom modes
    // inherit a base-mode caption instead of exposing an unresolved token.
    char captionToken[128];
    Q_snprintf(captionToken, sizeof(captionToken), "#L4D360UI_Lobby_Title_%s", szGameMode);
    const wchar_t *caption = g_pVGuiLocalize->Find(captionToken);
    if (!caption) {
        Q_snprintf(captionToken, sizeof(captionToken), "#L4D360UI_Lobby_Title_%s", ResolveMissionMode(szGameMode));
        caption = g_pVGuiLocalize->Find(captionToken);
    }
    if (!caption) caption = g_pVGuiLocalize->Find("#L4D360UI_Lobby_Title_coop");''', 1)
    text = text.replace('DrawDialogBackground( szDlgCaption, NULL, pMinor, pFormattedMinor, NULL, false, m_iTitleXOffset )',
        'DrawDialogBackground( NULL, caption ? caption : L"LOBBY", pMinor, pFormattedMinor, NULL, true, m_iTitleXOffset )', 1)
    text = text.replace('"BtnStartGame", "BtnChangeGameSettings",', '"BtnStartGame", "BtnChangeGameSettings", "BtnAdvancedGameSettings",')
    return text
edit('game/client/terror/gameui/mod/vgamelobby.cpp', lobby)
def resource(text):
    start = text.index('\t"IconSettings"')
    end = text.index('\t"BtnChangeGameSettings"', start)
    icon = text[start:end].replace('IconSettings', 'IconAdvancedSettings').replace('"206"', '"226"').replace('"210"', '"230"')
    start = text.index('\t"BtnAdvancedGameSettings"\n\t{')
    end = text.index('\n\t}', start) + len('\n\t}')
    button = text[start:end]
    import re
    button = re.sub(r'("wide"\s*)"260"', r'\g<1>"320"', button)
    button = button.replace('\n\t\t"navUp" "BtnChangeGameSettings"\n\t\t"navUp" "BtnChangeGameSettings"', '\n\t\t"navUp" "BtnChangeGameSettings"')
    button = button.replace('\n\t\t"style"', '\n\t\t"allcaps" "1"\n\t\t"style"', 1)
    return text[:start] + icon + button + text[end:]
edit('../game/left4dead3/resource/UI/l4d360ui/gamelobby.res', resource)
edit('runtime/left4dead3/resource/UI/l4d360ui/gamelobby.res', resource)
# Steam browser rows cannot bypass the native dedicated lobby requirement.
def search(text):
    text = text.replace('    bool IsJoinable(){return m_Details', '''    bool IsJoinable(){
        if (m_LanIP && !Q_stricmp(m_Details->GetString("system/network"), "LIVE") &&
            m_Details->GetInt("server/dedicated")) return false;
        return m_Details''', 1)
    return text
edit('matchmaking/terror/mm_framework.cpp', search)
print('Localized lobby caption fallback, matching button typography, wider caption and native settings icon applied.')
