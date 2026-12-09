#include "cbase.h"
#include "precache_register.h"
#include "particles_simple.h"
#include "iefx.h"
#include "dlight.h"
#include "view.h"
#include "fx.h"
#include "clientsideeffects.h"
#include "c_pixel_visibility.h"
#include "c_asw_flare_projectile.h"
#include "soundenvelope.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

//Precahce the effects
PRECACHE_REGISTER_BEGIN( GLOBAL, ASWPrecacheEffectFlares )
PRECACHE( MATERIAL, "swarm/effects/blueflare" )
PRECACHE( MATERIAL, "effects/yellowflare" )
PRECACHE( MATERIAL, "effects/yellowflare_noz" )
PRECACHE_REGISTER_END()


IMPLEMENT_CLIENTCLASS_DT( C_ASW_Flare_Projectile, DT_ASW_Flare_Projectile, CASW_Flare_Projectile )
	RecvPropFloat( RECVINFO( m_flTimeBurnOut ) ),
	RecvPropFloat( RECVINFO( m_flScale ) ),
	RecvPropInt( RECVINFO( m_bLight ) ),
	RecvPropInt( RECVINFO( m_bSmoke ) ),
END_RECV_TABLE()

// flares maintain a linked list of themselves, for quick checking for autoaim
C_ASW_Flare_Projectile* g_pHeadFlare = NULL;

ConVar asw_flare_r("asw_flare_r", "200", 0, "Colour of flares");
ConVar asw_flare_g("asw_flare_g", "200", 0, "Colour of flares");
ConVar asw_flare_b("asw_flare_b", "255", 0, "Colour of flares");

//-----------------------------------------------------------------------------
// Constructor
//-----------------------------------------------------------------------------
C_ASW_Flare_Projectile::C_ASW_Flare_Projectile() : CSimpleEmitter( "C_ASW_Flare_Projectile" )
{
	m_pParticle[0]	= NULL;
	m_pParticle[1]	= NULL;
	m_flTimeBurnOut	= 0.0f;
	m_pDLight = NULL;

	m_bLight		= true;
	m_bSmoke		= true;

	SetDynamicallyAllocated( false );
	m_queryHandle = 0;
	m_fStartLightTime = 0;
	m_fLightRadius = 0;

	// keep a linked list of flares (used for autoaim)
	if (g_pHeadFlare)
	{
		m_pNextFlare = g_pHeadFlare;
		g_pHeadFlare = this;
	}
	else
	{
		g_pHeadFlare = this;
		m_pNextFlare = NULL;
	}
}

C_ASW_Flare_Projectile::~C_ASW_Flare_Projectile( void )
{
	// remove ourselves from the linked list of flares
	if (g_pHeadFlare == this)
	{
		g_pHeadFlare = m_pNextFlare;
	}
	else
	{
		C_ASW_Flare_Projectile* pFlare = g_pHeadFlare;
		int k=0;
		while (pFlare != this && pFlare != NULL && k < 256)	// some paranoid checks (should always break out of the while anyway)
		{
			k++;
			if (pFlare->m_pNextFlare == this)
			{
				pFlare->m_pNextFlare = m_pNextFlare;		// pulled ourselves out of the list
				break;
			}
			pFlare = pFlare->m_pNextFlare;			
		}
	}

	if (m_pDLight)
	{
		m_pDLight->die		= gpGlobals->curtime;
		m_pDLight = NULL;
	}
}


//-----------------------------------------------------------------------------
// Purpose: 
// Input  : state - 
//-----------------------------------------------------------------------------
void C_ASW_Flare_Projectile::NotifyShouldTransmit( ShouldTransmitState_t state )
{
	if ( state == SHOULDTRANSMIT_END )
	{
		AddEffects( EF_NODRAW );
	}
	else if ( state == SHOULDTRANSMIT_START )
	{
		RemoveEffects( EF_NODRAW );
	}

	BaseClass::NotifyShouldTransmit( state );
}

//-----------------------------------------------------------------------------
// Purpose: 
// Input  : bool - 
//-----------------------------------------------------------------------------
void C_ASW_Flare_Projectile::OnDataChanged( DataUpdateType_t updateType )
{
	if ( updateType == DATA_UPDATE_CREATED )
	{
		SetSortOrigin( GetAbsOrigin() );
		SoundInit();
	}

	BaseClass::OnDataChanged( updateType );
}

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
void C_ASW_Flare_Projectile::RestoreResources( void )
{
	if ( m_pParticle[0] == NULL )
	{
		m_pParticle[0] = (SimpleParticle *) AddParticle( sizeof( SimpleParticle ), GetPMaterial( "swarm/effects/blueflare" ), GetEffectOrigin() );
		
		if ( m_pParticle[0] != NULL )
		{
			m_pParticle[0]->m_uchColor[0] = m_pParticle[0]->m_uchColor[1] = m_pParticle[0]->m_uchColor[2] = 0;
			m_pParticle[0]->m_flRoll		= random->RandomInt( 0, 360 );
			m_pParticle[0]->m_flRollDelta	= random->RandomFloat( 1.0f, 4.0f );
			m_pParticle[0]->m_flLifetime	= 0.0f;
			m_pParticle[0]->m_flDieTime		= 10.0f;
		}
		else
		{
			Assert(0);
		}
	}

	if ( m_pParticle[1] == NULL )
	{
		m_pParticle[1] = (SimpleParticle *) AddParticle( sizeof( SimpleParticle ), GetPMaterial( "effects/yellowflare_noz" ), GetEffectOrigin() );
		
		if ( m_pParticle[1] != NULL )
		{
			m_pParticle[1]->m_uchColor[0] = m_pParticle[1]->m_uchColor[1] = m_pParticle[1]->m_uchColor[2] = 0;
			m_pParticle[1]->m_flRoll		= random->RandomInt( 0, 360 );
			m_pParticle[1]->m_flRollDelta	= random->RandomFloat( 1.0f, 4.0f );
			m_pParticle[1]->m_flLifetime	= 0.0f;
			m_pParticle[1]->m_flDieTime		= 10.0f;
		}
		else
		{
			Assert(0);
		}
	}
}

//-----------------------------------------------------------------------------
// Purpose: 
// Input  : pParticle - 
//-----------------------------------------------------------------------------
void C_ASW_Flare_Projectile::NotifyDestroyParticle( Particle* pParticle )
{
	if ( pParticle == m_pParticle[0] )
	{
		m_pParticle[0] = NULL;
	}

	if ( pParticle == m_pParticle[1] )
	{
		m_pParticle[1] = NULL;
	}

	CSimpleEmitter::NotifyDestroyParticle( pParticle );
}

const Vector& C_ASW_Flare_Projectile::GetEffectOrigin()
{
	static Vector s_vecEffectPos;
	Vector forward, right, up;
	AngleVectors(GetAbsAngles(), &forward, &right, &up);
	s_vecEffectPos = GetAbsOrigin() + up * 5;
	return s_vecEffectPos;
}

//-----------------------------------------------------------------------------
// Purpose: 
// Input  : timeDelta - 
//-----------------------------------------------------------------------------
void C_ASW_Flare_Projectile::Update( float timeDelta )
{
	if ( !IsVisible() )
		return;

	CSimpleEmitter::Update( timeDelta );

	//Make sure our stored resources are up to date
	RestoreResources();

	//Don't do this if the console is down
	if ( timeDelta <= 0.0f )
		return;

	//Check for LOS
	pixelvis_queryparams_t params;
	params.Init(GetEffectOrigin());
	
	float visible = 0.0f;
	FOR_EACH_VALID_SPLITSCREEN_PLAYER( hh )
	{
		ACTIVE_SPLITSCREEN_PLAYER_GUARD( hh );

		visible = max( visible, PixelVisibility_FractionVisible( params, &m_queryHandle ) );
	}

	float	fColor;
	float	baseScale = m_flScale;

	//Account for fading out
	if ( ( m_flTimeBurnOut != -1.0f ) && ( ( m_flTimeBurnOut - gpGlobals->curtime ) <= 10.0f ) )
	{
		baseScale *= ( ( m_flTimeBurnOut - gpGlobals->curtime ) / 10.0f );

		CSoundEnvelopeController::GetController().SoundChangeVolume( m_pBurnSound, clamp<float>(0.6f * baseScale, 0, 0.6f), 0 );
	}

	bool bVisible = (baseScale < 0.01f || visible == 0.0f) ? false : true;
	//Clamp the scale if vanished
	if ( !bVisible )
	{
		if ( m_pParticle[0] != NULL )
		{	
			m_pParticle[0]->m_flDieTime		= gpGlobals->curtime;
			m_pParticle[0]->m_uchStartSize	= m_pParticle[0]->m_uchEndSize = 0;
			m_pParticle[0]->m_uchColor[0]	= 0;
			m_pParticle[0]->m_uchColor[1]	= 0;
			m_pParticle[0]->m_uchColor[2]	= 0;
		}

		if ( m_pParticle[1] != NULL )
		{	
			m_pParticle[1]->m_flDieTime		= gpGlobals->curtime;
			m_pParticle[1]->m_uchStartSize	= m_pParticle[1]->m_uchEndSize = 0;
			m_pParticle[1]->m_uchColor[0]	= 0;
			m_pParticle[1]->m_uchColor[1]	= 0;
			m_pParticle[1]->m_uchColor[2]	= 0;
		}
	}

	if ( baseScale < 0.01f )
		return;
	//
	// Dynamic light
	//

	if ( m_bLight )
	{
		if (m_fStartLightTime == 0)
		{
			m_fStartLightTime = gpGlobals->curtime;
		}
		if (!m_pDLight)
		{
			m_pDLight = effects->CL_AllocDlight( index );
			m_pDLight->color.r = asw_flare_r.GetInt();
			m_pDLight->color.g = asw_flare_g.GetInt();
			m_pDLight->color.b = asw_flare_b.GetInt();
			m_pDLight->color.exponent = 3;
		}

		m_pDLight->origin	= GetAbsOrigin() + Vector(0, 0, 5);	// make the dlight slightly higher than the flare, so it doesn't bury the light being so close to the ground

		if (m_fLightRadius < 8.0f)
		{
			m_fLightRadius += timeDelta * (1.0f + random->RandomFloat() * 36.0f);
			if (m_fLightRadius > 8.0f)
				m_fLightRadius = 8.0f;
		}
		m_pDLight->radius = baseScale * 120 * (m_fLightRadius/8.0f);

		if ( ( m_flTimeBurnOut != -1.0f ) && ( ( m_flTimeBurnOut - gpGlobals->curtime ) <= 4.0f ) )
		{
			// flicker as we're going out
			m_pDLight->die		= gpGlobals->curtime;
			m_pDLight = NULL;
		}
		else
		{
			m_pDLight->die		= gpGlobals->curtime + 30.0f;
		}
	}
	else
	{
		m_fStartLightTime = 0;
	}

	//
	// Smoke
	//

	if ( m_bSmoke )
	{
		Vector	smokeOrg = GetEffectOrigin();

		HACK_GETLOCALPLAYER_GUARD( "Spawning particles facing MainViewOrigin - need to spawn one per player?" );
		Vector	flareScreenDir = ( smokeOrg - MainViewOrigin() );
		VectorNormalize( flareScreenDir );

		smokeOrg = smokeOrg + ( flareScreenDir * 2.0f );
		smokeOrg[2] += baseScale * 4.0f;

		SimpleParticle *sParticle = (SimpleParticle *) AddParticle( sizeof( SimpleParticle ), GetPMaterial( "particle/particle_noisesphere" ), smokeOrg );
			
		if ( sParticle == NULL )
			return;

		sParticle->m_flLifetime		= 0.0f;
		sParticle->m_flDieTime		= 1.0f;
		
		sParticle->m_vecVelocity	= Vector( random->RandomFloat( -16.0f, 16.0f ), random->RandomFloat( -16.0f, 16.0f ), random->RandomFloat( 8.0f, 16.0f ) + 32.0f );

		fColor = random->RandomInt( 64, 128 );

		sParticle->m_uchColor[0]	= fColor;
		sParticle->m_uchColor[1]	= fColor;
		sParticle->m_uchColor[2]	= fColor+64;
		sParticle->m_uchStartAlpha	= random->RandomInt( 16, 32 );
		sParticle->m_uchEndAlpha	= 0;
		sParticle->m_uchStartSize	= random->RandomInt( 2, 4 );
		sParticle->m_uchEndSize		= sParticle->m_uchStartSize * 6.0f;
		sParticle->m_flRoll			= random->RandomInt( 0, 360 );
		sParticle->m_flRollDelta	= random->RandomFloat( -2.0f, 2.0f );
	}

	if ( !bVisible )
		return;

	//
	// Outer glow
	//

	Vector	offset;
	
	//Cause the base of the effect to shake
	offset.Random( -0.5f * baseScale, 0.5f * baseScale );
	offset += GetEffectOrigin();

	if ( m_pParticle[0] != NULL )
	{
		m_pParticle[0]->m_Pos			= offset;
		m_pParticle[0]->m_flLifetime	= 0.0f;
		m_pParticle[0]->m_flDieTime		= 2.0f;
		
		m_pParticle[0]->m_vecVelocity.Init();

		fColor = random->RandomInt( 100.0f, 128.0f ) * visible;

		m_pParticle[0]->m_uchColor[0]	= fColor;
		m_pParticle[0]->m_uchColor[1]	= fColor;
		m_pParticle[0]->m_uchColor[2]	= fColor;
		m_pParticle[0]->m_uchStartAlpha	= fColor;
		m_pParticle[0]->m_uchEndAlpha	= fColor;
		float fTimePercent = (gpGlobals->curtime - m_fStartLightTime) / 1.0f;
		if (fTimePercent > 1.0f)
			fTimePercent = 1.0f;
		m_pParticle[0]->m_uchStartSize	= fTimePercent * baseScale * (float) random->RandomInt( 16, 24 );
		m_pParticle[0]->m_uchEndSize	= m_pParticle[0]->m_uchStartSize;
		m_pParticle[0]->m_flRollDelta	= 0.0f;
		
		if ( random->RandomInt( 0, 4 ) == 3 )
		{
			m_pParticle[0]->m_flRoll	+= random->RandomInt( 2, 8 );
		}
	}

	//
	// Inner core
	//

	//Cause the base of the effect to shake
	offset.Random( -1.0f * baseScale, 1.0f * baseScale );
	offset += GetEffectOrigin();

	if ( m_pParticle[1] != NULL )
	{
		m_pParticle[1]->m_Pos			= offset;
		m_pParticle[1]->m_flLifetime	= 0.0f;
		m_pParticle[1]->m_flDieTime		= 2.0f;
		
		m_pParticle[1]->m_vecVelocity.Init();

		fColor = 255 * visible;

		m_pParticle[1]->m_uchColor[0]	= fColor;
		m_pParticle[1]->m_uchColor[1]	= fColor;
		m_pParticle[1]->m_uchColor[2]	= fColor;
		m_pParticle[1]->m_uchStartAlpha	= fColor;
		m_pParticle[1]->m_uchEndAlpha	= fColor;
		m_pParticle[1]->m_uchStartSize	= baseScale * (float) random->RandomInt( 2, 4 );
		m_pParticle[1]->m_uchEndSize	= m_pParticle[0]->m_uchStartSize;
		m_pParticle[1]->m_flRoll		= random->RandomInt( 0, 360 );
	}
}

void C_ASW_Flare_Projectile::OnRestore()
{
	BaseClass::OnRestore();
	SoundInit();	
}

void C_ASW_Flare_Projectile::UpdateOnRemove()
{
	BaseClass::UpdateOnRemove();
	SoundShutdown();
}

void C_ASW_Flare_Projectile::SoundInit()
{
	// play flare start sound!!
	CPASAttenuationFilter filter( this );

	EmitSound("ASW_Flare.IgniteFlare");

	// Bring up the flare burning loop sound
	if( !m_pBurnSound )
	{
		m_pBurnSound = CSoundEnvelopeController::GetController().SoundCreate( filter, entindex(), "ASW_Flare.FlareLoop" );
		CSoundEnvelopeController::GetController().Play( m_pBurnSound, 0.0, 100 );
		CSoundEnvelopeController::GetController().SoundChangeVolume( m_pBurnSound, 0.6, 2.0 );
	}
}

void C_ASW_Flare_Projectile::SoundShutdown()
{	
	if ( m_pBurnSound )
	{
		CSoundEnvelopeController::GetController().SoundDestroy( m_pBurnSound );
		m_pBurnSound = NULL;
	}
}
