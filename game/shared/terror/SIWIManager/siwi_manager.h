#ifndef SIWI_MANAGER_H
#define SIWI_MANAGER_H
#ifdef _WIN32
#pragma once
#endif

// Shared data-driven classes; script registration and callbacks are server-only.
enum SIWIType_t
{
    SIWI_GUN = 0,
    SIWI_ITEM,
    SIWI_THROWABLE,
    SIWI_CLAW,
    SIWI_TYPE_COUNT
};

const char *SIWI_GetNativeClassname( SIWIType_t type );
bool SIWI_IsValidName( const char *name );
class IFileSystem;
bool SIWI_FindCustomWeaponScript( IFileSystem *fileSystem, const char *name, char *path, int pathSize );
bool SIWI_WeaponScriptExists( IFileSystem *fileSystem, const char *name );

#ifndef CLIENT_DLL
class CBaseEntity;
class CTerrorWeapon;
class IEntityFactory;

void SIWI_InitScripts();
void SIWI_ShutdownScripts();
bool SIWI_IsRegistered( const char *name );
bool SIWI_IsRegisteredClaw( const char *name );
int SIWI_CompleteGive( const char *command, const char *partial, char commands[ COMMAND_COMPLETION_MAXITEMS ][ COMMAND_COMPLETION_ITEM_LENGTH ], int count );
void SIWI_RemoveEntityFactory( const char *name, IEntityFactory *factory );
void SIWI_QueueEvent( CTerrorWeapon *weapon, const char *event,
                     CBaseEntity *owner, CBaseEntity *subject = NULL );
void SIWI_QueueNamedEvent( const char *name, const char *event,
                          CBaseEntity *weapon, CBaseEntity *owner,
                          CBaseEntity *subject, const Vector &position );
#endif
#endif
