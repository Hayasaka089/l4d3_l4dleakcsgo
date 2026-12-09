// OverrideUI_RootPanel.h
#pragma once
#include "vgui_controls/EditablePanel.h"
#include "vgui_controls/PHandle.h"
#include "GameUI/IGameUI.h"

class CGameUI;

class OverrideUI_RootPanel : public vgui::EditablePanel
{
	DECLARE_CLASS_SIMPLE( OverrideUI_RootPanel, vgui::EditablePanel );

  public:
	explicit OverrideUI_RootPanel( vgui::VPANEL parent );
	~OverrideUI_RootPanel() override;

	CGameUI *GetGameUI();
	vgui::VPANEL GetLoadingSink()
	{
		vgui::EditablePanel *pLoadingSink = m_pLoadingSink;
		return pLoadingSink ? pLoadingSink->GetVPanel() : 0;
	}

  protected:
	void ApplySchemeSettings( vgui::IScheme *pScheme ) override;
	void OnThink() override;
	void PaintBackground() override;

  private:
	vgui::DHANDLE<vgui::EditablePanel> m_pLoadingSink;
};
