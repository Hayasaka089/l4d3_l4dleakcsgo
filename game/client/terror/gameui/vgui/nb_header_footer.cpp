#include "cbase.h"
#include "nb_header_footer.h"
#include "vgui_controls/Label.h"
#include "vgui_controls/ImagePanel.h"
#include <vgui/ISurface.h>
#include "VGUIMatSurface/IMatSystemSurface.h"
#include "video/ivideoservices.h"
#include "ienginevgui.h"
#include "filesystem.h"
#include "materialsystem/imaterialsystem.h"
#include "../video_services/ffmpeg_video_services.h"
#include "../mod/basemodpanel.h"

extern IMaterialSystem *g_pMaterialSystem;

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

using namespace vgui;

namespace
{
static const char *kMainMenuBackgroundMovies[] = {
    "media/l4d2_background01.bik", "media/l4d2_background02.bik", "media/l4d2_background03.bik",
    "media/l4d2_background04.bik", "media/l4d2_background05.bik",
};

static const char *kStaticFallbackMaterials[] = {
    "console/background01_widescreen", "console/background02_widescreen", "console/background03_widescreen",
    "console/background04_widescreen", "console/background05_widescreen",
};

static int g_nCampaignIndex = 0;
}

CBackgroundMovie *g_pBackgroundMovie = NULL;

CBackgroundMovie *BackgroundMovie()
{
	if ( !g_pBackgroundMovie )
	{
		g_pBackgroundMovie = new CBackgroundMovie();
	}
	return g_pBackgroundMovie;
}

void BackgroundMovie_SetForCampaign( int nCampaign )
{
	if ( nCampaign < 0 || nCampaign > 4 )
		nCampaign = 0;
	if ( g_nCampaignIndex == nCampaign )
		return;
	g_nCampaignIndex = nCampaign;

	// Force reload with the new campaign's movie
	if ( g_pBackgroundMovie )
	{
		g_pBackgroundMovie->ClearCurrentMovie();
		g_pBackgroundMovie->Update();
	}
}

CBackgroundMovie::CBackgroundMovie()
{
	m_pMaterial = nullptr;
	m_nTextureID = -1;
	m_szCurrentMovie[0] = 0;
	m_nLastGameState = -1;
	m_flMaxU = m_flMaxV = 1.0f;
	m_flAspectRatio = 16.0f / 9.0f;
	m_pStaticMaterial = nullptr;
	m_flNextMovieRetryTime = 0.0;
}

void BackgroundMovie_Shutdown()
{
	if ( g_pBackgroundMovie )
	{
		delete g_pBackgroundMovie;
		g_pBackgroundMovie = NULL;
	}
}

CBackgroundMovie::~CBackgroundMovie()
{
	ClearCurrentMovie();
}

void CBackgroundMovie::SetStaticFallback()
{
	if ( !m_pStaticMaterial && g_pMaterialSystem )
	{
		const char *pFallback = kStaticFallbackMaterials[g_nCampaignIndex];
		m_pStaticMaterial = g_pMaterialSystem->FindMaterial( pFallback, "UI", true );

		if ( m_pStaticMaterial && !m_pStaticMaterial->IsErrorMaterial() )
		{
			m_flMaxU = 1.0f;
			m_flMaxV = 1.0f;
			m_flAspectRatio = 16.0f / 9.0f;
		}
		else
		{
			m_pStaticMaterial = nullptr;
		}
	}
}

void CBackgroundMovie::SetCurrentMovie( const char *szFilename )
{
	if ( !m_pMaterial || Q_strcmp( m_szCurrentMovie, szFilename ) )
	{
		ClearCurrentMovie();

		IVideoServices *pVideo = g_pVideo;
		if ( pVideo )
		{
			char szMaterialName[MAX_PATH];
			static int g_nGlobalAVIAllocationCount = 0;
			Q_snprintf( szMaterialName, sizeof( szMaterialName ), "BackgroundAVIMaterial%i",
			            g_nGlobalAVIAllocationCount++ );

			m_pMaterial = pVideo->CreateVideoMaterial( szMaterialName, szFilename, "GAME",
				                                           VideoPlaybackFlags::NO_AUDIO,
			                                           VideoSystem::DETERMINE_FROM_FILE_EXTENSION, false );
		}

		if ( m_pMaterial )
		{
			m_pMaterial->SetLooping( true );

			Q_snprintf( m_szCurrentMovie, sizeof( m_szCurrentMovie ), "%s", szFilename );

			m_pMaterial->GetVideoTexCoordRange( &m_flMaxU, &m_flMaxV );
			int iVidW, iVidH;
			m_pMaterial->GetVideoImageSize( &iVidW, &iVidH );
			m_flAspectRatio = iVidH > 0 ? iVidW / (float)iVidH : 16.0f / 9.0f;
		}
		else
		{
			SetStaticFallback();
			m_flNextMovieRetryTime = Plat_FloatTime() + 5.0;
			Q_snprintf( m_szCurrentMovie, sizeof( m_szCurrentMovie ), "%s", szFilename );
		}
	}
}

void CBackgroundMovie::ClearCurrentMovie()
{
	if ( m_nTextureID >= 0 && vgui::surface() )
		vgui::surface()->DestroyTextureID( m_nTextureID );
	m_nTextureID = -1;

	if ( m_pMaterial != nullptr )
	{
		if ( g_pVideo )
		{
			g_pVideo->DestroyVideoMaterial( m_pMaterial );
		}

		m_pMaterial = nullptr;
	}

	m_pStaticMaterial = nullptr;
	m_flMaxU = m_flMaxV = 1.0f;
	m_flAspectRatio = 16.0f / 9.0f;
	m_nLastGameState = -1;
	m_szCurrentMovie[0] = 0;
	m_flNextMovieRetryTime = 0.0;
}

int CBackgroundMovie::SetTextureMaterial()
{
	if ( m_pMaterial != nullptr )
	{
		CFFmpegVideoMaterial *pFFMat = static_cast<CFFmpegVideoMaterial *>( m_pMaterial );
		int texID = pFFMat->GetVGuiTextureID();
		if ( texID >= 0 )
		{
			m_pMaterial->GetVideoTexCoordRange( &m_flMaxU, &m_flMaxV );
			vgui::surface()->DrawSetTexture( texID );
			return texID;
		}
	}

	if ( m_pStaticMaterial != nullptr )
	{
		if ( m_nTextureID == -1 )
		{
			m_nTextureID = vgui::surface()->CreateNewTextureID();
		}

		g_pMatSystemSurface->DrawSetTextureMaterial( m_nTextureID, m_pStaticMaterial );
		vgui::surface()->DrawSetTexture( m_nTextureID );
		return m_nTextureID;
	}

	return -1;
}

void CBackgroundMovie::Update()
{
	auto *panel = BaseModUI::CBaseModPanel::GetSingletonPtr();
	// A loaded 3D menu map owns the background just like a gameplay map.
	// This also protects every header/footer movie consumer from stale frames.
	const bool bInMap = engine && ( engine->IsInGame() || engine->IsLevelMainMenuBackground() );
	if ( bInMap || ( panel && panel->IsLevelLoading() ) )
	{
		ClearCurrentMovie();
		return;
	}

	const char *szMovie = kMainMenuBackgroundMovies[g_nCampaignIndex];

	if ( m_nLastGameState != 0 || ( !m_pMaterial && Plat_FloatTime() >= m_flNextMovieRetryTime ) )
	{
		SetCurrentMovie( szMovie );
		m_nLastGameState = 0;
	}

	if ( m_pMaterial )
	{
		if ( !m_pMaterial->Update() )
		{
			ClearCurrentMovie();
			SetStaticFallback();
			m_nLastGameState = 0;
			m_flNextMovieRetryTime = Plat_FloatTime() + 5.0;
		}
	}
}

// ======================================

CNB_Header_Footer::CNB_Header_Footer( vgui::Panel *parent, const char *name ) : BaseClass( parent, name )
{
	// == MANAGED_MEMBER_CREATION_START: Do not edit by hand ==
	m_pBackground = new vgui::Panel( this, "Background" );
	m_pBackgroundImage = new vgui::ImagePanel( this, "BackgroundImage" );
	m_pTitle = new vgui::Label( this, "Title", "" );
	m_pBottomBar = new vgui::Panel( this, "BottomBar" );
	m_pBottomBarLine = new vgui::Panel( this, "BottomBarLine" );
	m_pTopBar = new vgui::Panel( this, "TopBar" );
	m_pTopBarLine = new vgui::Panel( this, "TopBarLine" );
	// == MANAGED_MEMBER_CREATION_END ==
	m_pGradientBar = new CNB_Gradient_Bar( this, "GradientBar" );
	m_pGradientBar->SetZPos( 2 );

	m_bHeaderEnabled = true;
	m_bFooterEnabled = true;
	m_bMovieEnabled = true;
	m_bGradientBarEnabled = 0;
	m_nTitleStyle = NB_TITLE_MEDIUM;
	m_nBackgroundStyle = NB_BACKGROUND_TRANSPARENT_BLUE;
	m_nGradientBarY = 0;
	m_nGradientBarHeight = 480;
}

CNB_Header_Footer::~CNB_Header_Footer() {}

ConVar asw_background_color( "asw_background_color", "16 32 46 128", FCVAR_NONE,
                             "Color of background tinting in briefing screens" );

void CNB_Header_Footer::ApplySchemeSettings( vgui::IScheme *pScheme )
{
	BaseClass::ApplySchemeSettings( pScheme );

	if ( g_pFullFileSystem->FileExists( "resource/ui/nb_header_footer.res" ) )
	{
		LoadControlSettings( "resource/ui/nb_header_footer.res" );
	}

	// TODO: Different image in widescreen to avoid stretching
	// this image is no longer used
	//m_pBackgroundImage->SetImage( "lobby/swarm_background01" );

	switch ( m_nTitleStyle )
	{
	case NB_TITLE_BRIGHT:
		m_pTitle->SetFgColor( Color( 255, 255, 255, 255 ) );
		break;
	case NB_TITLE_MEDIUM:
		m_pTitle->SetFgColor( Color( 47, 79, 111, 255 ) );
		break;
	}

	switch ( m_nBackgroundStyle )
	{
	case NB_BACKGROUND_DARK:
	{
		m_pBackground->SetVisible( true );
		m_pBackgroundImage->SetVisible( false );
		m_pBackground->SetBgColor( Color( 0, 0, 0, 230 ) );
		break;
	}
	case NB_BACKGROUND_TRANSPARENT_BLUE:
	{
		m_pBackground->SetVisible( true );
		m_pBackgroundImage->SetVisible( false );
		color32 asw_color{ 0, 0, 0, 0 };
		V_StringToColor32( &asw_color, asw_background_color.GetString() );
		m_pBackground->SetBgColor( Color( asw_color.r, asw_color.g, asw_color.b, asw_color.a ) );
		break;
	}
	case NB_BACKGROUND_TRANSPARENT_RED:
	{
		m_pBackground->SetVisible( true );
		m_pBackgroundImage->SetVisible( false );
		m_pBackground->SetBgColor( Color( 128, 0, 0, 128 ) );
		break;
	}
	case NB_BACKGROUND_BLUE:
	{
		m_pBackground->SetVisible( true );
		m_pBackgroundImage->SetVisible( false );
		m_pBackground->SetBgColor( Color( 43, 43, 43, 230 ) );
		break;
	}
	case NB_BACKGROUND_IMAGE:
	{
		m_pBackground->SetVisible( false );
		m_pBackgroundImage->SetVisible( true );
		break;
	}

	case NB_BACKGROUND_NONE:
	{
		m_pBackground->SetVisible( false );
		m_pBackgroundImage->SetVisible( false );
	}
	}

	m_pTopBar->SetVisible( m_bHeaderEnabled );
	m_pTopBarLine->SetVisible( m_bHeaderEnabled );
	m_pBottomBar->SetVisible( m_bFooterEnabled );
	m_pBottomBarLine->SetVisible( m_bFooterEnabled );
	m_pGradientBar->SetVisible( m_bGradientBarEnabled );
}

void CNB_Header_Footer::PerformLayout()
{
	BaseClass::PerformLayout();

	m_pGradientBar->SetBounds( 0, YRES( m_nGradientBarY ), ScreenWidth(), YRES( m_nGradientBarHeight ) );
}

void CNB_Header_Footer::OnThink()
{
	BaseClass::OnThink();
}

void CNB_Header_Footer::SetTitle( const char *pszTitle )
{
	m_pTitle->SetText( pszTitle );
}

void CNB_Header_Footer::SetTitle( wchar_t *pwszTitle )
{
	m_pTitle->SetText( pwszTitle );
}

void CNB_Header_Footer::SetHeaderEnabled( bool bEnabled )
{
	m_pTopBar->SetVisible( bEnabled );
	m_pTopBarLine->SetVisible( bEnabled );
	m_bHeaderEnabled = bEnabled;
}

void CNB_Header_Footer::SetFooterEnabled( bool bEnabled )
{
	m_pBottomBar->SetVisible( bEnabled );
	m_pBottomBarLine->SetVisible( bEnabled );
	m_bFooterEnabled = bEnabled;
}

void CNB_Header_Footer::SetGradientBarEnabled( bool bEnabled )
{
	m_pGradientBar->SetVisible( bEnabled );
	m_bGradientBarEnabled = bEnabled;
}

void CNB_Header_Footer::SetGradientBarPos( int nY, int nHeight )
{
	m_nGradientBarY = nY;
	m_nGradientBarHeight = nHeight;
	m_pGradientBar->SetBounds( 0, YRES( m_nGradientBarY ), ScreenWidth(), YRES( m_nGradientBarHeight ) );
}

void CNB_Header_Footer::SetTitleStyle( NB_Title_Style nTitleStyle )
{
	m_nTitleStyle = nTitleStyle;
	InvalidateLayout( false, true );
}

void CNB_Header_Footer::SetBackgroundStyle( NB_Background_Style nBackgroundStyle )
{
	m_nBackgroundStyle = nBackgroundStyle;
	InvalidateLayout( false, true );
}

void CNB_Header_Footer::SetMovieEnabled( bool bMovieEnabled )
{
	m_bMovieEnabled = bMovieEnabled;
	InvalidateLayout( false, true );
}

void CNB_Header_Footer::PaintBackground()
{

	BaseClass::PaintBackground();


	if ( m_bMovieEnabled && BackgroundMovie() )
	{
		BackgroundMovie()->Update();
		if ( BackgroundMovie()->SetTextureMaterial() != -1 )
		{
			surface()->DrawSetColor( 255, 255, 255, 255 );
			int w, h;
			GetSize( w, h );
			const float aspect = MAX( 0.01f, BackgroundMovie()->AspectRatio() );
			const int drawWide = MAX( w, (int)ceilf( h * aspect ) );
			const int drawTall = MAX( h, (int)ceilf( w / aspect ) );
			const int x = ( w - drawWide ) / 2;
			const int y = ( h - drawTall ) / 2;
			surface()->DrawTexturedSubRect( x, y, x + drawWide, y + drawTall, 0, 0, BackgroundMovie()->MaxU(),
			                                BackgroundMovie()->MaxV() );
		}
	}


	// test of gradient header/footer
	/*
	int nScreenWidth = GetWide();
	int nScreenHeight = GetTall();
	int iHalfWide = nScreenWidth * 0.5f;
	int nBarHeight = YRES( 22 );

	//surface()->DrawSetColor( Color( 43, 43, 43, 230 ) );
	surface()->DrawSetColor( Color( 0, 0, 0, 230 ) );
	surface()->DrawFilledRect( 0, 0, nScreenWidth, nScreenHeight );

	if ( m_bHeaderEnabled )
	{
		surface()->DrawSetColor( Color( 43, 43, 43, 255 ) );
		surface()->DrawFilledRect( 0, 0, nScreenWidth, nBarHeight );

		surface()->DrawSetColor( Color( 35, 61, 87, 255 ) );
		surface()->DrawFilledRectFade( iHalfWide, 0, iHalfWide + YRES( 320 ), nBarHeight, 255, 0, true );
		surface()->DrawFilledRectFade( iHalfWide - YRES( 320 ), 0, iHalfWide, nBarHeight, 0, 255, true );
	}

	if ( m_bFooterEnabled )
	{
		surface()->DrawSetColor( Color( 43, 43, 43, 255 ) );
		surface()->DrawFilledRect( 0, nScreenHeight - nBarHeight, nScreenWidth, nScreenHeight );

		surface()->DrawSetColor( Color( 35, 61, 87, 255 ) );
		surface()->DrawFilledRectFade( iHalfWide, nScreenHeight - nBarHeight, iHalfWide + YRES( 320 ), nScreenHeight, 255, 0, true );
		surface()->DrawFilledRectFade( iHalfWide - YRES( 320 ), nScreenHeight - nBarHeight, iHalfWide, nScreenHeight, 0, 255, true );
	}
	*/
}

// =================

CNB_Gradient_Bar::CNB_Gradient_Bar( vgui::Panel *parent, const char *name ) : BaseClass( parent, name ) {}

void CNB_Gradient_Bar::PaintBackground()
{
	int wide, tall;
	GetSize( wide, tall );

	int y = 0;
	int iHalfWide = wide * 0.5f;

	float flAlpha = 200.0f / 255.0f;

	// fill bar background
	vgui::surface()->DrawSetColor( Color( 0, 0, 0, 255 * flAlpha ) );
	vgui::surface()->DrawFilledRect( 0, y, wide, y + tall );

	vgui::surface()->DrawSetColor( Color( 43, 43, 43, 255 * flAlpha ) );

	int nBarPosY = y + YRES( 4 );
	int nBarHeight = tall - YRES( 8 );
	vgui::surface()->DrawFilledRectFade( iHalfWide, nBarPosY, wide, nBarPosY + nBarHeight, 255, 0, true );
	vgui::surface()->DrawFilledRectFade( 0, nBarPosY, iHalfWide, nBarPosY + nBarHeight, 0, 255, true );
	// draw highlights
	nBarHeight = YRES( 2 );
	nBarPosY = y;
	vgui::surface()->DrawSetColor( Color( 128, 128, 128, 255 * flAlpha ) );
	vgui::surface()->DrawFilledRectFade( iHalfWide, nBarPosY, wide, nBarPosY + nBarHeight, 255, 0, true );
	vgui::surface()->DrawFilledRectFade( 0, nBarPosY, iHalfWide, nBarPosY + nBarHeight, 0, 255, true );

	nBarPosY = y + tall - YRES( 2 );
	vgui::surface()->DrawFilledRectFade( iHalfWide, nBarPosY, wide, nBarPosY + nBarHeight, 255, 0, true );
	vgui::surface()->DrawFilledRectFade( 0, nBarPosY, iHalfWide, nBarPosY + nBarHeight, 0, 255, true );
}
