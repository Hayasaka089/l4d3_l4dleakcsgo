#ifndef TERROR_STARTUP_LOCALIZE_H
#define TERROR_STARTUP_LOCALIZE_H
#include <stdio.h>
#include <string>
#include <ctype.h>
#ifdef _WIN32
// Temporarily bypass Source's protected API macro for this native handle.
#pragma push_macro("RegCloseKey")
#undef RegCloseKey
#include <windows.h>
// Source's event manager uses this name as a method.
#ifdef CreateEvent
#undef CreateEvent
#endif
#pragma comment(lib, "advapi32.lib")
#endif

// The Steam client's UI language also works before SteamAPI_Init succeeds.
inline std::string TerrorSteamLanguage(ISteamApps *apps = NULL)
{
#ifdef _WIN32
    HKEY key;
    char language[64] = {};
    DWORD size = sizeof(language), type = 0;
    if (RegOpenKeyExA(HKEY_CURRENT_USER, "Software\\Valve\\Steam", 0, KEY_QUERY_VALUE, &key) == ERROR_SUCCESS)
    {
        LONG result = RegQueryValueExA(key, "Language", NULL, &type, (BYTE *)language, &size);
        ::RegCloseKey(key);
        language[sizeof(language)-1] = 0;
        if (result == ERROR_SUCCESS && type == REG_SZ && language[0])
            return language;
    }
#endif
    const char *languageFromApps = apps ? apps->GetCurrentGameLanguage() : NULL;
    return languageFromApps && *languageFromApps ? languageFromApps : "english";
}

#ifdef _WIN32
#pragma pop_macro("RegCloseKey")
#endif

inline bool TerrorIsSafeStartupPathComponent(const std::string &component)
{
    if (component.empty()) return false;
    for (size_t i = 0; i < component.size(); ++i)
        if (!isalnum((unsigned char)component[i]) && component[i] != '_' && component[i] != '-') return false;
    return true;
}

inline std::string TerrorReadStartupToken(const std::string &resourceDir, const std::string &modDirectory,
                                          const std::string &language, const char *token)
{
    // modDirectory is the active -game directory (COM_GetModDirectory()), not a display title or steam.inf ProductName.
    // Validate both path components so neither can escape the resource directory.
    if (!TerrorIsSafeStartupPathComponent(modDirectory) || !TerrorIsSafeStartupPathComponent(language)) return "";
    std::string path = resourceDir + "/" + modDirectory + "_" + language + ".txt";
    FILE *file = fopen(path.c_str(), "rb");
    if (!file) return "";
    std::string data;
    char buffer[4096];
    size_t count;
    while ((count = fread(buffer, 1, sizeof(buffer), file)) != 0) data.append(buffer, count);
    fclose(file);
#ifdef _WIN32
    if (data.size() >= 2 && (unsigned char)data[0] == 0xff && (unsigned char)data[1] == 0xfe)
    {
        std::wstring wide;
        for (size_t i = 2; i + 1 < data.size(); i += 2)
            wide.push_back((wchar_t)((unsigned char)data[i] | ((unsigned char)data[i+1] << 8)));
        int length = WideCharToMultiByte(CP_UTF8, 0, wide.data(), (int)wide.size(), NULL, 0, NULL, NULL);
        data.resize(length);
        if (length) WideCharToMultiByte(CP_UTF8, 0, wide.data(), (int)wide.size(), &data[0], length, NULL, NULL);
    }
#endif
    // Read quoted KeyValues strings, ignoring comments and decoding escapes.
    bool match = false;
    for (size_t i = 0; i < data.size(); ++i)
    {
        if (data[i] == '/' && i+1 < data.size() && data[i+1] == '/')
        { while (i < data.size() && data[i] != '\n') ++i; continue; }
        if (data[i] != '"') continue;
        std::string value;
        bool closed = false;
        while (++i < data.size())
        {
            char c = data[i];
            if (c == '"') { closed = true; break; }
            if (c == '\\' && i+1 < data.size())
            {
                c = data[++i];
                if (c == 'n') c = '\n';
                else if (c == 't') c = '\t';
            }
            value += c;
        }
        if (!closed) return "";
        if (match) return value;
        match = value == token;
    }
    return "";
}
inline std::string TerrorStartupText(const std::string &resourceDir, const std::string &modDirectory,
                                     const std::string &language, const char *token)
{
    std::string text = TerrorReadStartupToken(resourceDir, modDirectory, language, token);
    if (text.empty()) text = TerrorReadStartupToken(resourceDir, modDirectory, "english", token);
    return text.empty() ? token : text;
}
#endif


