#ifndef TERROR_UI_STYLE_MANAGER_H
#define TERROR_UI_STYLE_MANAGER_H

#include "filesystem.h"
#include "tier0/platform.h"
#include "vgui/IScheme.h"
#include "vgui/ISurface.h"

class CUiStyleManager
{
public:
	enum UIStyle_t
	{
		UI_L4D1,
		UI_L4D2,
		UI_L4D3,
		UI_ARCADE
	};

	static CUiStyleManager &Get();
	static UIStyle_t DecodeStyleValue( int rawValue );
	static const char *GetStyleRootNameForValue( int rawValue );
	static const char *GetStyleDisplayName( int rawValue );
	static int ParseStyleName( const char *name );

	UIStyle_t GetStyle() const;
	int GetRawStyleValue() const;
	bool IsLegacyStyle() const;
	bool IsStyle( UIStyle_t style ) const;
	const char *GetStyleRootName() const;
	const char *GetSchemeName() const;
	bool HasStyleResources( int rawValue ) const;

	bool IsClassicHudMaterialsActive() const;
	bool UpdateStyleResources( bool reloadMaterials );
	bool ResolveStyleResource( IFileSystem *fs, const char *file, const char *pathID,
	                           char *out, int outSize ) const;
	bool UseClassicSurvivorCards() const;

	void OnStyleChanged();
	void ClearReloadPending();
	bool ConsumeReloadPending();

	vgui::HScheme GetHudScheme( vgui::HScheme fallback ) const;
	vgui::HFont GetHudFont( const char *face, int tall, int weight, int flags );
	int HudPixels( int value ) const;
	const char *GetHudTextFace() const;
	void RegisterHudFonts();
	void ApplyHudFonts( vgui::IScheme *scheme );

private:
	CUiStyleManager();
	CUiStyleManager( const CUiStyleManager & );
	CUiStyleManager &operator=( const CUiStyleManager & );

	char m_classicHudMaterialPath[MAX_PATH];
	bool m_bReloadPending;
	bool m_bHudFontsRegistered;
};

// Compatibility entry points retained for existing HUD consumers.
bool TerrorClassicHudMaterialsActive();
bool UseTerrorClassicSurvivorCards();
vgui::HScheme GetTerrorHudScheme( vgui::HScheme fallback );
vgui::HFont GetTerrorHudFont( const char *face, int tall, int weight, int flags );
int TerrorHudPixels( int value );
const char *GetTerrorHudTextFace();
void RegisterTerrorFonts();
void ApplyTerrorHudFonts( vgui::IScheme *scheme );

#endif // TERROR_UI_STYLE_MANAGER_H
