#include "cbase.h"
#include "loadoutpanel.h"
#include "c_asw_player.h"
#include "c_asw_game_resource.h"
#include <vgui/vgui.h>
#include <vgui_controls/controls.h>
#include "vgui_controls/frame.h"
#include "iclientmode.h"
#include "vgui_controls\label.h"
#include "vgui_controls\panellistpanel.h"
#include "vgui_controls\imagepanel.h"
#include <vgui/ilocalize.h>
#include "rosterentry.h"
#include "asw_marine_profile.h"
#include "selectedmarinelistpanel.h"
#include "loadoutrow.h"
#include "c_asw_marine_resource.h"
#include "asw_equipment_list.h"
#include "vgui_controls/scrollbar.h"
#include "vgui_controls/scrollbarslider.h"
#include "briefingtooltip.h"
#include "vgui_controls/animationcontroller.h"
#include "vgui/mousecode.h"
#include <vgui_controls/imagepanel.h>
#include "asw_gamerules.h"
#include "loadoutcancelbutton.h"
#include "asw_weapon_parse.h"
#include "c_playerresource.h"
// JOYPAD REMOVED
//#include <vgui_controls/joypadfocus.h>
#include "loadoutdetailspanel.h"

// memdbgon must be the last include file in a .cpp file!!!
#include <tier0/memdbgon.h>

using namespace vgui;

ConVar asw_debug_tooltips("asw_debug_tooltips", "0", 0, "Prints debug messages about roster tooltips");

LoadoutPanel::LoadoutPanel(Panel *parent, const char *name) : Panel(parent, name)
{	
	m_fLastMouseCheckTime = 0;

	// loadout rows
	m_pMyLoadoutPanel = new vgui::PanelListPanel( this, "listpanel_myloadout" );
	m_pMyLoadoutPanel->AllowMouseWheel(false);
	m_pMyLoadoutPanel->SetShowScrollBar(false);	
	m_pMyLoadoutPanel->SetFirstColumnWidth(0);
	m_pOtherLoadoutPanel = new vgui::PanelListPanel( this, "listpanel_otherloadout" );
	m_pOtherLoadoutPanel->AllowMouseWheel(false);
	m_pOtherLoadoutPanel->SetShowScrollBar(false);
	m_pOtherLoadoutPanel->SetFirstColumnWidth(0);
	m_pCurrentlySelectingPanel = NULL;
	
	// labels
	wchar_t *text = L" ";
	m_pSelectLabel = new WrappedLabel(this, "loadoutselectlabel", text);
	m_pSelectLabel->SetContentAlignment(vgui::Label::a_north);
	m_pSelectLabel->SetMouseInputEnabled(false);

	m_pMyNameLabel = new WrappedLabel(this, "loadoutnamelabel", text);
	m_pMyNameLabel->SetContentAlignment(vgui::Label::a_northwest);
	m_pMyNameLabel->SetMouseInputEnabled(false);

	// equipment lists
	m_pRegularList = new vgui::PanelListPanel( this, "listpanel_myloadout" );
	m_pRegularList->SetShowScrollBar(true);	
	m_pRegularList->SetFirstColumnWidth(0);
	m_pRegularList->OverrideChildPanelWidth(false);
	m_pRegularList->SetVisible(false);
	m_pRegularList->SetAlpha(0);

	m_pExtraList = new vgui::PanelListPanel( this, "listpanel_myloadout" );
	m_pExtraList->SetShowScrollBar(true);	
	m_pExtraList->SetFirstColumnWidth(0);
	m_pExtraList->SetVisible(false);
	m_pExtraList->OverrideChildPanelWidth(false);
	m_pExtraList->SetAlpha(0);

	m_pCancelButton = new LoadoutCancelButton(this, "loadoutcancelbutton", "Cancel", this);

	PopulateEquipmentLists();

	m_pSelectingMarineResource = NULL;
	m_iSelectingSlot = -1;

	m_pQueuedMarineResource = NULL;
	m_iQueuedSlot = -1;

	m_fLastRegularListValue = -1;
	m_fLastExtraListValue = -1;

	m_iNumMyRows = 0;
	m_iNumOtherRows = 0;

	m_pNoMarinesSelectedLabel = new vgui::Label(this, "NoMarinesSelectedLabel", " ");

	m_pDetailsPanel = new LoadoutDetailsPanel(this, "LoadoutDetails");
	m_pDetailsPanel->SetAlpha(0);	// hidden at first
}

void LoadoutPanel::ApplySchemeSettings(IScheme *pScheme)
{
	BaseClass::ApplySchemeSettings(pScheme);
	m_pMyLoadoutPanel->SetBgColor(Color(0,0,0,0));
	m_pOtherLoadoutPanel->SetBgColor(Color(0,0,0,0));
	m_pRegularList->SetBgColor(pScheme->GetColor("Blank", Color(128,128,128,64)));
	m_pRegularList->GetScrollBar()->GetSlider()->SetFgColor(pScheme->GetColor("LightBlue", Color(128,128,128,64)));
	//m_pRegularList->SetShowScrollBar(false);
	m_pExtraList->SetBgColor(pScheme->GetColor("Blank", Color(128,128,128,64)));
	m_pExtraList->GetScrollBar()->GetSlider()->SetFgColor(pScheme->GetColor("LightBlue", Color(128,128,128,64)));
	//m_pExtraList->SetShowScrollBar(false);
	m_EquipBackgroundNormalColor = pScheme->GetColor("DarkBlueTrans", Color(0,0,0,64));
	m_EquipBackgroundLitColor = Color(255,255,255,64);
	m_EquipNormalColor = pScheme->GetColor("LightBlue", Color(128,128,255,255));
	m_EquipRestrictedColor = pScheme->GetColor("GreyBlue", Color(128,128,128,255));
	m_EquipRestrictedFillColor = pScheme->GetColor("DarkBlueTrans", Color(128,128,128,64));
}

LoadoutPanel::~LoadoutPanel()
{

}

void LoadoutPanel::OnThink()
{
	BaseClass::OnThink();	
	PopulateMyList();
	PopulateOtherList();
	RepositionLists();
	CheckMouseOverEquipmentList();
	//if ((m_pQueuedMarineResource!=m_pSelectingMarineResource || m_iQueuedSlot!=m_iSelectingSlot)
	//if (m_pQueuedMarineResource==NULL && m_pSelectingMarineResource!=NULL
			//&& m_pSelectLabel->GetAlpha() <= 0)
	//{
		//m_pSelectingMarineResource = NULL;
		//m_iQueuedSlot = -1;
	//}	

	if (m_pQueuedMarineResource
		&& m_pSelectLabel->GetAlpha() <= 0)
		FinishedSelectQueue();	
}

void LoadoutPanel::PerformLayout()
{
	int width = ScreenWidth();
	int height = ScreenHeight();

	SetSize(width, height * 0.9);
	SetPos(0, height *0.1);
	
	RepositionLists();
}

void LoadoutPanel::PopulateMyList()
{
	C_ASW_Player* player = C_ASW_Player::GetLocalASWPlayer();
	if (!player)
		return;

	C_ASW_Game_Resource* pGameResource = ASWGameResource();
	if (!pGameResource)
		return;

	m_iNumMyRows = 0;
	for (int i=0;i<pGameResource->GetMaxMarineResources();i++)
	{
		if (pGameResource->GetMarineResource(i) && pGameResource->GetMarineResource(i)->GetCommander()==player)
			m_iNumMyRows++;
	}

	// now make sure our list has enough elements in for this
	while (m_pMyLoadoutPanel->GetItemCount() < m_iNumMyRows)
	{
		// create a new loadout row and add it
		LoadoutRow* pLoadoutRow = new LoadoutRow(this, "MyLoadoutRow");
		m_pMyLoadoutPanel->AddItem(NULL, pLoadoutRow);
	}
	// remove any panels that are no longer being used by me
	for (int k=0;k<m_pMyLoadoutPanel->GetItemCount();k++)
	{
		LoadoutRow* pLoadoutRow = dynamic_cast<LoadoutRow*>(m_pMyLoadoutPanel->GetItemPanel(k));
		if (!pLoadoutRow)
			continue;
		if (k>=m_iNumMyRows)
			pLoadoutRow->SetVisible(false);
		else
			pLoadoutRow->SetVisible(true);		
	}
	
	int iCurrent = 0;
	for (int i=0;i<pGameResource->GetMaxMarineResources();i++)
	{
		if (pGameResource->GetMarineResource(i) && pGameResource->GetMarineResource(i)->GetCommander()==player)
		{
			LoadoutRow* pLoadoutRow = dynamic_cast<LoadoutRow*>(m_pMyLoadoutPanel->GetItemPanel(iCurrent));
			if (pLoadoutRow)
			{
				pLoadoutRow->SetMarineResource(pGameResource->GetMarineResource(i));
				if (iCurrent==0)
				{
					pLoadoutRow->SetPlayer(player->entindex());
					//pLoadoutRow->SetPlayerName(player->GetPlayerName());
				}
				else
				{
					pLoadoutRow->SetPlayer(-1);
					//pLoadoutRow->SetPlayerName(" ");
				}
			}
			iCurrent++;
		}
	}
}

void LoadoutPanel::PopulateOtherList()
{
	C_ASW_Player* player = C_ASW_Player::GetLocalASWPlayer();
	if (!player)
		return;

	C_ASW_Game_Resource* pGameResource = ASWGameResource();
	if (!pGameResource || !g_PR)
		return;

	// go through each player, adding their marines as rows
	int iStartRow = 0;
	m_iNumOtherRows = 0;
	for( int iClient = 1; iClient < MAX_PLAYERS; iClient++ )
	{
		if (!g_PR->IsConnected(iClient))
		{
			//if (iCounter % 5 == 0) Msg("Skipping %d as not connected\n", iClient);
			continue;
		}

		if ( iClient == player->entindex() )		// don't show local player's marines in this list
		{
			//if (iCounter % 5 == 0) Msg("Skipping %d as entindex matches local player's (%d)\n", iClient, player->entindex());
			continue;
		}
		
		for (int i=0;i<pGameResource->GetMaxMarineResources();i++)
		{
			if (pGameResource->GetMarineResource(i) && pGameResource->GetMarineResource(i)->GetCommanderIndex()==iClient)
				m_iNumOtherRows++;
		}

		// now make sure the list has enough elements in for this
		while (m_pOtherLoadoutPanel->GetItemCount() < m_iNumOtherRows)
		{
			// create a new loadout row and add it
			LoadoutRow* pLoadoutRow = new LoadoutRow(this, "MyLoadoutRow");
			m_pOtherLoadoutPanel->AddItem(NULL, pLoadoutRow);
		}
		
		int iCurrent = iStartRow;
		for (int i=0;i<pGameResource->GetMaxMarineResources();i++)
		{
			if (pGameResource->GetMarineResource(i) && pGameResource->GetMarineResource(i)->GetCommanderIndex()==iClient)
			{
				LoadoutRow* pLoadoutRow = dynamic_cast<LoadoutRow*>(m_pOtherLoadoutPanel->GetItemPanel(iCurrent));
				if (pLoadoutRow)
				{
					pLoadoutRow->SetMarineResource(pGameResource->GetMarineResource(i));
					if (iCurrent==iStartRow)
					{
						pLoadoutRow->SetPlayer(iClient);
						//pLoadoutRow->SetPlayerName(player->GetPlayerName());
					}
					else
					{
						pLoadoutRow->SetPlayer(-1);
						//pLoadoutRow->SetPlayerName(" ");
					}
				}
				iCurrent++;
			}
		}

		// set the first row of this player with our name
		//LoadoutRow* pLoadoutRow = dynamic_cast<LoadoutRow*>(m_pOtherLoadoutPanel->GetItemPanel(iStartRow));
		//if (pLoadoutRow)
			//pLoadoutRow->SetPlayerName(g_PR->GetPlayerName(iClient));

		iStartRow = iCurrent;	// make sure the next player adds his rows after outs		
	}

	// remove any panels that are no longer being used by other marines
	for (int k=0;k<m_pOtherLoadoutPanel->GetItemCount();k++)
	{
		LoadoutRow* pLoadoutRow = dynamic_cast<LoadoutRow*>(m_pOtherLoadoutPanel->GetItemPanel(k));
		if (!pLoadoutRow)
			continue;
		if (k>=m_iNumOtherRows)
			pLoadoutRow->SetVisible(false);
		else
			pLoadoutRow->SetVisible(true);		
	}

	// todo: lock the other player rows
}

// positions the two lists based on the last width and height and how many
//   elements are in each list
void LoadoutPanel::RepositionLists()
{
	// reposition my marine and other marine lists
	float list_x = ScreenWidth() * 0.2f;
	float list_w = ScreenWidth() * 0.6f;
	m_pMyLoadoutPanel->SetPos(list_x,0);		// fixed pos at the top
	float my_height = (ScreenHeight()*0.082 + m_pMyLoadoutPanel->GetVerticalBufferPixels()) * m_pMyLoadoutPanel->GetVisibleItemCount();
	m_pMyLoadoutPanel->SetSize(list_w, my_height);
	for (int i=0;i<m_pMyLoadoutPanel->GetItemCount();i++)
	{
		LoadoutRow* pLoadoutRow = dynamic_cast<LoadoutRow*>(m_pMyLoadoutPanel->GetItemPanel(i));
		if (pLoadoutRow)
			pLoadoutRow->InvalidateLayout(true);
	}
	if (m_pMyLoadoutPanel->GetVisibleItemCount() == 0)
	{
		if (!m_pNoMarinesSelectedLabel->IsVisible())
			m_pNoMarinesSelectedLabel->SetVisible(true);
		if (m_pOtherLoadoutPanel->GetVisibleItemCount() == 0)
		{
			m_pNoMarinesSelectedLabel->SetText("#asw_nomarines");
			m_pNoMarinesSelectedLabel->SetContentAlignment(vgui::Label::a_center);
			m_pNoMarinesSelectedLabel->SetPos(list_x,0);
			my_height = (ScreenHeight()*0.4);
			m_pNoMarinesSelectedLabel->SetSize(list_w, my_height);
		}
		else
		{
			m_pNoMarinesSelectedLabel->SetText("#asw_youhavenomarines");
			m_pNoMarinesSelectedLabel->SetContentAlignment(vgui::Label::a_center);
			m_pNoMarinesSelectedLabel->SetPos(list_x,0);
			my_height = (ScreenHeight()*0.1);
			m_pNoMarinesSelectedLabel->SetSize(list_w, my_height);
		}
	}
	else
	{
		if (m_pNoMarinesSelectedLabel->IsVisible())
			m_pNoMarinesSelectedLabel->SetVisible(false);
	}

	m_pOtherLoadoutPanel->SetPos(list_x, my_height + ScreenHeight()*0.05);		// fixed pos 5% down + height of 'my' list
	float other_height = (ScreenHeight()*0.082 + m_pOtherLoadoutPanel->GetVerticalBufferPixels()) * m_pOtherLoadoutPanel->GetVisibleItemCount();
	m_pOtherLoadoutPanel->SetSize(list_w, other_height);
	for (int i=0;i<m_pOtherLoadoutPanel->GetItemCount();i++)
	{
		LoadoutRow* pLoadoutRow = dynamic_cast<LoadoutRow*>(m_pOtherLoadoutPanel->GetItemPanel(i));
		if (pLoadoutRow)
			pLoadoutRow->InvalidateLayout(true);
	}

	// reposition the regular and extra lists
	//int reg_list_x = ScreenWidth() * 0.01;
	//int reg_list_y = ScreenHeight() *0.08;
	int equip_list_width = ScreenWidth() * 0.18f;
	int equip_list_height = ScreenHeight() * 0.64f;
	//m_pRegularList->SetPos(reg_list_x, reg_list_y);
	//m_pRegularList->SetSize(equip_list_width, equip_list_height);
	m_pRegularList->SetSize(equip_list_width, equip_list_height);
	for (int i=0;i<m_pRegularList->GetItemCount(); i++)
	{
		m_pRegularList->GetItemPanel(i)->SetSize(ScreenHeight() * 0.16f, ScreenHeight() * 0.08f);
	}	

	//m_pExtraList->SetPos(reg_list_x, reg_list_y);
	m_pExtraList->SetSize(equip_list_width, equip_list_height);
	for (int i=0;i<m_pExtraList->GetItemCount(); i++)
	{
		m_pExtraList->GetItemPanel(i)->SetSize(ScreenHeight() * 0.08f, ScreenHeight() * 0.08f);
	}
	//int reg_list_y = ScreenHeight() *0.08;
	m_pSelectLabel->SetSize(equip_list_width, ScreenHeight()*0.06);	// reg_list_y + ScreenHeight() * 0.09f
	//m_pSelectLabel->SetPos(reg_list_x, ScreenHeight() *0.01f);
	
	m_pCancelButton->SetSize(equip_list_width * 0.75f, ScreenHeight()*0.06);
	//m_pCancelButton->SetPos(reg_list_x, ScreenHeight() * 0.8f);	
}

void LoadoutPanel::PopulateEquipmentLists()
{
	if (!ASWEquipmentList())
		return;

	// regular
	for (int i=0;i<ASWEquipmentList()->GetNumRegular(false);i++)
	{
		vgui::ImagePanel* pEntry = new LoadoutImagePanel(m_pRegularList, "LoadoutRegularEntry", this, i, true);		
		pEntry->SetShouldScaleImage(true);		
		CASW_EquipItem* pItem = ASWEquipmentList()->GetRegular(i);
		if (pItem)
		{
			CASW_WeaponInfo* pWeaponData = ASWEquipmentList()->GetWeaponDataFor(pItem->m_EquipClass);			
			pEntry->SetImage(pWeaponData->szEquipIcon);
		}
		//pEntry->SetSize(ScreenHeight() * 0.16f, ScreenHeight() * 0.08f);
		m_pRegularList->AddItem(NULL, pEntry);
	}

	// extra
	for (int i=0;i<ASWEquipmentList()->GetNumExtra(false);i++)
	{
		vgui::ImagePanel* pEntry = new LoadoutImagePanel(m_pExtraList, "LoadoutRegularEntry", this, i, false);
		pEntry->SetShouldScaleImage(true);		
		CASW_EquipItem* pItem = ASWEquipmentList()->GetExtra(i);
		if (pItem)
		{
			CASW_WeaponInfo* pWeaponData = ASWEquipmentList()->GetWeaponDataFor(pItem->m_EquipClass);			
			pEntry->SetImage(pWeaponData->szEquipIcon);
		}
		//pEntry->SetSize(ScreenHeight() * 0.08f, ScreenHeight() * 0.08f);
		m_pExtraList->AddItem(NULL, pEntry);
	}
}

#define ASW_EQUIP_SCROLL_SPEED ScreenHeight()*0.005f
void LoadoutPanel::CheckMouseOverEquipmentList()
{
	if (m_fLastMouseCheckTime == 0)
		m_fLastMouseCheckTime = gpGlobals->curtime;	
	m_fLastMouseCheckTime = gpGlobals->curtime;
	if (!IsVisible())
		return;

	// JOYPAD REMOVED
	/*
	float fDelta = gpGlobals->curtime - m_fLastMouseCheckTime;
	float fScroll = fDelta * ASW_EQUIP_SCROLL_SPEED;
	*/

	// regular	
	if (m_pRegularList->IsVisible() && IsVisible() && GetAlpha() > 0)
	{		
		for (int i=0;i<m_pRegularList->GetItemCount(); i++)
		{
			vgui::Panel* pPanel = m_pRegularList->GetItemPanel(i);
			if (pPanel->IsCursorOver() && pPanel->IsFullyVisible())
			{
				// JOYPAD REMOVED
				/*
				if (GetJoypadFocus() && GetJoypadFocus()->IsJoypadMode() && m_pRegularList->GetScrollBar())
				{
					// if we're highlighting a panel in the lower half of the list, scroll down.
					int smin, smax;
					m_pRegularList->GetScrollBar()->GetRange(smin, smax);
					smax -= m_pRegularList->GetScrollBar()->GetRangeWindow() - pPanel->GetTall();
					float f = float(i) / float(m_pRegularList->GetItemCount());
					float desired_value = smin + (smax - smin) * f;
					float cur_value = m_pRegularList->GetScrollBar()->GetValue();
					if (cur_value < desired_value)
						m_pRegularList->GetScrollBar()->SetValue(min(desired_value, cur_value + fScroll));
					else if (cur_value > desired_value)
						m_pRegularList->GetScrollBar()->SetValue(max(desired_value, cur_value - fScroll));
				}
				*/
				vgui::ScrollBar* pBar = m_pRegularList->GetScrollBar();
				//if (g_pBriefingTooltip->GetTooltipPanel()!= pPanel
					//|| pBar && pBar->GetValue() != m_fLastRegularListValue)
				{
					CASW_EquipItem* pItem = ASWEquipmentList()->GetRegular(i);
					if (pItem)
					{
						CASW_WeaponInfo* pWeaponData = ASWEquipmentList()->GetWeaponDataFor(pItem->m_EquipClass);
						int tx, ty, w, h;
						tx = ty = 0;
						pPanel->LocalToScreen(tx, ty);
						pPanel->GetSize(w, h);
						tx += w * 0.5f;
						ty -= h * 0.01f;
						if (asw_debug_tooltips.GetBool())
							Msg("Loadout Panel setting tooltip");
						if (g_hBriefingTooltip.Get())
							g_hBriefingTooltip->SetTooltip(pPanel, pWeaponData->szEquipLongName, GetListTooltipText(true, i),
								tx, ty);
						m_fLastRegularListValue = pBar->GetValue();
					}
				}
			}
		}
	}
	// extra
	if (m_pExtraList->IsVisible() && IsVisible() && GetAlpha() > 0)
	{
		for (int i=0;i<m_pExtraList->GetItemCount(); i++)
		{
			vgui::Panel* pPanel = m_pExtraList->GetItemPanel(i);			
			if (pPanel->IsCursorOver() && pPanel->IsFullyVisible())
			{
				// JOYPAD REMOVED
				/*
				if (GetJoypadFocus() && GetJoypadFocus()->IsJoypadMode() && m_pRegularList->GetScrollBar())
				{
					// if we're highlighting a panel in the lower half of the list, scroll down.
					int smin, smax;
					m_pExtraList->GetScrollBar()->GetRange(smin, smax);
					smax -= m_pExtraList->GetScrollBar()->GetRangeWindow() - pPanel->GetTall();
					float f = float(i) / float(m_pExtraList->GetItemCount());
					float desired_value = smin + (smax - smin) * f;
					float cur_value = m_pExtraList->GetScrollBar()->GetValue();
					if (cur_value < desired_value)
						m_pExtraList->GetScrollBar()->SetValue(min(desired_value, cur_value + fScroll));
					else if (cur_value > desired_value)
						m_pExtraList->GetScrollBar()->SetValue(max(desired_value, cur_value - fScroll));
				}
				*/
				vgui::ScrollBar* pBar = m_pExtraList->GetScrollBar();
				//if (g_pBriefingTooltip->GetTooltipPanel()!= pPanel
					//|| pBar && pBar->GetValue() != m_fLastExtraListValue)
				{
					CASW_EquipItem* pItem = ASWEquipmentList()->GetExtra(i);
					if (pItem)
					{
						CASW_WeaponInfo* pWeaponData = ASWEquipmentList()->GetWeaponDataFor(pItem->m_EquipClass);
						int tx, ty, w, h;
						tx = ty = 0;
						pPanel->LocalToScreen(tx, ty);
						pPanel->GetSize(w, h);
						tx += w * 0.5f;
						ty -= h * 0.01f;
						if (g_hBriefingTooltip.Get())
							g_hBriefingTooltip->SetTooltip(pPanel, pWeaponData->szEquipLongName, GetListTooltipText(false, i),
								tx, ty);
						m_fLastExtraListValue = pBar->GetValue();
					}
				}
			}
		}
	}
}

void LoadoutPanel::ReturnJoypadCursorToLoadoutRow()
{
	// which loadout row?
	for (int i=0;i<m_pMyLoadoutPanel->GetItemCount();i++)
	{
		LoadoutRow *pLR = dynamic_cast<LoadoutRow*>(m_pMyLoadoutPanel->GetItemPanel(i));
		if (pLR && pLR->m_hMarineResource.Get() == m_pSelectingMarineResource)
		{
			vgui::Panel *pPanel = pLR->m_PrimaryImagePanel;
			if (m_iSelectingSlot == 1)
				pPanel = pLR->m_SecondaryImagePanel;
			else if (m_iSelectingSlot == 2)
				pPanel = pLR->m_ExtraImagePanel;
			// JOYPAD REMOVED
			//GetJoypadFocus()->SetFocusPanel(pPanel, false);
		}
	}
}

// equip clicked in one of the lists
void LoadoutPanel::EquipClicked(vgui::MouseCode code, LoadoutImagePanel* pEquipPanel)
{	
	if (code == MOUSE_LEFT)
	{
		C_ASW_Player* player = C_ASW_Player::GetLocalASWPlayer();
		if (!player)
			return;

		C_ASW_Game_Resource* pGameResource = ASWGameResource();
		if (!pGameResource)
			return;

		if (m_pSelectingMarineResource && m_iSelectingSlot!=-1 && m_pSelectingMarineResource->GetCommanderIndex() == player->entindex())
		{	
			// put the joypad cursor back no the piece of equip we just changed
			// JOYPAD REMOVED
			/*
			if (engine->ASW_IsJoypadMode() && GetJoypadFocus())
			{
				ReturnJoypadCursorToLoadoutRow();
			}
			*/
			// tell the server to set our equip			
			player->LoadoutSelectEquip(pGameResource->GetIndexFor(m_pSelectingMarineResource),
				m_iSelectingSlot, pEquipPanel->m_iIndex);
			m_pQueuedMarineResource = NULL;
			m_iQueuedSlot = -1;
			SlideOutEquipPanel();
			HighlightEquip(NULL);

			CLocalPlayerFilter filter;
			C_BaseEntity::EmitSound( filter, -1 /*SOUND_FROM_LOCAL_PLAYER*/, "ASWInterface.SelectWeapon" );
		}
	}
	else if (code == MOUSE_RIGHT)
	{
		// show weapon info
		if (pEquipPanel)
			ShowWeaponInfo(pEquipPanel->m_bRegular, pEquipPanel->m_iIndex);
	}
}

// causes the equipment list to pop up for selecting something
void LoadoutPanel::SelectingEquip(int slot, C_ASW_Marine_Resource* pMarineResource)
{
	// if we clicked the same slot as current, ignore the click
	if (pMarineResource == m_pSelectingMarineResource
			&& slot ==  m_iSelectingSlot && m_pSelectLabel->GetAlpha()>0)
			return;

	// if we clicked the same slot as the queued, ignore the click
	if (pMarineResource == m_pQueuedMarineResource
			&& slot ==  m_iQueuedSlot)
			return;

	CLocalPlayerFilter filter;
	C_BaseEntity::EmitSound( filter, -1 /*SOUND_FROM_LOCAL_PLAYER*/, "ASWInterface.SelectWeaponSlot" );

	if (m_pSelectingMarineResource)
	{
		// we're already selecting a piece of equip, so need to fade out the panel
		//  and queue up the next one

		m_pQueuedMarineResource = pMarineResource;
		m_iQueuedSlot = slot;
		SlideOutEquipPanel();
		return;
	}

	// otherwise we can slide it in now
	m_pQueuedMarineResource = pMarineResource;
	m_iQueuedSlot = slot;
	FinishedSelectQueue();
}

void LoadoutPanel::SlideOutEquipPanel()
{
	float fDelay = 0.3f;

	// slide it all out
	if (m_iSelectingSlot == 2)
	{
		GetAnimationController()->RunAnimationCommand(m_pExtraList, "Alpha", 0, 0, fDelay, AnimationController::INTERPOLATOR_LINEAR);
		//GetAnimationController()->RunAnimationCommand(m_pExtraList, "xpos", -m_pExtraList->GetWide(), 0, fDelay, AnimationController::INTERPOLATOR_ACCEL);
		GetAnimationController()->RunAnimationCommand(m_pExtraList, "xpos", ScreenWidth() + 1, 0, fDelay, AnimationController::INTERPOLATOR_ACCEL);		
	}
	else if (m_iSelectingSlot != -1)
	{
		GetAnimationController()->RunAnimationCommand(m_pRegularList, "Alpha", 0, 0, fDelay, AnimationController::INTERPOLATOR_LINEAR);
		GetAnimationController()->RunAnimationCommand(m_pRegularList, "xpos", -m_pRegularList->GetWide(), 0, fDelay, AnimationController::INTERPOLATOR_ACCEL);				
	}
	GetAnimationController()->RunAnimationCommand(m_pSelectLabel, "Alpha", 0, 0, fDelay, AnimationController::INTERPOLATOR_LINEAR);
	GetAnimationController()->RunAnimationCommand(m_pCancelButton, "Alpha", 0, 0, fDelay, AnimationController::INTERPOLATOR_LINEAR);	

	CLocalPlayerFilter filter;
	C_BaseEntity::EmitSound( filter, -1 /*SOUND_FROM_LOCAL_PLAYER*/, "ASWInterface.WeaponSlideOff" );
}

// move the queued marine resource and slot to the currently selected and slide the panel in
void LoadoutPanel::FinishedSelectQueue()
{
	// set the currently selecting
	m_iSelectingSlot = m_iQueuedSlot;
	m_pSelectingMarineResource = m_pQueuedMarineResource;
	m_pQueuedMarineResource = NULL;
	m_iQueuedSlot = -1;

	if (!m_pSelectingMarineResource)
		return;

	float fDelay = 0;
	int reg_list_x = ScreenWidth() * 0.01;
	int reg_list_y = ScreenHeight() *0.08;

	// slide the appropriate panel in and set the label
	if (m_iSelectingSlot == 2)
	{
		reg_list_x = ScreenWidth() - m_pExtraList->GetWide() - reg_list_x;
		m_pExtraList->SetAlpha(0);
		m_pExtraList->SetVisible(true);
		m_pSelectLabel->SetAlpha(0);
		m_pCancelButton->SetAlpha(0);		
		GetAnimationController()->RunAnimationCommand(m_pExtraList, "Alpha", 255.0f, fDelay, 0.3f, AnimationController::INTERPOLATOR_LINEAR);	
		GetAnimationController()->RunAnimationCommand(m_pSelectLabel, "Alpha", 255.0f, fDelay, 0.3f, AnimationController::INTERPOLATOR_LINEAR);	
		GetAnimationController()->RunAnimationCommand(m_pCancelButton, "Alpha", 255.0f, fDelay, 0.3f, AnimationController::INTERPOLATOR_LINEAR);			
		//m_pExtraList->SetPos(-m_pExtraList->GetWide(), reg_list_y);
		m_pExtraList->SetPos(ScreenWidth() + 1, reg_list_y);		
		
		GetAnimationController()->RunAnimationCommand(m_pExtraList, "xpos", reg_list_x, fDelay, 0.3f, AnimationController::INTERPOLATOR_DEACCEL);		
		char buffer[64];
		Q_snprintf(buffer, 64, "Select %s's\nExtra item", m_pSelectingMarineResource->GetProfile()->m_ShortName);
		m_pSelectLabel->SetText(buffer);
		m_pSelectLabel->SetPos(reg_list_x, ScreenHeight() *0.014f);
		CheckEquipAllowances(m_pExtraList);		

		// set joypad focus to the top of the list, if we're using a joypad	 todo: should be current item?
		// JOYPAD REMOVED
		/*
		if (engine->ASW_IsJoypadMode() && GetJoypadFocus())
		{
			GetJoypadFocus()->SetFocusPanel(m_pExtraList->GetItemPanel(0), false);			
		}
		*/

		CLocalPlayerFilter filter;
		C_BaseEntity::EmitSound( filter, -1 /*SOUND_FROM_LOCAL_PLAYER*/, "ASWInterface.WeaponSlideOn" );
		m_pCancelButton->SetPos(reg_list_x + ScreenWidth() * 0.045f, reg_list_y + ScreenHeight() * 0.66f);		
	}
	else if (m_iSelectingSlot != -1)
	{
		m_pRegularList->SetAlpha(0);
		m_pRegularList->SetVisible(true);
		m_pSelectLabel->SetAlpha(0);
		m_pCancelButton->SetAlpha(0);
		GetAnimationController()->RunAnimationCommand(m_pRegularList, "Alpha", 255.0f, fDelay, 0.3f, AnimationController::INTERPOLATOR_LINEAR);		
		GetAnimationController()->RunAnimationCommand(m_pSelectLabel, "Alpha", 255.0f, fDelay, 0.3f, AnimationController::INTERPOLATOR_LINEAR);	
		GetAnimationController()->RunAnimationCommand(m_pCancelButton, "Alpha", 255.0f, fDelay, 0.3f, AnimationController::INTERPOLATOR_LINEAR);
		m_pRegularList->SetPos(-m_pRegularList->GetWide(), reg_list_y);
		GetAnimationController()->RunAnimationCommand(m_pRegularList, "xpos", reg_list_x, fDelay, 0.3f, AnimationController::INTERPOLATOR_DEACCEL);
		char buffer[64];
		if (m_iSelectingSlot == 0)
			Q_snprintf(buffer, 64, "Select %s's\nPrimary item", m_pSelectingMarineResource->GetProfile()->m_ShortName);
		else
			Q_snprintf(buffer, 64, "Select %s's\nSecondary item", m_pSelectingMarineResource->GetProfile()->m_ShortName);
		m_pSelectLabel->SetText(buffer);		
		m_pSelectLabel->SetPos(reg_list_x, ScreenHeight() *0.014f);
		CheckEquipAllowances(m_pRegularList);

		// set joypad focus to the top of the list, if we're using a joypad	 todo: should be current item?
		// JOYPAD REMOVED
		/*
		if (engine->ASW_IsJoypadMode() && GetJoypadFocus())
		{
			GetJoypadFocus()->SetFocusPanel(m_pRegularList->GetItemPanel(0), false);			
		}
		*/

		CLocalPlayerFilter filter;
		C_BaseEntity::EmitSound( filter, -1 /*SOUND_FROM_LOCAL_PLAYER*/, "ASWInterface.WeaponSlideOn" );
		m_pCancelButton->SetPos(reg_list_x, reg_list_y + ScreenHeight() * 0.66f);
	}		
}

// pop up the detailed weapon info panel
void LoadoutPanel::ShowWeaponInfo(bool bRegular, int iEquipIndex)
{
	if (m_pDetailsPanel)
		m_pDetailsPanel->ShowWeaponInfo(bRegular, iEquipIndex);
}

void LoadoutPanel::HighlightEquip(LoadoutImagePanel* pPanel)
{
	if (m_pCurrentlySelectingPanel)
	{
		m_pCurrentlySelectingPanel->m_bSelected = false;
	}

	m_pCurrentlySelectingPanel = pPanel;

	if (m_pCurrentlySelectingPanel)
	{
		m_pCurrentlySelectingPanel->m_bSelected = true;
	}
}

bool LoadoutPanel::IsAllowedEquip(bool bRegular, int i)
{
	CASW_EquipItem* pItem = m_iSelectingSlot == 2 ?
			ASWEquipmentList()->GetExtra(m_pSelectingMarineResource->m_iExtra) :
			(m_iSelectingSlot == 1 ?
				ASWEquipmentList()->GetRegular(m_pSelectingMarineResource->m_iSecondary) :
				ASWEquipmentList()->GetRegular(m_pSelectingMarineResource->m_iPrimary));
	const char* szSwappingClass = pItem ? pItem->m_EquipClass : 0;
	bool bAllowed = true;
	if (bRegular)
	{
		const char* szWeaponClass = ASWEquipmentList()->GetRegular(i)->m_EquipClass;
		bAllowed = ASWGameRules()->MarineCanPickup(m_pSelectingMarineResource, szWeaponClass, szSwappingClass);
	}
	else
	{
		const char* szWeaponClass = ASWEquipmentList()->GetExtra(i)->m_EquipClass;
		bAllowed = ASWGameRules()->MarineCanPickup(m_pSelectingMarineResource, szWeaponClass, szSwappingClass);
	}
	return bAllowed;
}

void LoadoutPanel::CheckEquipAllowances(vgui::PanelListPanel* m_pList)
{	
	for (int i=0;i<m_pList->GetItemCount();i++)
	{
		bool bAllowed = IsAllowedEquip(m_pList==m_pRegularList, i);
		// shade appropriately
		vgui::ImagePanel* pEntry = dynamic_cast<vgui::ImagePanel*>(m_pList->GetItemPanel(i));
		if (pEntry)
		{
			if (bAllowed)
			{
				pEntry->SetDrawColor(m_EquipNormalColor);
				pEntry->SetFillColor(m_EquipRestrictedColor);
			}
			else
			{
				pEntry->SetFillColor(m_EquipRestrictedColor);
				pEntry->SetDrawColor(m_EquipRestrictedColor);
				pEntry->SetFillColor(m_EquipRestrictedFillColor);
			}
		}
	}
}

const char* LoadoutPanel::GetListTooltipText(bool bRegular, int iIndex)
{
	CASW_EquipItem* pItem;
	if (bRegular)
		pItem = ASWEquipmentList()->GetRegular(iIndex);
	else
		pItem = ASWEquipmentList()->GetExtra(iIndex);

	char ReqText[64];
	ReqText[0]=0;
	if (pItem)
	{
		CASW_WeaponInfo* pWeaponData = ASWEquipmentList()->GetWeaponDataFor(pItem->m_EquipClass);
		if (pWeaponData)
		{
			if (pWeaponData->m_bFirstAid)
				Q_snprintf(ReqText, 64, "REQUIRES FIRST AID SKILL\n");
			else if (pWeaponData->m_bTech)
				Q_snprintf(ReqText, 64, "REQUIRES TECHNICAL SKILL\n");
			else if (pWeaponData->m_bSpecialWeapons)
				Q_snprintf(ReqText, 64, "REQUIRES SPECIAL WEAPONS SKILL\n");
			else if (pWeaponData->m_bSapper)
				Q_snprintf(ReqText, 64, "REQUIRES N.C.O. RANK\n");
			else if (pWeaponData->m_bSarge)
				Q_snprintf(ReqText, 64, "ONLY SARGE MAY USE THIS ITEM\n");
			else if (pWeaponData->m_bTracker)
				Q_snprintf(ReqText, 64, "REQUIRES TRACKING SKILL\n");
		}		
	}
	bool bAllowed = IsAllowedEquip(bRegular, iIndex);
	static char buffer[255];
	if (bAllowed)
	{
		if (ReqText[0] != 0)
			Q_snprintf(buffer, 255, "%sLeft click to select\nRight click for equipment info", ReqText);
		else
			Q_snprintf(buffer, 255, "Left click to select\nRight click for equipment info");
	}
	else
	{
		if (ReqText[0] != 0)
			Q_snprintf(buffer, 255, "%sRight click for equipment info", ReqText);
		else
			Q_snprintf(buffer, 255, "Right click for equipment info");
	}
	return buffer;
}

void LoadoutPanel::OnLeftLoadoutPage()
{
	if (m_pCancelButton && m_pCancelButton->GetAlpha() > 0)
	{
		m_pCancelButton->OnMouseReleased(MOUSE_LEFT);
	}
}