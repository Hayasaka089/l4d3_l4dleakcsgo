#include "cbase.h"
#include "siwi_sounds.h"
#include "soundchars.h"
#include "soundemittersystem/isoundemittersystembase.h"

#include "tier0/memdbgon.h"

#ifndef CLIENT_DLL
namespace
{
bool IsCustomSound( int index )
{
    static const char directory[] = "scripts/custom_sounds/";
    char path[MAX_PATH];
    Q_strncpy( path, soundemitterbase->GetSourceFileForSound( index ), sizeof( path ) );
    Q_FixSlashes( path, '/' );
    return !Q_strnicmp( path, directory, sizeof( directory ) - 1 );
}

bool UsesOnlyWaves( CSoundParametersInternal &params )
{
    const int count = params.NumSoundNames();
    for ( int i = 0; i < count; ++i )
    {
        const char *wave = soundemitterbase->GetWaveName( params.GetSoundNames()[i].symbol );
        const char *extension = wave ? Q_GetFileExtension( PSkipSoundChars( wave ) ) : NULL;
        if ( !extension || Q_stricmp( extension, "wav" ) )
            return false;
    }
    return count > 0;
}
}
#endif

void SIWI_PrecacheSoundScripts()
{
#ifndef CLIENT_DLL
    int precached = 0;
    for ( int index = soundemitterbase->First(); index != soundemitterbase->InvalidIndex();
          index = soundemitterbase->Next( index ) )
    {
        if ( !IsCustomSound( index ) )
            continue;

        const char *name = soundemitterbase->GetSoundName( index );
        CSoundParametersInternal *params = soundemitterbase->InternalGetParametersForSound( index );
        if ( params && UsesOnlyWaves( *params ) )
        {
            CBaseEntity::PrecacheScriptSound( name );
            ++precached;
        }
        else
        {
            Warning( "SIWI: %s must use WAV samples for precaching.\n", name );
        }
    }
    if ( precached )
        DevMsg( "SIWI: precached %d custom sound events.\n", precached );
#endif
}
