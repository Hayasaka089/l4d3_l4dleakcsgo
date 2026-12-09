#ifndef _INCLUDED_C_ASW_MARINE_H
#define _INCLUDED_C_ASW_MARINE_H
#ifdef WIN_32
#pragma once
#endif

#include "c_ai_basenpc.h"
#include "c_asw_vphysics_npc.h"
#include "asw_playeranimstate.h"
#include "beamdraw.h"
#include "asw_shareddefs.h"
#include "ihasattributes.h"

class C_ASW_Player;
class C_ASW_Marine_Resource;
class C_ASW_Weapon;
class CFlashlightEffect;
class C_ASW_Door_Area;
class CASW_Marine_Profile;
class CSoundPatch;
class IASW_Client_Vehicle;
class CASWGenericEmitter;
class C_ASW_Remote_Turret;
class C_PointCamera;
class C_ASW_Hack;
class C_ASW_Emitter;
class C_ASW_Order_Arrow;
class C_ASW_Pickup_Weapon;
class CNewParticleEffect;

#define CASW_Remote_Turret C_ASW_Remote_Turret

class C_ASW_Marine : public C_ASW_VPhysics_NPC, public IASWPlayerAnimStateHelpers, public IHasAttributes
{
public:
	DECLARE_CLASS( C_ASW_Marine, C_ASW_VPhysics_NPC );
	DECLARE_CLIENTCLASS();
	DECLARE_PREDICTABLE();

					C_ASW_Marine();
	virtual			~C_ASW_Marine();

	virtual void	ClientThink();
	void			PostThink();	// called after moving when the marine is being inhabited
	void			Simulate();

	// camera
	virtual const QAngle& GetRenderAngles();
	virtual int DrawModel( int flags );
	virtual const QAngle& ASWEyeAngles( void );	
	virtual void BuildTransformations( CStudioHdr *pHdr, Vector *pos, Quaternion q[], const matrix3x4_t& cameraTransform, int boneMask, CBoneBitList &boneComputed );	// for left hand IK	
	Vector EyePosition(void);
	// custom render loc test for elevators
	Vector m_vecCustomRenderOrigin;
	virtual const Vector& GetRenderOrigin();
	virtual void MouseOverEntity(C_BaseEntity* pEnt, Vector vecWorldCursor);
	float m_fCameraShiftFraction;	
		
	// networking
	void NotifyShouldTransmit( ShouldTransmitState_t state );	
	virtual void UpdateClientSideAnimation();
	virtual void InitPredictable( C_BasePlayer *pOwner );
	virtual void PostDataUpdate( DataUpdateType_t updateType );
	virtual bool ShouldPredict( void );
	virtual C_BasePlayer* GetPredictionOwner();
	void OnDataChanged( DataUpdateType_t updateType );
	// prediction smoothing on elevators
	void NotePredictionError( const Vector &vDelta );
	void GetPredictionErrorSmoothingVector( Vector &vOffset );
	Vector m_vecPredictionError;
	float m_flPredictionErrorTime;
	CNetworkVar(float, m_fAIPitch);
	QAngle m_AIEyeAngles;
	Vector m_vecLastRenderedPos;	// marine position stored while drawing (since actual marine position is unreliable during CreateMove)
	bool m_bUseLastRenderedEyePosition;
	
	// ammo
	int GetTotalAmmoCount(int iAmmoIndex);
	int GetTotalAmmoCount(char *szName);
	int GetWeaponAmmoCount(int iAmmoIndex);
	int GetWeaponAmmoCount(char *szName);
	int GetNumberOfWeaponsUsingAmmo(int iAmmoType);
	bool Weapon_Switch( CBaseCombatWeapon *pWeapon, int viewmodelindex=0 );
	virtual bool Weapon_CanSwitchTo( CBaseCombatWeapon *pWeapon );

	// weapon
	virtual void FireBullets( const FireBulletsInfo_t &info );
	virtual void FireRegularBullets( const FireBulletsInfo_t &info );
	virtual void FirePenetratingBullets( const FireBulletsInfo_t &info, int iMaxPenetrate, float fPenetrateChance, int iSeedPlus, bool bAllowChange=true, Vector *pPiercingTracerEnd = NULL );
	virtual void FireBouncingBullets( const FireBulletsInfo_t &info, int iMaxBounce, int iSeedPlus=0 );
	CBaseCombatWeapon* GetLastWeaponSwitchedTo();
	EHANDLE m_hLastWeaponSwitchedTo;
	virtual CBaseCombatWeapon* ASWAnim_GetActiveWeapon();
	virtual void ProcessMuzzleFlashEvent();
	C_ASW_Weapon* GetActiveASWWeapon(void) const;
	C_ASW_Weapon* GetASWWeapon(int index);
	virtual Vector			Weapon_ShootPosition();
	int GetWeaponPositionForPickup(const char* szWeaponClass);	// returns which slot in the m_hWeapons array this pickup should go in	

	// shadow
	Vector m_ShadowDirection;
	bool GetShadowCastDirection( Vector *pDirection, ShadowType_t shadowType ) const;	
	
	// commander/inhabiting
	C_ASW_Marine_Resource* GetMarineResource();
	C_ASW_Player* GetCommander();
	bool IsInhabited();
	CNetworkHandle( C_ASW_Player, m_Commander );	
	CHandle<C_ASW_Marine_Resource> m_hMarineResource;
	CASW_Marine_Profile* GetMarineProfile();

	// scanner
	inline float GetBlipStrength() { return m_CurrentBlipStrength; }
	float m_CurrentBlipStrength;
	int m_CurrentBlipDirection;	// -1 or 1 for shrinking/growing
	float m_LastThinkTime;
	CNetworkHandle(CBaseEntity, m_hMarineFollowTarget);		// the marine we're currently ordered to follow, to be shown on the scanner

	// sound
	surfacedata_t* GetGroundSurface();
	void PlayStepSound( Vector &vecOrigin, surfacedata_t *psurface, float fvol, bool force );
	void MarineStepSound( surfacedata_t *psurface, const Vector &vecOrigin, const Vector &vecVelocity );
	void DoWaterRipples();

	// animation
	bool IsAnimatingReload();	// are we currently playing our reload anim?
	void FireEvent( const Vector& origin, const QAngle& angles, int event, const char *options );
	IASWPlayerAnimState *m_PlayerAnimState;
	void DoAnimationEvent( PlayerAnimEvent_t event );
	virtual bool ASWAnim_CanMove();

	// movement
	void AvoidPhysicsProps( CUserCmd *pCmd );
	void PhysicsSimulate(void);
	float GetStopTime() { return m_fStopMarineTime; }
	void SetStopTime(float fTime) { m_fStopMarineTime = fTime; }
	float m_fStopMarineTime;
	float MaxSpeed();
	virtual void					EstimateAbsVelocity( Vector& vel );	// asw made virtual
	int m_nOldButtons;
	CNetworkVar(bool, m_bPreventMovement);

	// Texture names and surface data, used by CASW_MarineGameMovement
	int				m_surfaceProps;
	surfacedata_t*	m_pSurfaceData;
	float			m_surfaceFriction;
	char			m_chTextureType;
	char			m_chPreviousTextureType;	// Separate from m_chTextureType. This is cleared if the player's not on the ground.

	// orders
	CNetworkVar(int, m_ASWOrders);
	ASW_Orders GetASWOrders() { return (ASW_Orders) m_ASWOrders.Get(); }
	CHandle<C_ASW_Order_Arrow> m_hOrderArrow;

	// flashlight	
	void UpdateFlashlight();
	void CreateLightEffects();	
	CFlashlightEffect *m_pFlashlight;	// projector flashlight
	void ReleaseFlashlightBeam();		// release beam flashlight
	Beam_t	*m_pFlashlightBeam;
	dlight_t* m_pFlashlightDLight;

	// hacking
	bool m_bHacking;
	CNetworkHandle( C_ASW_Hack, m_hCurrentHack );
	bool IsUsingComputerOrButtonPanel();

	// gun effects
	void CreateWeaponEmitters();
	void DoMuzzleFlash();
	void DoImpactEffect( trace_t &tr, int nDamageType );
	void MakeTracer( const Vector &vecTracerSrc, const trace_t &tr, int iTracerType );
	void MakeUnattachedTracer( const Vector &vecTracerSrc, const trace_t &tr, int iTracerType );
	// flamer
	CSmartPtr<CASWGenericEmitter> m_hFlameEmitter;
	CSmartPtr<CASWGenericEmitter> m_hFlameStreamEmitter;	
	void StartFlamerLoop();
	void StopFlamerLoop();
	bool bPlayingFlamerSound;
	float m_fFlameTime;	
	CSoundPatch* m_pFlamerLoopSound;
	// fire extinguisher
	CSmartPtr<CASWGenericEmitter> m_hFireExtinguisherEmitter;	
	void StartFireExtinguisherLoop();
	void StopFireExtinguisherLoop();
	bool bPlayingFireExtinguisherSound;
	float m_fFireExtinguisherTime;
	CSoundPatch* m_pFireExtinguisherLoopSound;

	// health related
	void CreateHealEmitter();
	CSmartPtr<CASWGenericEmitter> m_hHealEmitter;
	CNetworkVar(bool, m_bSlowHeal);
	bool IsInfested();
	void UpdateHeartbeat();
	float m_fNextHeartbeat;	// time for the next heartbeat sound effect
	virtual int	GetHealth() const { return m_iHealth; }
	CNetworkVar(float, m_fFFGuardTime);	// if set, marine cannot fire any weapons for a certain amount of time
	int GetMaxHealth( void ) const { return m_iMaxHealth; }
	int  m_iMaxHealth;
	CNetworkVar(bool, m_bOnFire);
	bool m_bClientOnFire;
	CUtlReference<CNewParticleEffect> m_pBurningEffect;
	void UpdateFireEmitters();
	virtual void UpdateOnRemove();
	virtual bool TestHitboxes( const Ray_t &ray, unsigned int fContentsMask, trace_t& tr );
	CNetworkVar(float, m_fInfestedTime);	// how many seconds of infestation we have left
	void TickRedName(float delta);
	float m_fRedNamePulse;	// from 0 to 1, how red the marine's name should appear on the HUD for medics
	bool m_bRedNamePulseUp;
	virtual void ImpactTrace( trace_t *pTrace, int iDamageType, char *pCustomImpactName );
	C_BaseAnimating* BecomeRagdollOnClient();

	// snow
	//CSmartPtr<CASWGenericEmitter> m_hSnowEmitter;

	// using entities over time
	CNetworkHandle( C_BaseEntity, m_hUsingEntity );	// if set, marine will face this object
	const Vector& GetFacingPoint();
	void SetFacingPoint(const Vector &vec, float fDuration);
	Vector m_vecFacingPoint, m_vecFacingPointFromServer;
	float m_fStopFacingPointTime;

	// emote system
	void TickEmotes(float d);
	bool TickEmote(float d, bool bEmote, bool& bClientEmote, float& fEmoteTime);
	CNetworkVar(bool, bEmoteMedic);
	CNetworkVar(bool, bEmoteAmmo);
	CNetworkVar(bool, bEmoteSmile);
	CNetworkVar(bool, bEmoteStop);
	CNetworkVar(bool, bEmoteGo);
	CNetworkVar(bool, bEmoteExclaim);
	CNetworkVar(bool, bEmoteAnimeSmile);
	CNetworkVar(bool, bEmoteQuestion);
	bool bClientEmoteMedic, bClientEmoteAmmo, bClientEmoteSmile, bClientEmoteStop,
		bClientEmoteGo, bClientEmoteExclaim, bClientEmoteAnimeSmile, bClientEmoteQuestion;
	float fEmoteMedicTime, fEmoteAmmoTime, fEmoteSmileTime, fEmoteStopTime,
		fEmoteGoTime, fEmoteExclaimTime, fEmoteAnimeSmileTime, fEmoteQuestionTime;

	// driving
	IASW_Client_Vehicle* GetASWVehicle();
	IASW_Client_Vehicle* GetClientsideVehicle() { return m_pClientsideVehicle; }
	bool m_bHasClientsideVehicle;
	void SetClientsideVehicle(IASW_Client_Vehicle* pVehicle);
	bool IsDriving() { return m_bDriving; }
	bool IsInVehicle() { return m_bIsInVehicle; }
	CNetworkHandle( CBaseEntity, m_hASWVehicle );
	IASW_Client_Vehicle* m_pClientsideVehicle;
	bool m_bDriving;
	bool m_bIsInVehicle;

	// controlling a turret
	bool IsControllingTurret();
	C_ASW_Remote_Turret* GetRemoteTurret();
	CNetworkHandle( C_ASW_Remote_Turret, m_hRemoteTurret );

	// knocked out
	bool m_bKnockedOut;

	// poisoned
	void SetPoisoned(float f);	// makes the marine poisoned
	float m_fPoison;

	// for smooth turning of the marine
	float m_fLastTurningYaw;

	// melee
	void SetKickTime(float fTime);
	float m_fNextMeleeTime;

	// shoulder cone
	virtual void CreateShoulderCone();
	EHANDLE m_hShoulderCone;

public:
	// IHasAttributes
	CAttributeManager		*GetAttributeManager( void ) { return &m_AttributeManager; }
	CAttributeContainer		*GetAttributeContainer( void ) { return NULL; }
	CBaseEntity				*GetAttributeOwner( void ) { return NULL; }

protected:
	CNetworkVarEmbedded(	CAttributeManager, m_AttributeManager );

private:
	C_ASW_Marine( const C_ASW_Marine & ); // not defined, not accessible
	float m_fLastYawHack, m_fLastPitchHack;
	bool m_bStepSideLeft;

	CUtlVector<EHANDLE>	m_TouchingDoors;
};

#endif // _INCLUDED_C_ASW_MARINE_H