
#include "cbase.h"
#include "c_asw_weapon.h"
#include "c_asw_marine.h"
#include "c_asw_player.h"
#include "in_buttons.h"
#include "fx.h"
#include "precache_register.h"
#include "c_breakableprop.h"
#include "asw_marine_skills.h"
#include "datacache/imdlcache.h"
#include "soundemittersystem/isoundemittersystembase.h"
#include "c_asw_fx.h"
#include "prediction.h"
#include <vgui/isurface.h>
#include <vgui_controls/panel.h>
#include "asw_gamerules.h"
#include "asw_util_shared.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

BEGIN_NETWORK_TABLE_NOBASE( C_ASW_Weapon, DT_ASWLocalWeaponData )
	RecvPropIntWithMinusOneFlag( RECVINFO(m_iClip1 )),
	RecvPropIntWithMinusOneFlag( RECVINFO(m_iClip2 )),
	RecvPropInt( RECVINFO(m_iPrimaryAmmoType )),
	RecvPropInt( RECVINFO(m_iSecondaryAmmoType )),

	RecvPropFloat(RECVINFO(m_fReloadStart)),
	RecvPropFloat(RECVINFO(m_fFastReloadStart)),
	RecvPropFloat(RECVINFO(m_fFastReloadEnd)),
END_NETWORK_TABLE()

BEGIN_NETWORK_TABLE_NOBASE( C_ASW_Weapon, DT_ASWActiveLocalWeaponData )
	RecvPropTime( RECVINFO( m_flNextPrimaryAttack ) ),
	RecvPropTime( RECVINFO( m_flNextSecondaryAttack ) ),
	RecvPropInt( RECVINFO( m_nNextThinkTick ) ),
	RecvPropTime( RECVINFO( m_flTimeWeaponIdle ) ),
END_NETWORK_TABLE()

IMPLEMENT_CLIENTCLASS_DT(C_ASW_Weapon, DT_ASW_Weapon, CASW_Weapon)
	RecvPropBool		( RECVINFO( m_bIsFiring ) ),
	RecvPropBool		( RECVINFO( m_bInReload ) ),	
	RecvPropDataTable("ASWLocalWeaponData", 0, 0, &REFERENCE_RECV_TABLE(DT_ASWLocalWeaponData)),
	RecvPropDataTable("ASWActiveLocalWeaponData", 0, 0, &REFERENCE_RECV_TABLE(DT_ASWActiveLocalWeaponData)),
END_RECV_TABLE()

BEGIN_PREDICTION_DATA( C_ASW_Weapon )
	DEFINE_PRED_FIELD( m_nNextThinkTick, FIELD_INTEGER, FTYPEDESC_INSENDTABLE ),
	DEFINE_PRED_FIELD_TOL( m_flNextPrimaryAttack, FIELD_FLOAT, FTYPEDESC_INSENDTABLE, TD_MSECTOLERANCE ),	
	DEFINE_PRED_FIELD_TOL( m_flNextSecondaryAttack, FIELD_FLOAT, FTYPEDESC_INSENDTABLE, TD_MSECTOLERANCE ),
	DEFINE_PRED_FIELD( m_iPrimaryAmmoType, FIELD_INTEGER, FTYPEDESC_INSENDTABLE ),
	DEFINE_PRED_FIELD( m_iSecondaryAmmoType, FIELD_INTEGER, FTYPEDESC_INSENDTABLE ),
	DEFINE_PRED_FIELD( m_iClip1, FIELD_INTEGER, FTYPEDESC_INSENDTABLE ),			
	DEFINE_PRED_FIELD( m_iClip2, FIELD_INTEGER, FTYPEDESC_INSENDTABLE ),			

	DEFINE_PRED_FIELD( m_bIsFiring, FIELD_BOOLEAN, FTYPEDESC_INSENDTABLE ),
	DEFINE_PRED_FIELD( m_bInReload, FIELD_BOOLEAN, FTYPEDESC_INSENDTABLE ),
	DEFINE_PRED_FIELD_TOL( m_fReloadStart, FIELD_FLOAT, FTYPEDESC_INSENDTABLE, 0.1f ),
	DEFINE_PRED_FIELD_TOL( m_fFastReloadStart, FIELD_FLOAT, FTYPEDESC_INSENDTABLE, 0.1f ),
	DEFINE_PRED_FIELD_TOL( m_fFastReloadEnd, FIELD_FLOAT, FTYPEDESC_INSENDTABLE, 0.1f ),

	DEFINE_FIELD( m_fReloadClearFiringTime, FIELD_FLOAT ),
	DEFINE_FIELD( m_flDelayedFire, FIELD_FLOAT ),
	DEFINE_FIELD( m_bShotDelayed, FIELD_BOOLEAN ),
	DEFINE_FIELD( m_hLaserSight, FIELD_EHANDLE ),

END_PREDICTION_DATA()
//DEFINE_PRED_FIELD_TOL( m_flNextCoolTime, FIELD_FLOAT, FTYPEDESC_INSENDTABLE, TD_MSECTOLERANCE ),

ConVar asw_red_muzzle_r("asw_red_muzzle_r", "255");
ConVar asw_red_muzzle_g("asw_red_muzzle_g", "128");
ConVar asw_red_muzzle_b("asw_red_muzzle_b", "128");

C_ASW_Weapon::C_ASW_Weapon()
{
	SetPredictionEligible( true );
	m_iEquipmentListIndex = -1;
	m_fLastMuzzleFlashTime = 0;
	m_fMuzzleFlashScale = -1;
	m_fTurnRateModifier = 1.0f;
	m_fReloadClearFiringTime = 0;
	m_fFiringTurnRateModifier = 0.7f;
	
	m_bShotDelayed = 0;
	m_flDelayedFire = 0;
	bOldHidden = false;

	m_fReloadStart = 0;
	m_fFastReloadStart = 0;
	m_fFastReloadEnd = 0;

	m_nUseIconTextureID = -1;
	m_bWeaponCreated = false;
}


C_ASW_Weapon::~C_ASW_Weapon()
{
	// delete the bayonet, if there's any
	if (m_hBayonet.Get())
	{
		UTIL_Remove( m_hBayonet.Get() );
		m_hBayonet = NULL;
	}

	if (m_hLaserSight.Get())
	{
		UTIL_Remove( m_hLaserSight );
		m_hLaserSight = NULL;
	}
}

void C_ASW_Weapon::OnDataChanged( DataUpdateType_t type )
{	
	bool bPredict = ShouldPredict();
	if (bPredict)
	{
		SetPredictionEligible( true );
	}
	else
	{
		SetPredictionEligible( false );
	}

	BaseClass::OnDataChanged( type );

	if ( GetPredictable() && !bPredict )
		ShutdownPredictable();

	if ( type == DATA_UPDATE_CREATED )
	{
		if (SupportsBayonet())
		{
			// check if our owner has the bayonet skill
			// bayonet disabled at this time
			//C_ASW_Marine *pMarine = dynamic_cast<C_ASW_Marine*>(GetOwner());
			//if (pMarine && MarineSkills()->GetSkillBasedValueByMarine(pMarine, ASW_MARINE_SKILL_EDGED) > 0)
			//{
				//CreateBayonet();
			//}
		}
		CreateLaserSight();
		m_bWeaponCreated = true;
	}

	if (IsEffectActive(EF_NODRAW) != bOldHidden)
	{
		if (m_hBayonet.Get())
		{
			if (IsEffectActive(EF_NODRAW))
				m_hBayonet->AddEffects( EF_NODRAW );
			else
				m_hBayonet->RemoveEffects( EF_NODRAW );
		}

		if (m_hLaserSight.Get())
		{
			if (IsEffectActive(EF_NODRAW))
				m_hLaserSight->AddEffects( EF_NODRAW );
			else
				m_hLaserSight->RemoveEffects( EF_NODRAW );
		}
	}
	bOldHidden = IsEffectActive(EF_NODRAW);
}

#define ASW_BAYONET_MODEL "models/swarm/Bayonet/bayonet.mdl"

void C_ASW_Weapon::CreateBayonet()
{
	if (m_hBayonet.Get())	// already have a bayonet
		return;
	int iAttach = LookupAttachment("muzzle");
	if (iAttach == -1)
	{
		Msg("no attachment for bayonet\n");
		return;
	}

	C_BreakableProp *pEnt = new C_BreakableProp;
	if (!pEnt)
	{
		Msg("No C_BreakableProp crated\n");
		return;
	}

	if (pEnt->InitializeAsClientEntity( ASW_BAYONET_MODEL, RENDER_GROUP_OPAQUE_ENTITY ))
	{
		pEnt->SetFadeMinMax( 1200, 1500 );
		pEnt->SetParent( this, iAttach );
		pEnt->SetLocalOrigin( Vector( 0, 0, 0 ) );
		pEnt->SetLocalAngles( QAngle( 0, 0, 0 ) );
		pEnt->SetSolid( SOLID_NONE );
		pEnt->RemoveEFlags( EFL_USE_PARTITION_WHEN_NOT_SOLID );
		m_hBayonet = pEnt;
		Msg("Bayonet Entity all setup: %d\n", pEnt->entindex());
	}
	else
	{
		Msg("Bayonet  Failed to init as client ent\n");
	}
}

bool C_ASW_Weapon::ShouldPredict( void )
{
	C_BasePlayer *pOwner = NULL;
	C_ASW_Marine *pMarine = NULL;

	pMarine = dynamic_cast<C_ASW_Marine*>(GetOwner());
	if (pMarine)
	{
		if (pMarine->m_Commander && pMarine->IsInhabited())
			pOwner = pMarine->GetCommander();
	}

	if (!pMarine)
		pOwner = ToBasePlayer( GetOwner() );

	if ( C_BasePlayer::IsLocalPlayer( pOwner ) )
		return true;

	return BaseClass::ShouldPredict();
}

C_BasePlayer *C_ASW_Weapon::GetPredictionOwner( void )
{
	C_ASW_Marine *pMarine = dynamic_cast<C_ASW_Marine*>(GetOwner());
	if (pMarine)
	{
		return pMarine->GetCommander();
	}
	return NULL;
}

int C_ASW_Weapon::GetMuzzleAttachment( void )
{
	return LookupAttachment( "muzzle" );
}

float C_ASW_Weapon::GetMuzzleFlashScale( void )
{
	// if we haven't calculated the muzzle scale based on the carrying marine's skill yet, then do so
	if (m_fMuzzleFlashScale == -1)
	{
		C_ASW_Marine *pMarine = GetMarine();
		if (pMarine)
			m_fMuzzleFlashScale = 1.5f * MarineSkills()->GetSkillBasedValueByMarine(pMarine, ASW_MARINE_SKILL_ACCURACY, ASW_MARINE_SUBSKILL_ACCURACY_MUZZLE);
		else
			return 1.5f;
	}
	return m_fMuzzleFlashScale;
}

bool C_ASW_Weapon::GetMuzzleFlashRed()
{
	return ((GetMuzzleFlashScale() / 1.5f) >= 1.15f);	// red if our muzzle flash is the biggest size based on our skill
}

void C_ASW_Weapon::ProcessMuzzleFlashEvent()
{
	// don't muzzle flash twice at once
	if (m_fLastMuzzleFlashTime == gpGlobals->curtime)
		return;
	m_fLastMuzzleFlashTime = gpGlobals->curtime;	// store when we last fired, used for some clientside animation stuff
	// if this weapon is a flamethrower type weapon, then tell our marine's flame emitter
	//  to work for a while instead of muzzle flashing
	if (ShouldMarineFlame())
	{
		C_ASW_Marine* pMarine = dynamic_cast<C_ASW_Marine*>(GetOwner());
		if (pMarine)
			pMarine->m_fFlameTime = gpGlobals->curtime + GetFireRate() + 0.02f;
		return;
	}
	else if (ShouldMarineFireExtinguish())
	{
		C_ASW_Marine* pMarine = dynamic_cast<C_ASW_Marine*>(GetOwner());
		if (pMarine)
			pMarine->m_fFireExtinguisherTime = gpGlobals->curtime + GetFireRate() + 0.02f;
		return;
	}

	// attach muzzle flash particle system effect
	int iAttachment = GetMuzzleAttachment();
	if ( iAttachment > 0 )
	{
		float flScale = GetMuzzleFlashScale();		
		if (GetMuzzleFlashRed())
		{			
			FX_ASW_RedMuzzleEffectAttached( flScale, GetRefEHandle(), iAttachment, NULL, false );
		}
		else
		{
			FX_ASW_MuzzleEffectAttached( flScale, GetRefEHandle(), iAttachment, NULL, false );
		}
	}

	BaseClass::ProcessMuzzleFlashEvent();
	OnMuzzleFlashed();	
}


void C_ASW_Weapon::Simulate()
{
	BaseClass::Simulate();
}

bool C_ASW_Weapon::ShouldDraw()
{
	// If it's a player, then only show active weapons
	C_ASW_Marine* pMarine = dynamic_cast<C_ASW_Marine*>(GetOwner());
	if (pMarine)
	{
		return (pMarine->GetActiveWeapon() == this);
	}
	if (!BaseClass::ShouldDraw())
	{
		return false;
	}
	return true;
}

//-----------------------------------------------------------------------------
// Purpose: Returns true if this client's carrying this weapon
//-----------------------------------------------------------------------------
bool C_ASW_Weapon::IsCarriedByLocalPlayer( void )
{
	if ( !GetOwner() )
		return false;

	C_ASW_Marine* pMarine = dynamic_cast<C_ASW_Marine*>(GetOwner());
	if (!pMarine || !pMarine->GetCommander())
		return false;

	return ( C_BasePlayer::IsLocalPlayer( pMarine->GetCommander() ) );
}

//-----------------------------------------------------------------------------
// Purpose: Returns true if this weapon is the local client's currently wielded weapon
//-----------------------------------------------------------------------------
bool C_ASW_Weapon::IsActiveByLocalPlayer( void )
{
	if ( IsCarriedByLocalPlayer() )
	{
		return (m_iState == WEAPON_IS_ACTIVE);
	}

	return false;
}

ShadowType_t C_ASW_Weapon::ShadowCastType()
{
//#ifdef DEBUG
	//return SHADOWS_NONE;
//#endif
	return SHADOWS_RENDER_TO_TEXTURE;
}

const char* C_ASW_Weapon::GetPartialReloadSound(int iPart)
{
	switch (iPart)
	{
		case 1: return "ASW_Rifle.ReloadB"; break;
		case 2: return "ASW_Rifle.ReloadC"; break;
		default: break;
	};
	return "ASW_Rifle.ReloadA";
}

void C_ASW_Weapon::ASWReloadSound(int iType)
{
	int iPitch = 100;
	const char *shootsound = GetPartialReloadSound(iType);
	if ( !shootsound || !shootsound[0] )
		return;
	CSoundParameters params;
		
	if ( !GetParametersForSound( shootsound, params, NULL ) )
		return;

	float soundtime = 0;
	EmitSound_t playparams(params);
	if (soundtime != 0)
		playparams.m_flSoundTime = soundtime;
	playparams.m_nPitch = iPitch;

	if ( params.play_to_owner_only )
	{
		// Am I only to play to my owner?
		if ( GetOwner() && GetOwner()->IsPlayer() )
		{
			CSingleUserRecipientFilter filter( ToBasePlayer( GetOwner() ) );
			if ( prediction->InPrediction() && IsPredicted() )
			{
				filter.UsePredictionRules();
			}
			EmitSound(filter, GetOwner()->entindex(), playparams);
			//EmitSound( filter, GetOwner()->entindex(), shootsound, NULL, soundtime );
		}
	}
	else
	{
		// Play weapon sound from the owner
		if ( GetOwner() )
		{
			CPASAttenuationFilter filter( GetOwner(), params.soundlevel );
			if ( prediction->InPrediction() && IsPredicted() )
			{
				filter.UsePredictionRules();
			}
			EmitSound(filter, GetOwner()->entindex(), playparams);
		}
		// If no owner play from the weapon (this is used for thrown items)
		else
		{
			CPASAttenuationFilter filter( this, params.soundlevel );
			if ( prediction->InPrediction() && IsPredicted() )
			{
				filter.UsePredictionRules();
			}
			EmitSound( filter, entindex(), shootsound, NULL, soundtime ); 
		}
	}
}

// attach laser sight to all guns with that attachment
void C_ASW_Weapon::CreateLaserSight()
{	
	int iAttachment = LookupAttachment( "laser" );
	if ( iAttachment <= 0 )
	{
		return;
	}

	C_BaseAnimating *pEnt = new C_BaseAnimating;
	if (!pEnt)
	{
		Msg("Error, couldn't create new C_BaseAnimating\n");
		return;
	}
	if (!pEnt->InitializeAsClientEntity( "models/swarm/shouldercone/lasersight.mdl", RENDER_GROUP_TRANSLUCENT_ENTITY ))
	{
		Msg("Error, couldn't InitializeAsClientEntity\n");
		UTIL_Remove( pEnt );
		return;
	}
	pEnt->SetParent( this, iAttachment );
	pEnt->SetLocalOrigin( Vector( 0, 0, 0 ) );
	pEnt->SetLocalAngles( QAngle( 0, 0, 0 ) );	
	pEnt->SetSolid( SOLID_NONE );
	pEnt->RemoveEFlags( EFL_USE_PARTITION_WHEN_NOT_SOLID );

	m_hLaserSight = pEnt;
}

//-----------------------------------------------------------------------------
// Dropped weapon functions
//-----------------------------------------------------------------------------

// TODO: Build icon and 'take' text from the weapon classname instead of needing an array like this?
static char const *s_WeaponDetails[][3]={
	"asw_weapon_medkit",			"vgui/swarm/UseIcons/UseIconTakeMedkit",		 "#asw_take_medkit",
	"asw_weapon_sentry",			"vgui/swarm/UseIcons/UseIconTakeSentryCase",	 "#asw_take_sentry_case",
	"asw_weapon_ammo_bag",			"vgui/swarm/UseIcons/UseIconTakeAmmoBag",		 "#asw_take_ammo_bag",
	"asw_weapon_medical_satchel",	"vgui/swarm/UseIcons/UseIconTakeMedSatchel",	 "#asw_take_med_satchel",
	"asw_weapon_stim",				"vgui/swarm/UseIcons/UseIconTakeStimPack",		 "#asw_take_stim_pack",
	"asw_weapon_flares",			"vgui/swarm/UseIcons/UseIconTakeFlares",		 "#asw_take_flares",
	"asw_weapon_mines",				"vgui/swarm/UseIcons/UseIconTakeMines",			 "#asw_take_mines",
	"asw_weapon_welder",			"vgui/swarm/UseIcons/UseIconTakeWelder",		 "#asw_take_flashlight",
	"asw_weapon_rifle",				"vgui/swarm/UseIcons/UseIconTakeRifle",			 "#asw_take_welder",
	"asw_weapon_prifle",			"vgui/swarm/UseIcons/UseIconTakePRifle",		 "#asw_take_prifle",
	"asw_weapon_autogun",			"vgui/swarm/UseIcons/UseIconTakeAutogun",		 "#asw_take_autogun",
	"asw_weapon_shotgun",			"vgui/swarm/UseIcons/UseIconTakeShotgun",		 "#asw_take_shotgun",
	"asw_weapon_vindicator",		"vgui/swarm/UseIcons/UseIconTakeVindicator",	 "#asw_take_vindicator",
	"asw_weapon_flamer",			"vgui/swarm/UseIcons/UseIconTakeFlamer",		 "#asw_take_flamer",
	"asw_weapon_fire_extinguisher", "vgui/swarm/UseIcons/UseIconTakeFireExt",		 "#asw_take_fire_ext",
	"asw_weapon_flashlight",		"vgui/swarm/UseIcons/UseIconTakeFlashlight",	 "#asw_take_flashlight",
	"asw_weapon_grenades",			"vgui/swarm/UseIcons/UseIconTakeGrenades",		 "#asw_take_grenades",
	"asw_weapon_mining_laser",		"vgui/swarm/UseIcons/UseIconTakeMiningLaser",	 "#asw_take_mining_laser",
	"asw_weapon_chainsaw",			"vgui/swarm/UseIcons/UseIconTakeChainsaw",		 "#asw_take_chainsaw",
	"asw_weapon_pistol",			"vgui/swarm/UseIcons/UseIconTakePistol",		 "#asw_take_pistol",
	"asw_weapon_railgun",			"vgui/swarm/UseIcons/UseIconTakeRailgun",		 "#asw_take_railgun",
	"asw_weapon_pdw",				"vgui/swarm/UseIcons/UseIconTakePDW",			 "#asw_take_pdw",
};

	

int C_ASW_Weapon::GetUseIconTextureID()
{
	if (m_nUseIconTextureID == -1)
	{
		// load in each of the textures used by pickups
		m_nUseIconTextureID = vgui::surface()->CreateNewTextureID();
		
		int num_weapons = NELEMS(s_WeaponDetails);
		const char *szTexture = "vgui/swarm/UseIcons/UseIconTakeRifle";
		for (int i=0;i<num_weapons;i++)
		{
			if ( !Q_stricmp(s_WeaponDetails[i][0], GetClassname() ) )
			{
				szTexture = s_WeaponDetails[i][1];
				break;
			}
		}
		
		vgui::surface()->DrawSetTextureFile( m_nUseIconTextureID, szTexture, true, false);
	}

	return m_nUseIconTextureID;
}

bool C_ASW_Weapon::GetUseAction(ASWUseAction &action, C_ASW_Marine *pUser)
{
	action.iUseIconTexture = GetUseIconTextureID();
	action.UseTarget = this;
	action.fProgress = -1;
	action.iInventorySlot = -1;

	// find the appropriate take string
	int num_weapons = NELEMS(s_WeaponDetails);
	const char *szText = "#asw_take_rifle";

	CScriptCreatedItem *pItem = m_AttributeManager.GetItem();
	if ( pItem )
	{
		_snwprintf( action.wszText, sizeof( action.wszText ), L"%s", pItem->GetItemName() );
	}
	else
	{
		for (int i=0;i<num_weapons;i++)
		{
			if ( !Q_stricmp(s_WeaponDetails[i][0], GetClassname() ) )
			{
				szText = s_WeaponDetails[i][2];
				break;
			}
		}
		TryLocalize( szText, action.wszText, sizeof( action.wszText ) );
	}

	if (AllowedToPickup(pUser))
	{
		action.UseIconRed = 255;
		action.UseIconGreen = 255;
		action.UseIconBlue = 255;
		action.bShowUseKey = true;	
	}
	else
	{
		action.UseIconRed = 255;
		action.UseIconGreen = 0;
		action.UseIconBlue = 0;
		action.TextRed = 164;
		action.TextGreen = 164;
		action.TextBlue = 164;
		action.bTextGlow = false;
		if (ASWGameRules())
			TryLocalize( ASWGameRules()->GetPickupDenial(), action.wszText, sizeof( action.wszText ) );
		action.bShowUseKey = false;
	}

	return true;
}

int C_ASW_Weapon::DrawModel( int flags )
{
	// HACK - avoid the hack in C_BaseCombatWeapon that changes the model inappropriately for Infested
	return BASECOMBATWEAPON_DERIVED_FROM::DrawModel( flags );
}

IClientModelRenderable*	C_ASW_Weapon::GetClientModelRenderable()
{
	// HACK - avoid the hack in C_BaseCombatWeapon that changes the model inappropriately for Infested
	return BASECOMBATWEAPON_DERIVED_FROM::GetClientModelRenderable();
}