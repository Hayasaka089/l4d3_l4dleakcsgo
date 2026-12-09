// Native ClientScheme font families, using the existing unencrypted TTF assets.
#ifndef TERROR_HUD_FONTS_H
#define TERROR_HUD_FONTS_H
#include "vgui/IScheme.h"
#include "vgui/ISurface.h"
#include "vgui_controls/Controls.h"
#include "utlvector.h"
#include "filesystem.h"
#include "tier1/convar.h"

extern ConVar ui_style_l4d;

// GetScheme returns the default handle for an unknown tag. Do not mistake
// that fallback for a successfully mounted classic scheme.
inline vgui::HScheme GetTerrorHudScheme( vgui::HScheme fallback )
{
	const int style = ui_style_l4d.GetInt();
	const char *tag = style == 1 ? "TerrorClassicHudScheme" : style == 2 ? "TerrorL4D2HudScheme" : NULL;
	if ( tag )
	{
		const vgui::HScheme native = vgui::scheme()->GetScheme( tag );
		if ( native && native != vgui::scheme()->GetDefaultScheme() )
			return native;
	}
	return fallback;
}

// HUD controls can inherit a different scheme from the viewport. Give these
// controls their own font handles instead of mutating a scheme's Default font.
inline vgui::HFont GetTerrorHudFont( const char *face, int tall, int weight, int flags )
{
	if ( ui_style_l4d.GetInt() == 1 && !Q_stricmp( face, "Stubble bold" ) )
		face = "Trade Gothic Bold";
	struct Font
	{
		char face[64];
		int tall, weight, flags;
		vgui::HFont handle;
	};
	static CUtlVector<Font> fonts;
	tall = MAX( 1, tall );
	for ( int i = 0; i < fonts.Count(); ++i )
		if ( !Q_stricmp( fonts[i].face, face ) && fonts[i].tall == tall && fonts[i].weight == weight &&
		     fonts[i].flags == flags )
			return fonts[i].handle;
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

inline int TerrorHudPixels( int value )
{
	return MAX( 1, vgui::scheme()->GetProportionalScaledValue( value ) );
}

inline const char *GetTerrorHudTextFace()
{
	int width, height;
	vgui::surface()->GetScreenSize( width, height );
	return height >= 720 && ui_style_l4d.GetInt() != 1 ? "Stubble bold" : "Trade Gothic Bold";
}

inline void RegisterTerrorFonts()
{
	struct FontFile
	{
		const char *face, *path;
	};
	const FontFile files[] = {
	    { "Trade Gothic", "resource/tg.ttf" },           { "Trade Gothic Bold", "resource/tgb.ttf" },
	    { "Stubble bold", "resource/stubble-bold.ttf" }, { "Future Rot", "resource/futurot.ttf" },
	    { "ToolBox", "resource/toolbox.ttf" },           { "HalfLife2", "resource/halflife2.ttf" } };
	for ( int i = 0; i < ARRAYSIZE( files ); ++i )
	{
		char path[MAX_PATH];
		Q_strncpy( path, files[i].path, sizeof( path ) );
		// Retail Steam installs ship VFONT1; the engine decodes it in memory.
		if ( !filesystem->FileExists( path, "GAME" ) )
			Q_SetExtension( path, ".vfont", sizeof( path ) );
		if ( !vgui::surface()->AddCustomFontFile( path ) )
			Warning( "Unable to load Terror font %s\n", path );
	}
}

inline void ApplyTerrorHudFonts( vgui::IScheme *scheme )
{
	if ( !scheme )
		return;
	RegisterTerrorFonts();
	// The imported classic aliases already specify their exact retail glyph
	// sets, including regular Trade Gothic and the original symbol fonts.
	if ( ui_style_l4d.GetInt() == 1 || ui_style_l4d.GetInt() == 2 )
		return; // Authored retail aliases must not be rebound by the port.
	struct Binding
	{
		const char *alias;
		bool useLowResolutionFace;
		int weight, flags;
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
	    { "Credits", false, 400, FONTFLAG_ANTIALIAS | FONTFLAG_ADDITIVE },
	};
	// Symbol aliases must keep their authored family (comma is the health cross).
	const char *icons[] = { "L4D_Icons", "L4D_Icons_medium", "L4D_Icons_large" };
	for ( int i = 0; i < ARRAYSIZE( icons ); ++i )
		for ( int proportional = 0; proportional < 2; ++proportional )
		{
			vgui::HFont font = scheme->GetFont( icons[i], proportional != 0 );
			const char *name = font ? scheme->GetFontName( font ) : NULL;
			if ( !name || Q_strnicmp( name, icons[i], Q_strlen( icons[i] ) ) != 0 )
				continue;
			int tall = vgui::surface()->GetFontTall( font );
			if ( tall > 0 )
				vgui::surface()->SetFontGlyphSet( font, "ToolBox", tall, 400, 0, 0,
				                                  FONTFLAG_ANTIALIAS | FONTFLAG_ADDITIVE );
		}
	int width, height;
	vgui::surface()->GetScreenSize( width, height );
	// L4D2 switches the narrow HUD face at its high-definition resolution tier.
	const bool highDefinition = height >= 720;
	for ( int i = 0; i < ARRAYSIZE( bindings ); ++i )
	{
		const Binding &binding = bindings[i];
		const char *face =
		    !highDefinition && binding.useLowResolutionFace ? "Trade Gothic Bold" : "Stubble bold";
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
			int tall = vgui::surface()->GetFontTall( font );
			if ( tall > 0 &&
			     !vgui::surface()->SetFontGlyphSet( font, face, tall, binding.weight, 0, 0, binding.flags ) )
				Warning( "Unable to bind Terror HUD font %s to %s\n", binding.alias, face );
		}
	}
}
#endif
