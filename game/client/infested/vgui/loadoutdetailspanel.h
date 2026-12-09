#ifndef _INCLUDED_LOADOUT_DETAILS_PANEL_H
#define _INCLUDED_LOADOUT_DETAILS_PANEL_H

#ifdef _WIN32
#pragma once
#endif

#include <vgui/vgui.h>
#include <vgui_controls/panel.h>

namespace vgui {
	class Label;
	class ImagePanel;
};
class ImageButton;

// shows details on a particular piece of equipment on the loadout screen during briefing

class LoadoutDetailsPanel : public vgui::Panel
{
	DECLARE_CLASS_SIMPLE( LoadoutDetailsPanel, vgui::Panel );
public:
	LoadoutDetailsPanel(Panel *parent, const char *name);
	virtual ~LoadoutDetailsPanel();

	virtual void OnThink();	
	virtual void PerformLayout();
	virtual void ApplySchemeSettings(vgui::IScheme *pScheme);

	void ShowWeaponInfo(bool bRegular, int iEquipIndex);
	void SlideOutPanel();
	void SlideInPanel();
	void UpdateText();
	virtual void OnCommand( char const *cmd );
	
	// current item we're showing
	bool m_bRegular;
	int m_iEquipIndex;

	// queued item to show
	bool m_bQueued;
	bool m_bQueuedRegular;
	int m_iQueuedEquipIndex;

	// first label is name of the weapon, second is ammo type, third and fourth are actual description
	vgui::Label* m_pDescription[4];	
	vgui::ImagePanel* m_pWeaponImage;
	ImageButton* m_pCloseButton;
	bool m_bSetAlpha;
};

#endif // _INCLUDED_LOADOUT_DETAILS_PANEL_H
