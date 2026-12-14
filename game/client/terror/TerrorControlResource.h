#pragma once
#include "filesystem.h"
#include "KeyValues.h"
#include "tier1/utlbuffer.h"
#include "tier1/utlstring.h"
#include <vgui_controls/EditablePanel.h>
#include <vgui_controls/BuildGroup.h>
#include "TerrorResourceCompatibility.h"
#include "UiStyleManager.h"
#include "vgui_controls/TerrorStyleResource.h"
#include "cdll_client_int.h"
#include <vgui/ISurface.h>
#include <vgui/IImage.h>
#include <vgui_controls/ImagePanel.h>
#include <vgui/IScheme.h>
#include "VGuiMatSurface/IMatSystemSurface.h"
#include "interfaces/interfaces.h"
#include "materialsystem/imaterial.h"

// L4D1 has a single authored survivor card with separate state images.
// Keep the existing compact card adaptation for local split screen.
// The addon manager mounts enabled loose directories and VPKs in GAME.
// Detect a canonical override there, then let the normal filesystem choose
// the winning file. Opening a resolved absolute path would bypass that order.
inline bool HasTerrorAddonHudResource( const char *file )
{
	char name[MAX_PATH];
	Q_strncpy( name, file, sizeof( name ) );
	V_FixSlashes( name, '/' );
	V_strlower( name );
	const int nameLength = V_strlen( name );
	CUtlVector<CUtlString> matches;
	filesystem->FindFileAbsoluteList( matches, name, "GAME" );
	FOR_EACH_VEC( matches, i )
	{
		char path[MAX_FILEPATH];
		Q_strncpy( path, matches[i].String(), sizeof( path ) );
		V_FixSlashes( path, '/' );
		const int offset = V_strlen( path ) - nameLength;
		if ( offset > 0 && path[offset - 1] == '/' && !V_stricmp( path + offset, name ) &&
		     V_stristr( path, "/addons/" ) )
			return true;
	}
	return false;
}

// SDK scheme images prepend vgui/. Retail resources sometimes already carry it.
// Normalize image controls only; CIconPanel image values are atlas names.
inline void NormalizeTerrorControlImages( KeyValues *data )
{
	if ( !data )
		return;
	const char *control = data->GetString( "ControlName", "" );
	if ( !Q_stricmp( control, "ImagePanel" ) || !Q_stricmp( control, "ScalableImagePanel" ) )
	{
		const char *image = data->GetString( "image", "" );
		// Retail's ../vgui/ spelling is relative to its UI image directory.
		// The SDK prefixes vgui/ itself; normalize both spellings in memory.
		int prefix = ( !Q_strnicmp( image, "../vgui/", 8 ) || !Q_strnicmp( image, "..\\vgui\\", 8 ) ) ? 8
		             : ( !Q_strnicmp( image, "vgui/", 5 ) || !Q_strnicmp( image, "vgui\\", 5 ) )      ? 5
		                                                                                              : 0;
		if ( prefix )
		{
			const std::string name( image + prefix );
			data->SetString( "image", name.c_str() );
		}
	}
	for ( KeyValues *child = data->GetFirstTrueSubKey(); child; child = child->GetNextTrueSubKey() )
		NormalizeTerrorControlImages( child );
}

// Retail resources contain compound platform/language expressions that this
// SDK KeyValues reader cannot parse. Normalize in memory, retaining every
// applicable control and its authored settings; never rewrite the .res.
inline bool ReadTerrorControlResource( const char *file, KeyValues *data )
{
	if ( UseTerrorClassicSurvivorCards() )
	{
		if ( !Q_stricmp( file, "resource/UI/HUD/localplayerpanel_incap.res" ) )
			file = "resource/UI/HUD/localplayerpanel.res";
		else if ( !Q_stricmp( file, "resource/UI/HUD/teammatepanel_incap.res" ) )
			file = "resource/UI/HUD/teammatepanel.res";
	}
	CUtlBuffer buffer;
	const CUiStyleManager::UIStyle_t style = CUiStyleManager::Get().GetStyle();
	char overridePath[MAX_PATH];
	bool loaded = false;
	const bool classicRootLayout = ( style == CUiStyleManager::UI_L4D1 || style == CUiStyleManager::UI_L4D2 ) &&
	                               !Q_stricmp( file, "scripts/HudLayout.res" );
	if ( !classicRootLayout && ResolveTerrorStyleResource( filesystem, file, "GAME", overridePath, sizeof( overridePath ) ) )
		loaded = filesystem->ReadFile( overridePath, "GAME", buffer );
	if ( !loaded && !filesystem->ReadFile( file, "GAME", buffer ) )
		return false;
	// HUD resources may load before the main menu initializes its context.
	char language[64] = "english";
	if ( engine )
		engine->GetUILanguage( language, sizeof( language ) );
	TerrorResourceCompatibility::UIContext().language = language;
	int width = 0, height = 0;
	vgui::surface()->GetScreenSize( width, height );
	TerrorResourceCompatibility::UIContext().wide = height > 0 && (double)width / height > 1.5;
	const std::string input( (const char *)buffer.Base(), buffer.TellPut() );
	std::string normalized;
	if ( !TerrorResourceCompatibility::SchemeReader( input ).Normalize( normalized ) )
		return false;
	if ( !data->LoadFromBuffer( loaded ? overridePath : file, normalized.c_str(), filesystem, "GAME" ) )
		return false;
	// The installed L4D1 root layout is authoritative for shared HUD owners.
	// Retain L4D2/L4D3-only owners and do not instantiate obsolete L4D1 panels.
	if ( classicRootLayout && !HasTerrorAddonHudResource( file ) )
	{
		KeyValues *classic = new KeyValues( "HudLayout" );
		KeyValues::AutoDelete classicCleanup( classic );
		CUtlBuffer retailBuffer;
		char retailFile[MAX_PATH];
		if ( ResolveTerrorStyleResource( filesystem, file, "GAME", retailFile, sizeof( retailFile ) ) &&
		     filesystem->ReadFile( retailFile, "GAME", retailBuffer ) )
		{
			const std::string retail( (const char *)retailBuffer.Base(), retailBuffer.TellPut() );
			std::string retailNormalized;
			if ( TerrorResourceCompatibility::SchemeReader( retail ).Normalize( retailNormalized ) &&
			     classic->LoadFromBuffer( retailFile, retailNormalized.c_str(), filesystem, "GAME" ) )
			{
				for ( KeyValues *block = classic->GetFirstTrueSubKey(); block; block = block->GetNextTrueSubKey() )
				{
					KeyValues *existing = data->FindKey( block->GetName() );
					if ( !existing && style == CUiStyleManager::UI_L4D1 )
					{
						// Retail sometimes keys by class while the sequel keys by fieldName.
						const char *field = block->GetString( "fieldName", block->GetName() );
						for ( KeyValues *entry = data->GetFirstTrueSubKey(); entry; entry = entry->GetNextTrueSubKey() )
							if ( !Q_stricmp( entry->GetString( "fieldName", entry->GetName() ), field ) )
							{
								existing = entry;
								break;
							}
						if ( !existing )
						{
							// ApplyTerrorHudLayout only binds already registered panels.
							data->AddSubKey( block->MakeCopy() );
							continue;
						}
					}
					if ( existing )
					{
						KeyValues *replacement = block->MakeCopy();
						if ( style == CUiStyleManager::UI_L4D1 && Q_stricmp( existing->GetName(), block->GetName() ) )
							replacement->SetName( existing->GetName() );
						// Keep port-only parameters that the original owner never declared.
							if ( style == CUiStyleManager::UI_L4D2 ||
							     !Q_stricmp( block->GetName(), "HudWeaponSelection" ) )
							for ( KeyValues *field = existing->GetFirstSubKey(); field; field = field->GetNextKey() )
								if ( !replacement->FindKey( field->GetName() ) )
									replacement->AddSubKey( field->MakeCopy() );
							if ( style == CUiStyleManager::UI_L4D1 &&
							     !Q_stricmp( block->GetName(), "HudWeaponSelection" ) )
							{
								// The sequel uses two reserve colors and a green active tint.
								// L4D1 authored a single reserve color and separate background art.
								replacement->SetString( "SelectedItemColor", "White" );
								replacement->SetString( "UnselectedItemColor", "White" );
								const char *reserve = block->GetString( "ReserveAmmoColor", "128 128 128 255" );
								replacement->SetString( "SelectedReserveAmmoColor", reserve );
								replacement->SetString( "UnselectedReserveAmmoColor", reserve );
								replacement->SetInt( "PrimaryAmmoXPos", block->GetInt( "PrimaryWeaponAmmoX", 38 ) );
								replacement->SetInt( "PrimaryAmmoYPos", block->GetInt( "ReserveAmmoYPos", 5 ) );
								replacement->SetInt( "ReserveAmmoXPos", block->GetInt( "PrimaryWeaponAmmoX", 38 ) );
								replacement->SetString( "ReserveAmmoFont", "HudAmmo" );
							}
						data->RemoveSubKey( existing );
						existing->deleteThis();
						data->AddSubKey( replacement );
					}
				}
			}
		}
	}
	NormalizeTerrorControlImages( data );
	return true;
}

// Panel::ApplySettings initially parses named overrides as numeric colors.
// State changes reload resources after scheme application, so resolve known
// aliases before that assignment instead of waiting for another scheme pass.
inline void ResolveTerrorControlColors( KeyValues *data, vgui::IScheme *scheme )
{
	if ( !data || !scheme )
		return;
	const char *keys[] = { "fgcolor_override", "bgcolor_override" };
	for ( int i = 0; i < ARRAYSIZE( keys ); ++i )
	{
		const char *name = data->GetString( keys[i], "" );
		if ( !name[0] || ( name[0] >= '0' && name[0] <= '9' ) || name[0] == '-' )
			continue;
		const Color missing( 1, 2, 3, 4 );
		const Color color = scheme->GetColor( name, missing );
		if ( color == missing )
			continue;
		char rgba[64];
		Q_snprintf( rgba, sizeof( rgba ), "%d %d %d %d", color.r(), color.g(), color.b(), color.a() );
		data->SetString( keys[i], rgba );
	}
	for ( KeyValues *child = data->GetFirstTrueSubKey(); child; child = child->GetNextTrueSubKey() )
		ResolveTerrorControlColors( child, scheme );
}

inline bool LoadTerrorControlResource( vgui::EditablePanel *panel, const char *file,
                                       const char *nestedSelf = NULL, KeyValues *conditions = NULL )
{
	KeyValues *data = new KeyValues( "Controls" );
	KeyValues::AutoDelete cleanup( data );
	if ( !ReadTerrorControlResource( file, data ) )
		return false;
	// BuildGroup does not process conditions/minmode for preloaded KeyValues.
	// Preserve the stock path before normalizing field names and colors.
	ConVarRef hudMinMode( "cl_hud_minmode", true );
	if ( IsPC() && hudMinMode.IsValid() && hudMinMode.GetBool() )
		data->ProcessResolutionKeys( "_minmode" );
	if ( conditions && conditions->GetFirstSubKey() && panel->GetBuildGroup() )
		panel->GetBuildGroup()->ProcessConditionalKeys( data, conditions );
	// Retail L4D1's Voice block is a plain Panel; the current client needs
	// the actual voice owner to render the authored speech indicator.
	if ( UseTerrorClassicSurvivorCards() &&
	     ( !Q_stricmp( file, "resource/UI/HUD/teammatepanel.res" ) ||
	       !Q_stricmp( file, "resource/UI/HUD/teammatepanel_incap.res" ) ) )
	{
		if ( KeyValues *voice = data->FindKey( "Voice" ) )
		{
			voice->SetString( "ControlName", "TeamDisplayVoicePanel" );
			voice->SetString( "voice_icon", "voice_player" );
		}
	}
	// Nested panels receive their own bounds from the containing resource.
	// TipPanel.res calls its standalone root "tips"; do not create an extra
	// empty panel or overwrite the containing screen's footer position.
	if ( nestedSelf )
		if ( KeyValues *self = data->FindKey( nestedSelf ) )
		{
			data->RemoveSubKey( self );
			self->deleteThis();
		}
	// SDK BuildGroup finds existing controls by block key, whereas shipped
	// fullscreen resources use a class-name key and a different fieldName.
	// Reuse only an existing direct child; new controls still use their factory.
	for ( KeyValues *settings = data->GetFirstTrueSubKey(); settings;
	      settings = settings->GetNextTrueSubKey() )
	{
		const char *fieldName = settings->GetString( "fieldName", "" );
		if ( fieldName[0] && !panel->FindChildByName( settings->GetName(), false ) )
			if ( vgui::Panel *child = panel->FindChildByName( fieldName, false ) )
				settings->SetName( child->GetName() );
	}
	ResolveTerrorControlColors( data, vgui::scheme()->GetIScheme( panel->GetScheme() ) );
	// The two generations use different child sets. BuildGroup can retain
	// pre-existing children when changing resources. Survivor-card children
	// are resource-owned; detach absent controls before rebinding pointers.
	const bool survivorCard = !Q_stricmp( file, "resource/UI/HUD/localplayerpanel.res" ) ||
	     !Q_stricmp( file, "resource/UI/HUD/localplayerpanel_incap.res" ) ||
	     !Q_stricmp( file, "resource/UI/HUD/teammatepanel.res" ) ||
	     !Q_stricmp( file, "resource/UI/HUD/teammatepanel_incap.res" );
	if ( survivorCard || !Q_stricmp( file, "resource/UI/HUD/ProgressBar.res" ) )
	{
		for ( int i = panel->GetChildCount() - 1; i >= 0; --i )
		{
			vgui::Panel *child = panel->GetChild( i );
			if ( child && !data->FindKey( child->GetName() ) )
			{
				child->SetVisible( false );
				if ( survivorCard )
				{
					child->SetParent( static_cast<vgui::Panel *>( NULL ) );
					child->MarkForDeletion();
				}
			}
		}
	}
	panel->LoadControlSettings( file, NULL, data, conditions );
	return true;
}

// L4D3: the HUD registry creates the owners. HudLayout only supplies settings;
// loading it as a control factory can create unrelated legacy panels as well.
inline bool ApplyTerrorHudLayout( vgui::EditablePanel *root, bool shared = false )
{
	if ( !root )
		return false;
	int oldWidth = 0, oldHeight = 0;
	vgui::surface()->GetScreenSize( oldWidth, oldHeight );
	const bool oldOverride = vgui::surface()->IsScreenSizeOverrideActive();
	int screenWidth = 0, screenHeight = 0;
	engine->GetScreenSize( screenWidth, screenHeight );
	// A shared scoreboard uses the full window even during a local HUD reload.
	const int width = shared ? screenWidth : root->GetWide();
	const int height = shared ? screenHeight : root->GetTall();
	vgui::surface()->ForceScreenSizeOverride( true, MAX( 1, width ), MAX( 1, height ) );
	KeyValues *data = new KeyValues( "HudLayout" );
	KeyValues::AutoDelete cleanup( data );
	const bool loaded = ReadTerrorControlResource( "scripts/HudLayout.res", data );
	if ( loaded )
	{
		KeyValues *conditions = new KeyValues( "conditions" );
		KeyValues::AutoDelete cleanupConditions( conditions );
		if ( !shared && engine && engine->IsSplitScreenActive() )
		{
			if ( width < screenWidth )
				conditions->FindKey( "if_split_screen_vertical", true );
			else if ( height < screenHeight )
				conditions->FindKey( "if_split_screen_horizontal", true );
		}
		root->GetBuildGroup()->ProcessConditionalKeys( data, conditions );
		for ( KeyValues *settings = data->GetFirstTrueSubKey(); settings;
		      settings = settings->GetNextTrueSubKey() )
		{
			// Match the authored fieldName as BuildGroup does. A retail block
			// can rename its owner (HudScope -> HudZoom); keep finding that
			// owner on subsequent reloads without creating a second control.
			const char *name = settings->GetString( "fieldName", settings->GetName() );
			vgui::Panel *panel = root->FindChildByName( name );
			if ( !panel )
				panel = root->FindChildByName( settings->GetName() );
			if ( panel )
				panel->ApplySettings( settings );
		}
	}
	vgui::surface()->ForceScreenSizeOverride( oldOverride, oldWidth, oldHeight );
	return loaded;
}

inline const char *GetTerrorHudPortrait( const char *image )
{
	// The sequel's incap art is an entire orange HUD card, including its
	// black health/name slots. It cannot be used as a classic portrait.
	if ( image && UseTerrorClassicSurvivorCards() )
	{
		static const char *const sequelIncap[] = {
		    "s_panel_gambler_incap", "s_panel_producer_incap", "s_panel_coach_incap", "s_panel_mechanic_incap" };
		static const char *const adapted[] = {
		    "hud/l4d1/s_panel_gambler_incap", "hud/l4d1/s_panel_producer_incap",
		    "hud/l4d1/s_panel_coach_incap", "hud/l4d1/s_panel_mechanic_incap" };
		static const char *const fallback[] = {
		    "hud/l4d2/s_panel_gambler", "hud/l4d2/s_panel_producer", "hud/l4d2/s_panel_coach", "hud/l4d2/s_panel_mechanic" };
		for ( int i = 0; i < ARRAYSIZE( sequelIncap ); ++i )
			if ( !Q_stricmp( image, sequelIncap[i] ) )
			{
				char path[MAX_PATH];
				Q_snprintf( path, sizeof( path ), "materials/vgui/%s.vmt", adapted[i] );
				return filesystem->FileExists( path, "GAME" ) ? adapted[i] : fallback[i];
			}
	}
	if ( image && CUiStyleManager::Get().IsStyle( CUiStyleManager::UI_L4D1 ) )
	{
		static const char *const portraits[] = {
		    "s_panel_namvet", "s_panel_teenangst", "s_panel_biker", "s_panel_manager",
		    "s_panel_namvet_incap", "s_panel_teenangst_incap", "s_panel_biker_incap", "s_panel_manager_incap" };
		static const char *const classicPortraits[] = {
		    "hud/l4d1/s_panel_namvet", "hud/l4d1/s_panel_teenangst",
		    "hud/l4d1/s_panel_biker", "hud/l4d1/s_panel_manager",
		    "hud/l4d1/s_panel_namvet_incap", "hud/l4d1/s_panel_teenangst_incap",
		    "hud/l4d1/s_panel_biker_incap", "hud/l4d1/s_panel_manager_incap" };
		for ( int i = 0; i < ARRAYSIZE( portraits ); ++i )
			if ( !Q_stricmp( image, portraits[i] ) && ( i < 4 || UseTerrorClassicSurvivorCards() ) )
				return classicPortraits[i];
	}
	if ( image && ( CUiStyleManager::Get().IsStyle( CUiStyleManager::UI_L4D1 ) ||
	                CUiStyleManager::Get().IsStyle( CUiStyleManager::UI_L4D2 ) ) )
	{
		static const char *const modern[] = {
			"hud/l4d2/s_panel_gambler", "hud/l4d2/s_panel_producer", "hud/l4d2/s_panel_coach", "hud/l4d2/s_panel_mechanic",
			"hud/l4d2/s_panel_namvet", "hud/l4d2/s_panel_teenangst", "hud/l4d2/s_panel_biker", "hud/l4d2/s_panel_manager",
			"hud/l4d2/s_panel_gambler_incap", "hud/l4d2/s_panel_producer_incap", "hud/l4d2/s_panel_coach_incap", "hud/l4d2/s_panel_mechanic_incap",
			"hud/l4d2/s_panel_namvet_incap", "hud/l4d2/s_panel_teenangst_incap", "hud/l4d2/s_panel_biker_incap", "hud/l4d2/s_panel_manager_incap" };
		for ( int i = 0; i < ARRAYSIZE( modern ); ++i )
			if ( !Q_stricmp( image, modern[i] + 9 ) )
				return modern[i];
	}
	return image;
}

// A stock model is stronger identity evidence than the campaign's slot mapping.
inline const char *GetTerrorHudArcadePortrait( const char *arcade, const char *model, const char *stockModel )
{
	return arcade && !( model && stockModel && !Q_stricmp( model, stockModel ) ) ? arcade : NULL;
}

// A compact card must fit the visible portion of the portrait without
// stretching. The full-size authored control keeps its own image placement.
class CSurvivorPortrait : public vgui::ImagePanel
{
	DECLARE_CLASS_SIMPLE( CSurvivorPortrait, vgui::ImagePanel );

public:
	CSurvivorPortrait( vgui::Panel *parent, const char *name ) : BaseClass( parent, name ) {}
	void ApplySettings( KeyValues *data ) OVERRIDE
	{
		// ImagePanel::ApplySettings clears the image NAME, but not its old
		// IImage pointer or omitted tint fields. Never carry a whole card into
		// a different style or the empty dynamic portrait slot.
		SetImage( static_cast<vgui::IImage *>( NULL ) );
		SetDrawColor( Color( 255, 255, 255, 255 ) );
		SetFillColor( Color( 0, 0, 0, 0 ) );
		BaseClass::ApplySettings( data );
	}

protected:
	void PaintBackground() OVERRIDE
	{
		const char *name = GetImageName();
		const bool authoredIncap = UseTerrorClassicSurvivorCards() && FStrEq( GetName(), "Incapacitated" );
		if ( !name || !GetShouldScaleImage() || ( !authoredIncap && !Q_stristr( name, "_incap" ) ) )
		{
			BaseClass::PaintBackground();
			return;
		}

		vgui::IImage *image = GetImage();
		int width = 0, height = 0;
		if ( image )
		{
			// Bitmap::GetContentSize returns the cached drawing size, not the
			// current material dimensions. The classic HUD mounts another
			// material under the same name when the style is changed at runtime.
			IMaterial *material = g_pMatSystemSurface && image->GetID() != (vgui::HTexture)-1
			                          ? g_pMatSystemSurface->DrawGetTextureMaterial( image->GetID() ) : NULL;
			if ( material )
			{
				width = material->GetMappingWidth();
				height = material->GetMappingHeight();
			}
			else
				image->GetContentSize( width, height );
		}
		if ( width <= 0 || height <= 0 )
			return;
		// The modern retail controls are 150x75 (local) and 160x80
		// (teammate). Preserve their authored placement and clipping when
		// the material and panel already have matching proportions.
			if ( !authoredIncap && !CUiStyleManager::Get().IsStyle( CUiStyleManager::UI_L4D1 ) &&
		     abs( GetWide() * height - GetTall() * width ) <= MAX( width, height ) )
		{
			BaseClass::PaintBackground();
			return;
		}

		if ( authoredIncap )
		{
			// Retail uses a square 96-unit canvas, anchored at its authored
			// origin. Its transparent lower portion must remain transparent;
			// never expand the silhouette to fill the clipped card height.
			const int side = vgui::scheme()->GetProportionalScaledValueEx( GetScheme(), 96 );
			// Native/converted classic cards use the same authored square canvas.
			// Custom or missing cross-cast artwork must fit ABOVE the health bar.
			const bool classicCanvas = width == height && !Q_strnicmp( name, "hud/l4d1/", 9 ) && Q_stristr( name, "_incap" );
			int portraitHeight = side;
			if ( !classicCanvas )
				if ( auto *health = GetParent()->FindChildByName( "Health", false ) )
				{
					int hx, hy, px, py;
					health->GetPos( hx, hy );
					GetPos( px, py );
					portraitHeight = MAX( 1, MIN( side, hy - py ) );
				}
			const float scale = MIN( (float)side / width, (float)portraitHeight / height );
			int oldWidth, oldHeight;
			image->GetSize( oldWidth, oldHeight );
			image->SetColor( GetDrawColor() );
			image->SetPos( RoundFloatToInt( ( side - width * scale ) * 0.5f ),
			               classicCanvas ? 0 : MAX( 0, portraitHeight - RoundFloatToInt( height * scale ) ) );
			image->SetSize( MAX( 1, RoundFloatToInt( width * scale ) ), MAX( 1, RoundFloatToInt( height * scale ) ) );
			image->Paint();
			image->SetPos( 0, 0 );
			image->SetSize( oldWidth, oldHeight );
			return;
		}

		const char *asset = !Q_strnicmp( name, "hud/l4d1/", 9 ) ? name + 9 : name;
		const bool classic =
		    !Q_stricmp( asset, "s_panel_namvet_incap" ) || !Q_stricmp( asset, "s_panel_teenangst_incap" ) ||
		    !Q_stricmp( asset, "s_panel_biker_incap" ) || !Q_stricmp( asset, "s_panel_manager_incap" );
		// Use the alpha bounds measured in both mounted and fallback 256x256
		// classic portraits. Keep room for the soft edges of the silhouette.
		const float top = classic && width == height ? height * ( 10.0f / 256.0f ) : 0.0f;
		const float bottom = classic && width == height ? height * ( 179.0f / 256.0f ) : (float)height;
		int x = 0, y = 0, left, upper, right, lower;
		LocalToScreen( x, y );
		GetClipRect( left, upper, right, lower );
		left -= x;
		right -= x;
		upper -= y;
		lower -= y;
		const int wide = right - left;
		const int tall = lower - upper;
		if ( wide <= 0 || tall <= 0 )
			return;
		// Classic layouts may extend below the viewport. Fit the visible art
		// into the intersection with the parent rather than the nominal box.
		const float scale = MIN( (float)wide / width, (float)tall / ( bottom - top ) );
		if ( width == height && GetWide() == GetTall() && upper == 0 && left == 0 && right == GetWide() &&
		     lower >= bottom * GetTall() / height )
		{
			BaseClass::PaintBackground();
			return;
		}

		int oldWidth, oldHeight;
		image->GetSize( oldWidth, oldHeight );
		image->SetColor( GetDrawColor() );
		image->SetSize( MAX( 1, RoundFloatToInt( width * scale ) ), MAX( 1, RoundFloatToInt( height * scale ) ) );
		image->SetPos( left + RoundFloatToInt( ( wide - width * scale ) * 0.5f ),
		               upper + RoundFloatToInt( ( tall - ( top + bottom ) * scale ) * 0.5f ) );
		image->Paint();
		image->SetPos( 0, 0 );
		image->SetSize( oldWidth, oldHeight );
	}
};
