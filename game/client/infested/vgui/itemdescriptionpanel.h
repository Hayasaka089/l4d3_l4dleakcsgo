#ifndef _INCLUDED_ITEMDESCRIPTIONPANEL_H
#define _INCLUDED_ITEMDESCRIPTIONPANEL_H
#ifdef _WIN32
#pragma once
#endif

#include "vgui_basepanel.h"
#include <vgui_controls/panel.h>
#include <vgui_controls/animationcontroller.h>

class C_ASW_Weapon;

// a particular marine portrait on the hud
class CItemDescriptionPanel : public vgui::Panel
{
	DECLARE_CLASS_SIMPLE( CItemDescriptionPanel, vgui::Panel );
public:
	CItemDescriptionPanel(vgui::Panel *pParent, const char *szPanelName );

	virtual void UpdateLabels();
	virtual void PerformLayout();
	virtual void ApplySchemeSettings( vgui::IScheme *scheme );
	virtual void SetWeapon( C_ASW_Weapon* pWeapon );
	virtual void SetShowTitle( bool bShowTitle );

	vgui::Label *m_pTitleLabel;
	vgui::Label *m_pTitleLabelGlow;
	vgui::Label *m_pQualityLabel;
	vgui::Label *m_pDescriptionLabel;

	CPanelAnimationVarAliasType( int, m_iBorder, "border", "5", "proportional_int" );
	CPanelAnimationVarAliasType( int, m_iTextInset, "text_inset", "1", "proportional_int" );

	void SetAnchor( int x, int y );
	int m_iAnchorX, m_iAnchorY;

private:
	CHandle<C_ASW_Weapon> m_hWeapon;
	bool m_bShowTitle;
	int m_iQuality;
};

#endif // _INCLUDED_ITEMDESCRIPTIONPANEL_H