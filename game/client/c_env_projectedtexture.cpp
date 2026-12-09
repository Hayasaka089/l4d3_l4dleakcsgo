//====== Copyright © 1996-2003, Valve Corporation, All rights reserved. =======
//
// Purpose: 
//
//=============================================================================

#include "cbase.h"
#include "c_env_projected_texture.h"
#include "shareddefs.h"
#include "materialsystem/imesh.h"
#include "materialsystem/imaterial.h"
#include "view.h"
#include "iviewrender.h"
#include "view_shared.h"
#include "texture_group_names.h"
#include "tier0/icommandline.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"


//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------


IMPLEMENT_CLIENTCLASS_DT( C_EnvProjectedTexture, DT_EnvProjectedTexture, CEnvProjectedTexture )
	RecvPropEHandle( RECVINFO( m_hTargetEntity )	),
	RecvPropBool(	 RECVINFO( m_bState )			),
	RecvPropFloat(	 RECVINFO( m_flLightFOV )		),
	RecvPropBool(	 RECVINFO( m_bEnableShadows )	),
	RecvPropBool(	 RECVINFO( m_bLightOnlyTarget ) ),
	RecvPropBool(	 RECVINFO( m_bLightWorld )		),
	RecvPropBool(	 RECVINFO( m_bCameraSpace )		),
	RecvPropVector(	 RECVINFO( m_LinearFloatLightColor )		),
	RecvPropFloat(	 RECVINFO( m_flAmbient )		),
	RecvPropString(  RECVINFO( m_SpotlightTextureName ) ),
	RecvPropInt(	 RECVINFO( m_nSpotlightTextureFrame ) ),
	RecvPropFloat(	 RECVINFO( m_flNearZ )	),
	RecvPropFloat(	 RECVINFO( m_flFarZ )	),
	RecvPropInt(	 RECVINFO( m_nShadowQuality )	),
END_RECV_TABLE()

C_EnvProjectedTexture::C_EnvProjectedTexture( void )
{
	m_LightHandle = CLIENTSHADOW_INVALID_HANDLE;
	m_bSimpleProjection = false;
	m_LightColor.r = m_LightColor.g = m_LightColor.b = m_LightColor.a = 255;
	m_flProjectionSize = 500.0f;
	m_flRotation = 0.0f;
#ifdef TERROR
	AddToEntityList( ENTITY_LIST_SIMULATE );
#endif
}

C_EnvProjectedTexture *C_EnvProjectedTexture::Create()
{
	C_EnvProjectedTexture *pTexture = new C_EnvProjectedTexture();
	pTexture->m_flNearZ = 4.0f;
	pTexture->m_flFarZ = 2000.0f;
	pTexture->m_bLightWorld = true;
	pTexture->m_bLightOnlyTarget = false;
	pTexture->m_bSimpleProjection = true;
	pTexture->m_nShadowQuality = 1;
	pTexture->m_flLightFOV = 10.0f;
	pTexture->m_LightColor.r = 255;
	pTexture->m_LightColor.g = 255;
	pTexture->m_LightColor.b = 255;
	pTexture->m_LightColor.a = 255;
	pTexture->m_bEnableShadows = false;
	pTexture->m_bCameraSpace = false;
	pTexture->SetAbsAngles( QAngle( 90, 0, 0 ) );
	pTexture->m_bState = true;
	pTexture->m_flProjectionSize = 500.0f;
	pTexture->m_flRotation = 0.0f;
	return pTexture;
}

void C_EnvProjectedTexture::SetMaterial( IMaterial *pMaterial )
{
	if ( pMaterial != m_ProjectedMaterial )
		m_ProjectedMaterial.Init( pMaterial );
}

void C_EnvProjectedTexture::SetLightColor( byte r, byte g, byte b, byte a )
{
	m_LightColor.r = r;
	m_LightColor.g = g;
	m_LightColor.b = b;
	m_LightColor.a = a;
}

void C_EnvProjectedTexture::SetSize( float flSize )
{
	m_flProjectionSize = flSize;
}

void C_EnvProjectedTexture::SetRotation( float flRotation )
{
	m_flRotation = flRotation;
}

C_EnvProjectedTexture::~C_EnvProjectedTexture( void )
{
	ShutDownLightHandle();
}

void C_EnvProjectedTexture::ShutDownLightHandle( void )
{
	// Clear out the light
	if( m_LightHandle != CLIENTSHADOW_INVALID_HANDLE )
	{
		if ( m_bSimpleProjection )
			g_pClientShadowMgr->DestroyProjection( m_LightHandle );
		else
			g_pClientShadowMgr->DestroyFlashlight( m_LightHandle );
		m_LightHandle = CLIENTSHADOW_INVALID_HANDLE;
	}
}

//-----------------------------------------------------------------------------
// Purpose: 
// Input  : updateType - 
//-----------------------------------------------------------------------------
void C_EnvProjectedTexture::OnDataChanged( DataUpdateType_t updateType )
{
	UpdateLight( true );
	BaseClass::OnDataChanged( updateType );
}

void C_EnvProjectedTexture::UpdateLight( bool bForceUpdate )
{
	if ( m_bState == false
#ifdef TERROR
		|| IsDormant()
#endif
		)
	{
		if ( m_LightHandle != CLIENTSHADOW_INVALID_HANDLE )
		{
			ShutDownLightHandle();
		}

		return;
	}

	Vector vForward, vRight, vUp, vPos = GetAbsOrigin();
	FlashlightState_t state;

#ifdef TERROR
	// A map projection can be updated without a resolvable local player.
	AngleVectors( GetAbsAngles(), &vForward, &vRight, &vUp );
	if ( m_hTargetEntity.Get() )
	{
		C_BasePlayer *pPlayer = m_bCameraSpace ? C_BasePlayer::GetLocalPlayer( engine->IsLocalPlayerResolvable() ? GET_ACTIVE_SPLITSCREEN_SLOT() : 0 ) : NULL;
		if ( pPlayer )
		{
			Vector vPlayerForward, vPlayerRight, vPlayerUp;
			AngleVectors( pPlayer->GetAbsAngles(), &vPlayerForward, &vPlayerRight, &vPlayerUp );
			matrix3x4_t matRotation;
			AngleMatrix( GetLocalAngles(), matRotation );
			VectorIRotate( vPlayerForward, matRotation, vForward );
			VectorIRotate( vPlayerRight, matRotation, vRight );
			VectorIRotate( vPlayerUp, matRotation, vUp );
			const float dist = ( m_hTargetEntity->GetAbsOrigin() - GetAbsOrigin() ).Length();
			vPos = m_hTargetEntity->GetAbsOrigin() - vForward * dist;
		}
		else
		{
			Vector direction = m_hTargetEntity->GetAbsOrigin() - GetAbsOrigin();
			if ( VectorNormalize( direction ) > 0.0f )
			{
				QAngle angles;
				VectorAngles( direction, angles );
				AngleVectors( angles, &vForward, &vRight, &vUp );
			}
		}
	}
#else
	if ( m_hTargetEntity != NULL )
	{
		if ( m_bCameraSpace )
		{
			const QAngle &angles = GetLocalAngles();

			C_BasePlayer *pPlayer = C_BasePlayer::GetLocalPlayer();
			if( pPlayer )
			{
				const QAngle playerAngles = pPlayer->GetAbsAngles();
				
				Vector vPlayerForward, vPlayerRight, vPlayerUp;
				AngleVectors( playerAngles, &vPlayerForward, &vPlayerRight, &vPlayerUp );

            	matrix3x4_t	mRotMatrix;
				AngleMatrix( angles, mRotMatrix );

				VectorITransform( vPlayerForward, mRotMatrix, vForward );
				VectorITransform( vPlayerRight, mRotMatrix, vRight );
				VectorITransform( vPlayerUp, mRotMatrix, vUp );

				float dist = (m_hTargetEntity->GetAbsOrigin() - GetAbsOrigin()).Length();
				vPos = m_hTargetEntity->GetAbsOrigin() - vForward*dist;

				VectorNormalize( vForward );
				VectorNormalize( vRight );
				VectorNormalize( vUp );
			}
		}
		else
		{
			vForward = m_hTargetEntity->GetAbsOrigin() - GetAbsOrigin();
			VectorNormalize( vForward );

			// JasonM - unimplemented
			Assert (0);

			//Quaternion q = DirectionToOrientation( dir );


			//
			// JasonM - set up vRight, vUp
			//

//			VectorNormalize( vRight );
//			VectorNormalize( vUp );
		}
	}
	else
	{
		AngleVectors( GetAbsAngles(), &vForward, &vRight, &vUp );
	}

#endif

	state.m_fHorizontalFOVDegrees = m_flLightFOV;
	state.m_fVerticalFOVDegrees = m_flLightFOV;

	state.m_vecLightOrigin = vPos;
	BasisToQuaternion( vForward, vRight, vUp, state.m_quatOrientation );

	state.m_fQuadraticAtten = 0.0;
	state.m_fLinearAtten = 100;
	state.m_fConstantAtten = 0.0f;
	if ( m_bSimpleProjection )
	{
		state.m_pProjectedMaterial = m_ProjectedMaterial;
		state.m_flProjectionSize = m_flProjectionSize;
		state.m_flProjectionRotation = m_flRotation;
		state.m_Color[0] = m_LightColor.r / 255.0f;
		state.m_Color[1] = m_LightColor.g / 255.0f;
		state.m_Color[2] = m_LightColor.b / 255.0f;
		state.m_Color[3] = m_LightColor.a / 255.0f;
	}
	else
	{
		state.m_pProjectedMaterial = NULL;
		state.m_Color[0] = m_LinearFloatLightColor.x;
		state.m_Color[1] = m_LinearFloatLightColor.y;
		state.m_Color[2] = m_LinearFloatLightColor.z;
		state.m_Color[3] = 0.0f; // fixme: need to make ambient work m_flAmbient;
	}
	state.m_NearZ = m_flNearZ;
	state.m_FarZ = m_flFarZ;
#ifdef TERROR
	state.m_FarZAtten = m_flFarZ;
	state.m_bShareBetweenSplitscreenPlayers = true;
	extern ConVar r_flashlightdepthres;
	state.m_flShadowMapResolution = r_flashlightdepthres.GetFloat();
#endif
	state.m_flShadowSlopeScaleDepthBias = g_pMaterialSystemHardwareConfig->GetShadowSlopeScaleDepthBias();
	state.m_flShadowDepthBias = g_pMaterialSystemHardwareConfig->GetShadowDepthBias();
	state.m_bEnableShadows = m_bEnableShadows;
	state.m_pSpotlightTexture = m_bSimpleProjection ? NULL : materials->FindTexture( m_SpotlightTextureName, TEXTURE_GROUP_OTHER, false );
	state.m_nSpotlightTextureFrame = m_nSpotlightTextureFrame;

	state.m_nShadowQuality = m_nShadowQuality; // Allow entity to affect shadow quality

	if ( m_LightHandle == CLIENTSHADOW_INVALID_HANDLE )
	{
		m_LightHandle = m_bSimpleProjection ? g_pClientShadowMgr->CreateProjection( state ) : g_pClientShadowMgr->CreateFlashlight( state );
	}
	else
	{
		#ifndef TERROR
		if ( m_hTargetEntity != NULL || bForceUpdate == true )
#endif
		{
			if ( m_bSimpleProjection )
				g_pClientShadowMgr->UpdateProjectionState( m_LightHandle, state );
			else
				g_pClientShadowMgr->UpdateFlashlightState( m_LightHandle, state );
		}
	}

	#ifdef TERROR
	if ( m_LightHandle == CLIENTSHADOW_INVALID_HANDLE )
		return;
#endif

	if ( !m_bSimpleProjection )
	{
		if ( m_bLightOnlyTarget )
			g_pClientShadowMgr->SetFlashlightTarget( m_LightHandle, m_hTargetEntity );
		else
			g_pClientShadowMgr->SetFlashlightTarget( m_LightHandle, NULL );
	}

	g_pClientShadowMgr->SetFlashlightLightWorld( m_LightHandle, m_bLightWorld );

	if ( bForceUpdate == false )
	{
		g_pClientShadowMgr->UpdateProjectedTexture( m_LightHandle, true );
	}
}

#ifdef TERROR
void C_EnvProjectedTexture::OnSetDormant( bool bDormant )
{
	BaseClass::OnSetDormant( bDormant );
	if ( bDormant )
		ShutDownLightHandle();
	else
		UpdateLight( true );
}
#endif

bool C_EnvProjectedTexture::Simulate( void )
{
	UpdateLight( false );

	BaseClass::Simulate();
	return true;
}

