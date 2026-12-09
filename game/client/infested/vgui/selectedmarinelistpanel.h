#ifndef SELECTEDMARINELISTPANEL_H
#define SELECTEDMARINELISTPANEL_H

#ifdef _WIN32
#pragma once
#endif

#include <vgui/vgui.h>
#include <vgui_controls/panel.h>
#include <vgui_controls/label.h>
#include "vgui_controls/panellistpanel.h"
#include "wrappedlabel.h"
#include "rosterdetailspanel.h"

class C_ASW_Player;
class SelectedMarinePanel;

// this panel shows the list of currently selected marines
// (used on the right side of the roster tab in briefing)

class SelectedMarineListPanel : public vgui::Panel
{
	DECLARE_CLASS_SIMPLE( SelectedMarineListPanel, vgui::Panel );
public:
	SelectedMarineListPanel(vgui::Panel *parent, const char *name);
	virtual ~SelectedMarineListPanel();

	virtual void OnThink();							// called every frame before painting, but only if panel is visible
	virtual void ApplySchemeSettings(vgui::IScheme *pScheme);
	
	virtual void PerformLayout();
	bool StillNeedTech();

	void SetRosterDetailsPanel( RosterDetailsPanel* pPanel ) { m_hRosterDetailsPanel = pPanel; }
	vgui::DHANDLE<RosterDetailsPanel> m_hRosterDetailsPanel;
		
	vgui::Label *m_ListHeader;

	CUtlLinkedList<SelectedMarinePanel*, int>		m_MarinePanels;
	CUtlLinkedList<vgui::Label*, int>				m_PlayerLabels;
	CUtlLinkedList<vgui::Label*, int>				m_SpectatingLabels;

	void MakeNewLabel();
	void MakeNewMarinePanel();

	vgui::Label *m_pMarinesLeftLabel;
	vgui::Label *m_pTechReqLabel;
	vgui::HFont m_hSmallFont;
};

#endif // SELECTEDMARINELISTPANEL_H
