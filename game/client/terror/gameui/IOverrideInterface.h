#pragma once
#include "vgui/VGUI.h"

class IOverrideInterface
{
  public:
	virtual ~IOverrideInterface() {}
	virtual void Create( vgui::VPANEL parent ) = 0;
	virtual vgui::VPANEL GetPanel() = 0;
	virtual void Destroy() = 0;
};

extern IOverrideInterface *OverrideUI;
void OverrideGameUI();
