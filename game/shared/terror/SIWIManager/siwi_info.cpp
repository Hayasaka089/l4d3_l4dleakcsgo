#include "cbase.h"
#include "siwi_info.h"
#include "KeyValues.h"
#include "activitylist.h"

SIWIInfo_t::SIWIInfo_t()
{
    useDuration = 1.0f;
    healAmount = 0.0f;
    consume = true;
    holdToUse = false;
    fullAuto = true;
    fuseTime = 3.0f;
    projectileModel[0] = 0;
    animationProfile[0] = 0;
    animationCount = 0;
    Q_memset( animations, 0, sizeof( animations ) );
}

static float ReadBoundedFloat( KeyValues *keys, const char *name,
                               float fallback, float low, float high )
{
    const float value = keys->GetFloat( name, fallback );
    return IsFinite( value ) ? clamp( value, low, high ) : fallback;
}

void SIWIInfo_t::Parse( KeyValues *keys )
{
    *this = SIWIInfo_t();
    if ( !keys )
        return;
    useDuration = ReadBoundedFloat( keys, "UseDuration", useDuration, 0.1f, 60.0f );
    healAmount = ReadBoundedFloat( keys, "HealAmount", healAmount, 0.0f, 1000.0f );
    consume = keys->GetBool( "Consume", consume );
    holdToUse = keys->GetBool( "HoldToUse", holdToUse );
    fuseTime = ReadBoundedFloat( keys, "FuseTime", fuseTime, 0.1f, 60.0f );
    Q_strncpy( projectileModel, keys->GetString( "ProjectileModel", "" ),
               sizeof( projectileModel ) );
    Q_strncpy( animationProfile, keys->GetString( "AnimationProfile", "" ), sizeof( animationProfile ) );
    KeyValues *maps = keys->FindKey( "Animations" );
    if ( !maps ) return;
    for ( KeyValues *group = maps->GetFirstTrueSubKey(); group; group = group->GetNextTrueSubKey() )
    {
        for ( KeyValues *entry = group->GetFirstValue(); entry; entry = entry->GetNextValue() )
        {
            if ( animationCount >= MAX_ANIMATION_OVERRIDES )
            {
                Warning( "SIWI: too many animation overrides in one weapon script\n" );
                return;
            }
            const char *from = entry->GetName(), *to = entry->GetString();
            if ( !from[0] || !to[0] || Q_strlen( group->GetName() ) >= sizeof( animations[0].group ) ||
                 Q_strlen( from ) >= sizeof( animations[0].from ) || Q_strlen( to ) >= sizeof( animations[0].to ) )
                continue;
            AnimationOverride &map = animations[animationCount++];
            Q_strncpy( map.group, group->GetName(), sizeof( map.group ) );
            Q_strncpy( map.from, from, sizeof( map.from ) );
            Q_strncpy( map.to, to, sizeof( map.to ) );
        }
    }
}

int SIWIInfo_t::ResolveAnimation( const char *group, const char *from, int fallback ) const
{
    if ( !from ) return fallback;
    for ( int i = 0; i < animationCount; ++i )
    {
        const AnimationOverride &map = animations[i];
        if ( Q_stricmp( group, map.group ) || Q_stricmp( from, map.from ) )
            continue;
        if ( !Q_stricmp( map.to, "ACT_INVALID" ) )
            return ACT_INVALID;
        const int activity = ActivityList_IndexForName( map.to );
        return activity >= 0 ? activity : fallback;
    }
    return fallback;
}

int SIWIInfo_t::TranslateAnimation( const char *group, int from, int fallback ) const
{
    return animationCount ? ResolveAnimation( group, ActivityList_NameForIndex( from ), fallback ) : fallback;
}
