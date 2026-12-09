#include "cbase.h"
#include "vgui_controls/imagepanel.h"
#include "vgui_controls/textimage.h"
#include "wrappedlabel.h"
#include "c_asw_game_resource.h"
#include "loadoutdetailspanel.h"
#include "c_asw_player.h"
#include "c_asw_objective.h"
#include "vgui_controls/animationcontroller.h"
#include "asw_equipment_list.h"
#include "asw_weapon_parse.h"
#include <vgui/isurface.h>
#include "imagebutton.h"

// memdbgon must be the last include file in a .cpp file!!!
#include <tier0/memdbgon.h>

#define TEXT_BORDER_X 0.01f
#define TEXT_BORDER_Y 0.012f

// todo:

// show full weapon name
// show an image (the icon? or a render of each weapon?  could use the renders from the website, monochrome/blue/additive
//   style.


// show other stats?
//   description
//   slot type
//   ammo type (and pic of the ammo?)
//   class restrictions  (or is this in description?)
//   

LoadoutDetailsPanel::LoadoutDetailsPanel(Panel *parent, const char *name) : Panel(parent, name)
{		
	// create the text boxes for our various description lines
	wchar_t *text = L" ";
	for (int i=0;i<4;i++)
	{		
		m_pDescription[i] = new vgui::WrappedLabel(this, "LoadoutDetailsPanelLabel", text);
		m_pDescription[i]->SetContentAlignment(vgui::Label::a_northwest);
		m_pDescription[i]->SetMouseInputEnabled(false);
	}
	m_pWeaponImage = new vgui::ImagePanel(this, "WeaponImage");
	m_pWeaponImage->SetShouldScaleImage(true);

	m_pCloseButton = new ImageButton(this, "CloseButton", "#asw_close");
	m_pCloseButton->SetButtonTexture("swarm/Briefing/ShadedButton");
	m_pCloseButton->SetButtonOverTexture("swarm/Briefing/ShadedButton_over");
	m_pCloseButton->SetContentAlignment(vgui::Label::a_center);
	m_pCloseButton->AddActionSignalTarget( this );
	KeyValues *closemsg = new KeyValues("Command");
	closemsg->SetString("command", "CloseDetails");
	m_pCloseButton->SetCommand(closemsg);

	// current item we're showing
	m_bRegular = false;
	m_bSetAlpha=false;
	m_iEquipIndex = -1;

	m_bQueued = false;
	m_bQueuedRegular = false;
	m_iQueuedEquipIndex = -1;
	SetMouseInputEnabled(false);
}
	
LoadoutDetailsPanel::~LoadoutDetailsPanel()
{

}

void LoadoutDetailsPanel::ShowWeaponInfo(bool bRegular, int iEquipIndex)
{
	// already queued up
	if (m_bQueued && m_bQueuedRegular == bRegular && m_iQueuedEquipIndex == iEquipIndex)
		return;

	// already showing this weapon
	if (!m_bQueued && m_bRegular == bRegular && m_iEquipIndex == iEquipIndex)
	{
		// fade out
		m_bRegular = false;
		m_iEquipIndex = -1;
		SlideOutPanel();
		return;
	}
	
	m_bQueuedRegular = bRegular;
	m_iQueuedEquipIndex = iEquipIndex;

	if (!m_bQueued)
	{
		if (GetAlpha() <= 0)
		{
			m_bQueued = 0;
			m_bRegular = m_bQueuedRegular;
			m_iEquipIndex = m_iQueuedEquipIndex;		
			m_bQueuedRegular = false;
			m_iQueuedEquipIndex = -1;
			SlideInPanel();
			UpdateText();
		}
		else
		{
			m_bQueued = true;
			SlideOutPanel();
		}
	}
}

void LoadoutDetailsPanel::SlideOutPanel()
{	
	//int out_x_pos = ScreenWidth() * 0.3f;
	float fDelay = 0.3f;
	SetMouseInputEnabled(false);
	vgui::GetAnimationController()->RunAnimationCommand(this, "Alpha", 0, 0, fDelay, vgui::AnimationController::INTERPOLATOR_LINEAR);
	//vgui::GetAnimationController()->RunAnimationCommand(this, "xpos", out_x_pos, 0, fDelay, vgui::AnimationController::INTERPOLATOR_ACCEL);				
	
	CLocalPlayerFilter filter;
	C_BaseEntity::EmitSound( filter, -1 /*SOUND_FROM_LOCAL_PLAYER*/, "ASWInterface.WeaponSlideOff" );
}

void LoadoutDetailsPanel::SlideInPanel()
{
	int in_x_pos = ScreenWidth() * 0.25f;
	//int out_x_pos = ScreenWidth() * 0.3f;
	float fDelay = 0.3f;
	SetBounds(in_x_pos, ScreenHeight() - ScreenHeight() * 0.5f, ScreenWidth() * 0.5f, ScreenHeight() * 0.4f);
	vgui::GetAnimationController()->RunAnimationCommand(this, "Alpha", 255, 0, fDelay, vgui::AnimationController::INTERPOLATOR_LINEAR);
	SetVisible(true);
	SetMouseInputEnabled(true);
	//vgui::GetAnimationController()->RunAnimationCommand(this, "xpos", in_x_pos, 0, fDelay, vgui::AnimationController::INTERPOLATOR_ACCEL);				
	
	CLocalPlayerFilter filter;
	C_BaseEntity::EmitSound( filter, -1 /*SOUND_FROM_LOCAL_PLAYER*/, "ASWInterface.WeaponSlideOn" );
}

void LoadoutDetailsPanel::PerformLayout()
{
	int w = ScreenWidth() * 0.5f;
	int h = ScreenHeight() * 0.27f;
	SetSize(w, h);

	//int out_x_pos = ScreenWidth() * 0.3f;
	int in_x_pos = ScreenWidth() * 0.25f;
	int in_y_pos = ScreenHeight() - ScreenHeight() * 0.5f;
	SetPos(in_x_pos, in_y_pos);

	int button_wide = 0.11f * ScreenWidth();
	int button_tall = 0.03f * ScreenHeight();
	int padding = 10 * (ScreenWidth() / 1024.0f);
	
	m_pCloseButton->SetBounds(w - (button_wide + padding), h - button_tall * 1.5f, button_wide, button_tall);

	m_pDescription[0]->SetBounds(padding, padding, w - (padding*2), h * 0.2f);
	m_pDescription[1]->SetBounds(padding, h*0.2f, w - (padding * 2), h * 0.8f - (padding));
}

void LoadoutDetailsPanel::OnThink()
{
	BaseClass::OnThink();

	// check if it's time to show the queued weapon info
	if (GetAlpha() <=0)
	{
		if (m_bQueued)
		{
			m_bQueued = 0;
			m_bRegular = m_bQueuedRegular;
			m_iEquipIndex = m_iQueuedEquipIndex;		
			m_bQueuedRegular = false;
			m_iQueuedEquipIndex = -1;
			SlideInPanel();
			UpdateText();
		}
		else
		{
			//SetVisible(false);
		}
	}
}


void LoadoutDetailsPanel::UpdateText()
{
	CASW_EquipItem* pItem = NULL;
	
	if (m_iEquipIndex != -1)
	{
		if (m_bRegular)
			pItem = ASWEquipmentList()->GetRegular(m_iEquipIndex);
		else
			pItem = ASWEquipmentList()->GetExtra(m_iEquipIndex);

		if (pItem)
		{
			CASW_WeaponInfo* pWeaponData = ASWEquipmentList()->GetWeaponDataFor(pItem->m_EquipClass);			
			m_pDescription[0]->SetText(pWeaponData->szEquipLongName);
			m_pDescription[1]->SetText(pWeaponData->szEquipDescription1);
			//m_pDescription[2]->SetText(pWeaponData->szEquipDescription2);
			//m_pDescription[2]->SetText(pWeaponData->szEquipDescription3);
		}	
	}
	else
	{
		m_pDescription[0]->SetText("");
		m_pDescription[1]->SetText("");
		//m_pDescription[2]->SetText("");
		//m_pDescription[3]->SetText("");
	}
	m_pDescription[2]->SetText("");
	m_pDescription[3]->SetText("");
}


void LoadoutDetailsPanel::ApplySchemeSettings(vgui::IScheme *pScheme)
{
	BaseClass::ApplySchemeSettings(pScheme);
	SetBgColor(Color(30,66,89,192));
	vgui::HFont hSmallFont;
	if (ScreenHeight() < 600)
		hSmallFont = pScheme->GetFont("VerdanaSmall", true);
	else
		hSmallFont = pScheme->GetFont("Sansman9", true);

	for (int i=0;i<4;i++)
	{
		if (m_pDescription[i])
		{
			m_pDescription[i]->SetFgColor(pScheme->GetColor("LightBlue", Color(255,255,255,255)));
			m_pDescription[i]->SetFont(hSmallFont);
		}
	}
	m_pDescription[0]->SetFgColor(Color(255,255,255,255));
	if (!m_bSetAlpha)
	{
		SetAlpha(0);
		//SetVisible(false);
		m_bSetAlpha = true;
	}
}


void LoadoutDetailsPanel::OnCommand( char const *cmd )
{
	if ( !Q_stricmp( cmd, "CloseDetails" ) )
	{
		m_bRegular = false;
		m_iEquipIndex = -1;
		SlideOutPanel();
	}
}