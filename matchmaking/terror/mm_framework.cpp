#include "tier0/platform.h"
#include "tier0/icommandline.h"
#include "tier1/utlvector.h"
#include "tier1/utlstringmap.h"
#include "tier1/utlstring.h"
#include "tier1/strtools.h"
#include "tier1/tier1.h"
#include "tier2/tier2.h"
#include "matchext_terror.h"
#include "mm_title_gamesettingsmgr.h"
#include "mm_loading_metadata.h"
#include "matchmaking/iterror_match_host.h"
#include "matchmaking/terror/terror_mode_metadata.h"
#include "steam/steam_api.h"
#include "tier1/fmtstr.h"
#include "tier1/convar.h"
#include "engine/ienginelobbyvoice.h"
#include "engine/inetsupport.h"
#include "cdll_int.h"
#include "matchmaking/imatchnetworkmsg.h"
#include "netmessages_signon.h"
#ifdef _WIN32
#pragma comment(lib, "ws2_32.lib")
#endif
#include "terror_server_rules.h"
#include "filesystem.h"
#include "vstdlib/random.h"
#include "matchmaking/cstrike15/imatchext_cstrike15.h"

static ConVar net_allow_multicast(
    "net_allow_multicast", "1", FCVAR_ARCHIVE,
    "Automatically discover games on the local network using LAN broadcasts." );

// Steam's implicit default excludes distant regions. Keep this configurable
// instead of hard-coding a continent or altering the game transport.
static ConVar mm_lobby_search_distance( "mm_lobby_search_distance", "3", FCVAR_ARCHIVE,
    "Steam lobby search scope: 0 nearby, 1 regional, 2 interregional, 3 worldwide.", true, 0, true, 3 );

static void ApplyTerrorLobbySearchDistance( ISteamMatchmaking *mm )
{
	mm->AddRequestLobbyListDistanceFilter( static_cast<ELobbyDistanceFilter>( mm_lobby_search_distance.GetInt() ) );
}

static ITerrorMatchHost *s_Host;
static void UpdateSteamLobby( KeyValues *settings );
static void UpdateSteamPresence( KeyValues *settings );
static void DispatchSessionCommand( KeyValues *settings, KeyValues *command );
static void JoinTerrorLobby( CSteamID lobby );
// Native offline lifecycle (mm_session_offline_custom.cpp); compatibility
// framework supplies its state and event subscription, not its own policy.
extern void L4D2UpdateOfflineSession( KeyValues *settings, bool &ready, IMatchEventsSubscription *events );

// Match the retail InitializeGameSettings policy: a random built-in mission
// for campaign modes, and a random installed chapter for single-map modes.
static bool SelectQuickMatchMission( KeyValues *settings )
{
	const char *mode = ResolveMissionMode( settings->GetString( "game/mode", "coop" ) );
	const bool single = !Q_stricmp( mode, "survival" ) || !Q_stricmp( mode, "scavenge" ) ||
	                    !Q_stricmp( mode, "survivorsvssurvivors" );
	const char *requested = settings->GetString( "game/campaign" );
	const int requestedChapter = settings->GetInt( "game/chapter", 0 );
	CUtlVector<const MissionInfo_t *> missions;
	MatchExtTerror().GetCampaignList( missions );
	struct Choice { const MissionInfo_t *mission; const MissionChapterInfo_t *chapter; };
	CUtlVector<Choice> choices;
	for ( int i = 0; i < missions.Count(); ++i )
	{
		const MissionInfo_t *mission = missions[i];
		if ( !mission->m_bBuiltin || !Q_stricmp( mission->m_strName.Get(), "credits" ) ||
		     ( *requested && Q_stricmp( requested, "any" ) && Q_stricmp( requested, mission->m_strName.Get() ) ) )
			continue;
		const MissionModeInfo_t *info = mission->FindMode( mode );
		if ( !info )
			continue;
		// On the development AppID, ownership of retail DLC cannot be queried
		// through SteamApps. Mounted content is the actual availability check.
		if ( !single && requestedChapter <= 0 )
		{
			bool installed = g_pFullFileSystem != NULL;
			for ( int k = 0; installed && k < info->m_Chapters.Count(); ++k )
				installed = !info->m_Chapters[k].m_strMap.IsEmpty() &&
				    g_pFullFileSystem->FileExists( CFmtStr( "maps/%s.bsp", info->m_Chapters[k].m_strMap.Get() ), "GAME" );
			if ( !installed )
				continue;
		}
		for ( int k = 0; k < info->m_Chapters.Count(); ++k )
		{
			const MissionChapterInfo_t *chapter = &info->m_Chapters[k];
			if ( ( requestedChapter > 0 && chapter->m_nChapter != requestedChapter ) ||
			     ( requestedChapter <= 0 && !single && chapter->m_nChapter != 1 ) ||
			     chapter->m_strMap.IsEmpty() || !g_pFullFileSystem ||
			     !g_pFullFileSystem->FileExists( CFmtStr( "maps/%s.bsp", chapter->m_strMap.Get() ), "GAME" ) )
				continue;
			Choice choice = { mission, chapter };
			choices.AddToTail( choice );
		}
	}
	if ( !choices.Count() )
		return false;
	const Choice &choice = choices[RandomInt( 0, choices.Count() - 1 )];
	settings->SetString( "game/campaign", choice.mission->m_strName.Get() );
	settings->SetInt( "game/chapter", choice.chapter->m_nChapter );
	settings->SetString( "game/mission", choice.chapter->m_strMap.Get() );
	PopulateMissionInfoSettings( settings, choice.mission );
	Msg( "[Matchmaking] Selected installed mission %s, chapter %d (%s).\n",
	     choice.mission->m_strName.Get(), choice.chapter->m_nChapter, choice.chapter->m_strMap.Get() );
	return true;
}
static void InitializeTerrorSessionSettings( KeyValues *settings )
{
	if ( !*settings->GetString( "game/mode" ) )
		settings->SetString( "game/mode", "coop" );
	if ( !*settings->GetString( "game/difficulty" ) )
		settings->SetString( "game/difficulty", "normal" );

	const bool offline = !Q_stricmp( settings->GetString( "system/network", "offline" ), "offline" );
	const char *server = settings->GetString( "options/server" );
	if ( !offline && ( !*server || !Q_stricmp( server, "any" ) ) )
		settings->SetString( "options/server", "listen" );

	const char *campaign = settings->GetString( "game/campaign" );
	const bool hasCampaign = *campaign && Q_stricmp( campaign, "any" );
	if ( hasCampaign || *settings->GetString( "game/mission" ) )
	{
		if ( hasCampaign && !settings->GetInt( "game/chapter" ) )
			settings->SetInt( "game/chapter", 1 );
		return;
	}

	const char *play = settings->GetString( "options/play" );
	if ( !Q_stricmp( play, "commentary" ) || !Q_stricmp( play, "credits" ) )
	{
		settings->SetString( "game/campaign", !Q_stricmp( play, "credits" ) ? "credits" : "L4D2C5" );
		settings->SetInt( "game/chapter", 1 );
		settings->SetString( "game/difficulty", "easy" );
		return;
	}

	const char *mode = ResolveMissionMode( settings->GetString( "game/mode" ) );
	if ( offline && ( !Q_stricmp( mode, "coop" ) || !Q_stricmp( mode, "realism" ) ) )
	{
		settings->SetString( "game/campaign", "L4D2C1" );
		settings->SetInt( "game/chapter", 1 );
		KeyValues *chapter = MatchExtTerror().GetMapInfo( settings );
		if ( chapter && g_pFullFileSystem &&
		     g_pFullFileSystem->FileExists( CFmtStr( "maps/%s.bsp", chapter->GetString( "map" ) ), "GAME" ) )
			return;
		settings->SetString( "game/campaign", "" );
		settings->SetInt( "game/chapter", 0 );
	}

	SelectQuickMatchMission( settings );
}

static bool ParseTerrorUnsignedDecimal( const char *value, uint64 &result )
{
	result = 0;
	if ( !value || !*value )
		return false;
	int digits = 0;
	for ( ; *value; ++value )
	{
		if ( *value < '0' || *value > '9' || ++digits > 20 )
			return false;
		const uint64 digit = *value - '0';
		if ( result > ( ~uint64( 0 ) - digit ) / 10 )
			return false;
		result = result * 10 + digit;
	}
	return true;
}

static bool GetTerrorLobbyHost( ISteamMatchmaking *mm, CSteamID lobby, CSteamID &host )
{
	host.Clear();
	uint64 hostID = 0;
	if ( !mm || !lobby.IsValid() || !lobby.IsLobby() ||
	     !ParseTerrorUnsignedDecimal( mm->GetLobbyData( lobby, "lobby/host" ), hostID ) )
		return false;
	CSteamID candidate( hostID );
	if ( !candidate.IsValid() || !candidate.BIndividualAccount() )
		return false;
	host = candidate;
	return true;
}

static CSteamID LobbyFromConnectString( const char *connect )
{
	const char *prefix = "+connect_lobby ";
	if ( !connect || Q_strncmp( connect, prefix, Q_strlen( prefix ) ) )
		return CSteamID();
	uint64 lobby = 0;
	if ( !ParseTerrorUnsignedDecimal( connect + Q_strlen( prefix ), lobby ) )
		return CSteamID();

	CSteamID id( lobby );
	return id.IsValid() && id.IsLobby() && id.GetAccountID() ? id : CSteamID();
}

static CSteamID FriendPlayableLobby( ISteamFriends *friends, CSteamID id, const FriendGameInfo_t &game )
{
	if ( !Q_strcmp( friends->GetFriendRichPresence( id, TERROR_STEAM_LOBBY_MARKER ), "1" ) &&
	     !Q_strcmp( friends->GetFriendRichPresence( id, TERROR_STEAM_LOBBY_VERSION_KEY ), TERROR_STEAM_LOBBY_VERSION ) )
	{
		const CSteamID advertised = LobbyFromConnectString( CFmtStr( "+connect_lobby %s", friends->GetFriendRichPresence( id, "lobby" ) ) );
		if ( advertised.IsValid() )
			return advertised;
	}
	const CSteamID connect = LobbyFromConnectString( friends->GetFriendRichPresence( id, "connect" ) );
	return connect.IsValid() ? connect : game.m_steamIDLobby;
}

static CSteamAPIContext *Steam()
{
	return s_Host ? s_Host->GetSteamContext() : NULL;
}

class TerrorEvents : public IMatchEventsSubscription
{
	CUtlVector<IMatchEventsSink *> m_Sinks;
	CUtlStringMap<KeyValues *> m_Data;

  public:
	~TerrorEvents()
	{
		for ( int i = 0; i < (int)m_Data.Count(); ++i )
			m_Data[i]->deleteThis();
	}

	void Subscribe( IMatchEventsSink *sink )
	{
		if ( sink && m_Sinks.Find( sink ) == m_Sinks.InvalidIndex() )
			m_Sinks.AddToTail( sink );
	}

	void Unsubscribe( IMatchEventsSink *sink )
	{
		m_Sinks.FindAndRemove( sink );
	}

	void BroadcastEvent( KeyValues *event )
	{
		CUtlVector<IMatchEventsSink *> snapshot;
		snapshot.AddVectorToTail( m_Sinks );
		FOR_EACH_VEC( snapshot, i )
		if ( m_Sinks.Find( snapshot[i] ) != m_Sinks.InvalidIndex() )
			snapshot[i]->OnEvent( event );
	}

	void RegisterEventData( KeyValues *data )
	{
		if ( !data )
			return;
		int index = m_Data.Find( data->GetName() );
		if ( index != m_Data.InvalidIndex() )
		{
			m_Data[index]->deleteThis();
			m_Data[index] = data->MakeCopy();
		}
		else
			m_Data[data->GetName()] = data->MakeCopy();
	}

	KeyValues *GetEventData( const char *name )
	{
		int i = m_Data.Find( name );
		return i == m_Data.InvalidIndex() ? NULL : m_Data[i];
	}
};
static TerrorEvents s_Events;
// The lobby flag is the game setting, not Steam VAC or a client login flag.
// This is a client-side admission UX check; the game server remains authoritative.
static const char *ProtectedMatchError( KeyValues *settings )
{
	if ( !settings || !Q_stricmp( settings->GetString( "system/network", "LIVE" ), "offline" ) ||
	     settings->GetInt( "game/advanced/anticheatz", 0 ) != 1 )
		return NULL;
	return s_Host ? s_Host->GetProtectedMatchError() : "nakama_required";
}

static void ProtectedMatchDenied( const char *reason, bool preserveSession )
{
	KeyValues *e = new KeyValues( "OnMatchSessionUpdate" );
	e->SetString( "state", "error" );
	e->SetString( "error", reason );
	e->SetBool( "preserve_session", preserveSession );
	s_Events.BroadcastEvent( e );
	e->deleteThis();
}
static void Event( const char *name, const char *key, const char *value )
{
	KeyValues *e = new KeyValues( name );
	e->SetString( key, value );
	s_Events.BroadcastEvent( e );
	e->deleteThis();
}

static void LobbyProgress( const char *progress )
{
	KeyValues::AutoDelete event( new KeyValues( "OnMatchSessionUpdate", "state", "progress" ) );
	event->SetString( "progress", progress );
	s_Events.BroadcastEvent( event );
}

static void SessionUpdated( KeyValues *settings )
{
	KeyValues *event = new KeyValues( "OnMatchSessionUpdate" );
	event->SetString( "state", "updated" );
	KeyValues *update = settings->MakeCopy();
	update->SetName( "update" );
	event->AddSubKey( update );
	s_Events.BroadcastEvent( event );
	event->deleteThis();
}

static const char *ValidAvatar( const char *avatar )
{
	const char *names[] = { "gambler",  "producer", "coach",   "mechanic", "namvet",
	                        "teengirl", "biker",    "manager", "infected" };
	for ( int i = 0; i < ARRAYSIZE( names ); ++i )
		if ( avatar && !Q_stricmp( avatar, names[i] ) )
			return names[i];
	return "random";
}

static void ChatEvent( XUID sender, const wchar_t *text )
{
	KeyValues *event = new KeyValues( "Command::Game::Chat" );
	event->SetUint64( "xuid", sender );
	const CSteamID senderID( sender );
	const char *senderName = senderID.IsValid() && senderID.BIndividualAccount() && Steam() && Steam()->SteamFriends()
	                             ? Steam()->SteamFriends()->GetFriendPersonaName( senderID )
	                             : NULL;
	event->SetString( "name", senderName && *senderName ? senderName : s_Host->GetLocalName() );
	event->SetWString( "chat", text );
	s_Events.BroadcastEvent( event );
	event->deleteThis();
}

static void PlayerEvent( const char *name, XUID player, const char *state )
{
	KeyValues *event = new KeyValues( name );
	event->SetUint64( "xuid", player );
	event->SetString( "state", state );
	// Retail GameUI consumes player as a pointer on updates and as a
	// subkey on removal. Keep the identity alive for the synchronous event.
	KeyValues *identity = new KeyValues( "player" );
	identity->SetUint64( "xuid", player );
	const CSteamID id( player );
	ISteamFriends *friends = Steam() ? Steam()->SteamFriends() : NULL;
	const char *persona = friends && id.IsValid() && id.BIndividualAccount()
	                      ? friends->GetFriendPersonaName( id ) : NULL;
	identity->SetString( "name", persona && *persona ? persona : "Unknown" );
	if ( !Q_stricmp( name, "OnPlayerRemoved" ) )
		event->AddSubKey( identity );
	else
		event->SetPtr( "player", identity );
	s_Events.BroadcastEvent( event );
	if ( Q_stricmp( name, "OnPlayerRemoved" ) )
		identity->deleteThis();
	event->deleteThis();
}
#include "terror_advanced_options.h"

static const char *const s_LobbyKeys[] = { "game/mode",
                                           "game/campaign",
                                           "game/chapter",
                                           "game/mission",
                                           "game/difficulty",
                                           "game/maxrounds",
                                           "game/missioninfo/version",
                                           "game/missioninfo/builtin",
                                           "game/missioninfo/displaytitle",
                                           "game/missioninfo/author",
                                           "game/missioninfo/website",
                                           "options/server",
                                           "game/team",
                                           "game/state",
                                           "game/advanced/survivor_ragdolls",
                                           "game/advanced/realistic_ragdolls",
                                           "game/advanced/player_votes",
                                           "game/advanced/kick_votes",
                                           "game/advanced/active_ragdoll",
                                           "game/advanced/vote_calls",
                                           "game/advanced/global_votes",
                                           "game/advanced/spectator_votes",
                                           "game/advanced/improved_votes",
                                           "game/advanced/weapon_recoil",
                                           "game/advanced/cinematic_camera",
                                           "game/advanced/environment",
                                           "game/advanced/survivor_can_swin",
                                           "game/advanced/z_can_swim",
                                           "game/advanced/css_weapons",
                                           "game/advanced/all_melee_weapons",
                                           "game/advanced/anticheatz",
                                           "game/advanced/friendly_fire",
                                           "game/advanced/survivor_set",
                                           "game/advanced/fill_bots",
                                           "game/advanced/pass_throwables",
                                           "game/advanced/allow_incap",
                                           "game/advanced/allow_crawling",
                                           "game/advanced/proximity_voice",
                                           "game/advanced/voice_mouth",
                                           "game/advanced/survivor_hitgroups",
                                           "game/advanced/magazine_ammo",
                                           "game/advanced/realistic_injuries",
                                           "game/advanced/campaign_slots",
                                           "game/advanced/team_slots",
                                           "game/advanced/allow_ledge",
                                           "game/advanced/low_health_slow",
                                           "game/advanced/allow_rescue",
                                           "game/advanced/permanent_death",
                                           "game/advanced/vomit_teammates",
                                           "system/access",
                                           "system/lock" };

// Swarm DefineSessionSearchKeys: exact campaign/mode, exact chapters for
// single-map/team modes, near chapter/round count otherwise, fuller games first.
// Keep this policy shared by Steam query construction and result validation.
// Lobby membership enumeration is only reliable after joining. Use the
// owner-published counts when browsing, falling back to Steam's values.
static const char *const kTerrorPresenceAccess = "presence";
static const char *const kTerrorPresenceVersion = "1";
static const uint32 kTerrorPresenceTTL = 120;
static XUID s_LocalPresenceXuid = 0;

static bool CompatiblePlayableLobby( ISteamMatchmaking *mm, CSteamID lobby )
{
	if ( !mm || !s_Host || !lobby.IsValid() || !lobby.IsLobby() || !lobby.GetAccountID() ||
	     Q_stricmp( mm->GetLobbyData( lobby, "game/dir" ), s_Host->GetModDirectory() ) ||
	     Q_strcmp( mm->GetLobbyData( lobby, TERROR_STEAM_LOBBY_MARKER ), "1" ) ||
	     Q_strcmp( mm->GetLobbyData( lobby, TERROR_STEAM_LOBBY_VERSION_KEY ), TERROR_STEAM_LOBBY_VERSION ) )
		return false;
	const char *access = mm->GetLobbyData( lobby, "system/access" );
	if ( Q_stricmp( access, "public" ) && Q_stricmp( access, "friends" ) && Q_stricmp( access, "private" ) )
		return false;
	const char *state = mm->GetLobbyData( lobby, "game/state" );
	CSteamID host;
	return ( !Q_stricmp( state, "lobby" ) || !Q_stricmp( state, "game" ) ) &&
	       GetTerrorLobbyHost( mm, lobby, host );
}

// Steam can confirm membership before the room metadata is available locally.
static const char kLobbySettingsMemberKey[] = "l4d3_session_v1";
static const int kLobbySettingsMaxSize = 4096;
static const char *const s_LobbySnapshotKeys[] = {
	"game/dir", TERROR_STEAM_LOBBY_MARKER, TERROR_STEAM_LOBBY_VERSION_KEY,
	"server/p2p", "server/reservation"
};

static bool AppendLobbySnapshotValue( char *&out, const char *end, const char *value )
{
	const size_t length = strcspn( value, "\r\n" );
	if ( length >= size_t( end - out ) )
		return false;
	memcpy( out, value, length );
	out += length;
	*out++ = '\n';
	return true;
}

static void PublishLobbyMemberSettings( ISteamMatchmaking *mm, CSteamID lobby, KeyValues *settings )
{
	char snapshot[kLobbySettingsMaxSize];
	char *out = snapshot;
	const char *end = snapshot + sizeof( snapshot ) - 1;
	const char *values[] = {
		s_Host->GetModDirectory(), "1", TERROR_STEAM_LOBBY_VERSION,
		settings->GetString( "server/p2p" ), mm->GetLobbyData( lobby, "server/reservation" )
	};
	COMPILE_TIME_ASSERT( ARRAYSIZE( values ) == ARRAYSIZE( s_LobbySnapshotKeys ) );
	for ( int i = 0; i < ARRAYSIZE( values ); ++i )
		if ( !AppendLobbySnapshotValue( out, end, values[i] ) )
			return;
	for ( int i = 0; i < ARRAYSIZE( s_LobbyKeys ); ++i )
		if ( !AppendLobbySnapshotValue( out, end, settings->GetString( s_LobbyKeys[i] ) ) )
			return;
	*out = '\0';
	const char *current = mm->GetLobbyMemberData( lobby, CSteamID( s_Host->GetLocalXUID() ), kLobbySettingsMemberKey );
	if ( !current || Q_strcmp( current, snapshot ) )
		mm->SetLobbyMemberData( lobby, kLobbySettingsMemberKey, snapshot );
}

static bool ReadLobbySnapshotValue( const char *&in, KeyValues *settings, const char *key )
{
	const char *separator = strchr( in, '\n' );
	if ( !separator )
		return false;
	CUtlString value;
	value.SetDirect( in, separator - in );
	settings->SetString( key, value.Get() );
	in = separator + 1;
	return true;
}

static bool ReadLobbyOwnerSettings( ISteamMatchmaking *mm, CSteamID lobby, CSteamID owner, KeyValues *settings )
{
	const char *snapshot = mm->GetLobbyMemberData( lobby, owner, kLobbySettingsMemberKey );
	if ( !snapshot || !*snapshot || strlen( snapshot ) >= kLobbySettingsMaxSize )
		return false;
	for ( int i = 0; i < ARRAYSIZE( s_LobbySnapshotKeys ); ++i )
		if ( !ReadLobbySnapshotValue( snapshot, settings, s_LobbySnapshotKeys[i] ) )
			return false;
	for ( int i = 0; i < ARRAYSIZE( s_LobbyKeys ); ++i )
		if ( !ReadLobbySnapshotValue( snapshot, settings, s_LobbyKeys[i] ) )
			return false;

	const char *access = settings->GetString( "system/access" );
	const char *state = settings->GetString( "game/state" );
	return !*snapshot &&
	       !Q_stricmp( settings->GetString( "game/dir" ), s_Host->GetModDirectory() ) &&
	       !Q_strcmp( settings->GetString( TERROR_STEAM_LOBBY_MARKER ), "1" ) &&
	       !Q_strcmp( settings->GetString( TERROR_STEAM_LOBBY_VERSION_KEY ), TERROR_STEAM_LOBBY_VERSION ) &&
	       IsTerrorModeName( settings->GetString( "game/mode" ) ) &&
	       ( !Q_stricmp( access, "public" ) || !Q_stricmp( access, "friends" ) || !Q_stricmp( access, "private" ) ) &&
	       ( !Q_stricmp( state, "lobby" ) || !Q_stricmp( state, "game" ) );
}

// The owner's snapshot keeps the phase and endpoint in the same update.
static bool ReadJoinedLobbySettings( ISteamMatchmaking *mm, CSteamID lobby, CSteamID owner,
                                     KeyValues *settings, bool &usedMirror )
{
	KeyValues::AutoDelete snapshot( new KeyValues( "owner" ) );
	usedMirror = ReadLobbyOwnerSettings( mm, lobby, owner, snapshot );
	if ( usedMirror )
	{
		ApplyTerrorSettingsUpdate( settings, snapshot );
		return true;
	}

	CSteamID publishedHost;
	if ( !CompatiblePlayableLobby( mm, lobby ) || !*mm->GetLobbyData( lobby, "game/mode" ) ||
	     !GetTerrorLobbyHost( mm, lobby, publishedHost ) || publishedHost != owner )
		return false;

	for ( int i = 0; i < ARRAYSIZE( s_LobbyKeys ); ++i )
		settings->SetString( s_LobbyKeys[i], mm->GetLobbyData( lobby, s_LobbyKeys[i] ) );
	settings->SetString( "server/p2p", mm->GetLobbyData( lobby, "server/p2p" ) );
	settings->SetString( "server/reservation", mm->GetLobbyData( lobby, "server/reservation" ) );
	return true;
}

static bool LobbyMemberWasKicked( ISteamMatchmaking *mm, CSteamID lobby, CSteamID owner, XUID id )
{
	const CFmtStr key( "kick_%llu", id );
	const char *memberKick = mm->GetLobbyMemberData( lobby, owner, key );
	return *mm->GetLobbyData( lobby, key ) || ( memberKick && *memberKick );
}

static void ApplyPlayableLobbyFilters( ISteamMatchmaking *mm, int slots, bool requireAvailableSlots = true )
{
	mm->AddRequestLobbyListStringFilter( TERROR_STEAM_LOBBY_MARKER, "1", k_ELobbyComparisonEqual );
	mm->AddRequestLobbyListStringFilter( TERROR_STEAM_LOBBY_VERSION_KEY, TERROR_STEAM_LOBBY_VERSION, k_ELobbyComparisonEqual );
	mm->AddRequestLobbyListStringFilter( "game/dir", s_Host->GetModDirectory(), k_ELobbyComparisonEqual );
	mm->AddRequestLobbyListStringFilter( "system/access", "public", k_ELobbyComparisonEqual );
	ApplyTerrorLobbySearchDistance( mm );
	// The public browser must also display full/in-progress matches as non-joinable.
	// Quickmatch still requires free slots and uses the default value of true.
	if ( requireAvailableSlots )
		mm->AddRequestLobbyListFilterSlotsAvailable( MAX( 1, slots ) );
	mm->AddRequestLobbyListResultCountFilter( 200 );
}

static int ParseTerrorLobbyCount( const char *value )
{
	uint64 count = 0;
	return ParseTerrorUnsignedDecimal( value, count ) && count <= 250 ? (int)count : 0;
}

static int TerrorLobbyPlayerCount( ISteamMatchmaking *mm, CSteamID lobby )
{
	const int reported = ParseTerrorLobbyCount( mm->GetLobbyData( lobby, "members/numPlayers" ) );
	const int actual = clamp( mm->GetNumLobbyMembers( lobby ), 0, 250 );
	return actual > reported ? actual : reported;
}
static int TerrorLobbySlotCount( ISteamMatchmaking *mm, CSteamID lobby )
{
	const int limit = clamp( mm->GetLobbyMemberLimit( lobby ), 0, 250 );
	return limit > 0 ? limit : ParseTerrorLobbyCount( mm->GetLobbyData( lobby, "members/numSlots" ) );
}

// Merge the Steam list with real playable lobbies advertised by friends.
// Consumers still validate mod, public access, slots and search settings.
static void CollectTerrorLobbyCandidates( ISteamMatchmaking *mm, uint32 count, CUtlVector<CSteamID> &lobbies )
{
	for ( uint32 i = 0; i < count; ++i )
	{
		const CSteamID lobby = mm->GetLobbyByIndex( i );
		if ( lobby.IsValid() && lobby.IsLobby() && lobbies.Find( lobby ) == lobbies.InvalidIndex() )
			lobbies.AddToTail( lobby );
	}
	ISteamFriends *friends = Steam() ? Steam()->SteamFriends() : NULL;
	ISteamUtils *utils = Steam() ? Steam()->SteamUtils() : NULL;
	if ( !friends || !utils )
		return;
	static double nextPresenceRequest = 0;
	const bool requestPresence = Plat_FloatTime() >= nextPresenceRequest;
	if ( requestPresence )
		nextPresenceRequest = Plat_FloatTime() + 5;
	for ( int i = 0; i < friends->GetFriendCount( k_EFriendFlagImmediate ); ++i )
	{
		const CSteamID id = friends->GetFriendByIndex( i, k_EFriendFlagImmediate );
		if ( !id.IsValid() || !id.BIndividualAccount() )
			continue;
		FriendGameInfo_t game = {};
		if ( !friends->GetFriendGamePlayed( id, &game ) || game.m_gameID.AppID() != utils->GetAppID() )
			continue;
		if ( requestPresence )
			friends->RequestFriendRichPresence( id );
		CSteamID lobby = FriendPlayableLobby( friends, id, game );
		if ( !lobby.IsValid() || !lobby.IsLobby() || lobbies.Find( lobby ) != lobbies.InvalidIndex() )
			continue;
		if ( !*mm->GetLobbyData( lobby, "game/dir" ) || !*mm->GetLobbyData( lobby, "game/state" ) )
			mm->RequestLobbyData( lobby );
		lobbies.AddToTail( lobby );
	}
}

static bool SearchValueSpecified( const char *value )
{
	return value && *value && Q_stricmp( value, "any" );
}

static bool SearchExactChapter( const char *mode, const char *base )
{
	return !Q_stricmp( base, "survival" ) || !Q_stricmp( base, "scavenge" ) ||
	       !Q_stricmp( mode, "survivorsvssurvivors" ) ||
	       !Q_strnicmp( mode, "team", 4 );
}

static const char kTerrorGamePresence[] = "l4d3_game";
static const char *const s_GamePresenceFields[] = {
	"game/mode", "game/state", "system/access", "system/lock", "game/mission",
	"game/difficulty", "game/missioninfo/version", "members/numPlayers", "members/numSlots"
};

static bool ReadFriendLobbyPresence( ISteamFriends *friends, CSteamID id, CSteamID lobby, KeyValues *details )
{
	// AppID alone is shared with other games. Require our protocol identifier
	// and a presence snapshot for the exact lobby advertised by this friend.
	if ( Q_strcmp( friends->GetFriendRichPresence( id, TERROR_STEAM_LOBBY_MARKER ), "1" ) ||
	     Q_strcmp( friends->GetFriendRichPresence( id, TERROR_STEAM_LOBBY_VERSION_KEY ), TERROR_STEAM_LOBBY_VERSION ) ||
	     LobbyFromConnectString( CFmtStr( "+connect_lobby %s", friends->GetFriendRichPresence( id, "lobby" ) ) ) != lobby )
		return false;

	const char *snapshot = friends->GetFriendRichPresence( id, kTerrorGamePresence );
	if ( !*snapshot || Q_strlen( snapshot ) >= k_cchMaxRichPresenceValueLength )
		return false;

	KeyValues::AutoDelete values( new KeyValues( "presence" ) );
	if ( !ReadLobbySnapshotValue( snapshot, values, "system/lobby" ) )
		return false;
	uint64 advertised = 0;
	if ( !ParseTerrorUnsignedDecimal( values->GetString( "system/lobby" ), advertised ) ||
	     advertised != lobby.ConvertToUint64() )
		return false;
	for ( int i = 0; i < ARRAYSIZE( s_GamePresenceFields ); ++i )
		if ( !ReadLobbySnapshotValue( snapshot, values, s_GamePresenceFields[i] ) )
			return false;

	const char *state = values->GetString( "game/state" );
	const char *access = values->GetString( "system/access" );
	const int slots = ParseTerrorLobbyCount( values->GetString( "members/numSlots" ) );
	const int players = ParseTerrorLobbyCount( values->GetString( "members/numPlayers" ) );
	const char *map = values->GetString( "game/mission" );
	uint64 missionVersion = 0;
	if ( *snapshot || ( Q_stricmp( state, "lobby" ) && Q_stricmp( state, "game" ) ) ||
	     ( Q_stricmp( access, "public" ) && Q_stricmp( access, "friends" ) ) ||
	     !IsTerrorModeName( values->GetString( "game/mode" ) ) ||
	     !players || players > slots || !*map ||
	     strspn( map, "abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_/-" ) != Q_strlen( map ) ||
	     !ParseTerrorUnsignedDecimal( values->GetString( "game/missioninfo/version" ), missionVersion ) )
		return false;

	ApplyTerrorSettingsUpdate( details, values );
	details->SetBool( "system/friendPresence", true );
	return true;
}

static void NormalizeTerrorLobbyDetails( KeyValues *details )
{
	const char *map = details->GetString( "game/mission" );
	details->SetString( "game/map", map );
	const char *campaign = details->GetString( "game/campaign" );
	const MissionInfo_t *mission = MatchExtTerror().FindMissionByName( campaign );
	if ( !mission && *campaign )
		mission = MatchExtTerror().FindMissionByFileBasename( campaign );

	if ( *map && ( !mission || !Q_stricmp( details->GetString( "game/state" ), "game" ) ) )
	{
		// Multiple missions can reuse the same BSP. Look in the authored
		// campaign before falling back to a map search across campaigns.
		const MissionModeInfo_t *mode = mission ?
		    mission->FindMode( ResolveMissionMode( details->GetString( "game/mode" ) ) ) : NULL;
		bool foundChapter = false;
		if ( mode )
		{
			FOR_EACH_VEC( mode->m_Chapters, i )
			{
				const MissionChapterInfo_t &chapter = mode->m_Chapters[i];
				if ( !Q_stricmp( chapter.m_strMap.Get(), map ) )
				{
					details->SetInt( "game/chapter", chapter.m_nChapter );
					foundChapter = true;
					break;
				}
			}
		}
		if ( !foundChapter )
		{
			KeyValues *missionInfo = NULL;
			KeyValues *chapter = MatchExtTerror().GetMapInfoByBspName( details, map, &missionInfo );
			if ( chapter && missionInfo )
			{
				mission = MatchExtTerror().FindMissionByName( missionInfo->GetString( "name" ) );
				details->SetInt( "game/chapter", chapter->GetInt( "chapter", 1 ) );
			}
		}
	}

	if ( !mission )
		return;
	details->SetString( "game/campaign", mission->m_strName.Get() );
	details->SetString( "game/missioninfo/displaytitle", mission->m_strDisplayTitle.Get() );
	details->SetBool( "game/missioninfo/builtin", mission->m_bBuiltin );
	// Always keep a version the host supplied so a different add-on build
	// still follows the existing missing-content path.
	if ( mission->m_bBuiltin && !*details->GetString( "game/missioninfo/version" ) )
		details->SetInt( "game/missioninfo/version", mission->m_nVersion );
}

static void DefineTerrorSessionSearchKeys( ISteamMatchmaking *mm, KeyValues *settings, const char *state )
{
	const char *mode = settings->GetString( "game/mode" );
	const char *base = ResolveMissionMode( mode );
	const char *keys[] = { "game/mode", "game/campaign", "game/difficulty" };
	for ( int i = 0; i < ARRAYSIZE( keys ); ++i )
	{
		const char *value = settings->GetString( keys[i] );
		if ( SearchValueSpecified( value ) )
			mm->AddRequestLobbyListStringFilter( keys[i], value, k_ELobbyComparisonEqual );
	}
	if ( SearchValueSpecified( state ) )
		mm->AddRequestLobbyListStringFilter( "game/state", state, k_ELobbyComparisonEqual );
	const int chapter = settings->GetInt( "game/chapter" );
	if ( chapter > 0 )
	{
		if ( SearchExactChapter( mode, base ) )
			mm->AddRequestLobbyListNumericalFilter( "game/chapter", chapter, k_ELobbyComparisonEqual );
		else
			mm->AddRequestLobbyListNearValueFilter( "game/chapter", chapter );
	}
	const int rounds = settings->GetInt( "game/maxrounds" );
	if ( rounds > 0 && !Q_stricmp( base, "scavenge" ) )
	{
		if ( !Q_strnicmp( mode, "team", 4 ) )
			mm->AddRequestLobbyListNumericalFilter( "game/maxrounds", rounds, k_ELobbyComparisonEqual );
		else
			mm->AddRequestLobbyListNearValueFilter( "game/maxrounds", rounds );
	}
	if ( Q_strnicmp( mode, "team", 4 ) )
		mm->AddRequestLobbyListNearValueFilter( "members/numPlayers", 99 );
	if ( !Q_stricmp( settings->GetString( "options/server" ), "official" ) )
		mm->AddRequestLobbyListStringFilter( "options/server", "official", k_ELobbyComparisonEqual );
	mm->AddRequestLobbyListFilterSlotsAvailable( MAX( 1, settings->GetInt( "members/numPlayers", 1 ) ) );
}

static bool TerrorSessionSearchMatches( KeyValues *request, KeyValues *details )
{
	const char *mode = request->GetString( "game/mode" );
	const char *base = ResolveMissionMode( mode );
	const char *keys[] = { "game/mode", "game/campaign", "game/difficulty" };
	for ( int i = 0; i < ARRAYSIZE( keys ); ++i )
	{
		const char *value = request->GetString( keys[i] );
		if ( SearchValueSpecified( value ) && Q_stricmp( value, details->GetString( keys[i] ) ) )
			return false;
	}
	const int chapter = request->GetInt( "game/chapter" );
	if ( chapter > 0 && SearchExactChapter( mode, base ) && chapter != details->GetInt( "game/chapter" ) )
		return false;
	const int rounds = request->GetInt( "game/maxrounds" );
	if ( rounds > 0 && !Q_stricmp( base, "scavenge" ) && !Q_strnicmp( mode, "team", 4 ) &&
	     rounds != details->GetInt( "game/maxrounds" ) )
		return false;
	if ( !Q_stricmp( request->GetString( "options/server" ), "official" ) &&
	     Q_stricmp( details->GetString( "options/server" ), "official" ) )
		return false;
	return true;
}

static bool TerrorMissionInfoMatchesFilter( const char *filter, KeyValues *details )
{
	if ( !filter || !*filter || !Q_stricmp( filter, "any" ) )
		return true;
	const bool isBuiltin = details->GetBool( "game/missioninfo/builtin" );
	bool isInstalled = MatchExtTerror().FindMissionByMap( details->GetString( "game/map" ) ) != NULL;
	if ( !isInstalled )
	{
		const char *campaign = details->GetString( "game/campaign" );
		if ( campaign && *campaign )
			isInstalled = MatchExtTerror().FindMissionByName( campaign ) != NULL;
	}
	if ( !Q_stricmp( filter, "official" ) )
		return isBuiltin;
	if ( !Q_stricmp( filter, "addon" ) )
		return !isBuiltin;
	if ( !Q_stricmp( filter, "installedaddon" ) )
		return !isBuiltin && isInstalled;
	if ( !Q_stricmp( filter, "notinstalledaddon" ) )
		return !isBuiltin && !isInstalled;
	return true;
}

static bool PreferTerrorSession( KeyValues *request, KeyValues *candidate, KeyValues *best )
{
	if ( !best )
		return true;
	const char *mode = request->GetString( "game/mode" );
	const char *base = ResolveMissionMode( mode );
	const int chapter = request->GetInt( "game/chapter" );
	const int rounds = request->GetInt( "game/maxrounds" );
	// Preserve Swarm's near-key ordering: round count, chapter, player count.
	if ( rounds > 0 && !Q_stricmp( base, "scavenge" ) && Q_strnicmp( mode, "team", 4 ) )
	{
		const int a = abs( clamp( rounds, 0, 65535 ) - clamp( candidate->GetInt( "game/maxrounds" ), 0, 65535 ) );
		const int b = abs( clamp( rounds, 0, 65535 ) - clamp( best->GetInt( "game/maxrounds" ), 0, 65535 ) );
		if ( a != b ) return a < b;
	}
	if ( chapter > 0 && !SearchExactChapter( mode, base ) )
	{
		const int a = abs( clamp( chapter, 0, 65535 ) - clamp( candidate->GetInt( "game/chapter" ), 0, 65535 ) );
		const int b = abs( clamp( chapter, 0, 65535 ) - clamp( best->GetInt( "game/chapter" ), 0, 65535 ) );
		if ( a != b ) return a < b;
	}
	return Q_strnicmp( mode, "team", 4 ) &&
	       candidate->GetInt( "members/numPlayers" ) > best->GetInt( "members/numPlayers" );
}

static void AddAdvancedLobbyFilters( ISteamMatchmaking *mm )
{
	if ( !mm )
		return;
	ConVarRef vanilla( "ui_public_lobby_filter_advanced_vanilla", true );
	if ( vanilla.IsValid() && vanilla.GetInt() == 0 )
		return; // Check the complete rules in Matches, including effective slots.
	for ( int i = 0; i < ARRAYSIZE( TerrorAdvanced::options ); ++i )
	{
		// Slot preferences are mode-dependent and are checked on each candidate.
		if ( !Q_stricmp( TerrorAdvanced::options[i].key, "campaign_slots" ) ||
		     !Q_stricmp( TerrorAdvanced::options[i].key, "team_slots" ) )
			continue;
		char name[128], key[128], value[16];
		Q_snprintf( name, sizeof( name ), "ui_public_lobby_filter_advanced_%s",
		            TerrorAdvanced::options[i].key );
		ConVarRef preference( name, true );
		if ( !preference.IsValid() || preference.GetInt() < 0 ||
		     preference.GetInt() > TerrorAdvanced::options[i].maximum )
			continue;
		Q_snprintf( key, sizeof( key ), "game/advanced/%s", TerrorAdvanced::options[i].key );
		Q_snprintf( value, sizeof( value ), "%d", preference.GetInt() );
		mm->AddRequestLobbyListStringFilter( key, value, k_ELobbyComparisonEqual );
	}
}

class TerrorExtensions : public IMatchExtensions
{
	CUtlStringMap<void *> m_Items;

  public:
	void RegisterExtensionInterface( const char *name, void *value )
	{
		m_Items[name] = value;
	}

	void UnregisterExtensionInterface( const char *name, void *value )
	{
		int i = m_Items.Find( name );
		if ( i != m_Items.InvalidIndex() && m_Items[i] == value )
			m_Items[i] = NULL;
	}

	void *GetRegisteredExtensionInterface( const char *name )
	{
		int i = m_Items.Find( name );
		return i == m_Items.InvalidIndex() ? NULL : m_Items[i];
	}
};

class TerrorLocalPlayer : public IPlayerLocal
{
	UserProfileData m_Profile;
	MatchmakingData m_MatchmakingData;
#define TERROR_MM_FIELDS( F )                                                                                \
	F( mContribution )                                                                                       \
	F( mMVPs )                                                                                               \
	F( mKills )                                                                                              \
	F( mDeaths )                                                                                             \
	F( mHeadShots ) F( mDamage ) F( mShotsFired ) F( mShotsHit ) F( mDominations ) F( mRoundsPlayed )

	// L4D3: retain native tutorial counters across maps and local game sessions.
	// Preserve the complete retail title-data blocks. L4D2 uses offsets beyond
	// the recovered tutorial prefix in TD2, plus TD1/TD3 for player statistics.
	unsigned char m_TitleData[TitleDataFieldsDescription_t::DB_TD_COUNT][1000];
	XUID m_TitleDataXUID;
	bool m_bTitleDataLoaded;
	void TitleDataFilename( char *filename, int length ) const
	{
		Q_snprintf( filename, length, "cfg/terror_titledata_%llu.txt", (unsigned long long)m_TitleDataXUID );
	}

	bool LoadTitleData()
	{
		if ( !s_Host || !g_pFullFileSystem )
			return false;
		const XUID xuid = GetXUID();
		if ( m_bTitleDataLoaded && m_TitleDataXUID == xuid )
			return true;
		memset( m_TitleData, 0, sizeof( m_TitleData ) );
		memset( &m_MatchmakingData, 0, sizeof( m_MatchmakingData ) );
		m_TitleDataXUID = xuid;
		KeyValues *data = new KeyValues( "TerrorTitleData" );
		KeyValues::AutoDelete cleanup( data );
		char filename[MAX_PATH];
		TitleDataFilename( filename, sizeof( filename ) );
		if ( data->LoadFromFile( g_pFullFileSystem, filename, "MOD" ) && data->GetInt( "version" ) == 1 )
		{
			for ( int block = 0; block < TitleDataFieldsDescription_t::DB_TD_COUNT; ++block )
			{
				for ( int i = 0; i < sizeof( m_TitleData[block] ); ++i )
				{
					char key[48];
					Q_snprintf( key, sizeof( key ), "block%d/byte%d", block, i );
					m_TitleData[block][i] = static_cast<unsigned char>( Clamp( data->GetInt( key ), 0, 255 ) );
				}
			}
		}
#define LOAD_MATCH_FIELD( field )                                                                            \
	for ( int type = 0; type < MMDATA_TYPE_COUNT; ++type )                                                   \
		m_MatchmakingData.field[type][MMDATA_SCOPE_LIFETIME] = static_cast<short>(                           \
		    Clamp( data->GetInt( CFmtStr( "matchmaking/%s/%d", #field, type ) ), -32768, 32767 ) );
		TERROR_MM_FIELDS( LOAD_MATCH_FIELD )
#undef LOAD_MATCH_FIELD
		m_bTitleDataLoaded = true;
		return true;
	}

	void SaveTitleData()
	{
		if ( !m_bTitleDataLoaded || !g_pFullFileSystem )
			return;
		KeyValues *data = new KeyValues( "TerrorTitleData" );
		KeyValues::AutoDelete cleanup( data );
		data->SetInt( "version", 1 );
#define SAVE_MATCH_FIELD( field )                                                                            \
	for ( int type = 0; type < MMDATA_TYPE_COUNT; ++type )                                                   \
		data->SetInt( CFmtStr( "matchmaking/%s/%d", #field, type ),                                          \
		              m_MatchmakingData.field[type][MMDATA_SCOPE_LIFETIME] );
		TERROR_MM_FIELDS( SAVE_MATCH_FIELD )
#undef SAVE_MATCH_FIELD
		for ( int block = 0; block < TitleDataFieldsDescription_t::DB_TD_COUNT; ++block )
		{
			for ( int i = 0; i < sizeof( m_TitleData[block] ); ++i )
			{
				char key[48];
				Q_snprintf( key, sizeof( key ), "block%d/byte%d", block, i );
				data->SetInt( key, m_TitleData[block][i] );
			}
		}
		char filename[MAX_PATH];
		TitleDataFilename( filename, sizeof( filename ) );
		g_pFullFileSystem->CreateDirHierarchy( "cfg", "MOD" );
		if ( !data->SaveToFile( g_pFullFileSystem, filename, "MOD" ) )
			Warning( "[Matchmaking] Unable to save local tutorial history.\n" );
	}

  public:
	TerrorLocalPlayer() : m_TitleDataXUID( 0 ), m_bTitleDataLoaded( false )
	{
		memset( &m_Profile, 0, sizeof( m_Profile ) );
		memset( &m_MatchmakingData, 0, sizeof( m_MatchmakingData ) );
		memset( m_TitleData, 0, sizeof( m_TitleData ) );
	}

	XUID GetXUID()
	{
		return s_Host ? s_Host->GetLocalXUID() : 0;
	}

	int GetPlayerIndex()
	{
		return 0;
	}

	const char *GetName()
	{
		return s_Host ? s_Host->GetLocalName() : "Player";
	}

	OnlineState_t GetOnlineState()
	{
		return Steam() && Steam()->SteamUser() && Steam()->SteamUser()->BLoggedOn() ? STATE_ONLINE
		                                                                            : STATE_OFFLINE;
	}

	const UserProfileData &GetPlayerProfileData()
	{
		return m_Profile;
	}

	MatchmakingData *GetPlayerMatchmakingData() OVERRIDE
	{
		LoadTitleData();
		return &m_MatchmakingData;
	}

	void UpdatePlayerMatchmakingData( int type ) OVERRIDE
	{
		if ( type < 0 || type >= MMDATA_TYPE_COUNT || !LoadTitleData() )
			return;
		const int rounds = MAX( 0, int( m_MatchmakingData.mRoundsPlayed[type][MMDATA_SCOPE_LIFETIME] ) );
		// Native lifetime statistics are per-round averages scaled by MM_AVG_CONST.
#define AVERAGE_MATCH_FIELD( field )                                                                         \
	m_MatchmakingData.field[type][MMDATA_SCOPE_LIFETIME] = static_cast<short>(                               \
	    Clamp( ( int( m_MatchmakingData.field[type][MMDATA_SCOPE_LIFETIME] ) * rounds +                      \
	             int( m_MatchmakingData.field[type][MMDATA_SCOPE_ROUND] ) * int( MM_AVG_CONST ) ) /          \
	               ( rounds + 1 ),                                                                           \
	           -32768, 32767 ) );
		AVERAGE_MATCH_FIELD( mContribution )
		AVERAGE_MATCH_FIELD( mMVPs )
		AVERAGE_MATCH_FIELD( mKills )
		AVERAGE_MATCH_FIELD( mDeaths )
		AVERAGE_MATCH_FIELD( mHeadShots )
		AVERAGE_MATCH_FIELD( mDamage )
		AVERAGE_MATCH_FIELD( mShotsFired )
		AVERAGE_MATCH_FIELD( mShotsHit )
		AVERAGE_MATCH_FIELD( mDominations )
#undef AVERAGE_MATCH_FIELD
		m_MatchmakingData.mRoundsPlayed[type][MMDATA_SCOPE_LIFETIME] = MIN( 32767, rounds + 1 );
		m_MatchmakingData.mRoundsPlayed[type][MMDATA_SCOPE_ROUND] =
		    MIN( 32767, int( m_MatchmakingData.mRoundsPlayed[type][MMDATA_SCOPE_ROUND] ) + 1 );
		SaveTitleData();
	}

	void ResetPlayerMatchmakingData( int scope ) OVERRIDE
	{
		if ( scope < 0 || scope >= MMDATA_SCOPE_COUNT || !LoadTitleData() )
			return;
#define RESET_MATCH_FIELD( field )                                                                           \
	for ( int type = 0; type < MMDATA_TYPE_COUNT; ++type )                                                   \
		m_MatchmakingData.field[type][scope] = 0;
		TERROR_MM_FIELDS( RESET_MATCH_FIELD )
#undef RESET_MATCH_FIELD
		if ( scope == MMDATA_SCOPE_LIFETIME )
			SaveTitleData();
	}

	void SetNeedsSave() OVERRIDE
	{
		if ( LoadTitleData() )
			SaveTitleData();
	}

	bool IsTitleDataStorageConnected() OVERRIDE
	{
		return s_Host && g_pFullFileSystem && LoadTitleData();
	}

	void GetAwardsData( KeyValues *data ) OVERRIDE
	{
		ISteamUserStats *stats = Steam() ? Steam()->SteamUserStats() : NULL;
		if ( !data )
			return;
		for ( KeyValues *value = data->GetFirstValue(); value; value = value->GetNextValue() )
		{
			if ( value->GetName()[0] == '@' )
				continue;
			bool earned = false;
			const bool available = stats && stats->GetAchievement( value->GetName(), &earned );
			value->SetInt( NULL, available && earned );
		}
	}

	void UpdateAwardsData( KeyValues *data ) OVERRIDE
	{
		ISteamUserStats *stats = Steam() ? Steam()->SteamUserStats() : NULL;
		if ( !data || !stats )
			return;
		bool changed = false;
		for ( KeyValues *value = data->GetFirstValue(); value; value = value->GetNextValue() )
		{
			bool earned = false;
			if ( value->GetInt() && stats->GetAchievement( value->GetName(), &earned ) && !earned &&
			     stats->SetAchievement( value->GetName() ) )
			{
				changed = true;
				PlayerEvent( "OnPlayerAward", GetXUID(), value->GetName() );
			}
		}
		if ( changed && !stats->StoreStats() )
			Warning( "[Matchmaking] Could not store awarded achievements.\n" );
	}
	const void *GetPlayerTitleData( int index )
	{
		return index >= 0 && index < TitleDataFieldsDescription_t::DB_TD_COUNT && LoadTitleData()
		           ? m_TitleData[index] : NULL;
	}

	void UpdatePlayerTitleData( const TitleDataFieldsDescription_t *field, const void *value, int bytes )
	{
		if ( !field )
			return;
		const int index = field->m_iTitleDataBlock;
		const int offset = field->m_numBytesOffset;
		if ( index < 0 || index >= TitleDataFieldsDescription_t::DB_TD_COUNT || !value || bytes <= 0 || offset < 0 ||
		     bytes > sizeof( m_TitleData[index] ) || offset > int( sizeof( m_TitleData[index] ) ) - bytes ||
		     !LoadTitleData() )
			return;
		memcpy( m_TitleData[index] + offset, value, bytes );
		SaveTitleData();
	}

	void GetLeaderboardData( KeyValues * ) {}
	void UpdateLeaderboardData( KeyValues * ) {}
};

#undef TERROR_MM_FIELDS
class TerrorFriend : public IPlayerFriend
{
	CSteamID m_Id;
	KeyValues *m_Details;
	char m_Name[128];
	FriendGameInfo_t m_Game;
	double m_NextMetadataRequest = 0;
	double m_NextPresenceRequest = 0;

  public:
	TerrorFriend( CSteamID id ) : m_Id( id ), m_Details( new KeyValues( "details" ) )
	{
		m_Name[0] = 0;
		memset( &m_Game, 0, sizeof( m_Game ) );
		Refresh();
	}
	~TerrorFriend()
	{
		m_Details->deleteThis();
	}

	void Refresh()
	{
		ISteamFriends *friends = Steam() ? Steam()->SteamFriends() : NULL;
		if ( !friends || !m_Id.IsValid() || !m_Id.BIndividualAccount() )
			return;
		Q_strncpy( m_Name, friends->GetFriendPersonaName( m_Id ), sizeof( m_Name ) );
		const CSteamID lastLobby = m_Game.m_steamIDLobby;
		memset( &m_Game, 0, sizeof( m_Game ) );
		m_Details->Clear();
		if ( !friends->GetFriendGamePlayed( m_Id, &m_Game ) || !Steam()->SteamUtils() ||
		     m_Game.m_gameID.AppID() != Steam()->SteamUtils()->GetAppID() )
			return;

		CSteamID lobby = m_Game.m_steamIDLobby;
		ISteamMatchmaking *mm = Steam()->SteamMatchmaking();
		// Steam may report the separate invisible population lobby (or no lobby
		// at all). Prefer the explicit playable lobby advertised by this friend.
		const double now = Plat_FloatTime();
		if ( now >= m_NextPresenceRequest )
		{
			m_NextPresenceRequest = now + 15.0;
			friends->RequestFriendRichPresence( m_Id );
		}
		lobby = FriendPlayableLobby( friends, m_Id, m_Game );
		if ( !mm || !lobby.IsValid() || !lobby.IsLobby() )
			return;

		// The development AppID is shared. Identify the mod from the lobby,
		// and never fall back to a friend's unrelated game server address.
		m_Game.m_steamIDLobby = lobby;
		if ( lobby != lastLobby || now >= m_NextMetadataRequest )
		{
			m_NextMetadataRequest = now + 15.0;
			mm->RequestLobbyData( lobby );
		}
		const char *gameDir = mm->GetLobbyData( lobby, "game/dir" );
		const char *access = mm->GetLobbyData( lobby, "system/access" );
		const char *remoteVersion = mm->GetLobbyData( lobby, TERROR_STEAM_LOBBY_VERSION_KEY );
		const char *marker = mm->GetLobbyData( lobby, TERROR_STEAM_LOBBY_MARKER );
		if ( ( *gameDir && Q_stricmp( gameDir, s_Host->GetModDirectory() ) ) ||
		     ( *remoteVersion && Q_strcmp( remoteVersion, TERROR_STEAM_LOBBY_VERSION ) ) ||
		     ( *marker && Q_strcmp( marker, "1" ) ) ||
		     !Q_stricmp( access, "private" ) || !Q_stricmp( access, kTerrorPresenceAccess ) ||
		     *mm->GetLobbyData( lobby, CFmtStr( "kick_%llu", s_Host->GetLocalXUID() ) ) )
			return;

		if ( CompatiblePlayableLobby( mm, lobby ) && *mm->GetLobbyData( lobby, "game/mode" ) &&
		     *mm->GetLobbyData( lobby, "game/mission" ) && TerrorLobbySlotCount( mm, lobby ) > 0 )
		{
			for ( int i = 0; i < ARRAYSIZE( s_LobbyKeys ); ++i )
				m_Details->SetString( s_LobbyKeys[i], mm->GetLobbyData( lobby, s_LobbyKeys[i] ) );
			m_Details->SetInt( "members/numSlots", TerrorLobbySlotCount( mm, lobby ) );
			m_Details->SetInt( "members/numPlayers", TerrorLobbyPlayerCount( mm, lobby ) );
		}
		else if ( !ReadFriendLobbyPresence( friends, m_Id, lobby, m_Details ) )
		{
			return;
		}

		// A known Steam access/lock decision takes precedence over a cached
		// Rich Presence snapshot.
		if ( *access )
			m_Details->SetString( "system/access", access );
		const char *lock = mm->GetLobbyData( lobby, "system/lock" );
		if ( *lock )
			m_Details->SetString( "system/lock", lock );
		m_Details->SetString( "game/dir", s_Host->GetModDirectory() );
		m_Details->SetString( "system/network", "LIVE" );
		m_Details->SetUint64( "system/lobby", lobby.ConvertToUint64() );
		NormalizeTerrorLobbyDetails( m_Details );
	}

	XUID GetXUID()
	{
		return m_Id.ConvertToUint64();
	}

	int GetPlayerIndex()
	{
		return -1;
	}

	const char *GetName()
	{
		return m_Name;
	}

	OnlineState_t GetOnlineState()
	{
		return Steam() && Steam()->SteamFriends() &&
		               Steam()->SteamFriends()->GetFriendPersonaState( m_Id ) != k_EPersonaStateOffline
		           ? STATE_ONLINE
		           : STATE_OFFLINE;
	}

	const wchar_t *GetRichPresence()
	{
		return L"";
	}

	KeyValues *GetGameDetails()
	{
		return m_Details;
	}

	KeyValues *GetPublishedPresence() override
	{
		return m_Details;
	}

	uint64 GetTitleID() override
	{
		return m_Game.m_gameID.AppID();
	}

	uint32 GetGameServerIP() override
	{
		return m_Game.m_unGameIP;
	}

	bool IsJoinable()
	{
		if ( !s_Host || !Steam() || !Steam()->SteamUtils() ||
		     m_Game.m_gameID.AppID() != Steam()->SteamUtils()->GetAppID() ||
		     Q_stricmp( m_Details->GetString( "game/dir" ), s_Host->GetModDirectory() ) )
			return false;
		const char *access = m_Details->GetString( "system/access" );
		const int slots = m_Details->GetInt( "members/numSlots" );
		return m_Game.m_steamIDLobby.IsValid() &&
		       ( !Q_stricmp( access, "public" ) || !Q_stricmp( access, "friends" ) ) &&
		       !*m_Details->GetString( "system/lock" ) && slots > 0 &&
		       m_Details->GetInt( "members/numPlayers" ) < slots;
	}

	void Join()
	{
		if ( IsJoinable() )
			JoinTerrorLobby( m_Game.m_steamIDLobby );
	}
};
class TerrorPlayers : public IPlayerManager
{
	TerrorLocalPlayer m_Local;
	CUtlVector<TerrorFriend *> m_Friends;
	bool m_Enabled;
	double m_Last;

  public:
	TerrorPlayers() : m_Enabled( true ), m_Last( -10 ) {}
	~TerrorPlayers()
	{
		m_Friends.PurgeAndDeleteElements();
	}

	void EnableFriendsUpdate( bool enabled )
	{
		m_Enabled = enabled;
	}

	void Update()
	{
		if ( !m_Enabled || Plat_FloatTime() - m_Last < 3 )
			return;
		m_Last = Plat_FloatTime();
		ISteamFriends *friends = Steam() ? Steam()->SteamFriends() : NULL;
		if ( !friends )
			return;
		const int previousCount = m_Friends.Count();
		CUtlVector<XUID> seen;
		for ( int i = 0; i < friends->GetFriendCount( k_EFriendFlagImmediate ); ++i )
		{
			CSteamID id = friends->GetFriendByIndex( i, k_EFriendFlagImmediate );
			if ( !id.IsValid() || !id.BIndividualAccount() )
				continue;
			seen.AddToTail( id.ConvertToUint64() );
			TerrorFriend *f = static_cast<TerrorFriend *>( GetFriendByXUID( id.ConvertToUint64() ) );
			if ( f )
				f->Refresh();
			else
				m_Friends.AddToTail( new TerrorFriend( id ) );
		}
		for ( int i = m_Friends.Count() - 1; i >= 0; --i )
			if ( seen.Find( m_Friends[i]->GetXUID() ) == seen.InvalidIndex() )
			{
				delete m_Friends[i];
				m_Friends.Remove( i );
			}
		if ( previousCount || m_Friends.Count() )
			Event( "OnMatchPlayerMgrUpdate", "update", "friend" );
	}

	IPlayerLocal *GetLocalPlayer( int controller )
	{
		return controller == 0 ? &m_Local : NULL;
	}

	int GetNumFriends()
	{
		Update();
		return m_Friends.Count();
	}

	IPlayerFriend *GetFriendByIndex( int i )
	{
		return m_Friends.IsValidIndex( i ) ? m_Friends[i] : NULL;
	}

	IPlayerFriend *GetFriendByXUID( XUID id )
	{
		FOR_EACH_VEC( m_Friends, i ) if ( m_Friends[i]->GetXUID() == id ) return m_Friends[i];
		return NULL;
	}

	IPlayer *FindPlayer( XUID id )
	{
		return id == m_Local.GetXUID() ? static_cast<IPlayer *>( &m_Local ) : GetFriendByXUID( id );
	}
};

class TerrorSession : public IMatchSession
{
	KeyValues *m_Settings;

  public:
	TerrorSession( KeyValues *settings )
	    : m_Settings( settings ? settings->MakeCopy() : new KeyValues( "settings" ) )
	{
		if ( s_Host )
			s_Host->PopulateSettings( m_Settings );
		PopulateL4D2NativeSessionMetadata( m_Settings );
		m_Settings->SetString( "game/state", "lobby" );
	}
	~TerrorSession()
	{
		m_Settings->deleteThis();
	}

	KeyValues *GetSessionSystemData()
	{
		KeyValues *system = m_Settings->FindKey( "system", true );
		system->SetString( "state", m_Settings->GetString( "game/state" ) );
		if ( !m_Settings->GetUint64( "system/lobby" ) && s_Host )
			system->SetUint64( "xuidHost", s_Host->GetLocalXUID() );
		return system;
	}

	KeyValues *GetSessionSettings()
	{
		return m_Settings;
	}

	void UpdateSessionSettings( KeyValues *settings )
	{
		if ( !settings )
			return;
		KeyValues *update = settings->FindKey( "update" );
		if ( !update )
			update = settings;
		if ( update->FindKey( "game/advanced" ) &&
		     ( Q_stricmp( m_Settings->GetString( "system/type" ), "host" ) ||
		       *m_Settings->GetString( "system/lock" ) ) )
			return;
		CSteamID lobby( m_Settings->GetUint64( "system/lobby" ) );
		// Only the leader may change shared settings; guests own their avatar.
			if ( lobby.IsValid() && m_Settings->GetUint64( "system/xuidHost" ) != s_Host->GetLocalXUID() )
		{
			if ( update->FindKey( "game/avatar" ) )
			{
				KeyValues *command = new KeyValues( "Game::Avatar" );
				command->SetString( "avatar", update->GetString( "game/avatar" ) );
				DispatchSessionCommand( m_Settings, command );
				command->deleteThis();
			}
			return;
		}
		if ( lobby.IsValid() && ( update->FindKey( "game/advanced/campaign_slots" ) || update->FindKey( "game/advanced/team_slots" ) ) )
		{
			KeyValues *candidate = m_Settings->MakeCopy();
			KeyValues::AutoDelete cleanup( candidate );
			ApplyTerrorSettingsUpdate( candidate, update );
			if ( GetTerrorConfiguredPlayerLimit( candidate ) < m_Settings->GetInt( "members/numPlayers", 1 ) )
				return;
		}
		ApplyTerrorSettingsUpdate( m_Settings, update );
		if ( ( update->FindKey( "game/campaign" ) || update->FindKey( "game/chapter" ) ) &&
		     !update->FindKey( "game/mission" ) )
			m_Settings->SetString( "game/mission", "" );
		if ( s_Host )
			s_Host->PopulateSettings( m_Settings );
		PopulateL4D2NativeSessionMetadata( m_Settings );
		UpdateSteamLobby( m_Settings );
		SessionUpdated( m_Settings );
	}

	uint64 GetSessionID() override
	{
		return m_Settings->GetUint64( "system/lobby" );
	}

	void UpdateTeamProperties( KeyValues *properties ) override
	{
		UpdateSessionSettings( properties );
	}

	void Command( KeyValues *command )
	{
		if ( command && s_Host )
			DispatchSessionCommand( m_Settings, command );
	}
};
class TerrorTitle : public IMatchTitle
{
  public:
	uint64 GetTitleID()
	{
		return Steam() && Steam()->SteamUtils() ? Steam()->SteamUtils()->GetAppID() : 0;
	}

	uint64 GetTitleServiceID()
	{
		return 0;
	}

	uint64 GetTitleSettingsFlags() OVERRIDE
	{
		return MATCHTITLE_SETTING_MULTIPLAYER | MATCHTITLE_VOICE_INGAME;
	}

	const TitleDlcDescription_t *DescribeTitleDlcs() OVERRIDE
	{
		static const TitleDlcDescription_t none[] = { { 0, 0, 0, NULL } };
		return none;
	}

	void RunFrame() OVERRIDE;
	bool IsMultiplayer()
	{
		return true;
	}

	void PrepareNetStartupParams( void * ) {}
	int GetTotalNumPlayersSupported()
	{
		return 8;
	}

	const char *GetGuestPlayerName( int )
	{
		return "Guest";
	}
	// L4D3: original field names/byte positions used by the spawn-mode tutorials.
	const TitleDataFieldsDescription_t *DescribeTitleDataStorage()
	{
#define TUTORIAL_FIELD( name, member )                                                                       \
	{                                                                                                        \
		"TD2.COUNT.ZOMBIE_PANEL_" name, TitleDataFieldsDescription_t::DB_TD2,                                \
		    TitleDataFieldsDescription_t::DT_uint8, offsetof( TerrorTitleData2_t, member )                   \
	}
		static const TitleDataFieldsDescription_t fields[] = {
		    TUTORIAL_FIELD( "INTRO", iCountZombiePanelIntro ),
		    TUTORIAL_FIELD( "SMOKER", iCountZombiePanelSmoker ),
		    TUTORIAL_FIELD( "BOOMER", iCountZombiePanelBoomer ),
		    TUTORIAL_FIELD( "HUNTER", iCountZombiePanelHunter ),
		    TUTORIAL_FIELD( "SPITTER", iCountZombiePanelSpitter ),
		    TUTORIAL_FIELD( "JOCKEY", iCountZombiePanelJockey ),
		    TUTORIAL_FIELD( "CHARGER", iCountZombiePanelCharger ),
		    { NULL } };
#undef TUTORIAL_FIELD
		return fields;
	}

	const TitleAchievementsDescription_t *DescribeTitleAchievements()
	{
		static const TitleAchievementsDescription_t empty[] = { { NULL, 0 } };
		return empty;
	}

	const TitleAvatarAwardsDescription_t *DescribeTitleAvatarAwards()
	{
		static const TitleAvatarAwardsDescription_t empty[] = { { NULL, 0 } };
		return empty;
	}

	KeyValues *DescribeTitleLeaderboard( const char * )
	{
		return NULL;
	}

	void PrepareClientForConnect( KeyValues * ) {}
	bool StartServerMap( KeyValues *settings )
	{
		if ( !s_Host )
			return false;
		return s_Host->StartGame( settings );
	}
};
static IEngineLobbyVoice *s_LobbyVoiceEngine;
class TerrorVoice : public IMatchVoice
{
	enum
	{
		CHANNEL = 7,
		MAX_BYTES = 16384
	};
	struct Packet
	{
		uint32 magic;
		uint32 bytes;
		uint64 lobby;
		byte audio[MAX_BYTES];
	};
	CUtlVector<XUID> m_Muted, m_Talkers;
	bool m_Recording = false, m_Active = false;
	uint64 m_Lobby = 0;
	double m_LastSend = 0;
	STEAM_CALLBACK_MANUAL( TerrorVoice, OnP2PRequest, P2PSessionRequest_t, m_Request );
	bool m_Registered = false;
	bool IsMember( XUID id )
	{
		ISteamMatchmaking *mm = Steam() ? Steam()->SteamMatchmaking() : NULL;
		if ( !mm || !m_Lobby || !mm->GetLobbyOwner( CSteamID( m_Lobby ) ).IsValid() )
			return false;
		for ( int i = 0; i < mm->GetNumLobbyMembers( CSteamID( m_Lobby ) ); ++i )
			if ( mm->GetLobbyMemberByIndex( CSteamID( m_Lobby ), i ).ConvertToUint64() == id )
				return true;
		return false;
	}

  public:
	bool CanPlaybackTalker( XUID id )
	{
		return !IsTalkerMuted( id ) && ( !m_Active || IsMember( id ) );
	}

	bool IsTalkerMuted( XUID id )
	{
		return m_Muted.Find( id ) != m_Muted.InvalidIndex();
	}

	bool IsMachineMuted( XUID id )
	{
		return IsTalkerMuted( id );
	}

	bool IsVoiceRecording()
	{
		return m_Recording;
	}

	void SetVoiceRecording( bool enabled )
	{
		ISteamUser *user = Steam() ? Steam()->SteamUser() : NULL;
		ConVarRef voiceEnabled( "voice_enable", true );
		enabled = enabled && m_Active && user && s_LobbyVoiceEngine && ( !voiceEnabled.IsValid() || voiceEnabled.GetBool() );
		if ( enabled == m_Recording )
			return;
		m_Recording = enabled;
		if ( user )
		{
			if ( enabled )
				user->StartVoiceRecording();
			else
				user->StopVoiceRecording();
		}
		if ( Steam() && Steam()->SteamFriends() && user )
			Steam()->SteamFriends()->SetInGameVoiceSpeaking( user->GetSteamID(), enabled );
	}

	void MuteTalker( XUID id, bool mute )
	{
		if ( mute && !IsTalkerMuted( id ) )
			m_Muted.AddToTail( id );
		else if ( !mute )
			m_Muted.FindAndRemove( id );
		const int index = m_Talkers.Find( id );
		if ( mute && index != m_Talkers.InvalidIndex() && s_LobbyVoiceEngine )
			s_LobbyVoiceEngine->StopLobbyTalker( index );
		KeyValues::AutoDelete event( new KeyValues( "OnSysMuteListChanged" ) );
		s_Events.BroadcastEvent( event );
	}

	void Reset()
	{
		SetVoiceRecording( false );
		if ( m_Active && s_LobbyVoiceEngine )
			s_LobbyVoiceEngine->EndLobbyVoice();
		ISteamNetworking *network = Steam() ? Steam()->SteamNetworking() : NULL;
		FOR_EACH_VEC( m_Talkers, i )
		if ( network )
			network->CloseP2PChannelWithUser( CSteamID( m_Talkers[i] ), CHANNEL );
		m_Talkers.Purge();
		m_Lobby = 0;
		m_Active = false;
	}

	void Shutdown()
	{
		Reset();
		m_Request.Unregister();
		m_Registered = false;
	}

	void RunFrame( IMatchSession *session )
	{
		KeyValues *settings = session ? session->GetSessionSettings() : NULL;
		const uint64 lobby = settings ? settings->GetUint64( "system/lobby" ) : 0;
		ConVarRef voiceEnabled( "voice_enable", true );
		ConVarRef voiceSystem( "voice_system_enable", true );
		const bool available = lobby && ( !voiceEnabled.IsValid() || voiceEnabled.GetBool() ) &&
		                       ( !voiceSystem.IsValid() || voiceSystem.GetBool() ) &&
		                       !Q_stricmp( settings->GetString( "game/state" ), "lobby" ) &&
		                       Q_stricmp( settings->GetString( "system/lock" ), "loading" ) &&
		                       s_LobbyVoiceEngine && Steam() && Steam()->SteamUser() &&
		                       Steam()->SteamNetworking();
		if ( !available )
		{
			if ( m_Active )
				Reset();
			return;
		}
		if ( m_Lobby != lobby )
			Reset();
		if ( !m_Active )
		{
			if ( !s_LobbyVoiceEngine->BeginLobbyVoice() )
				return;
			m_Lobby = lobby;
			m_Active = true;
		}
		if ( !m_Registered )
		{
			m_Request.Register( this, &TerrorVoice::OnP2PRequest );
			m_Registered = true;
		}
		for ( int i = m_Talkers.Count() - 1; i >= 0; --i )
			if ( m_Talkers[i] && !IsMember( m_Talkers[i] ) )
			{
				s_LobbyVoiceEngine->StopLobbyTalker( i );
				Steam()->SteamNetworking()->CloseP2PChannelWithUser( CSteamID( m_Talkers[i] ), CHANNEL );
				m_Talkers[i] = 0; // keep remaining talker channels stable
			}
		Packet packet;
		uint32 size = 0;
		for ( int reads = 0; reads < 32 && Steam()->SteamNetworking()->IsP2PPacketAvailable( &size, CHANNEL );
		      ++reads )
		{
			CSteamID sender;
			uint32 received = 0;
			if ( size > sizeof( packet ) )
			{
				// Steam permits larger messages from the same peer. Drain a
				// bounded invalid packet so it cannot block subsequent audio.
				CUtlVector<byte> discard;
				if ( size > 1024 * 1024 )
					break;
				discard.SetCount( size );
				if ( !Steam()->SteamNetworking()->ReadP2PPacket( discard.Base(), size, &received, &sender,
				                                                 CHANNEL ) )
					break;
				continue;
			}
			if ( !Steam()->SteamNetworking()->ReadP2PPacket( &packet, sizeof( packet ), &received, &sender,
			                                                 CHANNEL ) )
				break;
			const XUID id = sender.ConvertToUint64();
			const unsigned int header = offsetof( Packet, audio );
			if ( received < header || packet.magic != 0x3344564c || packet.lobby != m_Lobby ||
			     !packet.bytes || packet.bytes > MAX_BYTES || received != header + packet.bytes ||
			     id == s_Host->GetLocalXUID() || !IsMember( id ) || !CanPlaybackTalker( id ) )
				continue;
			int index = m_Talkers.Find( id );
			if ( index == m_Talkers.InvalidIndex() )
			{
				index = m_Talkers.Find( 0 );
				if ( index != m_Talkers.InvalidIndex() )
					m_Talkers[index] = id;
				else if ( m_Talkers.Count() < 8 )
					index = m_Talkers.AddToTail( id );
				else
					continue;
			}
			s_LobbyVoiceEngine->PlayLobbyVoice( index, packet.audio, packet.bytes );
			KeyValues *activity = new KeyValues( "OnPlayerActivity" );
			activity->SetUint64( "xuid", id );
			activity->SetString( "act", "voice" );
			s_Events.BroadcastEvent( activity );
			activity->deleteThis();
		}
		if ( !m_Recording || Plat_FloatTime() - m_LastSend < 0.05 )
			return;
		m_LastSend = Plat_FloatTime();
		uint32 bytes = 0;
		if ( Steam()->SteamUser()->GetVoice( true, packet.audio, MAX_BYTES, &bytes, false, NULL, 0, NULL,
		                                     0 ) != k_EVoiceResultOK ||
		     !bytes )
			return;
		KeyValues::AutoDelete activity( new KeyValues( "OnPlayerActivity" ) );
		activity->SetUint64( "xuid", s_Host->GetLocalXUID() );
		activity->SetString( "act", "voice" );
		s_Events.BroadcastEvent( activity );
		packet.magic = 0x3344564c;
		packet.bytes = bytes;
		packet.lobby = m_Lobby;
		if ( !Steam()->SteamMatchmaking()->GetLobbyOwner( CSteamID( m_Lobby ) ).IsValid() ) return;
		ISteamMatchmaking *mm = Steam()->SteamMatchmaking();
		for ( int i = 0; i < mm->GetNumLobbyMembers( CSteamID( m_Lobby ) ); ++i )
		{
			CSteamID member = mm->GetLobbyMemberByIndex( CSteamID( m_Lobby ), i );
			if ( member.ConvertToUint64() != s_Host->GetLocalXUID() )
				Steam()->SteamNetworking()->SendP2PPacket( member, &packet, offsetof( Packet, audio ) + bytes,
				                                           offsetof( Packet, audio ) + bytes <= 1200
				                                               ? k_EP2PSendUnreliableNoDelay
				                                               : k_EP2PSendReliable,
				                                           CHANNEL );
		}
	}
};
void TerrorVoice::OnP2PRequest( P2PSessionRequest_t *request )
{
	if ( m_Active && CanPlaybackTalker( request->m_steamIDRemote.ConvertToUint64() ) &&
	     Steam()->SteamNetworking() )
		Steam()->SteamNetworking()->AcceptP2PSessionWithUser( request->m_steamIDRemote );
}
// Swarm ExtendServerDetails derives the chapter from the actual BSP AND
// game mode. Reuse the Terror mission catalog, not a guessed chapter index.
static void ExtendTerrorServerDetails( KeyValues *details )
{
	const char *map = details->GetString( "game/map" );
	if ( !*map )
		return;
	details->SetString( "game/state", "game" );
	details->SetString( "game/mission", map );
	KeyValues *mission = NULL;
	KeyValues *chapter = MatchExtTerror().GetMapInfoByBspName( details, map, &mission );
	if ( !mission || !chapter )
		return;
	details->SetString( "game/campaign", mission->GetString( "name" ) );
	details->SetInt( "game/chapter", chapter->GetInt( "chapter" ) );
	if ( const MissionInfo_t *typed = MatchExtTerror().FindMissionByName( mission->GetString( "name" ) ) )
		PopulateMissionInfoSettings( details, typed );
}

class TerrorSearchResult : public IMatchSearchResult, public IMatchServer
{
	CSteamID m_Lobby;
	KeyValues *m_Details;
	uint32 m_LanIP = 0;
	uint16 m_LanPort = 0;
	bool m_PublicServerBrowser = false;

  public:
	TerrorSearchResult( CSteamID lobby, KeyValues *details )
	    : m_Lobby( lobby ), m_Details( details->MakeCopy() )
	{
	}

	TerrorSearchResult( CSteamID lobby ) : m_Lobby( lobby ), m_Details( new KeyValues( "details" ) )
	{
		ISteamMatchmaking *mm = Steam()->SteamMatchmaking();
		m_Details->SetString( "game/dir", mm->GetLobbyData( lobby, "game/dir" ) );
		for ( int i = 0; i < ARRAYSIZE( s_LobbyKeys ); ++i )
			m_Details->SetString( s_LobbyKeys[i], mm->GetLobbyData( lobby, s_LobbyKeys[i] ) );
		for ( int i = 0; i < ARRAYSIZE( TerrorAdvanced::options ); ++i )
		{
			char key[128];
			Q_snprintf( key, sizeof( key ), "game/advanced/%s", TerrorAdvanced::options[i].key );
			m_Details->SetString( key, mm->GetLobbyData( lobby, key ) );
		}
		m_Details->SetUint64( "system/lobby", lobby.ConvertToUint64() );
		m_Details->SetString( "system/network", "LIVE" );
		m_Details->SetInt( "members/numPlayers", TerrorLobbyPlayerCount( mm, lobby ) );
		m_Details->SetInt( "members/numSlots", TerrorLobbySlotCount( mm, lobby ) );
		NormalizeTerrorLobbyDetails( m_Details );
	}

	explicit TerrorSearchResult( const gameserveritem_t &server, bool publicServerBrowser = false )
	    : m_Details( new KeyValues( "details" ) ), m_LanIP( server.m_NetAdr.GetIP() ),
	      m_LanPort( server.m_NetAdr.GetConnectionPort() ), m_PublicServerBrowser( publicServerBrowser )
	{
		m_Details->SetString( "system/network", publicServerBrowser ? "LIVE" : "LAN" );
		m_Details->SetString( "game/dir", server.m_szGameDir );
		m_Details->SetString( "system/access", server.m_bPassword ? "private" : "public" );
		m_Details->SetString( "server/name", server.GetName() );
		m_Details->SetString( "game/map", server.m_szMap );
		m_Details->SetInt( "members/numPlayers", MAX( 0, server.m_nPlayers - server.m_nBotPlayers ) );
		m_Details->SetInt( "members/numSlots", server.m_nMaxPlayers );
		m_Details->SetInt( "server/ping", server.m_nPing );
		const MissionInfo_t *mission = MatchExtTerror().FindMissionByMap( server.m_szMap );
		m_Details->SetString( "game/missioninfo/displaytitle",
		                      mission ? mission->m_strDisplayTitle.Get() : server.GetName() );
		m_Details->SetInt( "game/missioninfo/builtin", mission && mission->m_bBuiltin );
		const char *modes[] = { "survivorsvssurvivors", "realismversus", "versus", "scavenge", "survival", "realism", "coop" };
		for ( int i = 0; i < ARRAYSIZE( modes ); ++i )
			if ( Q_stristr( server.m_szGameTags, modes[i] ) )
			{
				m_Details->SetString( "game/mode", modes[i] );
				break;
			}
		ExtendTerrorServerDetails( m_Details );
	}
	~TerrorSearchResult()
	{
		m_Details->deleteThis();
	}

	XUID GetOnlineId()
	{
		return m_LanIP ? ( uint64( 1 ) << 63 ) | ( uint64( m_LanIP ) << 16 ) | m_LanPort
		               : m_Lobby.ConvertToUint64();
	}

	KeyValues *GetGameDetails()
	{
		return m_Details;
	}

	bool IsJoinable()
	{
		if ( m_PublicServerBrowser &&
		     ( !m_LanIP || !m_LanPort || Q_stricmp( m_Details->GetString( "system/access" ), "public" ) ) )
			return false;
		if ( !m_PublicServerBrowser && m_LanIP && !Q_stricmp( m_Details->GetString( "system/network" ), "LIVE" ) &&
		     m_Details->GetInt( "server/dedicated" ) )
			return false;
		return m_Details->GetInt( "members/numPlayers" ) < m_Details->GetInt( "members/numSlots" ) &&
		       !*m_Details->GetString( "system/lock" );
	}

	void Join()
	{
		if ( !IsJoinable() )
			return;
		if ( m_Lobby.IsValid() )
		{
			if ( !Steam() || !Steam()->SteamMatchmaking() )
				return;
			ISteamMatchmaking *mm = Steam()->SteamMatchmaking();
			const char *access = mm->GetLobbyData( m_Lobby, "system/access" );
			if ( !s_Host || ( *access && Q_stricmp( access, "public" ) ) ||
			     *mm->GetLobbyData( m_Lobby, "system/lock" ) ||
			     *mm->GetLobbyData( m_Lobby, CFmtStr( "kick_%llu", s_Host->GetLocalXUID() ) ) )
				return;
			TerrorSearchResult refreshed( m_Lobby );
			KeyValues *details = refreshed.GetGameDetails();
			if ( CompatiblePlayableLobby( mm, m_Lobby ) && details->GetInt( "members/numSlots" ) > 0 )
			{
				if ( !refreshed.IsJoinable() || !TerrorAdvanced::Matches( details ) )
					return;
			}
			else if ( m_Details->GetBool( "system/friendPresence" ) )
			{
				// Steam checks admission; the normal join path then validates
				// the current owner's settings, including protected mode.
				details = m_Details;
			}
			else
			{
				return;
			}
			if ( const char *error = ProtectedMatchError( details ) )
			{
				ProtectedMatchDenied( error, GetTerrorMatchFramework()->GetMatchSession() != NULL );
				return;
			}
		}

		else if ( !m_PublicServerBrowser && !TerrorAdvanced::Matches( m_Details ) )
			return;
		if ( const char *error = ProtectedMatchError( m_Details ) )
		{
			ProtectedMatchDenied( error, GetTerrorMatchFramework()->GetMatchSession() != NULL );
			return;
		}
		if ( m_LanIP && s_Host )
		{
			// Direct server browsing has no lobby reservation cookie.
			GetTerrorMatchFramework()->CloseSession();
			s_Host->ConnectToServer( m_LanIP, m_LanPort );
		}
		else
			JoinTerrorLobby( m_Lobby );
	}
};
class TerrorSearchManager;
static CUtlVector<TerrorSearchManager *> s_SearchManagers;
// ISteamMatchmaking permits exactly one outstanding RequestLobbyList per user.
// A foreground quick/custom match may supersede a browser refresh, never vice versa.
static TerrorSearchManager *s_pActiveBrowserSearch = NULL;
static bool s_bSessionSearchActive = false;
class TerrorSearchManager : public ISearchManager, private ISteamMatchmakingServerListResponse
{
	KeyValues *m_Params;
	CUtlVector<TerrorSearchResult *> m_Results;
	CUtlVector<CSteamID> m_DiscoveredLobbies;
	struct LobbyMetadataRetry_t
	{
		CSteamID lobby;
		double nextRequest;
		double cooldownUntil;
		int attemptsInWindow;
		int totalAttempts;
		bool abandoned;
	};
	CUtlVector<LobbyMetadataRetry_t> m_MetadataRetries;
	double m_LastSuccessfulLobbySearch = 0;
	double m_NextLobbyRefresh = 0;
	double m_NextServerSearch = 0;
	double m_NextPopulationSearch = 0;
	bool m_Enabled;
	double m_NextSearch, m_Deadline;
	CUtlVector<TerrorSearchResult *> m_LanResults;
	HServerListRequest m_LanRequest, m_InternetRequest;
	class ServerRulesQuery : public ISteamMatchmakingRulesResponse
	{
	  public:
		TerrorSearchResult *result;
		HServerQuery query;
		double deadline;
		bool done;
		ServerRulesQuery( TerrorSearchResult *value )
		    : result( value ), query( HSERVERQUERY_INVALID ), deadline( Plat_FloatTime() + 5 ), done( false )
		{
		}
		~ServerRulesQuery()
		{
			if ( query != HSERVERQUERY_INVALID && Steam() && Steam()->SteamMatchmakingServers() )
				Steam()->SteamMatchmakingServers()->CancelServerQuery( query );
			delete result;
		}

		void RulesResponded( const char *key, const char *value )
		{
			if ( !key || !value || done )
				return;
			KeyValues *details = result->GetGameDetails();
			if ( !Q_strcmp( key, "terror_rules" ) )
				TerrorAdvanced::DecodeServerRules( value, details );
			else if ( !Q_strcmp( key, "mp_gamemode" ) )
				details->SetString( "game/mode", value );
			else if ( !Q_strcmp( key, "z_difficulty" ) )
				details->SetString( "game/difficulty", value );
			else if ( !Q_strcmp( key, "mp_roundlimit" ) )
				details->SetInt( "game/maxrounds", clamp( atoi( value ), 0, 255 ) );
			else if ( !Q_strcmp( key, "z_max_player_zombies" ) && value[0] >= '0' && value[0] <= '4' &&
			          !value[1] )
				details->SetInt( "server/infected_slots", value[0] - '0' );
			else if ( !Q_strcmp( key, "dedicated" ) )
			{
				details->SetString( "server/dedicated", value );
				details->SetString( "options/server", !Q_strcmp( value, "1" ) ? "dedicated" : "listen" );
			}
		}

		void RulesFailedToRespond()
		{
			done = true;
		}

		void RulesRefreshComplete()
		{
			done = true;
		}
	};
	CUtlVector<ServerRulesQuery *> m_RulesQueries;
	void AddServerResult( TerrorSearchResult *result )
	{
		KeyValues *details = result->GetGameDetails();
		ExtendTerrorServerDetails( details ); // authoritative mode now available
		const char *serverMode = details->GetString( "game/mode" );
		const int survivorSlots =
		    details->GetInt( TerrorModeSupportsExtraSurvivors( serverMode ) ? "game/advanced/campaign_slots"
		                                                                    : "game/advanced/team_slots",
		                     -1 );
		const int infectedSlots = TerrorModeAllowsInfected( serverMode )
		                              ? details->GetInt( "server/infected_slots", -1 ) : 0;
		if ( survivorSlots > 0 && infectedSlots >= 0 )
			details->SetInt( "members/numSlots",
			                 MIN( details->GetInt( "members/numSlots" ), survivorSlots + infectedSlots ) );
		const char *mode = m_Params->GetString( "game/mode" );
		const char *difficulty = m_Params->GetString( "game/difficulty" );
		const char *builtin = m_Params->GetString( "game/missioninfo/builtin" );
		if ( !TerrorAdvanced::Matches( details ) ||
		     !TerrorSessionSearchMatches( m_Params, details ) ||
		     ( SearchValueSpecified( m_Params->GetString( "game/state" ) ) &&
		       Q_stricmp( m_Params->GetString( "game/state" ), details->GetString( "game/state" ) ) ) ||
		     ( *mode && Q_stricmp( mode, "any" ) && Q_stricmp( mode, details->GetString( "game/mode" ) ) ) ||
		     ( *difficulty && Q_stricmp( difficulty, "any" ) &&
		       Q_stricmp( difficulty, details->GetString( "game/difficulty" ) ) ) ||
		     !TerrorMissionInfoMatchesFilter( builtin, details ) )
		{
			delete result;
			return;
		}
		FOR_EACH_VEC( m_LanResults, i )
		if ( m_LanResults[i]->GetOnlineId() == result->GetOnlineId() )
		{
			delete result;
			return;
		}
		m_LanResults.AddToTail( result );
		Notify( "searchfinished" );
	}


	void CancelLanSearch()
	{
		m_RulesQueries.PurgeAndDeleteElements();
		ISteamMatchmakingServers *api = Steam() ? Steam()->SteamMatchmakingServers() : NULL;
		if ( m_InternetRequest && api )
		{
			api->CancelQuery( m_InternetRequest );
			api->ReleaseRequest( m_InternetRequest );
		}
		m_InternetRequest = NULL;
		HServerListRequest request = m_LanRequest;
		m_LanRequest = NULL;
		ISteamMatchmakingServers *servers = Steam() ? Steam()->SteamMatchmakingServers() : NULL;
		if ( request && servers )
		{
			servers->CancelQuery( request );
			servers->ReleaseRequest( request );
		}
	}

	void ServerResponded( HServerListRequest request, int index ) OVERRIDE
	{
		const bool lan = request == m_LanRequest;
		if ( ( !lan && request != m_InternetRequest ) || !m_Enabled ||
		     ( lan && !net_allow_multicast.GetBool() ) )
			return;
		ISteamMatchmakingServers *servers = Steam() ? Steam()->SteamMatchmakingServers() : NULL;
		gameserveritem_t *server = servers ? servers->GetServerDetails( request, index ) : NULL;
		if ( !server || !s_Host || Q_stricmp( server->m_szGameDir, s_Host->GetModDirectory() ) ||
		     m_RulesQueries.Count() >= 64 )
			return;
		TerrorSearchResult *result = new TerrorSearchResult( *server );
		result->GetGameDetails()->SetString( "system/network", lan ? "LAN" : "LIVE" );
		ServerRulesQuery *query = new ServerRulesQuery( result );
		m_RulesQueries.AddToTail( query );
		query->query =
		    servers->ServerRules( server->m_NetAdr.GetIP(), server->m_NetAdr.GetQueryPort(), query );
		if ( query->query == HSERVERQUERY_INVALID )
			query->done = true;
	}

	void ServerFailedToRespond( HServerListRequest, int ) OVERRIDE {}
	void RefreshComplete( HServerListRequest request, EMatchMakingServerResponse ) OVERRIDE
	{
		if ( ( request == m_LanRequest || request == m_InternetRequest ) && m_Enabled )
			Notify( "searchfinished" );
	}

	int m_PublicPopulation = -1;
	bool m_CountingPresence = false;
	SteamAPICall_t m_PublicLobbyCall = k_uAPICallInvalid;
	CCallResult<TerrorSearchManager, LobbyMatchList_t> m_Call;
	void Notify( const char *state )
	{
		KeyValues *e = new KeyValues( "OnMatchSearchMgrUpdate" );
		e->SetPtr( "mgr", this );
		e->SetString( "update", state );
		if ( m_Params->GetBool( "ui/count_population" ) )
			e->SetInt( "l4d3_population", m_PublicPopulation );
		s_Events.BroadcastEvent( e );
		e->deleteThis();
	}

	bool RequestMissingLobbyMetadata( ISteamMatchmaking *mm, CSteamID lobby, double now )
	{
		int index = m_MetadataRetries.InvalidIndex();
		for ( int i = 0; i < m_MetadataRetries.Count(); ++i )
			if ( m_MetadataRetries[i].lobby == lobby )
			{
				index = i;
				break;
			}
		if ( index == m_MetadataRetries.InvalidIndex() )
		{
			LobbyMetadataRetry_t retry = {};
			retry.lobby = lobby;
			retry.nextRequest = now;
			index = m_MetadataRetries.AddToTail( retry );
		}

		LobbyMetadataRetry_t &retry = m_MetadataRetries[index];
		if ( retry.abandoned || now < retry.cooldownUntil )
			return false;
		if ( retry.attemptsInWindow >= 6 )
		{
			if ( retry.totalAttempts >= 18 )
			{
				retry.abandoned = true;
				Warning( "[Matchmaking] Stopped requesting metadata for lobby %llu after %d attempts; refresh the browser to retry.\n",
				         lobby.ConvertToUint64(), retry.totalAttempts );
				return false;
			}
			retry.cooldownUntil = now + 60.0;
			retry.attemptsInWindow = 0;
			return false;
		}
		if ( now >= retry.nextRequest )
		{
			mm->RequestLobbyData( lobby );
			retry.nextRequest = now + 2.0;
			++retry.attemptsInWindow;
			++retry.totalAttempts;
		}
		return true;
	}

	void RefreshLobbyResults()
	{
		ISteamMatchmaking *mm = Steam() ? Steam()->SteamMatchmaking() : NULL;
		if ( !mm || !s_Host )
			return;
		CUtlVector<CSteamID> candidates;
		if ( Plat_FloatTime() - m_LastSuccessfulLobbySearch <= 30 )
			candidates.AddVectorToTail( m_DiscoveredLobbies );
		CollectTerrorLobbyCandidates( mm, 0, candidates );
		m_Results.PurgeAndDeleteElements();
		bool pendingLobbyMetadata = false;
		FOR_EACH_VEC( candidates, i )
		{
			const CSteamID lobby = candidates[i];
			// RequestLobbyList can return a valid lobby ID before all of its
			// custom metadata is present in the local cache. Retry with a bounded
			// per-lobby schedule instead of dropping it or spamming Steam every frame.
			if ( !*mm->GetLobbyData( lobby, "game/dir" ) ||
			     !*mm->GetLobbyData( lobby, TERROR_STEAM_LOBBY_MARKER ) ||
			     !*mm->GetLobbyData( lobby, TERROR_STEAM_LOBBY_VERSION_KEY ) ||
			     !*mm->GetLobbyData( lobby, "game/state" ) ||
			     !*mm->GetLobbyData( lobby, "system/access" ) ||
				     !*mm->GetLobbyData( lobby, "game/mode" ) ||
				     !*mm->GetLobbyData( lobby, "lobby/host" ) )
			{
				if ( RequestMissingLobbyMetadata( mm, lobby, Plat_FloatTime() ) )
					pendingLobbyMetadata = true;
				continue;
			}
			for ( int pending = m_MetadataRetries.Count() - 1; pending >= 0; --pending )
				if ( m_MetadataRetries[pending].lobby == lobby )
					m_MetadataRetries.Remove( pending );
			if ( !CompatiblePlayableLobby( mm, lobby ) ||
			     Q_stricmp( mm->GetLobbyData( lobby, "system/access" ), "public" ) ||
			     !*mm->GetLobbyData( lobby, "game/mode" ) || !*mm->GetLobbyData( lobby, "game/state" ) ||
			     *mm->GetLobbyData( lobby, CFmtStr( "kick_%llu", s_Host->GetLocalXUID() ) ) ||
			     V_atoui64( mm->GetLobbyData( lobby, "lobby/host" ) ) == s_Host->GetLocalXUID() )
				continue;
			TerrorSearchResult *candidate = new TerrorSearchResult( lobby );
			KeyValues *details = candidate->GetGameDetails();
			const char *builtin = m_Params->GetString( "game/missioninfo/builtin" );
			if ( TerrorMissionInfoMatchesFilter( builtin, details ) &&
			     TerrorAdvanced::Matches( details ) && TerrorSessionSearchMatches( m_Params, details ) &&
			     ( !SearchValueSpecified( m_Params->GetString( "game/state" ) ) ||
			       !Q_stricmp( m_Params->GetString( "game/state" ), details->GetString( "game/state" ) ) ) )
				m_Results.AddToTail( candidate );
			else
				delete candidate;
		}
		// The friends list can supply a public listing even when Steam
		// returned no searchable lobby metadata for that friend.
		IPlayerManager *players = GetTerrorMatchFramework()->GetMatchSystem()->GetPlayerManager();
		IMatchSession *local = GetTerrorMatchFramework()->GetMatchSession();
		const int numFriends = players->GetNumFriends();
		for ( int i = 0; i < numFriends; ++i )
		{
			IPlayerFriend *player = players->GetFriendByIndex( i );
			KeyValues *details = player ? player->GetGameDetails() : NULL;
			if ( !details || !details->GetBool( "system/friendPresence" ) ||
			     Q_stricmp( details->GetString( "system/access" ), "public" ) )
				continue;
			const uint64 lobbyId = details->GetUint64( "system/lobby" );
			if ( ( local && local->GetSessionID() == lobbyId ) || GetResultByOnlineId( lobbyId ) )
				continue;
			const char *state = m_Params->GetString( "game/state" );
			if ( TerrorMissionInfoMatchesFilter( m_Params->GetString( "game/missioninfo/builtin" ), details ) &&
			     TerrorAdvanced::Matches( details ) && TerrorSessionSearchMatches( m_Params, details ) &&
			     ( !SearchValueSpecified( state ) || !Q_stricmp( state, details->GetString( "game/state" ) ) ) )
				m_Results.AddToTail( new TerrorSearchResult( CSteamID( lobbyId ), details ) );
		}

		for ( int pending = m_MetadataRetries.Count() - 1; pending >= 0; --pending )
			if ( candidates.Find( m_MetadataRetries[pending].lobby ) == candidates.InvalidIndex() )
				m_MetadataRetries.Remove( pending );
		m_NextLobbyRefresh = Plat_FloatTime() + ( pendingLobbyMetadata ? 1.0 : 2.0 );
	}

	void Completed( LobbyMatchList_t *response, bool failed )
	{
		if ( s_pActiveBrowserSearch != this )
			return;
		s_pActiveBrowserSearch = NULL;
		m_Deadline = 0;
		m_PublicLobbyCall = k_uAPICallInvalid;
		if ( !m_Enabled )
			return;
		ISteamMatchmaking *mm = Steam() ? Steam()->SteamMatchmaking() : NULL;
		if ( m_CountingPresence )
		{
			m_CountingPresence = false;
			m_PublicPopulation = -1;
			const uint32 serverTime = Steam() && Steam()->SteamUtils() ? Steam()->SteamUtils()->GetServerRealTime() : 0;
			if ( !failed && response && mm && s_Host && serverTime && response->m_nLobbiesMatching < 50 )
			{
				CUtlVector<XUID> counted;
				if ( s_LocalPresenceXuid )
					counted.AddToTail( s_LocalPresenceXuid );
				for ( uint32 i = 0; i < response->m_nLobbiesMatching; ++i )
				{
					const CSteamID lobby = mm->GetLobbyByIndex( i );
					if ( !lobby.IsValid() || !lobby.IsLobby() || Q_stricmp( mm->GetLobbyData( lobby, "game/dir" ), s_Host->GetModDirectory() ) ||
					     Q_stricmp( mm->GetLobbyData( lobby, "system/access" ), kTerrorPresenceAccess ) ||
					     Q_strcmp( mm->GetLobbyData( lobby, "presence/version" ), kTerrorPresenceVersion ) )
						continue;
					const uint64 seen = V_atoui64( mm->GetLobbyData( lobby, "presence/seen" ) );
					const XUID id = V_atoui64( mm->GetLobbyData( lobby, "presence/steamid" ) );
					const CSteamID user( id );
					if ( user.IsValid() && user.BIndividualAccount() && seen && seen <= serverTime && serverTime - seen <= kTerrorPresenceTTL && counted.Find( id ) == counted.InvalidIndex() )
						counted.AddToTail( id );
				}
				m_PublicPopulation = counted.Count();
			}
			m_NextSearch = Plat_FloatTime() + 5;
			Notify( "searchfinished" );
			return;
		}
		if ( !failed && response && mm )
		{
			m_DiscoveredLobbies.Purge();
			for ( uint32 i = 0; i < response->m_nLobbiesMatching; ++i )
			{
				const CSteamID lobby = mm->GetLobbyByIndex( i );
				if ( lobby.IsValid() && lobby.IsLobby() && m_DiscoveredLobbies.Find( lobby ) == m_DiscoveredLobbies.InvalidIndex() )
					m_DiscoveredLobbies.AddToTail( lobby );
			}
			m_LastSuccessfulLobbySearch = Plat_FloatTime();
		}
		RefreshLobbyResults();
		if ( !failed && response )
			Msg( "[Matchmaking] Public browser: Steam=%u, cached=%d, accepted=%d.\n", response->m_nLobbiesMatching, m_DiscoveredLobbies.Count(), m_Results.Count() );
		// A separate Steam request prevents presence-only rooms from consuming playable results.
		if ( m_Params->GetBool( "ui/count_population" ) && mm && s_Host && !s_bSessionSearchActive && !s_pActiveBrowserSearch &&
		     Plat_FloatTime() >= m_NextPopulationSearch )
		{
			m_NextPopulationSearch = Plat_FloatTime() + 30;
			mm->AddRequestLobbyListStringFilter( "game/dir", s_Host->GetModDirectory(), k_ELobbyComparisonEqual );
			mm->AddRequestLobbyListStringFilter( "system/access", kTerrorPresenceAccess, k_ELobbyComparisonEqual );
			mm->AddRequestLobbyListStringFilter( "presence/version", kTerrorPresenceVersion, k_ELobbyComparisonEqual );
			mm->AddRequestLobbyListDistanceFilter( k_ELobbyDistanceFilterWorldwide );
			mm->AddRequestLobbyListResultCountFilter( 50 );
			m_PublicLobbyCall = mm->RequestLobbyList();
			if ( m_PublicLobbyCall != k_uAPICallInvalid )
			{
				s_pActiveBrowserSearch = this;
				m_CountingPresence = true;
				m_Deadline = Plat_FloatTime() + 15;
				m_Call.Set( m_PublicLobbyCall, this, &TerrorSearchManager::Completed );
				Notify( "result" );
				return;
			}
		}
		m_NextSearch = Plat_FloatTime() + 5;
		Notify( "searchfinished" );
	}

  public:
	TerrorSearchManager( KeyValues *params )
	    : m_Params( params ? params->MakeCopy() : new KeyValues( "Search" ) ), m_Enabled( true ),
	      m_NextSearch( 0 ), m_Deadline( 0 ), m_LanRequest( NULL ), m_InternetRequest( NULL )
	{
		s_SearchManagers.AddToTail( this );
	}
	void CancelLobbySearch()
	{
		if ( s_pActiveBrowserSearch == this )
			s_pActiveBrowserSearch = NULL;
		m_Call.Cancel();
		m_PublicLobbyCall = k_uAPICallInvalid;
		m_Deadline = 0;
		m_CountingPresence = false;
		m_NextSearch = Plat_FloatTime() + 10;
	}

	~TerrorSearchManager()
	{
		CancelLobbySearch();
		CancelLanSearch();
		m_LanResults.PurgeAndDeleteElements();
		m_Call.Cancel();
		m_Results.PurgeAndDeleteElements();
		m_Params->deleteThis();
		s_SearchManagers.FindAndRemove( this );
	}

	void EnableResultsUpdate( bool enable, KeyValues *params = NULL )
	{
		CancelLanSearch();
		m_LanResults.PurgeAndDeleteElements();
		CancelLobbySearch();
		m_PublicLobbyCall = k_uAPICallInvalid;
		m_CountingPresence = false;
		m_PublicPopulation = -1;
		m_Deadline = 0;
		m_Enabled = enable;
		m_DiscoveredLobbies.Purge();
			m_MetadataRetries.Purge();
		m_Results.PurgeAndDeleteElements();
		m_NextLobbyRefresh = m_NextServerSearch = m_NextPopulationSearch = 0;
		if ( params )
		{
			m_Params->deleteThis();
			m_Params = params->MakeCopy();
		}
		m_NextSearch = 0;
	}

	int GetNumResults()
	{
		return m_Results.Count() + m_LanResults.Count();
	}

	IMatchSearchResult *GetResultByIndex( int index )
	{
		if ( m_Results.IsValidIndex( index ) )
			return m_Results[index];
		index -= m_Results.Count();
		return m_LanResults.IsValidIndex( index ) ? m_LanResults[index] : NULL;
	}

	IMatchSearchResult *GetResultByOnlineId( XUID id )
	{
		FOR_EACH_VEC( m_Results, i ) if ( m_Results[i]->GetOnlineId() == id ) return m_Results[i];
		FOR_EACH_VEC( m_LanResults, i ) if ( m_LanResults[i]->GetOnlineId() == id ) return m_LanResults[i];
		return NULL;
	}

	void Destroy()
	{
		delete this;
	}

	void RunFrame()
	{
		if ( !net_allow_multicast.GetBool() && m_LanRequest )
		{
			if ( Steam() && Steam()->SteamMatchmakingServers() )
			{
				Steam()->SteamMatchmakingServers()->CancelQuery( m_LanRequest );
				Steam()->SteamMatchmakingServers()->ReleaseRequest( m_LanRequest );
			}
			m_LanRequest = NULL;
			for ( int i = m_LanResults.Count() - 1; i >= 0; --i )
				if ( !Q_stricmp( m_LanResults[i]->GetGameDetails()->GetString( "system/network" ), "LAN" ) )
				{
					delete m_LanResults[i];
					m_LanResults.Remove( i );
				}
		}
		for ( int i = m_RulesQueries.Count() - 1; i >= 0; --i )
		{
			ServerRulesQuery *query = m_RulesQueries[i];
			if ( !query->done && Plat_FloatTime() < query->deadline )
				continue;
			TerrorSearchResult *result = query->result;
			query->result = NULL;
			delete query;
			m_RulesQueries.Remove( i );
			if ( !Q_stricmp( result->GetGameDetails()->GetString( "system/network" ), "LAN" ) &&
			     !net_allow_multicast.GetBool() )
				delete result;
			else
				AddServerResult( result );
		}
		if ( !m_Enabled )
			return;
		double now = Plat_FloatTime();
		if ( now >= m_NextLobbyRefresh && Q_stricmp( m_Params->GetString( "system/network" ), "LAN" ) )
		{
			RefreshLobbyResults();
			Notify( "result" );
		}
		if ( m_Deadline )
		{
			ISteamUtils *utils = Steam() ? Steam()->SteamUtils() : NULL;
			bool failed = false;
			if ( utils && m_PublicLobbyCall != k_uAPICallInvalid && utils->IsAPICallCompleted( m_PublicLobbyCall, &failed ) )
			{
				LobbyMatchList_t result = {};
				const bool received = utils->GetAPICallResult( m_PublicLobbyCall, &result, sizeof( result ), LobbyMatchList_t::k_iCallback, &failed );
				m_Call.Cancel();
				Completed( received ? &result : NULL, failed || !received );
				return;
			}
			if ( now > m_Deadline )
			{
				CancelLobbySearch();
				m_PublicLobbyCall = k_uAPICallInvalid;
				m_PublicPopulation = -1;
				m_CountingPresence = false;
				m_Deadline = 0;
				m_NextSearch = now + 10;
				Notify( "searchfinished" );
			}
			return;
		}
		if ( now < m_NextSearch || s_bSessionSearchActive || s_pActiveBrowserSearch )
			return;
		if ( now >= m_NextServerSearch )
		{
		m_NextServerSearch = now + 10;
		CancelLanSearch();
		m_LanResults.PurgeAndDeleteElements();
		if ( net_allow_multicast.GetBool() && Steam() && Steam()->SteamMatchmakingServers() &&
		     Steam()->SteamUtils() )
			m_LanRequest = Steam()->SteamMatchmakingServers()->RequestLANServerList(
			    Steam()->SteamUtils()->GetAppID(), this );
		if ( Steam() && Steam()->SteamMatchmakingServers() && Steam()->SteamUtils() &&
		     Q_stricmp( m_Params->GetString( "system/network" ), "LAN" ) )
		{
			MatchMakingKeyValuePair_t filter;
			Q_strncpy( filter.m_szKey, "gamedir", sizeof( filter.m_szKey ) );
			Q_strncpy( filter.m_szValue, s_Host->GetModDirectory(), sizeof( filter.m_szValue ) );
			MatchMakingKeyValuePair_t *first = &filter;
			m_InternetRequest = Steam()->SteamMatchmakingServers()->RequestInternetServerList(
			    Steam()->SteamUtils()->GetAppID(), &first, 1, this );
		}
		}
		ISteamMatchmaking *mm = Steam() ? Steam()->SteamMatchmaking() : NULL;
		m_NextSearch = now + 5;
		if ( !Q_stricmp( m_Params->GetString( "system/network" ), "LAN" ) )
		{
			Notify( "searchfinished" );
			return;
		}
		if ( !mm )
		{
			Notify( "searchfinished" );
			return;
		}
		ApplyPlayableLobbyFilters( mm, m_Params->GetInt( "members/numPlayers", 1 ), false );
		m_Deadline = now + 25;
		s_pActiveBrowserSearch = this;
		m_PublicLobbyCall = mm->RequestLobbyList();
		if ( m_PublicLobbyCall == k_uAPICallInvalid )
		{
			Completed( NULL, true );
			return;
		}
		m_Call.Set( m_PublicLobbyCall, this, &TerrorSearchManager::Completed );
		Notify( "searchstarted" );
	}
};

// Legacy GameUI adds license bits for specials such as the preorder bat.
ConVar mm_dlcs_mask_fake( "mm_dlcs_mask_fake", "" );
ConVar mm_dlcs_mask_extras( "mm_dlcs_mask_extras", "" );

// PC DLC state comes from the same Steam Apps interface as the native manager.
class TerrorDlcManager : public IDlcManager
{
	KeyValues *m_Data = new KeyValues( "DlcManager" );
	bool m_Ready = false;

  public:
	~TerrorDlcManager()
	{
		m_Data->deleteThis();
	}

	void RequestDlcUpdate() OVERRIDE
	{
		ISteamApps *apps = Steam() ? Steam()->SteamApps() : NULL;
		m_Ready = apps != NULL;
		if ( !apps )
			return;
		m_Data->Clear();
		for ( int i = 0; i < apps->GetDLCCount(); ++i )
		{
			AppId_t id = 0;
			bool available = false;
			char name[256];
			if ( !apps->BGetDLCDataByIndex( i, &id, &available, name, sizeof( name ) ) )
				continue;
			KeyValues *item = m_Data->FindKey( CFmtStr( "apps/%u", id ), true );
			item->SetString( "displayname", name );
			item->SetBool( "available", available );
			item->SetBool( "installed", apps->BIsDlcInstalled( id ) );
		}
	}

	bool IsDlcUpdateFinished( bool wait = false ) OVERRIDE
	{
		if ( !m_Ready )
			RequestDlcUpdate();
		return m_Ready;
	}

	KeyValues *GetDataInfo() OVERRIDE
	{
		if ( !m_Ready )
			RequestDlcUpdate();
		const char *pszOverride = mm_dlcs_mask_fake.GetString();
		const uint64 installed = *pszOverride ? static_cast<uint32>( mm_dlcs_mask_fake.GetInt() )
		                                     : static_cast<uint32>( mm_dlcs_mask_extras.GetInt() );
		m_Data->SetUint64( "@info/installed", installed );
		return m_Data;
	}
};
static TerrorDlcManager s_TerrorDlc;
void TerrorTitle::RunFrame()
{
	s_TerrorDlc.IsDlcUpdateFinished();
}

class TerrorSteamServers : public IServerManager, private ISteamMatchmakingServerListResponse
{
	HServerListRequest m_Request = NULL;
	CUtlVector<TerrorSearchResult *> m_Servers;
	CUtlVector<TerrorSearchResult *> m_Pending;
	double m_NextRefresh = 0.0;
	double m_Deadline = 0.0;
	bool m_Enabled = false;
	bool m_Complete = false;
	bool m_Publish = false;

	void CancelRequest()
	{
		HServerListRequest request = m_Request;
		m_Request = NULL;
		m_Complete = false;
		if ( request && Steam() && Steam()->SteamMatchmakingServers() )
		{
			Steam()->SteamMatchmakingServers()->CancelQuery( request );
			Steam()->SteamMatchmakingServers()->ReleaseRequest( request );
		}
		m_Pending.PurgeAndDeleteElements();
	}

	void Notify( const char *state )
	{
		KeyValues::AutoDelete event( new KeyValues( "OnMatchServerMgrUpdate" ) );
		event->SetString( "update", state );
		s_Events.BroadcastEvent( event );
	}

	void ServerResponded( HServerListRequest request, int index ) override
	{
		if ( request != m_Request || !s_Host || !Steam() || !Steam()->SteamMatchmakingServers() )
			return;
		const gameserveritem_t *server = Steam()->SteamMatchmakingServers()->GetServerDetails( request, index );
		if ( !server || server->m_bPassword || !server->m_NetAdr.GetIP() ||
		     !server->m_NetAdr.GetConnectionPort() || Q_stricmp( server->m_szGameDir, s_Host->GetModDirectory() ) )
			return;
		TerrorSearchResult *result = new TerrorSearchResult( *server, true );
		FOR_EACH_VEC( m_Pending, i )
		{
			if ( m_Pending[i]->GetOnlineId() == result->GetOnlineId() )
			{
				delete result;
				return;
			}
		}
		m_Pending.AddToTail( result );
	}

	void ServerFailedToRespond( HServerListRequest, int ) override {}

	void RefreshComplete( HServerListRequest request, EMatchMakingServerResponse response ) override
	{
		if ( request == m_Request )
		{
			m_Publish = response == eServerResponded || response == eNoServersListedOnMasterServer;
			m_Complete = true;
		}
	}

public:
	~TerrorSteamServers() { EnableServersUpdate( false ); }

	void EnableServersUpdate( bool enabled ) override
	{
		if ( enabled == m_Enabled )
			return;
		m_Enabled = enabled;
		m_NextRefresh = 0.0;
		if ( !enabled )
		{
			CancelRequest();
			m_Servers.PurgeAndDeleteElements();
		}
	}

	int GetNumServers() override { return m_Servers.Count(); }

	IMatchServer *GetServerByIndex( int index ) override
	{
		return m_Servers.IsValidIndex( index ) ? m_Servers[index] : NULL;
	}

	IMatchServer *GetServerByOnlineId( XUID id ) override
	{
		FOR_EACH_VEC( m_Servers, i )
			if ( m_Servers[i]->GetOnlineId() == id )
				return m_Servers[i];
		return NULL;
	}

	void RunFrame()
	{
		if ( !m_Enabled || !s_Host || !Steam() )
			return;

		const double now = Plat_FloatTime();
		if ( m_Request )
		{
			if ( m_Complete || now >= m_Deadline )
			{
				// Publish from the main frame, outside Steam's callback.
				if ( m_Complete && m_Publish )
					m_Servers.Swap( m_Pending );
				CancelRequest();
				m_NextRefresh = now + 45.0;
				Notify( "searchfinished" );
			}
			return;
		}
		if ( now < m_NextRefresh || !Steam()->SteamMatchmakingServers() || !Steam()->SteamUtils() )
			return;

		MatchMakingKeyValuePair_t filter;
		Q_strncpy( filter.m_szKey, "gamedir", sizeof( filter.m_szKey ) );
		Q_strncpy( filter.m_szValue, s_Host->GetModDirectory(), sizeof( filter.m_szValue ) );
		MatchMakingKeyValuePair_t *filters[] = { &filter };
		m_Request = Steam()->SteamMatchmakingServers()->RequestInternetServerList(
		    Steam()->SteamUtils()->GetAppID(), filters, ARRAYSIZE( filters ), this );
		m_Deadline = now + 30.0;
		m_NextRefresh = now + 45.0;
		if ( m_Request )
			Notify( "searchstarted" );
	}
};

class TerrorSystem : public IMatchSystem
{
  public:
	TerrorPlayers players;
	TerrorVoice voice;
	TerrorSteamServers servers;
	IDlcManager *GetDlcManager() OVERRIDE
	{
		return &s_TerrorDlc;
	}

	IPlayerManager *GetPlayerManager()
	{
		return &players;
	}

	IMatchVoice *GetMatchVoice()
	{
		return &voice;
	}

	IServerManager *GetUserGroupsServerManager()
	{
		return &servers;
	}

	ISearchManager *CreateGameSearchManager( KeyValues *params )
	{
		return new TerrorSearchManager( params );
	}

	IDatacenter *GetDatacenter()
	{
		return NULL;
	}
};
class TerrorFramework : public IMatchFramework, public ITerrorMatchModule, private IMatchNetworkMsgController
{
	TerrorSession *m_Session;
	TerrorSystem m_System;
	TerrorTitle m_Title;
	TerrorExtensions m_Extensions;
	CSteamID m_Lobby;
	CSteamID m_PresenceLobby;
	SteamAPICall_t m_PresenceCall = k_uAPICallInvalid;
	CCallResult<TerrorFramework, LobbyCreated_t> m_PresenceCreated;
	double m_NextPresence = 0;
	bool m_Registered;
	double m_LastRefresh;
	CSteamID m_InterruptedLobby;
	uint64 m_LastOnlineUser = 0;
	uint64 m_InterruptedUser = 0;
	double m_RecoverUntil = 0;
	uint32 m_HostedIP = 0;
	uint16 m_HostedPort = 0;
	CSteamID m_HostedSteamID;
	bool m_ListenLaunchPending = false;
	double m_NextListenDiagnostic = 0;
	INetSupport *m_NetSupport = NULL;
	IVEngineClient *m_EngineClient = NULL;
	uint32 m_ConnectIP = 0;
	uint16 m_ConnectPort = 0;
	CSteamID m_ConnectSteamID;
	CSteamID m_ConnectLobby;
	bool m_bConnectRetryHandled = false;
	bool m_bConnectRetryDispatch = false;
	bool m_Ready;
	double m_CreateStarted;
	SteamAPICall_t m_CreateCall;
	CCallResult<TerrorFramework, LobbyCreated_t> m_Create;
	SteamAPICall_t m_JoinCall = k_uAPICallInvalid;
	CCallResult<TerrorFramework, LobbyEnter_t> m_Join;
	CCallResult<TerrorFramework, LobbyMatchList_t> m_Search;
	STEAM_CALLBACK_MANUAL( TerrorFramework, OnEnter, LobbyEnter_t, m_Enter );
	STEAM_CALLBACK_MANUAL( TerrorFramework, OnInvite, GameLobbyJoinRequested_t, m_Invite );
	STEAM_CALLBACK_MANUAL( TerrorFramework, OnRichInvite, GameRichPresenceJoinRequested_t, m_RichInvite );
	STEAM_CALLBACK_MANUAL( TerrorFramework, OnServer, LobbyGameCreated_t, m_Server );
	STEAM_CALLBACK_MANUAL( TerrorFramework, OnChat, LobbyChatMsg_t, m_Chat );
	STEAM_CALLBACK_MANUAL( TerrorFramework, OnLobbyData, LobbyDataUpdate_t, m_LobbyData );
	STEAM_CALLBACK_MANUAL( TerrorFramework, OnLobbyMembers, LobbyChatUpdate_t, m_LobbyMembers );
	CUtlVector<XUID> m_Members;
	bool m_CloseRequested;
	CSteamID m_ExpectedLobby;
	CSteamID m_QueuedInvite;
	CSteamID m_QueuedEnteredLobby;
	CSteamID m_AbandonedLobby;
	double m_AbandonedLobbyUntil = 0;
	double m_EndpointWaitStarted = 0;
	double m_NextEndpointLog = 0;
	bool m_WaitingForLobbyData = false;
	double m_NextJoinMetadataRequest = 0;
	bool IsLocalLobbyMember( CSteamID lobby );

	void ClearPendingJoin( bool leaveLobby );
	void SendPendingJoin();
	void JoinCompleted( LobbyEnter_t *result, bool failed );
	void FinishJoin();
	bool ConnectToLobbyServer();
	bool WaitForLobbyServer();
	bool ResolveLocalListenServer( KeyValues *settings, uint32 &ip, uint16 &port, CSteamID &peer, const char *&map, bool &loading );
	bool ResolveLobbyServer( KeyValues *settings, uint32 &ip, uint16 &port, CSteamID &server, bool &dedicated );
	double m_ChatSent;
	double m_JoinStarted;
	double m_SearchStarted = 0;
	SteamAPICall_t m_SearchCall = k_uAPICallInvalid;
	double m_SearchRetryAt = 0;
	bool m_SearchRetried = false;
	CUtlString m_SearchState;
	KeyValues *m_SearchSettings = NULL;

	void Error( const char *reason, bool preserveSession = false )
	{
		KeyValues *e = new KeyValues( "OnMatchSessionUpdate" );
		e->SetString( "state", "error" );
		e->SetString( "error", reason );
		e->SetBool( "preserve_session", preserveSession );
		s_Events.BroadcastEvent( e );
		e->deleteThis();
	}

	ISteamMatchmaking *MM()
	{
		return Steam() ? Steam()->SteamMatchmaking() : NULL;
	}

	bool Online()
	{
		CSteamAPIContext *context = Steam();
		return context && context->SteamUser() && context->SteamMatchmaking() && context->SteamFriends() &&
		       context->SteamUser()->BLoggedOn();
	}

	void RegisterCallbacks()
	{
		if ( !m_Registered && Online() )
		{
			m_Enter.Register( this, &TerrorFramework::OnEnter );
			m_Invite.Register( this, &TerrorFramework::OnInvite );
			m_RichInvite.Register( this, &TerrorFramework::OnRichInvite );
			m_Server.Register( this, &TerrorFramework::OnServer );
			m_Chat.Register( this, &TerrorFramework::OnChat );
			m_LobbyData.Register( this, &TerrorFramework::OnLobbyData );
			m_LobbyMembers.Register( this, &TerrorFramework::OnLobbyMembers );
			m_Registered = true;
		}
	}

	void StopPresence()
	{
		s_LocalPresenceXuid = 0;
		if ( MM() && m_PresenceLobby.IsValid() )
			MM()->LeaveLobby( m_PresenceLobby );
		m_PresenceLobby = CSteamID();
		m_NextPresence = 0;
	}

	void PresenceCreated( LobbyCreated_t *result, bool failed )
	{
		m_PresenceCall = k_uAPICallInvalid;
		if ( !result || failed || result->m_eResult != k_EResultOK )
		{
			m_NextPresence = Plat_FloatTime() + 30;
			return;
		}
		m_PresenceLobby = CSteamID( result->m_ulSteamIDLobby );
		m_NextPresence = 0;
	}

	void UpdatePresence()
	{
		if ( !Online() || !Steam()->SteamUtils() )
		{
			StopPresence();
			return;
		}
		ISteamUtils *utils = Steam()->SteamUtils();
		ISteamMatchmaking *mm = MM();
		const double now = Plat_FloatTime();
		const CSteamID local = Steam()->SteamUser()->GetSteamID();
		if ( !local.IsValid() || !local.BIndividualAccount() )
			return;
		if ( m_PresenceCall != k_uAPICallInvalid )
		{
			bool failed = false;
			if ( !utils->IsAPICallCompleted( m_PresenceCall, &failed ) )
				return;
			LobbyCreated_t result = {};
			const bool received = utils->GetAPICallResult( m_PresenceCall, &result, sizeof( result ), LobbyCreated_t::k_iCallback, &failed );
			m_PresenceCreated.Cancel();
			PresenceCreated( received ? &result : NULL, failed || !received );
		}
			// This invisible presence room is created by this client and is not
			// a playable lobby. Membership is enough to detect that we left it;
			// GetLobbyOwner can warn before its metadata has been cached.
			if ( m_PresenceLobby.IsValid() && !IsLocalLobbyMember( m_PresenceLobby ) )
			StopPresence();
		if ( now < m_NextPresence )
			return;
		m_NextPresence = now + 30;
		if ( !m_PresenceLobby.IsValid() )
		{
			// Never compete with a playable lobby's pending create or join.
			if ( m_CreateStarted || m_JoinStarted || m_Lobby.IsValid() || m_QueuedInvite.IsValid() || m_QueuedEnteredLobby.IsValid() )
				return;
			m_PresenceCall = mm->CreateLobby( k_ELobbyTypeInvisible, 4 );
			if ( m_PresenceCall != k_uAPICallInvalid )
				m_PresenceCreated.Set( m_PresenceCall, this, &TerrorFramework::PresenceCreated );
			return;
		}
		const uint32 serverTime = utils->GetServerRealTime();
		if ( !serverTime )
			return;
		const bool published = mm->SetLobbyData( m_PresenceLobby, "system/access", kTerrorPresenceAccess ) &&
		    mm->SetLobbyData( m_PresenceLobby, "presence/version", kTerrorPresenceVersion ) &&
		    mm->SetLobbyData( m_PresenceLobby, "presence/steamid", CFmtStr( "%llu", local.ConvertToUint64() ) ) &&
		    mm->SetLobbyData( m_PresenceLobby, "presence/seen", CFmtStr( "%u", serverTime ) ) &&
		    mm->SetLobbyData( m_PresenceLobby, "game/dir", s_Host->GetModDirectory() );
		s_LocalPresenceXuid = published ? local.ConvertToUint64() : 0;
	}

	void CheckCreateResult()
	{
		ISteamUtils *utils = Steam() ? Steam()->SteamUtils() : NULL;
		if ( m_CreateCall == k_uAPICallInvalid || !utils )
			return;
		bool failed = false;
		if ( !utils->IsAPICallCompleted( m_CreateCall, &failed ) )
			return;
		LobbyCreated_t result = {};
		const bool received = utils->GetAPICallResult( m_CreateCall, &result, sizeof( result ),
		                                               LobbyCreated_t::k_iCallback, &failed );
		// Consume once, whether the engine dispatched the callback or VGUI
		// observed its completion first. Never issue a second CreateLobby call.
		m_Create.Cancel();
		m_CreateCall = k_uAPICallInvalid;
		Created( received ? &result : NULL, failed || !received );
	}

	void Created( LobbyCreated_t *result, bool failed )
	{
		m_CreateCall = k_uAPICallInvalid;
		if ( failed || !result || result->m_eResult != k_EResultOK )
		{
			Warning( "[Matchmaking] Steam lobby creation failed (transport=%d, result=%d).\n", failed,
			         result ? (int)result->m_eResult : -1 );
			CloseSession();
			Error( "create" );
			return;
		}
		Msg( "[Matchmaking] Steam lobby created: %llu.\n", result->m_ulSteamIDLobby );
		m_Lobby = CSteamID( result->m_ulSteamIDLobby );
		if ( m_Session )
		{
			m_Session->GetSessionSettings()->SetUint64( "system/lobby", m_Lobby.ConvertToUint64() );
				m_Session->GetSessionSystemData()->SetUint64( "xuidHost", s_Host->GetLocalXUID() );
			UpdateSteamLobby( m_Session->GetSessionSettings() );
			Refresh();
			m_CreateStarted = 0;
			if ( !m_Ready && s_Host )
			{
				m_Ready = true;
				s_Host->LobbyReady( m_Session->GetSessionSettings() );
			}
		}
	}

	void Searched( LobbyMatchList_t *result, bool failed )
	{
		if ( !m_SearchStarted || !m_SearchSettings )
			return; // A cancelled or superseded request cannot create a lobby.
		s_bSessionSearchActive = false;
		m_SearchCall = k_uAPICallInvalid;
		m_SearchStarted = 0;
		KeyValues *request = m_SearchSettings;
		m_SearchSettings = NULL;
		KeyValues::AutoDelete cleanup( request );
		if ( !MM() || !s_Host )
		{
			Error( "searchfailed" );
			return;
		}
		const bool listSucceeded = !failed && result;
		const uint32 resultCount = listSucceeded ? result->m_nLobbiesMatching : 0;
		Msg( "[Matchmaking] Quick/custom search returned %u Steam lobbies (success=%d).\n", resultCount, listSucceeded );
		CSteamID bestLobby;
		KeyValues *best = NULL;
		KeyValues::AutoDelete bestCleanup( (KeyValues *)NULL );
		CUtlVector<CSteamID> candidates;
		CollectTerrorLobbyCandidates( MM(), resultCount, candidates );
		Msg( "[Matchmaking] Quick/custom search including friend presence: %d candidates.\n", candidates.Count() );
		bool pendingMetadata = false;
		FOR_EACH_VEC( candidates, i )
		{
			CSteamID lobby = candidates[i];
			if ( !*MM()->GetLobbyData( lobby, "game/dir" ) ||
			     !*MM()->GetLobbyData( lobby, "game/state" ) ||
				     !*MM()->GetLobbyData( lobby, "system/access" ) ||
				     !*MM()->GetLobbyData( lobby, "lobby/host" ) )
			{
				MM()->RequestLobbyData( lobby );
				pendingMetadata = true;
				continue;
			}
			// AppID 480 is shared with unrelated applications. Revalidate the
			// metadata even after Steam applies the request-side filters.
			if ( !CompatiblePlayableLobby( MM(), lobby ) ||
			     Q_stricmp( MM()->GetLobbyData( lobby, "system/access" ), "public" ) ||
			     !*MM()->GetLobbyData( lobby, "game/mode" ) || !*MM()->GetLobbyData( lobby, "game/state" ) ||
			     ( SearchValueSpecified( m_SearchState.Get() ) &&
			       Q_stricmp( MM()->GetLobbyData( lobby, "game/state" ), m_SearchState.Get() ) ) ||
			     V_atoui64( MM()->GetLobbyData( lobby, "lobby/host" ) ) == s_Host->GetLocalXUID() ||
			     *MM()->GetLobbyData( lobby, CFmtStr( "kick_%llu", s_Host->GetLocalXUID() ) ) )
				continue;
			// Before joining, Steam may not have the native game-server association
			// cached. The owner's published game/state selects the search pass.
			// Resolve and validate the actual endpoint only after membership.
			const int limit = TerrorLobbySlotCount( MM(), lobby );
			if ( limit <= 0 || limit - TerrorLobbyPlayerCount( MM(), lobby ) < MAX( 1, request->GetInt( "members/numPlayers", 1 ) ) )
				continue;
			TerrorSearchResult candidate( lobby );
			KeyValues *details = candidate.GetGameDetails();
			if ( !candidate.IsJoinable() || !TerrorAdvanced::Matches( details ) ||
			     !TerrorSessionSearchMatches( request, details ) )
				continue;
			if ( ProtectedMatchError( details ) )
				continue;
			if ( PreferTerrorSession( request, details, best ) )
			{
				if ( best )
					best->deleteThis();
				best = details->MakeCopy();
				bestCleanup.Assign( best );
				bestLobby = lobby;
			}
		}
		if ( bestLobby.IsValid() )
		{
			JoinLobby( bestLobby );
			return;
		}
		if ( pendingMetadata && !m_SearchRetried )
		{
			// Give asynchronous friend data a chance to arrive before falling
			// back to a new public room.
			m_SearchRetried = true;
			m_SearchSettings = request->MakeCopy();
			m_SearchStarted = Plat_FloatTime();
			m_SearchRetryAt = m_SearchStarted + 2;
			s_bSessionSearchActive = true;
			Msg( "[Matchmaking] Waiting for discovered lobby metadata before retrying search.\n" );
			return;
		}
		if ( !listSucceeded )
		{
			Error( "searchfailed" );
			return;
		}
		// Swarm's nextpass: a compatible lobby is preferable to creating one.
		const char *action = request->GetString( "options/action" );
		if ( !Q_stricmp( m_SearchState.Get(), "game" ) &&
		     ( !Q_stricmp( action, "search" ) || !Q_stricmp( action, "quickmatch" ) || !Q_stricmp( action, "custommatch" ) ) )
		{
			m_SearchState = "lobby";
			m_SearchRetried = false;
			Msg( "[Matchmaking] No compatible running game; searching public lobbies.\n" );
			BeginSessionSearchPass( request );
			return;
		}
		// Retail quick match creates a new public game when the search is
		// empty. An empty list is not a disconnect or a transport error.
		if ( !Q_stricmp( action, "search" ) || !Q_stricmp( action, "quickmatch" ) )
		{
			if ( !SelectQuickMatchMission( request ) )
			{
				Error( "nomap" );
				return;
			}
			request->SetString( "options/action", "create" );
			request->SetString( "system/access", "public" );
			request->SetString( "game/state", "lobby" );
			if ( !Q_stricmp( request->GetString( "options/server" ), "any" ) )
				request->SetString( "options/server", "listen" );
			Msg( "[Matchmaking] No compatible game found; creating a public lobby.\n" );
			Event( "OnMatchSessionUpdate", "state", "searchcreating" );
			CreateSession( request );
			return;
		}
		Error( "noresults" );
	}

	void Refresh()
	{
		if ( !m_Session || !m_Lobby.IsValid() || !Online() || !IsLocalLobbyMember( m_Lobby ) )
			return;
		const CSteamID lobbyOwner = MM()->GetLobbyOwner( m_Lobby );
		if ( !lobbyOwner.IsValid() || !lobbyOwner.BIndividualAccount() )
		{
			MM()->RequestLobbyData( m_Lobby );
			return;
		}
		KeyValues *settings = m_Session->GetSessionSettings();
		const XUID previousLeader = settings->GetUint64( "system/xuidHost" );
		const XUID leader = lobbyOwner.ConvertToUint64();
		const bool host = lobbyOwner == Steam()->SteamUser()->GetSteamID();
		const bool leaderChanged = previousLeader && previousLeader != leader;
		settings->SetString( "system/type", host ? "host" : "client" );
		settings->SetUint64( "system/xuidHost", leader );
		if ( LobbyMemberWasKicked( MM(), m_Lobby, lobbyOwner, s_Host->GetLocalXUID() ) )
		{
			m_CloseRequested = true;
			return;
		}
		// A newly promoted owner inherits the last published settings before
		// publishing again, rather than replacing them with stale local values.
		if ( !host )
		{
			KeyValues::AutoDelete shared( new KeyValues( "shared" ) );
			bool usedMirror = false;
			if ( ReadJoinedLobbySettings( MM(), m_Lobby, lobbyOwner, shared, usedMirror ) )
				ApplyTerrorSettingsUpdate( settings, shared );
		}
		const MissionInfo_t *mission =
		    MatchExtTerror().FindMissionByName( settings->GetString( "game/campaign" ) );
		if ( !mission )
			mission = MatchExtTerror().FindMissionByFileBasename( settings->GetString( "game/campaign" ) );
		const bool originalSurvivors =
		    GetTerrorSelectedSurvivorSet( settings, mission ? mission->m_nSurvivorSet : 2 ) == 1;
		CUtlVector<XUID> current;
		CUtlVector<CUtlString> avatars;
		// Capture one roster: Steam may change the member count during refresh.
		const int rosterCount = MM()->GetNumLobbyMembers( m_Lobby );
		for ( int i = 0; i < rosterCount; ++i )
		{
			CSteamID id = MM()->GetLobbyMemberByIndex( m_Lobby, i );
			if ( !id.IsValid() || !id.BIndividualAccount() || current.Find( id.ConvertToUint64() ) != current.InvalidIndex() )
				return; // retry on the next refresh rather than publishing a partial roster
			current.AddToTail( id.ConvertToUint64() );
			const char *avatar = ValidAvatar( MM()->GetLobbyMemberData( m_Lobby, id, "avatar" ) );
			if ( !Q_stricmp( avatar, "infected" ) &&
			     !TerrorModeAllowsInfected( settings->GetString( "game/mode" ) ) )
				avatar = "random";
			avatar = GetTerrorAvatarForSurvivorSet( avatar, originalSurvivors ? 1 : 2,
			    false );
			bool taken = false;
			int sameAvatar = 0;
			FOR_EACH_VEC( avatars, k ) if ( !Q_stricmp( avatars[k].Get(), avatar ) )++ sameAvatar;
			taken =
			    Q_stricmp( avatar, "random" ) && sameAvatar >= ( !Q_stricmp( avatar, "infected" ) ? GetTerrorConfiguredSurvivorLimit( settings ) : ( TerrorModeSupportsExtraSurvivors( settings->GetString( "game/mode", "coop" ) ) && GetTerrorConfiguredSurvivorLimit( settings ) > 4 ? 2 : 1 ) );
			avatars.AddToTail( CUtlString( taken ? "random" : avatar ) );
			if ( host )
			{
				CFmtStr key( "avatar_%llu", id.ConvertToUint64() );
				if ( Q_stricmp( MM()->GetLobbyData( m_Lobby, key ), avatars.Tail().Get() ) )
					MM()->SetLobbyData( m_Lobby, key, avatars.Tail().Get() );
			}
		}
		KeyValues *members = settings->FindKey( "members", true );
		members->Clear();
		const int count = current.Count();
		members->SetInt( "numPlayers", count );
		members->SetInt( "numMachines", count );
		if ( host )
		{
			CFmtStr playerCount( "%d", count );
			if ( Q_strcmp( MM()->GetLobbyData( m_Lobby, "members/numPlayers" ), playerCount.Get() ) )
				MM()->SetLobbyData( m_Lobby, "members/numPlayers", playerCount.Get() );
		}
		const int memberLimit = MM()->GetLobbyMemberLimit( m_Lobby );
		members->SetInt( "numSlots", memberLimit > 0 ? memberLimit : MAX( count, GetTerrorConfiguredPlayerLimit( settings ) ) );
		for ( int i = 0; i < count; ++i )
		{
			CSteamID id( current[i] );
			char name[32];
			Q_snprintf( name, sizeof( name ), "machine%d", i );
			KeyValues *machine = members->FindKey( name, true );
			machine->SetUint64( "id", id.ConvertToUint64() );
			machine->SetInt( "numPlayers", 1 );
			KeyValues *player = machine->FindKey( "player0", true );
			player->SetUint64( "xuid", id.ConvertToUint64() );
				ISteamFriends *friends = Steam() ? Steam()->SteamFriends() : NULL;
				const char *persona = friends && id.IsValid() && id.BIndividualAccount()
				                          ? friends->GetFriendPersonaName( id )
				                          : NULL;
				player->SetString( "name", persona && *persona ? persona : "Unknown" );
			const bool localPlayer = id.ConvertToUint64() == s_Host->GetLocalXUID();
			player->SetString( "voice", "enabled" );
			const char *publishedAvatar = MM()->GetLobbyData( m_Lobby, CFmtStr( "avatar_%llu", id.ConvertToUint64() ) );
			player->SetString( "game/avatar", host || localPlayer || !*publishedAvatar
			                   ? avatars[i].Get() : ValidAvatar( publishedAvatar ) );
			if ( localPlayer )
			{
				settings->SetString( "game/avatar", player->GetString( "game/avatar" ) );
				s_Host->ApplyAvatar( player->GetString( "game/avatar" ) );
			}
		}
		UpdateSteamPresence( settings );
		CUtlVector<XUID> previous;
		previous.AddVectorToTail( m_Members );
		m_Members = current;
		FOR_EACH_VEC( previous, i )
		if ( current.Find( previous[i] ) == current.InvalidIndex() )
			PlayerEvent( "OnPlayerRemoved", previous[i], "left" );
		FOR_EACH_VEC( current, i )
		PlayerEvent( "OnPlayerUpdated", current[i],
		             previous.Find( current[i] ) == previous.InvalidIndex() ? "joined" : "updated" );
		if ( leaderChanged )
		{
			m_HostedIP = 0;
			m_HostedPort = 0;
			m_HostedSteamID.Clear();
			if ( host )
				UpdateSteamLobby( settings );
			PlayerEvent( "OnPlayerLeaderChanged", leader, host ? "host" : "client" );
		}
		SessionUpdated( settings );
	}

  public:
	bool m_Connected = false;
	bool m_Initialized = false;
	TerrorFramework()
	    : m_Session( NULL ), m_Registered( false ), m_LastRefresh( 0 ),
	      m_Ready( false ), m_CreateStarted( 0 ), m_CloseRequested( false ), m_ChatSent( -10 ),
	      m_JoinStarted( 0 ), m_CreateCall( k_uAPICallInvalid )
	{
	}
	~TerrorFramework()
	{
		// Shutdown owns lobby/Steam cleanup while the host and event sinks live.
		// Static DLL teardown may run after client.dll has been unloaded.
		delete m_Session;
		m_Session = NULL;
		if ( m_SearchSettings )
			m_SearchSettings->deleteThis();
	}

	void SetHost( ITerrorMatchHost *host )
	{
		if ( host != s_Host )
			m_System.servers.EnableServersUpdate( false );
		s_Host = host;
	}

	bool Connect( CreateInterfaceFn factory )
	{
		// GameUI may provide the engine factory after the initial app-system
		// connection. Keep the native server-query interface if available.
		if ( factory )
		{
			if ( INetSupport *support = static_cast<INetSupport *>( factory( INETSUPPORT_VERSION_STRING, NULL ) ) )
				m_NetSupport = support;
			if ( IVEngineClient *client = static_cast<IVEngineClient *>( factory( VENGINE_CLIENT_INTERFACE_VERSION, NULL ) ) )
				m_EngineClient = client;
			if ( IEngineLobbyVoice *voice = static_cast<IEngineLobbyVoice *>( factory( ENGINE_LOBBY_VOICE_VERSION, NULL ) ) )
				s_LobbyVoiceEngine = voice;
		}
		if ( m_Connected )
			return true;
		ConnectTier1Libraries( &factory, 1 );
		ConnectTier2Libraries( &factory, 1 );
		ConVar_Register();
		m_Extensions.RegisterExtensionInterface( IMATCHEXT_TERROR_INTERFACE, g_pMatchExtTerror );
		m_Connected = g_pFullFileSystem != NULL;
		return m_Connected;
	}

	void Disconnect()
	{
		Shutdown();
		m_NetSupport = NULL;
		m_EngineClient = NULL;
		s_Host = NULL;
		if ( m_Connected )
		{
			ConVar_Unregister();
			DisconnectTier2Libraries();
			DisconnectTier1Libraries();
			m_Connected = false;
		}
	}

	void *QueryInterface( const char *name )
	{
		if ( name && !Q_strcmp( name, IMATCHFRAMEWORK_VERSION_STRING ) )
			return static_cast<IMatchFramework *>( this );
		if ( name && !Q_strcmp( name, TERROR_MATCH_MODULE_VERSION ) )
			return static_cast<ITerrorMatchModule *>( this );
		return QueryTerrorL4DMatchExtension( name );
	}
	// CS:GO initializes app systems before GameUI installs its client-owned host.
	// Validate module dependencies now; host-dependent work starts after SetHost.
	InitReturnVal_t Init()
	{
		if ( !m_Connected || !g_pFullFileSystem )
			return INIT_FAILED;
		m_Initialized = true;
		return INIT_OK;
	}

	void Shutdown()
	{
		if ( !m_Initialized )
			return;
		m_Initialized = false;
		if ( MM() && m_QueuedEnteredLobby.IsValid() && m_QueuedEnteredLobby != m_Lobby )
			MM()->LeaveLobby( m_QueuedEnteredLobby );
		m_QueuedEnteredLobby.Clear();
		m_QueuedInvite.Clear();
		StopPresence();
		m_PresenceCreated.Cancel();
		m_PresenceCall = k_uAPICallInvalid;
		CloseSession();
		m_System.voice.Shutdown();
		m_System.servers.EnableServersUpdate( false );
		m_Enter.Unregister();
		m_Invite.Unregister();
		m_RichInvite.Unregister();
		m_Server.Unregister();
		m_Chat.Unregister();
		m_LobbyData.Unregister();
		m_LobbyMembers.Unregister();
		m_Registered = false;
	}

	void RunFrame()
	{
		if ( !m_Initialized || !s_Host )
			return;
		m_Title.RunFrame();
		// Rejoin only our interrupted, already playable room. Never create a
		// second match or retry after a kick, explicit exit or account switch.
		KeyValues *liveSettings = m_Session ? m_Session->GetSessionSettings() : NULL;
		if ( !liveSettings || !m_Lobby.IsValid() || m_CloseRequested || m_QueuedInvite.IsValid() ||
		     Q_stricmp( liveSettings->GetString( "game/state" ), "game" ) ||
		     Q_stricmp( liveSettings->GetString( "options/server" ), "listen" ) )
			m_InterruptedLobby.Clear();
		else if ( !Online() && !m_InterruptedLobby.IsValid() )
		{
			m_InterruptedLobby = m_Lobby;
			m_InterruptedUser = m_LastOnlineUser;
			m_RecoverUntil = Plat_FloatTime() + 12.0;
		}
		else if ( Online() && m_InterruptedLobby.IsValid() )
		{
			if ( m_InterruptedLobby == m_Lobby && Plat_FloatTime() < m_RecoverUntil &&
			     m_InterruptedUser && m_InterruptedUser == Steam()->SteamUser()->GetSteamID().ConvertToUint64() &&
			     !MM()->GetLobbyOwner( m_Lobby ).IsValid() )
			{
				const SteamAPICall_t recovery = MM()->JoinLobby( m_Lobby );
				Msg( "[Matchmaking] Restoring interrupted lobby membership (queued=%d).\n", recovery != k_uAPICallInvalid );
			}
			m_InterruptedLobby.Clear();
			m_LastRefresh = -1;
		}
		if ( Online() ) m_LastOnlineUser = Steam()->SteamUser()->GetSteamID().ConvertToUint64();
		if ( m_Session && !m_Ready &&
		     !Q_stricmp( m_Session->GetSessionSettings()->GetString( "system/network", "offline" ), "offline" ) )
		{
			L4D2UpdateOfflineSession( m_Session->GetSessionSettings(), m_Ready, &s_Events );
			// A listener may close or start the session while receiving ready.
			return;
		}
		RegisterCallbacks();
		CheckCreateResult();
		// Overlay callbacks may arrive in either order. Consume the queued
		// entry on the game thread, without rejoining a room Steam already joined.
		if ( Online() && m_QueuedInvite.IsValid() )
		{
			const CSteamID invite = m_QueuedInvite;
			m_QueuedInvite.Clear();
			JoinLobby( invite );
		}
			// Do not classify an unexpected LobbyEnter while our own presence or
			// playable-lobby creation is still resolving. The corresponding create
			// callback identifies that room; an explicit invite can proceed sooner.
			if ( Online() && m_QueuedEnteredLobby.IsValid() &&
			     ( m_ExpectedLobby.IsValid() || ( !m_CreateStarted && m_PresenceCall == k_uAPICallInvalid ) ) )
		{
			const CSteamID entered = m_QueuedEnteredLobby;
			m_QueuedEnteredLobby.Clear();
			if ( entered != m_Lobby && entered != m_PresenceLobby )
			{
				if ( m_ExpectedLobby.IsValid() && entered != m_ExpectedLobby )
					MM()->LeaveLobby( entered );
				else if ( !m_CreateStarted )
				{
					if ( m_SearchStarted )
						CloseSession();
					const bool announceJoin = entered != m_ExpectedLobby;
					m_ExpectedLobby = entered;
					m_Join.Cancel();
					m_JoinCall = k_uAPICallInvalid;
					m_WaitingForLobbyData = true;
					m_JoinStarted = Plat_FloatTime();
					m_NextJoinMetadataRequest = 0;
					Msg( "[Matchmaking] Adopting Steam-confirmed lobby entry %llu.\n", entered.ConvertToUint64() );
					if ( announceJoin )
						LobbyProgress( "joining" );
				}
				else
					MM()->LeaveLobby( entered );
			}
		}
		UpdatePresence();
		// Steam callbacks may be delayed while the main menu is active.
		ISteamUtils *utils = Steam() ? Steam()->SteamUtils() : NULL;
		if ( m_SearchRetryAt && Plat_FloatTime() >= m_SearchRetryAt && Online() && m_SearchSettings )
		{
			KeyValues *request = m_SearchSettings;
			KeyValues::AutoDelete cleanup( request );
			m_SearchSettings = NULL;
			m_SearchRetryAt = 0;
			BeginSessionSearchPass( request );
		}
		bool searchFailed = false;
		if ( utils && m_SearchCall != k_uAPICallInvalid && utils->IsAPICallCompleted( m_SearchCall, &searchFailed ) )
		{
			LobbyMatchList_t result = {};
			const bool received = utils->GetAPICallResult( m_SearchCall, &result, sizeof( result ), LobbyMatchList_t::k_iCallback, &searchFailed );
			m_Search.Cancel();
			Searched( received ? &result : NULL, searchFailed || !received );
		}
		bool joinFailed = false;
		if ( utils && m_JoinCall != k_uAPICallInvalid && utils->IsAPICallCompleted( m_JoinCall, &joinFailed ) )
		{
			LobbyEnter_t result = {};
			const bool received = utils->GetAPICallResult( m_JoinCall, &result, sizeof( result ), LobbyEnter_t::k_iCallback, &joinFailed );
			m_Join.Cancel();
			m_JoinCall = k_uAPICallInvalid;
			JoinCompleted( received ? &result : NULL, joinFailed || !received );
		}
		if ( m_ExpectedLobby.IsValid() && Online() )
		{
			// Steam membership is authoritative even if the call result was
			// delivered before the framework's listener saw it.
			if ( !m_WaitingForLobbyData && IsLocalLobbyMember( m_ExpectedLobby ) )
			{
				Msg( "[Matchmaking] Steam membership confirmed for lobby %llu.\n", m_ExpectedLobby.ConvertToUint64() );
				m_Join.Cancel();
				m_JoinCall = k_uAPICallInvalid;
				m_WaitingForLobbyData = true;
				m_JoinStarted = Plat_FloatTime();
				m_NextJoinMetadataRequest = 0;
			}
			if ( m_WaitingForLobbyData )
				FinishJoin();
		}
		m_System.players.Update();
		m_System.servers.RunFrame();
		m_System.voice.RunFrame( m_Session );
		CUtlVector<TerrorSearchManager *> searches;
		searches.AddVectorToTail( s_SearchManagers );
		FOR_EACH_VEC( searches, i )
		if ( s_SearchManagers.Find( searches[i] ) != s_SearchManagers.InvalidIndex() )
			searches[i]->RunFrame();
		if ( m_CloseRequested )
		{
			m_CloseRequested = false;
			CloseSession();
			Error( "kicked" );
			return;
		}

		if ( m_SearchStarted && Plat_FloatTime() - m_SearchStarted > 30 )
		{
			CloseSession();
			Error( "searchfailed" );
			return;
		}
		if ( m_JoinStarted && Plat_FloatTime() - m_JoinStarted > 30 )
		{
			Warning( "[Matchmaking] Joining Steam lobby %llu timed out after 30 seconds (phase=%s, call=%llu).\n",
			         m_ExpectedLobby.ConvertToUint64(), m_WaitingForLobbyData ? "metadata" : "membership", m_JoinCall );
			const char *error = m_WaitingForLobbyData ? "lobbymetadata" : "connect";
			ClearPendingJoin( true );
			Error( Online() ? error : "SteamServersDisconnected", m_Session != NULL );
			return;
		}
		SendPendingJoin();
		if ( m_CreateStarted && Plat_FloatTime() - m_CreateStarted > 30 )
		{
			Warning( "[Matchmaking] Steam lobby creation timed out after 30 seconds.\n" );
			CloseSession();
			Error( "create" );
			return;
		}
		if ( Plat_FloatTime() - m_LastRefresh > 1 )
		{
			m_LastRefresh = Plat_FloatTime();
			Refresh();
				KeyValues *settings = m_Session ? m_Session->GetSessionSettings() : NULL;
				if ( settings && s_Host && m_Lobby.IsValid() && Online() &&
				     settings->GetUint64( "system/xuidHost" ) == s_Host->GetLocalXUID() )
			{
				const bool startingListen = m_ListenLaunchPending ||
				                            ( !Q_stricmp( settings->GetString( "system/lock" ), "loading" ) &&
				                              !Q_stricmp( settings->GetString( "options/server" ), "listen" ) );
				uint32 ip = 0;
				uint16 port = 0;
				CSteamID server;
				const char *map = NULL;
				const bool publishedListen = m_HostedPort || m_HostedSteamID.IsValid();
				const bool changingLevel = !Q_stricmp( settings->GetString( "system/lock" ), "changinglevel" );
				bool loading = false;
				const bool hosted = ( startingListen || publishedListen ) &&
				                    ResolveLocalListenServer( settings, ip, port, server, map, loading );
				if ( !hosted && loading && publishedListen && !*settings->GetString( "system/lock" ) )
				{
					settings->SetString( "system/lock", "changinglevel" );
					UpdateSteamLobby( settings );
					SessionUpdated( settings );
				}
				if ( startingListen && !hosted && Plat_FloatTime() >= m_NextListenDiagnostic )
				{
					m_NextListenDiagnostic = Plat_FloatTime() + 5;
					Msg( "[Matchmaking] Waiting for local listen server (state=%s, lock=%s, type=%s).\n",
					     settings->GetString( "game/state" ), settings->GetString( "system/lock" ), settings->GetString( "options/server" ) );
				}
				if ( hosted )
				{
					const bool endpointChanged = startingListen || ip != m_HostedIP ||
					                             port != m_HostedPort || server != m_HostedSteamID;
					const bool chapterChanged = Q_stricmp( map, settings->GetString( "game/mission" ) ) != 0;
					if ( endpointChanged )
					{
						m_HostedIP = ip;
						m_HostedPort = port;
						m_HostedSteamID = server;
						m_ListenLaunchPending = false;
						MM()->SetLobbyGameServer( m_Lobby, ip, port, server );
						settings->SetString( "server/p2p", server.IsValid() ? CFmtStr( "%llu", server.ConvertToUint64() ).Get() : "" );
						settings->SetString( "game/state", "game" );
						settings->SetString( "system/lock", "" );
						Msg( "[Matchmaking] Listen server published (Steam P2P=%d, UDP=%d).\n", server.IsValid(), ip && port );
					}
					if ( chapterChanged )
					{
						settings->SetString( "game/mission", map );
						NormalizeTerrorLobbyDetails( settings );
						PopulateL4D2NativeSessionMetadata( settings );
						Msg( "[Matchmaking] Lobby %llu is now on %s (chapter %d).\n",
						     m_Lobby.ConvertToUint64(), map, settings->GetInt( "game/chapter" ) );
					}
					if ( changingLevel )
						settings->SetString( "system/lock", "" );
					ConVarRef difficulty( "z_difficulty", true );
					const bool difficultyChanged = difficulty.IsValid() &&
						Q_stricmp( difficulty.GetString(), settings->GetString( "game/difficulty" ) );
					if ( difficultyChanged )
					{
						char name[32];
						Q_strncpy( name, difficulty.GetString(), sizeof( name ) );
						Q_strlower( name );
						settings->SetString( "game/difficulty", name );
					}

					if ( endpointChanged || chapterChanged || changingLevel || difficultyChanged )
					{
						UpdateSteamLobby( settings );
						SessionUpdated( settings );
					}
				}
			}
			else if ( !m_CloseRequested && m_Lobby.IsValid() && Online() )
			{
				INetSupport::ClientInfo_t client = {};
				if ( m_NetSupport )
					m_NetSupport->GetClientInfo( &client );
				if ( !client.m_bSteamP2PRetryExhausted )
					m_bConnectRetryHandled = false;

				if ( client.m_bSteamP2PRetryExhausted && !m_bConnectRetryDispatch &&
				     client.m_nSignonState == SIGNONSTATE_NONE && m_ConnectLobby == m_Lobby )
				{
					if ( !m_bConnectRetryHandled )
					{
						m_bConnectRetryHandled = true;
						Warning( "[Matchmaking] Steam connection timed out for lobby %llu. Keeping the lobby open.\n",
						         m_Lobby.ConvertToUint64() );
						s_Host->LobbyReady( settings );
						Error( "timeout", true );
					}
					return;
				}

				if ( m_bConnectRetryDispatch )
				{
					if ( client.m_nSignonState != SIGNONSTATE_NONE )
						return;
					if ( !Q_stricmp( settings->GetString( "game/state" ), "lobby" ) &&
					     !*settings->GetString( "system/lock" ) )
					{
						m_bConnectRetryDispatch = false;
						s_Host->LobbyReady( settings );
						return;
					}
				}
				if ( !ConnectToLobbyServer() )
					WaitForLobbyServer();
			}
		}
	}

	IMatchExtensions *GetMatchExtensions()
	{
		return &m_Extensions;
	}

	IMatchEventsSubscription *GetEventsSubscription()
	{
		return &s_Events;
	}

	IMatchTitle *GetMatchTitle()
	{
		return &m_Title;
	}

	IMatchSession *GetMatchSession()
	{
		return m_Session;
	}

	IMatchNetworkMsgController *GetMatchNetworkMsgController() override
	{
		return this;
	}

	MM_QOS_t GetQOS() override { return {}; }

	KeyValues *GetActiveServerGameDetails( KeyValues *request ) override
	{
		INetSupport::ServerInfo_t server{};
		if ( m_NetSupport )
			m_NetSupport->GetServerInfo( &server );
		const bool hosting = server.m_bActive && !server.m_bInMainMenuBkgnd;
		const bool connected = m_EngineClient && m_EngineClient->IsInGame() &&
		                       !m_EngineClient->IsLevelMainMenuBackground();
		const char *map = hosting ? server.m_szMapName : connected ? m_EngineClient->GetLevelNameShort() : NULL;
		if ( !map || !*map )
			return NULL;

		KeyValues *details = m_Session && !server.m_bDedicated
		    ? m_Session->GetSessionSettings()->MakeCopy()
		    : new KeyValues( "GameDetailsServer" );
		details->SetName( hosting ? "GameDetailsServer" : "GameDetailsClient" );
		if ( !*details->GetString( "system/network" ) )
		{
			const ConVarRef lan( "sv_lan", true );
			details->SetString( "system/network", lan.IsValid() && lan.GetBool() ? "LAN" : "LIVE" );
		}
		if ( !*details->GetString( "system/access" ) )
			details->SetString( "system/access", server.m_bGroupExclusive ? "friends" : "public" );
		details->SetString( "game/state", "game" );
		details->SetString( "game/map", map );
		details->SetString( "game/mission", map );

		const ConVarRef mode( "mp_gamemode", true );
		if ( mode.IsValid() && *mode.GetString() )
			details->SetString( "game/mode", mode.GetString() );
		else if ( !*details->GetString( "game/mode" ) )
			details->SetString( "game/mode", "coop" );
		const ConVarRef difficulty( "z_difficulty", true );
		if ( difficulty.IsValid() )
			details->SetString( "game/difficulty", difficulty.GetString() );

		KeyValues *mission = NULL;
		if ( KeyValues *chapter = MatchExtTerror().GetMapInfoByBspName( details, map, &mission ) )
		{
			details->SetString( "game/campaign", mission->GetString( "name" ) );
			details->SetInt( "game/chapter", chapter->GetInt( "chapter", 1 ) );
			details->SetInt( "game/missioninfo/version", mission->GetInt( "version", 1 ) );
			details->SetBool( "game/missioninfo/builtin", mission->GetBool( "builtin" ) );
		}
		else
		{
			details->SetString( "game/campaign", "" );
			details->SetInt( "game/chapter", 0 );
		}

		if ( hosting )
		{
			details->SetString( "server/name", server.m_szServerName ? server.m_szServerName : "" );
			details->SetString( "server/server", server.m_bDedicated ? "dedicated" : "listen" );
			details->SetString( "server/adronline", server.m_netAdrOnline.ToString() );
			details->SetString( "server/adrlocal", server.m_netAdr.ToString() );
			details->SetInt( "members/numSlots", server.m_numMaxHumanPlayers );
			details->SetInt( "members/numPlayers", server.m_numHumanPlayers );
		}
		if ( request && request->GetName() && *request->GetName() && !details->FindKey( request->GetName() ) )
			details->AddSubKey( request->MakeCopy() );
		return details;
	}

	// The Windows port discovers sessions through Steam, without Xbox QoS payloads.
	KeyValues *UnpackGameDetailsFromQOS( const MM_GameDetails_QOS_t * ) override { return NULL; }
	void PackageGameDetailsForQOS( KeyValues *, CUtlBuffer & ) override {}

	KeyValues *UnpackGameDetailsFromSteamLobby( uint64 id ) override
	{
		ISteamMatchmaking *mm = MM();
		const CSteamID lobby( id );
		if ( !CompatiblePlayableLobby( mm, lobby ) )
			return NULL;

		KeyValues *details = new KeyValues( "settings" );
		details->SetString( "system/network", "LIVE" );
		details->SetUint64( "system/lobby", id );
		for ( int i = 0; i < ARRAYSIZE( s_LobbyKeys ); ++i )
			details->SetString( s_LobbyKeys[i], mm->GetLobbyData( lobby, s_LobbyKeys[i] ) );
		details->SetInt( "members/numSlots", mm->GetLobbyMemberLimit( lobby ) );
		details->SetInt( "members/numPlayers", ParseTerrorLobbyCount( mm->GetLobbyData( lobby, "members/numPlayers" ) ) );
		return details;
	}

	KeyValues *PackageGameDetailsForReservation( KeyValues *settings ) override
	{
		if ( !settings )
			return NULL;
		KeyValues *details = new KeyValues( "settings" );
		for ( int i = 0; i < ARRAYSIZE( s_LobbyKeys ); ++i )
		{
			const char *key = s_LobbyKeys[i];
			if ( settings->FindKey( key ) )
				details->SetString( key, settings->GetString( key ) );
		}
		details->SetString( "system/network", settings->GetString( "system/network" ) );
		details->SetInt( "members/numSlots", settings->GetInt( "members/numSlots" ) );
		return details;
	}

	IMatchSystem *GetMatchSystem()
	{
		return &m_System;
	}

	void ApplySettings( KeyValues *settings ) override
	{
		if ( m_Session )
			m_Session->UpdateSessionSettings( settings );
	}

	bool IsOnlineGame() override
	{
		return m_Session &&
		       !Q_stricmp( m_Session->GetSessionSettings()->GetString( "system/network" ), "LIVE" );
	}

	void UpdateTeamProperties( KeyValues *properties ) override
	{
		if ( m_Session )
			m_Session->UpdateTeamProperties( properties );
	}

	void CreateSession( KeyValues *settings )
	{
		if ( !settings )
			return;
		if ( const char *error = ProtectedMatchError( settings ) )
		{
			Error( error, m_Session != NULL );
			return;
		}
		KeyValues::AutoDelete initialSettings( settings->MakeCopy() );
		InitializeTerrorSessionSettings( initialSettings );
		CloseSession();
		m_Session = new TerrorSession( initialSettings );
		KeyValues *normalized = m_Session->GetSessionSettings();
		const char *network = normalized->GetString( "system/network", "offline" );
		// An offline custom session completes on the next RunFrame, just as
		// CMatchSessionOfflineCustom::Update does in the original framework.
		if ( !Q_stricmp( network, "offline" ) )
			return;
		if ( !Q_stricmp( network, "lan" ) )
		{
			Event( "OnMatchSessionUpdate", "state", "created" );
			if ( s_Host && m_Session )
			{
				m_Ready = true;
				s_Host->LobbyReady( m_Session->GetSessionSettings() );
			}
			return;
		}
		if ( !Online() )
		{
			CloseSession();
			Error( "create" );
			return;
		}
		RegisterCallbacks();
		m_CreateStarted = Plat_FloatTime();
		if ( !*normalized->GetString( "system/access" ) )
			normalized->SetString( "system/access", "public" );
		// Advertise the lobby only after its mode, map, access and version are set.
		SteamAPICall_t call = MM()->CreateLobby( k_ELobbyTypePrivate, normalized->GetInt( "members/numSlots", 4 ) );
		if ( call == k_uAPICallInvalid )
		{
			CloseSession();
			Error( "create" );
			return;
		}
		Msg( "[Matchmaking] Creating Steam lobby (call=%llu, network=%s).\n", call, network );
		m_CreateCall = call;
		m_Create.Set( call, this, &TerrorFramework::Created );
		LobbyProgress( "creating" );
	}

	void BeginSessionSearchPass( KeyValues *settings )
	{
		if ( s_pActiveBrowserSearch )
			s_pActiveBrowserSearch->CancelLobbySearch();
		s_bSessionSearchActive = true;
		CUtlVector<CSteamID> friendCandidates;
		CollectTerrorLobbyCandidates( MM(), 0, friendCandidates );
		ApplyPlayableLobbyFilters( MM(), settings->GetInt( "members/numPlayers", 1 ) );
		SteamAPICall_t call = MM()->RequestLobbyList();
		if ( call == k_uAPICallInvalid )
		{
			s_bSessionSearchActive = false;
			m_SearchStarted = 0;
			Error( "searchfailed" );
			return;
		}
		m_SearchSettings = settings->MakeCopy();
		m_SearchStarted = Plat_FloatTime();
		m_SearchCall = call;
		m_Search.Set( call, this, &TerrorFramework::Searched );
	}

	void MatchSession( KeyValues *settings )
	{
		if ( !settings )
			return;
		ConVarRef protectedFilter( "ui_public_lobby_filter_advanced_anticheatz", true );
		if ( protectedFilter.IsValid() && protectedFilter.GetInt() == 1 && s_Host )
		{
			if ( const char *error = s_Host->GetProtectedMatchError() )
			{
				Error( error, m_Session != NULL );
				return;
			}
		}
		KeyValues *request = settings->MakeCopy();
		KeyValues::AutoDelete cleanup( request );
		CloseSession();
		if ( !Online() )
		{
			Error( "SteamServersDisconnected" );
			return;
		}
		settings = request;
		RegisterCallbacks();
		m_SearchState = settings->GetString( "game/state", "game" );
		BeginSessionSearchPass( settings );
	}

	void JoinLobby( CSteamID lobby )
	{
		if ( !lobby.IsLobby() || !lobby.IsValid() )
		{
			Error( "connect", m_Session != NULL );
			return;
		}
		if ( lobby == m_Lobby )
		{
			if ( IsLocalLobbyMember( lobby ) )
			{
				INetSupport::ClientInfo_t client = {};
				if ( !m_NetSupport || !m_Session ||
				     m_Session->GetSessionSettings()->GetUint64( "system/xuidHost" ) == s_Host->GetLocalXUID() )
					return;
				m_NetSupport->GetClientInfo( &client );
				if ( !m_bConnectRetryDispatch && client.m_nSignonState == SIGNONSTATE_NONE &&
				     ( !Q_stricmp( m_Session->GetSessionSettings()->GetString( "game/state" ), "game" ) ||
				       client.m_bSteamP2PRetryExhausted ) )
				{
					m_bConnectRetryHandled = true;
					m_bConnectRetryDispatch = true;
					m_EndpointWaitStarted = m_NextEndpointLog = 0;
					m_LastRefresh = -1;
					MM()->RequestLobbyData( lobby );
					LobbyProgress( "joining" );
				}
				return;
			}
			CloseSession();
		}
		if ( lobby == m_ExpectedLobby )
			return;

		if ( m_CreateStarted || m_SearchStarted )
			CloseSession();
		ClearPendingJoin( true );
		if ( m_AbandonedLobby == lobby )
			m_AbandonedLobby.Clear();
		m_ExpectedLobby = lobby;
		m_JoinStarted = Plat_FloatTime();
		LobbyProgress( "joining" );
		if ( IsLocalLobbyMember( lobby ) || lobby == m_QueuedEnteredLobby )
		{
			m_WaitingForLobbyData = true;
			m_NextJoinMetadataRequest = 0;
		}
		else
			SendPendingJoin();
	}

	void RequestClose()
	{
		m_CloseRequested = true;
	}

	void MarkListenLaunch()
	{
		m_ListenLaunchPending = true;
		m_NextListenDiagnostic = 0;
	}

	bool CanSendChat()
	{
		double now = Plat_FloatTime();
		if ( now - m_ChatSent < 0.5 )
			return false;
		m_ChatSent = now;
		return true;
	}

	void AcceptInvite( int ) {}
	void CloseSession()
	{
		s_bSessionSearchActive = false;
		m_SearchStarted = 0;
		m_SearchCall = k_uAPICallInvalid;
		m_SearchRetryAt = 0;
		m_SearchRetried = false;
		m_SearchState = "";
		if ( m_SearchSettings )
		{
			m_SearchSettings->deleteThis();
			m_SearchSettings = NULL;
		}
		m_System.voice.Reset();
		ClearPendingJoin( true );
			m_EndpointWaitStarted = m_NextEndpointLog = 0;
		m_CloseRequested = false;
		m_Ready = false;
		m_CreateStarted = 0;
		m_HostedIP = m_ConnectIP = 0;
		m_HostedPort = m_ConnectPort = 0;
		m_HostedSteamID.Clear();
		m_ListenLaunchPending = false;
		m_NextListenDiagnostic = 0;
		m_ConnectSteamID.Clear();
			m_ConnectLobby.Clear();
		m_bConnectRetryHandled = true;
		m_bConnectRetryDispatch = false;
		m_CreateCall = k_uAPICallInvalid;
		m_Create.Cancel();
		m_Search.Cancel();
		if ( MM() && m_Lobby.IsValid() )
			MM()->LeaveLobby( m_Lobby );
		m_Lobby = CSteamID();
		m_Members.Purge();
		if ( Steam() && Steam()->SteamFriends() )
		{
			Steam()->SteamFriends()->SetRichPresence( "connect", NULL );
			Steam()->SteamFriends()->SetRichPresence( "lobby", NULL );
			Steam()->SteamFriends()->SetRichPresence( kTerrorGamePresence, NULL );
			Steam()->SteamFriends()->SetRichPresence( TERROR_STEAM_LOBBY_MARKER, NULL );
			Steam()->SteamFriends()->SetRichPresence( TERROR_STEAM_LOBBY_VERSION_KEY, NULL );
			Steam()->SteamFriends()->SetRichPresence( "gamemode", NULL );
			Steam()->SteamFriends()->SetRichPresence( "map", NULL );
			Steam()->SteamFriends()->SetRichPresence( "steam_player_group", NULL );
			Steam()->SteamFriends()->SetRichPresence( "steam_player_group_size", NULL );
		}
		TerrorSession *closed = m_Session;
		m_Session = NULL;
		Event( "OnMatchSessionUpdate", "state", "closed" );
		delete closed;
	}
};
void TerrorFramework::ClearPendingJoin( bool leaveLobby )
{
	m_Join.Cancel();
	m_JoinCall = k_uAPICallInvalid;
	if ( leaveLobby && m_ExpectedLobby.IsValid() )
	{
		m_AbandonedLobby = m_ExpectedLobby;
		m_AbandonedLobbyUntil = Plat_FloatTime() + 60;
	}
	if ( leaveLobby && m_ExpectedLobby.IsValid() && MM() &&
	     ( m_WaitingForLobbyData || IsLocalLobbyMember( m_ExpectedLobby ) ) )
		MM()->LeaveLobby( m_ExpectedLobby );
	m_ExpectedLobby = CSteamID();
	m_JoinStarted = 0;
	m_WaitingForLobbyData = false;
	m_NextJoinMetadataRequest = 0;
}

bool TerrorFramework::IsLocalLobbyMember( CSteamID lobby )
{
	if ( !lobby.IsValid() || !Online() )
		return false;
	const CSteamID local = Steam()->SteamUser()->GetSteamID();
	if ( lobby == m_Lobby && !MM()->GetLobbyOwner( lobby ).IsValid() ) return false;
	const int count = MM()->GetNumLobbyMembers( lobby );
	for ( int i = 0; i < count; ++i )
		if ( MM()->GetLobbyMemberByIndex( lobby, i ) == local )
			return true;
	return false;
}

void TerrorFramework::SendPendingJoin()
{
	if ( !m_ExpectedLobby.IsValid() || m_WaitingForLobbyData || m_JoinCall != k_uAPICallInvalid || m_Join.IsActive() || !Online() )
		return;
	RegisterCallbacks();
	SteamAPICall_t call = MM()->JoinLobby( m_ExpectedLobby );
	if ( call == k_uAPICallInvalid )
	{
		ClearPendingJoin( false );
		Error( "connect", m_Session != NULL );
		return;
	}
	m_JoinCall = call;
	m_Join.Set( call, this, &TerrorFramework::JoinCompleted );
	Msg( "[Matchmaking] Joining Steam lobby %llu (call=%llu).\n", m_ExpectedLobby.ConvertToUint64(), call );
}

void TerrorFramework::JoinCompleted( LobbyEnter_t *result, bool failed )
{
	if ( !m_ExpectedLobby.IsValid() || ( result && result->m_ulSteamIDLobby != m_ExpectedLobby.ConvertToUint64() ) )
		return;
	m_JoinCall = k_uAPICallInvalid;
	if ( m_WaitingForLobbyData )
		return;
	Msg( "[Matchmaking] Steam join result: lobby=%llu, response=%u, ioFailure=%d.\n",
	     m_ExpectedLobby.ConvertToUint64(), result ? result->m_EChatRoomEnterResponse : 0, failed );
	if ( !failed && result && result->m_EChatRoomEnterResponse == k_EChatRoomEnterResponseSuccess )
	{
		OnEnter( result );
		return;
	}
	if ( IsLocalLobbyMember( m_ExpectedLobby ) )
	{
		m_WaitingForLobbyData = true;
		m_JoinStarted = Plat_FloatTime();
		m_NextJoinMetadataRequest = 0;
		return;
	}

	const char *error = "connect";
	if ( !failed && result )
		switch ( result->m_EChatRoomEnterResponse )

		{
		case k_EChatRoomEnterResponseFull:
			error = "full";
			break;
		case k_EChatRoomEnterResponseDoesntExist:
			error = "n/a";
			break;
		case k_EChatRoomEnterResponseBanned:
			error = "kicked";
			break;
		}
	ClearPendingJoin( true );
	Error( error, m_Session != NULL );
}

void TerrorFramework::OnEnter( LobbyEnter_t *result )
{
	if ( !s_Host || !Online() || result->m_EChatRoomEnterResponse != k_EChatRoomEnterResponseSuccess )
		return;

	CSteamID lobby( result->m_ulSteamIDLobby );
	if ( !lobby.IsValid() || lobby == m_Lobby || lobby == m_PresenceLobby )
		return;
	if ( lobby != m_ExpectedLobby )
	{
		if ( lobby == m_AbandonedLobby && Plat_FloatTime() < m_AbandonedLobbyUntil && lobby != m_QueuedInvite )
		{
			MM()->LeaveLobby( lobby );
			return;
		}
			// CreateLobby/PresenceCreated own their LobbyEnter callbacks. If an
			// invite races either operation, its GameLobbyJoinRequested_t callback
			// will call JoinLobby, which detects that Steam membership already exists.
			if ( lobby != m_QueuedInvite && ( m_CreateStarted || m_PresenceCall != k_uAPICallInvalid ) )
				return;
			// Do not call GetLobbyOwner here: LobbyEnter_t can arrive before
			// LobbyDataUpdate_t, and Steam requires cached metadata for that query.
			// Queue the entry and let the create/invite callbacks identify it.
		if ( m_QueuedEnteredLobby.IsValid() && m_QueuedEnteredLobby != lobby )
			MM()->LeaveLobby( m_QueuedEnteredLobby );
		m_QueuedEnteredLobby = lobby;
		return;
	}

	if ( m_WaitingForLobbyData )
		return;
	m_WaitingForLobbyData = true;
	m_Join.Cancel();
	m_JoinCall = k_uAPICallInvalid;
	m_JoinStarted = Plat_FloatTime();
	m_NextJoinMetadataRequest = 0;
	Msg( "[Matchmaking] Entered Steam lobby %llu; retrieving session metadata.\n", lobby.ConvertToUint64() );
}

void TerrorFramework::FinishJoin()
{
	if ( !m_ExpectedLobby.IsValid() || !m_WaitingForLobbyData || !Online() )
		return;
	const CUtlString dir( MM()->GetLobbyData( m_ExpectedLobby, "game/dir" ) );
	const CUtlString version( MM()->GetLobbyData( m_ExpectedLobby, TERROR_STEAM_LOBBY_VERSION_KEY ) );
	if ( ( !dir.IsEmpty() && Q_stricmp( dir.Get(), s_Host->GetModDirectory() ) ) ||
	     ( !version.IsEmpty() && Q_strcmp( version.Get(), TERROR_STEAM_LOBBY_VERSION ) ) ||
	     !Q_stricmp( MM()->GetLobbyData( m_ExpectedLobby, "system/access" ), kTerrorPresenceAccess ) )
	{
		Warning( "[Matchmaking] Rejected incompatible Steam lobby %llu (dir=%s, schema=%s).\n",
		         m_ExpectedLobby.ConvertToUint64(), dir.Get(), version.Get() );
		ClearPendingJoin( true );
		Error( "connect", m_Session != NULL );
		return;
	}
	const bool member = IsLocalLobbyMember( m_ExpectedLobby );
	const CSteamID joinedHost = member ? MM()->GetLobbyOwner( m_ExpectedLobby ) : CSteamID();
	if ( joinedHost.IsValid() && LobbyMemberWasKicked( MM(), m_ExpectedLobby, joinedHost, s_Host->GetLocalXUID() ) )
	{
		ClearPendingJoin( true );
		Error( "kicked", m_Session != NULL );
		return;
	}

	KeyValues::AutoDelete shared( new KeyValues( "settings" ) );
	bool usedMirror = false;
	if ( !joinedHost.IsValid() || !joinedHost.BIndividualAccount() ||
	     !ReadJoinedLobbySettings( MM(), m_ExpectedLobby, joinedHost, shared, usedMirror ) )
	{
		const double now = Plat_FloatTime();
		if ( now >= m_NextJoinMetadataRequest )
		{
			m_NextJoinMetadataRequest = now + 2.0;
			const bool requested = !member && MM()->RequestLobbyData( m_ExpectedLobby );
			Msg( "[Matchmaking] Waiting for lobby %llu settings (member=%d, owner=%llu, cachedKeys=%d, requested=%d).\n",
			     m_ExpectedLobby.ConvertToUint64(), member, joinedHost.ConvertToUint64(),
			     MM()->GetLobbyDataCount( m_ExpectedLobby ), requested );
		}
		return;
	}

	if ( shared->GetBool( "game/advanced/anticheatz" ) )
	{
		if ( const char *error = s_Host->GetProtectedMatchError() )
		{
			ClearPendingJoin( true );
			Error( error, m_Session != NULL );
			return;
		}
	}

	// Keep the current session until Steam confirms the requested lobby and
	// its mod. Closing it here must leave only the previous room.
	const CSteamID joinedLobby = m_ExpectedLobby;
	Msg( "[Matchmaking] Steam lobby %llu settings accepted through %s.\n", joinedLobby.ConvertToUint64(),
	     usedMirror ? "owner member data" : "lobby data" );
	ClearPendingJoin( false );
	CloseSession();
	m_Lobby = joinedLobby;
	shared->SetString( "system/network", "LIVE" );
	shared->SetUint64( "system/lobby", m_Lobby.ConvertToUint64() );
	shared->SetUint64( "system/xuidHost", joinedHost.ConvertToUint64() );
	m_Session = new TerrorSession( shared );
	KeyValues *settings = m_Session->GetSessionSettings();
	settings->SetString( "game/state", shared->GetString( "game/state" ) );
	Refresh();
	if ( m_CloseRequested )
		return;

	UpdateSteamLobby( settings );
	if ( !ConnectToLobbyServer() )
	{
		m_Ready = true;
		s_Host->LobbyReady( settings );
		WaitForLobbyServer();
	}
}

bool TerrorFramework::WaitForLobbyServer()
{
	if ( !m_Session || !m_Lobby.IsValid() || !Online() )
		return false;
	KeyValues *settings = m_Session->GetSessionSettings();
	if ( Q_stricmp( settings->GetString( "game/state" ), "game" ) ||
	     !Q_stricmp( settings->GetString( "system/lock" ), "changinglevel" ) )
	{
		m_EndpointWaitStarted = m_NextEndpointLog = 0;
		return false;
	}
	const double now = Plat_FloatTime();
	if ( !m_EndpointWaitStarted )
		m_EndpointWaitStarted = now;
	if ( now >= m_NextEndpointLog )
	{
		Msg( "[Matchmaking] Lobby %llu joined; waiting for the Steam game-server association.\n", m_Lobby.ConvertToUint64() );
		m_NextEndpointLog = now + 3;
	}
	if ( now - m_EndpointWaitStarted > 30 )
	{
		Warning( "[Matchmaking] Lobby %llu has no usable game-server endpoint after 30 seconds.\n", m_Lobby.ConvertToUint64() );
		if ( m_bConnectRetryDispatch )
		{
			m_bConnectRetryDispatch = false;
			m_EndpointWaitStarted = m_NextEndpointLog = 0;
			s_Host->LobbyReady( settings );
			Error( "timeout", true );
		}
		else
		{
			CloseSession();
			Error( "connect" );
		}
	}
	return true;
}

bool TerrorFramework::ResolveLocalListenServer( KeyValues *settings, uint32 &ip, uint16 &port, CSteamID &peer, const char *&map, bool &loading )
{
	if ( !s_Host || !m_NetSupport || !settings || !m_Lobby.IsValid() || !Online() ||
	     Q_stricmp( settings->GetString( "options/server" ), "listen" ) ||
	     settings->GetUint64( "system/xuidHost" ) != s_Host->GetLocalXUID() )
		return false;

	INetSupport::ServerInfo_t server = {};
	INetSupport::ClientInfo_t client = {};
	m_NetSupport->GetServerInfo( &server );
	m_NetSupport->GetClientInfo( &client );
	const char *mission = settings->GetString( "game/mission" );
	const bool localListen = !server.m_bDedicated && !server.m_bInMainMenuBkgnd &&
	                         client.m_pNetChannel && client.m_pNetChannel->IsLoopback();
	loading = localListen && client.m_nSignonState >= SIGNONSTATE_CONNECTED &&
	          client.m_nSignonState != SIGNONSTATE_FULL;
	// Wait until the local listen client has completed signon before advertising.
	const bool ready = localListen && server.m_bActive && server.m_numHumanPlayers > 0 &&
	                   client.m_nSignonState == SIGNONSTATE_FULL &&
	                   server.m_szMapName && *server.m_szMapName &&
	                   ( !m_ListenLaunchPending || ( *mission && !Q_stricmp( server.m_szMapName, mission ) ) );
	if ( !ready )
	{
		if ( Plat_FloatTime() >= m_NextListenDiagnostic )
			Msg( "[Matchmaking] Native listen readiness: active=%d dedicated=%d background=%d humans=%d signon=%d loopback=%d map=%s.\n",
			     server.m_bActive, server.m_bDedicated, server.m_bInMainMenuBkgnd, server.m_numHumanPlayers,
			     client.m_nSignonState, client.m_pNetChannel && client.m_pNetChannel->IsLoopback(),
			     server.m_szMapName ? server.m_szMapName : "" );
		return false;
	}
	map = server.m_szMapName;
	ip = server.m_netAdrOnline.GetIPHostByteOrder();
	ConVarRef publicAddress( "net_public_adr", true );
	port = publicAddress.IsValid() && *publicAddress.GetString() ? server.m_netAdrOnline.GetPort() : server.m_nPort;
	ConVarRef p2p( "net_steam_p2p_available", true );
	if ( p2p.IsValid() && p2p.GetBool() )
		peer = Steam()->SteamUser()->GetSteamID();
	return peer.IsValid() || ( ip && port );
}

bool TerrorFramework::ResolveLobbyServer( KeyValues *settings, uint32 &ip, uint16 &port, CSteamID &server, bool &dedicated )
{
	if ( !settings || !Online() || !IsLocalLobbyMember( m_Lobby ) )
		return false;
	const CSteamID owner( settings->GetUint64( "system/xuidHost" ) );
	if ( !owner.IsValid() || !owner.BIndividualAccount() || owner == Steam()->SteamUser()->GetSteamID() ||
	     owner != MM()->GetLobbyOwner( m_Lobby ) )
		return false;
	const bool running = !Q_stricmp( settings->GetString( "game/state" ), "game" );
	const bool inLobby = !Q_stricmp( settings->GetString( "game/state" ), "lobby" );
	const char *kind = settings->GetString( "options/server" );
	dedicated = !Q_stricmp( kind, "dedicated" ) || !Q_stricmp( kind, "official" ) || !Q_stricmp( kind, "group" );
	if ( ( !running && !inLobby ) || ( !dedicated && Q_stricmp( kind, "listen" ) ) )
		return false;
	// Dedicated reservation may legitimately be assigned while the lobby
	// is still loading. A listen endpoint, however, must be a running game.
	if ( !running && ( !dedicated || Q_stricmp( settings->GetString( "system/lock" ), "loading" ) ) )
		return false;
	const bool associated = MM()->GetLobbyGameServer( m_Lobby, &ip, &port, &server );
	if ( !associated || ( server.BIndividualAccount() && ( dedicated || server != owner ) ) )
	{
		ip = 0;
		port = 0;
		server.Clear();
	}

	if ( dedicated )
		return ip && port;

	// Steam member data can arrive without the separate game-server association.
	// A running listen server is reachable through its verified lobby owner's identity.
	uint64 advertised = 0;
	ConVarRef p2p( "net_steam_p2p_available", true );
	if ( p2p.IsValid() && p2p.GetBool() &&
	     ParseTerrorUnsignedDecimal( settings->GetString( "server/p2p" ), advertised ) &&
	     advertised == owner.ConvertToUint64() )
	{
		server = owner;
		return true;
	}
	server.Clear();
	return ip && port;
}

bool TerrorFramework::ConnectToLobbyServer()
{
	KeyValues *settings = m_Session ? m_Session->GetSessionSettings() : NULL;
	uint32 ip = 0;
	uint16 port = 0;
	CSteamID server;
	bool dedicated = false;
	if ( !ResolveLobbyServer( settings, ip, port, server, dedicated ) )
		return false;

	const bool localP2P = !dedicated && server.IsValid() && server.BIndividualAccount();

	// Dedicated servers publish the reservation separately from the endpoint.
	// Validate the same decimal contract the client bridge requires before
	// recording the endpoint as dispatched; otherwise it silently refuses.
	const char *reservation = settings->GetString( "server/reservation" );
	uint64 cookie = 0;
	if ( ( *reservation && !ParseTerrorUnsignedDecimal( reservation, cookie ) ) ||
	     ( dedicated && !cookie ) )
		return false;

	m_EndpointWaitStarted = m_NextEndpointLog = 0;
	const bool endpointChanged = m_ConnectLobby != m_Lobby || server != m_ConnectSteamID ||
	                             ( !localP2P && ( ip != m_ConnectIP || port != m_ConnectPort ) );
	const bool forceRetry = m_bConnectRetryDispatch;
	if ( endpointChanged || forceRetry )
	{
		if ( !Q_stricmp( settings->GetString( "system/lock" ), "changinglevel" ) )
			return false;
		if ( const char *error = ProtectedMatchError( settings ) )
		{
			CloseSession();
			Error( error );
			return true;
		}
		KeyValues *system = m_Session->GetSessionSystemData();
		system->SetUint64( "xuidReserve", cookie );
		system->SetUint64( "steamConnectPeer", localP2P ? server.ConvertToUint64() : 0ull );
		m_ConnectIP = ip;
		m_ConnectPort = port;
		m_ConnectSteamID = server;
			m_ConnectLobby = m_Lobby;
			m_bConnectRetryDispatch = false;
		Msg( "[Matchmaking] Connecting from lobby %llu (Steam P2P=%d, UDP=%d, dedicated=%d).\n",
		     m_Lobby.ConvertToUint64(), localP2P, ip && port, dedicated );
		s_Host->ConnectToServer( ip, port );
	}
	return true;
}

void TerrorFramework::OnServer( LobbyGameCreated_t *server )
{
	if ( !s_Host || !Online() || !m_Lobby.IsValid() || server->m_ulSteamIDLobby != m_Lobby.ConvertToUint64() )
		return;

	// Process on the next framework tick, after metadata and membership
	// callbacks have been delivered. Avoid duplicate or premature connects.
	m_LastRefresh = -1;
}

void TerrorFramework::OnLobbyData( LobbyDataUpdate_t *event )
{
	if ( !event->m_bSuccess || !Online() )
		return;
	if ( event->m_ulSteamIDLobby == m_Lobby.ConvertToUint64() )
		m_LastRefresh = -1;
}

void TerrorFramework::OnLobbyMembers( LobbyChatUpdate_t *event )
{
	if ( event->m_ulSteamIDLobby == m_Lobby.ConvertToUint64() )
	{
		m_LastRefresh = -1;
		if ( s_Host && event->m_ulSteamIDUserChanged == s_Host->GetLocalXUID() &&
		     ( event->m_rgfChatMemberStateChange & ( k_EChatMemberStateChangeKicked | k_EChatMemberStateChangeBanned ) ) )
			m_CloseRequested = true;
	}
}

void TerrorFramework::OnInvite( GameLobbyJoinRequested_t *invite )
{
	Msg( "[Matchmaking] Steam lobby invitation received: %llu.\n", invite->m_steamIDLobby.ConvertToUint64() );
	if ( invite->m_steamIDLobby.IsValid() && invite->m_steamIDLobby.IsLobby() )
		m_QueuedInvite = invite->m_steamIDLobby;
}

void TerrorFramework::OnRichInvite( GameRichPresenceJoinRequested_t *invite )
{
	CSteamID lobby = LobbyFromConnectString( invite->m_rgchConnect );
	if ( lobby.IsValid() )
		m_QueuedInvite = lobby;
}
// GameUI already owns a ConVar named connect_lobby for the +connect_lobby
// startup parameter. Keep the manual console command distinct so the two
// registrations do not collide while Steam overlay rich-presence continues
// to use the native +connect_lobby <id> connect string.
CON_COMMAND( l4d3_join_lobby, "Join a Steam lobby by ID, or retry the current lobby without an ID." )
{
	if ( args.ArgC() == 1 )
	{
		IMatchSession *session = g_pMatchFramework ? g_pMatchFramework->GetMatchSession() : NULL;
		if ( session )
			JoinTerrorLobby( CSteamID( session->GetSessionSettings()->GetUint64( "system/lobby" ) ) );
		return;
	}
	if ( args.ArgC() != 2 )
		return;
	CSteamID lobby = LobbyFromConnectString( CFmtStr( "+connect_lobby %s", args[1] ) );
	if ( lobby.IsValid() )
		JoinTerrorLobby( lobby );
}

CON_COMMAND( lobby_connect_info, "Show your current Steam lobby ID and the command for an invited friend to join." )
{
	IMatchSession *session = GetTerrorMatchFramework()->GetMatchSession();
	const CSteamID lobby( session ? session->GetSessionID() : 0ull );
	if ( !lobby.IsValid() || !lobby.IsLobby() )
	{
		Msg( "[Matchmaking] No active Steam lobby.\n" );
		return;
	}

	KeyValues *settings = session->GetSessionSettings();
	ISteamUtils *utils = Steam() ? Steam()->SteamUtils() : NULL;
	Msg( "[Matchmaking] AppID %u | lobby %llu | %s | %s\n",
	     utils ? utils->GetAppID() : 0, lobby.ConvertToUint64(),
	     settings->GetString( "system/access" ), settings->GetString( "game/state" ) );
	Msg( "[Matchmaking] Open L4D3, then enter: l4d3_join_lobby %llu\n", lobby.ConvertToUint64() );
}

static void UpdateSteamPresence( KeyValues *settings )
{
	ISteamFriends *friends = Steam() ? Steam()->SteamFriends() : NULL;
	if ( !friends )
		return;

	const char *access = settings->GetString( "system/access" );
	const CSteamID lobby( settings->GetUint64( "system/lobby" ) );
	const int count = settings->GetInt( "members/numPlayers" );
	const int slots = settings->GetInt( "members/numSlots" );
	const bool visible = lobby.IsValid() && lobby.IsLobby() &&
	                     ( !Q_stricmp( access, "public" ) || !Q_stricmp( access, "friends" ) );
	const bool joinable = visible && count < slots && !*settings->GetString( "system/lock" );
	const bool grouped = lobby.IsValid() && lobby.IsLobby() && count > 1;
	friends->SetRichPresence( "steam_player_group", grouped ? CFmtStr( "l4d3_%llu", lobby.ConvertToUint64() ).Get() : NULL );
	friends->SetRichPresence( "steam_player_group_size", grouped ? CFmtStr( "%d", count ).Get() : NULL );
	const CFmtStr connect( "+connect_lobby %llu", settings->GetUint64( "system/lobby" ) );
	friends->SetRichPresence( "connect", joinable ? connect.Get() : NULL );
	friends->SetRichPresence( "lobby", visible ? CFmtStr( "%llu", lobby.ConvertToUint64() ).Get() : NULL );
	friends->SetRichPresence( TERROR_STEAM_LOBBY_MARKER, visible ? "1" : NULL );
	friends->SetRichPresence( TERROR_STEAM_LOBBY_VERSION_KEY, visible ? TERROR_STEAM_LOBBY_VERSION : NULL );
	char snapshot[k_cchMaxRichPresenceValueLength];
	char *out = snapshot;
	char *end = snapshot + sizeof( snapshot ) - 1;
	bool fits = visible && AppendLobbySnapshotValue( out, end, CFmtStr( "%llu", lobby.ConvertToUint64() ) );
	for ( int i = 0; fits && i < ARRAYSIZE( s_GamePresenceFields ); ++i )
		fits = AppendLobbySnapshotValue( out, end, settings->GetString( s_GamePresenceFields[i] ) );
	*out = '\0';
	friends->SetRichPresence( kTerrorGamePresence, fits ? snapshot : NULL );
	friends->SetRichPresence( "gamemode", settings->GetString( "game/mode" ) );
	friends->SetRichPresence( "map", settings->GetString( "game/mission" ) );
}

static void UpdateSteamLobby( KeyValues *settings )
{
	if ( !settings || !Steam() || !Steam()->SteamMatchmaking() || !Steam()->SteamUser() )
		return;
	ISteamMatchmaking *mm = Steam()->SteamMatchmaking();
	CSteamID lobby( settings->GetUint64( "system/lobby" ) );
	if ( !lobby.IsValid() )
		return;
	if ( !Steam()->SteamUser()->BLoggedOn() || !mm->GetLobbyOwner( lobby ).IsValid() ) return;
	mm->SetLobbyMemberData( lobby, "avatar", settings->GetString( "game/avatar", "random" ) );
	const XUID hostXuid = settings->GetUint64( "system/xuidHost" );
	if ( !s_Host || hostXuid != s_Host->GetLocalXUID() )
	{
		UpdateSteamPresence( settings );
		return;
	}
	const bool directoryPublished = mm->SetLobbyData( lobby, "game/dir", s_Host->GetModDirectory() );
	if ( !directoryPublished )
		Warning( "[Matchmaking] Failed to publish Steam lobby game directory.\n" );
	const bool markerPublished = mm->SetLobbyData( lobby, TERROR_STEAM_LOBBY_MARKER, "1" );
	const bool versionPublished = mm->SetLobbyData( lobby, TERROR_STEAM_LOBBY_VERSION_KEY, TERROR_STEAM_LOBBY_VERSION );
	const bool hostPublished = mm->SetLobbyData( lobby, "lobby/host", CFmtStr( "%llu", hostXuid ) );
	if ( !markerPublished || !versionPublished || !hostPublished )
		Warning( "[Matchmaking] Failed to publish Steam lobby identity/version.\n" );
	mm->SetLobbyData( lobby, "game/missioninfo/builtin",
	                  settings->GetString( "game/missioninfo/builtin", "0" ) );
	for ( int i = 0; i < ARRAYSIZE( TerrorAdvanced::options ); ++i )
	{
		char key[128];
		Q_snprintf( key, sizeof( key ), "game/advanced/%s", TerrorAdvanced::options[i].key );
		settings->SetInt( key, clamp( settings->GetInt( key, TerrorAdvanced::options[i].initial ), 0,
		                              TerrorAdvanced::options[i].maximum ) );
	}
	if ( !TerrorModeSupportsExtraSurvivors( settings->GetString( "game/mode", "coop" ) ) &&
	     settings->GetInt( "game/advanced/team_slots", 0 ) > 0 )
		settings->SetInt( "game/advanced/team_slots", GetTerrorConfiguredSurvivorLimit( settings ) );
	const int slots = MAX( GetTerrorConfiguredPlayerLimit( settings ), mm->GetNumLobbyMembers( lobby ) );
	settings->SetInt( "members/numSlots", slots );
	mm->SetLobbyData( lobby, "members/numSlots", CFmtStr( "%d", slots ) );
	mm->SetLobbyData( lobby, "members/numPlayers", CFmtStr( "%d", mm->GetNumLobbyMembers( lobby ) ) );
	if ( mm->GetLobbyMemberLimit( lobby ) != slots )
		mm->SetLobbyMemberLimit( lobby, slots );
	for ( int i = 0; i < ARRAYSIZE( TerrorAdvanced::options ); ++i )
	{
		char key[128];
		Q_snprintf( key, sizeof( key ), "game/advanced/%s", TerrorAdvanced::options[i].key );
		if ( Q_stricmp( mm->GetLobbyData( lobby, key ), settings->GetString( key ) ) )
			mm->SetLobbyData( lobby, key, settings->GetString( key ) );
	}
	for ( int i = 0; i < ARRAYSIZE( s_LobbyKeys ); ++i )
	{
		const char *key = s_LobbyKeys[i];
		if ( Q_stricmp( mm->GetLobbyData( lobby, key ), settings->GetString( key ) ) &&
		     !mm->SetLobbyData( lobby, key, settings->GetString( key ) ) )
		{
			Warning( "[Matchmaking] Failed to publish lobby key %s.\n", key );
		}
	}
	const char *peer = settings->GetString( "server/p2p" );
	if ( Q_strcmp( mm->GetLobbyData( lobby, "server/p2p" ), peer ) )
		mm->SetLobbyData( lobby, "server/p2p", peer );
	PublishLobbyMemberSettings( mm, lobby, settings );
	const char *access = settings->GetString( "system/access", "public" );
	const char *state = settings->GetString( "game/state" );
	const bool published = directoryPublished && markerPublished && versionPublished && hostPublished &&
	                       !Q_stricmp( mm->GetLobbyData( lobby, "system/access" ), access ) &&
	                       !Q_stricmp( mm->GetLobbyData( lobby, "game/state" ), state ) &&
	                       !Q_stricmp( mm->GetLobbyData( lobby, "game/mode" ), settings->GetString( "game/mode" ) );
	const bool joinable = published && !*settings->GetString( "system/lock" );
	const bool typeUpdated = mm->SetLobbyType( lobby, !published || !Q_stricmp( access, "private" ) ? k_ELobbyTypePrivate
	                         : !Q_stricmp( access, "friends" ) ? k_ELobbyTypeFriendsOnly
	                                                           : k_ELobbyTypePublic );
	const bool joinableUpdated = mm->SetLobbyJoinable( lobby, joinable && typeUpdated );
	if ( !typeUpdated || !joinableUpdated )
		Warning( "[Matchmaking] Steam lobby visibility update failed (type=%d, joinable=%d).\n", typeUpdated, joinableUpdated );
	UpdateSteamPresence( settings );
}
static TerrorFramework s_Framework;
// Opt-in runtime probe. Uses the same session and search APIs as GameUI.
// Never inserts synthetic lobbies, members or server endpoints.
CON_COMMAND_F( terror_steam_probe, "Inspect an owned Steam matchmaking integration test.", FCVAR_HIDDEN )
{
	if ( !CommandLine()->FindParm( "-terror_pause_probe" ) || args.ArgC() != 2 )
		return;
	static ISearchManager *search = NULL;
	IMatchSession *session = s_Framework.GetMatchSession();
	ISteamMatchmaking *mm = Steam() ? Steam()->SteamMatchmaking() : NULL;
	const CSteamID lobby( session ? session->GetSessionID() : 0ull );
	if ( !Q_stricmp( args[1], "create" ) && !session )
	{
		KeyValues::AutoDelete settings( new KeyValues( "settings" ) );
		settings->SetString( "system/network", "LIVE" );
		settings->SetString( "system/access", "private" );
		settings->SetString( "game/mode", "coop" );
		settings->SetString( "game/mission", "c1m1_hotel" );
		settings->SetString( "options/server", "listen" );
		s_Framework.CreateSession( settings );
	}
	else if ( !Q_stricmp( args[1], "launch" ) && session )
	{
		KeyValues::AutoDelete command( new KeyValues( "Start" ) );
		session->Command( command );
	}
	else if ( !Q_stricmp( args[1], "public" ) && session && mm && lobby.IsValid() &&
		     session->GetSessionSystemData()->GetUint64( "xuidHost" ) == s_Host->GetLocalXUID() )
	{
		KeyValues::AutoDelete update( new KeyValues( "update" ) );
		update->SetString( "system/access", "public" );
		session->UpdateSessionSettings( update );
	}
	else if ( !Q_stricmp( args[1], "browser" ) )
	{
		if ( search )
			search->Destroy();
		KeyValues::AutoDelete params( new KeyValues( "Search" ) );
		params->SetString( "game/mode", "coop" );
		search = s_Framework.GetMatchSystem()->CreateGameSearchManager( params );
	}
	else if ( !Q_stricmp( args[1], "stop" ) )
	{
		if ( search )
			search->Destroy();
		search = NULL;
	}
	else if ( !Q_stricmp( args[1], "close" ) )
		s_Framework.CloseSession();
	else if ( !Q_stricmp( args[1], "status" ) )
	{
		CSteamID server;
		uint32 ip = 0;
		uint16 port = 0;
		const bool valid = mm && lobby.IsValid();
		const bool endpoint = valid && mm->GetLobbyGameServer( lobby, &ip, &port, &server );
		Msg( "STEAM_PROBE lobby=%llu state=%s access=%s marker=%s schema=%s members=%d endpoint=%d p2p=%d udp=%d browser=%d map=%s chapter=%s lock=%s\n",
		     lobby.ConvertToUint64(), valid ? mm->GetLobbyData( lobby, "game/state" ) : "",
		     valid ? mm->GetLobbyData( lobby, "system/access" ) : "",
		     valid ? mm->GetLobbyData( lobby, TERROR_STEAM_LOBBY_MARKER ) : "",
		     valid ? mm->GetLobbyData( lobby, TERROR_STEAM_LOBBY_VERSION_KEY ) : "",
		     valid ? mm->GetNumLobbyMembers( lobby ) : 0, endpoint,
		     endpoint && server.IsValid() && server.BIndividualAccount(), endpoint && ip && port,
		     search ? search->GetNumResults() : -1,
		     valid ? mm->GetLobbyData( lobby, "game/mission" ) : "",
		     valid ? mm->GetLobbyData( lobby, "game/chapter" ) : "",
		     valid ? mm->GetLobbyData( lobby, "system/lock" ) : "" );
	}
}
static void JoinTerrorLobby( CSteamID lobby )
{
	s_Framework.JoinLobby( lobby );
}

// A bounded chat packet is UTF-8 text only; identity comes from Steam's callback.
struct TerrorChatPacket
{
	char magic[8];
	char text[512];
};
void TerrorFramework::OnChat( LobbyChatMsg_t *message )
{
	if ( !MM() || !s_Host || message->m_ulSteamIDLobby != m_Lobby.ConvertToUint64() )
		return;
	TerrorChatPacket packet;
	CSteamID sender;
	EChatEntryType type;
	int count =
	    MM()->GetLobbyChatEntry( m_Lobby, message->m_iChatID, &sender, &packet, sizeof( packet ), &type );
	if ( count != sizeof( packet ) || type != k_EChatEntryTypeChatMsg ||
	     memcmp( packet.magic, "L4D3CHAT", 8 ) )
		return;
	packet.text[sizeof( packet.text ) - 1] = 0;
	if ( m_Members.Find( sender.ConvertToUint64() ) == m_Members.InvalidIndex() )
		return;
	wchar_t text[256];
	Q_UTF8ToUnicode( packet.text, text, sizeof( text ) );
	ChatEvent( sender.ConvertToUint64(), text );
}

static void DispatchSessionCommand( KeyValues *settings, KeyValues *command )
{
	const char *name = command->GetName();
	CSteamID lobby( settings->GetUint64( "system/lobby" ) );
	ISteamMatchmaking *mm = Steam() ? Steam()->SteamMatchmaking() : NULL;
	const bool host = !lobby.IsValid() || ( s_Host && settings->GetUint64( "system/xuidHost" ) == s_Host->GetLocalXUID() );
	if ( !Q_stricmp( name, "Game::Avatar" ) )
	{
		const char *avatar = ValidAvatar( command->GetString( "avatar" ) );
		if ( !Q_stricmp( avatar, "infected" ) &&
		     !TerrorModeAllowsInfected( settings->GetString( "game/mode" ) ) )
			return;
		settings->SetString( "game/avatar", avatar );
		s_Host->ApplyAvatar( avatar );
		if ( lobby.IsValid() && mm )
			mm->SetLobbyMemberData( lobby, "avatar", avatar );
		else
		{
			s_Host->PopulateSettings( settings );
			PlayerEvent( "OnPlayerUpdated", s_Host->GetLocalXUID(), "updated" );
		}
		SessionUpdated( settings );
		return;
	}
	if ( !Q_stricmp( name, "Game::Chat" ) )
	{
		const wchar_t *text = command->GetWString( "chat" );
		if ( !text || !*text || !s_Framework.CanSendChat() )
			return;
		if ( lobby.IsValid() && mm )
		{
			TerrorChatPacket packet;
			memset( &packet, 0, sizeof( packet ) );
			memcpy( packet.magic, "L4D3CHAT", 8 );
			Q_UnicodeToUTF8( text, packet.text, sizeof( packet.text ) );
			if ( mm->SendLobbyChatMsg( lobby, &packet, sizeof( packet ) ) &&
				g_pMatchFramework && g_pMatchFramework->GetEventsSubscription() )
			{
				// Mirror only the local sender's successfully queued Steam Lobby message.
				KeyValues *nakamaEvent = new KeyValues( "OnNakamaLobbyChatMessage" );
				nakamaEvent->SetUint64( "lobby_id", lobby.ConvertToUint64() );
				nakamaEvent->SetUint64( "steam_id", command->GetUint64( "xuid" ) );
				nakamaEvent->SetString( "name", command->GetString( "name", "" ) );
				nakamaEvent->SetWString( "text", text );
				g_pMatchFramework->GetEventsSubscription()->BroadcastEvent( nakamaEvent );
			}
		}
		else
			ChatEvent( s_Host->GetLocalXUID(), text );
		return;
	}
	if ( !Q_stricmp( name, "Kick" ) )
	{
		XUID target = command->GetUint64( "xuid" );
		if ( !host || !mm || !lobby.IsValid() || target == s_Host->GetLocalXUID() )
			return;
		bool member = false;
		for ( int i = 0; i < mm->GetNumLobbyMembers( lobby ); ++i )
			if ( mm->GetLobbyMemberByIndex( lobby, i ).ConvertToUint64() == target )
				member = true;
		if ( member )
		{
			const CFmtStr key( "kick_%llu", target );
			mm->SetLobbyData( lobby, key, "1" );
			mm->SetLobbyMemberData( lobby, key, "1" );
		}
		return;
	}
	if ( !Q_stricmp( name, "Cancel" ) )
	{
		if ( !host )
			return;
		settings->SetString( "system/lock", "" );
		UpdateSteamLobby( settings );
		SessionUpdated( settings );
		return;
	}
	if ( ( !Q_stricmp( name, "Start" ) || !Q_stricmp( name, "Match" ) ) && host )
	{
		if ( *settings->GetString( "system/lock" ) || Q_stricmp( settings->GetString( "game/state" ), "lobby" ) )
			return;
		if ( const char *error = ProtectedMatchError( settings ) )
		{
			ProtectedMatchDenied( error, true );
			return;
		}
		const bool dedicated = Q_stricmp( settings->GetString( "system/network", "offline" ), "offline" ) &&
		                       Q_stricmp( settings->GetString( "options/server", "listen" ), "listen" );
		settings->SetString( "system/lock", dedicated ? "matchingdedicated" : "loading" );
		if ( mm && lobby.IsValid() )
			mm->SetLobbyData( lobby, "server/reservation", "" );
		UpdateSteamLobby( settings );
		if ( !s_Host->StartGame( settings ) )
		{
			settings->SetString( "system/lock", "" );
			UpdateSteamLobby( settings );
			SessionUpdated( settings );
			KeyValues *event = new KeyValues( "OnMatchSessionUpdate" );
			event->SetString( "state", "error" );
			event->SetBool( "preserve_session", true );
			event->SetString( "error", dedicated ? "connect" : "nomap" );
			s_Events.BroadcastEvent( event );
			event->deleteThis();
			return;
		}
		if ( !dedicated && lobby.IsValid() )
			s_Framework.MarkListenLaunch();
		SessionUpdated( settings );
	}
}

EXPOSE_SINGLE_INTERFACE_GLOBALVAR( TerrorFramework, IMatchFramework, IMATCHFRAMEWORK_VERSION_STRING,
                                   s_Framework );
EXPOSE_SINGLE_INTERFACE_GLOBALVAR( TerrorFramework, ITerrorMatchModule, TERROR_MATCH_MODULE_VERSION,
                                   s_Framework );
bool ConnectTerrorMatchmaking( CreateInterfaceFn factory )
{
	return s_Framework.Connect( factory );
}

IMatchFramework *GetTerrorMatchFramework()
{
	return &s_Framework;
}
// Legacy clients cannot supply the revised virtual interface safely.
void SetTerrorMatchHost( ITerrorMatchHost *host )
{
	if ( !host )
		s_Framework.SetHost( NULL );
	else
		Warning(
		    "Terror matchmaking: incompatible client.dll; install the matching client and matchmaking DLLs.\n" );
}

bool SetTerrorMatchHostV3( ITerrorMatchHost *host, const char *version )
{
	if ( !version || Q_strcmp( version, TERROR_MATCH_MODULE_VERSION ) )
		return false;
	s_Framework.SetHost( host );
	return true;
}
