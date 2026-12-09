#pragma once
#include "tier1/KeyValues.h"
#include <stddef.h>

// Copyright (c) 2026 Renienawa. All rights reserved.
// L4D3: recovered TD2 tutorial bytes; the other title-data fields remain opaque.
struct TerrorTitleData2_t
{
    unsigned char reserved[24];
    unsigned char iCountZombiePanelIntro;
    unsigned char iCountZombiePanelSmoker;
    unsigned char iCountZombiePanelBoomer;
    unsigned char iCountZombiePanelHunter;
    unsigned char iCountZombiePanelSpitter;
    unsigned char iCountZombiePanelJockey;
    unsigned char iCountZombiePanelCharger;
};
#ifdef _PS4
// Source's GNU offsetof macro uses a non-constant pointer cast. The compiler
// builtin is valid for this POD layout and supports Clang's static_assert.
static_assert(__builtin_offsetof(TerrorTitleData2_t, iCountZombiePanelIntro) == 24, "Native tutorial title-data offset");
#else
static_assert(offsetof(TerrorTitleData2_t, iCountZombiePanelIntro) == 24, "Native tutorial title-data offset");
#endif
static_assert(sizeof(TerrorTitleData2_t) == 31, "Recovered TD2 tutorial prefix");

class IMatchExtTerror {
public:
    virtual KeyValues *GetAllMissions() = 0;
    virtual KeyValues *GetMapInfo(KeyValues *settings, KeyValues **mission = NULL) = 0;
    virtual KeyValues *GetMapInfoByBspName(KeyValues *settings, const char *map, KeyValues **mission = NULL) = 0;
};
#define IMATCHEXT_TERROR_INTERFACE "IMATCHEXT_TERROR_INTERFACE_001"
