#include "cbase.h"
#include "itemdescriptionpanel.h"
#include "asw_hud_objective.h"
#include "c_asw_weapon.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

CItemDescriptionPanel::CItemDescriptionPanel(vgui::Panel *pParent, const char *szPanelName ) : BaseClass( pParent, szPanelName )
{
	m_bShowTitle = true;
	m_hWeapon= NULL;

	vgui::HScheme scheme = vgui::scheme()->LoadSchemeFromFile("resource/swarm/SwarmScheme.res", "SwarmScheme");
	SetScheme(scheme);	

	m_pTitleLabelGlow = new vgui::Label( this, "TitleLabelGlow", "" );
	m_pTitleLabel = new vgui::Label( this, "TitleLabel", "" );
	m_pDescriptionLabel = new vgui::Label( this, "DescriptionLabel", "" );
	m_pQualityLabel = new vgui::Label( this, "QualityLabel", "" );

	m_iAnchorX = m_iAnchorY = 0;
	m_iQuality = AE_NORMAL;
}

void CItemDescriptionPanel::UpdateLabels()
{
	if ( !m_hWeapon.Get() )
	{
		m_pTitleLabel->SetText("");
		m_pTitleLabelGlow->SetText("");
		m_pDescriptionLabel->SetText("");
		InvalidateLayout();
		return;
	}

	CScriptCreatedItem *pItem = m_hWeapon->GetAttributeContainer() ? m_hWeapon->GetAttributeContainer()->GetItem() : NULL;
	if ( pItem )
	{
		m_pTitleLabel->SetText(pItem->GetItemName());
		m_pTitleLabelGlow->SetText(pItem->GetItemName());
		m_pDescriptionLabel->SetText(pItem->GetAttributeDescription());
		m_iQuality = pItem->GetItemQuality();

		if ( m_iQuality == AE_COMMON )
		{
			m_pQualityLabel->SetText("#item_common");
		}
		else if ( m_iQuality == AE_RARE )
		{
			m_pQualityLabel->SetText("#item_rare");
		}
		else if ( m_iQuality == AE_UNIQUE )
		{
			m_pQualityLabel->SetText("#item_unique");
		}
	}
	else
	{
		m_pTitleLabel->SetText("");
		m_pTitleLabelGlow->SetText("");
		m_pDescriptionLabel->SetText("");
		m_iQuality = AE_NORMAL;
	}
	m_pTitleLabel->SetVisible( m_bShowTitle );
	m_pTitleLabelGlow->SetVisible( m_bShowTitle );
	m_pQualityLabel->SetVisible( m_iQuality > 0 );
	InvalidateLayout(true, true);
}

void CItemDescriptionPanel::PerformLayout()
{
	BaseClass::PerformLayout();

	// size children to their contents
	m_pTitleLabel->SizeToContents();
	m_pTitleLabel->InvalidateLayout(true);
	m_pTitleLabelGlow->SizeToContents();
	// extend the width of the glow label so the glow doesn't get cut off at the end
	int x, y;
	m_pTitleLabelGlow->GetSize( x, y );
	m_pTitleLabelGlow->SetSize( x + m_iTextInset, y );
	m_pTitleLabelGlow->InvalidateLayout(true);
	m_pDescriptionLabel->SizeToContents();
	m_pDescriptionLabel->InvalidateLayout(true);
	m_pQualityLabel->SizeToContents();
	m_pQualityLabel->InvalidateLayout(true);

	m_pTitleLabel->SetPos( m_iBorder, m_iBorder );
	m_pTitleLabelGlow->SetPos( m_iBorder, m_iBorder );
	
	int cursor_y = m_iBorder;
	int max_wide = m_pDescriptionLabel->GetWide();

	if ( m_bShowTitle )
	{
		cursor_y += m_pTitleLabel->GetTall();
		max_wide = max( max_wide,  m_pTitleLabel->GetWide() );
	}

	if ( m_iQuality > AE_NORMAL )
	{
		m_pQualityLabel->SetPos( m_iBorder, cursor_y );
		cursor_y += m_pQualityLabel->GetTall();		
		max_wide = max( max_wide,  m_pQualityLabel->GetWide() );
	}

	m_pDescriptionLabel->SetPos( m_iBorder, cursor_y );
	cursor_y += m_pDescriptionLabel->GetTall();

	SetSize( ( m_iBorder * 2 ) + max_wide,  cursor_y + m_iBorder );	

	SetPos( m_iAnchorX, m_iAnchorY - GetTall() );
}

void CItemDescriptionPanel::ApplySchemeSettings( vgui::IScheme *scheme )
{
	BaseClass::ApplySchemeSettings( scheme );

	m_pTitleLabel->SetTextInset( m_iTextInset, 0 );
	m_pTitleLabel->SetFgColor(Color(255,255,255,255));
	m_pTitleLabel->SetFont(ASW_GetSmallFont(false));
	m_pTitleLabel->SetContentAlignment( vgui::Label::a_northwest );

	m_pTitleLabelGlow->SetTextInset( m_iTextInset, 0 );
	m_pTitleLabelGlow->SetFgColor(Color(35,214,250,255));
	m_pTitleLabelGlow->SetFont(ASW_GetSmallFont(true));
	m_pTitleLabelGlow->SetContentAlignment( vgui::Label::a_northwest );

	m_pDescriptionLabel->SetFgColor(Color(255,255,255,255));
	m_pDescriptionLabel->SetFont(ASW_GetSmallFont(false));
	m_pDescriptionLabel->SetContentAlignment( vgui::Label::a_northwest );

	m_pQualityLabel->SetFont(ASW_GetSmallFont(false));
	m_pQualityLabel->SetContentAlignment( vgui::Label::a_northwest );

	switch ( m_iQuality )
	{
	case AE_COMMON: m_pQualityLabel->SetFgColor(Color(35,214,250,255)); break;
	case AE_RARE: m_pQualityLabel->SetFgColor(Color(0,255,0,255)); break;
	case AE_UNIQUE: m_pQualityLabel->SetFgColor(Color(255,255,0,255)); break;
	default: m_pQualityLabel->SetFgColor(Color(255,255,255,255)); break;
	}

	SetPaintBackgroundEnabled( true );
	SetPaintBackgroundType( 2 );
	SetBgColor( Color( 0, 0, 0, 192 ) );
}

void CItemDescriptionPanel::SetWeapon( C_ASW_Weapon* pWeapon )
{
	if ( m_hWeapon.Get() != pWeapon )
	{
		m_hWeapon = pWeapon;
		UpdateLabels();
	}
}

void CItemDescriptionPanel::SetShowTitle( bool bShowTitle )
{
	if ( m_bShowTitle != bShowTitle )
	{
		m_bShowTitle = bShowTitle;
		UpdateLabels();
	}
}

void CItemDescriptionPanel::SetAnchor( int x, int y )
{
	m_iAnchorX = x;
	m_iAnchorY = y;

	InvalidateLayout();
}