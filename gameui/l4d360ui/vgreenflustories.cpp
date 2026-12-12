#include "vgreenflustories.h"
#include "vhybridbutton.h"
#include "vfooterpanel.h"
#include "matchmaking/imatchframework.h"

#include "filesystem.h"
#include "KeyValues.h"
#include "fmtstr.h"
#include "vgui/ISurface.h"
#include <vgui/ILocalize.h>
#include <vgui_controls/ListPanel.h>
#include <vgui_controls/Label.h>
#include <vgui_controls/ImagePanel.h>
#include <vgui_controls/ComboBox.h>
#include "tier0/memdbgon.h"
using namespace L4D360UI;
using namespace vgui;

GreenFluStoriesDialog::GreenFluStoriesDialog( Panel *parent, const char *name )
    : BaseClass( parent, name ), m_Characters( new KeyValues( "GreenFluCharacters" ) ), m_bStarting( false )
{
    SetDeleteSelfOnClose( true );
    SetProportional( true );
    SetUpperGarnishEnabled( true );
    SetLowerGarnishEnabled( true );
    m_List = new ListPanel( this, "Stories" );
    m_List->AddColumnHeader( 0, "title", "", 240 );
    m_List->SetColumnHeaderHeight( 1 );
    m_List->SetMultiselectEnabled( false );
    m_List->AddActionSignalTarget( this );
    m_Description = new Label( this, "Description", "" );
    m_Description->SetWrap( true );
    m_Description->SetContentAlignment( Label::a_northwest );
    m_Status = new Label( this, "Status", "" );
    m_Status->SetWrap( true );
    m_Image = new ImagePanel( this, "StoryImage" );
    m_Image->SetShouldScaleImage( true );
    m_Character = new Label( this, "Character", "" );
    m_Location = new Label( this, "Location", "" );
    m_StoryTitle = new Label( this, "StoryTitle", "" );
    m_Portrait = new ImagePanel( this, "Portrait" );
    m_Portrait->SetShouldScaleImage( true );
    m_Difficulty = new ComboBox( this, "Difficulty", 5, false );
    const char *keys[] = { "Easy", "Normal", "Hard", "Impossible", "Apocalypse" };
    const char *labels[] = { "#L4D360UI_Difficulty_Easy", "#L4D360UI_Difficulty_Normal",
        "#L4D360UI_Difficulty_Hard", "#L4D360UI_Difficulty_Impossible", "#L4D360UI_Difficulty_Apocalypse" };
    for ( int i = 0; i < ARRAYSIZE( keys ); ++i )
    {
        KeyValues *data = new KeyValues( "difficulty" );
        data->SetString( "value", keys[i] );
        m_Difficulty->AddItem( labels[i], data );
        data->deleteThis();
    }
    m_Difficulty->ActivateItemByRow( 1 );
    m_Start = new L4D360HybridButton( this, "BtnStart", "#L4D360UI_GFS_Menu_Start" );
    m_Start->SetCommand( "StartStory" );
    m_Start->AddActionSignalTarget( this );
    L4D360HybridButton *back = new L4D360HybridButton( this, "BtnBack", "#L4D360UI_Back" );
    back->SetCommand( "Back" );
    back->AddActionSignalTarget( this );
}
GreenFluStoriesDialog::~GreenFluStoriesDialog() { m_Characters->deleteThis(); }
void GreenFluStoriesDialog::ApplySchemeSettings( IScheme *scheme )
{
    BaseClass::ApplySchemeSettings( scheme );
    SetupAsDialogStyle();
    m_List->SetColumnHeaderHeight( 1 );
    // ListPanel also uses header visibility to decide whether to paint its cells.
}
void GreenFluStoriesDialog::PerformLayout()
{
    BaseClass::PerformLayout();
    if ( GetParent() ) SetBounds( 0, 0, GetParent()->GetWide(), GetParent()->GetTall() );
}
void GreenFluStoriesDialog::PaintBackground()
{
    DrawDialogBackground( "#L4D360UI_GFS_Menu_Title", NULL, "#L4D360UI_GFS_Menu_Subtitle", NULL );
}
void GreenFluStoriesDialog::OnOpen()
{
    BaseClass::OnOpen();
    m_bStarting = false;
    Populate();
    if ( CL4DFooterPanel *footer = CL4DBasePanel::GetSingleton().GetFooterPanel() )
    {
        footer->SetButtons( FB_ABUTTON | FB_BBUTTON, FF_AB_ONLY, true );
        footer->SetButtonText( FB_ABUTTON, "#L4D360UI_GFS_Menu_Start" );
        footer->SetButtonText( FB_BBUTTON, "#L4D360UI_Back" );
    }
    m_List->RequestFocus();
}
void GreenFluStoriesDialog::Populate()
{
    // Rebuild UI rows from the mounted native mission catalogue.
    // The native matchmaking catalogue already loads missions/GFS/*.txt.
    m_List->RemoveAll();
    m_Stories.Purge();
    m_Characters->Clear();
    m_Characters->LoadFromFile( g_pFullFileSystem, "scripts/greenflucharacters.txt", "GAME" );
    KeyValues *missions = g_pIMatchExtL4D ? g_pIMatchExtL4D->GetAllMissions() : NULL;
    for ( KeyValues *mission = missions ? missions->GetFirstTrueSubKey() : NULL;
        mission; mission = mission->GetNextTrueSubKey() )
    {
        if ( !mission->GetBool( "gfs_mission" ) ) continue;
        KeyValues *mode = mission->FindKey( "modes/coop" );
        const int count = mode ? mode->GetInt( "chapters" ) : 0;
        for ( int chapter = 1; chapter <= count; ++chapter )
        {
            KeyValues *map = mode->FindKey( CFmtStr( "%d", chapter ) );
            KeyValues *rules = map ? map->FindKey( "GFS" ) : NULL;
            if ( !rules || !*rules->GetString( "Id" ) ) continue;
            const int index = m_Stories.AddToTail();
            Story &story = m_Stories[index];
            story.campaign = mission->GetName();
            story.id = rules->GetString( "Id" );
            story.chapter = chapter;
            story.map = map->GetString( "Map" );
            story.title = map->GetString( "DisplayName", mission->GetString( "DisplayTitle" ) );
            story.description = map->GetString( "Description", mission->GetString( "Description" ) );
            story.image = map->GetString( "Image", "maps/unknown" );
            story.survivor = rules->GetInt( "Survivor", -1 );
            story.location = rules->GetString( "Location", "" );
            KeyValues *row = new KeyValues( "story" );
            const wchar_t *title = g_pVGuiLocalize->Find( story.title.Get() );
            if ( title ) row->SetWString( "title", title );
            else row->SetString( "title", story.title.Get() );
            row->SetInt( "story", index );
            m_List->AddItem( row, index, false, false );
            row->deleteThis();
        }
    }
    if ( m_List->GetItemCount() ) m_List->SetSingleSelectedItem( m_List->GetItemIDFromRow( 0 ) );
    SelectStory();
}
void GreenFluStoriesDialog::OnStorySelected() { SelectStory(); }
KeyValues *GreenFluStoriesDialog::FindCharacter( int survivor ) const
{
    if ( survivor < 0 ) return NULL;
    KeyValues *profiles = m_Characters->FindKey( "survivors" );
    for ( KeyValues *profile = profiles ? profiles->GetFirstTrueSubKey() : NULL;
          profile; profile = profile->GetNextTrueSubKey() )
        if ( profile->GetInt( "id", -1 ) == survivor ) return profile;
    return NULL;
}
void GreenFluStoriesDialog::SelectStory()
{
    m_Start->SetEnabled( false );
    m_Status->SetText( "" );
    m_Character->SetText( "" );
    m_Location->SetText( "" );
    m_StoryTitle->SetText( "" );
    m_Portrait->SetVisible( false );
    m_Image->SetImage( "maps/unknown" );
    if ( !m_List->GetSelectedItemsCount() )
    {
        m_Description->SetText( "#L4D360UI_GFS_Menu_Empty" );
        return;
    }
    KeyValues *row = m_List->GetItem( m_List->GetSelectedItem( 0 ) );
    const int index = row ? row->GetInt( "story", -1 ) : -1;
    if ( !m_Stories.IsValidIndex( index ) ) return;
    const Story &story = m_Stories[index];
    m_StoryTitle->SetText( story.title.Get() );
    m_Description->SetText( story.description.Get() );
    m_Location->SetText( story.location.Get() );
    m_Image->SetImage( story.image.Get() );
    KeyValues *profile = FindCharacter( story.survivor );
    if ( profile )
    {
        m_Character->SetText( profile->GetString( "name_token" ) );
        m_Portrait->SetImage( profile->GetString( "portraits/scoreboard", profile->GetString( "portraits/health", "maps/unknown" ) ) );
        m_Portrait->SetVisible( true );
    }
    const bool mapExists = g_pFullFileSystem->FileExists( CFmtStr( "maps/%s.bsp", story.map.Get() ), "GAME" );
    const bool modelExists = profile && *profile->GetString( "model" ) && g_pFullFileSystem->FileExists( profile->GetString( "model" ), "GAME" );
    m_Status->SetText( !profile ? "#L4D360UI_GFS_Menu_CharacterMissing" :
        !mapExists ? "#L4D360UI_GFS_Menu_MapMissing" :
        !modelExists ? "#L4D360UI_GFS_Menu_ContentMissing" : "#L4D360UI_GFS_Menu_Solo" );
    m_Start->SetEnabled( profile && mapExists && modelExists && g_pIMatchExtL4D && g_pIMatchExtL4D->GetGameModeInfo( "gfs" ) );
}
void GreenFluStoriesDialog::StartStory()
{
    if ( m_bStarting || !g_pMatchFramework || !g_pIMatchExtL4D || !g_pIMatchExtL4D->GetGameModeInfo( "gfs" ) ) return;
    if ( !m_List->GetSelectedItemsCount() ) return;
    KeyValues *row = m_List->GetItem( m_List->GetSelectedItem( 0 ) );
    const int index = row ? row->GetInt( "story", -1 ) : -1;
    KeyValues *difficulty = m_Difficulty->GetActiveItemUserData();
    if ( !m_Stories.IsValidIndex( index ) || !difficulty ) return;
    const Story &story = m_Stories[index];
    KeyValues *character = FindCharacter( story.survivor );
    if ( !character ) return;
    if ( !g_pFullFileSystem->FileExists( CFmtStr( "maps/%s.bsp", story.map.Get() ), "GAME" ) ||
         !g_pFullFileSystem->FileExists( character->GetString( "model" ), "GAME" ) )
    {
        m_Status->SetText( "#L4D360UI_GFS_Menu_ContentMissing" );
        return;
    }
    KeyValues *settings = new KeyValues( "settings" );
    KeyValues::AutoDelete cleanup( settings );
    settings->SetString( "system/network", "offline" );
    settings->SetString( "system/access", "private" );
    settings->SetString( "options/server", "listen" );
    settings->SetString( "game/mode", "gfs" );
    settings->SetString( "game/campaign", story.campaign.Get() );
    settings->SetString( "game/mission", story.map.Get() );
    settings->SetInt( "game/chapter", story.chapter );
    settings->SetString( "game/difficulty", difficulty->GetString( "value" ) );
    settings->SetString( "game/gfs/scenario", story.id.Get() );
    settings->SetInt( "game/gfs/survivor", story.survivor );
    settings->SetInt( "game/advanced/campaign_slots", 1 );
    settings->SetInt( "game/advanced/fill_bots", 0 );
    settings->SetInt( "members/numPlayers", 1 );
    g_pMatchFramework->CreateSession( settings );
    IMatchSession *session = g_pMatchFramework->GetMatchSession();
    if ( !session ) { m_Status->SetText( "#L4D360UI_GFS_Menu_StartFailed" ); return; }
    m_bStarting = true;
    m_Start->SetEnabled( false );
    session->Command( KeyValues::AutoDeleteInline( new KeyValues( "Start" ) ) );
}
void GreenFluStoriesDialog::OnCommand( const char *command )
{
    if ( !Q_stricmp( command, "StartStory" ) || !Q_stricmp( command, "Select" ) ) StartStory();
    else if ( !Q_stricmp( command, "Back" ) ) NavigateBack();
    else BaseClass::OnCommand( command );
}

void GreenFluStoriesDialog::OnKeyCodePressed( KeyCode code )
{
    const KeyCode key = GetBaseButtonCode( code );
    if ( ( key == KEY_ENTER || key == KEY_XBUTTON_A ) && m_List->HasFocus() )
    {
        m_Start->NavigateTo();
        return;
    }
    BaseClass::OnKeyCodePressed( code );
}
