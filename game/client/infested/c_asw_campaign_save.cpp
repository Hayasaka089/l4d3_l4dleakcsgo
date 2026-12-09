#include "cbase.h"
#include "c_asw_campaign_save.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

IMPLEMENT_CLIENTCLASS_DT( C_ASW_Campaign_Save, DT_ASW_Campaign_Save, CASW_Campaign_Save )
	RecvPropString(RECVINFO(m_CampaignName)),	
	RecvPropInt(RECVINFO(m_iCurrentPosition)),
	RecvPropInt(RECVINFO(m_iNumMissionsComplete)),
	RecvPropArray3( RECVINFO_ARRAY(m_MissionComplete), RecvPropInt( RECVINFO(m_MissionComplete[0]))),
	RecvPropArray3( RECVINFO_ARRAY(m_NumRetries), RecvPropInt( RECVINFO(m_NumRetries[0]))),
	
	RecvPropArray3( RECVINFO_ARRAY( m_bMarineWounded ), RecvPropBool( RECVINFO( m_bMarineWounded[0] ) ) ),
	RecvPropArray3( RECVINFO_ARRAY( m_bMarineDead ), RecvPropBool( RECVINFO( m_bMarineDead[0] ) ) ),
	
	RecvPropArray( RecvPropString( RECVINFO( m_MissionsCompleteNames[0]) ), m_MissionsCompleteNames ),
	RecvPropArray( RecvPropString( RECVINFO( m_Medals[0]) ), m_Medals ),
	RecvPropBool(RECVINFO(m_bMultiplayerGame)),
	RecvPropString(RECVINFO(m_DateTime)),	
	
	RecvPropArray3( RECVINFO_ARRAY(m_NumVotes), RecvPropInt( RECVINFO(m_NumVotes[0]))),
	RecvPropFloat( RECVINFO(m_fVoteEndTime) ),
END_RECV_TABLE()

C_ASW_Campaign_Save::C_ASW_Campaign_Save()
{
	m_iVersion = 0;
	m_CampaignName[0] = '\0';
	m_iCurrentPosition = 0;
	m_bMultiplayerGame = false;
}

C_ASW_Campaign_Save::~C_ASW_Campaign_Save()
{
}

const char* C_ASW_Campaign_Save::GetCampaignName()
{
	return m_CampaignName;
}

int C_ASW_Campaign_Save::GetRetries()
{
	if (m_iCurrentPosition <0 || m_iCurrentPosition >= ASW_MAX_MISSIONS_PER_CAMPAIGN)
		return -1;

	return m_NumRetries[m_iCurrentPosition];
}