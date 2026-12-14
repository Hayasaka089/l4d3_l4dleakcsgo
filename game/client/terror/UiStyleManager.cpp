#ifdef CLIENT_DLL
#include "cbase.h"
#include "UiStyleManager.h"

#include "tier1/convar.h"
#include "tier1/strtools.h"
#include "tier1/utlstring.h"
#include "tier1/utlvector.h"
#include "materialsystem/imaterialsystem.h"
#include "vgui_controls/Controls.h"
#include "vgui_controls/TerrorStyleResource.h"

// Keep serialized ConVar values stable for existing configs:
// 0=L4D3, 1=L4D1, 2=L4D2, 3=Arcade, 4=Legacy/default fallback.
static void OnUiStyleChanged( IConVar *, const char *, float )
{
	CUiStyleManager::Get().OnStyleChanged();
}

ConVar ui_style_l4d( "ui_style_l4d", "0", FCVAR_ARCHIVE,
                     "HUD style: 0=L4D3 (default), 1=L4D1, 2=L4D2, 3=Arcade. Legacy value 4 uses the default.",
                     true, 0, true, 4, OnUiStyleChanged );

CON_COMMAND( hud_style, "Select HUD: l4d3, l4d1, l4d2, arcade. Without arguments lists available styles." )
{
	CUiStyleManager &manager = CUiStyleManager::Get();
	if ( args.ArgC() == 2 )
	{
		const int raw = CUiStyleManager::ParseStyleName( args[1] );
		if ( raw >= 0 )
		{
			ui_style_l4d.SetValue( raw );
			Msg( "HUD: %s%s\n", CUiStyleManager::GetStyleDisplayName( raw ),
			     manager.HasStyleResources( raw ) ? "" : " (incomplete resources; base fallback)" );
			return;
		}
	}
	Msg( "Current HUD: %s\nUsage: hud_style <l4d3|l4d1|l4d2|arcade>\n",
	     CUiStyleManager::GetStyleDisplayName( manager.GetRawStyleValue() ) );
	for ( int raw = 0; raw < 4; ++raw )
		Msg( "  %d: %s%s\n", raw, CUiStyleManager::GetStyleDisplayName( raw ),
		     manager.HasStyleResources( raw ) ? "" : " (incomplete resources)" );
}

CUiStyleManager::CUiStyleManager()
{
	m_classicHudMaterialPath[0] = '\0';
	m_bReloadPending = false;
	m_bHudFontsRegistered = false;
}

CUiStyleManager &CUiStyleManager::Get()
{
	static CUiStyleManager manager;
	return manager;
}

CUiStyleManager::UIStyle_t CUiStyleManager::GetStyle() const
{
	return DecodeStyleValue( GetRawStyleValue() );
}

int CUiStyleManager::GetRawStyleValue() const
{
	return ui_style_l4d.GetInt();
}

bool CUiStyleManager::IsLegacyStyle() const
{
	return GetRawStyleValue() == 4;
}

bool CUiStyleManager::IsStyle( UIStyle_t style ) const
{
	return GetStyle() == style;
}

const char *CUiStyleManager::GetStyleRootName() const
{
	return GetStyleRootNameForValue( GetRawStyleValue() );
}

const char *CUiStyleManager::GetSchemeName() const
{
	switch ( GetStyle() )
	{
	case UI_L4D1: return "TerrorClassicHudScheme";
	case UI_L4D2: return "TerrorL4D2HudScheme";
	case UI_ARCADE: return "TerrorArcadeHudScheme";
	default: return "HudScheme";
	}
}

bool CUiStyleManager::IsClassicHudMaterialsActive() const
{
	return IsStyle( UI_L4D1 ) && m_classicHudMaterialPath[0] != '\0';
}

bool CUiStyleManager::HasStyleResources( int rawValue ) const
{
	const char *root = GetStyleRootNameForValue( rawValue );
	if ( !root )
		return true; // Native style has no overlay.
	if ( !g_pFullFileSystem )
		return false;
	char path[MAX_PATH];
	V_snprintf( path, sizeof( path ), "resource/hudstyles/%s/scripts/HudLayout.res", root );
	if ( !g_pFullFileSystem->FileExists( path, "GAME" ) )
		return false;
	V_snprintf( path, sizeof( path ), "resource/hudstyles/%s/resource/ClientScheme.res", root );
	return g_pFullFileSystem->FileExists( path, "GAME" );
}

bool CUiStyleManager::UpdateStyleResources( bool reloadMaterials )
{
	if ( !engine || !g_pFullFileSystem )
		return false;

	// Mount only the asset subtree. Layouts and scripts use explicit style resolution.
	char next[MAX_PATH] = {};
	const char *style = GetStyleRootName();
	if ( style && !IsLegacyStyle() )
	{
		char root[MAX_PATH];
		V_snprintf( root, sizeof( root ), "resource/hudstyles/%s/content", style );
		if ( g_pFullFileSystem->IsDirectory( root, "MOD" ) )
			V_ComposeFileName( engine->GetGameDirectory(), root, next, sizeof( next ) );
	}
	if ( V_stricmp( next, m_classicHudMaterialPath ) )
	{
		if ( m_classicHudMaterialPath[0] )
			g_pFullFileSystem->RemoveSearchPath( m_classicHudMaterialPath, "GAME" );
		V_strncpy( m_classicHudMaterialPath, next, sizeof( m_classicHudMaterialPath ) );
		if ( next[0] )
			g_pFullFileSystem->AddSearchPath( next, "GAME", PATH_ADD_TO_HEAD );
		if ( reloadMaterials && materials )
			materials->ReloadMaterials( "vgui/" );
	}
	return !IsStyle( UI_L4D1 ) || IsLegacyStyle() || next[0] != 0;
}

bool CUiStyleManager::ResolveStyleResource( IFileSystem *fs, const char *file, const char *pathID,
                                           char *out, int outSize ) const
{
	return ResolveTerrorStyleResource( fs, file, pathID, out, outSize );
}

#else // Shared VGUI resource resolver (vgui_controls_terror).

#include "UiStyleManager.h"
#include "tier1/convar.h"
#include "tier1/strtools.h"
#include "tier1/utlstring.h"
#include "tier1/utlvector.h"
#include "vgui_controls/TerrorStyleResource.h"

CUiStyleManager::UIStyle_t CUiStyleManager::DecodeStyleValue( int rawValue )
{
	switch ( rawValue )
	{
	case 1: return UI_L4D1;
	case 2: return UI_L4D2;
	case 3: return UI_ARCADE;
	default: return UI_L4D3;
	}
}

const char *CUiStyleManager::GetStyleRootNameForValue( int rawValue )
{
	switch ( DecodeStyleValue( rawValue ) )
	{
	case UI_L4D1: return "l4d1";
	case UI_L4D2: return "l4d2";
	case UI_ARCADE: return "arcade";
	default: return NULL;
	}
}

const char *CUiStyleManager::GetStyleDisplayName( int rawValue )
{
	switch ( DecodeStyleValue( rawValue ) )
	{
	case UI_L4D1: return "Left 4 Dead";
	case UI_L4D2: return "Left 4 Dead 2";
	case UI_ARCADE: return "Arcade";
	default: return rawValue == 4 ? "Left 4 Dead 3 (legacy)" : "Left 4 Dead 3";
	}
}

int CUiStyleManager::ParseStyleName( const char *name )
{
	if ( !name || !*name )
		return -1;
	if ( !V_stricmp( name, "l4d3" ) || !V_stricmp( name, "default" ) || !V_stricmp( name, "0" ) )
		return 0;
	if ( !V_stricmp( name, "l4d1" ) || !V_stricmp( name, "1" ) )
		return 1;
	if ( !V_stricmp( name, "l4d2" ) || !V_stricmp( name, "2" ) )
		return 2;
	if ( !V_stricmp( name, "arcade" ) || !V_stricmp( name, "3" ) )
		return 3;
	if ( !V_stricmp( name, "legacy" ) || !V_stricmp( name, "4" ) )
		return 4;
	return -1;
}

bool ResolveTerrorStyleResource( IFileSystem *fs, const char *file, const char *pathID,
                                 char *out, int outSize )
{
	// Every DLL linking VGUI controls resolves the same archived client ConVar.
	// GameUI must not link against private symbols from client.dll.
	ConVarRef style( "ui_style_l4d", true );
	const char *root = style.IsValid() ? CUiStyleManager::GetStyleRootNameForValue( style.GetInt() ) : NULL;
	if ( !fs || !file || !root || !out || outSize <= 0 )
		return false;

	char canonical[MAX_PATH];
	if ( V_strlen( file ) >= sizeof( canonical ) )
		return false;
	V_strncpy( canonical, file, sizeof( canonical ) );
	V_FixSlashes( canonical, '/' );
	if ( !V_RemoveDotSlashes( canonical, '/' ) )
		return false;
	if ( V_stristr( canonical, "../" ) || !V_strnicmp( canonical, "resource/hudstyles/", 19 ) )
		return false;

	const char *ext = V_GetFileExtension( canonical );
	// Only UI scripts are eligible. Never shadow gameplay weapon/entity scripts.
	const bool uiResource = !V_strnicmp( canonical, "resource/", 9 ) && ext && !V_stricmp( ext, "res" );
	const bool uiScript = !V_stricmp( canonical, "scripts/HudLayout.res" ) ||
	                      !V_stricmp( canonical, "scripts/HudAnimations.txt" ) ||
	                      !V_stricmp( canonical, "scripts/hud_textures.txt" );
	if ( !uiResource && !uiScript )
		return false;

	if ( V_strlen( "resource/hudstyles/" ) + V_strlen( root ) + 1 + V_strlen( canonical ) >= outSize )
		return false;

	V_snprintf( out, outSize, "resource/hudstyles/%s/%s", root, canonical );
	const char *search = pathID ? pathID : "GAME";
	if ( !fs->FileExists( out, search ) )
		return false;

	CUtlVector<CUtlString> matches;
	fs->FindFileAbsoluteList( matches, canonical, search );
	FOR_EACH_VEC( matches, i )
	{
		char path[MAX_FILEPATH];
		V_strncpy( path, matches[i].String(), sizeof( path ) );
		V_FixSlashes( path, '/' );
		if ( V_stristr( path, "/addons/" ) )
			return false;
	}
	return true;
}

#endif // CLIENT_DLL

#ifdef CLIENT_DLL
bool CUiStyleManager::UseClassicSurvivorCards() const
{
	return IsStyle( UI_L4D1 ) && IsClassicHudMaterialsActive() &&
	       ( !engine || !engine->IsSplitScreenActive() );
}

void CUiStyleManager::OnStyleChanged()
{
	m_bReloadPending = true;
	if ( engine && engine->IsInGame() )
		engine->ClientCmd_Unrestricted( "hud_reloadscheme" );
}

void CUiStyleManager::ClearReloadPending()
{
	m_bReloadPending = false;
}

bool CUiStyleManager::ConsumeReloadPending()
{
	const bool pending = m_bReloadPending;
	m_bReloadPending = false;
	return pending;
}

vgui::HScheme CUiStyleManager::GetHudScheme( vgui::HScheme fallback ) const
{
	const char *tag = GetSchemeName();
	if ( !tag || !Q_stricmp( tag, "HudScheme" ) || !vgui::scheme() )
		return fallback;

	const vgui::HScheme native = vgui::scheme()->GetScheme( tag );
	if ( native && native != vgui::scheme()->GetDefaultScheme() )
		return native;
	return fallback;
}

vgui::HFont CUiStyleManager::GetHudFont( const char *face, int tall, int weight, int flags )
{
	if ( !face || !*face || !vgui::surface() )
		return vgui::INVALID_FONT;

	if ( IsStyle( UI_L4D1 ) && !Q_stricmp( face, "Stubble bold" ) )
		face = "Trade Gothic Bold";

	struct Font
	{
		char face[64];
		int tall;
		int weight;
		int flags;
		vgui::HFont handle;
	};
	static CUtlVector<Font> fonts;

	RegisterHudFonts();
	tall = MAX( 1, tall );
	for ( int i = 0; i < fonts.Count(); ++i )
	{
		if ( !Q_stricmp( fonts[i].face, face ) && fonts[i].tall == tall &&
		     fonts[i].weight == weight && fonts[i].flags == flags )
			return fonts[i].handle;
	}

	Font font;
	Q_strncpy( font.face, face, sizeof( font.face ) );
	font.tall = tall;
	font.weight = weight;
	font.flags = flags;
	font.handle = vgui::surface()->CreateFont();
	if ( !vgui::surface()->SetFontGlyphSet( font.handle, face, tall, weight, 0, 0, flags ) )
	{
		Warning( "Unable to create Terror HUD font %s\n", face );
		return vgui::INVALID_FONT;
	}
	fonts.AddToTail( font );
	return font.handle;
}

int CUiStyleManager::HudPixels( int value ) const
{
	return vgui::scheme() ? MAX( 1, vgui::scheme()->GetProportionalScaledValue( value ) ) : MAX( 1, value );
}

const char *CUiStyleManager::GetHudTextFace() const
{
	int width = 0, height = 0;
	if ( vgui::surface() )
		vgui::surface()->GetScreenSize( width, height );
	return height >= 720 && !IsStyle( UI_L4D1 ) ? "Stubble bold" : "Trade Gothic Bold";
}

void CUiStyleManager::RegisterHudFonts()
{
	if ( !vgui::surface() || !filesystem )
		return;

	struct FontFile
	{
		const char *face;
		const char *path;
	};
	static const FontFile files[] = {
	    { "Trade Gothic", "resource/tg.ttf" },
	    { "Trade Gothic Bold", "resource/tgb.ttf" },
	    { "Stubble bold", "resource/stubble-bold.ttf" },
	    { "Future Rot", "resource/futurot.ttf" },
	    { "ToolBox", "resource/toolbox.ttf" },
	    { "HalfLife2", "resource/halflife2.ttf" }
	};

	static int registeredStyle = -1;
	if ( m_bHudFontsRegistered && registeredStyle == GetRawStyleValue() )
		return;
	registeredStyle = GetRawStyleValue();
	m_bHudFontsRegistered = true;
	for ( int i = 0; i < ARRAYSIZE( files ); ++i )
	{
		char path[MAX_PATH];
		const char *style = GetStyleRootName();
		V_snprintf( path, sizeof( path ), "resource/hudstyles/%s/%s", style ? style : "", files[i].path );
		if ( !style || !filesystem->FileExists( path, "GAME" ) )
			Q_strncpy( path, files[i].path, sizeof( path ) );
		// Retail Steam installs ship VFONT1; the engine decodes it in memory.
		if ( !filesystem->FileExists( path, "GAME" ) )
			Q_SetExtension( path, ".vfont", sizeof( path ) );
		if ( !vgui::surface()->AddCustomFontFile( path ) )
			Warning( "Unable to load Terror font %s\n", path );
	}
}

void CUiStyleManager::ApplyHudFonts( vgui::IScheme *scheme )
{
	if ( !scheme || !vgui::surface() )
		return;

	RegisterHudFonts();
	// Imported retail aliases already specify their exact glyph sets.
	if ( IsStyle( UI_L4D1 ) || IsStyle( UI_L4D2 ) )
		return;

	struct Binding
	{
		const char *alias;
		bool useLowResolutionFace;
		int weight;
		int flags;
	};
	static const Binding bindings[] = {
	    { "Default", true, 400, FONTFLAG_ANTIALIAS },
	    { "DefaultDropShadow", true, 900, FONTFLAG_ANTIALIAS | FONTFLAG_DROPSHADOW },
	    { "DefaultDropShadowBold", true, 900, FONTFLAG_ANTIALIAS | FONTFLAG_DROPSHADOW },
	    { "DefaultSmall", true, 0, FONTFLAG_ANTIALIAS },
	    { "DefaultLarge", true, 700, FONTFLAG_ANTIALIAS },
	    { "DefaultLargeDropShadow", true, 700, FONTFLAG_ANTIALIAS | FONTFLAG_DROPSHADOW },
	    { "DefaultLargeDropShadowBold", true, 700, FONTFLAG_ANTIALIAS | FONTFLAG_DROPSHADOW },
	    { "DefaultMedium", true, 400, FONTFLAG_ANTIALIAS },
	    { "FrameTitle", true, 700, FONTFLAG_ANTIALIAS },
	    { "HudHintText", true, 400, FONTFLAG_ANTIALIAS },
	    { "AwardText", true, 700, FONTFLAG_ANTIALIAS | FONTFLAG_DROPSHADOW },
	    { "MessageText", true, 400, FONTFLAG_ANTIALIAS },
	    { "OuttroStatsCrawl", true, 400, FONTFLAG_ANTIALIAS },
	    { "OuttroStatsCrawlUnderline", true, 400, FONTFLAG_ANTIALIAS },
	    { "OuttroStatsCrawlTitles", true, 400, FONTFLAG_ANTIALIAS },
	    { "PlayerDisplayName", true, 400, FONTFLAG_ANTIALIAS },
	    { "PlayerDisplayNameSmall", true, 400, FONTFLAG_ANTIALIAS },
	    { "PlayerDisplayHealth", true, 400, FONTFLAG_ANTIALIAS },
	    { "HudNumbersSmall", true, 1000, FONTFLAG_ANTIALIAS | FONTFLAG_ADDITIVE },
	    { "HudSelectionNumbers", true, 700, FONTFLAG_ANTIALIAS | FONTFLAG_ADDITIVE },
	    { "HudSelectionText", true, 700, FONTFLAG_ANTIALIAS | FONTFLAG_ADDITIVE },
	    { "ClientTitleFont", false, 700, FONTFLAG_ANTIALIAS },
	    { "HudNumbers", false, 400, FONTFLAG_ANTIALIAS | FONTFLAG_ADDITIVE },
	    { "SurvivalNumbers", false, 400, FONTFLAG_ANTIALIAS | FONTFLAG_ADDITIVE },
	    { "HudAmmo", true, 0, FONTFLAG_ANTIALIAS | FONTFLAG_ADDITIVE },
	    { "HudAmmoSmall", true, 0, FONTFLAG_ANTIALIAS | FONTFLAG_ADDITIVE },
	    { "HUDHealth", true, 0, FONTFLAG_ANTIALIAS | FONTFLAG_ADDITIVE },
	    { "SpectatorTarget", true, 400, FONTFLAG_ANTIALIAS | FONTFLAG_ADDITIVE },
	    { "TransitionTitle", true, 400, FONTFLAG_ANTIALIAS },
	    { "MenuTitle", true, 400, FONTFLAG_ANTIALIAS },
	    { "MenuTitle_DropShadow", true, 400, FONTFLAG_ANTIALIAS | FONTFLAG_DROPSHADOW },
	    { "MenuSubTitle", true, 400, FONTFLAG_ANTIALIAS },
	    { "BodyText_medium", true, 400, FONTFLAG_ANTIALIAS },
	    { "BodyText_small", true, 500, FONTFLAG_ANTIALIAS },
	    { "InstructorTitle", true, 400, FONTFLAG_ANTIALIAS | FONTFLAG_DROPSHADOW },
	    { "InstructorTitle_ss", true, 400, FONTFLAG_ANTIALIAS | FONTFLAG_DROPSHADOW },
	    { "TargetID", true, 700, FONTFLAG_ANTIALIAS },
	    { "Credits", false, 400, FONTFLAG_ANTIALIAS | FONTFLAG_ADDITIVE }
	};

	// Symbol aliases must keep their authored family (comma is the health cross).
	static const char *const icons[] = { "L4D_Icons", "L4D_Icons_medium", "L4D_Icons_large", "L4D_Weapons", "L4D_WeaponsSmall" };
	for ( int i = 0; i < ARRAYSIZE( icons ); ++i )
	{
		for ( int proportional = 0; proportional < 2; ++proportional )
		{
			vgui::HFont font = scheme->GetFont( icons[i], proportional != 0 );
			const char *name = font ? scheme->GetFontName( font ) : NULL;
			if ( !name || Q_strnicmp( name, icons[i], Q_strlen( icons[i] ) ) != 0 )
				continue;
			const int tall = vgui::surface()->GetFontTall( font );
			if ( tall > 0 )
				vgui::surface()->SetFontGlyphSet( font, "ToolBox", tall, 400, 0, 0,
				                                  FONTFLAG_ANTIALIAS | FONTFLAG_ADDITIVE );
		}
	}

	int width = 0, height = 0;
	vgui::surface()->GetScreenSize( width, height );
	const bool highDefinition = height >= 720;
	for ( int i = 0; i < ARRAYSIZE( bindings ); ++i )
	{
		const Binding &binding = bindings[i];
		const char *face = !highDefinition && binding.useLowResolutionFace
		                       ? "Trade Gothic Bold" : "Stubble bold";
		for ( int proportional = 0; proportional < 2; ++proportional )
		{
			vgui::HFont font = scheme->GetFont( binding.alias, proportional != 0 );
			if ( !font )
				continue;
			// GetFont may return Default for an absent alias; never overwrite that fallback.
			const char *alias = scheme->GetFontName( font );
			if ( !alias || Q_strnicmp( alias, binding.alias, Q_strlen( binding.alias ) ) != 0 )
				continue;
			// Keep the scheme's language-specific and resolution-specific size.
			const int tall = vgui::surface()->GetFontTall( font );
			if ( tall > 0 &&
			     !vgui::surface()->SetFontGlyphSet( font, face, tall, binding.weight, 0, 0, binding.flags ) )
				Warning( "Unable to bind Terror HUD font %s to %s\n", binding.alias, face );
		}
	}
}

bool TerrorClassicHudMaterialsActive()
{
	return CUiStyleManager::Get().IsClassicHudMaterialsActive();
}

bool UseTerrorClassicSurvivorCards()
{
	return CUiStyleManager::Get().UseClassicSurvivorCards();
}

vgui::HScheme GetTerrorHudScheme( vgui::HScheme fallback )
{
	return CUiStyleManager::Get().GetHudScheme( fallback );
}

vgui::HFont GetTerrorHudFont( const char *face, int tall, int weight, int flags )
{
	return CUiStyleManager::Get().GetHudFont( face, tall, weight, flags );
}

int TerrorHudPixels( int value )
{
	return CUiStyleManager::Get().HudPixels( value );
}

const char *GetTerrorHudTextFace()
{
	return CUiStyleManager::Get().GetHudTextFace();
}

void RegisterTerrorFonts()
{
	CUiStyleManager::Get().RegisterHudFonts();
}

void ApplyTerrorHudFonts( vgui::IScheme *scheme )
{
	CUiStyleManager::Get().ApplyHudFonts( scheme );
}

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"
#endif // CLIENT_DLL
