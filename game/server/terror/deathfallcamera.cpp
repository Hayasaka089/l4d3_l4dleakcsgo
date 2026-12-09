// DeathFallCamera.cpp
// Copyright (c) 2008 Valve Corporation.

#include "cbase.h"
#include "functorutils.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

#define CAMERA_HIDEHUD_BITS ( HIDEHUD_WEAPONSELECTION | HIDEHUD_FLASHLIGHT | HIDEHUD_HEALTH | \
	HIDEHUD_PLAYERDEAD | HIDEHUD_NEEDSUIT | HIDEHUD_MISCSTATUS | HIDEHUD_CROSSHAIR | HIDEHUD_VEHICLE_CROSSHAIR | HIDEHUD_INVEHICLE )

//--------------------------------------------------------------------------------------------------------
class CDeathFallCamera : public CBaseEntity
{
public:
	DECLARE_CLASS( CDeathFallCamera, CBaseEntity );

	CDeathFallCamera()
	{
		m_fov = 90;
		m_fovSpeed = 1;
	}

	void Spawn( void );
	virtual void UpdateOnRemove( void );

	// Always transmit to clients so they know where to move the view to
	virtual int UpdateTransmitState();

	DECLARE_DATADESC();

	// Input handlers
	void InputEnable( inputdata_t &inputdata );
	void InputDisable( inputdata_t &inputdata );
	void InputTransfer( inputdata_t &inputdata );

private:

	void Enable( CBasePlayer *player );
	void Disable( CBasePlayer *player );

	// Hayasaka890: preserve only the state this camera owns, separately for each viewer.
	struct ViewerState
	{
		CHandle<CBasePlayer> player;
		EHANDLE weapon;
		int hideHUD;
		bool drawViewmodel;
		bool frozen;
		bool weaponNoDraw;
	};
	CUtlVector<ViewerState> m_viewers;
	int FindViewer( CBasePlayer *player ) const;

	float m_fov;
	float m_fovSpeed;
};


//--------------------------------------------------------------------------------------------------------
LINK_ENTITY_TO_CLASS( point_deathfall_camera, CDeathFallCamera );


//--------------------------------------------------------------------------------------------------------
BEGIN_DATADESC( CDeathFallCamera )

	// Inputs
	DEFINE_INPUTFUNC( FIELD_VOID, "Enable", InputEnable ),
	DEFINE_INPUTFUNC( FIELD_VOID, "Disable", InputDisable ), // Hayasaka890
	DEFINE_INPUTFUNC( FIELD_VOID, "Transfer", InputTransfer ),

	DEFINE_KEYFIELD( m_fov, FIELD_FLOAT, "fov" ),
	DEFINE_KEYFIELD( m_fovSpeed, FIELD_FLOAT, "fov_rate" ),

END_DATADESC()


//--------------------------------------------------------------------------------------------------------
void CDeathFallCamera::Spawn( void )
{
	BaseClass::Spawn();

	SetMoveType( MOVETYPE_NOCLIP );
	SetSolid( SOLID_NONE );								// Remove model & collisions
	SetRenderAlpha( 0 );								// The engine won't draw this model if this is set to 0 and blending is on
	m_nRenderMode = kRenderTransTexture;

	DispatchUpdateTransmitState();
}


//--------------------------------------------------------------------------------------------------------
int CDeathFallCamera::UpdateTransmitState( void )
{
	return SetTransmitState( FL_EDICT_ALWAYS );
}


//--------------------------------------------------------------------------------------------------------
void CDeathFallCamera::InputEnable( inputdata_t &inputdata )
{
	CBasePlayer *player = ToBasePlayer( inputdata.pActivator );
	if ( !player )
		return;

	Enable( player );
}


//--------------------------------------------------------------------------------------------------------
int CDeathFallCamera::FindViewer( CBasePlayer *player ) const
{
	for ( int i = 0; i < m_viewers.Count(); ++i )
		if ( m_viewers[i].player.Get() == player )
			return i;
	return -1;
}

void CDeathFallCamera::InputDisable( inputdata_t &inputdata )
{
	CBasePlayer *player = ToBasePlayer( inputdata.pActivator );
	if ( player )
		Disable( player );
}

void CDeathFallCamera::InputTransfer( inputdata_t &inputdata )
{
	CBasePlayer *player = ToBasePlayer( inputdata.pActivator );
	CBasePlayer *oldPlayer = ToBasePlayer( inputdata.pCaller );
	if ( !player || player == oldPlayer )
		return;

	const int index = oldPlayer ? FindViewer( oldPlayer ) : -1;
	if ( index >= 0 )
	{
		// The replacement copies the hidden viewmodel and may inherit the same weapon.
		const ViewerState previous = m_viewers[index];
		Disable( oldPlayer );
		player->m_Local.m_bDrawViewmodel = previous.drawViewmodel;
		if ( previous.weapon.Get() && previous.weapon.Get() == player->GetActiveWeapon() &&
			!previous.weaponNoDraw )
			player->GetActiveWeapon()->RemoveEffects( EF_NODRAW );
	}
	Enable( player );
}

void CDeathFallCamera::Disable( CBasePlayer *player )
{
	const int index = FindViewer( player );
	if ( index < 0 )
		return;
	const ViewerState previous = m_viewers[index];
	m_viewers.FastRemove( index );
	// Do not release control owned by a different, newer scripted camera.
	if ( player->GetViewEntity() != this )
		return;
	player->SetViewEntity( NULL );
	if ( player->GetFOVOwner() == this )
	{
		player->ClearZoomOwner();
		player->SetFOV( player, 0 );
	}
	player->m_Local.m_iHideHUD = ( player->m_Local.m_iHideHUD & ~CAMERA_HIDEHUD_BITS ) | previous.hideHUD;
	player->m_Local.m_bDrawViewmodel = previous.drawViewmodel;
	if ( !previous.frozen )
		player->EnableControl( true );
	if ( previous.weapon.Get() && previous.weapon.Get() == player->GetActiveWeapon() && !previous.weaponNoDraw )
		player->GetActiveWeapon()->RemoveEffects( EF_NODRAW );
}

void CDeathFallCamera::UpdateOnRemove( void )
{
	// Release every viewer before the EHANDLE/view entity becomes invalid.
	while ( m_viewers.Count() )
	{
		CBasePlayer *player = m_viewers.Tail().player.Get();
		if ( player )
			Disable( player );
		else
			m_viewers.Remove( m_viewers.Count() - 1 );
	}
	BaseClass::UpdateOnRemove();
}

void CDeathFallCamera::Enable( CBasePlayer *player )
{
	if ( !player )
		return;
	if ( FindViewer( player ) >= 0 && player->GetViewEntity() == this )
		return;
	// Remove stale viewer records left by a disconnected client or an external camera switch.
	for ( int i = m_viewers.Count() - 1; i >= 0; --i )
		if ( !m_viewers[i].player.Get() || m_viewers[i].player.Get() == player )
			m_viewers.FastRemove( i );

	ViewerState previous;
	previous.player = player;
	previous.weapon = player->GetActiveWeapon();
	previous.hideHUD = player->m_Local.m_iHideHUD & CAMERA_HIDEHUD_BITS;
	previous.drawViewmodel = player->m_Local.m_bDrawViewmodel;
	previous.frozen = ( player->GetFlags() & FL_FROZEN ) != 0;
	previous.weaponNoDraw = previous.weapon.Get() && previous.weapon.Get()->IsEffectActive( EF_NODRAW );
	m_viewers.AddToTail( previous );

	// Hide the player's viewmodel
	if ( player->GetActiveWeapon() )
	{
		player->GetActiveWeapon()->AddEffects( EF_NODRAW );
	}

	player->EnableControl( false );
	player->m_Local.m_bDrawViewmodel = false;
	player->SetViewEntity( this );
	player->m_Local.m_iHideHUD |= CAMERA_HIDEHUD_BITS;

	if ( player->GetFOVOwner() && player->GetFOVOwner() != player )
	{
		player->ClearZoomOwner();
	}
	player->SetFOV( this, m_fov, m_fovSpeed );
}


//--------------------------------------------------------------------------------------------------------
