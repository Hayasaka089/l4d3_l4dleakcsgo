#ifndef SELECTEDMARINEPANEL_H
#define SELECTEDMARINEPANEL_H

#ifdef _WIN32
#pragma once
#endif

#include <vgui/vgui.h>
#include <vgui_controls/panel.h>
#include "rosterpanel.h"
#include <vgui/iimage.h>
#include "rosterdetailspanel.h"

class C_ASW_Player;
class CASW_Marine_Profile;

namespace vgui
{
	class Label;
	class ImagePanel;
};

// shows an image of a marine in an icon
	// used on the right to show selected marines
	// double clicking the icon will deselect the marine
class SelectedMarinePanel : public vgui::Panel
{
	DECLARE_CLASS_SIMPLE( SelectedMarinePanel, vgui::Panel );
public:
	SelectedMarinePanel(vgui::Panel *parent, const char *name);
	virtual ~SelectedMarinePanel();

	virtual void OnMouseReleased(vgui::MouseCode code);
	virtual void OnMouseDoublePressed(vgui::MouseCode code);

	virtual void PerformLayout();
	virtual void OnThink();
	void InitFor(CASW_Marine_Profile* profile);		// sets image up for this profile	

	vgui::ImagePanel* m_MarineImagePanel;
	vgui::ImagePanel* m_pWoundedImage;
	vgui::ImagePanel* m_pPlusImage;
	bool m_bShowingWounded;
	float m_fPlusAlpha;

	void SetRosterDetailsPanel( RosterDetailsPanel* pPanel ) { m_hRosterDetailsPanel = pPanel; }
	vgui::DHANDLE<RosterDetailsPanel> m_hRosterDetailsPanel;
	
	CASW_Marine_Profile* m_Profile;
};

#endif // SELECTEDMARINEPANEL_H
