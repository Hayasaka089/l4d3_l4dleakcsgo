// OverrideInterface.cpp
#include "cbase.h"
#include "IOverrideInterface.h"
#include "OverrideUI_RootPanel.h"
#include "ienginevgui.h"

class COverrideInterface : public IOverrideInterface
{
  public:
	COverrideInterface() : MainMenu( NULL ) {}

	void Create( vgui::VPANEL parent ) override
	{
		if ( MainMenu )
			return;

		MainMenu = new OverrideUI_RootPanel( 0 );
	}

	vgui::VPANEL GetPanel() override
	{
		return MainMenu ? MainMenu->GetVPanel() : 0;
	}

	void Destroy() override
	{
		if ( MainMenu )
		{
			MainMenu->SetParent( (vgui::Panel *)NULL );
			delete MainMenu;
			MainMenu = NULL;
		}
	}

  private:
	OverrideUI_RootPanel *MainMenu;
};

static COverrideInterface g_SMenu;
IOverrideInterface *OverrideUI = &g_SMenu;
