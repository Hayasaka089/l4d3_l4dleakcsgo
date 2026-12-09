#ifndef _INCLUDED_ROSTER_PANEL_H
#define _INCLUDED_ROSTER_PANEL_H
#ifdef _WIN32
#pragma once
#endif

#include <vgui_controls/panel.h>

class SelectedMarineListPanel;
class RosterDetailsPanel;
class SkillAnimPanel;
class RosterListPanel;
class ImageButton;

// Roster tab in the briefing.  Shows available/selected marines and their details.

class RosterPanel : public vgui::Panel
{
	DECLARE_CLASS_SIMPLE( RosterPanel, vgui::Panel );
public:
	RosterPanel(vgui::Panel *parent, const char *name);
	virtual ~RosterPanel();

	virtual void PerformLayout();
	virtual void ApplySchemeSettings(vgui::IScheme *pScheme);
	virtual void OnCommand( const char *command );
	
	RosterListPanel *m_pRosterListPanel;				// shows available marines
	SelectedMarineListPanel *m_pMarineListPanel;		// shows selected marines
	RosterDetailsPanel *m_pRosterDetailsPanel;			// shows details about a particular marine
	SkillAnimPanel *m_pSkillAnim;						// shows an animation over a skill icon when a skill is spent
	ImageButton *m_pStartRecruitingButton;
};

#endif // _INCLUDED_ROSTER_PANEL_H
