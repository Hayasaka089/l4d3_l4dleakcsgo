#include "cbase.h"
#include <keyvalues.h>
#include "loadoutcancelbutton.h"
#include "c_asw_player.h"
#include "c_asw_game_resource.h"
#include "c_asw_marine_resource.h"
#include "asw_marine_profile.h"
#include "loadoutpanel.h"
// JOYPAD REMOVED
//#include <vgui_controls/joypadfocus.h>

// memdbgon must be the last include file in a .cpp file!!!
#include <tier0/memdbgon.h>

using namespace vgui;

LoadoutCancelButton::LoadoutCancelButton(Panel *parent, const char *panelName, const char *text, LoadoutPanel* pLoadoutPanel) :
	Button(parent, panelName, text),
	m_pLoadoutPanel(pLoadoutPanel)
{
	// JOYPAD REMOVED
	/*
	if (GetJoypadFocus())
		GetJoypadFocus()->AddToFocusList(this);	
		*/
}

LoadoutCancelButton::LoadoutCancelButton(Panel *parent, const char *panelName, const wchar_t *wszText, LoadoutPanel* pLoadoutPanel) :
	Button(parent, panelName, wszText),
	m_pLoadoutPanel(pLoadoutPanel)
{
	// JOYPAD REMOVED
	/*
	if (GetJoypadFocus())
		GetJoypadFocus()->AddToFocusList(this);	
		*/
}


LoadoutCancelButton::~LoadoutCancelButton()
{
	// JOYPAD REMOVED
	/*
	if (GetJoypadFocus())
		GetJoypadFocus()->RemoveFromFocusList(this);
		*/
}

// when clicked, make the current equipment panel slide itself out of sight
void LoadoutCancelButton::OnMouseReleased(MouseCode code)
{
	BaseClass::OnMouseReleased(code);
	if ( code == MOUSE_LEFT && m_pLoadoutPanel && GetAlpha() > 128 )
	{
		// JOYPAD REMOVED
		/*
		if (engine->ASW_IsJoypadMode() && GetJoypadFocus())
		{
			m_pLoadoutPanel->ReturnJoypadCursorToLoadoutRow();
		}
		*/
		m_pLoadoutPanel->m_pQueuedMarineResource = NULL;
		m_pLoadoutPanel->m_iQueuedSlot = -1;
		m_pLoadoutPanel->SlideOutEquipPanel();
		m_pLoadoutPanel->HighlightEquip(NULL);
	}
}

void LoadoutCancelButton::OnThink()
{
	BaseClass::OnThink();
}



void LoadoutCancelButton::ApplySchemeSettings(IScheme *pScheme)
{
	BaseClass::ApplySchemeSettings(pScheme);
	SetDefaultColor(Color(68,140,203,255), Color(0,0,0,255));
	SetArmedColor(Color(255,255,255,255), Color(65,74,96,255));
	SetDepressedColor(Color(255,255,255,255), Color(65,74,96,255));
	SetDefaultBorder(pScheme->GetBorder("ASWBriefingButtonBorder"));
	SetDepressedBorder(pScheme->GetBorder("ASWBriefingButtonBorder"));
	SetKeyFocusBorder(pScheme->GetBorder("ASWBriefingButtonBorder"));
	SetContentAlignment(vgui::Label::a_center);
	SetAlpha(0);
}