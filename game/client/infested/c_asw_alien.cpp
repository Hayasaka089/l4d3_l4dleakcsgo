#include "cbase.h"
#include "c_asw_alien.h"
#include "eventlist.h"
#include "decals.h"
#include "soundemittersystem/isoundemittersystembase.h"
#include "c_asw_generic_emitter_entity.h"
#include "c_asw_marine_resource.h"
#include "c_asw_marine.h"
#include "c_asw_game_resource.h"
#include "asw_shareddefs.h"
#include "tier0/vprof.h"
#include "c_asw_fx.h"
#include "datacache/imdlcache.h"
#include "baseparticleentity.h"
#include "c_asw_clientragdoll.h"
#include "asw_util_shared.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

#define ASW_GIB_ASAP 1.0f

ConVar asw_drone_gib_time_min("asw_drone_gib_time_min", "3.0", 0, "Minimum time a Swarm Drone ragdoll will stay around before gibbing");
ConVar asw_drone_gib_time_max("asw_drone_gib_time_max", "4.0", 0, "Maximum time a Swarm Drone ragdoll will stay around before gibbing");
ConVar asw_directional_shadows("asw_directional_shadows", "1", 0, "Whether aliens should have flashlight directional shadows");
ConVar asw_alien_shadows("asw_alien_shadows", "0", 0, "If set to one, aliens will always have shadows (WARNING: Big fps cost when lots of aliens are active)");

// autoaiming at aliens
CUtlVector<IASW_Client_Aim_Target*>	g_ClientAimTargets;

IMPLEMENT_CLIENTCLASS_DT(C_ASW_Alien, DT_ASW_Alien, CASW_Alien)
	RecvPropBool(RECVINFO(m_bElectroStunned)),
	RecvPropBool(RECVINFO(m_bOnFire)),
	RecvPropBool(RECVINFO(m_bGibber)),
END_RECV_TABLE()

C_ASW_Alien::C_ASW_Alien()
{
	m_bStepSideLeft = false;
	m_nLastSetModel = 0;
	m_fLastElectroStunEffect = 0;
	m_fLastCustomContribution = 0;
	m_vecLastCustomDir = vec3_origin;
	m_iLastCustomFrame = -1;
	m_bClientOnFire = false;
	m_vecLastRenderedPos = vec3_origin;
	m_pBurningEffect = NULL;

	g_ClientAimTargets.AddToTail(this);
}


C_ASW_Alien::~C_ASW_Alien()
{
	g_ClientAimTargets.FindAndRemove(this);

	m_bOnFire = false;
	UpdateFireEmitters();
}


void C_ASW_Alien::FireEvent( const Vector& origin, const QAngle& angles, int event, const char *options )
{
	if (event == AE_MARINE_FOOTSTEP)
	{
		Vector vel;
		EstimateAbsVelocity( vel );
		surfacedata_t *pSurface = GetGroundSurface();
		if (pSurface)
			MarineStepSound( pSurface, GetAbsOrigin(), vel );
	}
	else if (event == AE_REMOVE_CLIENT_AIM)
	{
		g_ClientAimTargets.FindAndRemove(this);
	}
	BaseClass::FireEvent(origin, angles, event, options);
}

void C_ASW_Alien::MarineStepSound( surfacedata_t *psurface, const Vector &vecOrigin, const Vector &vecVelocity )
{
	int	fWalking;
	float fvol;
	Vector knee;
	Vector feet;
	float height;
	float speed;
	float velrun;
	float velwalk;
	float flduck;
	int	fLadder;

	if ( GetFlags() & (FL_FROZEN|FL_ATCONTROLS))
		return;

	if ( GetMoveType() == MOVETYPE_NOCLIP || GetMoveType() == MOVETYPE_OBSERVER )
		return;

	speed = VectorLength( vecVelocity );
	float groundspeed = Vector2DLength( vecVelocity.AsVector2D() );

	// determine if we are on a ladder
	fLadder = ( GetMoveType() == MOVETYPE_LADDER );

	// UNDONE: need defined numbers for run, walk, crouch, crouch run velocities!!!!	
	if ( ( GetFlags() & FL_DUCKING) || fLadder )
	{
		velwalk = 60;		// These constants should be based on cl_movespeedkey * cl_forwardspeed somehow
		velrun = 80;		
		flduck = 100;
	}
	else
	{
		velwalk = 90;
		velrun = 220;
		flduck = 0;
	}

	bool onground = true; //( GetFlags() & FL_ONGROUND );
	bool movingalongground = ( groundspeed > 0.0f );
	bool moving_fast_enough =  ( speed >= velwalk );

	// To hear step sounds you must be either on a ladder or moving along the ground AND
	// You must be moving fast enough
	//Msg("og=%d ma=%d mf=%d\n", onground, movingalongground, moving_fast_enough);
	if ( !moving_fast_enough || !(fLadder || ( onground && movingalongground )) )
			return;

//	MoveHelper()->PlayerSetAnimation( PLAYER_WALK );

	fWalking = speed < velrun;		

	VectorCopy( vecOrigin, knee );
	VectorCopy( vecOrigin, feet );

	height = 72.0f; // bad

	knee[2] = vecOrigin[2] + 0.2 * height;

	// find out what we're stepping in or on...
	if ( fLadder )
	{
		psurface = physprops->GetSurfaceData( physprops->GetSurfaceIndex( "ladder" ) );
		fvol = 0.5;
	}
	else if ( enginetrace->GetPointContents( knee ) & MASK_WATER )
	{
		static int iSkipStep = 0;

		if ( iSkipStep == 0 )
		{
			iSkipStep++;
			return;
		}

		if ( iSkipStep++ == 3 )
		{
			iSkipStep = 0;
		}
		psurface = physprops->GetSurfaceData( physprops->GetSurfaceIndex( "wade" ) );
		fvol = 0.65;
	}
	else if ( enginetrace->GetPointContents( feet ) & MASK_WATER )
	{
		psurface = physprops->GetSurfaceData( physprops->GetSurfaceIndex( "water" ) );
		fvol = fWalking ? 0.2 : 0.5;		
	}
	else
	{
		if ( !psurface )
			return;

		switch ( psurface->game.material )
		{
		default:
		case CHAR_TEX_CONCRETE:						
			fvol = fWalking ? 0.2 : 0.5;
			break;

		case CHAR_TEX_METAL:	
			fvol = fWalking ? 0.2 : 0.5;
			break;

		case CHAR_TEX_DIRT:
			fvol = fWalking ? 0.25 : 0.55;
			break;

		case CHAR_TEX_VENT:	
			fvol = fWalking ? 0.4 : 0.7;
			break;

		case CHAR_TEX_GRATE:
			fvol = fWalking ? 0.2 : 0.5;
			break;

		case CHAR_TEX_TILE:	
			fvol = fWalking ? 0.2 : 0.5;
			break;

		case CHAR_TEX_SLOSH:
			fvol = fWalking ? 0.2 : 0.5;
			break;
		}
	}

	// play the sound
	// 65% volume if ducking
	if ( GetFlags() & FL_DUCKING )
	{
		fvol *= 0.65;
	}

	PlayStepSound( feet, psurface, fvol, false );
}


surfacedata_t* C_ASW_Alien::GetGroundSurface()
{
	//
	// Find the name of the material that lies beneath the player.
	//
	Vector start, end;
	VectorCopy( GetAbsOrigin(), start );
	VectorCopy( start, end );

	// Straight down
	end.z -= 38; // was 64

	// Fill in default values, just in case.
	
	Ray_t ray;
	ray.Init( start, end, GetCollideable()->OBBMins(), GetCollideable()->OBBMaxs() );

	trace_t	trace;
	UTIL_TraceRay( ray, MASK_NPCSOLID_BRUSHONLY, this, COLLISION_GROUP_NPC, &trace );

	if ( trace.fraction == 1.0f )
		return NULL;	// no ground
	
	return physprops->GetSurfaceData( trace.surface.surfaceProps );
}

void C_ASW_Alien::PlayStepSound( Vector &vecOrigin, surfacedata_t *psurface, float fvol, bool force )
{
	if ( !psurface )
		return;

	unsigned short stepSoundName = m_bStepSideLeft ? psurface->sounds.stepleft : psurface->sounds.stepright;
	m_bStepSideLeft = !m_bStepSideLeft;

	if ( !stepSoundName )
		return;

	const char *pSoundName = physprops->GetString( stepSoundName );
	CSoundParameters params;
	if ( !CBaseEntity::GetParametersForSound( pSoundName, params, NULL ) )
		return;

	// do the surface dependent sound
	CLocalPlayerFilter filter;

	EmitSound_t ep;
	ep.m_nChannel = CHAN_BODY;
	ep.m_pSoundName = params.soundname;
	ep.m_flVolume = fvol;
	ep.m_SoundLevel = params.soundlevel;
	ep.m_nFlags = 0;
	ep.m_nPitch = params.pitch * 0.7f;	// drone plays 'deeper' footstep sounds
	ep.m_pOrigin = &vecOrigin;

	EmitSound( filter, entindex(), ep );	

	DoAlienFootstep(vecOrigin, fvol);
}

// plays alien type specific footstep sound
void C_ASW_Alien::DoAlienFootstep(Vector &vecOrigin, float fvol)
{
	CSoundParameters params;
	if ( !CBaseEntity::GetParametersForSound( "ASW_Drone.FootstepSoft", params, NULL ) )
		return;

	CLocalPlayerFilter filter;

	// do the alienfleshy foot sound
	EmitSound_t ep2;
	ep2.m_nChannel = CHAN_AUTO;
	ep2.m_pSoundName = params.soundname;
	ep2.m_flVolume = fvol * 0.2f;
	ep2.m_SoundLevel = params.soundlevel;
	ep2.m_nFlags = 0;
	ep2.m_nPitch = params.pitch;
	ep2.m_pOrigin = &vecOrigin;

	EmitSound( filter, entindex(), ep2 );
}

C_BaseAnimating * C_ASW_Alien::BecomeRagdollOnClient( void )
{
	//Msg("[C] C_ASW_Alien::BecomeRagdollOnClient on fire? %d / %d", ( GetFlags() & FL_ONFIRE ), m_bOnFire.Get());
	C_BaseAnimating* pEnt = BaseClass::BecomeRagdollOnClient();
	C_ASW_ClientRagdoll* pRagdoll = dynamic_cast<C_ASW_ClientRagdoll*>(pEnt);
	if (pRagdoll)
	{
		pRagdoll->AddEffects(EF_NOSHADOW);

		// make this ragdoll gib after a short time
		if ( m_bGibber )
		{
			// force instant gib
			pRagdoll->m_fASWGibTime = ASW_GIB_ASAP;
		}
		else
		{
			pRagdoll->m_fASWGibTime = gpGlobals->curtime + random->RandomFloat(asw_drone_gib_time_min.GetFloat(), asw_drone_gib_time_max.GetFloat());
		}

		if (m_bOnFire.Get())
		{
			pRagdoll->AddFlag( FL_ONFIRE );

			// spawn some emitter(s) burning us
			for (int i=0;i<ASW_NUM_FIRE_EMITTERS;i++)
			{
				C_ASW_Emitter *pEmitter = new C_ASW_Emitter;
				if (pEmitter)
				{
					if (pEmitter->InitializeAsClientEntity( NULL, RENDER_GROUP_TRANSLUCENT_ENTITY ))
					{
						Q_snprintf(pEmitter->m_szTemplateName, sizeof(pEmitter->m_szTemplateName), "envfireslow");
						pEmitter->m_fScale = 1.0f;
						pEmitter->m_bEmit = true;
						pEmitter->CreateEmitter();
						pEmitter->SetAbsOrigin(pRagdoll->WorldSpaceCenter());			
						pEmitter->SetAbsAngles(QAngle(0,0,0));
						pEmitter->SetDieTime(pRagdoll->m_fASWGibTime);						
						pEmitter->ClientAttach(pRagdoll, "corpsefire");
					}
				}
			}
		}
		else
		{
			// make it bleed
			int iNumBleeds = random->RandomInt(2,4);
			for (int i=0;i<iNumBleeds;i++)
			{
				C_ASW_Emitter *pEmitter = new C_ASW_Emitter;
				if (pEmitter)
				{
					if (pEmitter->InitializeAsClientEntity( NULL, RENDER_GROUP_TRANSLUCENT_ENTITY ))
					{
						// randomly pick a jet, a drip or a burst
						float f = random->RandomFloat();
						if (f < 0.33f)
							Q_snprintf(pEmitter->m_szTemplateName, sizeof(pEmitter->m_szTemplateName), "dronebloodjet");
						else if (f < 0.66f)
							Q_snprintf(pEmitter->m_szTemplateName, sizeof(pEmitter->m_szTemplateName), "dronebloodburst");
						else
							Q_snprintf(pEmitter->m_szTemplateName, sizeof(pEmitter->m_szTemplateName), "droneblooddroplets");
						pEmitter->m_fScale = 1.0f;
						pEmitter->m_bEmit = true;
						pEmitter->CreateEmitter();
						pEmitter->SetAbsOrigin(pRagdoll->WorldSpaceCenter());			
						pEmitter->SetAbsAngles(pRagdoll->GetAbsAngles());

						// randomly pick an attach point
						int iAttach = random->RandomInt(0, 7);
						switch (iAttach)
						{
							case 0: pEmitter->ClientAttach(pRagdoll, "bleed1"); break;
							case 1: pEmitter->ClientAttach(pRagdoll, "bleed2"); break;
							case 2: pEmitter->ClientAttach(pRagdoll, "bleed3"); break;
							case 3: pEmitter->ClientAttach(pRagdoll, "bleed4"); break;
							case 4: pEmitter->ClientAttach(pRagdoll, "bleed5"); break;
							case 5: pEmitter->ClientAttach(pRagdoll, "bleedjaw1"); break;
							case 6: pEmitter->ClientAttach(pRagdoll, "bleedleg1"); break;
							case 7: pEmitter->ClientAttach(pRagdoll, "bleedleg2"); break;
						}
						
						pEmitter->SetDieTime(pRagdoll->m_fASWGibTime);	// stop emitting once the ragdoll gibs
					}
					else
					{
						pEmitter->Release();
					}
				}
			}

			// if we're going to ragdoll, create a big blood spurt now so players get feedback about killing this alien
			if ( !m_bGibber )
			{
				pRagdoll->ParticleProp()->Create( "drone_death", PATTACH_ABSORIGIN_FOLLOW );
			}
		}
	}
	return pRagdoll;
}

C_ClientRagdoll *C_ASW_Alien::CreateClientRagdoll( bool bRestoring )
{
	return new C_ASW_ClientRagdoll( bRestoring );
}

// shadow direction test
bool C_ASW_Alien::GetShadowCastDirection( Vector *pDirection, ShadowType_t shadowType ) const			
{ 	
	VPROF_BUDGET( "C_ASW_Alien::GetShadowCastDistance", VPROF_BUDGETGROUP_ASW_CLIENT );

	if (!asw_directional_shadows.GetBool())
		return false;
	
	if (m_fLastCustomContribution > 0)
	{
		Vector vecDir = m_vecLastCustomDir;
		vecDir += (*pDirection) * (1.0f - m_fLastCustomContribution);
		vecDir.NormalizeInPlace();
		pDirection->x = vecDir.x;
		pDirection->y = vecDir.y;
		pDirection->z = vecDir.z;
		return true;
	}
	return false;	
}

ShadowType_t C_ASW_Alien::ShadowCastType()
{	
	if (asw_alien_shadows.GetBool())
		return BaseClass::ShadowCastType();
	float fContribution = 0;
	Vector vecDir = vec3_origin;
	GetShadowFromFlashlight(vecDir, fContribution);
	m_fLastCustomContribution = fContribution;
	m_vecLastCustomDir = vecDir;
	m_iLastCustomFrame = gpGlobals->framecount;
	if (m_fLastCustomContribution <= 0)
	{
		return SHADOWS_NONE;
	}
	return BaseClass::ShadowCastType();
}

void C_ASW_Alien::GetShadowFromFlashlight(Vector &vecDir, float &fContribution) const
{
	if (gpGlobals->framecount == m_iLastCustomFrame)
	{
		return;
	}
	
	if ( ASWGameResource() )
	{
		// go through all marines
		int iMaxMarines = ASWGameResource()->GetMaxMarineResources();
		for (int i=0;i<iMaxMarines;i++)
		{
			C_ASW_Marine_Resource *pMR = ASWGameResource()->GetMarineResource(i);
			C_ASW_Marine *pMarine = pMR ? pMR->GetMarineEntity() : NULL;
			if (pMarine && pMarine->m_pFlashlight)	// if this is a marine with a flashlight
			{
				Vector diff = WorldSpaceCenter() - pMarine->EyePosition();
				if (diff.Length() < 700.0f)
				{
					diff.NormalizeInPlace();
					Vector vecMarineFacing(0,0,0);
					AngleVectors(pMarine->GetAbsAngles(), &vecMarineFacing);
					float dot = vecMarineFacing.Dot(diff);
					if (dot > 0.2)	// if the flashlight is facing us
					{
						vecDir += dot * diff;
						fContribution += (dot - 0.2f) * 1.25f;
					}
				}
			}
		}
	}
}

void C_ASW_Alien::PostDataUpdate( DataUpdateType_t updateType )
{	
	BaseClass::PostDataUpdate(updateType);
	// If this entity was new, then latch in various values no matter what.
	if ( updateType == DATA_UPDATE_CREATED )
	{
		// We want to think every frame.
		SetNextClientThink( CLIENT_THINK_ALWAYS );
	}
}


void C_ASW_Alien::ClientThink()
{
	BaseClass::ClientThink();

	// asw temp fix demo playback 
	//ASWUpdateClientSideAnimation();

	m_vecLastRenderedPos = WorldSpaceCenter();

	if (m_bElectroStunned && gpGlobals->curtime > m_fLastElectroStunEffect + 0.5f)
	{
		m_fLastElectroStunEffect = gpGlobals->curtime;
		// apply electro stun effect
		HACK_GETLOCALPLAYER_GUARD( "C_ASW_Alien::ClientThink FX_ElectroStun" );
		FX_ElectroStun(this);
	}

	UpdateFireEmitters();
}

// asw - test always advancing the frames
void C_ASW_Alien::ASWUpdateClientSideAnimation()
{
	if ( GetSequence() != -1 )
	{
		// latch old values
		//OnLatchInterpolatedVariables( LATCH_ANIMATION_VAR );
		// move frame forward
		//FrameAdvance( 0.0f ); // 0 means to use the time we last advanced instead of a constant

		CStudioHdr *hdr = GetModelPtr();
		float cyclerate = hdr ? GetSequenceCycleRate( hdr, GetSequence() ) : 1.0f;
		float addcycle = gpGlobals->frametime * cyclerate * m_flPlaybackRate;
		float flNewCycle = GetCycle() + addcycle;
		m_flAnimTime = gpGlobals->curtime;

		if ( (flNewCycle < 0.0f) || (flNewCycle >= 1.0f) ) 
		{	
			if (flNewCycle >= 1.0f)	// asw
				ReachedEndOfSequence(); // asw
			if ( IsSequenceLooping( hdr, GetSequence() ) )
			{
				flNewCycle -= (int)(flNewCycle);
			}
			else
			{
				flNewCycle = (flNewCycle < 0.0f) ? 0.0f : 1.0f;
			}
		}

		SetCycle( flNewCycle );
	}
}

void C_ASW_Alien::UpdateFireEmitters()
{
	bool bOnFire = (m_bOnFire.Get() && !IsEffectActive(EF_NODRAW));
	if (bOnFire != m_bClientOnFire)
	{
		m_bClientOnFire = bOnFire;
		if (m_bClientOnFire)
		{
#ifdef INFESTED_FIRE
			// spawn some emitter(s) burning us
			for (int i=0;i<ASW_NUM_FIRE_EMITTERS;i++)
			{
				C_ASW_Emitter *pEmitter = new C_ASW_Emitter;
				if (pEmitter)
				{
					if (pEmitter->InitializeAsClientEntity( NULL, RENDER_GROUP_TRANSLUCENT_ENTITY ))
					{
						Q_snprintf(pEmitter->m_szTemplateName, sizeof(pEmitter->m_szTemplateName), "envfireslow");
						pEmitter->m_fScale = 1.0f;
						pEmitter->m_bEmit = true;
						pEmitter->CreateEmitter();
						pEmitter->SetAbsOrigin(WorldSpaceCenter());			
						pEmitter->SetAbsAngles(QAngle(0,0,0));
						pEmitter->SetParent(this);
					}
					m_hFireEmitters[i] = pEmitter;
				}
			}
			ASW_AttachFireToHitboxes(this, ASW_NUM_FIRE_EMITTERS-1, 1.0f);
#endif
			if ( !m_pBurningEffect )
			{
				m_pBurningEffect = UTIL_ASW_CreateFireEffect( this );
			}
			EmitSound( "ASWFire.BurningFlesh" );
		}
		else
		{
#ifdef INFESTED_FIRE
			// get rid of our emitters
			for (int i=0;i<ASW_NUM_FIRE_EMITTERS;i++)
			{
				if (m_hFireEmitters[i].Get())
				{
					m_hFireEmitters[i]->m_bEmit = false;
					m_hFireEmitters[i]->SetDieTime(gpGlobals->curtime);
					m_hFireEmitters[i] = NULL;
				}
			}		
#endif
			if ( m_pBurningEffect )
			{
				ParticleProp()->StopEmission( m_pBurningEffect );
				m_pBurningEffect = NULL;
			}
			StopSound("ASWFire.BurningFlesh");
			if ( C_BaseEntity::IsAbsQueriesValid() )
				EmitSound("ASWFire.StopBurning");
		}
	}
}

void C_ASW_Alien::UpdateOnRemove( void )
{
	BaseClass::UpdateOnRemove();
	m_bOnFire = false;
	UpdateFireEmitters();
}

int C_ASW_Alien::DrawModel( int flags )
{
	m_vecLastRenderedPos = WorldSpaceCenter();

	return BaseClass::DrawModel(flags);
}