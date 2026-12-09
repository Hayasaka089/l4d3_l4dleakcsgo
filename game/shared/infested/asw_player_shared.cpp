#include "cbase.h"

#ifdef CLIENT_DLL
	#include "c_asw_player.h"
	#include "c_asw_marine.h"
	#include "c_asw_marine_resource.h"
	#include "asw_marine_command.h"
	#include "asw_imarinegamemovement.h"
	#include "asw_marine_gamemovement.h"
	#include "engine/ienginesound.h"
	#include "c_asw_pickup.h"
	#include "c_asw_use_area.h"
	#include "c_asw_sentry_base.h"
	#include "iinput.h"
	#include "asw_input.h"
	#include "iclientvehicle.h"
	#include "c_asw_jeep_clientside.h"
	#include "iasw_client_vehicle.h"
	#include "c_asw_weapon.h"
	#include "c_asw_game_resource.h"
	#include "c_asw_hack.h"
	#include "iasw_client_usable_entity.h"
	#include "asw_vgui_info_message.h"
	#define CASW_Use_Area C_ASW_Use_Area
	#define CASW_Pickup C_ASW_Pickup
	#define CASW_Marine C_ASW_Marine
	#define CASW_Marine_Resource C_ASW_Marine_Resource
	#define CASW_Sentry_Base C_ASW_Sentry_Base
	#define CASW_Weapon C_ASW_Weapon
	#define CASW_Hack C_ASW_Hack
#else
	#include "player.h"
	#include "asw_player.h"
	#include "asw_marine.h"
	#include "asw_marine_resource.h"
	#include "usercmd.h"
	#include "igamemovement.h"
	#include "mathlib/mathlib.h"
	#include "client.h"
	#include "player_command.h"
	#include "asw_marine_command.h"
	#include "asw_imarinegamemovement.h"
	#include "asw_marine_gamemovement.h"
	#include "movehelper_server.h"
	#include "iservervehicle.h"
	#include "ilagcompensationmanager.h"
	#include "tier0/vprof.h"
	#include "asw_pickup.h"
	#include "asw_use_area.h"
	#include "asw_sentry_base.h"
	#include "iservervehicle.h"
	#include "iasw_vehicle.h"
	#include "asw_weapon.h"
	#include "asw_hack.h"
	#include "iasw_server_usable_entity.h"
	#include "asw_lag_compensation.h"
	extern ConVar asw_move_marine;
	extern ConVar asw_marine_num;
#endif
#include "asw_gamerules.h"
#include "asw_remote_turret_shared.h"
#include "asw_shareddefs.h"
#include "asw_usableobjectsenumerator.h"
#include "in_buttons.h"
#include "asw_weapon_parse.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

extern IGameMovement *g_pGameMovement;
extern IMarineGameMovement *g_pMarineGameMovement;
extern CMoveData *g_pMoveData;	// This is a global because it is subclassed by each game.
extern ConVar sv_noclipduringpause;

ConVar asw_allow_detach("asw_allow_detach", "0", FCVAR_REPLICATED | FCVAR_CHEAT, "Allow the camera to detach from the marine.");
ConVar asw_DebugAutoAim("asw_DebugAutoAim", "0", FCVAR_REPLICATED | FCVAR_CHEAT);
ConVar asw_marine_nearby_angle("asw_marine_nearby_angle", "-75", FCVAR_REPLICATED | FCVAR_CHEAT);
ConVar asw_rts_controls("asw_rts_controls", "0", FCVAR_REPLICATED | FCVAR_CHEAT);
ConVar asw_controls("asw_controls", "1", FCVAR_REPLICATED | FCVAR_CHEAT, "Disable to get normal FPS controls (affects all players on the server)");
ConVar asw_hl2_camera("asw_hl2_camera", "0", FCVAR_REPLICATED | FCVAR_DONTRECORD);

#ifdef CLIENT_DLL		
	extern ConVar asw_vehicle_cam_height;
	extern ConVar asw_vehicle_cam_pitch;
	extern ConVar asw_vehicle_cam_dist;

	extern bool g_asw_fixed_cam;
	extern Vector g_asw_vec_fixed_cam;
#endif

extern void DiffPrint( bool bServer, int nCommandNumber, char const *fmt, ... );

void CASW_Player::DriveMarineMovement( CUserCmd *ucmd, IMoveHelper *moveHelper )
{
	if (GetMarine())
	{
		MoveHelper()->SetHost( GetMarine() );
	}
	
	// process turret movement
	if (GetMarine() && GetMarine()->IsControllingTurret())
	{
		CASW_Remote_Turret* pTurret = GetMarine()->GetRemoteTurret();
		if (pTurret)
		{
			pTurret->SetupMove( this, ucmd, moveHelper, g_pMoveData );
			pTurret->ProcessMovement( this, g_pMoveData );
		}
		return;
	}

	// process vehicle movement
#ifdef GAME_DLL
	if (GetMarine() && GetMarine()->IsDriving() && gpGlobals->maxClients == 1)
	{
		IASW_Vehicle* pVehicle = GetMarine()->GetASWVehicle();
		if (pVehicle)
		{
			pVehicle->SetupMove( this, ucmd, moveHelper, g_pMoveData );
			pVehicle->ProcessMovement( this, g_pMoveData );
		}
	}

	// store light level for stats tracking
	if ( GetMarine() )
	{
		GetMarine()->m_iLightLevel = ucmd->light_level;
	}
#else
	if (GetMarine() && gpGlobals->maxClients > 1)
	{
		IASW_Client_Vehicle* pVehicle = GetMarine()->GetClientsideVehicle();
		if (GetMarine()->IsDriving())
		{
			if (pVehicle)
			{
				pVehicle->SetupMove( this, ucmd, moveHelper, g_pMoveData );
				pVehicle->ProcessMovement( this, g_pMoveData );
			}
			else if (GetMarine()->GetASWVehicle() && GetMarine()->GetASWVehicle()->GetEntity()
				&& GetMarine()->GetASWVehicle()->ASWGetDriver() == GetMarine())
			{
				// need to create a clientside vehicle for us to drive			
				CBaseEntity* pEnt = GetMarine()->GetASWVehicle()->GetEntity();
				C_ASW_PropJeep_Clientside* pJeep = C_ASW_PropJeep_Clientside::CreateNew(false);
				pJeep->SetAbsOrigin(pEnt->GetAbsOrigin());
				pJeep->SetAbsAngles(pEnt->GetAbsAngles());
				// todo: set poseparameters too?
				pJeep->Initialize();
				GetMarine()->SetClientsideVehicle(pJeep);
				
				// hide the dummy for this client only
				GetMarine()->GetASWVehicle()->GetEntity()->UpdateVisibility();
			}
		}
		else
		{
			if (GetMarine()->GetClientsideVehicle())
			{
				GetMarine()->GetClientsideVehicle()->ASWStopEngine();	// destroys it
				GetMarine()->SetClientsideVehicle(NULL);
				// the dummy will show itself in its next clientthink...
			}
		}
	}
	
#endif
	

#ifdef GAME_DLL	
	if (asw_move_marine.GetBool())
	{
#endif
		if (GetMarine() && !GetMarine()->IsInVehicle())
		{			
			// don't apply commands meant for another marine
			if (GetMarine()->GetMarineResource() && GetMarine()->GetMarineResource()->GetProfileIndex() == ucmd->weaponsubtype)
			{
				// check if we should be stopped
				if (gpGlobals->curtime < GetMarine()->GetStopTime() || GetMarine()->m_bPreventMovement
#ifdef CLIENT_DLL
					|| CASW_VGUI_Info_Message::HasInfoMessageOpen()
#endif
					)
				{
					ucmd->forwardmove = 0;
					ucmd->sidemove = 0;
					ucmd->buttons &= ~IN_JUMP;
					// no firing when picking up stuff - does this do anything here?
					if (gpGlobals->curtime < GetMarine()->GetStopTime())
					{
						ucmd->buttons &= ~IN_ATTACK;
						ucmd->buttons &= ~IN_ATTACK2;
					}
					
					//ucmd->buttons |= IN_ASW_STOP;
				}

				m_hMarine->SetMoveType( MOVETYPE_WALK );
				MarineMove()->SetupMarineMove( this, m_hMarine.Get(), ucmd, moveHelper, g_pMoveData);
				g_pMarineGameMovement->ProcessMovement(this, m_hMarine.Get(), g_pMoveData);
				MarineMove()->FinishMarineMove( this, m_hMarine.Get(), ucmd, g_pMoveData );
				moveHelper->ProcessImpacts();
	#ifdef GAME_DLL
				GetMarine()->PostThink();
				GetMarine()->PostThinkVPhysics(g_pMoveData);
				GetMarine()->UpdateVPhysicsAfterMove();
	#endif
			}

			if (GetMarine()->m_hCurrentHack.Get())
			{
				GetMarine()->m_hCurrentHack->ASWPostThink(this, GetMarine(), ucmd, gpGlobals->frametime);
			}
			// move the player into the same position as the marine
			//SetAbsOrigin( g_pMoveData->m_vecAbsOrigin );
			//SetAbsVelocity( g_pMoveData->m_vecVelocity );
			//SetLocalAngles( g_pMoveData->m_vecAngles );


			//m_pMarine->m_nSimulationTick = gpGlobals->tickcount;  // stop the entity doing any subsequence physicssimulate
		}
		
#ifdef GAME_DLL	
	}
#endif

	MoveHelper()->SetHost( this );
}


void CASW_Player::ItemPostFrame()
{
	VPROF( "CASW_Player::ItemPostFrame" );

	// Put viewmodels into basically correct place based on new polayer origin
	CalcViewModelView( EyePosition(), EyeAngles() );

#if !defined( CLIENT_DLL )
	// check if the player is using something
	if ( m_hUseEntity != NULL )
	{
		Assert( !IsInAVehicle() );
		ImpulseCommands();// this will call playerUse
		return;
	}
#endif

	CASW_Weapon* pWeapon = NULL;

	float next_attack = m_flNextAttack;
	if (GetMarine()!= NULL)
	{
		pWeapon = GetMarine()->GetActiveASWWeapon();
		next_attack = GetMarine()->GetNextAttack();
	}
	else
		pWeapon = dynamic_cast<CASW_Weapon*>(GetActiveWeapon());

	// CASW_Lag_Compensation NOTE:  From this point on, weapons can turn on lag compensation.
	//  This function must call FinishLagCompensation before returning.
#ifdef GAME_DLL
	CASW_Lag_Compensation::AllowLagCompensation( this );
#endif

    if ( gpGlobals->curtime < next_attack )
	{
		if ( pWeapon )
		{
			pWeapon->ItemBusyFrame();
		}
	}
	else if (pWeapon)
	{
#ifdef CLIENT_DLL
		pWeapon->ClientPostFrame();
	
		if ( pWeapon->IsPredicted() )
			pWeapon->ItemPostFrame();
#else
		pWeapon->ItemPostFrame();
#endif
	}

	// check if offhand weapon needs postframe
	CASW_Weapon *pExtra = GetMarine() ? GetMarine()->GetASWWeapon(2) : NULL;
	if (pExtra && pExtra != pWeapon && pExtra->m_bShotDelayed)
	{
		pExtra->ItemPostFrame();
	}

	// check for offhand activation
	if ( pExtra )
	{
		if (pExtra->GetWeaponInfo() && pExtra->GetWeaponInfo()->m_bOffhandActivate)				
		{
			if ( m_afButtonPressed & IN_GRENADE1 )
				pExtra->OffhandActivate();
		}
	}

#if !defined( CLIENT_DLL )
	ImpulseCommands();
#else
	m_nImpulse = 0;
#endif

#ifdef GAME_DLL
	CASW_Lag_Compensation::FinishLagCompensation();	// undo lag compensation if we need to
#endif
}

// the player's eyes go above the marine he's spectating/controlling
Vector CASW_Player::EyePosition( )
{
	// revert to hl2 camera
#ifdef CLIENT_DLL
	if (asw_hl2_camera.GetBool() && engine->IsPlayingDemo())
#else
	if (asw_hl2_camera.GetBool())
#endif
	{
		return BaseClass::EyePosition();
	}
	CASW_Marine *pMarine = GetSpectatingMarine();
	bool bSpectating = true;
	if (!pMarine)
	{
		pMarine = GetMarine();
		bSpectating = false;
	}
	if (pMarine && pMarine->GetHealth()>0)
	{
		m_vecLastMarineOrigin = pMarine->EyePosition();
	}

	if (!pMarine && asw_rts_controls.GetBool())
	{
		return GetAbsOrigin();
	}
	
	if (m_vecLastMarineOrigin != vec3_origin)
	{
#ifdef CLIENT_DLL
		if (asw_allow_detach.GetBool())
			return BaseClass::EyePosition();
		Vector org = vec3_origin;
		QAngle ang;
		if (pMarine && pMarine->IsInVehicle())
		{
			ang[PITCH] = asw_vehicle_cam_pitch.GetFloat();
			ang[YAW] = pMarine->EyeAngles()[YAW] - 90;
			ang[ROLL] = 0;
			AngleVectors(ang, &org);
			//if (input->CAM_IsThirdPerson())
				//org *= -asw_vehicle_cam_dist.GetFloat();
			org += m_vecLastMarineOrigin;
			org.z += asw_vehicle_cam_height.GetFloat();
		}
		else if (pMarine && pMarine->IsControllingTurret())
		{
			if (bSpectating)
			{
				ang[PITCH] = ASWInput()->ASW_GetCameraPitch();
				ang[YAW] = ASWInput()->ASW_GetCameraYaw();
				ang[ROLL] = 0;
				AngleVectors(ang, &org);
				if (input->CAM_IsThirdPerson())
					org *= -::ASWInput()->ASW_GetCameraDist();
				org += pMarine->GetRemoteTurret()->GetRenderOrigin();
			}
			else
			{
				org = pMarine->GetRemoteTurret()->GetTurretCamPosition();
			}
		}
		else
		{
			ang[PITCH] = ASWInput()->ASW_GetCameraPitch();
			ang[YAW] = ASWInput()->ASW_GetCameraYaw();
			ang[ROLL] = 0;
			AngleVectors(ang, &org);
			if (input->CAM_IsThirdPerson())
				org *= -ASWInput()->ASW_GetCameraDist();
			org += m_vecLastMarineOrigin;			
		}
		return org;
#else
		return m_vecLastMarineOrigin + Vector(0,0,405);	// todo: make this take into account mouse location, based on the pitch coming in from player commands
#endif

	}
	
	return BaseClass::EyePosition();
}

int CASW_Player::FindUseEntitySlot(CBaseEntity *pEnt)
{
	if (!pEnt || !GetMarine())
		return -1;

	float fNewDist = (GetMarine()->GetAbsOrigin() - pEnt->WorldSpaceCenter()).LengthSqr();
	// find our farthest use entity so far
	int iFarthest = -1;
	float fFarthestDist = 0;
	for (int i=0;i<m_iUseEntities;i++)
	{
		if (!m_hUseEntities[i])
			continue;
		float fItemDist = (GetMarine()->GetAbsOrigin() - m_hUseEntities[i]->WorldSpaceCenter()).LengthSqr();
		if (fItemDist > fNewDist && fItemDist > fFarthestDist)
		{
			iFarthest = i;
			fFarthestDist = fItemDist;
		}
	}
	return iFarthest;
}

// tries to find up to 3 nearby usable items and fills in our array (the array is inspected by the HUD to present use icons)
void CASW_Player::FindUseEntities()
{
	m_iUseEntities = 0;

	CASW_Marine* pMarine = GetMarine();
	if (!pMarine)
	{
		return;
	}

	// if we're in a vehicle, only interact with the vehicle (to get out)
	if (pMarine->IsInVehicle())
	{
		if (pMarine->GetASWVehicle() && pMarine->GetASWVehicle()->GetEntity())
		{
			m_hUseEntities[0] = pMarine->GetASWVehicle()->GetEntity();
			m_iUseEntities = 1;			
		}
		return;
	}

	CASW_UsableObjectsEnumerator items( ASW_MARINE_USE_RADIUS, this );
#ifdef CLIENT_DLL
	partition->EnumerateElementsInSphere( PARTITION_ALL_CLIENT_EDICTS, pMarine->GetAbsOrigin(), ASW_MARINE_USE_RADIUS, false, &items );
#else
	
	partition->EnumerateElementsInSphere( ASW_PARTITION_ALL_SERVER_EDICTS , pMarine->GetAbsOrigin(), ASW_MARINE_USE_RADIUS, false, &items );
#endif
	

	int c = items.GetObjectCount();
	#ifndef CLIENT_DLL
		//Msg("[S] Enumerator returned %d items.\n", c);
	#endif
	if ( c <= 0 )
	{
		return;
	}

	int use_slot = -1;
	for ( int i = 0; i < c; i++ )
	{
#ifdef CLIENT_DLL
		IASW_Client_Usable_Entity *pEnt = dynamic_cast<IASW_Client_Usable_Entity*>(items.GetObject(i));
#else
		IASW_Server_Usable_Entity *pEnt = dynamic_cast<IASW_Server_Usable_Entity*>(items.GetObject(i));
#endif
		if (pEnt)
		{
			if (m_iUseEntities <3 )
			{
				use_slot = m_iUseEntities;
				m_iUseEntities++;
			}
			else
			{
				use_slot = FindUseEntitySlot(items.GetObject(i));
			}
			if (use_slot != -1)
				m_hUseEntities[use_slot] = items.GetObject(i);			
		}
	}

	// sort the use entities
	if (m_iUseEntities == 2)
	{
		SortUsePair(0);
	}
	else if (m_iUseEntities == 3)
	{
		// bubble sort
		SortUsePair(0);
		SortUsePair(1);
		SortUsePair(0);
	}
}

// finds the priority of the pair of use entities at the specified index
//  and swaps them so the highest priority one is first
void CASW_Player::SortUsePair(int index)
{
	if (index < 0 || index > 2)
		return;

	if (m_hUseEntities[index] == NULL || m_hUseEntities[index+1] == NULL)
		return;

	int FirstPriority = GetUsePriority(m_hUseEntities[index]);
	int SecondPriority = GetUsePriority(m_hUseEntities[index+1]);

	bool bSwap = false;
	if (FirstPriority == SecondPriority)	// if items are the same type, put the closest first
	{
		CASW_Marine* pMarine = GetMarine();
		if (pMarine != NULL)
		{
			Vector v;
			float FirstDist = (pMarine->GetAbsOrigin() - m_hUseEntities[index]->WorldSpaceCenter()).LengthSqr();
			float SecondDist = (pMarine->GetAbsOrigin() - m_hUseEntities[index+1]->WorldSpaceCenter()).LengthSqr();
			if (SecondDist < FirstDist)
				bSwap = true;
		}
	}
	else if (SecondPriority > FirstPriority)
	{
		bSwap = true;
	}

	if (bSwap)
	{
		CBaseEntity* pEnt = m_hUseEntities[index];
		m_hUseEntities[index] = m_hUseEntities[index+1];
		m_hUseEntities[index+1] = pEnt;
	}
}

// returns the priority of a usable entity
int CASW_Player::GetUsePriority(CBaseEntity* pEnt)
{
	// asw temp return this - until we ditch the concept of priority..
	return ASW_USE_PRIORITY_PICKUP;
}

// for switching weapons on the current marine
void CASW_Player::ASWSelectWeapon(CBaseCombatWeapon* pWeapon, int subtype)
{
	if (!pWeapon)
		return;

	CASW_Marine* pMarine = GetMarine();
	if (!pMarine)
	{
		SelectItem(pWeapon->GetName(), subtype);
		return;
	}

#ifndef CLIENT_DLL
	m_ASWLocal.m_hAutoAimTarget.Set(NULL);
#endif

	pMarine->Weapon_Switch(pWeapon, subtype);
}

// always return horizontal pitch (pitch was used for finding distance of crosshair from the centre of screen - now it's stored in roll (can return pitch safely now?))

const QAngle& CASW_Player::EyeAngles( )
{
	// revert to hl2 camera
#ifdef CLIENT_DLL
	if (asw_hl2_camera.GetBool() && engine->IsPlayingDemo())
#else
	if (asw_hl2_camera.GetBool())
#endif
	{
		return BaseClass::EyeAngles();
	}

	static QAngle angAdjustedEyes;

#ifdef CLIENT_DLL
	if ( IsLocalPlayer ( this ) )
	{
		angAdjustedEyes = BaseClass::EyeAngles();
	}
	else
	{
		angAdjustedEyes = m_angEyeAngles;
	}
#else
	angAdjustedEyes = BaseClass::EyeAngles();
#endif

#ifdef CLIENT_DLL
	if ( asw_allow_detach.GetBool() && GetMarine() )
	{
		return m_angEyeAngles;
	}
#endif

	if (GetMarine())
	{
		angAdjustedEyes.z = 0;
		CASW_Marine* pMarine = GetMarine();

		// if we're driving, return the angle
		if (pMarine->IsInVehicle())
		{
	#ifdef CLIENT_DLL
			if (pMarine->GetClientsideVehicle() && pMarine->GetClientsideVehicle()->GetEntity())
				return pMarine->GetClientsideVehicle()->GetEntity()->GetAbsAngles();
	#endif
			if (pMarine->GetASWVehicle() && pMarine->GetASWVehicle()->GetEntity())
				return pMarine->GetASWVehicle()->GetEntity()->GetAbsAngles();
		}
	}

	return angAdjustedEyes;
}

const QAngle& CASW_Player::EyeAnglesWithCursorRoll( )
{
	static QAngle angCursorEyes;
#ifdef CLIENT_DLL
	if ( IsLocalPlayer ( this ) )
	{
		angCursorEyes = BaseClass::EyeAngles();
	}
	else
	{
		angCursorEyes = m_angEyeAngles;
	}	
#else
	angCursorEyes = BaseClass::EyeAngles();
#endif
	return angCursorEyes;
}

void CASW_Player::AvoidPhysicsProps(CUserCmd *pCmd)
{
	if (GetMarine() && !GetMarine()->IsInVehicle())
		GetMarine()->AvoidPhysicsProps(pCmd);
}

void CASW_Player::SetAnimation( PLAYER_ANIM playerAnim )
{
	// playeranim state manages the marine animations
	return;
}

Vector	CASW_Player::EarPosition( void ) const
{
	// revert to hl2 camera
#ifdef CLIENT_DLL
	if (asw_hl2_camera.GetBool() && engine->IsPlayingDemo())
#else
	if (asw_hl2_camera.GetBool())
#endif
	{
		return BaseClass::EarPosition();
	}

	CASW_Marine *pMarine = dynamic_cast<CASW_Marine*>(m_hMarine.Get());
	if (pMarine)
	{
		return pMarine->EarPosition();
	}
	if (asw_rts_controls.GetBool())
	{
		return GetAbsOrigin();
	}
	return BaseClass::EarPosition();
}

bool CASW_Player::HasLiveMarines()
{
	if (!ASWGameRules())
		return false;
	CASW_Game_Resource* pGameResource = ASWGameResource();
	if (!pGameResource)
		return false;

	// loop through all marines, if we find a live one, bail
	for (int i=0;i<pGameResource->GetMaxMarineResources();i++)
	{
		CASW_Marine_Resource* pMR = pGameResource->GetMarineResource(i);
		if (!pMR || pMR->GetHealthPercent() <= 0)
			continue;
		if (pMR->GetCommander() == this)
			return true;
	}
	return false;
}

void CASW_Player::PlayerUse()
{
	// Was use pressed or released?
	if ( ! ((m_nButtons | m_afButtonPressed | m_afButtonReleased) & IN_USE) )
		return;

	if (!GetMarine() || GetMarine()->GetHealth()<=0)
		return;

	if ( m_afButtonPressed & IN_USE )
	{
		if (GetNumUseEntities() <= 0)
			return;

		CBaseEntity *pEnt = GetUseEntity(0);
		if (!pEnt)
			return;

		bool bCanTake = true;

		CASW_Pickup *pItem = dynamic_cast<CASW_Pickup*>(pEnt);
		if (pItem)
		{
			bCanTake = pItem->AllowedToPickup(GetMarine());

			if (bCanTake)
			{
				GetMarine()->SetStopTime(gpGlobals->curtime + 1.0f);
				GetMarine()->DoAnimationEvent(PLAYERANIMEVENT_PICKUP);
			}
		}

#ifdef GAME_DLL
		IASW_Server_Usable_Entity *pUsable = dynamic_cast<IASW_Server_Usable_Entity*>(pEnt);
		if (!pUsable)
			return;
		pUsable->ActivateUseIcon(this);
#endif
	}
}

void CASW_Player::StartWalking( void )
{
	SetMaxSpeed( ASW_MOVEMENT_WALK_SPEED );
	m_fIsWalking = true;
}

//-----------------------------------------------------------------------------
//-----------------------------------------------------------------------------
void CASW_Player::StopWalking( void )
{
	SetMaxSpeed( ASW_MOVEMENT_NORM_SPEED );
	m_fIsWalking = false;
}

// as HL2, but no sprinting
void CASW_Player::HandleSpeedChanges( void )
{
	int buttonsChanged = m_afButtonPressed | m_afButtonReleased;

	if( buttonsChanged & IN_WALK )
	{
		// The state of the WALK button has changed. 
		if( IsWalking() && !(m_afButtonPressed & IN_WALK) )
		{
			StopWalking();
		}
		else if( !IsWalking() && (m_afButtonPressed & IN_WALK) && !(m_nButtons & IN_DUCK) )
		{
			StartWalking();
		}
	}

	if ( IsWalking() && !(m_nButtons & IN_WALK)  ) 
		StopWalking();
}

CBaseEntity* CASW_Player::GetSoundscapeListener()
{
	if (GetMarine())
		return GetMarine();

	if (GetSpectatingMarine())
		return GetSpectatingMarine();

	return this;
}