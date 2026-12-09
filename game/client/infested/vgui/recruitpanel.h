#ifndef _INCLUDED_RECRUIT_PANEL_H
#define _INCLUDED_RECRUIT_PANEL_H
#ifdef _WIN32
#pragma once
#endif

#include <vgui_controls/panel.h>

namespace vgui
{
	class Label;
}
class RosterDetailsPanel;
class RosterListPanel;
class ImageButton;

// Displays available recruits and allows the player to recruit a marine

class RecruitPanel : public vgui::Panel
{
	DECLARE_CLASS_SIMPLE( RecruitPanel, vgui::Panel );
public:
	RecruitPanel(vgui::Panel *parent, const char *name);
	virtual ~RecruitPanel();

	virtual void PerformLayout();
	virtual void ApplySchemeSettings(vgui::IScheme *pScheme);
	virtual void OnCommand( const char *command );

	vgui::Label *m_pTitle;
	RosterListPanel *m_pRosterListPanel;				// shows available marines
	RosterDetailsPanel *m_pRosterDetailsPanel;			// shows details about a particular marine
	ImageButton *m_pCancelButton;
};

#endif // _INCLUDED_RECRUIT_PANEL_H
