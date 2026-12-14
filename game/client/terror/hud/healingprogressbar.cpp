//========= Copyright © 1996-2005, Valve Corporation, All rights reserved. ============//
//
// Purpose: 
//
//=============================================================================//

#include "cbase.h"
#include "hudelement.h"
#include <vgui_controls/panel.h>
#include <vgui_controls/imagepanel.h>
#include <vgui/isurface.h>
#include "iconpanel.h"
#include "clientmode_csnormal.h"
#include "clientterrorplayer.h"
#include "terrorgamerules.h"
#include <vgui/ilocalize.h>
#include "survivorbot/survivorbotclient.h"
#include "clientsurvivordeathmodel.h"
#include "c_basetoggle.h" // for C_ButtonTimed
#include "c_pointscriptusetarget.h"
#include "progressbarpanel.h"

// NOTE: This has to be the last file included!
#include "terror/TerrorControlResource.h"
#include "tier0/memdbgon.h"


ConVar cl_drawprogressbar( "cl_drawprogressbar", "1", 0, "Draw progress bar when healing" );

//--------------------------------------------------------------------------------------------------------
ProgressBarPanel::ProgressBarPanel( vgui::Panel *parent, const char *panelName ) : vgui::Panel( parent, panelName )
{
	m_flProgressPercent = 0.0f;

	m_iBarMaterial = 0;
	m_bClassicBar = false;
	m_gap = m_borderThickness = m_shadowThickness = 0;
}

ProgressBarPanel::~ProgressBarPanel()
{
	if ( m_iBarMaterial > 0 && vgui::surface() )
		vgui::surface()->DestroyTextureID( m_iBarMaterial );
}

void ProgressBarPanel::SetProgress( float progressPercent )
{
	// Hayasaka890: malformed or stale action progress must never create invalid UVs.
	const float fraction = IsFinite( progressPercent ) ? clamp( progressPercent, 0.0f, 1.0f ) : 0.0f;
	if ( m_flProgressPercent != fraction )
	{
		m_flProgressPercent = fraction;
		Repaint();
	}
}

void ProgressBarPanel::ApplySettings( KeyValues *inResourceData )
{
	CEG_PROTECT_VIRTUAL( ProgressBarPanel_ApplySettings );

	BaseClass::ApplySettings( inResourceData );

	const char *pszBarTexture = inResourceData->GetString( "image", "" );
	// L4D1 specifies a plain VGUI bar in its original resource, not an image.
	m_bClassicBar = !pszBarTexture[0] && inResourceData->FindKey( "fill_color" ) != NULL;
	if ( m_bClassicBar )
	{
		m_borderColor = inResourceData->GetColor( "border_color" );
		m_fillColor = inResourceData->GetColor( "fill_color" );
		m_emptyColor = inResourceData->GetColor( "empty_color" );
		m_shadowColor = inResourceData->GetColor( "shadow_color" );
		m_gap = MAX( 0, inResourceData->GetInt( "gap", 0 ) );
		m_borderThickness = MAX( 0, inResourceData->GetInt( "border_thickness", 0 ) );
		m_shadowThickness = MAX( 0, inResourceData->GetInt( "shadow_thickness", 0 ) );
		SetPaintBackgroundEnabled( true );
	}
	if ( !pszBarTexture[0] )
	{
		// Hayasaka890: style switches must not retain the previous image.
		if ( m_iBarMaterial > 0 )
			vgui::surface()->DestroyTextureID( m_iBarMaterial );
		m_iBarMaterial = 0;
		Repaint();
		return;
	}

	// LoadTerrorControlResource normalizes ImagePanel names for scheme()->GetImage.
	// This custom control instead binds a MATERIAL directly: restore its vgui/ root.
	// Accept both original retail paths and normalized paths, without double prefixing.
	char material[MAX_PATH];
	Q_strncpy( material, pszBarTexture, sizeof( material ) );
	V_FixSlashes( material, '/' );
	const char *relative = material;
	if ( !Q_strnicmp( relative, "../vgui/", 8 ) )
		relative += 3;
	char fullName[MAX_PATH];
	if ( !Q_strnicmp( relative, "vgui/", 5 ) )
		Q_strncpy( fullName, relative, sizeof( fullName ) );
	else
		Q_snprintf( fullName, sizeof( fullName ), "vgui/%s", relative );

	if ( m_iBarMaterial <= 0 )
		m_iBarMaterial = vgui::surface()->CreateNewTextureID();
	vgui::surface()->DrawSetTextureFile( m_iBarMaterial, fullName, true, false );
	SetPaintBackgroundEnabled( true );
	Repaint();
}

void ProgressBarPanel::PaintBackground()
{
	int wide, tall;
	GetSize( wide, tall );
	if ( wide <= 0 || tall <= 0 )
		return;
	if ( m_bClassicBar )
	{
		// Respect the original resource colors, border, gap and shadow.
		const int limit = MIN( wide, tall ) / 2;
		const int border = MIN( m_borderThickness, limit );
		const int shadow = MIN( m_shadowThickness, limit );
		const int inset = border + MIN( m_gap, MAX( 0, limit - border ) );
		surface()->DrawSetColor( m_shadowColor );
		if ( shadow > 0 )
		{
			surface()->DrawFilledRect( shadow, tall - shadow, wide, tall );
			surface()->DrawFilledRect( wide - shadow, shadow, wide, tall );
		}
		const int right = wide - shadow, bottom = tall - shadow;
		surface()->DrawSetColor( m_borderColor );
		for ( int i = 0; i < border && right - i > i && bottom - i > i; ++i )
			surface()->DrawOutlinedRect( i, i, right - i, bottom - i );
		if ( right > inset * 2 && bottom > inset * 2 )
		{
			const int x2 = right - inset, y2 = bottom - inset;
			surface()->DrawSetColor( m_emptyColor );
			surface()->DrawFilledRect( inset, inset, x2, y2 );
			const int filled = inset + RoundFloatToInt( ( x2 - inset ) * m_flProgressPercent );
			surface()->DrawSetColor( m_fillColor );
			if ( filled > inset )
				surface()->DrawFilledRect( inset, inset, filled, y2 );
		}
		return;
	}
	if ( m_iBarMaterial <= 0 || m_flProgressPercent <= 0.0f )
		return;
	if ( g_pMatSystemSurface && IsErrorMaterial( g_pMatSystemSurface->DrawGetTextureMaterial( m_iBarMaterial ) ) )
		return; // Hayasaka890: do not paint the engine's missing-material placeholder.

	const int barWide = clamp( RoundFloatToInt( wide * m_flProgressPercent ), 0, wide );
	if ( barWide <= 0 )
		return;

	surface()->DrawSetColor( Color(255,255,255,255) );
	surface()->DrawSetTexture( m_iBarMaterial );
	// Preserve original artwork and crop it, rather than rescaling the whole image.
	surface()->DrawTexturedSubRect( 0, 0, barWide, tall, 0.0f, 0.0f, float( barWide ) / wide, 1.0f );
}

//--------------------------------------------------------------------------------------------------------
class CHudProgressBar : public vgui::EditablePanel, public CHudElement
{
public:
	DECLARE_CLASS_SIMPLE( CHudProgressBar, vgui::EditablePanel );

	CHudProgressBar( const char *name );

	// vgui overrides
	virtual bool ShouldDraw( void );
	virtual void OnThink( void );
	virtual void Paint( void );
	virtual void ApplySchemeSettings( vgui::IScheme *pScheme );
	void SetIcon( const char *pName );

private:
	ProgressBarPanel *m_bar;
	CIconPanel *m_pIcon;
	C_TerrorPlayer *GetProgressPlayer( void );
};


DECLARE_HUDELEMENT( CHudProgressBar );


//--------------------------------------------------------------------------------------------------------
CHudProgressBar::CHudProgressBar( const char *name ) : BaseClass( NULL, "HudProgressBar" ), CHudElement( name )
{
	vgui::Panel *pParent = GetClientMode()->GetViewport();
	SetParent( pParent );

	SetHiddenBits( HIDEHUD_PLAYERDEAD | HIDEHUD_WEAPONSELECTION );

	m_bar = new ProgressBarPanel( this, "Bar" );
	m_pIcon = NULL;
}


//--------------------------------------------------------------------------------------------------------
C_TerrorPlayer *CHudProgressBar::GetProgressPlayer( void )
{
	ACTIVE_SPLITSCREEN_PLAYER_GUARD( GetSplitScreenPlayerSlot() );
	C_TerrorPlayer *player = C_TerrorPlayer::GetLocalTerrorPlayer();

	/*
	if ( player && player->GetObserverMode() == OBS_MODE_IN_EYE )
	{
		C_BaseEntity *pTarget = player->GetObserverTarget();

		if ( pTarget && pTarget->IsPlayer() )
		{
			player = ToTerrorPlayer( pTarget );

			if ( !player->IsAlive() )
			{
				return NULL;
			}
		}
		else
		{
			return NULL;
		}
	}
	*/

	return player;
}


//--------------------------------------------------------------------------------------------------------
void CHudProgressBar::ApplySchemeSettings( vgui::IScheme *pScheme )
{
	// load control settings...
	if ( !LoadTerrorControlResource( this, "Resource/UI/HUD/ProgressBar.res" ) )
		LoadControlSettings( "Resource/UI/HUD/ProgressBar.res" );
	BaseClass::ApplySchemeSettings( pScheme );

	m_pIcon = dynamic_cast< CIconPanel* >( FindChildByName( "AwardIcon" ) );

	CEG_PROTECT_VIRTUAL( CHudProgressBar_ApplySchemeSettings );
}


//--------------------------------------------------------------------------------------------------------
bool CHudProgressBar::ShouldDraw( void )
{
	C_TerrorPlayer *player = GetProgressPlayer();

	if( !player || !player->IsProgressBarActive() || player->m_lifeState == LIFE_DEAD )
	{
		return false;
	}

	return cl_drawprogressbar.GetBool() && CHudElement::ShouldDraw();
}


//--------------------------------------------------------------------------------------------------------
void CHudProgressBar::SetIcon( const char *pName )
{
	if ( m_pIcon )
	{
		m_pIcon->SetIcon( pName );
	}
}


//--------------------------------------------------------------------------------------------------------
void CHudProgressBar::OnThink( void )
{
	C_TerrorPlayer *player = GetProgressPlayer();
	if ( !player || !player->IsProgressBarActive() )
	{
		m_bar->SetProgress( 0.0f );
		return;
	}
	m_bar->SetProgress( player->GetProgressBarPercent() );

	// Reset previous action text/icon before resolving the current action.
	SetControlString( "BarLabel", "" );
	SetControlString( "Subtext", "" );
	SetIcon( "" );
	TerrorPlayerUseAction iCurrentAction = player->GetCurrentUseAction();

	if ( player->IsRevivingSomeone() )
	{
		C_TerrorPlayer *reviveTarget = player->GetReviveTarget();
		if ( reviveTarget && reviveTarget->IsHangingFromLedge() )
		{
			SetControlString( "BarLabel", "#L4D_progress_helping_friend_up" );
		}
		else
		{
			SetControlString( "BarLabel", "#L4D_progress_reviving_friend" );
		}
		SetControlString( "Subtext", "" );
		SetIcon( "icon_reviving" );
	}
	else if ( player->IsBeingRevived() )
	{
		if ( player->IsHangingFromLedge() )
		{
			SetControlString( "BarLabel", "#L4D_progress_being_helped_up" );
		}
		else
		{
			SetControlString( "BarLabel", "#L4D_progress_being_revived" );
		}
		C_TerrorPlayer *revivingPlayer = player->GetRevivingPlayer();
		if ( revivingPlayer && !revivingPlayer->IsDormant() )
		{
			wchar_t tempName[MAX_PLAYER_NAME_LENGTH];
			wchar_t *pLocalizedName = NULL;

			C_SurvivorBot *pBot = dynamic_cast< C_SurvivorBot *>( revivingPlayer );
			if ( pBot && !pBot->HasAHumanSpectator() )
			{
				pLocalizedName = g_pVGuiLocalize->Find( SurvivorCharacterLocalizedDisplayName( revivingPlayer->GetCharacter() ) );
			}

			if ( !pLocalizedName )
			{
				g_pVGuiLocalize->ConvertANSIToUnicode( revivingPlayer->GetPlayerName(), tempName, sizeof( tempName ) );
				pLocalizedName = tempName;
			}

			wchar_t fullText[128];
			g_pVGuiLocalize->ConstructString( fullText, sizeof( fullText ), g_pVGuiLocalize->Find( "#L4D_progress_reviving_player" ), 1, pLocalizedName );

			SetControlString( "Subtext", fullText );
		}
		else
		{
			SetControlString( "Subtext", "" );
		}
		SetIcon( "icon_reviving" );
	}
	else if ( iCurrentAction == USE_ACTION_HEALING )
	{
		if ( player->IsActionBeingPerformedOnMe() )
		{
			C_TerrorPlayer *pHealer = player->GetPlayerPerformingActionOnMe();
			if ( pHealer && !pHealer->IsDormant() )
			{
				wchar_t tempName[MAX_PLAYER_NAME_LENGTH];
				wchar_t *pLocalizedName = NULL;

				C_SurvivorBot *pBot = dynamic_cast< C_SurvivorBot *>( pHealer );
				if ( pBot && !pBot->HasAHumanSpectator() )
				{
					pLocalizedName = g_pVGuiLocalize->Find( SurvivorCharacterLocalizedDisplayName( pBot->GetCharacter() ) );
				}

				if ( !pLocalizedName )
				{
					g_pVGuiLocalize->ConvertANSIToUnicode( pHealer->GetPlayerName(), tempName, sizeof( tempName ) );
					pLocalizedName = tempName;
				}

				wchar_t fullText[128];
				g_pVGuiLocalize->ConstructString( fullText, sizeof( fullText ), g_pVGuiLocalize->Find( "#L4D_progress_healing_player" ), 1, pLocalizedName );

				SetControlString( "Subtext", fullText );
			}

			SetControlString( "BarLabel", "#L4D_progress_being_healed" );
		}
		else if ( player->IsPerformingActionOnSomeoneElse() )
		{
			C_BaseEntity *pTarget = player->GetEntityIAmPerformingActionOn();
			if ( pTarget && !pTarget->IsDormant() && pTarget->IsPlayer() )
			{
				wchar_t tempName[MAX_PLAYER_NAME_LENGTH];
				wchar_t *pLocalizedName = NULL;

				C_SurvivorBot *pBot = dynamic_cast< C_SurvivorBot *>( pTarget );
				if ( pBot && !pBot->HasAHumanSpectator() )
				{
					pLocalizedName = g_pVGuiLocalize->Find( SurvivorCharacterLocalizedDisplayName( pBot->GetCharacter() ) );
				}

				if ( !pLocalizedName )
				{
					C_TerrorPlayer *pTargetPlayer = ToTerrorPlayer( pTarget );
					g_pVGuiLocalize->ConvertANSIToUnicode( pTargetPlayer->GetPlayerName(), tempName, sizeof( tempName ) );
					pLocalizedName = tempName;
				}

				wchar_t fullText[128];
				g_pVGuiLocalize->ConstructString( fullText, sizeof( fullText ), g_pVGuiLocalize->Find( "#L4D_progress_healing_target" ), 1, pLocalizedName );

				SetControlString( "Subtext", fullText );
			}
			else
			{
				SetControlString( "Subtext", "" );
			}
			SetControlString( "BarLabel", "#L4D_progress_heal_friend" );
		}
		else	// healing self
		{
			SetControlString( "BarLabel", "#L4D_progress_heal" );
			SetControlString( "Subtext", "" );
		}
		SetIcon( "icon_healing" );
	}
	else if ( iCurrentAction == USE_ACTION_GIVE_AMMO )
	{
		if ( player->IsActionBeingPerformedOnMe() )
		{
			SetControlString( "BarLabel", "#L4D_progress_being_given_ammo" );
			SetControlString( "Subtext", "" );
		}
		else if ( player->IsPerformingActionOnSomeoneElse() )
		{
			C_BaseEntity *pTarget = player->GetEntityIAmPerformingActionOn();
			if ( pTarget && !pTarget->IsDormant() && pTarget->IsPlayer() )
			{
				wchar_t tempName[MAX_PLAYER_NAME_LENGTH];
				wchar_t *pLocalizedName = NULL;

				C_SurvivorBot *pBot = dynamic_cast< C_SurvivorBot *>( pTarget );
				if ( pBot && !pBot->HasAHumanSpectator() )
				{
					pLocalizedName = g_pVGuiLocalize->Find( SurvivorCharacterLocalizedDisplayName( pBot->GetCharacter() ) );
				}

				if ( !pLocalizedName )
				{
					C_TerrorPlayer *pTargetPlayer = ToTerrorPlayer( pTarget );
					g_pVGuiLocalize->ConvertANSIToUnicode( pTargetPlayer->GetPlayerName(), tempName, sizeof( tempName ) );
					pLocalizedName = tempName;
				}

				wchar_t fullText[128];
				g_pVGuiLocalize->ConstructString( fullText, sizeof( fullText ), g_pVGuiLocalize->Find( "#L4D_progress_giving_ammo_target" ), 1, pLocalizedName );

				SetControlString( "Subtext", fullText );
			}
			else
			{
				SetControlString( "Subtext", "" );
			}
			SetControlString( "BarLabel", "#L4D_progress_giving_ammo" );
		}
		else	// healing self
		{
			SetControlString( "BarLabel", "#L4D_progress_giving_ammo_to_self" );
			SetControlString( "Subtext", "" );
		}
		SetIcon( "icon_ammo" );
	}
	else if ( iCurrentAction == USE_ACTION_GAS_CAN )
	{
		SetControlString( "BarLabel", "#L4D_progress_using_gas_can" );
		SetControlString( "Subtext", "" );
		SetIcon( "icon_gas_can" );
	}
	else if ( iCurrentAction == USE_ACTION_COLA_BOTTLES )
	{
		SetControlString( "BarLabel", "#L4D_progress_using_cola_bottles_alt1" );
		SetControlString( "Subtext", "" );
		SetIcon( "icon_cola_bottles" );
	}
	else if ( iCurrentAction == USE_ACTION_DEFIBRILLATOR )
	{
		if ( player->IsPerformingActionOnSomeoneElse() )
		{
			C_BaseEntity *pTarget = player->GetEntityIAmPerformingActionOn();
			if ( pTarget )
			{
				C_SurvivorDeathModel *pDeathModel = dynamic_cast< C_SurvivorDeathModel * > ( pTarget );
				if ( pDeathModel )
				{
					C_TerrorPlayer *pTargetPlayer = pDeathModel->GetPlayer();
					if ( !pTargetPlayer )
						return;

					wchar_t tempName[MAX_PLAYER_NAME_LENGTH];
					wchar_t *pLocalizedName = NULL;

					if ( pTargetPlayer->IsBot() )
					{
						C_SurvivorBot *pBot = dynamic_cast< C_SurvivorBot *>( pTargetPlayer );
						if ( pBot && !pBot->HasAHumanSpectator() )
						{
							pLocalizedName = g_pVGuiLocalize->Find( SurvivorCharacterLocalizedDisplayName( pBot->GetCharacter() ) );
						}
					}					

					if ( !pLocalizedName )
					{
						g_pVGuiLocalize->ConvertANSIToUnicode( pTargetPlayer->GetPlayerName(), tempName, sizeof( tempName ) );
						pLocalizedName = tempName;
					}

					wchar_t fullText[128];
					g_pVGuiLocalize->ConstructString( fullText, sizeof( fullText ), g_pVGuiLocalize->Find( "#L4D_progress_defibrillator_target" ), 1, pLocalizedName );

					SetControlString( "Subtext", fullText );
				}
			}

			SetControlString( "BarLabel", "#L4D_progress_defibrillator" );
			SetIcon( "icon_defibrillator" );
		}
	}
	else if ( iCurrentAction == USE_ACTION_OPEN_UPGRADEPACK_INCENDIARY )
	{
		SetControlString( "BarLabel", "#L4D_progress_open_upgrade_pack_incendiary" );
		SetControlString( "Subtext", "" );
	
		SetIcon( "icon_incendiary_ammo" );
	}
	else if ( iCurrentAction == USE_ACTION_OPEN_UPGRADEPACK_EXPLOSIVE )
	{
		SetControlString( "BarLabel", "#L4D_progress_open_upgrade_pack_explosive" );
		SetControlString( "Subtext", "" );

		SetIcon( "icon_explosive_ammo" );
	}
	else if ( iCurrentAction == USE_ACTION_TIMED_BUTTON )
	{
		const char * szBarLabel = "";
		const char * szSubText = "";

		if ( C_BaseEntity *pTarget = player->GetEntityIAmPerformingActionOn() )
		{
			if ( C_ButtonTimed *pButton = dynamic_cast<C_ButtonTimed*>(pTarget) )
			{
				szBarLabel = pButton->GetUseString();
				szSubText = pButton->GetUseSubString();
			}
			else if ( CTerrorGameRules::IsSurvivorsVsSurvivorsMode() && pTarget->GetClientClass() && FStrEq( pTarget->GetClientClass()->m_pNetworkName, "CSupplyBox" ) )
			{
				szBarLabel = "OPENING SUPPLY BOX";
				szSubText = "HOLD USE";
			}
		}

		SetControlString( "BarLabel", szBarLabel );
		SetControlString( "Subtext", szSubText );

		SetIcon( "icon_button" );
	}
	else if ( iCurrentAction == USE_ACTION_SCRIPT_OBJECT )
	{
		const char * szBarLabel = "";
		const char * szSubText = "";

		if ( C_BaseEntity *pTarget = player->GetEntityIAmPerformingActionOn() )
		{
			Assert( pTarget->m_hScriptUseTarget );
			if ( pTarget->m_hScriptUseTarget )
			{
				szBarLabel = pTarget->m_hScriptUseTarget->GetUseString();
				szSubText =  pTarget->m_hScriptUseTarget->GetUseSubString();
			}
		}

		SetControlString( "BarLabel", szBarLabel );
		SetControlString( "Subtext", szSubText );

		SetIcon( "icon_button" );
	}

}

//--------------------------------------------------------------------------------------------------------
void CHudProgressBar::Paint( void )
{
	C_TerrorPlayer *player = GetProgressPlayer();
	m_bar->SetProgress( player ? player->GetProgressBarPercent() : 0.0f );
	BaseClass::Paint(); // Hayasaka890: clear stale fill before painting the children.
}