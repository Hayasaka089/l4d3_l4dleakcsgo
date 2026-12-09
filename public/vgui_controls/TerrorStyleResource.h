// Style roots mirror the game tree; only UI reads are redirected.
#pragma once
#include "filesystem.h"
#include "tier1/convar.h"
#include "tier1/strtools.h"
#include "tier1/utlvector.h"
#include "tier1/utlstring.h"

inline const char *TerrorStyleRootName( int style )
{
    switch ( style )
    {
    case 1: return "l4d1";
    case 2: return "l4d2";
    case 3: return "arcade";
    default: return NULL;
    }
}

inline bool ResolveTerrorStyleResource( IFileSystem *fs, const char *file, const char *pathID,
                                       char *out, int outSize )
{
    ConVarRef style( "ui_style_l4d", true );
    const char *root = style.IsValid() ? TerrorStyleRootName( style.GetInt() ) : NULL;
    if ( !fs || !file || !root || !out || outSize <= 0 ) return false;
    char canonical[MAX_PATH];
    if ( V_strlen( file ) >= sizeof( canonical ) ) return false;
    V_strncpy( canonical, file, sizeof( canonical ) );
    V_FixSlashes( canonical, '/' );
    if ( !V_RemoveDotSlashes( canonical, '/' ) ) return false;
    if ( V_stristr( canonical, "../" ) || !V_strnicmp( canonical, "resource/hudstyles/", 19 ) ) return false;
    const char *ext = V_GetFileExtension( canonical );
    // Only UI scripts are eligible. Never shadow gameplay weapon/entity scripts.
    const bool uiResource = !V_strnicmp( canonical, "resource/", 9 ) && ext && !V_stricmp( ext, "res" );
    const bool uiScript = !V_stricmp( canonical, "scripts/HudLayout.res" ) ||
                          !V_stricmp( canonical, "scripts/HudAnimations.txt" ) ||
                          !V_stricmp( canonical, "scripts/hud_textures.txt" );
    if ( !uiResource && !uiScript ) return false;
    if ( V_strlen( "resource/hudstyles/" ) + V_strlen( root ) + 1 + V_strlen( canonical ) >= outSize ) return false;
    V_snprintf( out, outSize, "resource/hudstyles/%s/%s", root, canonical );
    const char *search = pathID ? pathID : "GAME";
    if ( !fs->FileExists( out, search ) ) return false;
    CUtlVector<CUtlString> matches;
    fs->FindFileAbsoluteList( matches, canonical, search );
    FOR_EACH_VEC( matches, i )
    {
        char path[MAX_FILEPATH];
        V_strncpy( path, matches[i].String(), sizeof( path ) );
        V_FixSlashes( path, '/' );
        if ( V_stristr( path, "/addons/" ) ) return false;
    }
    return true;
}
