#ifndef VDEMOS_H
#define VDEMOS_H
#pragma once
#include "l4d360ui.h"
#include "tier1/utlvector.h"

namespace L4D360UI
{
class DemoPreviewPanel;
class Demos : public CL4DFrame
{
    DECLARE_CLASS_SIMPLE( Demos, CL4DFrame );
public:
    Demos( vgui::Panel *parent, const char *panelName );
    void OnOpen() OVERRIDE;
    void PaintBackground() OVERRIDE;
    void OnCommand( const char *command ) OVERRIDE;
protected:
    void ApplySchemeSettings( vgui::IScheme *scheme ) OVERRIDE;
private:
    struct Entry
    {
        char filename[MAX_PATH];
        char map[MAX_PATH];
        char player[MAX_PATH];
        char date[40];
        float duration;
        long modified;
        bool playable;
    };
    enum { PAGE_SIZE = 9 };
    DemoPreviewPanel *m_Previews[PAGE_SIZE];
    static int CompareNewest( const Entry *a, const Entry *b );
    void Discover();
    void Refresh();
    CUtlVector<Entry> m_Entries;
    int m_Page;
    int m_Selected;
};
}
#endif
