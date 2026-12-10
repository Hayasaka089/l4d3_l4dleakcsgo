#ifndef VADVANCEDGAMESETTINGS_H
#define VADVANCEDGAMESETTINGS_H
#pragma once
#include "l4d360ui.h"

namespace vgui { class ComboBox; class TextEntry; }

namespace L4D360UI
{
class AdvancedGameSettings : public CL4DFrame
{
	DECLARE_CLASS_SIMPLE( AdvancedGameSettings, CL4DFrame );

  public:
	AdvancedGameSettings( vgui::Panel *parent, const char *panelName );
	void SetDataSettings( KeyValues *settings ) OVERRIDE;
	void Activate() OVERRIDE;

	void OnClose() OVERRIDE;

  private:
	void RestoreDefaults();
	void RefreshOfflineSettings();
	void ChangePage( int direction );
	void ShowPresets( bool show );
	void RefreshPresetList( const char *selectName = NULL );
	void SavePreset();
	void ApplyPreset();
	void SetPresetStatus( const char *token );
	const char *ApplyMatchValues( KeyValues *values );
	vgui::ComboBox *m_pPresetList;
	vgui::TextEntry *m_pPresetName;
	bool m_bShowPresets = false;
	KeyValues *m_pOfflineSettings;
	int m_nCategory;
	int m_nOptionPage = 0;
	int m_nOptionPageCount = 1;
	bool m_bSearchFilterMode;
	char m_CachedMode[64];
	bool m_bCampaignMode;
	int m_nTeamSlotMaximum;
	int GetEnvironmentPresetMask( KeyValues *settings );
	char m_environmentMap[MAX_PATH];
	int m_environmentMask;

  protected:
	void ApplySchemeSettings( vgui::IScheme *scheme ) OVERRIDE;
	void PaintBackground() OVERRIDE;
	void OnThink() OVERRIDE;
	void OnCommand( const char *command ) OVERRIDE;
	void OnKeyCodePressed( vgui::KeyCode code ) OVERRIDE;
};
}
#endif
