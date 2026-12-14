// Native Engine Tool shell. Layout editing is implemented by client.dll.
#include "tier0/platform.h"
#include "tier3/tier3.h"
#include "tier1/KeyValues.h"
#include "tier1/fmtstr.h"
#include "filesystem.h"
#include "toolframework/itooldictionary.h"
#include "toolframework/itoolsystem.h"
#include "toolframework/ienginetool.h"
#include "toolframework/igameuieditor.h"
#include "ienginevgui.h"
#include "vgui/IVGui.h"
#include "vgui/IPanel.h"
#include "vgui/ISurface.h"
#include "vgui/IInput.h"
#include "vgui/IScheme.h"
#include "vgui_controls/Controls.h"
#include "vgui_controls/EditablePanel.h"
#include "vgui_controls/ToolWindow.h"
#include "vgui_controls/MenuButton.h"
#include "vgui_controls/Label.h"
#include "toolutils/toolwindowfactory.h"
#include "tier0/memdbgon.h"

using namespace vgui;
static IEngineTool *s_engine = NULL;
static IEngineVGui *s_engineVGui = NULL;

// Inspect panel bounds across DLL boundaries without casting foreign controls.
class CLayoutMonitor : public Panel
{
public:
    CLayoutMonitor( Panel *parent, Label *tree, Label *details )
        : Panel( parent, "LayoutMonitor" ), m_tree( tree ), m_details( details ) {}
    void OnThink() OVERRIDE
    {
        Panel::OnThink();
        SetBounds( 0, 0, GetParent()->GetWide(), GetParent()->GetTall() );
        m_tree->SetBounds( 6, 4, MAX( 1, m_tree->GetParent()->GetWide()-12 ), m_tree->GetParent()->GetTall() );
        m_details->SetBounds( 8, 4, MAX( 1, m_details->GetParent()->GetWide()-16 ), 160 );
        Repaint();
    }
    void Paint() OVERRIDE
    {
        int w, h;
        surface()->GetScreenSize( w, h );
        if ( w <= 0 || h <= 0 ) return;
        surface()->DrawSetColor( 27, 32, 39, 255 );
        surface()->DrawFilledRect( 0, 0, GetWide(), GetTall() );
        scale = MIN( float(GetWide()) / w, float(GetTall()) / h );
        input()->GetCursorPos( mx, my );
        ScreenToLocal( mx, my );
        count = 0;
        names[0] = 0;
        V_strncpy( info, "Hover a panel to inspect its bounds", sizeof(info) );
        Visit( s_engineVGui->GetPanel( PANEL_GAMEUIDLL ), 0 );
        if ( count <= 1 ) Visit( s_engineVGui->GetPanel( PANEL_CLIENTDLL ), 0 );
        if ( V_strcmp( previous, names ) )
        {
            V_strncpy( previous, names, sizeof(previous) );
            m_tree->SetText( names );
        }
        if ( V_strcmp( lastInfo, info ) )
        {
            V_strncpy( lastInfo, info, sizeof(lastInfo) );
            m_details->SetText( info );
        }
    }
private:
    void Visit( VPANEL p, int depth )
    {
        if ( !p || depth > 24 || count >= 512 || ( depth && !ipanel()->IsVisible(p) ) ) return;
        int x,y,w,h;
        ipanel()->GetAbsPos(p,x,y);
        ipanel()->GetSize(p,w,h);
        const char *name = ipanel()->GetName(p);
        if ( !name || !*name ) name = "(panel)";
        if ( ++count <= 38 )
        {
            char row[128];
            V_snprintf( row, sizeof(row), "%*s%s\n", depth*2, "", name );
            V_strncat( names, row, sizeof(names) );
        }
        int l=int(x*scale), t=int(y*scale), r=int((x+w)*scale), b=int((y+h)*scale);
        bool hit = mx>=l && mx<r && my>=t && my<b;
        if ( hit ) V_snprintf( info, sizeof(info), "%s\nX %d    Y %d\n%d x %d px", name,x,y,w,h );
        surface()->DrawSetColor( hit ? Color(255,166,62,255) : Color(113,152,178,150) );
        surface()->DrawOutlinedRect(l,t,r,b);
        for ( int i=0; i<ipanel()->GetChildCount(p) && count<512; ++i )
            Visit( ipanel()->GetChild(p,i), depth+1 );
    }
    Label *m_tree, *m_details;
    int mx,my,count;
    float scale;
    char names[4096], previous[4096] = {}, info[256], lastInfo[256] = {};
};

class CEditorWorkspace : public EditablePanel
{
    DECLARE_CLASS_SIMPLE( CEditorWorkspace, EditablePanel );
public:
    CEditorWorkspace() : BaseClass( NULL, "GameUIEditorWorkspace" ), m_bridge( NULL )
    {
        SetParent( s_engineVGui->GetPanel( PANEL_GAMEDLL ) );
        const char *schemeFile = "resource/gameuieditor_scheme.res";
        HScheme toolScheme = vgui::scheme()->LoadSchemeFromFile( schemeFile, "GameUIEditorTool" );
        if ( toolScheme ) SetScheme( toolScheme );
        SetVisible( false );
        m_file = new MenuButton( this, "File", "&File" );
        Menu *fileMenu = new Menu( m_file, "FileMenu" );
        fileMenu->AddMenuItem( "save", "Save layouts", "save", this );
        m_file->SetMenu( fileMenu );
        m_view = new MenuButton( this, "View", "&View" );
        Menu *viewMenu = new Menu( m_view, "ViewMenu" );
        viewMenu->AddMenuItem( "layout", "Default layout", "layout", this );
        viewMenu->AddMenuItem( "refresh", "Inspect active GameUI screen", "refresh", this );
        m_view->SetMenu( viewMenu );
        m_tools = new MenuButton( this, "Tools", "&Tools" );
        m_toolsMenu = new Menu( m_tools, "ToolsMenu" );
        m_tools->SetMenu( m_toolsMenu );
        m_title = new Label( this, "Title", "GameUI Editor" );
        m_toolbar = new EditablePanel( this, "EditorToolbar" );
        m_hierarchy = new EditablePanel( this, "Hierarchy" );
        m_inspector = new EditablePanel( this, "Inspector" );
        m_preview = new EditablePanel( this, "GameUIPreview" );
        m_windows[0] = m_factory.InstanceToolWindow( this, false, m_hierarchy, "Hierarchy", false );
        m_windows[1] = m_factory.InstanceToolWindow( this, false, m_inspector, "Inspector", false );
        m_windows[2] = m_factory.InstanceToolWindow( this, false, m_preview, "Live GameUI", false );
        m_toolCount = -1;
        m_lastSize[0] = m_lastSize[1] = 0;
        DefaultLayout();
        InvalidateLayout( true, true );
    }
    void SetBridge( IGameUIEditor *bridge ) { m_bridge = bridge; SetMonitor( !bridge ); }
    void SetMonitor( bool show )
    {
        if ( show && !m_monitor )
        {
            m_tree = new Label( m_hierarchy, "PanelTree", "" );
            m_tree->SetContentAlignment( Label::a_northwest );
            m_details = new Label( m_inspector, "PanelBounds", "" );
            m_monitor = new CLayoutMonitor( m_preview, m_tree, m_details );
            m_monitor->SetBounds( 0,0,100,100 );
        }
        if ( !m_monitor || ( m_monitor->IsVisible() == show && m_showing == show ) ) return;
        m_showing = show;
        m_toolbar->SetVisible( !show );
        DefaultLayout();
        m_tree->SetVisible( show );
        m_details->SetVisible( show );
        m_monitor->SetVisible( show );
        m_title->SetText( show ? "Layout (read only)    F10: GameUI    F11: Hide" : "GameUI Editor" );
        m_file->SetEnabled( !show );
    }
    bool m_showing = false;
    CLayoutMonitor *m_monitor = NULL;
    Label *m_tree = NULL, *m_details = NULL;
    VPANEL Hierarchy() { return m_hierarchy->GetVPanel(); }
    VPANEL Inspector() { return m_inspector->GetVPanel(); }
    VPANEL Preview() { return m_preview->GetVPanel(); }
    VPANEL Toolbar() { return m_toolbar->GetVPanel(); }
    void DefaultLayout()
    {
        int wide, tall;
        vgui::surface()->GetScreenSize( wide, tall );
        SetBounds( 0, 0, wide, tall );
        m_lastSize[0] = wide; m_lastSize[1] = tall;
        const int left = MIN( wide / 4, MAX( 190, wide / 5 ) );
        const int right = MIN( wide / 3, MAX( 280, wide / 4 ) );
        const int top = m_showing ? 32 : 100, height = MAX( 100, tall - top );
        for ( int i = 0; i < 3; ++i )
        {
            ToolWindow *window = static_cast<ToolWindow *>( m_windows[i].Get() );
            if ( !window )
            {
                Panel *page = i == 0 ? m_hierarchy : i == 1 ? m_inspector : m_preview;
                m_windows[i] = m_factory.InstanceToolWindow( this, false, page, page->GetName(), false );
                window = static_cast<ToolWindow *>( m_windows[i].Get() );
            }
            window->SetVisible( true );
            window->SetDeleteSelfOnClose( false );
        }
        m_windows[0]->SetBounds( 0, top, left, height );
        m_windows[1]->SetBounds( wide - right, top, right, height );
        m_windows[2]->SetBounds( left, top, MAX( 100, wide - left - right ), height );
        InvalidateLayout();
    }
    void PerformLayout() OVERRIDE
    {
        BaseClass::PerformLayout();
        m_file->SetBounds( 4, 2, 60, 25 );
        m_view->SetBounds( 67, 2, 60, 25 );
        m_tools->SetBounds( 130, 2, 70, 25 );
        m_title->SetBounds( 220, 2, MAX( 120, GetWide() - 220 ), 25 );
        m_toolbar->SetBounds( 0, 29, GetWide(), 68 );
        m_title->SetFgColor( Color( 255, 181, 86, 255 ) );
        SetPaintBackgroundEnabled( true );
        SetBgColor( Color( 31, 36, 43, 255 ) );
    }
    void OnThink() OVERRIDE
    {
        BaseClass::OnThink();
        int wide, tall;
        vgui::surface()->GetScreenSize( wide, tall );
        if ( wide != m_lastSize[0] || tall != m_lastSize[1] ) DefaultLayout();
        if ( m_toolCount != s_engine->GetToolCount() )
        {
            m_toolCount = s_engine->GetToolCount();
            m_toolsMenu->DeleteAllItems();
            for ( int i = 0; i < m_toolCount; ++i )
                m_toolsMenu->AddMenuItem( CFmtStr( "tool_%d", i ), s_engine->GetToolName( i ),
                                         CFmtStr( "tool_%d", i ), this );
            m_toolsMenu->AddSeparator();
            m_toolsMenu->AddMenuItem( "load", "Load tool...", "load_tool", this );
        }
    }
    void OnCommand( const char *command ) OVERRIDE
    {
        if ( !V_strncmp( command, "tool_", 5 ) ) s_engine->SwitchToTool( atoi( command + 5 ) );
        else if ( !V_stricmp( command, "load_tool" ) ) s_engine->Command( "toolload" );
        else if ( !V_stricmp( command, "layout" ) ) DefaultLayout();
        else if ( m_bridge ) m_bridge->Command( command );
    }
private:
    IGameUIEditor *m_bridge;
    MenuButton *m_file, *m_view, *m_tools;
    Menu *m_toolsMenu;
    Label *m_title;
    EditablePanel *m_toolbar, *m_hierarchy, *m_inspector, *m_preview;
    CToolWindowFactory<ToolWindow> m_factory;
    PHandle m_windows[3];
    int m_toolCount, m_lastSize[2];
};

class CGameUIEngineTool : public IToolSystem
{
public:
    CGameUIEngineTool() : m_bridge( NULL ), m_workspace( NULL ), m_active( false ),
        m_attached( false ), m_gameInput( false ), m_visible( true ) {}
    const char *GetToolName() OVERRIDE { return "GameUI Editor"; }
    bool Init() OVERRIDE { m_workspace = new CEditorWorkspace; m_workspace->SetBridge( m_bridge ); return true; }
    void Shutdown() OVERRIDE
    {
        OnToolDeactivate();
        if ( m_bridge && m_attached ) m_bridge->Detach();
        m_attached = false;
        delete m_workspace; m_workspace = NULL;
    }
    bool ServerInit( CreateInterfaceFn factory ) OVERRIDE { return true; }
    bool ClientInit( CreateInterfaceFn factory ) OVERRIDE
    {
        m_bridge = factory ? static_cast<IGameUIEditor *>( factory( GAMEUI_EDITOR_INTERFACE_VERSION, NULL ) ) : NULL;
        if ( m_workspace ) m_workspace->SetBridge( m_bridge );
        return true;
    }
    void ServerShutdown() OVERRIDE {}
    void ClientShutdown() OVERRIDE
    {
        if ( m_bridge && m_attached ) m_bridge->Detach();
        m_attached = false; m_bridge = NULL;
        if ( m_workspace ) m_workspace->SetBridge( NULL );
    }
    bool CanQuit( const char *message ) OVERRIDE
    {
        if ( m_bridge && m_bridge->HasUnsavedChanges() )
        {
            Warning( "GameUI Editor: save layouts before closing or unloading the tool." );
            return false;
        }
        return true;
    }
    void Think( bool finalTick ) OVERRIDE
    {
        if ( !m_active || !m_workspace || !m_bridge ) return;
        if ( !m_attached )
            m_attached = m_bridge->Attach( m_workspace->Hierarchy(), m_workspace->Inspector(),
                                          m_workspace->Preview(), m_workspace->Toolbar() );
        m_workspace->SetMonitor( !m_attached );
        if ( m_attached ) { m_bridge->SetActive( m_visible && !m_gameInput ); m_bridge->Tick(); }
    }
    void OnToolActivate() OVERRIDE
    {
        m_active = true;
        m_gameInput = false;
        m_visible = true;
        // Console activation can happen after the main menu hid the game-DLL root.
        vgui::ipanel()->SetVisible( s_engineVGui->GetPanel( PANEL_GAMEDLL ), true );
        if ( m_workspace )
        {
            m_workspace->SetVisible( m_visible );
            m_workspace->SetMouseInputEnabled( true );
            m_workspace->SetKeyBoardInputEnabled( true );
            m_workspace->InvalidateLayout( true, true );
            m_workspace->MoveToFront();
        }
        if ( m_bridge && m_attached ) m_bridge->SetActive( m_visible && !m_gameInput );
        ApplyInput();
    }
    void OnToolDeactivate() OVERRIDE
    {
        if ( !m_active ) return;
        m_active = false;
        if ( m_bridge && m_attached ) m_bridge->SetActive( false );
        if ( m_workspace ) m_workspace->SetVisible( false );
        vgui::ipanel()->SetVisible( s_engineVGui->GetPanel( PANEL_GAMEUIDLL ), true );
        vgui::input()->ReleaseModalSubTree();
    }
    bool TrapKey( ButtonCode_t key, bool down ) OVERRIDE
    {
        if ( !m_active || !down ) return false;
        if ( key == ::KEY_F10 )
        {
            m_gameInput = !m_gameInput;
            m_visible = true;
            if ( m_gameInput ) s_engineVGui->ActivateGameUI();
            m_workspace->SetVisible( !m_gameInput );
            ApplyInput();
            return true;
        }
        if ( key == ::KEY_F11 )
        {
            m_gameInput = false;
            m_visible = !m_visible;
            if ( m_bridge && m_attached ) m_bridge->SetActive( m_visible && !m_gameInput );
            m_workspace->SetVisible( m_visible );
            ApplyInput();
            return true;
        }
        return false;
    }
    void PostToolMessage( HTOOLHANDLE entity, KeyValues *message ) OVERRIDE {}
    void ServerLevelInitPreEntity() OVERRIDE {}
    void ServerLevelInitPostEntity() OVERRIDE {}
    void ServerLevelShutdownPreEntity() OVERRIDE {}
    void ServerLevelShutdownPostEntity() OVERRIDE {}
    void ServerFrameUpdatePreEntityThink() OVERRIDE {}
    void ServerFrameUpdatePostEntityThink() OVERRIDE {}
    void ServerPreClientUpdate() OVERRIDE {}
    void ServerPreSetupVisibility() OVERRIDE {}
    const char *GetEntityData( const char *data ) OVERRIDE { return data; }
    void *QueryInterface( const char *name ) OVERRIDE { return NULL; }
    void ClientLevelInitPreEntity() OVERRIDE {}
    void ClientLevelInitPostEntity() OVERRIDE {}
    void ClientLevelShutdownPreEntity() OVERRIDE {}
    void ClientLevelShutdownPostEntity() OVERRIDE {}
    void ClientPreRender() OVERRIDE {}
    void ClientPostRender() OVERRIDE {}
    void AdjustEngineViewport( int &x, int &y, int &wide, int &tall ) OVERRIDE {}
    bool SetupEngineView( Vector &origin, QAngle &angles, float &fov ) OVERRIDE { return false; }
    bool SetupAudioState( AudioState_t &state ) OVERRIDE { return false; }
    bool ShouldGameRenderView() OVERRIDE { return true; }
    bool IsThirdPersonCamera() OVERRIDE { return false; }
    bool ShouldGamePlaySounds() OVERRIDE { return true; }
    bool IsToolRecording() OVERRIDE { return false; }
    IMaterialProxy *LookupProxy( const char *name ) OVERRIDE { return NULL; }
    bool GetSoundSpatialization( int user, int guid, SpatializationInfo_t &info ) OVERRIDE { return false; }
    void RenderFrameBegin() OVERRIDE {}
    void RenderFrameEnd() OVERRIDE {}
    void HostRunFrameBegin() OVERRIDE {}
    void HostRunFrameEnd() OVERRIDE {}
    void VGui_PreRender( int mode ) OVERRIDE {}
    void VGui_PostRender( int mode ) OVERRIDE {}
    void VGui_PreSimulate() OVERRIDE
    {
        if ( !m_active ) return;
        const bool wantsGameUI = m_gameInput || !m_visible || s_engine->IsConsoleVisible();
        vgui::ipanel()->SetVisible( s_engineVGui->GetPanel( PANEL_GAMEUIDLL ), wantsGameUI );
        if ( m_visible )
            vgui::ipanel()->SetVisible( s_engineVGui->GetPanel( PANEL_GAMEDLL ), true );
    }
    void VGui_PostSimulate() OVERRIDE {}
    VPANEL GetClientWorkspaceArea() OVERRIDE { return m_workspace ? m_workspace->GetVPanel() : 0; }
private:
    void ApplyInput()
    {
        if ( !m_workspace ) return;
        if ( !m_visible || m_gameInput ) { vgui::input()->ReleaseModalSubTree(); return; }
        vgui::input()->SetModalSubTree( s_engineVGui->GetPanel( PANEL_GAMEDLL ), m_workspace->GetVPanel(), m_gameInput );
        vgui::input()->SetModalSubTreeReceiveMessages( !m_gameInput );
    }
    IGameUIEditor *m_bridge;
    CEditorWorkspace *m_workspace;
    bool m_active, m_attached, m_gameInput, m_visible;
};

class CGameUIEditorDictionary : public CTier3AppSystem<IToolDictionary>
{
    typedef CTier3AppSystem<IToolDictionary> BaseClass;
public:
    CGameUIEditorDictionary() : m_tool( NULL ) {}
    bool Connect( CreateInterfaceFn factory ) OVERRIDE
    {
        if ( !BaseClass::Connect( factory ) ) return false;
        s_engine = static_cast<IEngineTool *>( factory( VENGINETOOL_INTERFACE_VERSION, NULL ) );
        s_engineVGui = static_cast<IEngineVGui *>( factory( VENGINE_VGUI_VERSION, NULL ) );
        return s_engine && s_engineVGui && vgui::VGui_InitInterfacesList( "GameUIEditor", &factory, 1 );
    }
    void Disconnect() OVERRIDE
    {
        s_engine = NULL; s_engineVGui = NULL;
        BaseClass::Disconnect();
    }
    void *QueryInterface( const char *name ) OVERRIDE
    {
        return !V_strcmp( name, VTOOLDICTIONARY_INTERFACE_VERSION ) ? static_cast<IToolDictionary *>( this ) : NULL;
    }
    void CreateTools() OVERRIDE { if ( !m_tool ) m_tool = new CGameUIEngineTool; }
    int GetToolCount() const OVERRIDE { return m_tool ? 1 : 0; }
    IToolSystem *GetTool( int index ) OVERRIDE { return index == 0 ? m_tool : NULL; }
    void Shutdown() OVERRIDE
    {
        delete m_tool; m_tool = NULL;
        // Flush deferred VGUI deletions before the engine unloads this DLL.
        vgui::ivgui()->RunFrame();
        BaseClass::Shutdown();
    }
private:
    CGameUIEngineTool *m_tool;
};
static CGameUIEditorDictionary s_dictionary;
EXPOSE_SINGLE_INTERFACE_GLOBALVAR( CGameUIEditorDictionary, IToolDictionary,
                                  VTOOLDICTIONARY_INTERFACE_VERSION, s_dictionary );
bool UTIL_IsDedicatedServer() { return false; }