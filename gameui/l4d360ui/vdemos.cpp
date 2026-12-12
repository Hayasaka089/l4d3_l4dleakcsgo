#include "vdemos.h"
#include "vfooterpanel.h"
#include "vhybridbutton.h"
#include "engineinterface.h"
#include "filesystem.h"
#include "fmtstr.h"
#include "demofile/demoformat.h"
#include "vgui/ILocalize.h"
#include "vgui_controls/Label.h"
#include "vgui_controls/ImagePanel.h"
#include "vgui/ISurface.h"
#include "vgui/IScheme.h"
#include "bitmap/tgaloader.h"
#include <time.h>
#include <float.h>
#include "tier0/memdbgon.h"

using namespace L4D360UI;
using namespace vgui;

namespace
{
bool SafeFilename( const char *name )
{
    if ( !name || !*name || strlen( name ) >= MAX_PATH - 16 || strstr( name, ".." ) )
        return false;
    for ( const unsigned char *p = reinterpret_cast<const unsigned char *>( name ); *p; ++p )
        if ( !( (*p >= 'a' && *p <= 'z') || (*p >= 'A' && *p <= 'Z') ||
                (*p >= '0' && *p <= '9') || *p == '_' || *p == '-' || *p == '.' ) )
            return false;
    return true;
}
bool CanPlay()
{
    return !engine->IsRecordingDemo() && !engine->IsPlayingDemo() &&
        ( !engine->IsConnected() || engine->IsLevelMainMenuBackground() );
}
const wchar_t *Token( const char *name )
{
    const wchar_t *text = g_pVGuiLocalize->Find( name );
    return text ? text : L"";
}
}

class L4D360UI::DemoPreviewPanel : public ImagePanel
{
    DECLARE_CLASS_SIMPLE( DemoPreviewPanel, ImagePanel );
public:
    DemoPreviewPanel( Demos *parent, const char *name, int slot )
        : BaseClass( parent, name ), m_Parent( parent ), m_Slot( slot ), m_Texture( -1 ), m_Width( 0 ), m_Height( 0 )
    {
        m_Filename[0] = 0;
        SetMouseInputEnabled( true );
        SetKeyBoardInputEnabled( false );
        SetShouldScaleImage( true );
        SetImage( "maps/any" );
    }
    ~DemoPreviewPanel() { Release(); }
    void SetDemo( const char *filename )
    {
        if ( !Q_strcmp( m_Filename, filename ) ) return;
        Q_strncpy( m_Filename, filename, sizeof( m_Filename ) );
        Release();
        char relative[MAX_PATH], absolute[MAX_PATH];
        Q_snprintf( relative, sizeof( relative ), "demos/%s.tga", filename );
        if ( !g_pFullFileSystem->RelativePathToFullPath( relative, "MOD", absolute, sizeof( absolute ) ) ) return;
        int w, h;
        ImageFormat format;
        float gamma;
        if ( !TGALoader::GetInfo( absolute, &w, &h, &format, &gamma ) ||
             w <= 0 || h <= 0 || w > 1024 || h > 1024 ) return;
        CUtlMemory<unsigned char> pixels;
        if ( !TGALoader::LoadRGBA8888( absolute, pixels, w, h ) || w <= 0 || h <= 0 || w > 1024 || h > 1024 ) return;
        m_Texture = surface()->CreateNewTextureID( true );
        surface()->DrawSetTextureRGBA( m_Texture, pixels.Base(), w, h );
        m_Width = w;
        m_Height = h;
        Repaint();
    }
    void OnMousePressed( MouseCode code ) OVERRIDE
    {
        if ( code == MOUSE_LEFT ) m_Parent->OnCommand( CFmtStr( "SelectDemo%d", m_Slot ) );
    }
    void PaintBackground() OVERRIDE
    {
        if ( m_Texture < 0 || m_Width <= 0 || m_Height <= 0 ) { BaseClass::PaintBackground(); return; }
        const float scale = MIN( float( GetWide() ) / m_Width, float( GetTall() ) / m_Height );
        const int w = int( m_Width * scale ), h = int( m_Height * scale );
        const int x = ( GetWide() - w ) / 2, y = ( GetTall() - h ) / 2;
        surface()->DrawSetColor( 255, 255, 255, 255 );
        surface()->DrawSetTexture( m_Texture );
        surface()->DrawTexturedRect( x, y, x + w, y + h );
    }
private:
    void Release()
    {
        if ( m_Texture >= 0 ) surface()->DestroyTextureID( m_Texture );
        m_Texture = -1;
        m_Width = m_Height = 0;
    }
    Demos *m_Parent;
    int m_Slot, m_Texture, m_Width, m_Height;
    char m_Filename[MAX_PATH];
};

Demos::Demos( Panel *parent, const char *name )
    : BaseClass( parent, name ), m_Page( 0 ), m_Selected( -1 )
{
    SetDeleteSelfOnClose( true );
    SetProportional( true );
    SetUpperGarnishEnabled( true );
    SetLowerGarnishEnabled( true );
    for ( int i = 0; i < PAGE_SIZE; ++i )
        m_Previews[i] = new DemoPreviewPanel( this, CFmtStr( "DemoPreview%d", i ), i );
}

void Demos::ApplySchemeSettings( IScheme *scheme )
{
    BaseClass::ApplySchemeSettings( scheme );
    SetPaintBackgroundEnabled( true );
    SetupAsDialogStyle();
    SetPos( 0, 0 );
    Refresh();
}

void Demos::OnOpen()
{
    BaseClass::OnOpen();
    Discover();
    if ( Panel *first = FindChildByName( m_Entries.Count() ? "DemoCard0" : "BtnRefresh" ) )
        first->NavigateTo();
    if ( CL4DFooterPanel *footer = CL4DBasePanel::GetSingleton().GetFooterPanel() )
    {
        footer->SetButtons( FB_ABUTTON | FB_BBUTTON, FF_AB_ONLY, false );
        footer->SetButtonText( FB_ABUTTON, "#L4D360UI_Select" );
        footer->SetButtonText( FB_BBUTTON, "#L4D360UI_Back" );
        footer->SetShowCloud( false );
    }
}

int Demos::CompareNewest( const Entry *a, const Entry *b )
{
    if ( a->modified != b->modified )
        return a->modified > b->modified ? -1 : 1;
    return Q_stricmp( a->filename, b->filename );
}

void Demos::Discover()
{
    m_Entries.RemoveAll();
    m_Page = 0;
    m_Selected = -1;
    FileFindHandle_t find = FILESYSTEM_INVALID_FIND_HANDLE;
    const char *name = g_pFullFileSystem->FindFirstEx( "demos/*.dem", "MOD", &find );
    for ( ; name; name = g_pFullFileSystem->FindNext( find ) )
    {
        if ( g_pFullFileSystem->FindIsDirectory( find ) || !SafeFilename( name ) )
            continue;
        Entry entry = {};
        Q_StripExtension( name, entry.filename, sizeof( entry.filename ) );
        if ( !SafeFilename( entry.filename ) )
            continue;
        char path[MAX_PATH];
        Q_snprintf( path, sizeof( path ), "demos/%s", name );
        // A zero-byte recording cannot be played and is not a demo card.
        if ( g_pFullFileSystem->Size( path, "MOD" ) < sizeof( demoheader_t ) ) continue;
        entry.modified = g_pFullFileSystem->GetFileTime( path, "MOD" );
        time_t stamp = entry.modified;
        struct tm localTime;
        if ( localtime_s( &localTime, &stamp ) == 0 )
            strftime( entry.date, sizeof( entry.date ), "%Y-%m-%d %H:%M", &localTime );
        FileHandle_t file = g_pFullFileSystem->Open( path, "rb", "MOD" );
        if ( file != FILESYSTEM_INVALID_HANDLE )
        {
            demoheader_t header = {};
            if ( g_pFullFileSystem->Read( &header, sizeof( header ), file ) == sizeof( header ) &&
                !memcmp( header.demofilestamp, DEMO_HEADER_ID, sizeof( header.demofilestamp ) ) )
            {
                header.mapname[MAX_OSPATH - 1] = 0;
                header.clientname[MAX_OSPATH - 1] = 0;
                Q_strncpy( entry.map, header.mapname, sizeof( entry.map ) );
                Q_strncpy( entry.player, header.clientname, sizeof( entry.player ) );
                entry.playable = header.demoprotocol == DEMO_PROTOCOL &&
                    _finite( header.playback_time ) && header.playback_time > 0 &&
                    header.playback_time < 604800;
                entry.duration = entry.playable ? header.playback_time : 0;
            }
            g_pFullFileSystem->Close( file );
        }
        m_Entries.AddToTail( entry );
    }
    if ( find != FILESYSTEM_INVALID_FIND_HANDLE )
        g_pFullFileSystem->FindClose( find );
    m_Entries.Sort( CompareNewest );
    Refresh();
}

void Demos::Refresh()
{
    for ( int slot = 0; slot < PAGE_SIZE; ++slot )
    {
        L4D360HybridButton *button = dynamic_cast<L4D360HybridButton *>(
            FindChildByName( CFmtStr( "DemoCard%d", slot ) ) );
        if ( !button )
            continue;
        int index = m_Page * PAGE_SIZE + slot;
        bool valid = m_Entries.IsValidIndex( index );
        button->SetVisible( valid );
        if ( Panel *frame = FindChildByName( CFmtStr( "DemoFrame%d", slot ) ) )
        {
            frame->SetVisible( valid );
            frame->SetMouseInputEnabled( false );
            frame->SetKeyBoardInputEnabled( false );
            if ( IScheme *cardScheme = scheme()->GetIScheme( GetScheme() ) )
                frame->SetBorder( cardScheme->GetBorder( index == m_Selected ? "DarkRedBorder" : "ButtonBorder" ) );
        }
        m_Previews[slot]->SetVisible( valid );
        button->SetEnabled( valid );
        if ( valid )
        {
            const Entry &e = m_Entries[index];
            m_Previews[slot]->SetDemo( e.filename );
            int seconds = static_cast<int>( e.duration );
            button->SetText( CFmtStr( "%s%s  %d:%02d",
                index == m_Selected ? "> " : "", e.map[0] ? e.map : "Demo",
                seconds / 60, seconds % 60 ) );
            button->SetHelpText( e.filename );
        }
    }
    if ( Panel *p = FindChildByName( "BtnPrevious" ) )
        p->SetEnabled( m_Page > 0 );
    if ( Panel *p = FindChildByName( "BtnNext" ) )
        p->SetEnabled( (m_Page + 1) * PAGE_SIZE < m_Entries.Count() );
    if ( Panel *p = FindChildByName( "LblEmpty" ) )
        p->SetVisible( m_Entries.Count() == 0 );
    const Entry *e = m_Entries.IsValidIndex( m_Selected ) ? &m_Entries[m_Selected] : NULL;
    if ( Panel *p = FindChildByName( "BtnPlay" ) )
        p->SetEnabled( e && e->playable && CanPlay() );
    if ( Label *page = dynamic_cast<Label *>( FindChildByName( "LblPage" ) ) )
    {
        wchar_t a[16], b[16], text[128];
        V_snwprintf( a, ARRAYSIZE( a ), L"%d", m_Page + 1 );
        V_snwprintf( b, ARRAYSIZE( b ), L"%d", MAX( 1, (m_Entries.Count() + PAGE_SIZE - 1) / PAGE_SIZE ) );
        g_pVGuiLocalize->ConstructString( text, sizeof( text ), Token( "L4D360UI_Demos_Page" ), 2, a, b );
        page->SetText( text );
    }
    if ( Label *details = dynamic_cast<Label *>( FindChildByName( "LblDetails" ) ) )
    {
        if ( !e )
            details->SetText( m_Entries.Count() ? "#L4D360UI_Demos_Select" : "" );
        else
        {
            wchar_t date[80], duration[32], player[MAX_PATH], text[1024];
            g_pVGuiLocalize->ConvertANSIToUnicode( e->date, date, sizeof( date ) );
            g_pVGuiLocalize->ConvertANSIToUnicode( e->player, player, sizeof( player ) );
            int seconds = static_cast<int>( e->duration );
            V_snwprintf( duration, ARRAYSIZE( duration ), L"%d:%02d", seconds / 60, seconds % 60 );
            const wchar_t *status = Token( !e->playable ? "L4D360UI_Demos_Incomplete" :
                !CanPlay() ? "L4D360UI_Demos_LeaveGame" : "L4D360UI_Demos_Ready" );
            g_pVGuiLocalize->ConstructString( text, sizeof( text ), Token( "L4D360UI_Demos_Details" ),
                4, date, duration, player, status );
            details->SetText( text );
        }
    }
}

void Demos::OnCommand( const char *command )
{
    if ( !Q_stricmp( command, "RefreshDemos" ) )
        Discover();
    else if ( !Q_stricmp( command, "PreviousPage" ) && m_Page > 0 )
    {
        --m_Page;
        m_Selected = -1;
        Refresh();
    }
    else if ( !Q_stricmp( command, "NextPage" ) && (m_Page + 1) * PAGE_SIZE < m_Entries.Count() )
    {
        ++m_Page;
        m_Selected = -1;
        Refresh();
    }
    else if ( const char *slot = StringAfterPrefix( command, "SelectDemo" ) )
    {
        if ( slot[0] >= '0' && slot[0] < '0' + PAGE_SIZE && slot[1] == 0 )
        {
            int index = m_Page * PAGE_SIZE + slot[0] - '0';
            if ( m_Entries.IsValidIndex( index ) )
            {
                m_Selected = index;
                Refresh();
            }
        }
    }
    else if ( !Q_stricmp( command, "PlayDemo" ) )
    {
        if ( !CanPlay() || !m_Entries.IsValidIndex( m_Selected ) ||
            !m_Entries[m_Selected].playable || !SafeFilename( m_Entries[m_Selected].filename ) )
            return;
        char path[MAX_PATH];
        Q_snprintf( path, sizeof( path ), "demos/%s.dem", m_Entries[m_Selected].filename );
        if ( !g_pFullFileSystem->FileExists( path, "MOD" ) )
        {
            Discover();
            return;
        }
        engine->ClientCmd_Unrestricted( CFmtStr( "playdemo \"%s\"", path ) );
        CL4DBasePanel::GetSingleton().CloseAllWindows();
        GameUI().HideGameUI();
    }
    else if ( !Q_stricmp( command, "Back" ) )
        NavigateBack();
    else
        BaseClass::OnCommand( command );
}

void Demos::PaintBackground()
{
    DrawDialogBackground( "#L4D360UI_Demos_Title", NULL,
        "#L4D360UI_Demos_Description", NULL, NULL, true );
}

CON_COMMAND( open_demolibrary, "Open the local demo library." )
{
    CL4DBasePanel *base = CL4DBasePanel::GetSingletonPtr();
    if ( !base || !engine || engine->IsDrawingLoadingImage() )
        return;
    GameUI().ActivateGameUI();
    CL4DFrame *caller = base->GetWindow( base->GetActiveWindowType() );
    if ( !caller )
        caller = base->GetWindow( CanPlay() ? WT_MAINMENU : WT_INGAMEMAINMENU );
    if ( caller && caller->GetWindowType() != WT_DEMOS )
        base->OpenWindow( WT_DEMOS, caller, true );
}
