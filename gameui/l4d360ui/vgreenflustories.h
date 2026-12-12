#pragma once
#include "l4d360ui.h"
#include "utlvector.h"
#include "utlstring.h"
namespace vgui { class ListPanel; class Label; class ImagePanel; class ComboBox; }
namespace L4D360UI
{
class L4D360HybridButton;
class GreenFluStoriesDialog : public CL4DFrame
{
    DECLARE_CLASS_SIMPLE( GreenFluStoriesDialog, CL4DFrame );
public:
    GreenFluStoriesDialog( vgui::Panel *parent, const char *name );
    ~GreenFluStoriesDialog();
    void OnOpen() override;
protected:
    void ApplySchemeSettings( vgui::IScheme *scheme ) override;
    void PerformLayout() override;
    void PaintBackground() override;
    void OnCommand( const char *command ) override;
    void OnKeyCodePressed( vgui::KeyCode code ) override;
    MESSAGE_FUNC( OnStorySelected, "ItemSelected" );
private:
    void Populate();
    void SelectStory();
    void StartStory();
    struct Story
    {
        CUtlString campaign, id, map, title, description, image, location;
        int survivor;
        int chapter;
    };
    CUtlVector<Story> m_Stories;
    KeyValues *m_Characters;
    vgui::ListPanel *m_List;
    vgui::Label *m_Description;
    vgui::Label *m_Status;
    vgui::ImagePanel *m_Image;
    KeyValues *FindCharacter( int survivor ) const;
    vgui::Label *m_Character;
    vgui::Label *m_Location;
    vgui::Label *m_StoryTitle;
    vgui::ImagePanel *m_Portrait;
    vgui::ComboBox *m_Difficulty;
    L4D360HybridButton *m_Start;
    bool m_bStarting;
};
}
