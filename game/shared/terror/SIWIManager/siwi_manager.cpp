#include "cbase.h"
#include "siwi_manager.h"
#include "weapons/TerrorWeapon.h"
#include "ammodef.h"
#include "filesystem.h"
#ifndef CLIENT_DLL
#include "siwi_npc.h"
#include "siwi_infected.h"
#include "gamerules.h"
#include "igamesystem.h"
#include "util.h"
#include "utldict.h"
#include "utlvector.h"
#include "vscript_shared.h"
#include "vscript_server.h"
#endif

const char *SIWI_GetNativeClassname( SIWIType_t type )
{
    static const char *const names[] = { "weapon_siwi_gun", "weapon_siwi_item", "weapon_siwi_throwable", "weapon_siwi_infected_claw" };
    return type >= 0 && type < SIWI_TYPE_COUNT ? names[type] : NULL;
}

bool SIWI_IsValidName( const char *name )
{
    if ( !name || Q_strncmp( name, "weapon_", 7 ) ||
         Q_strlen( name ) <= 7 || Q_strlen( name ) >= MAX_WEAPON_STRING )
        return false;
    for ( const char *p = name; *p; ++p )
        if ( !( *p >= 'a' && *p <= 'z' ) && !( *p >= '0' && *p <= '9' ) && *p != '_' )
            return false;
    return true;
}

bool SIWI_FindCustomWeaponScript( IFileSystem *fileSystem, const char *name, char *path, int pathSize )
{
    if ( !SIWI_IsValidName( name ) )
        return false;

    Q_snprintf( path, pathSize, "scripts/custom_weapons/%s.txt", name );
    return fileSystem->FileExists( path, "GAME" );
}

bool SIWI_WeaponScriptExists( IFileSystem *fileSystem, const char *name )
{
    if ( !SIWI_IsValidName( name ) )
        return false;

    char path[MAX_PATH];
    Q_snprintf( path, sizeof( path ), "scripts/%s.txt", name );
    return fileSystem->FileExists( path, "GAME" ) ||
        SIWI_FindCustomWeaponScript( fileSystem, name, path, sizeof( path ) );
}

#ifndef CLIENT_DLL
namespace
{
	// Resource budget, not a retail class ID limit.
	const int MAX_SIWI_DEFINITIONS = 2048;
	const int MAX_SIWI_PENDING_EVENTS = 1024;

	struct SIWIDefinition_t
	{
		SIWIType_t type;
		IEntityFactory *factory;
	};

	struct SIWIEvent_t
	{
		char classname[MAX_WEAPON_STRING];
		char event[64]; // copied: scripted ability names are not static strings
		EHANDLE weapon;
		EHANDLE owner;
		EHANDLE subject;
		Vector position;
	};


	class CSIWIManager : public CAutoGameSystemPerFrame
	{
	public:
		CSIWIManager() : CAutoGameSystemPerFrame( "SIWIManager" ),
			m_bRegistering( false ), m_bOverflowReported( false ) {}

		bool Register( const char *classname, const char *base, const char *claw );
		const SIWIDefinition_t *Find( const char *classname );
		void Queue( const char *name, const char *event, CBaseEntity *weapon,
                    CBaseEntity *owner, CBaseEntity *subject, const Vector &position );
		void FrameUpdatePostEntityThink() OVERRIDE;
		void Clear();
        int CompleteGive( const char *command, const char *partial, char commands[ COMMAND_COMPLETION_MAXITEMS ][ COMMAND_COMPLETION_ITEM_LENGTH ], int count );
		void SetRegistering( bool value ) { m_bRegistering = value; }

	private:
		CUtlDict<SIWIDefinition_t, int> m_Definitions;
		CUtlVector<SIWIEvent_t> m_PendingEvents;
		bool m_bRegistering;
		bool m_bOverflowReported;
	};

	CSIWIManager s_Manager;

	bool ScriptRegisterEntity( const char *classname, const char *base, const char *claw )
	{
		return s_Manager.Register( classname, base, claw );
	}
}

const SIWIDefinition_t *CSIWIManager::Find( const char *classname )
{
	if ( !classname || !classname[0] )
		return NULL;
	const int index = m_Definitions.Find( classname );
	return index == m_Definitions.InvalidIndex() ? NULL : &m_Definitions[index];
}

bool CSIWIManager::Register( const char *classname, const char *base, const char *claw )
{
	if ( !m_bRegistering || !CBaseEntity::IsPrecacheAllowed() )
	{
		Warning( "SIWI: registration is only allowed during siwi_register at map startup.\n" );
		return false;
	}
	const bool actor = base && ( !Q_strcmp( base, "nextbot" ) || !Q_strcmp( base, "npc" ) );
	const bool infected = base && !Q_strcmp( base, "infected" );
	if ( !base || !( infected ? SIWI_IsInfectedName( classname ) : actor ? SIWI_IsActorName( classname ) : SIWI_IsValidName( classname ) ) )
	{
		Warning( "SIWI: invalid weapon classname or family.\n" );
		return false;
	}
	if ( Find( classname ) || CanCreateEntityClass( classname ) ||
	     m_Definitions.Count() >= MAX_SIWI_DEFINITIONS )
	{
		Warning( "SIWI: duplicate classname or definition limit: %s\n", classname );
		return false;
	}
	if ( infected )
	{
		if ( !SIWI_LoadInfectedDefinition( classname, claw ) )
			return false;
		SIWIDefinition_t definition;
		definition.type = SIWI_TYPE_COUNT;
		definition.factory = NULL; // Player bots must be allocated through the native player factory.
		m_Definitions.Insert( classname, definition );
		return true;
	}
	if ( actor )
	{
		IEntityFactory *factory = EntityFactoryDictionary()->FindFactory( "siwi_actor" );
		if ( !factory || !SIWI_LoadActorDefinition( classname ) )
			return false;
		SIWIDefinition_t definition;
		definition.type = SIWI_TYPE_COUNT; // actor, never interpreted as a weapon family
		definition.factory = factory;
		EntityFactoryDictionary()->InstallFactory( factory, classname );
		CBaseEntity *probe = CreateEntityByName( classname );
		if ( !probe )
		{
			SIWI_RemoveEntityFactory( classname, factory );
			return false;
		}
		probe->Precache();
		UTIL_RemoveImmediate( probe );
		m_Definitions.Insert( classname, definition );
		DevMsg( "SIWI: registered actor %s -> %s\n", classname, base );
		return true;
	}
    SIWIType_t type;
    if ( !Q_strcmp( base, "gun" ) )
        type = SIWI_GUN;
    else if ( !Q_strcmp( base, "item" ) || !Q_strcmp( base, "healing" ) || !Q_strcmp( base, "support" ) )
        type = SIWI_ITEM;
    else if ( !Q_strcmp( base, "throwable" ) )
        type = SIWI_THROWABLE;
    else if ( !Q_strcmp( base, "claw" ) )
        type = SIWI_CLAW;
    else
    {
        Warning( "SIWI: unsupported type %s.\n", base );
        return false;
    }
    IEntityFactory *factory = EntityFactoryDictionary()->FindFactory( SIWI_GetNativeClassname( type ) );
    if ( !factory )
        return false;

	WEAPON_FILE_INFO_HANDLE handle = GetInvalidWeaponInfoHandle();
	if ( !ReadWeaponDataFromFileForSlot( filesystem, classname, &handle,
	    g_pGameRules ? g_pGameRules->GetEncryptionKey() : NULL ) || handle == GetInvalidWeaponInfoHandle() )
		return false;
	const CTerrorWeaponInfo &info = *static_cast<CTerrorWeaponInfo *>( GetFileWeaponInfoFromHandle( handle ) );
    const char *world = info.GetWorldModel();
    const char *view = info.szViewModel;
    const bool validSlot = type == SIWI_GUN ? ( info.iSlot == 0 || info.iSlot == 1 ) :
        type == SIWI_THROWABLE ? info.iSlot == 2 : type == SIWI_CLAW ? info.iSlot == 0 : ( info.iSlot == 3 || info.iSlot == 4 );
    const CSWeaponType weaponType = info.GetWeaponType();
    const bool validGunType = weaponType == WEAPONTYPE_PISTOL ||
        weaponType == WEAPONTYPE_SUBMACHINEGUN || weaponType == WEAPONTYPE_RIFLE ||
        weaponType == WEAPONTYPE_SHOTGUN || weaponType == WEAPONTYPE_SNIPER_RIFLE ||
        weaponType == WEAPONTYPE_MACHINEGUN;
    if ( !info.bParsedScript || !validSlot || !world || !world[0] || !view || !view[0] ||
         !filesystem->FileExists( world, "GAME" ) ||
         !filesystem->FileExists( view, "GAME" ) ||
         ( type == SIWI_GUN && ( !validGunType || info.iAmmoType < 0 ||
             info.m_iBullets <= 0 || info.iMaxClip1 <= 0 || info.iMaxClip1 > 254 ) ) ||
         ( type == SIWI_THROWABLE && ( weaponType != WEAPONTYPE_GRENADE || info.iAmmoType < 0 ) ) ||
         ( type == SIWI_CLAW && weaponType != WEAPONTYPE_CLAW ) ||
         ( type == SIWI_THROWABLE && info.m_SIWI.projectileModel[0] &&
           !filesystem->FileExists( info.m_SIWI.projectileModel, "GAME" ) ) )
    {
        Warning( "SIWI: invalid script or missing assets for %s.\n", classname );
        return false;
    }
    SIWIDefinition_t definition;
    definition.type = type;
    definition.factory = factory;

    EntityFactoryDictionary()->InstallFactory( factory, classname );
    CBaseEntity *probe = CreateEntityByName( classname );
    if ( !probe )
    {
        SIWI_RemoveEntityFactory( classname, factory );
        return false;
    }
    probe->Precache();
    UTIL_RemoveImmediate( probe );
    m_Definitions.Insert( classname, definition );
	DevMsg( "SIWI: registered %s -> %s\n", classname, base );
	return true;
}

void CSIWIManager::Queue( const char *name, const char *event, CBaseEntity *weapon,
                          CBaseEntity *owner, CBaseEntity *subject, const Vector &position )
{
	if ( !g_pScriptVM || !Find( name ) )
		return;
	if ( m_PendingEvents.Count() >= MAX_SIWI_PENDING_EVENTS )
	{
		if ( !m_bOverflowReported )
			Warning( "SIWI: pending event limit reached; dropping excess events.\n" );
		m_bOverflowReported = true;
		return;
	}
	SIWIEvent_t pending;
	Q_strncpy( pending.classname, name, sizeof( pending.classname ) );
	Q_strncpy( pending.event, event, sizeof( pending.event ) );
	pending.weapon = weapon;
	pending.owner = owner;
	pending.subject = subject;
    pending.position = position;
	m_PendingEvents.AddToTail( pending );
}

void CSIWIManager::FrameUpdatePostEntityThink()
{
	if ( !m_PendingEvents.Count() )
		return;
	CUtlVector<SIWIEvent_t> pending;
	pending.Swap( m_PendingEvents );
	IScriptVM *vm = g_pScriptVM;
	if ( !vm )
		return;
	HSCRIPT dispatch = vm->LookupFunction( "__SIWI_Dispatch" );
	if ( !dispatch )
		return;
	for ( int i = 0; i < pending.Count() && g_pScriptVM == vm; ++i )
	{
        const SIWIEvent_t &item = pending[i];
        CBaseEntity *weapon = item.weapon.Get();
        CBaseEntity *owner = item.owner.Get();
        CBaseEntity *subject = item.subject.Get();
        ScriptVariant_t args[] = {
			ScriptVariant_t( item.classname ), ScriptVariant_t( item.event ),
			ScriptVariant_t( ToHScript( weapon && !weapon->IsMarkedForDeletion() ? weapon : NULL ) ),
			ScriptVariant_t( ToHScript( owner && !owner->IsMarkedForDeletion() ? owner : NULL ) ),
			ScriptVariant_t( ToHScript( subject && !subject->IsMarkedForDeletion() ? subject : NULL ) ),
            ScriptVariant_t( item.position )
		};
		vm->ExecuteFunction( dispatch, args, ARRAYSIZE( args ), NULL, NULL, true );
	}
	if ( g_pScriptVM == vm )
		vm->ReleaseFunction( dispatch );
}

void CSIWIManager::Clear()
{
	m_bRegistering = false;
	m_bOverflowReported = false;
	m_PendingEvents.Purge();
	FOR_EACH_DICT( m_Definitions, i )
		if ( m_Definitions[i].factory )
			SIWI_RemoveEntityFactory( m_Definitions.GetElementName( i ), m_Definitions[i].factory );
	m_Definitions.Purge();
	SIWI_ClearActorDefinitions();
	SIWI_ClearInfectedDefinitions();
}

int CSIWIManager::CompleteGive( const char *command, const char *partial, char commands[ COMMAND_COMPLETION_MAXITEMS ][ COMMAND_COMPLETION_ITEM_LENGTH ], int count )
{
    const int length = Q_strlen( partial );
    for ( int i = m_Definitions.First(); i != m_Definitions.InvalidIndex() && count < COMMAND_COMPLETION_MAXITEMS; i = m_Definitions.Next( i ) )
    {
        if ( m_Definitions[i].type >= SIWI_TYPE_COUNT )
            continue;
        const char *name = m_Definitions.GetElementName( i );
        const char *alias = name + 7;
        const char *match = !Q_strnicmp( alias, partial, length ) ? alias :
                            !Q_strnicmp( name, partial, length ) ? name : NULL;
        if ( match )
            Q_snprintf( commands[count++], COMMAND_COMPLETION_ITEM_LENGTH, "%s %s", command, match );
    }
    return count;
}
int SIWI_CompleteGive( const char *command, const char *partial, char commands[ COMMAND_COMPLETION_MAXITEMS ][ COMMAND_COMPLETION_ITEM_LENGTH ], int count )
{
    return s_Manager.CompleteGive( command, partial, commands, count );
}

bool SIWI_IsRegistered( const char *classname )
{
	return s_Manager.Find( classname ) != NULL;
}

bool SIWI_IsRegisteredClaw( const char *name )
{
    if ( !name || !name[0] ) return false;
    const SIWIDefinition_t *def = s_Manager.Find( name );
    return def && def->type == SIWI_CLAW;
}

void SIWI_QueueNamedEvent( const char *name, const char *event, CBaseEntity *weapon,
                          CBaseEntity *owner, CBaseEntity *subject, const Vector &position )
{
    s_Manager.Queue( name, event, weapon, owner, subject, position );
}

void SIWI_QueueEvent( CTerrorWeapon *weapon, const char *event,
                      CBaseEntity *owner, CBaseEntity *subject )
{
    if ( weapon )
        SIWI_QueueNamedEvent( weapon->GetSIWIScriptName(), event, weapon, owner, subject,
                              subject ? subject->GetAbsOrigin() : weapon->GetAbsOrigin() );
}

void SIWI_InitScripts()
{
	if ( !g_pScriptVM || g_pScriptVM->GetLanguage() != SL_SQUIRREL )
		return;
	ScriptRegisterFunctionNamed( g_pScriptVM, ScriptRegisterEntity,
	    "__SIWI_RegisterEntity", "Register a data-driven SIWI classname during map startup." );
	SIWI_RegisterActorScriptFunctions();
	SIWI_RegisterInfectedScriptFunctions();
	s_Manager.SetRegistering( true );
	if ( VScriptServerRunScript( "siwi/siwi_manager", false ) )
	{
		VScriptServerRunScript( "siwi_register", false );
		VScriptServerRunAddonScripts( "siwi_register_addon", NULL );
	}
	s_Manager.SetRegistering( false );
}

void SIWI_ShutdownScripts()
{
	s_Manager.Clear();
}
#endif
