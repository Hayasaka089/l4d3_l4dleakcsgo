#ifndef ASW_MARINE_H
#define ASW_MARINE_H
#pragma once

#include "asw_vphysics_npc.h"
#include "asw_playeranimstate.h"
#include "asw_shareddefs.h"
#include "ihasattributes.h"

class CASW_Player;
class CASW_Marine_Resource;
class CASW_Marine_Profile;
class CASW_Weapon;
class CASW_MarineSpeech;
class CASW_SimpleAI;
class CASW_Pickup;
class CASW_Pickup_Weapon;
class CASW_Alien;
class CMoveData;
class IASW_Vehicle;
class CASW_Remote_Turret;
class CRagdollProp;
class CASW_Hack;
class CBeam;

class CASW_Marine : public CASW_VPhysics_NPC, public IASWPlayerAnimStateHelpers, public IHasAttributes
{
public:
	DECLARE_CLASS( CASW_Marine, CASW_VPhysics_NPC );
	DECLARE_SERVERCLASS();
	DECLARE_DATADESC();
	DEFINE_CUSTOM_AI;

	CASW_Marine();
	virtual ~CASW_Marine();

	virtual void Precache();
	virtual void PrecacheSpeech();
	
	void	Spawn( void );
	void	SetModelFromProfile();
	void	SelectModelFromProfile();
	void	SelectModel();
	
	CAI_Senses *CreateSenses();

	// Thinking
	virtual void Think(void);
	void PostThink();	
	virtual void ASWThinkEffects();
	
	// Networking
	virtual int ShouldTransmit( const CCheckTransmitInfo *pInfo );
	virtual int	UpdateTransmitState();	
	void SetTransmit( CCheckTransmitInfo *pInfo, bool bAlways );

	// Camera
	virtual const QAngle& ASWEyeAngles( void );
	Vector EyePosition(void);	
	float m_fCameraShiftFraction;

	// Classification
	Class_T	Classify( void );
	virtual bool IsPlayerAlly( CBasePlayer *pPlayer );

	// Animation
	IASWPlayerAnimState *m_PlayerAnimState;
	void DoAnimationEvent( PlayerAnimEvent_t event );
	void DoAnimationEventToAll( PlayerAnimEvent_t event );
	void HandleAnimEvent( animevent_t *pEvent );
	
	// Marine resource
	void SetMarineResource(CASW_Marine_Resource *pMR);
	CASW_Marine_Resource* GetMarineResource() const;
	CASW_Marine_Profile* GetMarineProfile();
	EHANDLE m_MarineResource;

	// Commander/Inhabiting	
	void SetCommander(CASW_Player *player);		// sets which player commands this marine
	CASW_Player* GetCommander();
	bool IsInhabited();
	void SetInhabited(bool bInhabited);
	void InhabitedBy(CASW_Player *player);		// called when a player takes direct control of this marine
	void UninhabitedBy(CASW_Player *player);	// called when a player stops direct control of this marine	
	CNetworkHandle (CASW_Player, m_Commander); 	// the player in charge of this marine
	void SetInitialCommander(CASW_Player *player);
	char m_szInitialCommanderNetworkID[64];		// ASWNetworkID of the first commander for this marine in this mission

	// Alien related
	bool IsAlienNear();	// is an alien nearby? (used by speech to know if we should shout urgent lines)
	void HurtAlien(CBaseEntity *pAlien, const CTakeDamageInfo &info);
	void HurtJunkItem(CBaseEntity *pAlien, const CTakeDamageInfo &info);
	float m_fMadFiringCounter;
	static float s_fNextMadFiringChatter;
	float m_fNextAlienWalkDamage;	// timer for pain from walking on aliens

	// Sound
	CASW_MarineSpeech* GetMarineSpeech() { return m_MarineSpeech; }		
	CASW_MarineSpeech* m_MarineSpeech;
	float m_fLastStillTime;
	float m_fIdleChatterDelay;
	static float s_fNextIdleChatterTime;	// team next chatter time
	
	// Light related
	void FlashlightTurnOn();
	void FlashlightTurnOff();
	void FlashlightToggle();
	bool HasFlashlight();

	// Movement
	// these stop movement, doesn't actually do anything here on the server! but used for melee anims to keep in sync.
	float GetStopTime() { return m_fStopMarineTime; }
	void SetStopTime(float fTime) { m_fStopMarineTime = fTime; }
	CNetworkVar(float, m_fStopMarineTime);
	virtual bool ASWAnim_CanMove();
	virtual float MaxSpeed();
	void AvoidPhysicsProps( CUserCmd *pCmd );
	void    PhysicsSimulate( void );		
	virtual void InhabitedPhysicsSimulate();
	int m_nOldButtons;
	virtual bool ShouldPlayerAvoid( void );
	virtual float GetIdealSpeed() const;
	float m_fCachedIdealSpeed;
	virtual float GetIdealAccel( ) const;
	virtual float MaxYawSpeed( void );
	float	m_fLastStuckTime;	// gets set when we're stuck (used to turn on our phys shadow to push away phys objects)
	CNetworkVar(bool, m_bPreventMovement);	// if true, the player will send zeroed movement commands (used by queen tentacles)
	virtual void SetPlayerAvoidState();
	virtual unsigned int PhysicsSolidMaskForEntity() const;

	// Texture names and surface data, used by CASW_MarineGameMovement
	int				m_surfaceProps;
	surfacedata_t*	m_pSurfaceData;
	float			m_surfaceFriction;
	char			m_chTextureType;
	char			m_chPreviousTextureType;	// Separate from m_chTextureType. This is cleared if the player's not on the ground.

	// melee
	void PhysicsShove();
	void SetKickTime(float fTime);
	void DoKickEffect();
	virtual CBaseEntity		*CheckTraceHullAttack( const Vector &vStart, const Vector &vEnd, const Vector &mins, const Vector &maxs, int iDamage, int iDmgType, float flForceScale = 1.0f, bool bDamageAnyNPC = false );
	virtual CBaseEntity		*CheckTraceHullAttack( float flDist, const Vector &mins, const Vector &maxs, int iDamage, int iDmgType, float forceScale = 1.0f, bool bDamageAnyNPC = false );
	float m_fKickTime;
	CNetworkVar(float, m_fNextMeleeTime);
	int GetAlienMeleeFlinch();
	
	// Custom conditions, schedules and tasks
	enum
	{
		COND_ASW_NEW_ORDERS = BaseClass::NEXT_CONDITION,
		COND_ASW_BEGIN_RAPPEL,
		NEXT_CONDITION,

		SCHED_ASW_HOLD_POSITION = BaseClass::NEXT_SCHEDULE,
		SCHED_ASW_RANGE_ATTACK1,
		SCHED_ASW_USING_OVER_TIME,
		SCHED_ASW_OVERKILL_SHOOT,
		SCHED_ASW_MOVE_TO_ORDER_POS,
		SCHED_ASW_FOLLOW_MOVE,
		SCHED_ASW_FOLLOW_WAIT,
		SCHED_ASW_FOLLOW_BACK_OFF,
		SCHED_ASW_RAPPEL_WAIT,
		SCHED_ASW_RAPPEL,
		SCHED_ASW_CLEAR_RAPPEL_POINT, // Get out of the way for the next guy		
		NEXT_SCHEDULE,

		TASK_ASW_TRACK_AND_FIRE = BaseClass::NEXT_TASK,		
		TASK_ASW_FACE_HOLDING_YAW,
		TASK_ASW_FACE_USING_ITEM,
		TASK_ASW_FACE_ENEMY_WITH_ERROR,
		TASK_ASW_OVERKILL_SHOOT,
		TASK_ASW_GET_PATH_TO_ORDER_POS,
		TASK_ASW_GET_PATH_TO_FOLLOW_TARGET,
		TASK_ASW_FACE_RANDOM_WAIT,
		TASK_ASW_GET_BACK_OFF_PATH,
		TASK_ASW_WAIT_FOR_FOLLOW_MOVEMENT,
		TASK_ASW_CHATTER_CONFIRM,
		TASK_ASW_RAPPEL,
		TASK_ASW_HIT_GROUND,
		TASK_ASW_ORDER_TO_DEPLOY_SPOT,
		NEXT_TASK,
	};

	// asw schedule stuff
	virtual int SelectSchedule();
	virtual int SelectFollowSchedule();
	virtual int TranslateSchedule( int scheduleType );
	virtual void RunTaskRangeAttack1( const Task_t *pTask );
	virtual void StartTaskRangeAttack1( const Task_t *pTask );
	virtual void RunTask( const Task_t *pTask );
	virtual void StartTask(const Task_t *pTask);
	virtual void UpdateEfficiency( bool bInPVS );
	
	// orders and holding position	
	virtual bool OverrideMoveFacing( const AILocalMoveGoal_t &move, float flInterval );
	float GetHoldingYaw() { return m_fHoldingYaw; }
	float m_fHoldingYaw;
	CNetworkVar(int, m_ASWOrders);
	ASW_Orders GetASWOrders() { return (ASW_Orders) m_ASWOrders.Get(); }
	void SetASWOrders(ASW_Orders NewOrders, float fHoldingYaw=-1, const Vector *pOrderPos=NULL);
	void OrdersFromPlayer(CASW_Player* pPlayer, ASW_Orders NewOrders, CBaseEntity *pMarine, bool bChatter, float fHoldingYaw=-1, Vector *pVecOrderPos = NULL);	// called by the player when ordering this marine about	
	virtual bool CreateBehaviors();
	CNetworkHandle(CBaseEntity, m_hMarineFollowTarget);   // the marine we're currently ordered to follow, to be shown on the scanner and used by custom follow code
	void ProjectBeam( const Vector &vecStart, const Vector &vecDir, int width, int brightness, float duration );
	void Scan();
	float m_flTimeNextScanPing;
	Vector m_vecMoveToOrderPos;
	bool m_bDoneOrderChatter;
	CASW_Marine* TooCloseToAnotherMarine();	// returns a marine we're standing too close to
	const Vector& GetFollowPosition();
	bool NeedToFollowMove();
	float m_fRandomFacing;
	float m_fNewRandomFacingTime;
			
	// Hacking
	CNetworkVar( bool,  m_bHacking );			// is this marine currently hacking a button panel or computer?
	CNetworkHandle( CASW_Hack, m_hCurrentHack );		// the current hack object (not the computer console itself) we're hacking

	// ammo
	bool CarryingAGunThatUsesAmmo( int iAmmoIndex);
	virtual int	GiveAmmo( int iCount, int iAmmoIndex, bool bSuppressSound = false );
	virtual int	GiveAmmoToAmmoBag( int iCount, int iAmmoIndex, bool bSuppressSound = false );
	void Weapon_Equip( CBaseCombatWeapon *pWeapon );
	void Weapon_Equip_In_Index( CBaseCombatWeapon *pWeapon, int index );	// like weapon_equip, but tries to put the weapon in the specific index
	void Weapon_Equip_Post( CBaseCombatWeapon *pWeapon);
	int GetNumberOfWeaponsUsingAmmo(int iAmmoType);
	virtual void TookAmmoPickup( const char *szAmmoType );
	int GetTotalAmmoCount(int iAmmoIndex);
	int GetTotalAmmoCount(char *szName);
	int GetWeaponAmmoCount(int iAmmoIndex);
	int GetWeaponAmmoCount(char *szName);
	void ThrowAmmo(int iInventorySlot, int iTargetMarine, int iAmmoType);	 // throwing ammo from the ammo bag
	bool CheckAutoWeaponSwitch();	// AI switching weapons automatically if hurt while using a non-offensive weapon
	int m_iHurtWithoutOffensiveWeapon;	// tracks how many times the AI marine's been hurt without a weapon selected
	virtual void OnOutOfAmmo(bool bChatter);

	// weapons
	virtual bool Weapon_Switch( CBaseCombatWeapon *pWeapon, int viewmodelindex=0 ) ;
	virtual bool Weapon_CanSwitchTo( CBaseCombatWeapon *pWeapon );
	CASW_Weapon* GetASWWeapon(int index);	
	int GetWeaponPositionForPickup(const char* szWeaponClass);	// returns which slot in the m_hWeapons array this pickup should go in
	bool TakeWeaponPickup(CASW_Weapon* pWeapon);
	bool TakeWeaponPickup(CASW_Pickup_Weapon* pPickup);				// takes a weapon	
	bool DropWeapon(int iWeaponIndex, bool bNoSwap = false);		// drops the weapon on the ground as a weapon pickup
	bool DropWeapon(CASW_Weapon* pWeapon, bool bNoSwap, const Vector *pvecTarget=NULL, const Vector *pVelocity=NULL);
	virtual void Weapon_Drop( CBaseCombatWeapon *pWeapon, const Vector *pvecTarget /* = NULL */, const Vector *pVelocity /* = NULL */ );	// HL version	
	virtual CBaseCombatWeapon* ASWAnim_GetActiveWeapon();
	CASW_Weapon* GetActiveASWWeapon( void ) const;	
	virtual Vector Weapon_ShootPosition();
	virtual void FireBullets( const FireBulletsInfo_t &info );
	virtual void FireRegularBullets( const FireBulletsInfo_t &info );
	virtual void FirePenetratingBullets( const FireBulletsInfo_t &info, int iMaxPenetrate, float fPenetrateChance, int iSeedPlus, bool bAllowChange=true, Vector *pPiercingTracerEnd=NULL );
	virtual void FireBouncingBullets( const FireBulletsInfo_t &info, int iMaxBounce, int iSeedPlus=0 );
	CBaseCombatWeapon* GetLastWeaponSwitchedTo();
	EHANDLE m_hLastWeaponSwitchedTo;
	float m_fStartedFiringTime;
	virtual void AimGun();
	float m_fLastShotAlienTime;
	float m_fLastShotJunkTime;
	virtual void DoMuzzleFlash();
	virtual void DoImpactEffect( trace_t &tr, int nDamageType );
	void MakeTracer( const Vector &vecTracerSrc, const trace_t &tr, int iTracerType );
	void MakeUnattachedTracer( const Vector &vecTracerSrc, const trace_t &tr, int iTracerType );

	// AI control of firing
	bool AIWantsToFire();
	bool AIWantsToFire2();
	bool AIWantsToReload();
	bool m_bWantsToFire, m_bWantsToFire2;
	float m_fMarineAimError;
	CNetworkVar(float, m_fAIPitch);	// pitch aim of the AI, so it can be shown by the clientside anims
	virtual bool SetNewAimError(CBaseEntity *pTarget);
	virtual void AddAimErrorToTarget(Vector &vecTarget);
	virtual Vector GetActualShootTrajectory( const Vector &shootOrigin );
	virtual Vector GetActualShootPosition( const Vector &shootOrigin );
	virtual bool FInViewCone( const Vector &vecSpot );
	virtual bool FInViewCone( CBaseEntity *pEntity ) { return FInViewCone( pEntity->WorldSpaceCenter() ); }
	virtual bool WeaponLOSCondition(const Vector &ownerPos, const Vector &targetPos, bool bSetConditions );
	virtual float GetFollowSightRange();
	virtual float GetCloseCombatSightRange();

	// overkill shooting (the AI marine firing for a period longer than strictly necessary)
	float m_fOverkillShootTime;
	Vector m_vecOverkillPos;

	// health related
	void AddSlowHeal(int iHealAmount, CASW_Marine *pMedic);
	CNetworkVar(bool, m_bSlowHeal);
	int m_iSlowHealAmount;
	float m_fNextSlowHealTick;
	void MeleeBleed(CTakeDamageInfo* info);
	void BecomeInfested(CASW_Alien* pAlien);
	void CureInfestation(CASW_Marine *pHealer, float fCureFraction);
	bool m_bPlayedCureScream;	// have we played a scream sound for our parasite?
	bool IsInfested();
	CNetworkVar(float, m_fInfestedTime);	// how much time left on the infestation
	int m_iInfestCycle;	
	virtual void ASW_Ignite( float flFlameLifetime, float flSize, CBaseEntity *pAttacker );
	virtual void Ignite( float flFlameLifetime, bool bNPCOnly = true, float flSize = 0.0f, bool bCalledByLevelDesigner = false );
	virtual void Extinguish();
	virtual	bool		AllowedToIgnite( void ) { return true; }
	float m_fNextPainSoundTime;
	virtual void Event_Killed( const CTakeDamageInfo &info );
	virtual bool BecomeRagdollOnClient( const Vector &force );
	void Suicide();
	bool IsWounded() const;	// less than 60% health
	int OnTakeDamage_Alive( const CTakeDamageInfo &info );
	virtual bool ShouldGib( const CTakeDamageInfo &info );
	virtual bool Event_Gibbed( const CTakeDamageInfo &info );
	virtual bool HasHumanGibs() { return true; }
	//CNetworkVar(float, m_fDieHardTime);	// If set, marine is in DIE HARD mode, this is the time at which marine will die
	virtual float GetReceivedDamageScale( CBaseEntity *pAttacker );
	CNetworkVar(float, m_fFFGuardTime);	// if set, marine cannot fire any weapons for a certain amount of time
	virtual void ActivateFriendlyFireGuard(CASW_Marine *pVictim);
	virtual float GetFFAbsorptionScale();
	float m_fLastFriendlyFireTime;
	float m_fFriendlyFireAbsorptionTime;				// timer for friendly fire damage
	bool m_bDoneWoundedRebuke;
	float m_fFriendlyFireDamage;	// keeps track of friendly fire damage done to this marine (so healing medals don't reward healing of FF damage)
	CHandle<CASW_Marine> m_hInfestationCurer;	// the last medic to cure us of some infestation - give him some stats if I survive the infestation
	CNetworkVar(bool, m_bOnFire);
	virtual bool TestHitboxes( const Ray_t &ray, unsigned int fContentsMask, trace_t& tr );

	// using entities over time
	virtual bool StartUsing(CBaseEntity *pEntity);
	virtual void StopUsing();
	CNetworkHandle( CBaseEntity, m_hUsingEntity );
	void SetFacingPoint(const Vector &vec, float fDuration);
	CNetworkVar(Vector, m_vecFacingPointFromServer);
	float m_fStopFacingPointTime;
	float m_fLastASWThink;
	virtual int DrawDebugTextOverlays();
	virtual void DrawDebugGeometryOverlays();
	float m_fUsingEngineeringAura;	// last time this tech marine had his engineering aura used

	// emote system
	void TickEmotes(float d);
	bool TickEmote(float d, bool bEmote, bool& bClientEmote, float& fEmoteTime);
	void DoEmote(int iEmote);
	CNetworkVar(bool, bEmoteMedic);
	CNetworkVar(bool, bEmoteAmmo);
	CNetworkVar(bool, bEmoteSmile);
	CNetworkVar(bool, bEmoteStop);
	CNetworkVar(bool, bEmoteGo);
	CNetworkVar(bool, bEmoteExclaim);
	CNetworkVar(bool, bEmoteAnimeSmile);
	CNetworkVar(bool, bEmoteQuestion);
	bool bClientEmoteMedic, bClientEmoteAmmo, bClientEmoteSmile, bClientEmoteStop,
		bClientEmoteGo, bClientEmoteExclaim, bClientEmoteAnimeSmile, bClientEmoteQuestion; 		// these are unused by the server.dll but are here for shared code purposes
	float fEmoteMedicTime, fEmoteAmmoTime, fEmoteSmileTime, fEmoteStopTime,
		fEmoteGoTime, fEmoteExclaimTime, fEmoteAnimeSmileTime, fEmoteQuestionTime;

	// driving
	virtual void StartDriving(IASW_Vehicle* pVehicle);
	virtual void StopDriving(IASW_Vehicle* pVehicle);
	IASW_Vehicle* GetASWVehicle();
	bool IsDriving() { return m_bDriving; }
	bool IsInVehicle() { return m_bIsInVehicle; }
	CNetworkHandle( CBaseEntity, m_hASWVehicle );
	CNetworkVar( bool, m_bDriving );
	CNetworkVar( bool, m_bIsInVehicle );

	// controlling a turret
	bool IsControllingTurret();
	CASW_Remote_Turret* GetRemoteTurret();
	CNetworkHandle( CASW_Remote_Turret, m_hRemoteTurret );

	// falling over
	void SetKnockedOut(bool bKnockedOut);
	CNetworkVar( bool, m_bKnockedOut );
	//CRagdollProp * m_pKnockedOutRagdoll;
	CRagdollProp* GetRagdollProp();
	EHANDLE m_hKnockedOutRagdoll;
	float m_fUnfreezeTime;

	// custom rappeling
	bool IsWaitingToRappel() { return m_bWaitingToRappel; }
	void BeginRappel();
	void SetDescentSpeed();
	void CreateZipline();
	void CutZipline();
	virtual void CleanupOnDeath( CBaseEntity *pCulprit, bool bFireDeathOutput );

	// We want to do this on our marines even when they're not using move type step (i.e. inhabited by the player)
	virtual bool ShouldCheckPhysicsContacts( void ) { return ( (GetMoveType() == MOVETYPE_STEP || Classify() == CLASS_PLAYER_ALLY_VITAL) && VPhysicsGetObject() ); }

	virtual float		StepHeight() const			{ return 24.0f; }

	bool	m_bWaitingToRappel;
	bool	m_bOnGround;
	CHandle<CBeam> m_hLine;
	Vector	m_vecRopeAnchor;

	virtual void PhysicsLandedOnGround( float fFallSpeed );
	
	// vars from parent that we're networking
	IMPLEMENT_NETWORK_VAR_FOR_DERIVED( m_hGroundEntity );
	IMPLEMENT_NETWORK_VAR_FOR_DERIVED( m_iHealth );
	IMPLEMENT_NETWORK_VAR_FOR_DERIVED( m_iMaxHealth );
	IMPLEMENT_NETWORK_VAR_FOR_DERIVED( m_vecBaseVelocity );
	IMPLEMENT_NETWORK_VAR_FOR_DERIVED( m_vecVelocity );
	IMPLEMENT_NETWORK_VAR_FOR_DERIVED( m_fFlags );
	IMPLEMENT_NETWORK_VAR_FOR_DERIVED( m_iAmmo );

	int m_iLightLevel;

public:
	// IHasAttributes
	CAttributeManager		*GetAttributeManager( void ) { return &m_AttributeManager; }
	CAttributeContainer		*GetAttributeContainer( void ) { return NULL; }
	CBaseEntity				*GetAttributeOwner( void ) { return NULL; }

protected:
	CNetworkVarEmbedded(	CAttributeManager, m_AttributeManager );

private:
	float m_flNextBreadcrumbTime;

};


#endif /* ASW_MARINE_H */