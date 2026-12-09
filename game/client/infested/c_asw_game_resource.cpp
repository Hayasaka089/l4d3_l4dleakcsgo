#include "cbase.h"
#include "c_asw_game_resource.h"
#include "c_asw_objective.h"
#include "c_asw_marine_resource.h"
#include "c_asw_scanner_info.h"
#include "c_asw_campaign_save.h"
#include "c_asw_player.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

IMPLEMENT_CLIENTCLASS_DT(C_ASW_Game_Resource, DT_ASW_Game_Resource, CASW_Game_Resource)
	RecvPropArray3( RECVINFO_ARRAY(m_MarineResources), RecvPropEHandle( RECVINFO( m_MarineResources[0] ) ) ),
	RecvPropArray3( RECVINFO_ARRAY(m_Objectives), RecvPropEHandle( RECVINFO( m_Objectives[0] ) ) ),
	RecvPropArray3		( RECVINFO_ARRAY(m_iRosterSelected), RecvPropInt( RECVINFO(m_iRosterSelected[0])) ),
	
	RecvPropArray3		( RECVINFO_ARRAY(m_bPlayerReady), RecvPropBool( RECVINFO(m_bPlayerReady[0])) ),
	
	RecvPropEHandle (RECVINFO(m_Leader) ),
	RecvPropInt(RECVINFO(m_iLeaderIndex)),
	RecvPropEHandle (RECVINFO(m_hScannerInfo) ),
	RecvPropEHandle (RECVINFO(m_hCampaignSave) ),
	RecvPropInt(RECVINFO(m_iCampaignGame)),
	RecvPropBool(RECVINFO(m_bOneMarineEach)),
	RecvPropInt(RECVINFO(m_iMaxMarines)),

	// marine skills
	RecvPropArray3( RECVINFO_ARRAY(m_iSkillClass1), RecvPropInt( RECVINFO(m_iSkillClass1[0]))),
	RecvPropArray3( RECVINFO_ARRAY(m_iSkillClass2), RecvPropInt( RECVINFO(m_iSkillClass2[0]))),
	RecvPropArray3( RECVINFO_ARRAY(m_iSkillClass3), RecvPropInt( RECVINFO(m_iSkillClass3[0]))),
	RecvPropArray3( RECVINFO_ARRAY(m_iSkillAccuracy), RecvPropInt( RECVINFO(m_iSkillAccuracy[0]))),
	RecvPropArray3( RECVINFO_ARRAY(m_iSkillGrenades), RecvPropInt( RECVINFO(m_iSkillGrenades[0]))),
	RecvPropArray3( RECVINFO_ARRAY(m_iSkillHealth), RecvPropInt( RECVINFO(m_iSkillHealth[0]))),
	RecvPropArray3( RECVINFO_ARRAY(m_iSkillMelee), RecvPropInt( RECVINFO(m_iSkillMelee[0]))),
	RecvPropArray3( RECVINFO_ARRAY(m_iSkillReloading), RecvPropInt( RECVINFO(m_iSkillReloading[0]))),
	RecvPropArray3( RECVINFO_ARRAY(m_iSkillAgility), RecvPropInt( RECVINFO(m_iSkillAgility[0]))),
	RecvPropArray3( RECVINFO_ARRAY(m_iSkillSpare), RecvPropInt( RECVINFO(m_iSkillSpare[0]))),

	RecvPropArray( RecvPropString( RECVINFO( m_iszPlayerMedals[0]) ), m_iszPlayerMedals ),

	RecvPropArray3( RECVINFO_ARRAY(m_iKickVotes), RecvPropInt( RECVINFO(m_iKickVotes[0]))),
	RecvPropArray3( RECVINFO_ARRAY(m_iLeaderVotes), RecvPropInt( RECVINFO(m_iLeaderVotes[0]))),

	RecvPropInt(RECVINFO(m_iMoney)),

	RecvPropFloat( RECVINFO(m_fMapGenerationProgress) ),
	RecvPropString( RECVINFO(m_szMapGenerationStatus) ),
	RecvPropInt( RECVINFO(m_iRandomMapSeed) ),

	RecvPropArray3( RECVINFO_ARRAY(m_bDynamicProfileInUse), RecvPropBool( RECVINFO(m_bDynamicProfileInUse[0])) ),
	RecvPropArray( RecvPropString( RECVINFO( m_DynamicProfileShortName[0]) ), m_DynamicProfileShortName ),
	RecvPropArray3( RECVINFO_ARRAY(m_bDynamicProfileFemale), RecvPropBool( RECVINFO(m_bDynamicProfileFemale[0])) ),
	RecvPropArray( RecvPropString( RECVINFO( m_DynamicProfileModelName[0]) ), m_DynamicProfileModelName ),
	RecvPropArray3( RECVINFO_ARRAY(m_iDynamicProfileSkin), RecvPropInt( RECVINFO(m_iDynamicProfileSkin[0]))),
	RecvPropArray( RecvPropString( RECVINFO( m_DynamicProfilePortraitName[0]) ), m_DynamicProfilePortraitName ),
	RecvPropArray3( RECVINFO_ARRAY(m_bDynamicProfileTech), RecvPropBool( RECVINFO(m_bDynamicProfileTech[0])) ),
	RecvPropArray3( RECVINFO_ARRAY(m_bDynamicProfileFirstAid), RecvPropBool( RECVINFO(m_bDynamicProfileFirstAid[0])) ),
	RecvPropArray3( RECVINFO_ARRAY(m_bDynamicProfileSpecialWeapons), RecvPropBool( RECVINFO(m_bDynamicProfileSpecialWeapons[0])) ),
	RecvPropArray3( RECVINFO_ARRAY(m_bDynamicProfileSapper), RecvPropBool( RECVINFO(m_bDynamicProfileSapper[0])) ),
	RecvPropArray3( RECVINFO_ARRAY(m_iDynamicProfileVoiceType), RecvPropInt( RECVINFO(m_iDynamicProfileVoiceType[0]))),
	RecvPropArray3( RECVINFO_ARRAY(m_iDynamicProfilePersistentID), RecvPropInt( RECVINFO(m_iDynamicProfilePersistentID[0]))),
END_RECV_TABLE()

C_ASW_Game_Resource *g_pASWGameResource = NULL;

C_ASW_Game_Resource::C_ASW_Game_Resource()
{
	g_pASWGameResource = this;

	for (int i=0;i<ASW_MAX_MARINE_RESOURCES;i++)
	{
		m_MarineResources.Set(i, NULL);
	}
	for (int i=0;i<ASW_MAX_OBJECTIVES;i++)
	{
		m_Objectives.Set(i, NULL);
	}
	for (int i=0;i<ASW_NUM_MARINE_PROFILES;i++)
	{
		m_iRosterSelected.Set(i, 0);
	}
	m_iCampaignGame = -1;
	m_iNumEnumeratedMarines = NULL;
	m_pCampaignInfo = NULL;
}

C_ASW_Game_Resource::~C_ASW_Game_Resource()
{
	if ( g_pASWGameResource == this )
	{
		g_pASWGameResource = NULL;
	}
}

C_ASW_Objective* C_ASW_Game_Resource::GetObjective(int i)
{
	if (i<0 || i>=ASW_MAX_OBJECTIVES)
		return NULL;

	if (m_Objectives[i] == NULL)
		return NULL;

	C_BaseEntity* c = m_Objectives[i];
	return static_cast<C_ASW_Objective*>(c);
}

C_ASW_Marine_Resource* C_ASW_Game_Resource::GetMarineResource(int i)
{
	if (i<0 || i>11)
		return NULL;

	if (m_MarineResources[i] == NULL)
		return NULL;

	C_BaseEntity* c = m_MarineResources[i];
	return static_cast<C_ASW_Marine_Resource*>(c);
}

int C_ASW_Game_Resource::GetIndexFor(C_ASW_Marine_Resource* pMarineResource)
{
	for (int i=0;i<GetMaxMarineResources();i++)
	{
		if (m_MarineResources[i] == pMarineResource)
			return i;
	}
	return -1;
}

bool C_ASW_Game_Resource::IsRosterSelected(int i)
{
	if (i<0 || i>=ASW_NUM_MARINE_PROFILES)
		return false;

	return m_iRosterSelected[i] == 1;
}

bool C_ASW_Game_Resource::IsRosterReserved(int i)
{
	if (i<0 || i>=ASW_NUM_MARINE_PROFILES)
		return false;
	return m_iRosterSelected[i] == 2;
}

C_ASW_Player* C_ASW_Game_Resource::GetLeader()
{
	return dynamic_cast<C_ASW_Player*>(m_Leader.Get());
}

C_ASW_Scanner_Info* C_ASW_Game_Resource::GetScannerInfo()
{
	return dynamic_cast<C_ASW_Scanner_Info*>(m_hScannerInfo.Get());
}

C_ASW_Campaign_Save* C_ASW_Game_Resource::GetCampaignSave()
{
	return dynamic_cast<C_ASW_Campaign_Save*>(m_hCampaignSave.Get());
}

int C_ASW_Game_Resource::GetNumMarineResources()
{
	int iNum = 0;
	for (int i=0;i<ASW_MAX_MARINE_RESOURCES;i++)
	{
		if (GetMarineResource(i))
			iNum++;
	}
	return iNum;
}