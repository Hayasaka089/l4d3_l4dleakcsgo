#ifndef C_ASW_PLAYER_H
#define C_ASW_PLAYER_H
#ifdef _WIN32
#pragma once
#endif


#include "asw_playeranimstate.h"
#include "c_baseplayer.h"
#include "asw_shareddefs.h"
#include "c_asw_playerlocaldata.h"
#include "baseparticleentity.h"
#include "asw_info_message_shared.h"
#include <vgui_controls/phandle.h>

class C_ASW_Game_Resource;

namespace vgui
{
	class Frame;
};

class C_ASW_Marine;
class IASW_Client_Vehicle;
class C_ASW_PointCamera;
class C_ASW_Voting_Missions;
class C_ASW_Marine_Resource;
class CASW_Map_Builder;

class C_ASW_Player : public C_BasePlayer, public IASWPlayerAnimStateHelpers
{
public:
	DECLARE_CLASS( C_ASW_Player, C_BasePlayer );
	DECLARE_CLIENTCLASS();
	DECLARE_PREDICTABLE();
	DECLARE_INTERPOLATION();

	C_ASW_Player();
	virtual ~C_ASW_Player();
	virtual void Precache();
	virtual void UpdateOnRemove();

	static C_ASW_Player* GetLocalASWPlayer();

	virtual const QAngle& GetRenderAngles();
	virtual void UpdateClientSideAnimation();
	virtual void PostDataUpdate( DataUpdateType_t updateType );
	void DriveMarineMovement( CUserCmd *ucmd, IMoveHelper *moveHelper );
	virtual void AvoidPhysicsProps( CUserCmd *pCmd );
	virtual Vector EyePosition(void);
	virtual Vector	EarPosition( void ) const;
	Vector m_vecLastMarineOrigin; 	// remember last known position to keep camera there when gibbing
	virtual void SetMouseOverHighlightEntity(C_BaseEntity* pEnt);
	virtual C_BaseEntity* GetMouseOverEntity();
	Vector& GetWorldCursor();
	void ProcessHighlightEntity();
	virtual void SmoothCameraZ(Vector &CameraPos);		// smooth the Z motion of the camera;
	virtual void SmoothCameraYaw(float &yaw);	// smooth the yaw angle of the camera when controlling a vehicle
	virtual void SmoothTurningYaw(float &yaw);	// smooth the yaw angle of our current marine
	virtual bool SmoothMarineChangeCamera(Vector &CameraPos);	// slide the camera from one marine to another when we change
	virtual float ASW_ClampYaw( float yawSpeedPerSec, float current, float target, float time );		
	void SmoothAimingFloorZ(float &FloorZ);
	virtual const QAngle& GetPunchAngle() { return vec3_angle; }
	virtual fogparams_t		*GetFogParams( void );

	float m_fLastFloorZ;
	CHandle<C_ASW_Marine> m_hLastMarine;
	CHandle<C_ASW_Marine> m_hLastTurningMarine;	
	CHandle<C_ASW_Marine> m_hLastAimingFloorZMarine;
	float m_fLastVehicleYaw;
	bool m_bLastInVehicle;
	float m_fMarineChangeSmooth;
	Vector m_vecMarineChangeCameraPos;
	float m_fCameraShiftFraction;	// stores the last camera fraction calculated when we had a marine

	// storing camera position
	Vector m_vecLastCameraPosition;
	QAngle m_angLastCameraAngle;
	int m_LastCameraLocationFrame;
	
	// briefing
	void LaunchBriefingFrame();
	void LaunchCampaignFrame();
	void LaunchOutroFrame();
	void LaunchMissionCompleteFrame(bool bSuccess);
	void CloseBriefingFrame();
	
	// contacting the server for briefing stuff
	void StartReady();	// player is ready to start the mission
	virtual void RosterSelectMarine(int index);
	virtual void RosterDeselectMarine(int iProfileIndex);	
	virtual void LoadoutSelectEquip(int iMarineIndex, int iInvSlot, int iEquipIndex);
	virtual void LoadoutSendStored(C_ASW_Marine_Resource *pMR);
	virtual void RosterSpendSkillPoint(int iProfileIndex, int iSkillIndex);

	// campaign
	virtual void CampaignLaunchMission(int iTargetMission);
	virtual void NextCampaignMission(int iTargetMission);
	virtual void CampaignSaveAndShow();
	void LaunchCredits();
	void LaunchCainMail();	// cain mail message to show in outro

	virtual void PreThink( void );
	virtual void ClientThink();
	virtual void OnDataChanged( DataUpdateType_t updateType );
	void MarinePerformClientSideObstacleAvoidance( float flFrameTime, CUserCmd *pCmd );
	void MarineStopMoveIfBlocked(float flFrameTime, CUserCmd *pCmd, C_ASW_Marine* pMarine);
	virtual bool	CreateMove( float flInputSampleTime, CUserCmd *pCmd );

	virtual bool				ShouldDraw();

	// inventory stuff
	void ActivateInventoryItem(int slot);
	bool ShouldAutoReload();

// Called by shared code.
public:
	void ItemPostFrame();

	void DoAnimationEvent( PlayerAnimEvent_t event );

	IPlayerAnimState *m_PlayerAnimState;
	
	virtual const QAngle &EyeAngles();		// Direction of eyes
	virtual const QAngle& EyeAnglesWithCursorRoll();
	QAngle	m_angEyeAngles;
	CInterpolatedVar< QAngle >	m_iv_angEyeAngles;
	CNetworkHandle( C_ASW_Marine, m_hMarine );    // our currently controlled marine
	CNetworkHandle( C_ASW_Marine, m_hSpectatingMarine );    // the marine we're spectating when dead
	C_BaseEntity* GetHighlightEntity();
	EHANDLE m_hHighlightEntity;

	C_ASW_Marine* GetMarine();
	C_ASW_Marine* GetSpectatingMarine();
	bool HasLiveMarines();

	// anim state helper
	CBaseCombatWeapon* ASWAnim_GetActiveWeapon();
	bool ASWAnim_CanMove();

	virtual Vector GetAutoaimVectorForMarine( C_ASW_Marine* marine, float flDelta, float flNearMissDelta  );

	// searches for nearby entities that we can use (pickups, buttons, etc)
	virtual void PlayerUse();
	virtual void FindUseEntities();
	int FindUseEntitySlot(CBaseEntity *pEnt);
	void SortUsePair(int index);
	int GetUsePriority(CBaseEntity* pEnt);
	//void SendUseIconMessage(int UseEntityIndex, int UseIconType);	// send a client cmd to the server
	CBaseEntity* GetUseEntity(int i) { return m_hUseEntities[i].Get(); }
	int GetNumUseEntities() { return m_iUseEntities; }
	EHANDLE m_hUseEntities[3];
	int m_iUseEntities;

	// the HUD fills in these arrays based on the use entities above
	EHANDLE UseIconTarget[3];

	void ASWSelectWeapon(C_BaseCombatWeapon* pWeapon, int subtype);	// for switching weapons on the current marine

	// viewing info messages
	void ShowPreviousInfoMessage(C_ASW_Info_Message *pMessage);
	void ShowMessageLog();
	CNetworkHandle(C_ASW_Info_Message, m_pCurrentInfoMessage);	

	virtual void SetAnimation( PLAYER_ANIM playerAnim );

	ConVar* m_pHostTimeScale;

	virtual void MouseOverEntity();
	virtual void OnMissionRestart();
	float GetLastRestartTime() { return m_fLastRestartTime; }
	float m_fLastRestartTime;
	virtual void RequestMissionRestart();	// sends the server a request to restart the mission

	virtual void RequestSkillUp();
	virtual void RequestSkillDown();

	virtual void SendBlipSpeech(int iMarine);
	
	void CreateStimCamera();
	C_ASW_PointCamera* GetStimCam() { return m_pStimCam; }
	C_ASW_PointCamera* m_pStimCam;
	float m_fStimYaw;
	bool m_bPlayingSingleBreathSound, m_bStartedStimMusic;
	void StopStimSound();

	virtual CBaseEntity		*GetSoundscapeListener();
	
	// hacking
	virtual void SelectHackOption(int iHackOption);
	virtual void StopUsing();	// stop using a computer
	virtual void SelectTumbler(int iTumblerImpulse);	// sending impulse command to flip tumblers

	C_ASW_Marine* FindMarineToHoldOrder(const Vector &pos);
	C_ASW_Marine* FindMarineToFollowOrder(const Vector &pos);
	
	CNetworkHandle(C_ASW_Marine, m_hOrderingMarine);

	// voting
	CNetworkVar(int, m_iLeaderVoteIndex);	// entindex of the player we want to be leader
	CNetworkVar(int, m_iKickVoteIndex);		// entindex of the player we want to be kicked

	// music	
	void StartStimMusic();
	void StopStimMusic(bool bInstantly = false);
	void ClearStimMusic();
	CSoundPatch		*m_pStimMusic;

	C_ASWPlayerLocalData		m_ASWLocal;

	// Walking
	void StartWalking( void );
	void StopWalking( void );
	bool IsWalking( void ) { return m_fIsWalking; }
	void HandleSpeedChanges( void );
	bool m_fIsWalking;

	float m_fMapGenerationProgress;		// how far this player is through generating their local copy of the next random map

private:	
	bool m_bCheckedLevel;	// have we checked the level name to see if this is a tutorial yet?
	float m_fNextThinkPushAway;
	bool m_bGuidingMarine;	// are we overriding the player's movement direction to guide him around an NPC?
	Vector m_vecGuiding;
	CNetworkHandle(C_ASW_Voting_Missions, m_hVotingMissions);		
	float	m_flStepSoundTime;

	void UpdateLocalMarineGlow();
	dlight_t* m_pLocalMarineGlow;

	C_ASW_Player( const C_ASW_Player & );
};

inline C_ASW_Player* ToASW_Player( CBasePlayer *pPlayer )
{
	if (!pPlayer)
		return NULL;
	Assert( dynamic_cast< C_ASW_Player* >( pPlayer ) != NULL );
	return static_cast< C_ASW_Player* >( pPlayer );
}


#endif // C_ASW_PLAYER_H
