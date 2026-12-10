#include "l4d360ui.h"
#include "tier1/fmtstr.h"
#include "tier1/utlvector.h"
#include "tier1/utlstring.h"
#include "vgamesettings.h"
#include "gameui_util.h"
#include "tier1/lzmaDecoder.h"
#include "terror_bsp_header.h"
#include "terror_advanced_options.h"
#include "matchmaking/terror/mm_title_gamesettingsmgr.h"
#include "vfoundpublicgames.h"
#include "engineinterface.h"
#include "vadvancedgamesettings.h"
#include "../../game/shared/map_environment_shared.h"
#include "matchmaking/terror/matchext_terror.h"
#include "vfooterpanel.h"
#include "vdropdownmenu.h"
#include "vhybridbutton.h"
#include "vflyoutmenu.h"
#include "vgui_controls/Label.h"
#include "vgui_controls/ComboBox.h"
#include "vgui_controls/MenuItem.h"
#include "filesystem.h"
#include "vgui_controls/TextImage.h"
#include "vgui/ILocalize.h"
#include "vgui/IScheme.h"
#include "vgui/ISurface.h"
#include "matchmaking/imatchframework.h"
#include "tier0/memdbgon.h"

namespace
{
bool ReadEnvironmentEntities( const char *mapName, CUtlVector<char> &entities )
{
	if ( !g_pFullFileSystem || !mapName || !*mapName || Q_strlen( mapName ) >= MAX_PATH - 10 )
		return false;
	for ( const char *p = mapName; *p; ++p )
	{
		const char c = *p;
		if ( !( ( c >= 'a' && c <= 'z' ) || ( c >= 'A' && c <= 'Z' ) ||
		        ( c >= '0' && c <= '9' ) || c == '_' || c == '-' || c == '/' ) )
			return false;
	}

	FileHandle_t file = g_pFullFileSystem->Open( CFmtStr( "maps/%s.bsp", mapName ), "rb", "GAME" );
	if ( file == FILESYSTEM_INVALID_HANDLE )
		return false;

	BSPHeader_t header;
	const unsigned int fileSize = g_pFullFileSystem->Size( file );
	const int maxEntityBytes = 16 * 1024 * 1024;
	bool read = false;
	if ( g_pFullFileSystem->Read( &header, sizeof( header ), file ) == sizeof( header ) &&
	     TerrorDecodeBSPHeader( header, fileSize ) )
	{
		const lump_t &lump = header.lumps[LUMP_ENTITIES];
		if ( lump.filelen > 0 && lump.filelen <= maxEntityBytes )
		{
			entities.SetCount( lump.filelen + 2 );
			g_pFullFileSystem->Seek( file, lump.fileofs, FILESYSTEM_SEEK_HEAD );
			read = g_pFullFileSystem->Read( entities.Base(), lump.filelen, file ) == lump.filelen;
			entities[lump.filelen] = entities[lump.filelen + 1] = '\0';
		}
	}
	g_pFullFileSystem->Close( file );
	if ( !read )
		return false;

	lzma_header_t compressedHeader;
	const int bytes = entities.Count() - 2;
	if ( bytes < sizeof( compressedHeader ) )
		return true;
	memcpy( &compressedHeader, entities.Base(), sizeof( compressedHeader ) );
	if ( compressedHeader.id != LZMA_ID )
		return true;
	if ( !compressedHeader.actualSize || compressedHeader.actualSize > maxEntityBytes ||
	     compressedHeader.lzmaSize != bytes - sizeof( compressedHeader ) )
		return false;

	CUtlVector<char> decoded;
	decoded.SetCount( compressedHeader.actualSize + 2 );
	CLZMA decoder;
	if ( decoder.Uncompress( reinterpret_cast<unsigned char *>( entities.Base() ),
	                         reinterpret_cast<unsigned char *>( decoded.Base() ) ) != compressedHeader.actualSize )
		return false;

	decoded[compressedHeader.actualSize] = decoded[compressedHeader.actualSize + 1] = '\0';
	entities.Swap( decoded );
	return true;
}
}

static int ReadMapEnvironmentPresets( const char *mapName )
{
	using namespace MapEnvironment;
	CUtlVector<char> entities;
	if ( !ReadEnvironmentEntities( mapName, entities ) )
		return 0;

	const char *const skyKeys[] = {
		"sky_day", "sky_noon", "sky_night", "sky_rain",
		"sky_dawn", "sky_afternoon", "sky_sunset", "sky_dusk"
	};
	COMPILE_TIME_ASSERT( ARRAYSIZE( skyKeys ) == PresetCount );
	CUtlVector<CUtlString> suns;
	char managerSun[256] = "";
	int available = 0;
	int managers = 0;
	bool hasBakedSun = false;
	const char *cursor = entities.Base();
	char key[256], value[2048];
	while ( ( cursor = V_ParseToken( cursor, key, sizeof( key ) ) ) != NULL )
	{
		if ( Q_strcmp( key, "{" ) )
			return 0;

		char classname[64] = "", name[256] = "", sun[256] = "";
		int skyMask = 0;
		int presetMask = ClearPresets;
		bool enabled = true;
		for ( ;; )
		{
			cursor = V_ParseToken( cursor, key, sizeof( key ) );
			if ( !cursor )
				return 0;
			if ( !Q_strcmp( key, "}" ) )
				break;
			bool overflow = false;
			cursor = V_ParseToken( cursor, value, sizeof( value ), &overflow );
			if ( !cursor )
				return 0;
			if ( overflow )
				continue;
			if ( !Q_stricmp( key, "classname" ) )
				Q_strncpy( classname, value, sizeof( classname ) );
			else if ( !Q_stricmp( key, "targetname" ) )
				Q_strncpy( name, value, sizeof( name ) );
			else if ( !Q_stricmp( key, "sun" ) )
				Q_strncpy( sun, value, sizeof( sun ) );
			else if ( !Q_stricmp( key, "allowplayerselection" ) )
				enabled = atoi( value ) != 0;
			else if ( !Q_stricmp( key, "presetmask" ) )
				presetMask = atoi( value ) & AllPresets;
			else
				for ( int i = 0; i < ARRAYSIZE( skyKeys ); ++i )
					if ( !Q_stricmp( key, skyKeys[i] ) )
					{
						const int bit = PresetBit( Day + i );
						skyMask = IsSkyName( value ) ? ( skyMask | bit ) : ( skyMask & ~bit );
						break;
					}
		}

		if ( !Q_stricmp( classname, "light_environment" ) )
			hasBakedSun = true;
		else if ( !Q_stricmp( classname, "light_environment_dynamic" ) )
			suns.AddToTail( CUtlString( name ) );
		else if ( !Q_stricmp( classname, "logic_daynightcycle_manager" ) )
		{
			if ( ++managers > 1 )
				return 0;
			Q_strncpy( managerSun, sun, sizeof( managerSun ) );
			available = enabled ? ( skyMask & presetMask ) : 0;
		}
	}

	int matchingSuns = 0;
	FOR_EACH_VEC( suns, i )
		if ( !*managerSun || !Q_stricmp( managerSun, suns[i].String() ) )
			++matchingSuns;
	return hasBakedSun && suns.Count() == 1 && matchingSuns == 1 ? available : 0;
}


static ConVar ui_filter_realistic_ragdolls( "ui_public_lobby_filter_advanced_realistic_ragdolls", "-1",
                                            FCVAR_ARCHIVE, "Required advanced match option; -1 accepts any.",
                                            true, -1.0f, true, 1.0f );
static ConVar ui_filter_survivor_ragdolls( "ui_public_lobby_filter_advanced_survivor_ragdolls", "-1",
                                           FCVAR_ARCHIVE, "Required advanced match option; -1 accepts any.",
                                           true, -1.0f, true, 1.0f );
static ConVar ui_filter_survivor_can_swin( "ui_public_lobby_filter_advanced_survivor_can_swin", "-1",
                                           FCVAR_ARCHIVE, "Required advanced match option; -1 accepts any.",
                                           true, -1.0f, true, 1.0f );
static ConVar ui_filter_z_can_swim( "ui_public_lobby_filter_advanced_z_can_swim", "-1", FCVAR_ARCHIVE,
                                    "Required advanced match option; -1 accepts any.", true, -1.0f, true,
                                    1.0f );
static ConVar ui_filter_css_weapons( "ui_public_lobby_filter_advanced_css_weapons", "-1", FCVAR_ARCHIVE,
                                     "Required advanced match option; -1 accepts any.", true, -1.0f, true,
                                     1.0f );
static ConVar ui_filter_friendly_fire( "ui_public_lobby_filter_advanced_friendly_fire", "-1", FCVAR_ARCHIVE,
                                       "Required advanced match option; -1 accepts any.", true, -1.0f, true,
                                       4.0f );
static ConVar ui_filter_survivor_set( "ui_public_lobby_filter_advanced_survivor_set", "-1", FCVAR_ARCHIVE,
                                      "Required advanced match option; -1 accepts any.", true, -1.0f, true,
                                      3.0f );
static ConVar ui_filter_fill_bots( "ui_public_lobby_filter_advanced_fill_bots", "-1", FCVAR_ARCHIVE,
                                   "Required advanced match option; -1 accepts any.", true, -1.0f, true,
                                   1.0f );
static ConVar ui_filter_pass_throwables( "ui_public_lobby_filter_advanced_pass_throwables", "-1",
                                         FCVAR_ARCHIVE, "Required advanced match option; -1 accepts any.",
                                         true, -1.0f, true, 1.0f );
static ConVar ui_filter_allow_incap( "ui_public_lobby_filter_advanced_allow_incap", "-1", FCVAR_ARCHIVE,
                                     "Required advanced match option; -1 accepts any.", true, -1.0f, true,
                                     1.0f );
static ConVar ui_filter_allow_crawling( "ui_public_lobby_filter_advanced_allow_crawling", "-1", FCVAR_ARCHIVE,
                                        "Required advanced match option; -1 accepts any.", true, -1.0f, true,
                                        1.0f );
static ConVar ui_filter_allow_ledge( "ui_public_lobby_filter_advanced_allow_ledge", "-1", FCVAR_ARCHIVE,
                                     "Required advanced match option; -1 accepts any.", true, -1.0f, true,
                                     1.0f );
static ConVar ui_filter_low_health_slow( "ui_public_lobby_filter_advanced_low_health_slow", "-1",
                                         FCVAR_ARCHIVE, "Required advanced match option; -1 accepts any.",
                                         true, -1.0f, true, 1.0f );
static ConVar ui_filter_allow_rescue( "ui_public_lobby_filter_advanced_allow_rescue", "-1", FCVAR_ARCHIVE,
                                      "Required advanced match option; -1 accepts any.", true, -1.0f, true,
                                      1.0f );
static ConVar ui_filter_permanent_death( "ui_public_lobby_filter_advanced_permanent_death", "-1",
                                         FCVAR_ARCHIVE, "Required advanced match option; -1 accepts any.",
                                         true, -1.0f, true, 1.0f );
static ConVar ui_filter_vomit_teammates( "ui_public_lobby_filter_advanced_vomit_teammates", "-1",
                                         FCVAR_ARCHIVE, "Required advanced match option; -1 accepts any.",
                                         true, -1.0f, true, 1.0f );
static ConVar ui_filter_proximity_voice( "ui_public_lobby_filter_advanced_proximity_voice", "-1",
                                         FCVAR_ARCHIVE, "Required advanced match option; -1 accepts any.",
                                         true, -1.0f, true, 2.0f );
static ConVar ui_filter_voice_mouth( "ui_public_lobby_filter_advanced_voice_mouth", "-1", FCVAR_ARCHIVE,
                                     "Required advanced match option; -1 accepts any.", true, -1.0f, true,
                                     1.0f );
static ConVar ui_filter_survivor_hitgroups( "ui_public_lobby_filter_advanced_survivor_hitgroups", "-1",
                                            FCVAR_ARCHIVE, "Required advanced match option; -1 accepts any.",
                                            true, -1.0f, true, 1.0f );
static ConVar ui_filter_magazine_ammo( "ui_public_lobby_filter_advanced_magazine_ammo", "-1", FCVAR_ARCHIVE,
                                       "Required advanced match option; -1 accepts any.", true, -1.0f, true,
                                       1.0f );
static ConVar ui_filter_realistic_injuries( "ui_public_lobby_filter_advanced_realistic_injuries", "-1",
                                            FCVAR_ARCHIVE, "Required advanced match option; -1 accepts any.",
                                            true, -1.0f, true, 1.0f );
static ConVar ui_filter_campaign_slots( "ui_public_lobby_filter_advanced_campaign_slots", "-1", FCVAR_ARCHIVE,
                                        "Required advanced match option; -1 accepts any.", true, -1.0f, true,
                                        8.0f );
static ConVar ui_filter_team_slots( "ui_public_lobby_filter_advanced_team_slots", "-1", FCVAR_ARCHIVE,
                                    "Required advanced match option; -1 accepts any.", true, -1.0f, true,
                                    4.0f );
static ConVar ui_filter_mods( "ui_public_lobby_filter_advanced_mods", "-1", FCVAR_ARCHIVE,
                              "Required advanced match option; -1 accepts any.", true, -1.0f, true, 2.0f );

static ConVar ui_filter_thirdperson_shoulder( "ui_public_lobby_filter_advanced_thirdperson_shoulder", "-1",
                                              FCVAR_ARCHIVE, "Required shoulder camera rule; -1 accepts any.",
                                              true, -1.0f, true, 1.0f );

static ConVar ui_filter_cinematic_camera( "ui_public_lobby_filter_advanced_cinematic_camera", "-1",
                                           FCVAR_ARCHIVE, "Required cinematic camera rule; -1 accepts any.",
                                           true, -1.0f, true, 1.0f );

using namespace L4D360UI;
using namespace vgui;

static ConVar ui_filter_player_votes( "ui_public_lobby_filter_advanced_player_votes", "-1", FCVAR_ARCHIVE );
static ConVar ui_filter_kick_votes( "ui_public_lobby_filter_advanced_kick_votes", "-1", FCVAR_ARCHIVE );
static ConVar ui_filter_weapon_recoil( "ui_public_lobby_filter_advanced_weapon_recoil", "-1", FCVAR_ARCHIVE );
static ConVar ui_filter_vanilla( "ui_public_lobby_filter_advanced_vanilla", "-1", FCVAR_ARCHIVE );
static ConVar ui_filter_active_ragdoll( "ui_public_lobby_filter_advanced_active_ragdoll", "-1", FCVAR_ARCHIVE );
static ConVar ui_filter_vote_calls( "ui_public_lobby_filter_advanced_vote_calls", "-1", FCVAR_ARCHIVE );
static ConVar ui_filter_global_votes( "ui_public_lobby_filter_advanced_global_votes", "-1", FCVAR_ARCHIVE );
static ConVar ui_filter_spectator_votes( "ui_public_lobby_filter_advanced_spectator_votes", "-1", FCVAR_ARCHIVE );
static ConVar ui_filter_all_melee_weapons( "ui_public_lobby_filter_advanced_all_melee_weapons", "-1", FCVAR_ARCHIVE );
static ConVar ui_filter_anticheatz( "ui_public_lobby_filter_advanced_anticheatz", "-1", FCVAR_ARCHIVE,
                                    "Required NoCheatZ audit setting; -1 accepts any.", true, -1.0f, true, 1.0f );
static ConVar ui_filter_improved_votes( "ui_public_lobby_filter_advanced_improved_votes", "-1", FCVAR_ARCHIVE );
static ConVar ui_filter_environment( "ui_public_lobby_filter_advanced_environment", "-1", FCVAR_ARCHIVE );

namespace
{
using TerrorAdvanced::AdvancedOption;
using TerrorAdvanced::options;
const int optionsPerPage = 6;
const int worldCategory = 2;
const int environmentOption = 29;
const int activeRagdollOption = environmentOption + 1;
const int voteCallsOption = activeRagdollOption + 1;
const int globalVotesOption = voteCallsOption + 1;
const int spectatorVotesOption = globalVotesOption + 1;
const int improvedVotesOption = spectatorVotesOption + 1;
const int allMeleeWeaponsOption = improvedVotesOption + 1;
const int anticheatzOption = allMeleeWeaponsOption + 1;
const int vanillaOption = ARRAYSIZE( options );
const AdvancedOption vanillaFilter = { "Vanilla", "vanilla", -1, 0 };
const AdvancedOption &GetDisplayedOption( int index )
{
	return index == vanillaOption ? vanillaFilter : options[index];
}
const char *const environmentLabels[] = {
    "#L4D360UI_Environment_Default", "#L4D360UI_Environment_Random", "#L4D360UI_Environment_Day",
    "#L4D360UI_Environment_Noon", "#L4D360UI_Environment_Night", "#L4D360UI_Environment_Rain",
    "#L4D360UI_Environment_Dawn", "#L4D360UI_Environment_Afternoon",
    "#L4D360UI_Environment_Sunset", "#L4D360UI_Environment_Dusk"
};
COMPILE_TIME_ASSERT( ARRAYSIZE( environmentLabels ) == MapEnvironment::PresetLimit );
// The display order is independent of the matchmaking registry.
const int combatOptions[] = { 3, 4, 7, 14, 17, 18, 27 };
const int healthOptions[] = { 8, 9, 10, 11, 12, 13, 19 };
const int worldOptions[] = { 0, 24, 1, 2, environmentOption, activeRagdollOption };
const int voiceOptions[] = { 15, 16 };
const int teamOptions[] = { 5, 6 };
const int matchOptions[] = { 25, 26, voteCallsOption, globalVotesOption, spectatorVotesOption, improvedVotesOption,
                             allMeleeWeaponsOption, anticheatzOption, 23, 28, 22, vanillaOption };
const int campaignSlotsOption = 20;
const int teamSlotsOption = 21;
const int capacityOptions[] = { campaignSlotsOption, teamSlotsOption };

struct OptionCategory
{
	const int *options;
	int count;
	const char *help;
};
const OptionCategory categories[] = {
	{ combatOptions, ARRAYSIZE( combatOptions ), "#L4D360UI_AdvancedHelp_Combat" },
	{ healthOptions, ARRAYSIZE( healthOptions ), "#L4D360UI_AdvancedHelp_Health" },
	{ worldOptions, ARRAYSIZE( worldOptions ), "#L4D360UI_AdvancedHelp_World" },
	{ voiceOptions, ARRAYSIZE( voiceOptions ), "#L4D360UI_AdvancedHelp_Voice" },
	{ teamOptions, ARRAYSIZE( teamOptions ), "#L4D360UI_AdvancedHelp_Teams" },
	{ matchOptions, ARRAYSIZE( matchOptions ), "#L4D360UI_AdvancedHelp_InGame" },
	{ capacityOptions, ARRAYSIZE( capacityOptions ), "#L4D360UI_AdvancedHelp_Slots" },
};
const int categoryCount = ARRAYSIZE( categories );
const int lobbyCategory = categoryCount - 1;
COMPILE_TIME_ASSERT( ARRAYSIZE( options ) == anticheatzOption + 1 );

// Only expose host rules with a native server consumer. Search filters still use
// the full historical metadata schema, independently of the local implementation.
bool HasNativeHostRule( int option )
{
	switch ( option )
	{
	case 0: // SurvivorRagdolls
	case 24: // RealisticRagdolls
	case 28: // CinematicCamera
	case 3: // CSSWeapons
	case 4: // FriendlyFire
	case allMeleeWeaponsOption:
	case 5: // SurvivorSet
	case 6: // FillBots
	case 7: // PassThrowables
	case 8: // AllowIncap
	case 9: // AllowCrawling (native forward crawl)
	case 10: // AllowLedge
	case 11: // LowHealthSlow
	case 12: // AllowRescue
	case 13: // PermanentDeath
	case 14: // VomitTeammates
	case 15: // ProximityVoice
	case 22: // Mods
	case environmentOption:
	case 23: // ThirdPersonShoulder
	case 27: // WeaponRecoil
	case 17: // SurvivorHitgroups
	case 18: // MagazineAmmo
	case 19: // RealisticInjuries
	case activeRagdollOption:
	case 25: // PlayerVotes
	case 26: // KickVotes
	case voteCallsOption:
	case globalVotesOption:
	case spectatorVotesOption:
	case improvedVotesOption:
		return true;
	default:
		return false;
	}
}

bool IsCapacityOption( int option )
{
	return option == campaignSlotsOption || option == teamSlotsOption;
}

bool VisibleForMode( int option, bool searchFilters, bool campaign )
{
	if ( searchFilters )
		return true;
	return option != vanillaOption && ( !IsCapacityOption( option ) ||
	                                    ( option == campaignSlotsOption ) == campaign );
}

static const char *const presetWritePath = "DEFAULT_WRITE_PATH";
static const char *const presetDirectory = "cfg/advanced_presets";
static const int presetNameLength = 36;

bool HasMatchLobby( IMatchSession *session )
{
	return session && session->GetSessionSettings() &&
	       !Q_stricmp( session->GetSessionSettings()->GetString( "game/state" ), "lobby" ) &&
	       Q_stricmp( session->GetSessionSettings()->GetString( "system/network", "offline" ), "offline" );
}

const char *OptionSuffix( const AdvancedOption &option, int value )
{
	if ( value < 0 )
		return "Any";
	if ( !Q_stricmp( option.name, "CampaignSlots" ) || !Q_stricmp( option.name, "TeamSlots" ) ||
	     !Q_stricmp( option.name, "VoteCalls" ) )
	{
		static char count[16];
		Q_snprintf( count, sizeof( count ), "Count%d", value );
		return count;
	}
	if ( !Q_stricmp( option.name, "Environment" ) )
	{
		const char *values[] = { "Default", "Random", "Day", "Noon", "Night", "Rain",
			"Dawn", "Afternoon", "Sunset", "Dusk" };
		COMPILE_TIME_ASSERT( ARRAYSIZE( values ) == MapEnvironment::PresetLimit );
		return values[clamp( value, int( MapEnvironment::Default ), int( MapEnvironment::PresetLimit ) - 1 )];
	}
	if ( !Q_stricmp( option.name, "ProximityVoice" ) )
	{
		const char *values[] = { "Disabled", "Enabled", "DeadEcho" };
		return values[clamp( value, 0, 2 )];
	}
	if ( !Q_stricmp( option.name, "Mods" ) )
	{
		const char *values[] = { "Default", "Enabled", "Disabled" };
		return values[clamp( value, 0, 2 )];
	}
	if ( !Q_stricmp( option.name, "SurvivorSet" ) )
	{
		const char *values[] = { "Default", "L4D1", "L4D2", "Arcade" };
		return values[clamp( value, 0, ARRAYSIZE( values ) - 1 )];
	}
	if ( !Q_stricmp( option.name, "FriendlyFire" ) )
	{
		const char *values[] = { "Disabled", "Enabled", "Gunfire", "Fire", "Explosions" };
		return values[clamp( value, 0, 4 )];
	}
	return value ? "Enabled" : "Disabled";
}

bool CanEditAdvancedSettings( IMatchSession *session )
{
	if ( !session || !session->GetSessionSystemData() || !session->GetSessionSettings() )
		return false;
	return !Q_stricmp( session->GetSessionSystemData()->GetString( "type" ), "host" ) &&
	       !*session->GetSessionSettings()->GetString( "system/lock" );
}

void LayoutAdvancedFlyout( FlyoutMenu *flyout, int count, bool showAny )
{
	const int inset = scheme()->GetProportionalScaledValue( 4 );
	const int minimumStep = scheme()->GetProportionalScaledValue( 26 );
	int y = inset;
	for ( int row = showAny ? -1 : 0; row < count; ++row )
	{
		if ( L4D360HybridButton *button = dynamic_cast<L4D360HybridButton *>(
		         flyout->FindChildByName( row < 0 ? "BtnAny" : CFmtStr( "Btn%d", row ).Get() ) ) )
		{
			int x, oldY;
			button->GetPos( x, oldY );
			button->SetPos( x, y );
			const int step = MAX( minimumStep, MAX( button->GetTall(), surface()->GetFontTall( button->GetFont() ) ) + inset );
			y += step;
		}
	}
	flyout->SetTall( y );
	if ( Panel *background = flyout->FindChildByName( "PnlBackground" ) )
		background->SetTall( y );
	if ( FlyoutMenu::GetActiveMenu() != flyout )
		flyout->SetVisible( false );
}
}

AdvancedGameSettings::AdvancedGameSettings( Panel *parent, const char *panelName )
    : BaseClass( parent, panelName )
{
	m_pOfflineSettings = NULL;
	m_nCategory = 0;
	m_pPresetList = new ComboBox( this, "CmbPresets", 7, false );
	m_pPresetName = new TextEntry( this, "TxtPresetName" );
	m_pPresetName->SetMaximumCharCount( presetNameLength );
	m_pPresetList->SetVisible( false );
	m_pPresetName->SetVisible( false );
	m_bSearchFilterMode = false;
	m_CachedMode[0] = 0;
	m_bCampaignMode = true;
	m_nTeamSlotMaximum = 4;
	m_environmentMap[0] = 0;
	m_environmentMask = 0;
	SetDeleteSelfOnClose( true );
	SetProportional( true );
	SetUpperGarnishEnabled( true );
	SetLowerGarnishEnabled( true );
}

void AdvancedGameSettings::ApplySchemeSettings( IScheme *scheme )
{
	BaseClass::ApplySchemeSettings( scheme );
	SetPaintBackgroundEnabled( true );
	SetupAsDialogStyle();

}

void AdvancedGameSettings::SetDataSettings( KeyValues *settings )
{
    m_bSearchFilterMode = settings && settings->GetBool( "search_filter" );
    m_pOfflineSettings = NULL;
    m_nCategory = m_nOptionPage = 0;
    m_bShowPresets = false;
}

void AdvancedGameSettings::RefreshOfflineSettings()
{
    GameSettings *parent = dynamic_cast<GameSettings *>( GetNavBack() );
    m_pOfflineSettings = !m_bSearchFilterMode && parent ? parent->GetOfflineAdvancedSettings() : NULL;
}

void AdvancedGameSettings::Activate()
{
    RefreshOfflineSettings();
	BaseClass::Activate();
	m_environmentMap[0] = 0;
	m_environmentMask = 0;
	OnThink();
	if ( m_bShowPresets )
		m_pPresetList->RequestFocus();
	else if ( Panel *category = FindChildByName( "DrpCategory" ) )
		category->NavigateTo();
	if ( CL4DFooterPanel *footer = CL4DBasePanel::GetSingleton().GetFooterPanel() )
	{
		footer->SetButtons( FB_ABUTTON | FB_BBUTTON, FF_AB_ONLY, true );
		footer->SetButtonText( FB_ABUTTON, "#L4D360UI_Select" );
		footer->SetButtonText( FB_BBUTTON, "#L4D360UI_Back" );
		footer->SetHelpText( "" );
		footer->SetShowCloud( false );
	}
}

int AdvancedGameSettings::GetEnvironmentPresetMask( KeyValues *settings )
{
	const char *map = settings ? settings->GetString( "game/mission" ) : "";
	if ( settings && g_pMatchExtTerror && *settings->GetString( "game/campaign" ) )
	{
		const char *resolved = g_pMatchExtTerror->ResolveMapName( settings->GetString( "game/campaign" ),
		    ResolveMissionMode( settings->GetString( "game/mode", "coop" ) ), settings->GetInt( "game/chapter", 1 ) );
		map = resolved ? resolved : "";
	}
	if ( Q_stricmp( m_environmentMap, map ) )
	{
		Q_strncpy( m_environmentMap, map, sizeof( m_environmentMap ) );
		m_environmentMask = ReadMapEnvironmentPresets( m_environmentMap );
	}
	return m_environmentMask;
}

static void SetAdvancedLabelText( Label *label, const char *token )
{
	const auto textIndex = g_pVGuiLocalize->FindIndex( token );
	if ( textIndex == vgui::INVALID_STRING_INDEX || label->GetTextImage()->GetUnlocalizedTextSymbol() != textIndex )
		label->SetText( token );
}

void AdvancedGameSettings::OnThink()
{
	RefreshOfflineSettings();
	BaseClass::OnThink();
	IMatchSession *session = g_pMatchFramework ? g_pMatchFramework->GetMatchSession() : NULL;
	const bool lobbyAvailable = m_bSearchFilterMode || ( !m_pOfflineSettings && HasMatchLobby( session ) );
	const bool editable = m_bSearchFilterMode || m_pOfflineSettings || CanEditAdvancedSettings( session );
	Panel *category = FindChildByName( "DrpCategory" );
	if ( DropDownMenu *menu = dynamic_cast<DropDownMenu *>( category ) )
	{
		menu->SetVisible( !m_bShowPresets );
		menu->SetCurrentSelection( CFmtStr( "Category%d", m_nCategory ), false );
	}
	if ( FlyoutMenu *flyout = dynamic_cast<FlyoutMenu *>( FindChildByName( "FlmCategory" ) ) )
		LayoutAdvancedFlyout( flyout, categoryCount, false );
	KeyValues *settings =
	    m_pOfflineSettings ? m_pOfflineSettings : ( session ? session->GetSessionSettings() : NULL );
	const char *mode = settings ? settings->GetString( "game/mode", "coop" ) : "coop";
	if ( Q_stricmp( m_CachedMode, mode ) )
	{
		Q_strncpy( m_CachedMode, mode, sizeof( m_CachedMode ) );
		m_bCampaignMode = TerrorModeSupportsExtraSurvivors( mode );
		m_nTeamSlotMaximum =
		    TerrorModeAllowsInfected( mode ) ? 4 : clamp( GetTerrorLobbyPlayerLimit( mode ), 1, 4 );
	}
	const int environmentMask = m_nCategory == worldCategory && !m_bSearchFilterMode ? GetEnvironmentPresetMask( settings ) : 0;
	const OptionCategory &group = categories[m_nCategory];
	int displayed[vanillaOption + 1];
	int count = 0;
	for ( int i = 0; i < group.count; ++i )
	{
		if ( VisibleForMode( group.options[i], m_bSearchFilterMode, m_bCampaignMode ) )
			displayed[count++] = group.options[i];
	}

	m_nOptionPageCount = MAX( 1, ( count + optionsPerPage - 1 ) / optionsPerPage );
	m_nOptionPage = clamp( m_nOptionPage, 0, m_nOptionPageCount - 1 );
	const int start = m_nOptionPage * optionsPerPage;
	const int end = MIN( start + optionsPerPage, count );
	const char *help = group.help;
	char helpToken[96];
	int helpPriority = 0;
	for ( int i = 0; i <= vanillaOption; ++i )
	{
		const AdvancedOption &option = GetDisplayedOption( i );
		char dropdown[64], flyoutName[64], selection[64];
		int position = start;
		while ( position < end && displayed[position] != i )
			++position;
		const bool visible = !m_bShowPresets && position < end;
		const bool applicable = ( m_bSearchFilterMode || HasNativeHostRule( i ) ) &&
		                        ( i != environmentOption || m_bSearchFilterMode || environmentMask != 0 ) &&
		                        ( !IsCapacityOption( i ) || lobbyAvailable );
		Q_snprintf( dropdown, sizeof( dropdown ), "Drp%s", option.name );
		Q_snprintf( flyoutName, sizeof( flyoutName ), "Flm%s", option.name );
		DropDownMenu *menu = dynamic_cast<DropDownMenu *>( FindChildByName( dropdown ) );
		FlyoutMenu *flyout = dynamic_cast<FlyoutMenu *>( FindChildByName( flyoutName ) );
		if ( menu )
			menu->SetVisible( visible );
		if ( ( !visible || !editable || !applicable ) && flyout && flyout->IsVisible() )
			flyout->CloseMenu( menu );
		if ( !visible || !menu )
			continue;

		ConVarRef preference( CFmtStr( "ui_public_lobby_filter_advanced_%s", option.key ), true );
		int selected = m_bSearchFilterMode ? ( preference.IsValid() ? preference.GetInt() : -1 ) :
		    ( settings ? settings->GetInt( CFmtStr( "game/advanced/%s", option.key ), option.initial ) : option.initial );
		if ( i == environmentOption && !m_bSearchFilterMode && !MapEnvironment::CanSelect( environmentMask, selected ) )
			selected = MapEnvironment::Default;
		Q_snprintf( selection, sizeof( selection ), "%s%s", option.name, OptionSuffix( option, selected ) );
		if ( flyout )
		{
			if ( Panel *any = flyout->FindChildByName( "BtnAny" ) )
				any->SetVisible( m_bSearchFilterMode );
			LayoutAdvancedFlyout( flyout, option.maximum + 1, m_bSearchFilterMode );
			for ( int row = 0; row <= option.maximum; ++row )
			{
				char name[16];
				Q_snprintf( name, sizeof( name ), "Btn%d", row );
				if ( Panel *button = flyout->FindChildByName( name ) )
				{
					if ( i == 5 )
						button->SetEnabled( m_bSearchFilterMode || row <= 2 );
					if ( i == environmentOption )
						button->SetEnabled( m_bSearchFilterMode || MapEnvironment::CanSelect( environmentMask, row ) );
					if ( !Q_stricmp( option.name, "TeamSlots" ) )
						button->SetEnabled( m_bSearchFilterMode || row <= m_nTeamSlotMaximum );
					char previous[16], next[16];
					Q_snprintf( previous, sizeof( previous ), "Btn%d", row ? row - 1 : option.maximum );
					Q_snprintf( next, sizeof( next ), "Btn%d", row < option.maximum ? row + 1 : 0 );
					button->SetNavUp(
					    flyout->FindChildByName( row == 0 && m_bSearchFilterMode ? "BtnAny" : previous ) );
					button->SetNavDown( flyout->FindChildByName(
					    row == option.maximum && m_bSearchFilterMode ? "BtnAny" : next ) );
				}
			}
		}
		int x, y;
		menu->GetPos( x, y );
		menu->SetPos( x, scheme()->GetProportionalScaledValue( 112 + ( position - start ) * 23 ) );
		menu->SetCurrentSelection( selection, false );
		if ( L4D360HybridButton *button = dynamic_cast<L4D360HybridButton *>( menu->FindChildByName( "BtnDropButton" ) ) )
		{
			button->SetEnabled( editable && applicable );
			const int priority = flyout && FlyoutMenu::GetActiveMenu() == flyout ? 3 :
			    button->IsCursorOver() ? 2 : ( button->HasFocus() || button->IsArmed() ? 1 : 0 );
			if ( priority > helpPriority )
			{
				helpPriority = priority;
				Q_snprintf( helpToken, sizeof( helpToken ), "#L4D360UI_AdvancedHelp_%s", option.name );
				help = !m_bSearchFilterMode && !HasNativeHostRule( i ) ? "#L4D360UI_LobbyAdvanced_ReadOnly" :
				       i == environmentOption && !applicable ? "#L4D360UI_AdvancedHelp_EnvironmentUnavailable" : helpToken;
			}
		}
	}

	const bool showPages = !m_bShowPresets && m_nOptionPageCount > 1;
	Panel *previous = FindChildByName( "BtnPrevPage" );
	Panel *next = FindChildByName( "BtnNextPage" );
	if ( previous && next )
	{
		previous->SetVisible( showPages );
		next->SetVisible( showPages );
		previous->SetEnabled( m_nOptionPage > 0 );
		next->SetEnabled( m_nOptionPage + 1 < m_nOptionPageCount );
		previous->SetNavRight( next );
		next->SetNavLeft( previous );
	}
	if ( Label *page = dynamic_cast<Label *>( FindChildByName( "LblPageNumber" ) ) )
	{
		page->SetVisible( showPages );
		if ( showPages )
		{
			wchar_t current[12], total[12], text[96];
			V_snwprintf( current, ARRAYSIZE( current ), L"%d", m_nOptionPage + 1 );
			V_snwprintf( total, ARRAYSIZE( total ), L"%d", m_nOptionPageCount );
			if ( const wchar_t *format = g_pVGuiLocalize->Find( "#L4D360UI_Advanced_PageNumber" ) )
			{
				g_pVGuiLocalize->ConstructString( text, sizeof( text ), format, 2, current, total );
				page->SetText( text );
			}
		}
	}
	if ( Label *hint = dynamic_cast<Label *>( FindChildByName( "LblOptionHelp" ) ) )
	{
		hint->SetVisible( !m_bShowPresets );
		if ( !m_bShowPresets )
			SetAdvancedLabelText( hint, !editable ? "#L4D360UI_LobbyAdvanced_ReadOnly" :
			    m_nCategory == lobbyCategory && !lobbyAvailable ? "#L4D360UI_AdvancedLobbyOnly" : help );
	}

	Panel *back = FindChildByName( "BtnBack" );
	Panel *presets = FindChildByName( "BtnPresets" );
	if ( presets )
		presets->SetVisible( editable && !m_bShowPresets );
	L4D360HybridButton *reset = dynamic_cast<L4D360HybridButton *>( FindChildByName( "BtnDefaults" ) );
	if ( reset )
	{
		reset->SetVisible( editable && !m_bShowPresets );
		SetAdvancedLabelText( reset, m_bSearchFilterMode ? "#L4D360UI_Advanced_ClearFilters" : "#L4D360UI_AdvancedDefaults" );
	}
	if ( m_bShowPresets )
	{
		if ( Panel *load = FindChildByName( "BtnApplyPreset" ) )
			load->SetEnabled( editable );
		if ( Panel *save = FindChildByName( "BtnSavePreset" ) )
		{
			save->SetEnabled( editable );
			if ( back )
				back->SetNavUp( save );
		}
		if ( back )
			back->SetNavDown( m_pPresetList );
		return;
	}

	// Build the controller loop from this page's enabled controls.
	CUtlVector<Panel *> navigation;
	if ( category )
		navigation.AddToTail( category );
	for ( int row = start; row < end; ++row )
	{
		DropDownMenu *menu = dynamic_cast<DropDownMenu *>(
		    FindChildByName( CFmtStr( "Drp%s", GetDisplayedOption( displayed[row] ).name ) ) );
		if ( menu && dynamic_cast<L4D360HybridButton *>( menu->FindChildByName( "BtnDropButton" ) ) && dynamic_cast<L4D360HybridButton *>( menu->FindChildByName( "BtnDropButton" ) )->IsEnabled() )
			navigation.AddToTail( menu );
	}
	if ( showPages && previous && previous->IsEnabled() )
		navigation.AddToTail( previous );
	if ( showPages && next && next->IsEnabled() )
		navigation.AddToTail( next );
	if ( editable && reset )
		navigation.AddToTail( reset );
	if ( editable && presets )
		navigation.AddToTail( presets );
	if ( back )
		navigation.AddToTail( back );
	for ( int i = 0; i < navigation.Count(); ++i )
	{
		navigation[i]->SetNavUp( navigation[( i + navigation.Count() - 1 ) % navigation.Count()] );
		navigation[i]->SetNavDown( navigation[( i + 1 ) % navigation.Count()] );
	}
}

void AdvancedGameSettings::ChangePage( int direction )
{
	const int page = clamp( m_nOptionPage + direction, 0, m_nOptionPageCount - 1 );
	if ( m_bShowPresets || page == m_nOptionPage )
		return;
	if ( FlyoutMenu *menu = FlyoutMenu::GetActiveMenu() )
		menu->CloseMenu( NULL );
	m_nOptionPage = page;
	OnThink();

	const bool nextAvailable = m_nOptionPage + 1 < m_nOptionPageCount;
	const bool focusNext = nextAvailable && ( direction > 0 || m_nOptionPage == 0 );
	if ( Panel *button = FindChildByName( focusNext ? "BtnNextPage" : "BtnPrevPage" ) )
		button->NavigateTo();
}

void AdvancedGameSettings::ShowPresets( bool show )
{
	if ( show && !m_bSearchFilterMode && !m_pOfflineSettings &&
	     !CanEditAdvancedSettings( g_pMatchFramework ? g_pMatchFramework->GetMatchSession() : NULL ) )
		return;

	if ( FlyoutMenu *menu = FlyoutMenu::GetActiveMenu() )
		menu->CloseMenu( NULL );
	m_bShowPresets = show;
	const char *controls[] = { "CmbPresets", "TxtPresetName", "LblSavedPresets", "LblNewPreset",
	                           "LblPresetStatus", "BtnApplyPreset", "BtnSavePreset" };
	for ( const char *name : controls )
	{
		if ( Panel *control = FindChildByName( name ) )
			control->SetVisible( show );
	}
	if ( show )
	{
		m_pPresetName->SetText( "" );
		SetPresetStatus( "" );
		RefreshPresetList();
		m_pPresetList->RequestFocus();
	}
	else
		m_pPresetList->HideMenu();

	OnThink();
	if ( !show )
	{
		Panel *focus = FindChildByName( "BtnPresets" );
		if ( !focus || !focus->IsVisible() )
			focus = FindChildByName( "DrpCategory" );
		if ( focus )
			focus->NavigateTo();
	}
}

void AdvancedGameSettings::SetPresetStatus( const char *token )
{
	if ( Label *status = dynamic_cast<Label *>( FindChildByName( "LblPresetStatus" ) ) )
		status->SetText( token );
}

void AdvancedGameSettings::RefreshPresetList( const char *selectName )
{
	m_pPresetList->RemoveAll();
	KeyValues::AutoDelete defaults( new KeyValues( "AdvancedPreset" ) );
	KeyValues *rules = defaults->FindKey( "rules", true );
	const int count = m_bSearchFilterMode ? vanillaOption + 1 : vanillaOption;
	for ( int i = 0; i < count; ++i )
	{
		const AdvancedOption &option = GetDisplayedOption( i );
		if ( m_bSearchFilterMode || !IsCapacityOption( i ) )
			rules->SetInt( option.key, m_bSearchFilterMode ? -1 : option.initial );
	}

	int selected = m_pPresetList->AddItem( m_bSearchFilterMode ? "#L4D360UI_AdvancedPreset_NoFilters" :
	                                      "#L4D360UI_AdvancedPreset_Default", defaults );
	KeyValues::AutoDelete alternate( defaults->MakeCopy() );
	alternate->FindKey( "rules" )->SetInt( m_bSearchFilterMode ? "vanilla" : "friendly_fire", 0 );
	m_pPresetList->AddItem( m_bSearchFilterMode ? "#L4D360UI_AdvancedFilters_VanillaOnly" :
	                       "#L4D360UI_AdvancedPreset_NoFriendlyFire", alternate );
	if ( !g_pFullFileSystem )
	{
		m_pPresetList->ActivateItem( selected );
		return;
	}

	const CFmtStr pattern( "%s/%s_*.txt", presetDirectory, m_bSearchFilterMode ? "search" : "match" );
	FileFindHandle_t find = FILESYSTEM_INVALID_FIND_HANDLE;
	for ( const char *file = g_pFullFileSystem->FindFirstEx( pattern, presetWritePath, &find );
	      file; file = g_pFullFileSystem->FindNext( find ) )
	{
		if ( g_pFullFileSystem->FindIsDirectory( find ) )
			continue;
		KeyValues::AutoDelete preset( new KeyValues( "AdvancedPreset" ) );
		preset->UsesEscapeSequences( true );
		if ( !preset->LoadFromFile( g_pFullFileSystem, CFmtStr( "%s/%s", presetDirectory, file ), presetWritePath ) ||
		     !preset->FindKey( "rules" ) )
			continue;
		const char *name = preset->GetString( "name" );
		if ( !*name )
			continue;
		wchar_t label[presetNameLength + 1];
		V_UTF8ToUnicode( name, label, sizeof( label ) );
		const int item = m_pPresetList->AddItem( label, preset );
		if ( MenuItem *entry = m_pPresetList->GetMenu()->GetMenuItem( item ) )
			entry->SetText( label );
		if ( selectName && !Q_strcmp( selectName, name ) )
			selected = item;
	}
	if ( find != FILESYSTEM_INVALID_FIND_HANDLE )
		g_pFullFileSystem->FindClose( find );
	m_pPresetList->ActivateItem( selected );
}

void AdvancedGameSettings::SavePreset()
{
	IMatchSession *session = g_pMatchFramework ? g_pMatchFramework->GetMatchSession() : NULL;
	if ( !m_bSearchFilterMode && !m_pOfflineSettings && !CanEditAdvancedSettings( session ) )
		return;
	if ( !g_pFullFileSystem )
	{
		SetPresetStatus( "#L4D360UI_AdvancedPreset_WriteFailed" );
		return;
	}
	wchar_t inputName[presetNameLength + 1];
	char name[presetNameLength * 4 + 1] = {};
	m_pPresetName->GetText( inputName, sizeof( inputName ) );
	V_UnicodeToUTF8( inputName, name, sizeof( name ) );
	V_StrTrim( name );
	if ( !*name )
	{
		SetPresetStatus( "#L4D360UI_AdvancedPreset_EnterName" );
		m_pPresetName->RequestFocus();
		return;
	}
	for ( int i = 0; i < m_pPresetList->GetItemCount(); ++i )
	{
		const int itemId = m_pPresetList->GetItemIDFromRow( i );
		wchar_t label[128];
		char existing[sizeof( name )];
		m_pPresetList->GetItemText( itemId, label, sizeof( label ) );
		V_UnicodeToUTF8( label, existing, sizeof( existing ) );
		if ( !Q_stricmp( name, existing ) )
		{
			SetPresetStatus( "#L4D360UI_AdvancedPreset_NameInUse" );
			m_pPresetName->RequestFocus();
			return;
		}
	}

	KeyValues::AutoDelete preset( new KeyValues( "AdvancedPreset" ) );
	preset->UsesEscapeSequences( true );
	preset->SetString( "name", name );
	KeyValues *rules = preset->FindKey( "rules", true );
	KeyValues *settings = m_pOfflineSettings ? m_pOfflineSettings : ( session ? session->GetSessionSettings() : NULL );
	const int count = m_bSearchFilterMode ? vanillaOption + 1 : vanillaOption;
	for ( int i = 0; i < count; ++i )
	{
		const AdvancedOption &option = GetDisplayedOption( i );
		if ( m_bSearchFilterMode )
		{
			ConVarRef preference( CFmtStr( "ui_public_lobby_filter_advanced_%s", option.key ), true );
			rules->SetInt( option.key, preference.IsValid() ? preference.GetInt() : -1 );
		}
		else if ( settings )
			rules->SetInt( option.key, settings->GetInt( CFmtStr( "game/advanced/%s", option.key ), option.initial ) );
	}

	g_pFullFileSystem->CreateDirHierarchy( presetDirectory, presetWritePath );
	char path[MAX_PATH];
	int number = 0;
	do
	{
		Q_snprintf( path, sizeof( path ), "%s/%s_%06d.txt", presetDirectory, m_bSearchFilterMode ? "search" : "match",
		            ++number );
	} while ( g_pFullFileSystem->FileExists( path, presetWritePath ) );
	const CFmtStr temporary( "%s.tmp", path );
	if ( !preset->SaveToFile( g_pFullFileSystem, temporary, presetWritePath ) ||
	     !g_pFullFileSystem->RenameFile( temporary, path, presetWritePath ) )
	{
		g_pFullFileSystem->RemoveFile( temporary, presetWritePath );
		SetPresetStatus( "#L4D360UI_AdvancedPreset_WriteFailed" );
		return;
	}
	m_pPresetName->SetText( "" );
	RefreshPresetList( name );
	SetPresetStatus( "#L4D360UI_AdvancedPreset_Saved" );
}

const char *AdvancedGameSettings::ApplyMatchValues( KeyValues *values )
{
	IMatchSession *session = g_pMatchFramework ? g_pMatchFramework->GetMatchSession() : NULL;
	if ( !m_pOfflineSettings && !CanEditAdvancedSettings( session ) )
		return "#L4D360UI_LobbyAdvanced_ReadOnly";
	KeyValues *current = m_pOfflineSettings ? m_pOfflineSettings : session->GetSessionSettings();
	const char *mode = current->GetString( "game/mode", "coop" );
	const bool campaign = TerrorModeSupportsExtraSurvivors( mode );
	const bool lobbyAvailable = !m_pOfflineSettings && HasMatchLobby( session );
	const int maxTeamSlots = TerrorModeAllowsInfected( mode ) ? 4 : clamp( GetTerrorLobbyPlayerLimit( mode ), 1, 4 );
	KeyValues::AutoDelete candidate( current->MakeCopy() );
	KeyValues::AutoDelete update( new KeyValues( "update" ) );
	bool skipped = false;
	for ( int i = 0; i < vanillaOption; ++i )
	{
		const AdvancedOption &option = options[i];
		const int value = values->GetInt( option.key, -1 );
		if ( value < 0 || value > option.maximum || !VisibleForMode( i, false, campaign ) )
			continue;
		const CFmtStr key( "game/advanced/%s", option.key );
		if ( current->GetInt( key, option.initial ) == value )
			continue;
		if ( !HasNativeHostRule( i ) || ( i == 5 && value > 2 ) || ( IsCapacityOption( i ) && ( !lobbyAvailable || ( i == teamSlotsOption && value > maxTeamSlots ) ) ) ||
		     ( i == environmentOption && value != MapEnvironment::Default &&
		       !MapEnvironment::CanSelect( GetEnvironmentPresetMask( current ), value ) ) )
		{
			skipped = true;
			continue;
		}
		candidate->SetInt( key, value );
		update->SetInt( CFmtStr( "update/%s", key.Get() ), value );
	}
	if ( GetTerrorConfiguredPlayerLimit( candidate ) < current->GetInt( "members/numPlayers", 1 ) )
		return "#L4D360UI_AdvancedPreset_TooManyPlayers";
	if ( KeyValues *changes = update->FindKey( "update", false ) )
	{
		if ( m_pOfflineSettings )
			m_pOfflineSettings->MergeFrom( changes, KeyValues::MERGE_KV_UPDATE );
		else
			session->UpdateSessionSettings( update );
	}
	return skipped ? "#L4D360UI_AdvancedPreset_AppliedAvailable" : "#L4D360UI_AdvancedPreset_Applied";
}

void AdvancedGameSettings::ApplyPreset()
{
	KeyValues *preset = m_pPresetList->GetActiveItemUserData();
	KeyValues *rules = preset ? preset->FindKey( "rules" ) : NULL;
	if ( !rules )
		return;
	if ( m_bSearchFilterMode )
	{
		for ( int i = 0; i <= vanillaOption; ++i )
		{
			const AdvancedOption &option = GetDisplayedOption( i );
			const int value = rules->GetInt( option.key, -1 );
			if ( value < -1 || value > option.maximum )
				continue;
			ConVarRef preference( CFmtStr( "ui_public_lobby_filter_advanced_%s", option.key ), true );
			if ( preference.IsValid() )
				preference.SetValue( value );
		}
		SetPresetStatus( "#L4D360UI_AdvancedPreset_Applied" );
	}
	else
		SetPresetStatus( ApplyMatchValues( rules ) );
}

void AdvancedGameSettings::RestoreDefaults()
{
	if ( m_bSearchFilterMode )
	{
		for ( int i = 0; i <= vanillaOption; ++i )
		{
			ConVarRef preference( CFmtStr( "ui_public_lobby_filter_advanced_%s", GetDisplayedOption( i ).key ), true );
			if ( preference.IsValid() )
				preference.SetValue( -1 );
		}
	}
	else
	{
		KeyValues::AutoDelete defaults( new KeyValues( "rules" ) );
		for ( const AdvancedOption &option : options )
			defaults->SetInt( option.key, option.initial );
		const char *status = ApplyMatchValues( defaults );
		if ( Q_strcmp( status, "#L4D360UI_AdvancedPreset_Applied" ) )
			CL4DBasePanel::GetSingleton().PlayUISound( UISOUND_INVALID );
	}
	OnThink();
}

void AdvancedGameSettings::OnKeyCodePressed( KeyCode code )
{
	const auto base = GetBaseButtonCode( code );
	if ( m_bShowPresets && ( base == KEY_XBUTTON_B || code == KEY_ESCAPE ) )
	{
		if ( m_pPresetList->IsDropdownVisible() )
			m_pPresetList->HideMenu();
		else
			ShowPresets( false );
		return;
	}
	if ( !m_bShowPresets && !FlyoutMenu::GetActiveMenu() && ( base == KEY_PAGEUP || base == KEY_PAGEDOWN ) )
	{
		ChangePage( base == KEY_PAGEUP ? -1 : 1 );
		return;
	}
	BaseClass::OnKeyCodePressed( code );
}

void AdvancedGameSettings::OnCommand( const char *command )
{
	RefreshOfflineSettings();
	if ( !Q_stricmp( command, "Presets" ) )
	{
		ShowPresets( true );
		return;
	}
	if ( m_bShowPresets )
	{
		if ( !Q_stricmp( command, "ApplyPreset" ) )
			ApplyPreset();
		else if ( !Q_stricmp( command, "SavePreset" ) )
			SavePreset();
		else if ( !Q_stricmp( command, "Back" ) )
			OnKeyCodePressed( KEY_XBUTTON_B );
		return;
	}
	if ( !Q_stricmp( command, "PrevPage" ) || !Q_stricmp( command, "NextPage" ) )
	{
		ChangePage( !Q_stricmp( command, "PrevPage" ) ? -1 : 1 );
		return;
	}
	IMatchSession *activeSession = g_pMatchFramework ? g_pMatchFramework->GetMatchSession() : NULL;
	const bool lobbyAvailable =
	    m_bSearchFilterMode || ( !m_pOfflineSettings && HasMatchLobby( activeSession ) );
	if ( !Q_strncmp( command, "Category", 8 ) && command[8] >= '0' && command[8] < '0' + categoryCount &&
	     !command[9] )
	{
		m_nCategory = command[8] - '0';
		m_nOptionPage = 0;
		OnThink();
		return;
	}
	if ( !Q_stricmp( command, "Defaults" ) )
	{
		RestoreDefaults();
		return;
	}
	for ( int i = 0; i < vanillaOption + ( m_bSearchFilterMode ? 1 : 0 ); ++i )
	{
		const AdvancedOption &option = GetDisplayedOption( i );
		for ( int value = m_bSearchFilterMode ? -1 : 0; value <= option.maximum; ++value )
		{
			char candidate[64], key[128];
			Q_snprintf( candidate, sizeof( candidate ), "%s%s", option.name, OptionSuffix( option, value ) );
			if ( Q_stricmp( command, candidate ) )
				continue;
			if ( ( !m_bSearchFilterMode && ( !HasNativeHostRule( i ) || ( i == 5 && value > 2 ) ) ) ||
			     !VisibleForMode( i, m_bSearchFilterMode, m_bCampaignMode ) ||
			     ( IsCapacityOption( i ) && !lobbyAvailable ) ||
			     ( !m_bSearchFilterMode && i == teamSlotsOption && value > m_nTeamSlotMaximum ) )
				return;
			IMatchSession *session = g_pMatchFramework ? g_pMatchFramework->GetMatchSession() : NULL;
			Q_snprintf( key, sizeof( key ), "game/advanced/%s", option.key );
			if ( m_bSearchFilterMode )
			{
				char name[128];
				Q_snprintf( name, sizeof( name ), "ui_public_lobby_filter_advanced_%s", option.key );
				ConVarRef preference( name, true );
				if ( preference.IsValid() )
					preference.SetValue( value );
				OnThink();
				return;
			}
			KeyValues *current =
			    m_pOfflineSettings ? m_pOfflineSettings : ( session ? session->GetSessionSettings() : NULL );
			if ( i == environmentOption && !MapEnvironment::CanSelect( GetEnvironmentPresetMask( current ), value ) )
			{
				CL4DBasePanel::GetSingleton().PlayUISound( UISOUND_INVALID );
				return;
			}
			if ( current &&
			     ( !Q_stricmp( option.name, "CampaignSlots" ) || !Q_stricmp( option.name, "TeamSlots" ) ) )
			{
				KeyValues *candidate = current->MakeCopy();
				candidate->SetInt( key, value );
				const bool tooSmall =
				    GetTerrorConfiguredPlayerLimit( candidate ) < current->GetInt( "members/numPlayers", 1 );
				candidate->deleteThis();
				if ( tooSmall )
				{
					CL4DBasePanel::GetSingleton().PlayUISound( UISOUND_INVALID );
					return;
				}
			}
			if ( m_pOfflineSettings )
			{
				m_pOfflineSettings->SetInt( key, value );
				return;
			}
			if ( !CanEditAdvancedSettings( session ) )
				return;
			KeyValues *update = new KeyValues( "update" );
			char updateKey[160];
			Q_snprintf( updateKey, sizeof( updateKey ), "update/%s", key );
			update->SetInt( updateKey, value );
			session->UpdateSessionSettings( update );
			update->deleteThis();
			return;
		}
	}
	if ( !Q_stricmp( command, "Back" ) )
		OnKeyCodePressed( KEY_XBUTTON_B );
	else
		BaseClass::OnCommand( command );
}

void AdvancedGameSettings::PaintBackground()
{
	const char *title = m_bSearchFilterMode ? "#L4D360UI_AdvancedFilters_Title" : "#L4D360UI_LobbyAdvanced_Title";
	const char *description = m_bSearchFilterMode ? "#L4D360UI_AdvancedFilters_Description" : "#L4D360UI_LobbyAdvanced_Description";
	if ( m_bShowPresets )
	{
		title = "#L4D360UI_AdvancedPreset_Title";
		description = m_bSearchFilterMode ? "#L4D360UI_AdvancedPreset_FilterDescription" : "#L4D360UI_AdvancedPreset_MatchDescription";
	}
	DrawDialogBackground( title, NULL, description, NULL, NULL, true );
}

void AdvancedGameSettings::OnClose()
{
	if ( m_bSearchFilterMode )
	{
		engine->ClientCmd_Unrestricted( "host_writeconfig\n" );
		if ( FoundPublicGames *parent = static_cast<FoundPublicGames *>(
		         CL4DBasePanel::GetSingleton().GetWindow( WT_FOUNDPUBLICGAMES ) ) )
			parent->OnCommand( "AdvancedFiltersChanged" );
	}
	m_pOfflineSettings = NULL;
	BaseClass::OnClose();
}
