//===== Copyright (c) Valve Corporation, All rights reserved. ======//
//
// Purpose: 
//
// $NoKeywords: $
//==================================================================//

#if defined( _WIN32 ) && !defined( _X360 )
#undef PROTECTED_THINGS_ENABLE
#include <windows.h>
#endif
#include "quakedef.h" // for max_ospath
#include <stdlib.h>
#include <assert.h>
#include "filesystem.h"
#include "bitmap/tgawriter.h"
#include <tier2/tier2.h>
#include "filesystem_init.h"
#include "keyvalues.h"
#include "host.h"
#include "filesystem_engine.h"
#ifdef TERROR
#include "vpklib/packedstore.h"
#ifdef TERROR
#include "../vpklib/packedstore_internal.h"
#endif
#include "l4d2_addon_paths.h"
#include "tier1/fmtstr.h"
#include "vstdlib/ikeyvaluessystem.h"
#include "server.h"
#include "materialsystem/imaterialsystem.h"
#include "matchmaking/imatchframework.h"
#include "matchmaking/imatchnetworkmsg.h"
#include "matchmaking/left4dead/imatchext_l4d.h"
#if !defined(SWDS) && !defined(DEDICATED)
#include "client.h"
#include "cdll_engine_int.h"
#include "cdll_int.h"
#include "sound.h"
#endif
extern IFileSystem *g_pFileSystem;
static void ReapplyAddonSession();
static void AddonRestrictionChanged(IConVar *, const char *, float)
{
	if (g_pFileSystem) ReapplyAddonSession();
}
static ConVar sv_allow_client_addons("sv_allow_client_addons", "1", FCVAR_REPLICATED | FCVAR_NOTIFY,
	"Server allows client replacement addons. Custom campaigns remain available.", AddonRestrictionChanged);
#endif

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

#define ADDONLIST_FILENAME			"addonlist.txt"
#define ADDONS_DIRNAME				"addons"

IFileSystem *g_pFileSystem = NULL;

// This comes is in filesystem_init.cpp
extern KeyValues* ReadKeyValuesFile( const char *pFilename );

void fs_whitelist_spew_flags_changefn( IConVar *pConVar, const char *pOldValue, float flOldValue )
{
	if ( g_pFileSystem )
	{
		ConVarRef var( pConVar );
		g_pFileSystem->SetWhitelistSpewFlags( var.GetInt() );
	}
}

#if defined( _DEBUG )
ConVar fs_whitelist_spew_flags( "fs_whitelist_spew_flags", "0", 0,
	"Set whitelist spew flags to a combination of these values:\n"
	"   0x0001 - list files as they are added to the CRC tracker\n"
	"   0x0002 - show files the filesystem is telling the engine to reload\n"
	"   0x0004 - show files the filesystem is NOT telling the engine to reload",
	fs_whitelist_spew_flags_changefn );
#endif

CON_COMMAND( path, "Show the engine filesystem path." )
{
	if( g_pFileSystem )
	{
		g_pFileSystem->PrintSearchPaths();
	}
}

CON_COMMAND( fs_printopenfiles, "Show all files currently opened by the engine." )
{
	if( g_pFileSystem )
	{
		g_pFileSystem->PrintOpenedFiles();
	}
}

CON_COMMAND( fs_warning_level, "Set the filesystem warning level." )
{
	if( args.ArgC() != 2 )
	{
		Warning( "\"fs_warning_level n\" where n is one of:\n" );
		Warning( "\t0:\tFILESYSTEM_WARNING_QUIET\n" );
		Warning( "\t1:\tFILESYSTEM_WARNING_REPORTUNCLOSED\n" );
		Warning( "\t2:\tFILESYSTEM_WARNING_REPORTUSAGE\n" );
		Warning( "\t3:\tFILESYSTEM_WARNING_REPORTALLACCESSES\n" );
		Warning( "\t4:\tFILESYSTEM_WARNING_REPORTALLACCESSES_READ\n" );
		Warning( "\t5:\tFILESYSTEM_WARNING_REPORTALLACCESSES_READWRITE\n" );
		Warning( "\t6:\tFILESYSTEM_WARNING_REPORTALLACCESSES_ASYNC\n" );
		return;
	}

	int level = atoi( args[ 1 ] );
	switch( level )
	{
	case FILESYSTEM_WARNING_QUIET:
		Warning( "fs_warning_level = FILESYSTEM_WARNING_QUIET\n" );
		break;
	case FILESYSTEM_WARNING_REPORTUNCLOSED:
		Warning( "fs_warning_level = FILESYSTEM_WARNING_REPORTUNCLOSED\n" );
		break;
	case FILESYSTEM_WARNING_REPORTUSAGE:
		Warning( "fs_warning_level = FILESYSTEM_WARNING_REPORTUSAGE\n" );
		break;
	case FILESYSTEM_WARNING_REPORTALLACCESSES:
		Warning( "fs_warning_level = FILESYSTEM_WARNING_REPORTALLACCESSES\n" );
		break;
	case FILESYSTEM_WARNING_REPORTALLACCESSES_READ:
		Warning( "fs_warning_level = FILESYSTEM_WARNING_REPORTALLACCESSES_READ\n" );
		break;
	case FILESYSTEM_WARNING_REPORTALLACCESSES_READWRITE:
		Warning( "fs_warning_level = FILESYSTEM_WARNING_REPORTALLACCESSES_READWRITE\n" );
		break;
	case FILESYSTEM_WARNING_REPORTALLACCESSES_ASYNC:
		Warning( "fs_warning_level = FILESYSTEM_WARNING_REPORTALLACCESSES_ASYNC\n" );
		break;

	default:
		Warning( "fs_warning_level = UNKNOWN!!!!!!!\n" );
		return;
		break;
	}
	g_pFileSystem->SetWarningLevel( ( FileWarningLevel_t )level );
}


//-----------------------------------------------------------------------------
// Purpose: Wrap Sys_LoadModule() with a filesystem GetLocalCopy() call to
//			ensure have the file to load when running Steam.
//-----------------------------------------------------------------------------
CSysModule *FileSystem_LoadModule(const char *path)
{
	if ( g_pFileSystem )
		return g_pFileSystem->LoadModule( path );
	else
		return Sys_LoadModule(path);
}

//-----------------------------------------------------------------------------
// Purpose: Provided for symmetry sake with FileSystem_LoadModule()...
//-----------------------------------------------------------------------------
void FileSystem_UnloadModule(CSysModule *pModule)
{
	Sys_UnloadModule(pModule);
}


void FileSystem_SetWhitelistSpewFlags()
{
#if defined( _DEBUG )
	if ( !g_pFileSystem )
	{
		Assert( !"FileSystem_InitSpewFlags - no filesystem." );
		return;
	}
	
	g_pFileSystem->SetWhitelistSpewFlags( fs_whitelist_spew_flags.GetInt() );
#endif
}

CON_COMMAND( fs_syncdvddevcache, "Force the 360 to get updated files that are in your p4 changelist(s) from the host PC when running with -dvddev." )
{
	if( g_pFileSystem )
	{
		g_pFileSystem->SyncDvdDevCache();
	}
}

//---------------------------------------------------------------------------------------------------------------------
// Loads the optional addonlist.txt file which lives in the same location as gameinfo.txt and defines additional search
// paths for content add-ons to mods.
//---------------------------------------------------------------------------------------------------------------------
bool LoadAddonListFile( const char *pDirectoryName, KeyValues *&pAddons )
{
	char addoninfoFilename[MAX_PATH];

	V_snprintf( addoninfoFilename, sizeof( addoninfoFilename), "%s%s", pDirectoryName, ADDONLIST_FILENAME );
	pAddons = ReadKeyValuesFile( addoninfoFilename );

	return ( pAddons != NULL );
}

//---------------------------------------------------------------------------------------------------------------------
// Copies any addons staged under <STEAMDIR>\steamapps\SourceMods\addons\<APPID> to the addons directory
//---------------------------------------------------------------------------------------------------------------------
void CopyStagedAddons( IFileSystem *pFileSystem, const char *pModPath )
{
#if (defined( PLATFORM_WINDOWS ) && !defined( _X360 )  ) || defined( PLATFORM_OSX )

#ifdef IS_WINDOWS_PC
	HKEY hKey;

	// Find the Steam installation path in the registry
	if ( ERROR_SUCCESS == RegOpenKeyEx( HKEY_CURRENT_USER, "Software\\Valve\\Steam", 0, KEY_READ, &hKey) )
	{
		DWORD nReadLength = MAX_PATH;
		char szAddonInstallPath[MAX_PATH];

		if ( ERROR_SUCCESS == RegQueryValueEx( hKey, "SourceModInstallPath", NULL, NULL, (LPBYTE)szAddonInstallPath,  &nReadLength ) )
		{
#else
	{
		{
			char szAddonInstallPath[MAX_PATH];
			char *pszHomeDir = getenv("HOME");
			V_snprintf( szAddonInstallPath, sizeof(szAddonInstallPath), "%s/Library/Application Support/Steam/SteamApps/sourcemods", pszHomeDir );			
#endif
			char szAddonsWildcard[MAX_PATH];
			FileFindHandle_t findHandleDir;
			
			//
			// Loop through the .vpk files in the staged location 
			//
			CUtlVector< CUtlString > vecAddonVPKs;
			V_snprintf( szAddonsWildcard, sizeof( szAddonsWildcard ), "%s%c%s%c%i%c%s", szAddonInstallPath, CORRECT_PATH_SEPARATOR, ADDONS_DIRNAME, 
						CORRECT_PATH_SEPARATOR, GetSteamAppID(), CORRECT_PATH_SEPARATOR, "*.vpk" );
			const char *pFileName = pFileSystem->FindFirst( szAddonsWildcard, &findHandleDir );

			while ( pFileName )
			{	
				char szSrcVPKPath[MAX_PATH];

				V_snprintf( szSrcVPKPath, sizeof( szSrcVPKPath), "%s%c%s%c%i%c%s", szAddonInstallPath, CORRECT_PATH_SEPARATOR, ADDONS_DIRNAME, 
							CORRECT_PATH_SEPARATOR, GetSteamAppID(), CORRECT_PATH_SEPARATOR, pFileName);
				vecAddonVPKs.AddToTail( CUtlString( szSrcVPKPath ) );
				pFileName = pFileSystem->FindNext( findHandleDir );
			}

			pFileSystem->FindClose( findHandleDir );

			//
			// Copy each of the VPKs to the addons directory
			//
			FOR_EACH_VEC( vecAddonVPKs, i )
			{
				char szDestPath[MAX_PATH];

				V_snprintf( szDestPath, sizeof( szDestPath ),"%s%s%c%s", pModPath, ADDONS_DIRNAME, CORRECT_PATH_SEPARATOR, V_UnqualifiedFileName( vecAddonVPKs[i] ) );
				pFileSystem->RemoveFile( szDestPath );
				pFileSystem->RenameFile( vecAddonVPKs[i], szDestPath );
			}
		}

#ifdef IS_WINDOWS_PC
		RegCloseKey( hKey );
#endif
	}
#endif
}

//---------------------------------------------------------------------------------------------------------------------
// Reconciles the contents of the addonlist.txt file with the addon folders located under <MODPATH>/addons. If the 
// contains directory names that no longer exist they are removed. If there are directories present that are not in
// the file they are added. Added directories default to the disabled state in the file.
//---------------------------------------------------------------------------------------------------------------------
#ifdef TERROR
// Steam Workshop may contain files with a .vpk suffix and a different format.
// Validate the versioned header before the packed-store reader opens one.
static bool IsWorkshopVPK( IFileSystem *fs, const char *path )
{
	FileHandle_t file = fs->Open( path, "rb" );
	if ( file == FILESYSTEM_INVALID_HANDLE )
		return false;
	uint32 header[3];
	const int bytes = fs->Read( header, sizeof( header ), file );
	const unsigned size = fs->Size( file );
	fs->Close( file );
	if ( bytes != sizeof( header ) || LittleDWord( header[0] ) != 0x55aa1234 )
		return false;
	const uint32 version = LittleDWord( header[1] );
	const unsigned headerSize = version == 1 ? 12 : 28;
	return ( version == 1 || version == 2 ) && size >= headerSize &&
	       LittleDWord( header[2] ) <= size - headerSize;
}

static void CollectInstalledAddons( IFileSystem *fs, const char *root, const char *keyPrefix,
                             CUtlVector<CUtlString> &packages, CUtlVector<CUtlString> &directories )
{
	const char *folders[] = { "", "workshop/" };
	for ( int folder = 0; folder < ARRAYSIZE( folders ); ++folder )
	{
		char wildcard[MAX_PATH];
		V_ComposeFileName( root, CFmtStr( "%s*", folders[folder] ), wildcard, sizeof( wildcard ) );
		FileFindHandle_t handle;
		const char *name = fs->FindFirst( wildcard, &handle );
		for ( ; name; name = fs->FindNext( handle ) )
		{
			if ( name[0] == '.' || !V_stricmp( name, "workshop" ) )
				continue;

			char key[MAX_PATH];
			V_snprintf( key, sizeof( key ), "%s%s%s", keyPrefix, folders[folder], name );
			if ( fs->FindIsDirectory( handle ) )
			{
				char manifest[MAX_PATH];
				V_ComposeFileName( root, CFmtStr( "%s%s/addoninfo.txt", folders[folder], name ), manifest, sizeof( manifest ) );
				if ( fs->FileExists( manifest ) )
					directories.AddToTail( CUtlString( key ) );
				continue;
			}

			const char *extension = V_GetFileExtension( name );
			const char *part = V_strrchr( name, '_' );
			const bool chunk = part && V_strlen( part ) == 8 && part[4] == '.' &&
			                   part[1] >= '0' && part[1] <= '9' && part[2] >= '0' && part[2] <= '9' &&
			                   part[3] >= '0' && part[3] <= '9';
			if ( extension && !V_stricmp( extension, "vpk" ) && !chunk )
			{
				char path[MAX_PATH];
				V_ComposeFileName( root, CFmtStr( "%s%s", folders[folder], name ), path, sizeof( path ) );
				if ( IsWorkshopVPK( fs, path ) )
					packages.AddToTail( CUtlString( key ) );
			}
		}
		fs->FindClose( handle );
	}
}

// KeyValues treats '/' in FindKey(const char *) as a hierarchy separator.
// Compare literal addon names instead and accept older Windows slash spellings.
static bool SameAddonKey( const char *a, const char *b )
{
	char left[MAX_PATH], right[MAX_PATH];
	V_strncpy( left, a, sizeof( left ) );
	V_strncpy( right, b, sizeof( right ) );
	V_FixSlashes( left, '/' );
	V_FixSlashes( right, '/' );
	return !V_stricmp( left, right );
}

static KeyValues *FindAddonListEntry( KeyValues *list, const char *name )
{
	for ( KeyValues *entry = list->GetFirstValue(); entry; entry = entry->GetNextValue() )
		if ( SameAddonKey( entry->GetName(), name ) )
			return entry;
	return NULL;
}

static bool ContainsAddonKey( const CUtlVector<CUtlString> &entries, const char *name )
{
	FOR_EACH_VEC( entries, i )
		if ( SameAddonKey( entries[i].Get(), name ) )
			return true;
	return false;
}
#endif

bool ReconcileAddonListFile( IFileSystem *pFileSystem, const char *pModPath )
{
	KeyValues *pAddonList;
	bool enabledPathsChanged = false;
#ifdef TERROR
	bool catalogChanged = false;
#endif

	// Load the existing addonlist.txt file 
	LoadAddonListFile( pModPath, pAddonList );

	// If there is no addonlist.txt then create an empty KeyValues
	if ( !pAddonList )
	{
		pAddonList = new KeyValues( "AddonList" );
	}

#ifdef TERROR
	CUtlVector<CUtlString> vecAddonVPKs, vecAddonDirs;
	char localRoot[MAX_PATH], steamRoot[MAX_PATH];
	V_ComposeFileName( pModPath, ADDONS_DIRNAME, localRoot, sizeof( localRoot ) );
	CollectInstalledAddons( pFileSystem, localRoot, "", vecAddonVPKs, vecAddonDirs );
	pFileSystem->GetSearchPath( L4D2_ADDON_PATH_ID, false, steamRoot, sizeof( steamRoot ) );
	const bool steamAddonsAvailable = steamRoot[0] != 0;
	if ( steamAddonsAvailable )
		CollectInstalledAddons( pFileSystem, steamRoot, L4D2_ADDON_KEY_PREFIX, vecAddonVPKs, vecAddonDirs );
#else
	// Get the list of subdirectories of addons
	char addonsWildcard[MAX_PATH];

	FileFindHandle_t findHandleDir;

	//
	// Loop through the .vpk files
	//
	CUtlVector< CUtlString > vecAddonVPKs;
	V_snprintf( addonsWildcard, sizeof( addonsWildcard ), "%s%s%c%s", pModPath, ADDONS_DIRNAME, CORRECT_PATH_SEPARATOR, "*.vpk" );
	const char *pFileName = pFileSystem->FindFirst( addonsWildcard, &findHandleDir );

	while ( pFileName )
	{	
		vecAddonVPKs.AddToTail( CUtlString( pFileName ) );
		pFileName = pFileSystem->FindNext( findHandleDir );
	}

	pFileSystem->FindClose( findHandleDir );

	//
	// Loop through the loose directories
	//
	CUtlVector< CUtlString > vecAddonDirs;
	V_snprintf( addonsWildcard, sizeof( addonsWildcard ), "%s%s%c%s", pModPath, ADDONS_DIRNAME, CORRECT_PATH_SEPARATOR, "*.*" );
	pFileName = pFileSystem->FindFirst( addonsWildcard, &findHandleDir );

	while ( pFileName )
	{	
		// We only want directories that is not already represented by a .vpk and that contains a valid addoninfo.txt
		if ( pFileSystem->FindIsDirectory( findHandleDir ) && ( pFileName[0] != '.' ) )
		{
			char szVPKized[MAX_PATH];

			V_snprintf( szVPKized, sizeof( szVPKized ), "%s.vpk", pFileName );

			if ( !vecAddonVPKs.IsValidIndex( vecAddonVPKs.Find( CUtlString( szVPKized ) ) ) )
			{
				char addonsInfoFile[MAX_PATH];
				FileFindHandle_t findHandleConfig;

				V_snprintf( addonsInfoFile, sizeof( addonsInfoFile ), "%s%s%c%s%c%s", pModPath, ADDONS_DIRNAME, CORRECT_PATH_SEPARATOR, pFileName, CORRECT_PATH_SEPARATOR, "addoninfo.txt" );

				if ( pFileSystem->FindFirst( addonsInfoFile, &findHandleConfig ) )
				{
					vecAddonDirs.AddToTail( CUtlString( pFileName ) ); 
				}

				pFileSystem->FindClose( findHandleConfig );
			}
		}
		pFileName = pFileSystem->FindNext( findHandleDir );
	}

	pFileSystem->FindClose( findHandleDir );

#endif
#ifdef TERROR
	// Store addon paths as literal keys so Workshop entries survive save and reload.
	const CUtlVector<CUtlString> *lists[] = { &vecAddonDirs, &vecAddonVPKs };
	for ( int list = 0; list < ARRAYSIZE( lists ); ++list )
	{
		const CUtlVector<CUtlString> &entries = *lists[list];
		FOR_EACH_VEC( entries, i )
		{
			const char *name = entries[i].Get();
			KeyValues *existing = FindAddonListEntry( pAddonList, name );
			if ( !existing )
			{
				KeyValues *entry = new KeyValues( name );
				entry->SetInt( NULL, IsL4D2AddonKey( name ) ? 0 : 1 );
				pAddonList->AddSubKey( entry );
				catalogChanged = true;
				enabledPathsChanged |= entry->GetInt() != 0;
			}
			else if ( V_strcmp( existing->GetName(), name ) )
			{
				existing->SetName( name );
				catalogChanged = true;
			}
		}
	}
#else
	// Add missing, existing directories to the KeyValues
	FOR_EACH_VEC( vecAddonDirs, i )
	{
		// We found a directory that wasn't included in the file - add it
		if ( !pAddonList->FindKey( vecAddonDirs[i] ) )
		{
			pAddonList->SetInt( vecAddonDirs[i], 1 );
		}
	}

	// Add missing, existing VPKs to the KeyValues
	FOR_EACH_VEC( vecAddonVPKs, i )
	{
		// We found a VPK that wasn't included in the file - add it
		if ( !pAddonList->FindKey( vecAddonVPKs[i] ) )
		{
			pAddonList->SetInt( vecAddonVPKs[i], 1 );
		}
	}

#endif
	// Remove any non-existent directories from the KeyValues
	KeyValues* pIter = pAddonList->GetFirstSubKey();
	CUtlVector<KeyValues*> vecDoomedSubkeys;

	while( pIter )
	{
#ifdef TERROR
		if ( !ContainsAddonKey( vecAddonDirs, pIter->GetName() ) &&
		     !ContainsAddonKey( vecAddonVPKs, pIter->GetName() ) )
#else
		if ( !vecAddonDirs.IsValidIndex( vecAddonDirs.Find( CUtlString( pIter->GetName() ) ) ) && 
			!vecAddonVPKs.IsValidIndex( vecAddonVPKs.Find( CUtlString( pIter->GetName() ) ) ) )
#endif
		{
#ifdef TERROR
			if ( steamAddonsAvailable || !IsL4D2AddonKey( pIter->GetName() ) )
#endif
				vecDoomedSubkeys.AddToTail( pIter );
		}

		pIter = pIter->GetNextKey();
	} 

	// Now actually delete the missing directories
	FOR_EACH_VEC( vecDoomedSubkeys, j )
	{
		enabledPathsChanged |= vecDoomedSubkeys[j]->GetInt() != 0;
		pAddonList->RemoveSubKey( vecDoomedSubkeys[j] );
		vecDoomedSubkeys[j]->deleteThis();
	}

	// Persist and dispose
#ifdef TERROR
	if ( !catalogChanged && vecDoomedSubkeys.Count() == 0 )
	{
		pAddonList->deleteThis();
		return false;
	}
#endif
	char addoninfoFilename[MAX_PATH];

	V_snprintf( addoninfoFilename, sizeof( addoninfoFilename), "%s%s", pModPath, ADDONLIST_FILENAME );

	if ( pAddonList->GetFirstSubKey() )
	{
		
#ifdef TERROR
		if ( !pAddonList->SaveToFile( pFileSystem, addoninfoFilename ) )
			Warning( "Unable to save addon list: %s\n", addoninfoFilename );
#else
		pAddonList->SaveToFile( pFileSystem, addoninfoFilename );
#endif	
	}
	else
	{
		if ( pFileSystem->FileExists( addoninfoFilename ) )
		{
			pFileSystem->RemoveFile( addoninfoFilename );
		}
	}
	pAddonList->deleteThis();
	return enabledPathsChanged;
}

//---------------------------------------------------------------------------------------------------------------------
// Adds enabled addons to the GAME search path after removing any existing addons from the GAME path.
//---------------------------------------------------------------------------------------------------------------------
#ifdef TERROR
struct TerrorAddonEntry
{
	char path[MAX_PATH];
	bool vpk;
	bool campaign;
	bool mode;
	bool mapContent;
};

struct TerrorAddonDefinition
{
	int addon;
	bool campaign;
	char name[MAX_PATH];
};

static CUtlVector<TerrorAddonEntry> s_AddonEntries;
static CUtlVector<TerrorAddonDefinition> s_AddonDefinitions;
static CUtlString s_AddonMission, s_AddonMode;
static bool s_AddonVanilla = false;
static bool s_AddonSessionApplied = false;
static bool s_AddonRefreshPending = false;
static void FileSystem_UpdateAddonSearchPathsInternal( IFileSystem *pFileSystem, bool reloadResources, bool scanOnly );

static void AddAddonDefinition( int addon, bool campaign, const char *file )
{
	TerrorAddonDefinition def;
	def.addon = addon;
	def.campaign = campaign;
	V_FileBase( file, def.name, sizeof(def.name) );
	if ( !def.name[0] ) return;
	s_AddonDefinitions.AddToTail( def );
	if ( campaign ) s_AddonEntries[addon].campaign = true;
	else s_AddonEntries[addon].mode = true;
}

static void CollectAddonDefinitions( IFileSystem *fs, CPackedStore *pack, int addon )
{
	const char *patterns[] = { "missions/*.txt", "modes/*.txt" };
	for ( int type = 0; type < ARRAYSIZE(patterns); ++type )
	{
		if ( pack )
		{
			CUtlStringList files;
			pack->GetFileList( patterns[type], files, false, false );
			FOR_EACH_VEC( files, i ) AddAddonDefinition( addon, type == 0, files[i] );
		}
		else
		{
			char wildcard[MAX_PATH];
			V_ComposeFileName( s_AddonEntries[addon].path, patterns[type], wildcard, sizeof(wildcard) );
			FileFindHandle_t handle;
			for ( const char *file = fs->FindFirst( wildcard, &handle ); file; file = fs->FindNext( handle ) )
				if ( !fs->FindIsDirectory(handle) ) AddAddonDefinition( addon, type == 0, file );
			fs->FindClose( handle );
		}
	}
}

static void RegisterSessionAddon( IFileSystem *fs, const char *path )
{
	FOR_EACH_VEC( s_AddonEntries, i )
		if ( !V_stricmp( s_AddonEntries[i].path, path ) ) return;
	TerrorAddonEntry entry;
	V_strncpy( entry.path, path, sizeof(entry.path) );
	V_FixSlashes( entry.path );
	const char *extension = V_GetFileExtension(path);
	entry.vpk = extension && !V_stricmp(extension, "vpk");
	if ( entry.vpk )
	{
		if ( !IsWorkshopVPK( fs, path ) )
			return;
	}
	entry.campaign = entry.mode = entry.mapContent = false;
	const int addon = s_AddonEntries.AddToTail( entry );
	KeyValues *info = new KeyValues("AddonInfo");
	bool campaign = false;
	if (entry.vpk)
	{
		char packedName[MAX_PATH];
		CPackedStore pack(path, packedName, fs);
		if ( pack.IsEmpty() )
		{
			info->deleteThis();
			s_AddonEntries.Remove( addon );
			return;
		}
		CPackedStoreFileHandle file = pack.OpenFile("addoninfo.txt");
        CUtlVector<char> text;
        bool valid = false;
        if ( file && file.m_nFileSize > 0 && file.m_nFileSize <= 1024 * 1024 )
        {
            const int n = file.m_nFileSize;
            text.SetCount( n + 1 );
            if ( pack.ReadData( file, text.Base(), n ) == n )
            {
                text[n] = 0;
                valid = L4D2_ParseAddonInfo( info, path, text );
            }
        }
        // A valid Workshop pack can omit its descriptive manifest. Its
        // missions and modes still participate in session mount policy.
        if ( file && !valid )
        {
            info->deleteThis();
            s_AddonEntries.Remove( addon );
            return;
        }
        // Packed stores identify split VPKs by the basename without "_dir".
		// Use that same identity when mounting, moving, or removing the store.
		FOR_EACH_VEC( s_AddonEntries, i )
		{
			if ( i != addon && SameAddonKey( s_AddonEntries[i].path, pack.FullPathName() ) )
			{
				info->deleteThis();
				s_AddonEntries.Remove( addon );
				return;
			}
		}
		V_strncpy( s_AddonEntries[addon].path, pack.FullPathName(), sizeof( entry.path ) );
		CollectAddonDefinitions( fs, &pack, addon );
		CUtlStringList maps;
		pack.GetFileList("maps/*.bsp", maps, false, false);
		campaign = maps.Count() > 0 || s_AddonEntries[addon].campaign;
	}
	else
	{
		char metadata[MAX_PATH], wildcard[MAX_PATH];
		V_snprintf(metadata, sizeof(metadata), "%s/addoninfo.txt", path);
        FileHandle_t manifest = fs->Open( metadata, "rb" );
        bool valid = false;
        if ( manifest )
        {
            const unsigned n = fs->Size( manifest );
            if ( n > 0 && n <= 1024 * 1024 )
            {
                CUtlVector<char> text;
                text.SetCount( n + 1 );
                if ( fs->Read( text.Base(), n, manifest ) == n )
                {
                    text[n] = 0;
                    valid = L4D2_ParseAddonInfo( info, metadata, text );
                }
            }
            fs->Close( manifest );
        }
        if ( !valid )
        {
            info->deleteThis();
            s_AddonEntries.Remove( addon );
            return;
        }
		CollectAddonDefinitions( fs, NULL, addon );
		V_snprintf(wildcard, sizeof(wildcard), "%s/maps/*.bsp", path);
		FileFindHandle_t handle;
		campaign = fs->FindFirst(wildcard, &handle) != NULL || s_AddonEntries[addon].campaign;
		fs->FindClose(handle);
	}
	campaign = campaign || info->GetInt("addonContent_Campaign") != 0;
	info->deleteThis();
	// The retail session classifier uses actual mission definitions. Keep the
	// existing map/content flag only for the local addon restriction in the menu.
	s_AddonEntries[addon].mapContent = campaign;
}

// Retail order: replacement content, active mode, active campaign, base content,
// inactive campaign/mode content (dedicated server only). Keep the catalogue of
// enabled packages independently of their current mount state.
static void MountSessionAddons( IFileSystem *fs )
{
	const char *mission = s_AddonMission.String();
	const char *mode = s_AddonMode.String();
	const bool active = *mission || *mode;
	const bool restricted = s_AddonVanilla || !sv_allow_client_addons.GetBool();
	bool allowMission = *mission != 0;
	bool allowMode = *mode != 0;
	if ( restricted )
	{
		const char *index = StringAfterPrefix( mission, L4D2_OFFICIAL_MISSION_SUBSTR );
		if ( index && atoi(index) >= L4D2_FIRST_OFFICIAL_MISSION_IDX && atoi(index) <= L4D2_LAST_OFFICIAL_MISSION_IDX )
			allowMission = false;
		if ( active && g_pMatchFramework && g_pMatchFramework->GetMatchNetworkMsgController() )
		{
			KeyValues *settings = g_pMatchFramework->GetMatchNetworkMsgController()->GetActiveServerGameDetails( NULL );
			KeyValues::AutoDelete cleanup( settings );
			if ( settings && !settings->GetBool("Game/ModeInfo/addon", false) ) allowMode = false;
		}
	}
	CUtlVector<int> priorities;
	priorities.SetCount( s_AddonEntries.Count() );
	FOR_EACH_VEC( s_AddonEntries, i )
	{
		const TerrorAddonEntry &entry = s_AddonEntries[i];
		if ( !entry.campaign && !entry.mode )
			priorities[i] = !restricted ? 4 : (!active && !s_AddonVanilla && entry.mapContent ? 2 : 0);
		else if ( !active ) priorities[i] = entry.mode ? 3 : 2;
		else priorities[i] = sv.IsDedicated() ? 1 : 0;
	}
	FOR_EACH_VEC( s_AddonDefinitions, i )
	{
		const TerrorAddonDefinition &def = s_AddonDefinitions[i];
		if ( def.campaign && allowMission && !V_stricmp(def.name, mission) ) priorities[def.addon] = MAX(priorities[def.addon], 2);
		if ( !def.campaign && allowMode && !V_stricmp(def.name, mode) ) priorities[def.addon] = MAX(priorities[def.addon], 3);
	}
	// Remove only packages excluded by the session. VPKs that stay mounted are
	// reordered in place by the filesystem, preserving their open file handles.
	FOR_EACH_VEC( s_AddonEntries, i )
	{
		const TerrorAddonEntry &entry = s_AddonEntries[i];
		if ( entry.vpk )
		{
			if ( !priorities[i] ) fs->RemoveVPKFile( entry.path );
		}
		else
		{
			// AddSearchPath cannot move an existing loose path to the tail.
			fs->RemoveSearchPath( entry.path, "GAME" );
		}
	}
	for ( int priority = 1; priority <= 4; ++priority )
	{
		const SearchPathAdd_t order = priority == 1 ? PATH_ADD_TO_TAIL : PATH_ADD_TO_HEAD;
		FOR_EACH_VEC( s_AddonEntries, i )
		{
			if ( priorities[i] != priority ) continue;
			const TerrorAddonEntry &entry = s_AddonEntries[i];
			if ( entry.vpk ) fs->MoveOrAddVPKFile( entry.path, order );
			else fs->AddSearchPath( entry.path, "GAME", order );
		}
	}
}

// Drain async reads before changing the search paths. The retail implementation
// uses the same material-system lock while reordering its packed stores.
class CAddonResourceLock
{
public:
	CAddonResourceLock( IFileSystem *fs, bool enabled = true ) : m_fs(fs), m_enabled(enabled), m_locked(false), m_threading(false), m_materialLock(NULL)
	{
		if ( !m_enabled ) return;
		m_fs->AsyncFinishAll();
		m_fs->AsyncSuspend();
#if !defined(SWDS) && !defined(DEDICATED)
		if ( g_pMaterialSystem && host_initialized )
		{
			m_threading = Host_AllowQueuedMaterialSystem(false);
			m_materialLock = g_pMaterialSystem->Lock();
			m_locked = true;
		}
#endif
	}
	~CAddonResourceLock()
	{
		if ( !m_enabled ) return;
#if !defined(SWDS) && !defined(DEDICATED)
		if ( m_locked )
		{
			g_pMaterialSystem->Unlock(m_materialLock);
			Host_AllowQueuedMaterialSystem(m_threading);
		}
#endif
		m_fs->AsyncResume();
	}
private:
	IFileSystem *m_fs;
	bool m_enabled, m_locked, m_threading;
	MaterialLock_t m_materialLock;
};

static void ReloadSessionAddonResources()
{
#if !defined(SWDS) && !defined(DEDICATED)
	if ( S_IsInitted() ) S_ReloadFilesInList(NULL);
	if ( g_ClientDLL )
	{
		g_ClientDLL->ReloadClientParticleDefinitions();
		extern IVEngineClient *engineClient;
		if ( engineClient ) engineClient->ClientCmd_Unrestricted("cl_engine_reload_rosetta; hud_reloadscheme");
	}
#endif
	if ( g_pMaterialSystem ) g_pMaterialSystem->UncacheAllMaterials();
	if ( modelloader ) modelloader->Studio_ReloadModels(IModelLoader::RELOAD_EVERYTHING);
	if ( materials ) materials->ReloadMaterials();
}

void FileSystem_ManageAddonsForActiveSession( bool vanilla, const char *mission, const char *mode )
{
	if ( IsX360() || !g_pFileSystem ) return;
	mission = mission ? mission : "";
	mode = mode ? mode : "";
	// A refresh requested in-game is deferred until returning to the menu.
	// Do this before the same-session early return, since the catalog may change
	// while the session policy itself stays the same.
	if ( s_AddonRefreshPending && !*mission && !*mode && !vanilla && !sv.IsDedicated() )
	{
#if !defined(SWDS) && !defined(DEDICATED)
		if ( !GetBaseLocalClient().IsConnected() )
		{
			s_AddonVanilla = false;
			s_AddonMission = "";
			s_AddonMode = "";
			s_AddonSessionApplied = true;
			s_AddonRefreshPending = false;
			FileSystem_UpdateAddonSearchPathsInternal( g_pFileSystem, true, false );
			if ( ConCommand *command = g_pCVar->FindCommand( "mission_reload" ) )
			{
				CCommand args;
				args.Tokenize( "mission_reload" );
				command->Dispatch( args );
			}
			return;
		}
#endif
	}
	if ( s_AddonSessionApplied && s_AddonVanilla == vanilla && !V_stricmp(s_AddonMission.String(), mission) && !V_stricmp(s_AddonMode.String(), mode) ) return;
	s_AddonVanilla = vanilla;
	s_AddonMission = mission;
	s_AddonMode = mode;
	s_AddonSessionApplied = true;
	ReapplyAddonSession();
}

static void ReapplyAddonSession()
{
	if ( !g_pFileSystem || !s_AddonEntries.Count() ) return;
#if !defined(SWDS) && !defined(DEDICATED)
	if ( S_IsInitted() ) S_StopAllSounds(true);
#endif
	{
		CAddonResourceLock lock(g_pFileSystem);
		MountSessionAddons(g_pFileSystem);
	}
	ReloadSessionAddonResources();
}
#endif

#ifdef TERROR
static bool IsMountedAddonPath( const char *path, const char *root )
{
	char normalized[MAX_PATH];
	V_strncpy( normalized, root, sizeof( normalized ) );
	V_FixSlashes( normalized );
	V_AppendSlash( normalized, sizeof( normalized ) );
	return !V_strnicmp( path, normalized, V_strlen( normalized ) );
}
#endif

#ifdef TERROR
static void FileSystem_UpdateAddonSearchPathsInternal( IFileSystem *pFileSystem, bool reloadResources, bool scanOnly )
#else
void FileSystem_UpdateAddonSearchPaths( IFileSystem *pFileSystem )
#endif
{
	// Get the path to the mod dir
	char modPath[MAX_PATH];

#ifdef TERROR
	pFileSystem->GetSearchPath("DEFAULT_WRITE_PATH", false, modPath, sizeof(modPath));
	if (!modPath[0]) pFileSystem->GetSearchPath("MOD", false, modPath, sizeof(modPath));
	char *separator = Q_strstr(modPath, ";");
	if (separator) *separator = 0;
	if (!modPath[0]) return;
	V_AppendSlash(modPath, sizeof(modPath));
	if ( scanOnly )
	{
		if ( !ReconcileAddonListFile( pFileSystem, modPath ) )
			return;
		reloadResources = true;
	}
#else
	pFileSystem->GetSearchPath( "MOD", false, modPath, sizeof( modPath ) );
#endif

	//
	// Remove any existing addons from the search path
	//
#ifdef TERROR
#if !defined(SWDS) && !defined(DEDICATED)
	if ( host_initialized && S_IsInitted() ) S_StopAllSounds(true);
#endif
	{
	CAddonResourceLock resourceLock( pFileSystem, host_initialized );
	char steamRoot[MAX_PATH];
	pFileSystem->GetSearchPath( L4D2_ADDON_PATH_ID, false, steamRoot, sizeof( steamRoot ) );
	const int searchPathSize = pFileSystem->GetSearchPath( "GAME", false, NULL, 0 );
	CUtlVector<char> gamePaths;
	gamePaths.SetCount( searchPathSize );
	char *gameSearchPath = gamePaths.Base();
#else
	char gameSearchPath[10*MAX_PATH];
	const int searchPathSize = sizeof( gameSearchPath );
#endif
	char addonSearchString[MAX_PATH];
	CUtlStringList gameSearchPathList;

	// Construct the search string for determining whether the search path component is an add-on
	V_snprintf( addonSearchString, sizeof( addonSearchString ), "%s%s", modPath, ADDONS_DIRNAME );

	pFileSystem->GetSearchPath( "GAME", false, gameSearchPath, searchPathSize );
	V_SplitString(gameSearchPath, ";", gameSearchPathList );

	FOR_EACH_VEC( gameSearchPathList, i )
	{
#ifdef TERROR
		if ( IsMountedAddonPath( gameSearchPathList[i], addonSearchString ) ||
		     ( steamRoot[0] && IsMountedAddonPath( gameSearchPathList[i], steamRoot ) ) )
#else
		if ( V_stristr( gameSearchPathList[i], addonSearchString ) )
#endif
		{
			pFileSystem->RemoveSearchPath( gameSearchPathList[i], "GAME" );
		}
	}

	// Unmount any VPK addons
	CUtlVector<CUtlString> loadedVPKs;

	pFileSystem->GetVPKFileNames( loadedVPKs );

	FOR_EACH_VEC( loadedVPKs, i )
	{
#ifdef TERROR
		// Local staged installers may replace archives. The imported Workshop
		// root is read-only here; retain its mounted stores until the new
		// enabled catalog is known.
		if ( IsMountedAddonPath( loadedVPKs[i], addonSearchString ) )
#else
		if ( V_stristr( loadedVPKs[i], addonSearchString ) )
#endif
		{
			pFileSystem->RemoveVPKFile( loadedVPKs[i] );
		}
	}

	//
	// Copy over any addons that were staged by the addon installer
	//
	CopyStagedAddons( pFileSystem, modPath );

	//
	// Reconcile the addons file and add any newly added ones to the list
	//
#ifdef TERROR
	if ( !scanOnly )
#endif
		ReconcileAddonListFile( pFileSystem, modPath );

	//
	// Add any enabled addons to the GAME search path
	//
#ifdef TERROR
	s_AddonEntries.Purge();
	s_AddonDefinitions.Purge();
#endif
	KeyValues *pAddonList;
	if ( LoadAddonListFile( modPath, pAddonList ) )
	{
		for ( KeyValues *pCur=pAddonList->GetFirstValue(); pCur; pCur=pCur->GetNextValue() )
		{
			const char *pszAddonName = pCur->GetName();
			const bool bAddonActivated = pCur->GetInt() != 0;

			if ( bAddonActivated )
			{
				char addOnPath[MAX_PATH];

#ifdef TERROR
				if ( !ResolveAddonPath( pFileSystem, modPath, pszAddonName, addOnPath, sizeof( addOnPath ) ) )
					continue;
				RegisterSessionAddon( pFileSystem, addOnPath );
#else
				V_snprintf( addOnPath, sizeof( addOnPath ), "%s%s%c%s", modPath, ADDONS_DIRNAME, CORRECT_PATH_SEPARATOR, pszAddonName );
				if ( V_stristr( pszAddonName, ".vpk" ) )
					pFileSystem->AddVPKFile( addOnPath, PATH_ADD_TO_TAIL );
				else
					pFileSystem->AddSearchPath( addOnPath, "GAME", PATH_ADD_TO_TAIL );
#endif
			}
		}

		pAddonList->deleteThis();
	}

#ifdef TERROR
	// Unmount imported archives that are no longer enabled. Retained archives
	// are moved by MountSessionAddons without deleting their packed stores.
	FOR_EACH_VEC( loadedVPKs, i )
	{
		if ( !steamRoot[0] || !IsMountedAddonPath( loadedVPKs[i], steamRoot ) )
			continue;
		bool retained = false;
		FOR_EACH_VEC( s_AddonEntries, j )
		{
			if ( s_AddonEntries[j].vpk && SameAddonKey( s_AddonEntries[j].path, loadedVPKs[i] ) )
			{
				retained = true;
				break;
			}
		}
		if ( !retained ) pFileSystem->RemoveVPKFile( loadedVPKs[i] );
	}
	MountSessionAddons( pFileSystem );
	}
	if (reloadResources) ReloadSessionAddonResources();
#else
	{
		modelloader->Studio_ReloadModels( IModelLoader::RELOAD_EVERYTHING );
		materials->ReloadMaterials();
	}
#endif
}
#ifdef TERROR
void FileSystem_UpdateAddonSearchPaths( IFileSystem *pFileSystem, bool reloadResources )
{
	FileSystem_UpdateAddonSearchPathsInternal( pFileSystem, reloadResources, false );
}

// filesystem_init.cpp uses the original one-argument entry during startup.
void FileSystem_UpdateAddonSearchPaths(IFileSystem *pFileSystem)
{
	FileSystem_UpdateAddonSearchPaths(pFileSystem, false);
}
#endif
CON_COMMAND( update_addon_paths, "Reloads the search paths for game addons." )
{
	if( g_pFileSystem )
	{
#ifdef TERROR
#if !defined(SWDS) && !defined(DEDICATED)
		if ( GetBaseLocalClient().IsConnected() )
		{
			s_AddonRefreshPending = true;
			Msg( "Addon changes will be applied after disconnecting.\n" );
			return;
		}
#endif
		s_AddonRefreshPending = false;
        FileSystem_UpdateAddonSearchPathsInternal( g_pFileSystem, true, args.ArgC() == 2 && !V_stricmp( args[1], "scan" ) );
        if ( ConCommand *command = g_pCVar->FindCommand( "mission_reload" ) )
        {
            CCommand reload;
            reload.Tokenize( "mission_reload" );
            command->Dispatch( reload );
        }
#else
		FileSystem_UpdateAddonSearchPaths( g_pFileSystem );
#endif
	}
}

CON_COMMAND( unload_all_addons, "Reloads the search paths for game addons." )
{
	//
	// Unmount any VPK addons
	//
	if( g_pFileSystem )
	{
		char addonSearchString[MAX_PATH];
		char modPath[MAX_PATH];
		CUtlVector<CUtlString> loadedVPKs;

		// Get the path to the mod dir
#ifdef TERROR
#if !defined(SWDS) && !defined(DEDICATED)
		if ( GetBaseLocalClient().IsConnected() ) return;
		if ( host_initialized && S_IsInitted() ) S_StopAllSounds(true);
#endif
		CAddonResourceLock resourceLock( g_pFileSystem, host_initialized );
		s_AddonEntries.Purge();
		s_AddonDefinitions.Purge();
		s_AddonSessionApplied = false;
		g_pFileSystem->GetSearchPath("DEFAULT_WRITE_PATH", false, modPath, sizeof(modPath));
		if (!modPath[0]) g_pFileSystem->GetSearchPath("MOD", false, modPath, sizeof(modPath));
		char *separator = Q_strstr(modPath, ";");
		if (separator) *separator = 0;
		if (!modPath[0]) return;
		V_AppendSlash(modPath, sizeof(modPath));
#else
		g_pFileSystem->GetSearchPath( "MOD", false, modPath, sizeof( modPath ) );
#endif

		// Construct the search string for determining whether the search path component is an add-on
		V_snprintf( addonSearchString, sizeof( addonSearchString ), "%s%s", modPath, ADDONS_DIRNAME );

#ifdef TERROR
		char steamRoot[MAX_PATH];
		g_pFileSystem->GetSearchPath( L4D2_ADDON_PATH_ID, false, steamRoot, sizeof( steamRoot ) );
		CUtlVector<char> searchPaths;
		searchPaths.SetCount( g_pFileSystem->GetSearchPath( "GAME", false, NULL, 0 ) );
		CUtlStringList paths;
		g_pFileSystem->GetSearchPath( "GAME", false, searchPaths.Base(), searchPaths.Count() );
		V_SplitString( searchPaths.Base(), ";", paths );
		FOR_EACH_VEC( paths, i )
		{
			if ( IsMountedAddonPath( paths[i], addonSearchString ) ||
			     ( steamRoot[0] && IsMountedAddonPath( paths[i], steamRoot ) ) )
				g_pFileSystem->RemoveSearchPath( paths[i], "GAME" );
		}
#endif
		g_pFileSystem->GetVPKFileNames( loadedVPKs );

		FOR_EACH_VEC( loadedVPKs, i )
		{
#ifdef TERROR
			if ( IsMountedAddonPath( loadedVPKs[i], addonSearchString ) ||
			     ( steamRoot[0] && IsMountedAddonPath( loadedVPKs[i], steamRoot ) ) )
#else
			if ( V_stristr( loadedVPKs[i], addonSearchString ) )
#endif
			{
				g_pFileSystem->RemoveVPKFile( loadedVPKs[i] );
			}
		}
	}
}


