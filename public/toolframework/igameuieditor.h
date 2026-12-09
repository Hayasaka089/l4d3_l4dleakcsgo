#pragma once
#include "interface.h"
#include "vgui/VGUI.h"

// The layout backend stays in client.dll, where the live GameUI controls live.
class IGameUIEditor : public IBaseInterface
{
public:
    virtual bool Attach( vgui::VPANEL hierarchy, vgui::VPANEL inspector,
                         vgui::VPANEL preview, vgui::VPANEL toolbar ) = 0;
    virtual void SetActive( bool active ) = 0;
    virtual void Tick() = 0;
    virtual void Command( const char *command ) = 0;
    virtual bool HasUnsavedChanges() = 0;
    virtual void Detach() = 0;
};
#define GAMEUI_EDITOR_INTERFACE_VERSION "GameUIEditor001"
