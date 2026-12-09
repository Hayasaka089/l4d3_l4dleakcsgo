#ifndef TERROR_STREAMER_PRIVACY_H
#define TERROR_STREAMER_PRIVACY_H
#include "tier1/strtools.h"
#include <string.h>

// Suppress a complete message instead of risking partial redaction of paths
// containing spaces. This filters presentation, never commands or execution.
inline bool TerrorConsoleContainsPrivateData(const char *text)
{
    if (!text) return false;
    const char *sensitive[] = { "password", "passwd", "rcon", "token", "authorization", "bearer ", "api_key", "apikey", "secret", "steam_", "steamid", "xuid", "connect ", "ip address", "public ip", "userid", "networkid" };
    for (const char *p = text; *p; ++p)
    {
        if (V_isalpha(p[0]) && p[1] == ':' && (p[2] == '/' || p[2] == '\\')) return true;
        if ((p[0] == '\\' && p[1] == '\\') ||
            (!strncmp(p, "/home/", 6)) || (!strncmp(p, "/Users/", 7))) return true;
        for (unsigned key = 0; key < sizeof(sensitive)/sizeof(sensitive[0]); ++key)
        {
            const char *a = p, *b = sensitive[key];
            while (*a && *b && tolower((unsigned char)*a) == *b) { ++a; ++b; }
            if (!*b) return true;
        }
        // IPv4 and colon-delimited IPv6/address endpoints; conservative hiding.
        if (V_isdigit(*p))
        {
            int dots = 0, colons = 0, digits = 0;
            for (const char *q = p; *q && (V_isxdigit(*q) || *q == '.' || *q == ':'); ++q)
            { dots += *q == '.'; colons += *q == ':'; digits += V_isdigit(*q) != 0; }
            if ((dots >= 3 || colons >= 2) && digits) return true;
            int count = 0; while (V_isdigit(p[count])) ++count;
            if (count >= 17) return true;
        }
    }
    return false;
}
#endif
