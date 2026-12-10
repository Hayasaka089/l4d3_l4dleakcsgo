// Native L4D2 title metadata routines, adapted from mm_title_gamesettingsmgr.cpp.
// The old session/transport interfaces are not linked into the current ABI.
#include "../terror/mm_title_gamesettingsmgr.h"
#include "tier0/memdbgon.h"

static void TransferModeInformationToInfo( char const *szModeName, KeyValues *pInfo )
{
	if ( !pInfo )
		return;

	// Determine the new MissionInfo
	KeyValues *pNewMode = MatchExtTerror().GetGameModeInfo( szModeName );
	if ( !pNewMode )
		return;
	pInfo->SetString( "DisplayTitle",	pNewMode->GetString( "DisplayTitle", "" ) );
	pInfo->SetUint64( "workshopid",		pNewMode->GetUint64( "workshopid", 0 ) );
	pInfo->SetBool( "addon",			pNewMode->GetBool( "addon",  false ) );
}

// Native manifest fields. A null manifest here means the explicit Any campaign
// selection, never an unknown remote addon. Do not leave the preceding campaign's
// version, Workshop id or survivor set attached to a random selection.
static void TransferMissionInformationToInfo( KeyValues *raw, KeyValues *info )
{
	info->SetInt( "Version", raw ? raw->GetInt( "Version", 1 ) : 1 );
	info->SetBool( "BuiltIn", raw ? raw->GetBool( "BuiltIn" ) : true );
	info->SetBool( "addon", raw ? raw->GetBool( "addon", !raw->GetBool( "BuiltIn" ) ) : false );
	info->SetString( "DisplayTitle", raw ? raw->GetString( "DisplayTitle" ) : "#L4D360UI_Campaign_Any" );
	info->SetString( "Author", raw ? raw->GetString( "Author" ) : "" );
	info->SetString( "Description", raw ? raw->GetString( "Description" ) : "" );
	info->SetString( "Website", raw ? raw->GetString( "Website" ) : "" );
	info->SetString( "MissionFile", raw ? raw->GetString( "CfgFile" ) : "" );
	info->SetUint64( "workshopid", raw ? raw->GetUint64( "workshopid", 0 ) : 0 );
	info->SetBool( "InfectedOnly", raw && raw->GetBool( "infectedonly", false ) );
	info->SetInt( "dlcrequired", raw ? raw->GetInt( "dlcrequired" ) : 0 );
	info->SetString( "image", raw ? raw->GetString( "image" ) : "" );
	info->SetString( "outtroimage", raw ? raw->GetString( "outtroimage" ) : "" );
	// Keep the authored cast separate from the optional host override.
	info->SetInt( "SurvivorSet", raw && raw->GetInt( "survivor_set", 2 ) == 1 ? 1 : 2 );
}

void PopulateL4D2NativeSessionMetadata( KeyValues *settings )
{
	if ( !settings || !MatchExtTerror().GetAllModes() )
		return;
	const char *modeName = settings->GetString( "game/mode" );
	if ( *modeName && MatchExtTerror().GetGameModeInfo( modeName ) )
		TransferModeInformationToInfo( modeName, settings->FindKey( "game/modeinfo", true ) );

	const char *campaign = settings->GetString( "game/campaign" );
	if ( !*campaign || !Q_stricmp( campaign, "any" ) )
	{
		TransferMissionInformationToInfo( NULL, settings->FindKey( "game/missioninfo", true ) );
		return;
	}

	KeyValues *missions = MatchExtTerror().GetAllMissions();
	KeyValues *raw = missions ? missions->FindKey( campaign, false ) : NULL;
	if ( !raw )
	{
		// Compatibility for callers which still use a manifest file basename.
		const MissionInfo_t *mission = MatchExtTerror().FindMissionByFileBasename( campaign );
		raw = mission ? mission->m_pRawKV : NULL;
	}
	// Missing local addons can still have valid host-provided metadata.
	if ( raw )
		TransferMissionInformationToInfo( raw, settings->FindKey( "game/missioninfo", true ) );
}
