#ifndef _INCLUDED_ASW_HUD_CROSSHAIR_H
#define _INCLUDED_ASW_HUD_CROSSHAIR_H
#ifdef _WIN32
#pragma once
#endif

#include "asw_hudelement.h"
#include <vgui_controls/panel.h>

namespace vgui
{
	class IScheme;
};

#define ASW_MAX_TURRET_TARGETS 16

extern ConVar asw_draw_hud;
// shows the main crosshair, pen crosshair when over the minimap and various brackets when using a remote turret
class CASWHudCrosshair : public CASW_HudElement, public vgui::Panel
{
	DECLARE_CLASS_SIMPLE( CASWHudCrosshair, vgui::Panel );
public:
	CASWHudCrosshair( const char *pElementName );

	void				SetCrosshairAngle( const QAngle& angle );
	void				SetCrosshair( CHudTexture *texture, Color& clr );
	void				ResetCrosshair();
	void				DrawCrosshair( void );
  	bool				HasCrosshair( void )		{ return ( m_pCrosshair != NULL ); }
	void				SetShowGiveAmmo(bool b, int iAmmoType) { m_bShowGiveAmmo = b; m_iShowGiveAmmoType = iAmmoType; }
	void				SetShowGiveHealth(bool b) { m_bShowGiveHealth = b; }
	virtual bool ShouldDraw( void ) { return asw_draw_hud.GetBool() && CASW_HudElement::ShouldDraw(); }

	CPanelAnimationVarAliasType( int, m_nCrosshairTexture, "CrosshairTexture", "vgui/swarm/HUD/ASWcrosshair3", "textureid" );
	CPanelAnimationVarAliasType( int, m_nMinimapDrawCrosshairTexture, "DrawCrosshairTexture", "vgui/swarm/HUD/ASWDrawcrosshair", "textureid" );
	CPanelAnimationVarAliasType( int, m_nGiveAmmoTexture, "GiveAmmoTexture", "vgui/swarm/HUD/GiveAmmoCrosshair", "textureid" );
	CPanelAnimationVarAliasType( int, m_nGiveHealthTexture, "GiveHealthTexture", "vgui/swarm/HUD/GiveHealthCrosshair", "textureid" );
	CPanelAnimationVarAliasType( int, m_nTurretTexture, "TurretTexture", "vgui/swarm/Computer/TurretOverlay3", "textureid" );
	CPanelAnimationVarAliasType( int, m_nTurretBorder, "TurretBorder", "vgui/swarm/Computer/TurretOverlayBorder", "textureid" );

	CPanelAnimationVarAliasType( int, m_nLeftBracketTexture, "LeftBracket", "vgui/swarm/Computer/TurretLeftBracket", "textureid" );
	CPanelAnimationVarAliasType( int, m_nRightBracketTexture, "RightBracket", "vgui/swarm/Computer/TurretRightBracket", "textureid" );
	CPanelAnimationVarAliasType( int, m_nLowerBracketTexture, "LowerBracket", "vgui/swarm/Computer/TurretLowerBracket", "textureid" );
	CPanelAnimationVarAliasType( int, m_nTurretCrosshair, "TurretCrosshair", "vgui/swarm/Computer/TurretCrosshair", "textureid" );
	
	CPanelAnimationVarAliasType( int, m_nBlackBarTexture, "BlackBarTexture", "vgui/swarm/HUD/ASWHUDBlackBar", "textureid" );
	CPanelAnimationVar( vgui::HFont, m_hGiveAmmoFont, "GiveAmmoFont", "Default" );
	
	const char * GetAmmoName(int iAmmoType);
	int m_iShowGiveAmmoType;

	virtual void	ApplySchemeSettings( vgui::IScheme *scheme );
	virtual void	Paint();
	virtual void	PaintTurretTextures();
	void DrawAttachedIcon(int iTexture, float &x, float &y, const wchar_t *text = 0);

	virtual void OnThink();

private:
	// Crosshair sprite and colors
	CHudTexture			*m_pCrosshair;
	CHudTexture			*m_pDefaultCrosshair;
	Color				m_clrCrosshair;
	QAngle				m_vecCrossHairOffsetAngle;

	QAngle				m_curViewAngles;
	Vector				m_curViewOrigin;	

	// for showing attached icons
	bool		m_bShowGiveAmmo, m_bShowGiveHealth;

	// for fancy brackets that close in on possible targets while in turret view mode
	EHANDLE m_TurretTarget[ASW_MAX_TURRET_TARGETS];
	float m_fTurretTargetLock[ASW_MAX_TURRET_TARGETS];
};


// Enable/disable crosshair rendering.
extern ConVar crosshair;


#endif // _INCLUDED_ASW_HUD_CROSSHAIR_H
