#include "cbase.h"
#include "asw_persistent_marines.h"
#include "c_asw_player.h"
#include "asw_marine_profile.h"
#include "c_asw_game_resource.h"
#include "c_asw_marine_resource.h"
#include "filesystem.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

CASW_Persistent_Marines g_PersistentMarines;

CASW_Persistent_Marines* ASWPersistentMarines()
{
	return &g_PersistentMarines;
}

CASW_Persistent_Marines::CASW_Persistent_Marines()
{
	m_bLoadedPersistentMarines = false;
	m_iHighestPersistentID = 0;
}

CASW_Persistent_Marines::~CASW_Persistent_Marines()
{
	m_Recruits.PurgeAndDeleteElements();
	m_PersistentMarines.PurgeAndDeleteElements();
}


// -------------------------------------------------------------------------------------------------------------
// Recruiting
// -------------------------------------------------------------------------------------------------------------

void CASW_Persistent_Marines::GenerateRecruits()
{
	// TODO: check last recruit time and disallow recruiting again so soon

	// delete current recruits
	m_Recruits.PurgeAndDeleteElements();
	// TODO: What about panels like RosterEntry, etc. that are holding pointers to the old CASW_Marine_Profiles?

	// generate N random recruits
	int iNumProfiles = RandomInt( 1, 4 );
	for ( int i=0;i<iNumProfiles;i++ )
	{
		CASW_Marine_Profile *pProfile = new CASW_Marine_Profile();

		// pick a random name
		char buffer[24];
		int iNameLength = RandomInt( 5, 12 );
		buffer[0] = RandomInt( 'A', 'Z' );
		for (int k=1;k<iNameLength;k++)
		{
			buffer[k] = RandomInt( 'a', 'z' );
			buffer[k+1] = 0;
		}
		Q_strcpy( pProfile->m_ShortName, buffer );

		bool bFemale = !!RandomInt(0, 1);
		pProfile->m_bFemale = bFemale;
		pProfile->m_Age = RandomInt( 20, 30 );

		if ( bFemale )
		{
			Q_strcpy( pProfile->m_ModelName, "models/swarm/marine/femalemarine.mdl" );
			pProfile->m_SkinNum = RandomInt( 0, 1 );
			pProfile->m_VoiceType = RandomFloat() < 0.5f ? ASW_VOICE_WILDCAT : ASW_VOICE_FAITH;
			Q_strcpy( pProfile->m_PortraitName, RandomFloat() < 0.5f ? "Wildcat" : "Faith" );
		}
		else
		{
			Q_strcpy( pProfile->m_ModelName, "models/swarm/marine/marine.mdl" );
			pProfile->m_SkinNum = RandomInt( 0, 3 );
			int iVoice = RandomInt( 0, 6 );
			switch ( iVoice )
			{
			case 0: pProfile->m_VoiceType = ASW_VOICE_SARGE;  break;
			case 1: pProfile->m_VoiceType = ASW_VOICE_JAEGER; break;
			case 2: pProfile->m_VoiceType = ASW_VOICE_WOLFE; break;
			case 3: pProfile->m_VoiceType = ASW_VOICE_BASTILLE; break;
			case 4: pProfile->m_VoiceType = ASW_VOICE_CRASH; break;
			case 5: pProfile->m_VoiceType = ASW_VOICE_FLYNN; break;
			case 6: pProfile->m_VoiceType = ASW_VOICE_VEGAS; break;
			}

			int iPortrait = RandomInt( 0, 6 );
			switch ( iPortrait )
			{
			case 0: Q_strcpy( pProfile->m_PortraitName, "Sarge" ); break;
			case 1: Q_strcpy( pProfile->m_PortraitName, "Jaeger" ); break;
			case 2: Q_strcpy( pProfile->m_PortraitName, "Wolfe" ); break;
			case 3: Q_strcpy( pProfile->m_PortraitName, "Bastille" ); break;
			case 4: Q_strcpy( pProfile->m_PortraitName, "Crash" ); break;
			case 5: Q_strcpy( pProfile->m_PortraitName, "Flynn" ); break;
			case 6: Q_strcpy( pProfile->m_PortraitName, "Vegas" ); break;
			}
		}

		pProfile->m_bTech = false;
		pProfile->m_bFirstAid = false;
		pProfile->m_bSpecialWeapons = false;
		pProfile->m_bSapper = false;

		int iClass = RandomInt( 0, 3 );
		switch ( iClass )
		{
		case 0: pProfile->m_bTech = true; break;
		case 1: pProfile->m_bFirstAid = true; break;
		case 2: pProfile->m_bSpecialWeapons = true; break;
		case 3: pProfile->m_bSapper = true; break;
		}

		// give random amount of skill points
		for ( int k=0;k<ASW_NUM_MARINE_SKILLS;k++ )
		{
			pProfile->m_iSkills[k] = RandomInt( 0, 1 );
		}

		Q_strcpy( pProfile->m_DefaultPrimary, "asw_weapon_rifle" );
		Q_strcpy( pProfile->m_DefaultSecondary, "asw_weapon_shotgun" );
		Q_strcpy( pProfile->m_DefaultExtra, "asw_weapon_stims" );

		// clear properties we're not interesting in testing at the moment
		pProfile->m_RankName[0] = 0;
		pProfile->m_FirstName[0] = 0;
		pProfile->m_LastName[0] = 0;
		pProfile->m_Bio[0] = 0;

		// set it as a standalone profile
		pProfile->m_ProfileIndex = -1;

		m_Recruits.AddToTail( pProfile );
	}
}

int CASW_Persistent_Marines::GetNumRecruits()
{
	return m_Recruits.Count();
}

CASW_Marine_Profile* CASW_Persistent_Marines::GetRecruit( int iRecruitNum )
{
	if ( iRecruitNum < 0 || iRecruitNum >= m_Recruits.Count() )
		return NULL;

	return m_Recruits[iRecruitNum];
}

bool CASW_Persistent_Marines::HireRecruit( int iRecruitNum )
{
	return HireRecruit( GetRecruit( iRecruitNum ) );
}

bool CASW_Persistent_Marines::HireRecruit( CASW_Marine_Profile* pProfile )
{
	if ( !pProfile )
		return false;

	int iRecruitNum = m_Recruits.Find( pProfile );
	if ( iRecruitNum == m_Recruits.InvalidIndex() )
		return false;

	m_PersistentMarines.AddToTail( pProfile );
	m_Recruits.Remove( iRecruitNum );
	// TODO: Subtract money from the player for this recruit?

	pProfile->m_iPersistentMarineID = ++m_iHighestPersistentID;

	SavePersistentMarines();

	return true;
}

// -------------------------------------------------------------------------------------------------------------
// Player's stored marines
// -------------------------------------------------------------------------------------------------------------

int CASW_Persistent_Marines::GetNumPersistentMarines()
{
	if ( !m_bLoadedPersistentMarines )
	{
		LoadPersistentMarines();
	}
	return m_PersistentMarines.Count();
}

CASW_Marine_Profile* CASW_Persistent_Marines::GetPersistentMarine( int iMarineNum )
{
	if ( !m_bLoadedPersistentMarines )
	{
		LoadPersistentMarines();
	}

	if ( iMarineNum < 0 || iMarineNum >= m_PersistentMarines.Count() )
		return NULL;

	return m_PersistentMarines[iMarineNum];
}

void CASW_Persistent_Marines::UpdatePersistentMarine( int iMarineNum, CASW_Marine_Profile *pNewProfile )
{
	CASW_Marine_Profile* pProfile = GetPersistentMarine( iMarineNum );
	if ( !pProfile )
		return;

	// copy profile data across
	KeyValues *pKeys = pNewProfile->GetKeyValuesCopy();
	pProfile->ApplyKeyValues( pKeys );
	pKeys->deleteThis();

	SavePersistentMarines();
}

void CASW_Persistent_Marines::LoadPersistentMarines()
{
	// clear current profiles
	m_PersistentMarines.PurgeAndDeleteElements();

	KeyValues *kv = new KeyValues( "save/PersistentMarines.dat" );
	if ( kv->LoadFromFile( filesystem, "save/PersistentMarines.dat" ) )
	{
		// find each section and make a new marine profile, fill in data based on the keys in that section
		KeyValues *pKeys = kv->GetFirstSubKey();
		while ( pKeys )
		{		
			CASW_Marine_Profile* pProfile = new CASW_Marine_Profile();
			pProfile->ApplyKeyValues( pKeys );
			pProfile->m_ProfileIndex = -1;
			m_PersistentMarines.AddToTail( pProfile );

			if ( pProfile->m_iPersistentMarineID > m_iHighestPersistentID )
			{
				m_iHighestPersistentID = pProfile->m_iPersistentMarineID;
			}

			pKeys = pKeys->GetNextKey();
		}							
	}
	kv->deleteThis();

	m_bLoadedPersistentMarines = true;
}

void CASW_Persistent_Marines::SavePersistentMarines()
{
	// save out persistent marine keyvalues

	KeyValues *kv = new KeyValues( "save/PersistentMarines.dat" );
	for ( int i=0;i<m_PersistentMarines.Count();i++ )
	{
		CASW_Marine_Profile* pProfile = m_PersistentMarines[i];
		if ( !pProfile )
			continue;

		KeyValues *pKeys = pProfile->GetKeyValuesCopy();

		kv->AddSubKey( pKeys );
	}
	kv->SaveToFile( filesystem, "save/PersistentMarines.dat", "GAME" );
}

void CASW_Persistent_Marines::UploadAndSelectPersistentMarine( CASW_Marine_Profile *pProfile )
{
	C_ASW_Player *pPlayer = C_ASW_Player::GetLocalASWPlayer();
	if ( !pPlayer )
		return;

	if ( m_PersistentMarines.Find( pProfile ) == m_PersistentMarines.InvalidIndex() )
		return;

	// upload our properties
	engine->ClientCmd( VarArgs( "cl_uploadmarine %s %d", "PersistentID",	pProfile->m_iPersistentMarineID ) );
	engine->ClientCmd( VarArgs( "cl_uploadmarine %s %s", "ShortName",		pProfile->m_ShortName ) );
	engine->ClientCmd( VarArgs( "cl_uploadmarine %s %d", "Female",			pProfile->m_bFemale ) );
	engine->ClientCmd( VarArgs( "cl_uploadmarine %s %s", "ModelName",		pProfile->m_ModelName ) );
	engine->ClientCmd( VarArgs( "cl_uploadmarine %s %d", "Skin",				pProfile->m_SkinNum ) );
	engine->ClientCmd( VarArgs( "cl_uploadmarine %s %s", "PortraitName",		pProfile->m_PortraitName ) );
	engine->ClientCmd( VarArgs( "cl_uploadmarine %s %d", "Tech",				pProfile->m_bTech ) );
	engine->ClientCmd( VarArgs( "cl_uploadmarine %s %d", "FirstAid",			pProfile->m_bFirstAid ) );
	engine->ClientCmd( VarArgs( "cl_uploadmarine %s %d", "SpecialWeapons",	pProfile->m_bSpecialWeapons ) );
	engine->ClientCmd( VarArgs( "cl_uploadmarine %s %d", "Sapper",			pProfile->m_bSapper ) );
	engine->ClientCmd( VarArgs( "cl_uploadmarine %s %d", "VoiceType",		(int) pProfile->m_VoiceType ) );

	for ( int i=0;i<=ASW_MARINE_SKILL_SPARE;i++ )
	{
		engine->ClientCmd( VarArgs( "cl_uploadmarine %s %d %d", "Skill",	i, pProfile->m_iSkills[i] ) );
	}

	engine->ClientCmd( VarArgs( "cl_selectm %d", pPlayer->entindex() ) );
}

void CASW_Persistent_Marines::AwardSkillPoints( int iPersistentMarineID, int iNumSkillPoints )
{
	CASW_Marine_Profile *pProfile = GetPersistentMarineByID( iPersistentMarineID );
	if ( !pProfile )
		return;

	pProfile->m_iSkills[ASW_MARINE_SKILL_SPARE] += iNumSkillPoints;
	SavePersistentMarines();
}

CASW_Marine_Profile* CASW_Persistent_Marines::GetPersistentMarineByID( int iPersistentMarineID )
{
	for ( int i=0;i<m_PersistentMarines.Count();i++ )
	{
		if ( m_PersistentMarines[i]->m_iPersistentMarineID == iPersistentMarineID )
		{
			return m_PersistentMarines[i];
		}
	}
	return NULL;
}

bool CASW_Persistent_Marines::CanSpendPoint( CASW_Marine_Profile *pProfile, int iSkillIndex )
{
	C_ASW_Player *pPlayer = C_ASW_Player::GetLocalASWPlayer();
	if ( !pPlayer )
		return false;

	if ( m_PersistentMarines.Find( pProfile ) == m_PersistentMarines.InvalidIndex() )
		return false;

	if ( !ASWGameResource() )
		return false;

	int iCurrentSkillNum = pProfile->m_iSkills[iSkillIndex];
	int iMaxSkillNum = ASWGameResource()->GetMaxSkillPoints(pProfile, iSkillIndex);
	int iSparePoints = pProfile->m_iSkills[ASW_MARINE_SKILL_SPARE];

	// check it's not a prereq skill (sw or medic)
	bool bHasPrereq = false;
	if (iSkillIndex == 1)
	{
		if (pProfile->m_bFirstAid)
			bHasPrereq = true;
		else if (pProfile->m_bSpecialWeapons)
			bHasPrereq = true;
	}

	if (bHasPrereq)
	{
		int iPreSkill = pProfile->m_iSkills[0];
		if (iPreSkill < 5)
		{
			return false;	// prereq isn't maxed
		}
	}

	return ((iCurrentSkillNum < iMaxSkillNum) && (iSparePoints > 0));
}

bool CASW_Persistent_Marines::SpendSkill( CASW_Marine_Profile *pProfile, int iSkillIndex )
{
	C_ASW_Player *pPlayer = C_ASW_Player::GetLocalASWPlayer();
	if ( !pPlayer )
		return false;

	if ( m_PersistentMarines.Find( pProfile ) == m_PersistentMarines.InvalidIndex() )
		return false;

	if (iSkillIndex < 0 || iSkillIndex >= ASW_NUM_MARINE_SKILLS - 1)		// -1 since the last skill is 'spare' points
		return false;

	if (!ASWGameResource())
		return false;

	int iCurrentSkillNum = pProfile->m_iSkills[iSkillIndex];
	int iMaxSkillNum = ASWGameResource()->GetMaxSkillPoints(pProfile, iSkillIndex);
	int iSparePoints = pProfile->m_iSkills[ASW_MARINE_SKILL_SPARE];

	// skill is maxed out
	if (iCurrentSkillNum >= iMaxSkillNum)
		return false;

	// check we have some spare points
	if (iSparePoints <= 0)
		return false;

	// spend the point
	pProfile->m_iSkills[iSkillIndex]++;
	pProfile->m_iSkills[ASW_MARINE_SKILL_SPARE]--;

	// are we currently selected?
	for ( int i=0;i<ASWGameResource()->GetMaxMarineResources();i++ )
	{
		C_ASW_Marine_Resource *pMR = ASWGameResource()->GetMarineResource(i);
		if ( !pMR )
			continue;

		if ( pMR->GetProfile() && pMR->GetProfile()->m_iPersistentMarineID != -1 && pMR->GetProfile()->m_iPersistentMarineID == pProfile->m_iPersistentMarineID )
		{
			// send the server our new skill point amounts
			engine->ClientCmd( VarArgs( "cl_uploadmarine %s %d %d", "Skill",	iSkillIndex, pProfile->m_iSkills[iSkillIndex] ) );
			engine->ClientCmd( VarArgs( "cl_uploadmarine %s %d %d", "Skill",	ASW_MARINE_SKILL_SPARE, pProfile->m_iSkills[ASW_MARINE_SKILL_SPARE] ) );
			break;
		}
	}
	
	// TODO: trigger an animation for the local player to see	

	SavePersistentMarines();

	return true;
}
