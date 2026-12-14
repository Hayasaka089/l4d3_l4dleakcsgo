//========= Copyright © 1996-2008, Valve Corporation, All rights reserved. ============//
//
// Purpose: 
//
//=====================================================================================//

#ifndef __L4D360UI_MULTIPLAYER_H__
#define __L4D360UI_MULTIPLAYER_H__


#include "l4d360ui.h"

namespace vgui { class ScrollBar; }
class ITerrorVisualFilterPreview;
#include "vflyoutmenu.h"


#define MAX_SPRAYPAINT_LOGOS 17


struct SprayPaintLogo_t
{
	char m_szFilename[ MAX_PATH ];
	bool m_bCustom;
};


namespace L4D360UI {

class DropDownMenu;
class SliderControl;
class L4D360HybridButton;

class Multiplayer : public CL4DFrame, public FlyoutMenuListener
{
	DECLARE_CLASS_SIMPLE( Multiplayer, CL4DFrame );

public:
	Multiplayer(vgui::Panel *parent, const char *panelName);
	~Multiplayer();

	//FloutMenuListener
	virtual void OnNotifyChildFocus( vgui::Panel* child );
	virtual void OnFlyoutMenuClose( vgui::Panel* flyTo );
	virtual void OnFlyoutMenuCancelled();

	Panel* NavigateBack();

protected:
	virtual void Activate();
	virtual void OnThink();
	virtual void PaintBackground();
	virtual void ApplySchemeSettings( vgui::IScheme* pScheme );
	virtual void OnKeyCodePressed(vgui::KeyCode code);
	virtual void OnCommand( const char *command );

	void InitLogoList();

	MESSAGE_FUNC_CHARPTR( OnFileSelected, "FileSelected", fullpath );
	MESSAGE_FUNC( OnFileSelectionCancelled, "FileSelectionCancelled" );

private:
	void				UpdateFooter( bool bEnableCloud );

	int					m_nNumSpraypaintLogos;
	SprayPaintLogo_t	m_nSpraypaint[ MAX_SPRAYPAINT_LOGOS ];

	DropDownMenu		*m_drpAllowLanGames;
	DropDownMenu		*m_drpAllowCustomContent;
	DropDownMenu        *m_drpAllowPlayerSprays;
	DropDownMenu		*m_drpColorBlind;
	DropDownMenu		*m_drpGameInstructor;
	DropDownMenu		*m_drpAllowFreeLook;
	DropDownMenu		*m_drpSpraypaint;
	DropDownMenu		*m_drpGore;

	vgui::ImagePanel	*m_pSprayLogo;

	L4D360HybridButton	*m_btnBrowseSpraypaint;
	L4D360HybridButton	*m_btnCancel;

	vgui::FileOpenDialog *m_hImportSprayDialog;
	vgui::FileOpenDialog *m_hSelectSprayDialog;
};

class VisualFilterCard;
class VisualFilterPreviewPanel;

class VisualFilters : public CL4DFrame
{
	DECLARE_CLASS_SIMPLE( VisualFilters, CL4DFrame );

public:
	VisualFilters( vgui::Panel *parent, const char *panelName );
	~VisualFilters();

protected:
	void Activate() OVERRIDE;
	void ApplySchemeSettings( vgui::IScheme *pScheme ) OVERRIDE;
	void PaintBackground() OVERRIDE;
	void OnCommand( const char *command ) OVERRIDE;
	void OnMouseWheeled( int delta ) OVERRIDE;
	void OnMessage( const KeyValues *params, vgui::VPANEL fromPanel ) OVERRIDE;
	vgui::Panel *NavigateBack() OVERRIDE;

private:
	friend class VisualFilterCard;
    friend class VisualFilterPreviewPanel;
	enum { CardsPerRow = 3, VisibleRows = 3 };
	void UpdateCards();
	void FocusFilter( int filter );
	void DrawCardPreview( int id, vgui::Panel *card, int width, int height );

	VisualFilterCard *m_pCards[CardsPerRow * VisibleRows];
    VisualFilterPreviewPanel *m_pPreviews[CardsPerRow * VisibleRows];
	vgui::ScrollBar *m_pScroll;
	ITerrorVisualFilterPreview *m_pPreviewRenderer;
	int m_nFallbackTexture;
};

class AdvancedMultiplayer : public CL4DFrame
{
	DECLARE_CLASS_SIMPLE( AdvancedMultiplayer, CL4DFrame );

public:
	AdvancedMultiplayer( vgui::Panel *parent, const char *panelName );

protected:
	void Activate() OVERRIDE;
	void PaintBackground() OVERRIDE;
	void ApplySchemeSettings( vgui::IScheme *pScheme ) OVERRIDE;
	void OnCommand( const char *command ) OVERRIDE;
	vgui::Panel *NavigateBack() OVERRIDE;
};

};

#endif // __L4D360UI_MULTIPLAYER_H__
