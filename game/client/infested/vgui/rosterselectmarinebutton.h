#ifndef _INCLUDED_ROSTERSELECTMARINEBUTTON_H
#define _INCLUDED_ROSTERSELECTMARINEBUTTON_H
#ifdef _WIN32
#pragma once
#endif

#include <vgui/vgui.h>
#include <vgui_controls/button.h>
#include "imagebutton.h"
#include "rosterlistpanel.h"

class CASW_Marine_Profile;

// selects/deselects the current marine on roster screen during briefing
// also used for recruiting marines from the RecruitPanel

class RosterSelectMarineButton : public ImageButton	 //vgui::Button
{
	DECLARE_CLASS_SIMPLE( RosterSelectMarineButton, ImageButton );
public:
	RosterSelectMarineButton(vgui::Panel *parent, const char *panelName, const char *text);
	RosterSelectMarineButton(vgui::Panel *parent, const char *panelName, const wchar_t *wszText);
	virtual ~RosterSelectMarineButton();
	virtual void OnMouseReleased(vgui::MouseCode code);
	void SetMarineProfile(CASW_Marine_Profile* pProfile);
	virtual void OnThink();							// called every frame before painting, but only if panel is visible
	void UpdateSelectText();

	CASW_Marine_Profile* m_pMarineProfile;
	int m_iRosterIndex;
	RosterListType m_RosterListType;
};

#endif // _INCLUDED_ROSTERSELECTMARINEBUTTON_H