//===== Copyright © 1996-2005, Valve Corporation, All rights reserved. ======//
//
// Purpose: 
//
// $NoKeywords: $
//
//===========================================================================//
#include "cbase.h"
#include "view.h"
#include "model_types.h"
#include "ivrenderview.h"
#include "engine/ivmodelinfo.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

#define VIEWER_PADDING	80.0f

class C_FuncAreaPortalWindow : public C_BaseEntity
{
public:
	DECLARE_CLIENTCLASS();
	DECLARE_CLASS( C_FuncAreaPortalWindow, C_BaseEntity );


// Overrides.
public:
	RenderableTranslucencyType_t ComputeTranslucencyType( void );
	virtual int		DrawModel( int flags, const RenderableInstance_t &instance );
	virtual bool	ShouldReceiveProjectedTextures( int flags );
#ifdef TERROR
	virtual void	GetRenderBounds( Vector &mins, Vector &maxs );
#endif

private:

	float			GetDistanceBlend();

public:
	float			m_flFadeStartDist;	// Distance at which it starts fading (when <= this, alpha=m_flTranslucencyLimit).
	float			m_flFadeDist;		// Distance at which it becomes solid.

	// 0-1 value - minimum translucency it's allowed to get to.
	float			m_flTranslucencyLimit;

	int				m_iBackgroundModelIndex;
};



IMPLEMENT_CLIENTCLASS_DT( C_FuncAreaPortalWindow, DT_FuncAreaPortalWindow, CFuncAreaPortalWindow )
	RecvPropFloat( RECVINFO( m_flFadeStartDist ) ),
	RecvPropFloat( RECVINFO( m_flFadeDist ) ),
	RecvPropFloat( RECVINFO( m_flTranslucencyLimit ) ),
	RecvPropInt( RECVINFO( m_iBackgroundModelIndex ) )
END_RECV_TABLE()


RenderableTranslucencyType_t C_FuncAreaPortalWindow::ComputeTranslucencyType( void )
{
	return RENDERABLE_IS_TRANSLUCENT;
}

int C_FuncAreaPortalWindow::DrawModel( int flags, const RenderableInstance_t &instance )
{
	if ( !m_bReadyToDraw )
		return 0;

	if( !GetModel() )
		return 0;

	// Make sure we're a brush model.
	int modelType = modelinfo->GetModelType( GetModel() );
	if( modelType != mod_brush )
		return 0;

	// Draw the fading version.
	float flBlendAlpha = GetDistanceBlend(); 
	if ( flBlendAlpha == 0.0f )
		return 0;

#ifdef TERROR
	const float flPreviousBlend = render->GetBlend();
#endif
	render->SetBlend( flBlendAlpha );
	render->DrawBrushModel( 
		this, 
		(model_t *)GetModel(), 
		GetAbsOrigin(), 
		GetAbsAngles(), 
		!!(flags & STUDIO_TRANSPARENCY) );

	// Draw the optional foreground model next.
	// Only use the alpha in the texture from the thing in the front.
	if (m_iBackgroundModelIndex >= 0)
	{
		render->SetBlend( 1 );
		model_t *pBackground = ( model_t * )modelinfo->GetModel( m_iBackgroundModelIndex );
		if( pBackground && modelinfo->GetModelType( pBackground ) == mod_brush )
		{
			render->DrawBrushModel( 
				this, 
				pBackground, 
				GetAbsOrigin(), 
				GetAbsAngles(), 
				!!(flags & STUDIO_TRANSPARENCY) );
		}
	}

#ifdef TERROR
	// Do not leak the window's alpha into other translucent renderables.
	render->SetBlend( flPreviousBlend );
#endif
	return 1;
}

#ifdef TERROR
void C_FuncAreaPortalWindow::GetRenderBounds( Vector &mins, Vector &maxs )
{
	BaseClass::GetRenderBounds( mins, maxs );
	// The cover may lie exactly on the portal plane. Register it on both
	// sides so it remains visible when the far-side area is culled.
	if ( m_iBackgroundModelIndex > 0 )
	{
		const model_t *pBackground = modelinfo->GetModel( m_iBackgroundModelIndex );
		if ( pBackground && modelinfo->GetModelType( pBackground ) == mod_brush )
		{
			Vector bgMins, bgMaxs;
			modelinfo->GetModelRenderBounds( pBackground, bgMins, bgMaxs );
			VectorMin( mins, bgMins, mins );
			VectorMax( maxs, bgMaxs, maxs );
		}
	}
	mins -= Vector( VIEWER_PADDING, VIEWER_PADDING, VIEWER_PADDING );
	maxs += Vector( VIEWER_PADDING, VIEWER_PADDING, VIEWER_PADDING );
}
#endif

float C_FuncAreaPortalWindow::GetDistanceBlend()
{
	// Get the viewer's distance to us.
	float flDist = CollisionProp()->CalcDistanceFromPoint( CurrentViewOrigin() );
	C_BasePlayer *local = C_BasePlayer::GetLocalPlayer();
	if ( local )
	{
		flDist *= local->GetFOVDistanceAdjustFactor();
	}
	
	return RemapValClamped( flDist, m_flFadeStartDist, m_flFadeDist, m_flTranslucencyLimit, 1 );
}

bool C_FuncAreaPortalWindow::ShouldReceiveProjectedTextures( int flags )
{
	return false;
}


