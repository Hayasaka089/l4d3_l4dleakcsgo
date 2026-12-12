// Copyright (c) 2007 Turtle Rock Studios, Inc.

#include "cbase.h"
#include "functionproxy.h"
#include "clientterrorplayer.h"
#include "c_baseviewmodel.h"
#include "engine/ienginetrace.h"
#include "materialsystem/imaterial.h"
#include "materialsystem/imaterialvar.h"

#include "imaterialproxydict.h"
// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"


//--------------------------------------------------------------------------------------------------------
static C_BaseEntity *GetCharacterMaterialOwner( C_BaseEntity *entity, bool *viewmodel = NULL )
{
	for ( int depth = 0; entity && depth < 8; ++depth )
	{
		if ( ToTerrorPlayer( entity ) || dynamic_cast<C_ClientRagdoll *>( entity ) )
			return entity;

		if ( viewmodel && dynamic_cast<C_BaseViewModel *>( entity ) )
			*viewmodel = true;

		C_BaseEntity *owner = entity->GetOwnerEntity();
		if ( !owner )
			owner = entity->GetMoveParent();
		if ( owner == entity )
			break;
		if ( !owner )
			return entity;
		entity = owner;
	}
	return NULL;
}

class CProxyBurn : public CResultProxy
{
public:
	bool Init( IMaterial *pMaterial, KeyValues *pKeyValues );
	void OnBind( void *pC_BaseEntity );
};


//--------------------------------------------------------------------------------------------------------
bool CProxyBurn::Init( IMaterial *pMaterial, KeyValues *pKeyValues )
{
	if (!CResultProxy::Init( pMaterial, pKeyValues ))
		return false;

	return true;
}


//--------------------------------------------------------------------------------------------------------
void CProxyBurn::OnBind( void *pC_BaseEntity )
{
	Assert( m_pResult );
	C_BaseEntity *pEntity = pC_BaseEntity ? GetCharacterMaterialOwner( BindArgToEntity( pC_BaseEntity ) ) : NULL;
	C_TerrorPlayer *player = ToTerrorPlayer( pEntity );
	if ( player )
	{
		float burnPercent = player->GetBurnPercent();
		SetFloatResult( burnPercent );
	}
	else
	{
		C_ClientRagdoll *pRagdoll = dynamic_cast< C_ClientRagdoll * >( pEntity );
		if ( pRagdoll )
		{
			SetFloatResult( pRagdoll->m_burnPercent );
		}
		else
		{
			SetFloatResult( 0.0f );
		}
	}
}


//--------------------------------------------------------------------------------------------------------
EXPOSE_MATERIAL_PROXY( CProxyBurn, BurnLevel );


//--------------------------------------------------------------------------------------------------------
class CProxyScreenSpaceBurn : public CResultProxy
{
public:
	bool Init( IMaterial *pMaterial, KeyValues *pKeyValues );
	void OnBind( void *pC_BaseEntity );
};


//--------------------------------------------------------------------------------------------------------
bool CProxyScreenSpaceBurn::Init( IMaterial *pMaterial, KeyValues *pKeyValues )
{
	if (!CResultProxy::Init( pMaterial, pKeyValues ))
		return false;

	return true;
}


//--------------------------------------------------------------------------------------------------------
void CProxyScreenSpaceBurn::OnBind( void *pC_BaseEntity )
{
	if (!pC_BaseEntity)
		return;

	Assert( m_pResult );

	C_BaseEntity *pEntity = BindArgToEntity( pC_BaseEntity );
	C_TerrorPlayer *player = ToTerrorPlayer( pEntity );
	if ( player )
	{
		float burnPercent = MIN( 1, player->GetBurnPercent() * 10 );
		SetFloatResult( burnPercent );
	}
	else
	{
		SetFloatResult( 0.0f );
	}
}


//--------------------------------------------------------------------------------------------------------
EXPOSE_MATERIAL_PROXY( CProxyScreenSpaceBurn, ScreenSpaceBurnLevel );


//--------------------------------------------------------------------------------------------------------
class CProxyBBQ : public CResultProxy
{
public:
	bool Init( IMaterial *pMaterial, KeyValues *pKeyValues );
	void OnBind( void *pC_BaseEntity );
};


//--------------------------------------------------------------------------------------------------------
bool CProxyBBQ::Init( IMaterial *pMaterial, KeyValues *pKeyValues )
{
	if (!CResultProxy::Init( pMaterial, pKeyValues ))
		return false;

	return true;
}


//--------------------------------------------------------------------------------------------------------
void CProxyBBQ::OnBind( void *pC_BaseEntity )
{
	Assert( m_pResult );
	C_BaseEntity *pEntity = pC_BaseEntity ? GetCharacterMaterialOwner( BindArgToEntity( pC_BaseEntity ) ) : NULL;
	C_TerrorPlayer *player = ToTerrorPlayer( pEntity );
	if ( player )
	{
		float bbqPercent = player->GetBBQPercent();
		SetFloatResult( bbqPercent );
	}
	else
	{
		C_ClientRagdoll *pRagdoll = dynamic_cast< C_ClientRagdoll * >( pEntity );
		if ( pRagdoll )
		{
			SetFloatResult( pRagdoll->m_bbqPercent );
		}
		else
		{
			SetFloatResult( 1.0f );
		}
	}
}


//--------------------------------------------------------------------------------------------------------
EXPOSE_MATERIAL_PROXY( CProxyBBQ, BBQLevel );

static ConVar r_character_wetness( "r_character_wetness", "-1", FCVAR_CHEAT,
	"Override the Character shader moisture (-1 uses the world, 0 dry, 1 wet).", true, -1, true, 1 );
static ConVar r_character_scorch( "r_character_scorch", "-1", FCVAR_CHEAT,
	"Override Character scorching (-1 uses burn damage, 0 clean, 1 charred).", true, -1, true, 1 );

extern bool IsTerrorCharacterExposedToRain( C_BaseEntity *entity, const Vector &position );

namespace
{
struct CharacterMoisture_t
{
	EHANDLE owner;
	float bands[8];
	bool submerged[8];
	bool rain;
	float lastUpdate;
	float nextSample;
	float scorch;
	int frame;
};

CUtlVector<CharacterMoisture_t> s_characterMoisture;

IMaterialVar *FindCharacterVar( IMaterial *material, const char *name )
{
	bool found;
	IMaterialVar *var = material->FindVar( name, &found, false );
	return found ? var : NULL;
}

CharacterMoisture_t &CharacterMoistureFor( C_BaseEntity *entity )
{
	for ( int i = s_characterMoisture.Count() - 1; i >= 0; --i )
	{
		CharacterMoisture_t &state = s_characterMoisture[i];
		if ( !state.owner.Get() || state.lastUpdate > gpGlobals->curtime )
			s_characterMoisture.FastRemove( i );
		else if ( state.owner.Get() == entity )
			return state;
	}

	CharacterMoisture_t state = {};
	state.owner = entity;
	state.frame = -1;
	state.lastUpdate = gpGlobals->curtime;
	return s_characterMoisture[s_characterMoisture.AddToTail( state )];
}
}

void ResetTerrorCharacterMoistureHistory()
{
	s_characterMoisture.RemoveAll();
}

class CCharacterWetnessProxy : public IMaterialProxy
{
public:
	bool Init( IMaterial *material, KeyValues *settings ) OVERRIDE
	{
		m_material = material;
		m_bands[0] = FindCharacterVar( material, "$wetbands0" );
		m_bands[1] = FindCharacterVar( material, "$wetbands1" );
		m_wetState = FindCharacterVar( material, "$wetstate" );
		m_boneCount = FindCharacterVar( material, "$wetbonecount" );
		m_dryTime = FindCharacterVar( material, "$wetdrytime" );
		m_rainRate = FindCharacterVar( material, "$wetrainrate" );
		m_scorch = FindCharacterVar( material, "$scorchstate" );
		m_scorchTime = FindCharacterVar( material, "$scorchrecovertime" );
		return true;
	}

	void OnBind( void *bindArg ) OVERRIDE
	{
		bool viewmodel = false;
		IClientRenderable *renderable = static_cast<IClientRenderable *>( bindArg );
		C_BaseEntity *entity = renderable ? renderable->GetIClientUnknown()->GetBaseEntity() : NULL;
		entity = GetCharacterMaterialOwner( entity, &viewmodel );
		float bands[8] = {};
		float z = 0, height = 1, scorch = 0;

		if ( entity && entity->GetRefEHandle().IsValid() && gpGlobals )
		{
			Vector mins, maxs;
			entity->GetRenderBounds( mins, maxs );
			z = entity->GetAbsOrigin().z + mins.z;
			height = MAX( maxs.z - mins.z, 1.0f );

			CharacterMoisture_t &state = CharacterMoistureFor( entity );
			if ( state.frame != gpGlobals->framecount )
			{
				const float now = gpGlobals->curtime;
				const float dt = clamp( now - state.lastUpdate, 0.0f, 1.0f );
				state.frame = gpGlobals->framecount;
				state.lastUpdate = now;

				if ( now >= state.nextSample )
				{
					const Vector origin = entity->GetAbsOrigin();
					state.rain = IsTerrorCharacterExposedToRain( entity, Vector( origin.x, origin.y, z + height ) );
					for ( int band = 0; band < ARRAYSIZE( state.bands ); ++band )
					{
						const Vector point( origin.x, origin.y, z + height * ( band + 0.5f ) / ARRAYSIZE( state.bands ) );
						state.submerged[band] = ( enginetrace->GetPointContents( point ) & MASK_WATER ) != 0;
					}
					state.nextSample = now + 0.2f;
				}

				const float dry = MAX( m_dryTime ? m_dryTime->GetFloatValue() : 30.0f, 0.1f );
				const float rain = MAX( m_rainRate ? m_rainRate->GetFloatValue() : 0.2f, 0.0f );
				for ( int band = 0; band < ARRAYSIZE( state.bands ); ++band )
				{
					state.bands[band] = state.submerged[band] ? 1.0f :
						clamp( state.bands[band] + dt * ( state.rain ? rain : -1.0f / dry ), 0.0f, 1.0f );
				}

				const C_TerrorPlayer *player = ToTerrorPlayer( entity );
				const C_ClientRagdoll *ragdoll = dynamic_cast<C_ClientRagdoll *>( entity );
				const bool onFire = ( entity->GetFlags() & FL_ONFIRE ) != 0;
				const float burn = player ? player->GetBurnPercent() : ragdoll ? ragdoll->m_burnPercent : ( onFire ? 1.0f : 0.0f );
				const float recover = MAX( m_scorchTime ? m_scorchTime->GetFloatValue() : 40.0f, 0.1f );
				state.scorch = MAX( clamp( burn, 0.0f, 1.0f ), state.scorch - dt / recover );
			}

			for ( int band = 0; band < ARRAYSIZE( bands ); ++band )
				bands[band] = viewmodel ? 0.5f * ( state.bands[4] + state.bands[5] ) : state.bands[band];
			scorch = state.scorch;
		}

		if ( m_wetState )
			m_wetState->SetVecValue( z, 0, 0, 1.0f / height );
		if ( m_bands[0] )
			m_bands[0]->SetVecValue( bands[0], bands[1], bands[2], bands[3] );
		if ( m_bands[1] )
			m_bands[1]->SetVecValue( bands[4], bands[5], bands[6], bands[7] );
		if ( m_boneCount )
			m_boneCount->SetIntValue( 0 );
		if ( m_scorch )
			m_scorch->SetFloatValue( scorch );
	}

	IMaterial *GetMaterial() OVERRIDE { return m_material; }
	void Release() OVERRIDE { delete this; }

private:
	IMaterial *m_material;
	IMaterialVar *m_bands[2];
	IMaterialVar *m_wetState;
	IMaterialVar *m_boneCount;
	IMaterialVar *m_dryTime;
	IMaterialVar *m_rainRate;
	IMaterialVar *m_scorch;
	IMaterialVar *m_scorchTime;
};

EXPOSE_MATERIAL_PROXY( CCharacterWetnessProxy, CharacterWetness );


