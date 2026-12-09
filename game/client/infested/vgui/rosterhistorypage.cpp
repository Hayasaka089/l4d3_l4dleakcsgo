#include "cbase.h"

#include "vgui_controls/imagepanel.h"
#include "vgui_controls/textimage.h"
#include "wrappedlabel.h"
#include "c_asw_game_resource.h"
#include "rosterhistorypage.h"
#include "c_asw_player.h"
#include "c_asw_objective.h"
#include "vgui_controls/animationcontroller.h"
#include <vgui/isurface.h>

// memdbgon must be the last include file in a .cpp file!!!
#include <tier0/memdbgon.h>


RosterHistoryPage::RosterHistoryPage(Panel *parent, const char *name) : Panel(parent, name)
{	
	// todo: create labels for the info

}
	
RosterHistoryPage::~RosterHistoryPage()
{

}


void RosterHistoryPage::OnThink()
{
	BaseClass::OnThink();

}

void RosterHistoryPage::SetMarineProfile(CASW_Marine_Profile *pProfile)
{
	// todo: update our labels with the new profile's info
}


void RosterHistoryPage::ApplySchemeSettings(vgui::IScheme *pScheme)
{
	BaseClass::ApplySchemeSettings(pScheme);	
}
