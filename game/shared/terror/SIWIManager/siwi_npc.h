#ifndef SIWI_NPC_H
#define SIWI_NPC_H
#ifdef _WIN32
#pragma once
#endif

#ifndef CLIENT_DLL
class CBaseEntity;
class Vector;

// NPC actors use the native NextBot network class, not retail player class IDs.
bool SIWI_IsActorName( const char *name );
bool SIWI_LoadActorDefinition( const char *name );
void SIWI_ClearActorDefinitions();
void SIWI_RegisterActorScriptFunctions();
#endif

#endif
