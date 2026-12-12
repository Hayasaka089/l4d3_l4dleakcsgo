#ifndef SIWI_INFO_H
#define SIWI_INFO_H
#ifdef _WIN32
#pragma once
#endif

class KeyValues;

// Additional fields in the SIWI block of an ordinary WeaponData script.
struct SIWIInfo_t
{
    SIWIInfo_t();
    void Parse( KeyValues *keys );

    float useDuration;
    float healAmount;
    bool consume;
    bool holdToUse;
    bool fullAuto;
    float fuseTime;
    char projectileModel[128];

    // Melee-style named activity overrides. Resolve after activity registration.
    char animationProfile[24];
    enum { MAX_ANIMATION_OVERRIDES = 64 };
    struct AnimationOverride { char group[16], from[64], to[64]; };
    int animationCount;
    AnimationOverride animations[MAX_ANIMATION_OVERRIDES];
    int ResolveAnimation( const char *group, const char *from, int fallback ) const;
    int TranslateAnimation( const char *group, int from, int fallback ) const;
};
#endif
