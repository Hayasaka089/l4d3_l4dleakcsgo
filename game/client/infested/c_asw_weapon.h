#ifndef _INCLUDED_C_ASW_WEAPON_H
#define _INCLUDED_C_ASW_WEAPON_H
#ifdef _WIN32
#pragma once
#endif

#include "iasw_client_usable_entity.h"
#include "basecombatweapon_shared.h"

class C_ASW_Player;
class C_ASW_Marine;
class CASW_WeaponInfo;
class C_BreakableProp;

class C_ASW_Weapon : public C_BaseCombatWeapon, public IASW_Client_Usable_Entity
{
	DECLARE_CLASS( C_ASW_Weapon, C_BaseCombatWeapon );
public:
	DECLARE_CLIENTCLASS();
	DECLARE_PREDICTABLE();

					C_ASW_Weapon();
	virtual			~C_ASW_Weapon();
	virtual void Precache();
	virtual void UpdateOnRemove();
	virtual void Spawn();
	virtual void ItemPostFrame( void );
	virtual void ItemBusyFrame(void);
	virtual void ClientPostFrame() { } // in singleplayer the client_dll doesn't run a standard itempostframe on the weapon, some items need this though, so use this function
	virtual void OnDataChanged( DataUpdateType_t type );
	virtual bool ShouldPredict( void );
	virtual C_BasePlayer* GetPredictionOwner( void );
	virtual void CreateBayonet();
	virtual bool SupportsBayonet();
	virtual void CreateLaserSight();
	CHandle<C_BreakableProp> m_hBayonet;
	EHANDLE m_hLaserSight;

	virtual int DrawModel( int flags );
	virtual IClientModelRenderable*	GetClientModelRenderable();

	void DiffPrint(  char const *fmt, ... );

	// effects
	virtual int		GetMuzzleAttachment( void );
	virtual float	GetMuzzleFlashScale( void );
	virtual bool	GetMuzzleFlashRed();	// returns true of the muzzle flash should be a mean red
	virtual const char* GetUTracerType();
	virtual void ProcessMuzzleFlashEvent();
	virtual void Simulate();
	virtual bool ShouldMarineFlame() { return false; } // if true, the marine emits flames from his flame emitter
	virtual bool ShouldMarineFireExtinguish() { return false; } // is true, the marine emits fire extinguisher stuff from his emitter
	virtual void OnMuzzleFlashed() { }	// called when the weapon muzzle flashes
	virtual bool HasMuzzleFlashSmoke() { return false; }	
	virtual void ASWReloadSound(int iType);	// play one of the 3 part reload sounds
	virtual const char* GetPartialReloadSound(int iPart);
	virtual bool PrefersFlatAiming() const { return false; }
	float m_fLastMuzzleFlashTime;	
	float m_fMuzzleFlashScale;

	virtual bool			IsCarriedByLocalPlayer( void );
	virtual bool			IsActiveByLocalPlayer( void );
	virtual ShadowType_t			ShadowCastType();

	bool ShouldDraw();

	virtual void MouseOverEntity(C_BaseEntity* pEnt, Vector vecWorldCursor) { }

	// shared code
	virtual void PrimaryAttack( void );
	virtual void SecondaryAttack();
	virtual bool ReloadOrSwitchWeapons( void );
	virtual const char *GetASWShootSound( int iIndex, int &iPitch );
	virtual void WeaponSound( WeaponSound_t sound_type, float soundtime = 0.0f );
	virtual float GetReloadTime();
	virtual bool Reload();
	virtual bool ASWReload( int iClipSize1, int iClipSize2, int iActivity );
	virtual void SendReloadEvents();
	bool IsReloading() const;
	virtual void FinishReload( void );
	bool IsFiring();// const;
	virtual void GetButtons(bool& bAttack1, bool& bAttack2, bool& bReload, bool& bOldReload );
	virtual bool ShouldMarineMoveSlow();
	virtual float GetMovementScale();			// get overall current movement scale (incorporates slowdown from heavy weapons, reloading, firing)
	virtual float GetTurnRateModifier();
	C_ASW_Player* GetPlayerOrCommander();
	C_ASW_Marine* GetMarine();
	virtual bool IsPredicted( void ) const;
	bool Holster( CBaseCombatWeapon *pSwitchingTo );
	virtual void Equip(CBaseCombatCharacter *pOwner);
	virtual void SetWeaponVisible( bool visible );
	virtual void ApplyWeaponSwitchTime();
	virtual void SendWeaponSwitchEvents();
	virtual const float GetAutoAimAmount();
	virtual const float GetVerticalAdjustOnlyAutoAimAmount();
	virtual bool ASWCanBeSelected() { return true; }
	virtual bool ShouldFlareAutoaim() { return false; }
	virtual int GetEquipmentListIndex() { return m_iEquipmentListIndex; }
	const CASW_WeaponInfo* GetWeaponInfo() const;
	virtual bool OffhandActivate() { return false; };
	virtual bool SendWeaponAnim( int iActivity );
	virtual int ASW_SelectWeaponActivity(int idealActivity);
	virtual int GetWeaponDamage();
	virtual bool AllowsAutoSwitchFrom( void ) const;
	virtual int AmmoClickPoint(); // when this many rounds or less left in the gun, it will click when firing
	virtual bool IsOffensiveWeapon() { return true; }		// is this weapon an offensive gun type weapon (as opposed to a utility item)
	virtual bool DisplayClipsDoubled() { return false; }    // dual weilded guns should show ammo doubled up to complete the illusion of holding two guns

	virtual void ClearIsFiring();
	bool m_bIsFiring;
	float m_fTurnRateModifier;
	float m_fFiringTurnRateModifier;
	float m_fReloadClearFiringTime;

	// delayed firing (flares, hand grenades, etc.)
	virtual void DelayedAttack() { }
	bool m_bShotDelayed;
	float m_flDelayedFire;
	bool bOldHidden;

	// fast reload
	float m_fReloadStart;
	float m_fFastReloadStart;
	float m_fFastReloadEnd;

	// ground shooting (aiming at the ground)
	virtual bool SupportsGroundShooting() { return false; }

	// Functions for weapons on the ground
	virtual bool AllowedToPickup(C_ASW_Marine *pMarine);

	// IASW_Client_Usable_Entity
	virtual C_BaseEntity* GetEntity() { return this; }
	virtual bool IsUsable(C_BaseEntity *pUser);
	virtual bool GetUseAction(ASWUseAction &action, C_ASW_Marine *pUser);
	virtual void CustomPaint(int ix, int iy, int alpha) { }
	virtual bool ShouldPaintBoxAround() { return true; }
	virtual bool NeedsLOSCheck() { return true; }

	virtual int GetUseIconTextureID();
	int m_nUseIconTextureID;

	bool m_bWeaponCreated;

private:	
	C_ASW_Weapon( const C_ASW_Weapon & ); // not defined, not accessible

protected:
	int m_iEquipmentListIndex;
};

#endif /* _INCLUDED_C_ASW_WEAPON_H */