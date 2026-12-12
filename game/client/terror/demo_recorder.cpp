#include "cbase.h"
#include "demo_recorder.h"
#include "cdll_client_int.h"
#include "filesystem.h"
#include "fmtstr.h"
#include "igamesystem.h"
#include "materialsystem/imaterialsystem.h"
#include "bitmap/tgawriter.h"
#include "tier1/utlbuffer.h"
#include "iviewrender.h"
#include <time.h>
#include "tier0/memdbgon.h"

static ConVar cl_recorddemo_auto( "cl_recorddemo_auto", "1", FCVAR_ARCHIVE | FCVAR_RELEASE,
                                  "Automatically record each map to demos with a dated filename." );

namespace
{
// Restrict file-derived console arguments to a single safe basename.
bool SafeDemoName( const char *name )
{
	if ( !name || !*name )
		return false;
	for ( const unsigned char *p = (const unsigned char *)name; *p; ++p )
		if ( !( ( *p >= 'a' && *p <= 'z' ) || ( *p >= 'A' && *p <= 'Z' ) || ( *p >= '0' && *p <= '9' ) ||
		        *p == '_' || *p == '-' || *p == '.' ) )
			return false;
	return !strstr( name, ".." );
}

class DemoAutoRecorder : public CAutoGameSystemPerFrame
{
	bool m_bAttempted;
	bool m_bPlaybackPreview;
	double m_flReadyAt;
	double m_flCaptureAt;
	char m_szRecording[MAX_PATH];

  public:
	DemoAutoRecorder()
	    : CAutoGameSystemPerFrame( "DemoAutoRecorder" ), m_bAttempted( true ), m_bPlaybackPreview( false ),
	      m_flReadyAt( 0 ), m_flCaptureAt( 0 )
	{
		m_szRecording[0] = 0;
	}

	void LevelInitPostEntity() OVERRIDE
	{
		m_bAttempted = false;
		m_flReadyAt = Plat_FloatTime();
		if ( m_bPlaybackPreview && engine->IsPlayingDemo() )
			m_flCaptureAt = m_flReadyAt;
		else
		{
			m_bPlaybackPreview = false;
			m_flCaptureAt = 0;
		}
	}

	void LevelShutdownPreEntity() OVERRIDE
	{
		m_bAttempted = true;
		m_flCaptureAt = 0;
	}

	void Update( float ) OVERRIDE
	{
		if ( !engine->IsInGame() || engine->IsLevelMainMenuBackground() ||
		     engine->IsDrawingLoadingImage() || engine->IsPlayingDemo() )
			return;
		const double now = Plat_FloatTime();
		if ( m_bAttempted || now < m_flReadyAt || !cl_recorddemo_auto.GetBool() )
			return;
		m_bAttempted = true; // Never restart a recording stopped manually during this map.
		if ( engine->IsRecordingDemo() )
			return;
		g_pFullFileSystem->CreateDirHierarchy( "demos", "MOD" );
		time_t stamp = time( NULL );
		struct tm localTime;
		if ( localtime_s( &localTime, &stamp ) != 0 )
			return;
		char date[40];
		strftime( date, sizeof( date ), "%Y-%m-%d_%H-%M-%S", &localTime );
		char map[80];
		Q_FileBase( engine->GetLevelName(), map, sizeof( map ) );
		if ( !SafeDemoName( map ) )
			Q_strncpy( map, "map", sizeof( map ) );
		bool available = false;
		for ( int suffix = 0; suffix < 10000; ++suffix )
		{
			Q_snprintf( m_szRecording, sizeof( m_szRecording ), "demos/%s_%s_%02d", date, map, suffix );
			if ( !g_pFullFileSystem->FileExists( CFmtStr( "%s.dem", m_szRecording ), "MOD" ) )
			{
				available = true;
				break;
			}
		}
		if ( !available )
			return;
		engine->ClientCmd_Unrestricted( CFmtStr( "record \"%s\"", m_szRecording ) );
		m_flCaptureAt = now + 4;
	}

	void PostRender() OVERRIDE
	{
		if ( !m_flCaptureAt || Plat_FloatTime() < m_flCaptureAt || !engine->IsInGame() ||
		     ( engine->IsPlayingDemo() && !m_bPlaybackPreview ) || engine->IsDrawingLoadingImage() )
			return;
		if ( !engine->IsRecordingDemo() && !m_bPlaybackPreview )
		{
			m_flCaptureAt = 0;
			return;
		}

		// PostRender can also run for secondary views. Wait for the full game view.
		CMatRenderContextPtr context( materials );
		int x, y, width, height;
		context->GetViewport( x, y, width, height );
		if ( x != 0 || y != 0 || width < 320 || height < 180 || width > 8192 || height > 8192 )
			return;

		// Read the completed scene; do not recursively render a savegame screenshot.
		CUtlVector<unsigned char> pixels;
		pixels.SetCount( width * height * 3 );
		context->ReadPixels( x, y, width, height, pixels.Base(), IMAGE_FORMAT_RGB888 );
		const int previewWidth = 320;
		const int previewHeight = 180;
		CUtlVector<unsigned char> preview;
		preview.SetCount( previewWidth * previewHeight * 3 );
		// Center-crop to 16:9 before downsampling, including non-widescreen games.
		const int cropWidth = MIN( width, height * 16 / 9 );
		const int cropHeight = MIN( height, width * 9 / 16 );
		for ( int row = 0; row < previewHeight; ++row )
		{
			const int sourceY = ( height - cropHeight ) / 2 + row * cropHeight / previewHeight;
			for ( int column = 0; column < previewWidth; ++column )
			{
				const int sourceX = ( width - cropWidth ) / 2 + column * cropWidth / previewWidth;
				Q_memcpy( &preview[( row * previewWidth + column ) * 3],
				          &pixels[( sourceY * width + sourceX ) * 3], 3 );
			}
		}

		CUtlBuffer image;
		if ( !TGAWriter::WriteToBuffer( preview.Base(), image, previewWidth, previewHeight,
		                                IMAGE_FORMAT_RGB888, IMAGE_FORMAT_RGB888 ) )
		{
			m_flCaptureAt = Plat_FloatTime() + 2.0;
			return;
		}

		const CFmtStr filename( "%s.tga", m_szRecording );
		g_pFullFileSystem->CreateDirHierarchy( "demos", "MOD" );
		if ( !g_pFullFileSystem->WriteFile( filename, "MOD", image ) )
		{
			Warning( "Could not write demo preview %s; retrying.\n", filename.String() );
			m_flCaptureAt = Plat_FloatTime() + 2.0;
			return;
		}
		ConMsg( "Demo preview saved to %s\n", filename.String() );
		m_flCaptureAt = 0;
		m_bPlaybackPreview = false;
	}

	void RequestPlaybackPreview( const char *basename )
	{
		if ( !SafeDemoName( basename ) )
			return;
		const CFmtStr preview( "demos/%s.tga", basename );
		if ( g_pFullFileSystem->FileExists( preview, "MOD" ) )
			return;
		Q_snprintf( m_szRecording, sizeof( m_szRecording ), "demos/%s", basename );
		m_bPlaybackPreview = true;
	}

} g_DemoAutoRecorder;

} // namespace

bool IsDemoAutoRecordEnabled()
{
	return cl_recorddemo_auto.GetBool();
}

void SetDemoAutoRecordEnabled( bool enabled )
{
	cl_recorddemo_auto.SetValue( enabled );
}

void RequestDemoPlaybackPreview( const char *basename )
{
	g_DemoAutoRecorder.RequestPlaybackPreview( basename );
}
