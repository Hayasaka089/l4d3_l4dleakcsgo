#ifndef _INCLUDED_ROSTER_LIST_PANEL_H
#define _INCLUDED_ROSTER_LIST_PANEL_H
#ifdef _WIN32
#pragma once
#endif

#include <vgui_controls/panel.h>
#include "rosterdetailspanel.h"

namespace vgui
{
	class PanelListPanel;
	class Label;
}

// Shows a list of marine profiles.

enum RosterListType
{
	RL_PROFILE_LIST,
	RL_RECRUITS,
	RL_PERSISTENT,
};

class RosterListPanel : public vgui::Panel
{
	DECLARE_CLASS_SIMPLE( RosterListPanel, vgui::Panel );
public:
	RosterListPanel( RosterListType ListType, vgui::Panel *parent, const char *name );
	virtual ~RosterListPanel();

	virtual void ApplySchemeSettings(vgui::IScheme *pScheme);
	virtual void OnThink();
	virtual void PerformLayout();
	
	void SetRosterDetailsPanel( RosterDetailsPanel* pPanel );
	
private:
	void AddProfile(  int iListPosition, CASW_Marine_Profile *pProfile );
	void PopulateFromMarineProfileList();
	void PopulateFromRecruits();
	void PopulateFromPersistentMarines();

	vgui::PanelListPanel *m_ListPanel;
	vgui::Label *m_ListHeader;
	vgui::Label *m_pClassLabel[4];

	int m_iClassHeader;
	bool m_bSelectedInitial;
	vgui::DHANDLE<RosterDetailsPanel> m_hRosterDetailsPanel;
	RosterListType m_RosterListType;
};

#endif // _INCLUDED_ROSTER_LIST_PANEL_H