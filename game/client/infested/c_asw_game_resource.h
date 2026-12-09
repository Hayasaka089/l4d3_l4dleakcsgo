#ifndef C_ASW_GAME_RESOURCE_H
#define C_ASW_GAME_RESOURCE_H
#pragma once

#include "c_baseentity.h"	
#include "asw_shareddefs.h"
#include "asw_marine_profile.h"

class C_ASW_Objective;
class C_ASW_Marine_Resource;
class C_ASW_Marine;
class C_ASW_Player;
class C_ASW_Scanner_Info;
class CASW_Campaign_Info;
class C_ASW_Campaign_Save;
class CASW_Marine_Profile;

// This entity networks various information about the game
//   such as list of selected marines, which player is leader, marine skills, etc.

class C_ASW_Game_Resource : public C_BaseEntity
{
public:
	DECLARE_CLASS( C_ASW_Game_Resource, C_BaseEntity );
	DECLARE_CLIENTCLASS();

					C_ASW_Game_Resource();
	virtual			~C_ASW_Game_Resource();

	CNetworkArray( EHANDLE, m_MarineResources, ASW_MAX_MARINE_RESOURCES );
	CNetworkArray( EHANDLE, m_Objectives, ASW_MAX_OBJECTIVES );
	CNetworkArray( int, m_iRosterSelected, ASW_NUM_MARINE_PROFILES);
	CNetworkVar( bool, m_bOneMarineEach );
	CNetworkVar( int, m_iMaxMarines );

	// which player is the leader
	CNetworkHandle (C_ASW_Player, m_Leader);
	CNetworkVar(int, m_iLeaderIndex);
	CNetworkArray( bool, m_bPlayerReady, ASW_MAX_READY_PLAYERS );
	bool IsPlayerReady(C_ASW_Player *pPlayer);
	bool IsPlayerReady(int iPlayerEntIndex);

	C_ASW_Scanner_Info* GetScannerInfo();
	CNetworkHandle (C_ASW_Scanner_Info, m_hScannerInfo);
		
	int IsCampaignGame() { return m_iCampaignGame; }
	CNetworkVar(int, m_iCampaignGame);	// is this a campaign game?  -1 = unknown, 0 = single mission, 1 = campaign

	C_ASW_Objective* GetObjective(int i);
	C_ASW_Marine_Resource* GetMarineResource(int i);
	int GetIndexFor(C_ASW_Marine_Resource* pMarineResource);
	bool IsRosterSelected(int i);
	bool IsRosterReserved(int i);
	bool AtLeastOneMarine();	// is at least one marine selected?

	int GetMaxMarineResources() { return ASW_MAX_MARINE_RESOURCES; }
	int GetNumMarines(C_ASW_Player *pPlayer, bool bAliveOnly=false);	// returns how many marines this player has selected
	C_ASW_Player* GetLeader();
	int GetLeaderEntIndex() { return m_iLeaderIndex; }
	int GetNumMarineResources();

	C_ASW_Campaign_Save* GetCampaignSave();
	CNetworkHandle(C_ASW_Campaign_Save, m_hCampaignSave);

	bool AreAllOtherPlayersReady(int iPlayerEntIndex);
	
	// skills
	int GetMarineSkill(CASW_Marine_Profile *pProfile, int iSkill);
	int GetMarineSkill(int iProfileIndex, int iSkill);
	int GetMarineSkill(C_ASW_Marine_Resource *m, int iSkill);
	int GetMaxSkillPoints(CASW_Marine_Profile* pProfile, int iSkillIndex);
	CNetworkArray(int, m_iSkillClass1, ASW_NUM_MARINE_PROFILES);
	CNetworkArray(int, m_iSkillClass2, ASW_NUM_MARINE_PROFILES);
	CNetworkArray(int, m_iSkillClass3, ASW_NUM_MARINE_PROFILES);
	CNetworkArray(int, m_iSkillAccuracy, ASW_NUM_MARINE_PROFILES);
	CNetworkArray(int, m_iSkillGrenades, ASW_NUM_MARINE_PROFILES);
	CNetworkArray(int, m_iSkillHealth, ASW_NUM_MARINE_PROFILES);
	CNetworkArray(int, m_iSkillMelee, ASW_NUM_MARINE_PROFILES);
	CNetworkArray(int, m_iSkillReloading, ASW_NUM_MARINE_PROFILES);
	CNetworkArray(int, m_iSkillAgility, ASW_NUM_MARINE_PROFILES);
	CNetworkArray(int, m_iSkillSpare, ASW_NUM_MARINE_PROFILES);

	int m_iKickVotes[ASW_MAX_READY_PLAYERS];
	int m_iLeaderVotes[ASW_MAX_READY_PLAYERS];

	// player medals
	char	m_iszPlayerMedals[ ASW_MAX_READY_PLAYERS ][255];

	// returns count of all marines in these bounds;
	int EnumerateMarinesInBox(Vector &mins, Vector &maxs);	
	C_ASW_Marine* EnumeratedMarine(int i);
	C_ASW_Marine* m_pEnumeratedMarines[12];
	int m_iNumEnumeratedMarines;

	CASW_Campaign_Info* m_pCampaignInfo;

	// money
	int  GetMoney() { return m_iMoney; }
	CNetworkVar( int, m_iMoney );

	// map generation progress
	float m_fMapGenerationProgress;
	char	m_szMapGenerationStatus[ 128 ];
	int m_iRandomMapSeed;							// if set clients, will begin generating a random map based on this seed

	// data for dynamic marine profiles
	CNetworkArray(bool, m_bDynamicProfileInUse, ASW_NUM_DYNAMIC_PROFILES);
	char	m_DynamicProfileShortName[ ASW_NUM_DYNAMIC_PROFILES ][255];
	CNetworkArray(bool, m_bDynamicProfileFemale, ASW_NUM_DYNAMIC_PROFILES);
	char	m_DynamicProfileModelName[ ASW_NUM_DYNAMIC_PROFILES ][255];
	CNetworkArray(int, m_iDynamicProfileSkin, ASW_NUM_DYNAMIC_PROFILES);
	char	m_DynamicProfilePortraitName[ ASW_NUM_DYNAMIC_PROFILES ][255];
	CNetworkArray(bool, m_bDynamicProfileTech, ASW_NUM_DYNAMIC_PROFILES);	
	CNetworkArray(bool, m_bDynamicProfileFirstAid, ASW_NUM_DYNAMIC_PROFILES);	
	CNetworkArray(bool, m_bDynamicProfileSpecialWeapons, ASW_NUM_DYNAMIC_PROFILES);	
	CNetworkArray(bool, m_bDynamicProfileSapper, ASW_NUM_DYNAMIC_PROFILES);	
	CNetworkArray(int, m_iDynamicProfileVoiceType, ASW_NUM_DYNAMIC_PROFILES);
	CNetworkArray(int, m_iDynamicProfilePersistentID, ASW_NUM_DYNAMIC_PROFILES);
		
private:
	C_ASW_Game_Resource( const C_ASW_Game_Resource & ); // not defined, not accessible
};

extern C_ASW_Game_Resource *g_pASWGameResource;

inline C_ASW_Game_Resource* ASWGameResource()
{
	return g_pASWGameResource;
}

#endif /* C_ASW_GAME_RESOURCE_H */
