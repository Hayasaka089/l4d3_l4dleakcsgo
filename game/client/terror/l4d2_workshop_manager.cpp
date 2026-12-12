#include "cbase.h"
#include "cdll_client_int.h"
#include "l4d2_workshop_manager.h"
#include "l4d2_addon_paths.h"
#include "steam/steam_api.h"
#include "tier0/memdbgon.h"

static CL4D2WorkshopManager s_L4D2WorkshopManager;

CL4D2WorkshopManager &L4D2WorkshopManager()
{
	return s_L4D2WorkshopManager;
}

CL4D2WorkshopManager::CL4D2WorkshopManager()
	: CAutoGameSystem( "L4D2WorkshopManager" )
{
}

void CL4D2WorkshopManager::PostInit()
{
	if ( !RegisterAddonDirectory() )
		return;

	// The engine owns the addon mounts and applies the existing addon policy.
	if ( ConCommand *command = cvar->FindCommand( "update_addon_paths" ) )
	{
		CCommand args;
		args.Tokenize( "update_addon_paths" );
		command->Dispatch( args );
	}
}

bool CL4D2WorkshopManager::RegisterAddonDirectory()
{
	if ( !g_pFullFileSystem )
		return false;

	char registered[MAX_PATH] = {};
	g_pFullFileSystem->GetSearchPath( L4D2_ADDON_PATH_ID, false, registered, sizeof( registered ) );
	if ( registered[0] )
		return true;

	ISteamApps *apps = steamapicontext ? steamapicontext->SteamApps() : NULL;
	if ( !apps )
		return false;

	const AppId_t left4dead2AppID = 550;
	char installDir[MAX_PATH];
	const uint32 length = apps->GetAppInstallDir( left4dead2AppID, installDir, sizeof( installDir ) );
	if ( !length || length >= sizeof( installDir ) )
		return false;

	char addons[MAX_PATH];
	V_ComposeFileName( installDir, "left4dead2/addons", addons, sizeof( addons ) );
	if ( !g_pFullFileSystem->IsDirectory( addons ) )
		return false;

	g_pFullFileSystem->MarkPathIDByRequestOnly( L4D2_ADDON_PATH_ID, true );
	g_pFullFileSystem->AddSearchPath( addons, L4D2_ADDON_PATH_ID, PATH_ADD_TO_TAIL );
	return true;
}
