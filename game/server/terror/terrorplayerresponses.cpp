// TerrorPlayerResponses.cpp
// Terror Player's response rules
// Copyright (c) 2006 Turtle Rock Studios, Inc.
#include "cbase.h"
#include "terrorplayer.h"
#include "ai_responsesystem.h"
#include "terrorfunctorutils.h"
#include "fmtstr.h"
#include "cs_weapon_parse.h"
#include "vocalizer.h"
#include "sceneentity.h"
#include "tier0/vprof.h"
#include "zombiemanager.h"
#include "terrorgamerules.h"
#include "weapons/terrorweapon.h"
#include "team.h"
#include "igameevents.h"
#include "irecipientfilter.h"
#include "tier1/utlvector.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

//--------------------------------------------------------------------------------------------------------
extern ConVar ZombieNoiseLevelVocalize;
extern ConVar scene_clientplayback;
ConVar rr_debugplayer( "rr_debugplayer", "-1", FCVAR_NONE, "Player entindex for which to print speech attempts (0 for all)" );

// Experimental radial dialogue feedback. Presentation data lives in radialmenu.txt.
static ConVar sv_survivor_vocalize_hints( "sv_survivor_vocalize_hints", "0", FCVAR_RELEASE, "Show experimental survivor dialogue icons to nearby teammates." );

namespace
{
	struct VocalizeHint_t
	{
		char concept[64];
		char iconOnscreen[64];
		char iconOffscreen[64];
		char caption[128];
		char color[32];
		char binding[64];
		int timeout;
		int displayLimit;
		int instanceType;
		int pulseOption;
		int alphaOption;
		int shakeOption;
		float range;
		float iconOffset;
		bool noOffscreen;
		bool forceCaption;
		bool suppressRest;
		bool allowNoDrawTarget;
		bool isStatic;
	};

	CUtlVector<VocalizeHint_t> s_VocalizeHints;
	bool s_bVocalizeHintsLoaded = false;

	void LoadSurvivorVocalizeHints( void )
	{
		if ( s_bVocalizeHintsLoaded )
			return;

		s_bVocalizeHintsLoaded = true;
		s_VocalizeHints.Purge();

		KeyValues *pRoot = new KeyValues( "RadialMenu" );
		if ( !pRoot->LoadFromFile( filesystem, "scripts/radialmenu.txt", "GAME" ) )
		{
			Warning( "[SurvivorVocalizeHints] Unable to load scripts/radialmenu.txt\n" );
			pRoot->deleteThis();
			return;
		}

		for ( KeyValues *pMenu = pRoot->GetFirstTrueSubKey(); pMenu; pMenu = pMenu->GetNextTrueSubKey() )
		{
			for ( KeyValues *pOption = pMenu->GetFirstTrueSubKey(); pOption; pOption = pOption->GetNextTrueSubKey() )
			{
				const char *command = pOption->GetString( "command", "" );
				if ( Q_strnicmp( command, "vocalize ", 9 ) != 0 )
					continue;

				KeyValues *pHint = pOption->FindKey( "instructor_hint", false );
				if ( !pHint || !pHint->GetBool( "enabled", true ) )
					continue;

				char concept[64];
			Q_strncpy( concept, command + 9, sizeof( concept ) );
				char *pConceptEnd = strchr( concept, ' ' );
				if ( pConceptEnd )
					*pConceptEnd = '\0';
				if ( !concept[0] )
					continue;

				// Keep the first configured radial definition for a concept.
				bool bAlreadyConfigured = false;
				for ( int i = 0; i < s_VocalizeHints.Count(); ++i )
				{
					if ( !Q_stricmp( concept, s_VocalizeHints[i].concept ) )
					{
						bAlreadyConfigured = true;
						break;
					}
				}
				if ( bAlreadyConfigured )
					continue;

				VocalizeHint_t hint;
				memset( &hint, 0, sizeof( hint ) );
				Q_strncpy( hint.concept, concept, sizeof( hint.concept ) );
				const char *iconOnscreen = pHint->GetString( "icon", "icon_none" );
				Q_strncpy( hint.iconOnscreen, ( iconOnscreen && iconOnscreen[0] ) ? iconOnscreen : "icon_none", sizeof( hint.iconOnscreen ) );
				Q_strncpy( hint.iconOffscreen, pHint->GetString( "offscreen_icon", "icon_none" ), sizeof( hint.iconOffscreen ) );
				Q_strncpy( hint.caption, pHint->GetString( "caption", pOption->GetString( "text", pOption->GetString( "label", "" ) ) ), sizeof( hint.caption ) );
				Q_strncpy( hint.color, pHint->GetString( "color", "180,220,255" ), sizeof( hint.color ) );
				Q_strncpy( hint.binding, pHint->GetString( "binding", "" ), sizeof( hint.binding ) );
				hint.timeout = clamp( pHint->GetInt( "duration", 3 ), 0, 32767 );
				hint.displayLimit = clamp( pHint->GetInt( "display_limit", 0 ), 0, 32767 );
				hint.instanceType = clamp( pHint->GetInt( "instance_type", 2 ), 0, 3 ); // LESSON_INSTANCE_TYPE_TOTAL - 1
				hint.pulseOption = clamp( pHint->GetInt( "pulse", 0 ), 0, 3 );
				hint.alphaOption = clamp( pHint->GetInt( "alpha", 0 ), 0, 3 );
				hint.shakeOption = clamp( pHint->GetInt( "shake", 0 ), 0, 2 );
				hint.range = MAX( 0.0f, pHint->GetFloat( "range", 800.0f ) );
				hint.iconOffset = pHint->GetFloat( "offset", 18.0f );
				hint.noOffscreen = pHint->GetBool( "no_offscreen", true );
				hint.forceCaption = pHint->GetBool( "force_caption", false );
				hint.suppressRest = pHint->GetBool( "suppress_rest", true );
				hint.allowNoDrawTarget = pHint->GetBool( "allow_nodraw_target", false );
				hint.isStatic = pHint->GetBool( "static", false );
				s_VocalizeHints.AddToTail( hint );
			}
		}

		DevMsg( "[SurvivorVocalizeHints] Loaded %d radial hint definitions.\n", s_VocalizeHints.Count() );
		pRoot->deleteThis();
	}

	const VocalizeHint_t *FindSurvivorVocalizeHint( const char *concept )
	{
		LoadSurvivorVocalizeHints();
		for ( int i = 0; i < s_VocalizeHints.Count(); ++i )
		{
			if ( !Q_stricmp( concept, s_VocalizeHints[i].concept ) )
				return &s_VocalizeHints[i];
		}
		return NULL;
	}

	void ShowSurvivorVocalizeHint( CTerrorPlayer *speaker, const char *concept, IRecipientFilter *filter )
	{
		if ( !sv_survivor_vocalize_hints.GetBool() || !speaker->IsOnASurvivorTeam() || !speaker->IsAlive() || !concept )
			return;

		const VocalizeHint_t *hint = FindSurvivorVocalizeHint( concept );
		if ( !hint )
			return;

		// A bounded, stable lesson name per entity slot; the Instructor replaces
		// an earlier opportunity instead of accumulating icons for one speaker.
		char name[64];
		Q_snprintf( name, sizeof( name ), "survivor_vocalize_%d", speaker->entindex() );
		const float range = hint->range;
		for ( int i = 1; i <= gpGlobals->maxClients; ++i )
		{
			CBasePlayer *recipient = UTIL_PlayerByIndex( i );
			if ( !recipient || recipient == speaker || !recipient->IsAlive() || recipient->IsFakeClient() ||
				recipient->GetTeamNumber() != speaker->GetTeamNumber() ||
				( range > 0.0f && ( recipient->WorldSpaceCenter() - speaker->WorldSpaceCenter() ).LengthSqr() > range * range ) )
				continue;

			// Respect restricted speech recipient lists, if one was supplied.
			if ( filter )
			{
				bool included = false;
				for ( int j = 0; j < filter->GetRecipientCount(); ++j )
				{
					if ( filter->GetRecipientIndex( j ) == i )
					{
						included = true;
						break;
					}
				}
				if ( !included )
					continue;
			}

			IGameEvent *event = gameeventmanager->CreateEvent( "instructor_server_hint_create" );
			if ( !event )
				continue;
			event->SetInt( "userid", recipient->GetUserID() );
			event->SetInt( "hint_entindex", speaker->entindex() );
			event->SetString( "hint_name", name );
			event->SetInt( "hint_target", speaker->entindex() );
			event->SetInt( "hint_timeout", hint->timeout );
			event->SetInt( "hint_display_limit", hint->displayLimit );
			event->SetString( "hint_icon_onscreen", hint->iconOnscreen );
			event->SetString( "hint_icon_offscreen", hint->iconOffscreen );
			event->SetString( "hint_caption", hint->caption );
			event->SetString( "hint_color", hint->color );
			event->SetFloat( "hint_icon_offset", hint->iconOffset );
			event->SetFloat( "hint_range", range );

			int flags = 0;
			flags |= ( hint->pulseOption < 1 || hint->pulseOption > 3 ) ? 0 : ( 0x00000001 << ( hint->pulseOption - 1 ) );
			flags |= ( hint->alphaOption < 1 || hint->alphaOption > 3 ) ? 0 : ( 0x00000008 << ( hint->alphaOption - 1 ) );
			flags |= ( hint->shakeOption < 1 || hint->shakeOption > 2 ) ? 0 : ( 0x00000040 << ( hint->shakeOption - 1 ) );
			flags |= hint->isStatic ? 0x00000100 : 0;
			event->SetInt( "hint_flags", flags );
			event->SetString( "hint_binding", hint->binding );
			event->SetBool( "hint_allow_nodraw_target", hint->allowNoDrawTarget );
			event->SetBool( "hint_nooffscreen", hint->noOffscreen );
			event->SetBool( "hint_forcecaption", hint->forceCaption );
			event->SetInt( "hint_instance_type", hint->instanceType );
			event->SetBool( "hint_suppress_rest", hint->suppressRest );
			gameeventmanager->FireEvent( event );
		}
	}
}

CON_COMMAND_F( survivor_vocalize_hints_reload, "Reloads survivor radial dialogue hint definitions from scripts/radialmenu.txt.", FCVAR_RELEASE )
{
	s_bVocalizeHintsLoaded = false;
	s_VocalizeHints.Purge();
	LoadSurvivorVocalizeHints();
}


//--------------------------------------------------------------------------------------------------------
IResponseSystem *s_csPlayerResponseSystem = NULL;
void CTerrorPlayer::PrecacheResponseSystem( void )
{
	s_csPlayerResponseSystem = PrecacheCustomResponseSystem( "scripts/talker/terror_player.txt" );
}


//--------------------------------------------------------------------------------------------------------
IResponseSystem *CTerrorPlayer::GetResponseSystem( void )
{
	return s_csPlayerResponseSystem;
}

//--------------------------------------------------------------------------------------------------------
void CTerrorPlayer::FindResponseSubject( AI_CriteriaSet *set )
{
	int found = set->FindCriterionIndex( "Subject" );
	if ( found != -1 )
		return;	// it was manually added for this response

	fogparams_t fog;
	GetFogParams( &fog );
	extern ConVar SurvivorFogVocalizePercent;
	float maxRange = (fog.enable) ? fog.end * SurvivorFogVocalizePercent.GetFloat() : 8192.0f;

	const float aimTolerance = 0.2f;
	TargetScan< CTerrorPlayer > targetScan( this, TEAM_ANY, aimTolerance, maxRange );
	ForEachTerrorPlayer( targetScan );

	CTerrorPlayer *pointedAt = targetScan.GetTarget();
	if ( pointedAt )
	{
		if ( pointedAt->IsOnASurvivorTeam() )
		{
			set->AppendCriteria( "Subject", SurvivorCharacterName( pointedAt->GetCharacter() ) );

			if ( IsOnASurvivorTeam() )
			{
				// snap our eyes...
				m_vocalizationSubject = pointedAt;
				m_vocalizationSubjectTimer.Start( 3.0f );
			}
		}
		else
		{
			set->AppendCriteria( "Subject", ZombieClassName( pointedAt->GetClass() ) );
		}
	}
	else
	{
		set->AppendCriteria( "Subject", "None" );
	}
}

namespace
{
	// A functor to iterate over the many characters, and determine which zombies are within a given range.
	class ZombiesInRangeFinder
	{
	public:
		ZombiesInRangeFinder( float maxRange );

		bool operator() ( CBaseCombatCharacter * RESTRICT threat )
		{
			// skip things that are not living zombies
			if ( !threat || !threat->IsAlive() || threat->GetTeamNumber() != TEAM_ZOMBIE ) 
				return true;

			ZombieClassType zom = threat->GetClass(); 
			AssertMsg2( zom <= NUM_ZOMBIE_CLASSES , "Character %s had totally invalid zombie type %d; memory corruption ensues\n", threat->GetDebugName(), zom );
			m_bZombieTypeSeen[zom] = true;
			return true;
		}

		inline bool SeenZombie(ZombieClassType zom) { return m_bZombieTypeSeen[zom]; }

		bool m_bZombieTypeSeen[NUM_ZOMBIE_CLASSES + 1];
		float m_maxRange;
	};

	ZombiesInRangeFinder::ZombiesInRangeFinder( float maxRange ) : m_maxRange(maxRange)
	{
		memset( &m_bZombieTypeSeen, 0, sizeof(m_bZombieTypeSeen[0]) * (NUM_ZOMBIE_CLASSES + 1) ); // false it out
	}
}

//--------------------------------------------------------------------------------------------------------
void CTerrorPlayer::ModifyOrAppendCriteria( AI_CriteriaSet& set ) RESTRICT
{
	VPROF("CTerrorPlayer::ModifyOrAppendCriteria"); // not complete coverage
	CFmtStr str;

	set.AppendCriteria( "Team", GetTeam() ? GetTeam()->GetName() : "" );

	switch ( GetTeamNumber() )
	{
	case TEAM_SURVIVOR:
	case TEAM_L4D1_SURVIVOR:
	{
		CFmtStr str2;
		set.AppendCriteria( "Coughing", (!m_coughTimer.IsElapsed()) ? "1" : "0" );
		set.AppendCriteria( "OnFire", (IsOnFire()) ? "1" : "0" );
		set.AppendCriteria( "Incapacitated", (IsIncapacitated() && !IsHangingFromLedge()) ? "1" : "0" );
		set.AppendCriteria( "HangingFromLedge", (IsHangingFromLedge()) ? "1" : "0" );
		set.AppendCriteria( "PounceVictim", (IsPounceVictim()) ? "1" : "0" );
		set.AppendCriteria( "HangingFromTongue", (IsHangingFromTongue()) ? "1" : "0" );
		set.AppendCriteria( "Sneaking", (IsSneaking()) ? "1" : "0" );

		CTerrorWeapon *pWeapon = GetActiveTerrorWeapon();
		if ( pWeapon )
		{
			set.AppendCriteria( "ActiveWeapon", pWeapon->GetCSWpnData().GetResponseRulesName() );
		}

		TerrorNavArea *area = static_cast< TerrorNavArea * >(GetLastKnownArea());
		if ( area )
		{
			if ( area->HasSpawnAttributes( TerrorNavArea::SPAWN_BATTLEFIELD ) )
			{
				set.AppendCriteria( "InBattlefield", "1" );
				set.AppendCriteria( "InCheckpoint", "0" );
				set.AppendCriteria( "InStartArea", "0" );
				set.AppendCriteria( "InSafeSpot", "0" );
			}
			else if ( area->HasSpawnAttributes( TerrorNavArea::SPAWN_CHECKPOINT ) )
			{
				if ( area->GetFlowDistance() < TheTerrorNavMesh()->GetMaxNonCheckpointFlowDistance() )
				{
					set.AppendCriteria( "InBattlefield", "0" );
					set.AppendCriteria( "InCheckpoint", "0" );
					set.AppendCriteria( "InStartArea", "1" );
					set.AppendCriteria( "InSafeSpot", "1" );
				}
				else
				{
					set.AppendCriteria( "InBattlefield", "0" );
					set.AppendCriteria( "InCheckpoint", "1" );
					set.AppendCriteria( "InStartArea", "0" );
					set.AppendCriteria( "InSafeSpot", "1" );
				}
			}
			else if ( area->HasSpawnAttributes( TerrorNavArea::SPAWN_PLAYER_START ) || area->GetFlowDistance() == 0 )
			{
				set.AppendCriteria( "InBattlefield", "0" );
				set.AppendCriteria( "InCheckpoint", "0" );
				set.AppendCriteria( "InStartArea", "1" );
				set.AppendCriteria( "InSafeSpot", "1" );
			}
			else
			{
				set.AppendCriteria( "InBattlefield", "0" );
				set.AppendCriteria( "InCheckpoint", "0" );
				set.AppendCriteria( "InStartArea", "0" );
				set.AppendCriteria( "InSafeSpot", "0" );
			}
		}
		else
		{
			set.AppendCriteria( "InCheckpoint", "0" );
			set.AppendCriteria( "InStartArea", "0" );
			set.AppendCriteria( "InSafeSpot", "0" );
			set.AppendCriteria( "InBattlefield", "0" );
		}

		set.AppendCriteria( "Who", SurvivorCharacterName( GetCharacter() ) );

		// Subject - target I'm shooting, looking at, etc
		FindResponseSubject( &set );

		// Intensity - 0..1, 0=NONE, 0.1=MILD, 0.2=MODERATE, 0.5=HIGH, 1.0=EXTREME
		{
			const Intensity *intensity = GetIntensity();
			set.AppendCriteria( "Intensity", str.sprintf( "%.2f", intensity->GetCurrent() ) );
			set.AppendCriteria( "TimeAveragedIntensity", str.sprintf( "%.2f", intensity->GetAveraged() ) );
		}

		/*
		// LastSpottedBoomerTime/ID
		for ( int i=0; i<NUM_ZOMBIE_CLASSES; ++i )
		{
			ZombieClassType zombieClass = (ZombieClassType)i;
			str.sprintf( "LastSpotted%sID", ZombieClassName( zombieClass ) );
			str2.sprintf( "%d", m_vocalizer->GetLastSpottedSpawnID( zombieClass ) );
			set.AppendCriteria( str.Access(), str2.Access() );

			str.sprintf( "TimeSinceLastSpotted%s", ZombieClassName( zombieClass ) );
			str2.sprintf( "%.2f", m_vocalizer->GetTimeSinceLastSpotted( zombieClass ) );
			set.AppendCriteria( str.Access(), str2.Access() );
		}
		*/

		// KillWeapon/AttackingWeapon
		// ClipPercent
		// AmmoPercent

		// EnemiesKilled
		for ( int i=0; i<NUM_ZOMBIE_CLASSES; ++i )
		{
			str.sprintf( "%ssKilled", ZombieClassName((ZombieClassType)i) );
			str2.sprintf( "%d", m_missionZombieKills[i] );
			set.AppendCriteria( str.Access(), str2.Access() );
		}

		// ZombiesKilledWhileIncapacitated
		set.AppendCriteria( "ZombiesKilledWhileIncapacitated", str.sprintf( "%d", m_killsWhileIncapacitated ) );

		// NumberOfTeamAlive (includes incap)
		LiveSurvivorCounter alive( LiveSurvivorCounter::SKIP_NONE );
		ForEachPlayer( alive );
		set.AppendCriteria( "NumberOfTeamAlive", str.sprintf( "%d", alive.GetCount() ) );

		// NumberOfTeamIncapacitated
		LiveSurvivorCounter incaps( LiveSurvivorCounter::SKIP_NOT_INCAPACITATED );
		ForEachPlayer( incaps );
		set.AppendCriteria( "NumberOfTeamIncapacitated", str.sprintf( "%d", incaps.GetCount() ) );

		// NumberOfTeamDead
		PlayerCounter allSurvivors( TEAM_SURVIVOR );
		ForEachPlayer( allSurvivors );
		set.AppendCriteria( "NumberOfTeamDead", str.sprintf( "%d", allSurvivors.GetCount() - alive.GetCount() ) );

		// DistanceToNearestVisibleEnemy
		// NearestEnemyClass

		// CurrentHealth
		set.AppendCriteria( "CurrentHealth", str.sprintf( "%d", GetHealth() ) );
		// CurrentTemporaryHealth
		set.AppendCriteria( "CurrentTemporaryHealth", str.sprintf( "%.0f", GetHealthBuffer() ) );
		// IsIncapacitated
		set.AppendCriteria( "IsIncapacitated", IsIncapacitated() ? "1" : "0" );

		// HasFirstAidKit
		set.AppendCriteria( "HasFirstAidKit", GetCSWeapon( WEAPON_FIRST_AID_KIT ) ? "1" : "0" );
		// HasPainPills
		set.AppendCriteria( "HasPainPills", GetCSWeapon( WEAPON_PAIN_PILLS ) ? "1" : "0" );
		// HasGrenade
		set.AppendCriteria( "HasGrenade", GetCSWeapon( WEAPON_PIPE_BOMB ) ? "1" : "0" );
		// HasMolotov
		set.AppendCriteria( "HasMolotov", GetCSWeapon( WEAPON_MOLOTOV ) ? "1" : "0" );

		// IncapacitatedCount
		set.AppendCriteria( "IncapacitatedCount", str.sprintf( "%d", IsIncapacitated() ? GetMissionReviveCount() + 1 : GetMissionReviveCount() ) );
		set.AppendCriteria( "OnThirdStrike", IsOnThirdStrike() ? "1" : "0" );

		// distance to other survivors
		SurvivorResponseCachedInfo * RESTRICT pSurvInfo = &TheDirector->m_SurvivorCachedInfoForResponseRules;

		if ( GetTeamNumber() == TEAM_SURVIVOR )
		{
			// clamp infinities to be inside the float range that can be parsed from string (ugh)
			const float bazillion = 999999999.f;

			set.AppendCriteria( "DistToGambler" , str.sprintf( "%.1f", fpmin( bazillion, pSurvInfo->GetDistanceBetweenSurvivors( ConvertToInternalCharacter(GetCharacter()), ConvertToInternalCharacter(SURVIVOR_GAMBLER) ) ) ) );
			set.AppendCriteria( "DistToProducer" , str.sprintf( "%.1f", fpmin( bazillion, pSurvInfo->GetDistanceBetweenSurvivors( ConvertToInternalCharacter(GetCharacter()), ConvertToInternalCharacter(SURVIVOR_PRODUCER) ) ) ) );
			set.AppendCriteria( "DistToCoach" , str.sprintf( "%.1f", fpmin( bazillion, pSurvInfo->GetDistanceBetweenSurvivors( ConvertToInternalCharacter(GetCharacter()), ConvertToInternalCharacter(SURVIVOR_COACH) ) ) ) );
			set.AppendCriteria( "DistToMechanic" , str.sprintf( "%.1f", fpmin( bazillion, pSurvInfo->GetDistanceBetweenSurvivors( ConvertToInternalCharacter(GetCharacter()), ConvertToInternalCharacter(SURVIVOR_MECHANIC) ) ) ) );

			if ( CTerrorGameRules::FastGetSurvivorSet() == L4D1_SURVIVORS )
			{
				set.AppendCriteria( "DistToNamVet" , str.sprintf( "%.1f", fpmin( bazillion, pSurvInfo->GetDistanceBetweenSurvivors( ConvertToInternalCharacter(GetCharacter()), ConvertToInternalCharacter(SURVIVOR_NAMVET) ) ) ) );
				set.AppendCriteria( "DistToTeenGirl" , str.sprintf( "%.1f", fpmin( bazillion, pSurvInfo->GetDistanceBetweenSurvivors( ConvertToInternalCharacter(GetCharacter()), ConvertToInternalCharacter(SURVIVOR_TEENGIRL) ) ) ) );
				set.AppendCriteria( "DistToBiker" , str.sprintf( "%.1f", fpmin( bazillion, pSurvInfo->GetDistanceBetweenSurvivors( ConvertToInternalCharacter(GetCharacter()), ConvertToInternalCharacter(SURVIVOR_BIKER) ) ) ) );
				set.AppendCriteria( "DistToManager" , str.sprintf( "%.1f", fpmin( bazillion, pSurvInfo->GetDistanceBetweenSurvivors( ConvertToInternalCharacter(GetCharacter()), ConvertToInternalCharacter(SURVIVOR_MANAGER) ) ) ) );
			}

			{
				const SurvivorCharacterType nClosestSurvivor = pSurvInfo->GetClosestSurvivorTo( GetCharacter() );
				const float flDistToClosest = pSurvInfo->GetDistanceBetweenSurvivors( GetCharacter(), nClosestSurvivor );
				set.AppendCriteria( "DistToClosestSurvivor" , str.sprintf( "%.1f", fpmin( bazillion, flDistToClosest ) ) );
				set.AppendCriteria( "ClosestSurvivor" , SurvivorCharacterName( nClosestSurvivor ) );
			}
		}

		set.AppendCriteria( "NumberInSafeSpot", str.sprintf( "%d", pSurvInfo->NumSurvivorsInSafeRoom() ) );
		//  this is 1 if everyone living is in the saferoom and zero otherwise
		set.AppendCriteria( "NumberOutsideSafeSpot", str.sprintf( "%d", pSurvInfo->NumSurvivorsOutSafeRoom() ) );

		// Opponents visible. Do we need hysteresis?
		{
			// loop through known threats and mark ones that I've seen
			/*
			bool bZombieTypeSeen[NUM_ZOMBIE_CLASSES + 1];
			memset( &bZombieTypeSeen, 0, sizeof(bZombieTypeSeen[0]) * (NUM_ZOMBIE_CLASSES + 1) ); // false it out
			int numThreats = m_threats.Count();
			for ( int i = 0 ; i < numThreats ; ++i )
			{
				CBaseCombatCharacter *threat = m_threats[i];
				if ( !threat || !threat->IsAlive() ) 
					continue;
				ZombieClassType zom = threat->GetClass(); 
				AssertMsg2( zom <= NUM_ZOMBIE_CLASSES , "Character %s had totally invalid zombie type %d; memory corruption ensues\n", m_threats[i]->GetDebugName(), zom );
				bZombieTypeSeen[zom] = true;
			}
			*/
			ZombiesInRangeFinder zoms(800);
			ForEachActor(zoms);
			
			// we've now aggregated threats, append all that exist
			if ( zoms.SeenZombie(ZOMBIE_NORMAL) )
			{
				set.AppendCriteria( "ZombiePresentNormal", "1" );
			}
			if ( zoms.SeenZombie(ZOMBIE_SMOKER) )
			{
				set.AppendCriteria( "ZombiePresentSmoker", "1" );
			}
			if ( zoms.SeenZombie(ZOMBIE_BOOMER) )
			{
				set.AppendCriteria( "ZombiePresentBoomer", "1" );
			}
			if ( zoms.SeenZombie(ZOMBIE_HUNTER) )
			{
				set.AppendCriteria( "ZombiePresentHunter", "1" );
			}
			if ( zoms.SeenZombie(ZOMBIE_CHARGER) )
			{
				set.AppendCriteria( "ZombiePresentCharger", "1" );
			}
			if ( zoms.SeenZombie(ZOMBIE_WITCH) )
			{
				set.AppendCriteria( "ZombiePresentWitch", "1" );
			}
			if ( zoms.SeenZombie(ZOMBIE_TANK) )
			{
				set.AppendCriteria( "ZombiePresentTank", "1" );
			}
		}

		// DeathCount
		// TODO: ReviveCount

		// RevivedSubjectCount
		// HealedSubjectCount
		break;
	}
	case TEAM_ZOMBIE:
		set.AppendCriteria( "Who", ZombieClassName( GetClass() ) );
		switch ( GetClassState() )
		{
		case ZOMBIE_STATE_ALERT:
			set.AppendCriteria( "InfectedState", "Alert" );
			break;
		case ZOMBIE_STATE_ENGAGED:
			set.AppendCriteria( "InfectedState", "Engaged" );
			break;
		default:
			set.AppendCriteria( "InfectedState", "Normal" );
		}
		break;
	default:
		set.AppendCriteria( "Team", "Spectator" );
		break;
	}

	set.AppendCriteria( "gamemode", TheDirector->GetGameModeBase() );


    // Retail DLC campaign criteria use the complete numeric map prefix (c1 through c14).
    const char *map = STRING(gpGlobals->mapname);
    int campaign = 0;
    const char *p = map;
    if ( p && p[0] == 'c' )
    {
        ++p;
        while ( *p >= '0' && *p <= '9' && campaign <= 14 )
            campaign = campaign * 10 + (*p++ - '0');
    }
    if ( p && *p == 'm' && campaign >= 1 && campaign <= 14 )
        set.AppendCriteria( "campaign", str.sprintf("l4d2_%d", campaign) );
    else
        set.AppendCriteria( "campaign", "unknown" );
    set.AppendCriteria( "Chapter", str.sprintf("%d", TheDirector->GetMapNumber()) );
    set.AppendCriteria( "TankActive", TheDirector->IsTankInPlay() ? "1" : "0" );

	// are we in combat
	set.AppendCriteria( "InCombat", IsInCombat() ? "1" : "0" );
	set.AppendCriteria( "InCombatMusic", GetMusic()->IsPlayingZombatMusic() ? "1" : "0" );
	set.AppendCriteria( "TimeSinceCombat", str.sprintf( "%f", GetTimeSinceLastCombat() ) );
	set.AppendCriteria( "TimeSinceGroupInCombat", str.sprintf( "%f", GetTimeSinceLastCombatForAllSurvivors(false) ));

	set.AppendCriteria( "BeingJockeyed", IsJockeyVictim() ? "1" : "0" );

	// are we being healed
	set.AppendCriteria( "BeingHealed", IsActionBeingPerformedOnMe( USE_ACTION_HEALING ) ? "1" : "0" );

	// supply our current speed
	set.AppendCriteria( "MovementSpeed", str.sprintf("%d", (int)GetAbsVelocity().Length2D() ) );

	// set.AppendCriteria( "WaterLevel", str.sprintf( "%d", GetWaterLevel() ) );

	set.AppendCriteria( "LowViolence", UTIL_IsLowViolence() ? "1" : "0" );

	bool speaking = IsSpeaking() ;
	set.AppendCriteria( "speaking", speaking ? "1" : "0" );

	set.AppendCriteria( "campaignrandomnum", str.sprintf( "%d", TheDirector->GetCampaignRandomValue() ) );
	set.AppendCriteria( "introactor", str.sprintf( "%s", SurvivorCharacterDisplayName( TheDirector->GetIntroActor() ) ) );

	BaseClass::ModifyOrAppendCriteria( set );
}

// a simple LRU cache for the FindEntityByName below
class CFindEntityCache
{
public:
	enum { kCACHESIZE = 8 };

	CFindEntityCache() 
	{
		memset( m_nHashes, 0, sizeof(m_nHashes) );
	}

	// haul the data here into the l2 cache
	inline void L2Fetch() const;
	CBaseEntity *Lookup( const char *entname );

protected:
	void RotateToFront( int idx );
	CBaseEntity *Insert( int atSlot, const char *entname );

	EHANDLE m_hHandles[kCACHESIZE];
	uint16  m_nHashes[kCACHESIZE];
};

inline void CFindEntityCache::L2Fetch() const
{
#ifdef _X360
	// haul my data structures into the L2 ahead of time.
	__dcbt( 0, m_hHandles );
#endif
}

CBaseEntity *CFindEntityCache::Lookup( const char *entname ) 
{
	Assert( entname && entname[0] != 0 );
	if ( entname[0] == '!' )
	{
		// don't cache procedural names
		return gEntList.FindEntityByName( NULL, entname );
	}

	uint16 hash = HashStringCaseless(entname);
	int nAnUnusedSlot = -1;
	CBaseEntity *pEnt = NULL;
	int i = 0;
	for ( i = 0 ; i < kCACHESIZE; ++i )
	{
		pEnt = m_hHandles[i].Get();
		if ( pEnt == NULL )
		{
			nAnUnusedSlot = isel( nAnUnusedSlot, nAnUnusedSlot, i );
		}
		else if ( hash == m_nHashes[i] && pEnt->NameMatches(entname) )
		{
			break;
		}
	}

	if ( pEnt && i < kCACHESIZE )
	{
		// we found the cached result
		RotateToFront( i );
		return pEnt;
	}
	else
	{
		// did not find a cached result
		return Insert( nAnUnusedSlot, entname );
	}
}

void CFindEntityCache::RotateToFront( int idx ) RESTRICT
{
	if ( idx < 1 ) return;

	EHANDLE hToFront = m_hHandles[idx];
	uint16  nToFront = m_nHashes[idx];

	while ( idx > 0 )
	{
		// don't be tempted to use successive swaps here (and avoid the stores above);
		// it'll cause load hit stores galore
		m_hHandles[idx] = m_hHandles[idx-1];
		m_nHashes[idx] = m_nHashes[idx-1];
		idx--;
	}

	m_hHandles[0] = hToFront;
	m_nHashes[0] = nToFront;
}

CBaseEntity * CFindEntityCache::Insert( int atSlot, const char *entname )
{
	CBaseEntity *pEntity = gEntList.FindEntityByName( NULL, entname );
	if ( pEntity )
	{
		if ( atSlot < 0 )
		{
			// we have no empty slots, so just put this at the end
			atSlot = kCACHESIZE - 1;
		}

		m_hHandles[atSlot] = pEntity;
		m_nHashes[atSlot] = HashStringCaseless(entname);
		return pEntity;
	}
	else
	{
		return NULL;
	}
}

void CTerrorPlayer::ModifyOrAppendDerivedCriteria( AI_CriteriaSet& set )
{
	static CFindEntityCache entCache;
	CFmtStr str;
	BaseClass::ModifyOrAppendDerivedCriteria( set );
	// do distance-to-subject context (kind of a hack)
	int subjectIndex = set.FindCriterionIndex("subject");
	if ( set.IsValidIndex(subjectIndex) )
	{
		entCache.L2Fetch();
		const char * subjectName = set.GetValue(subjectIndex);
#ifdef _DEBUG
		const char *textconcept = set.GetValue(set.FindCriterionIndex("concept"));
		const char *textwho = SurvivorCharacterName( GetCharacter() );

		// silence compile warnings:
		textconcept = textconcept;
		textwho = textwho;
#endif

		// try to find a player named that, then do a find entity by name.
		// a lookup against "manager", "namvet", etc
		if ( subjectName && subjectName[0] != 0 && V_stricmp( subjectName, "None" ) != 0 )
		{
			CBaseEntity *pSubject = TerrorGetPlayerPointerFromCharacterName(subjectName); 
			// pSubject = pSubject ? pSubject : gEntList.FindEntityByName( NULL, subjectName );
			pSubject = pSubject ? pSubject : entCache.Lookup(subjectName);
			if ( pSubject )
			{
				set.AppendCriteria( "dist_from_subject", str.sprintf( "%f", GetAbsOrigin().DistTo( pSubject->GetAbsOrigin() ) ) );
			}

		}
	}
}



//--------------------------------------------------------------------------------------------------------
void CTerrorPlayer::OnSpeak( CBasePlayer *actor, const char *sound, float duration )
{
	if ( actor == this && m_vocalizeTimer.GetRemainingTime() < duration )
	{
		CreateNoise( ZombieNoiseLevelVocalize.GetFloat() );
		m_vocalizeTimer.Start( duration );
	}
}


//--------------------------------------------------------------------------------------------------------
void CTerrorPlayer::OnSpokeConcept( AIConcept_t concept, AI_Response *response )
{
	if ( developer.GetInt() > 1 )
	{
		Color clr = GetClientColor( this );
		ConColorMsg( clr, "%3.1f: %s Say( %s, %d )\n", gpGlobals->curtime, GetPlayerName(), concept.GetStringConcept(), m_attemptedSpeechPriority );
	}

	char fname[128];
	response->GetResponse( fname, sizeof( fname ) );
	//UTIL_LogPrintf( "SCENE: %s\n", fname );

	TheNextBots().OnSpokeConcept( this, concept, response );

	m_speechPriority = m_attemptedSpeechPriority;
}


//--------------------------------------------------------------------------------------------------------
float CTerrorPlayer::PlayScene( const char *pszScene, float flDelay, AI_Response *response, IRecipientFilter *filter )
{
	if ( CTerrorGameRules::IsSurvivorsVsSurvivorsMode() && IsOnASurvivorTeam() ) return 0.0f;
	return InstancedScriptedScene( this, pszScene, &m_hInstancedScene, flDelay, false, response, scene_clientplayback.GetBool(), filter );
}

//--------------------------------------------------------------------------------------------------------
void CTerrorPlayer::InputCancelCurrentScene( inputdata_t &inputdata )
{
	if ( m_hInstancedScene.Get() )
	{
		variant_t emptyVariant;
		m_hInstancedScene->AcceptInput( "Cancel", NULL, NULL, emptyVariant, 0 );
	}

	SpeakIfAllowed( "SceneCancelled", SPEECH_PRIORITY_NORMAL );
}

extern ConVar chet_debug_idle;

//--------------------------------------------------------------------------------------------------------
// Faction members retain the human gameplay rig but have no campaign voice identity.
bool CTerrorPlayer::Speak( AIConcept_t concept, const char *modifiers, char *out, size_t size, IRecipientFilter *filter )
{
	if ( CTerrorGameRules::IsSurvivorsVsSurvivorsMode() && IsOnASurvivorTeam() ) return false;
	return BaseClass::Speak( concept, modifiers, out, size, filter );
}

bool CTerrorPlayer::Speak( AIConcept_t concept, AI_CriteriaSet *criteria, char *out, size_t size, IRecipientFilter *filter )
{
	if ( CTerrorGameRules::IsSurvivorsVsSurvivorsMode() && IsOnASurvivorTeam() ) return false;
	return BaseClass::Speak( concept, criteria, out, size, filter );
}

bool CTerrorPlayer::SpeakIfAllowed( AIConcept_t concept, SpeechPriorityType priority, const char *modifiers, char *pszOutResponseChosen, size_t bufsize, IRecipientFilter *filter ) 
{ 
	if ( !IsAlive() )
		return false;

	if ( CTerrorGameRules::IsSurvivorsVsSurvivorsMode() && IsOnASurvivorTeam() ) return false;

	if ( priority < m_speechPriority && !m_vocalizeTimer.IsElapsed() )
	{
		if (chet_debug_idle.GetBool())
			DevMsg( "%s not speaking %s - priority %d is too low to interrupt\n", GetPlayerName(), concept.GetStringConcept(), priority );
		return false;
	}

	if ( rr_debugplayer.GetInt() == entindex() || rr_debugplayer.GetInt() == 0 )
	{
		Color clr = GetClientColor( this );
		ConColorMsg( clr, "%3.1f: %s SpeakIfAllowed( %s, %d )\n", gpGlobals->curtime, GetPlayerName(), concept.GetStringConcept(), priority );
	}

	m_attemptedSpeechPriority = priority;
	const bool spoken = Speak( concept, modifiers, pszOutResponseChosen, bufsize, filter );
	if ( spoken )
	{
		// The radial smartlook wildcard resolves to a contextual concept before
		// reaching SpeakIfAllowed. Preserve its radial meaning for manual look.
		const char *hintConcept = concept.GetStringConcept();
		if ( priority == SPEECH_PRIORITY_MANUAL && modifiers && Q_stristr( modifiers, "smartlooktype:manual" ) )
			hintConcept = "smartlook";
		ShowSurvivorVocalizeHint( this, hintConcept, filter );
	}
	return spoken;
}


//--------------------------------------------------------------------------------------------------------
