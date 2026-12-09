//========= Copyright © 1996-2005, Valve Corporation, All rights reserved. ============//
//
// Purpose: TrackIR handling function
//
// $Workfile:     $
// $Date:         $
// $NoKeywords: $
//=============================================================================//
#if !defined( _X360 )
#include "winlite.h"
#endif

#include "string_t.h"

// These two have to be included very early
#include <predictableid.h>
#include <predictable_entity.h>

#include "cdll_util.h"
#include <util_shared.h>
#include "vphysics_interface.h"
#include <icvar.h>
#include <baseentity_shared.h>
#include "basehandle.h"
#include "ehandle.h"
#include "utlvector.h"
#include "cdll_client_int.h"
#include "kbutton.h"
#include "usercmd.h"
#include "iclientvehicle.h"
#include "input.h"
#include "iviewrender.h"
#include "convar.h"
#include "hud.h"
#include "vgui/isurface.h"
#include "vgui_controls/controls.h"
#include "vgui/cursor.h"
#include "tier0/icommandline.h"
#include "inputsystem/iinputsystem.h"
#include "inputsystem/buttoncode.h"
#include "math.h"
#include "tier1/convar_serverbounded.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

#if defined(WIN32) && !defined( _X360 )
#include "npsclient.h"

#if defined( TERROR ) && defined( _WIN64 )
// Native x64 client for the NaturalPoint SDK. The retail npsclient.lib is x86.
// Preserve the retail NPS_Init sequence (profile 0x1E7E, six-axis mask 0x77)
// and use the installed provider, not a synthetic TrackIR data source.
namespace
{
	struct TrackIRSignature
	{
		char dll[200];
		char app[200];
	};

	static_assert( sizeof( TRACKIRDATA ) == 68, "TrackIR SDK packet ABI" );
	static_assert( sizeof( TrackIRSignature ) == 400, "TrackIR SDK signature ABI" );

	typedef NPRESULT (__stdcall *NPWindowFn)( HWND );
	typedef NPRESULT (__stdcall *NPNoArgFn)( void );
	typedef NPRESULT (__stdcall *NPWordFn)( unsigned short );
	typedef NPRESULT (__stdcall *NPVersionFn)( unsigned short * );
	typedef NPRESULT (__stdcall *NPSignatureFn)( TrackIRSignature * );

	struct TrackIRProvider
	{
		HMODULE module;
		NPWindowFn registerWindow;
		NPNoArgFn unregisterWindow;
		NPVersionFn queryVersion;
		NPWordFn requestData;
		NPWordFn registerProfile;
		NPNoArgFn stopCursor;
		NPNoArgFn startTransmission;
		NPNoArgFn stopTransmission;
		PF_NPS_GETDATA getData;
		bool registered;
		bool transmitting;
	};

	TrackIRProvider g_TrackIRProvider = {};
	HWND g_hTrackIRWindow = NULL;

	HMODULE LoadTrackIRProvider()
	{
		const wchar_t *keyName = L"Software\\NaturalPoint\\NATURALPOINT\\NPClient Location";
		const REGSAM views[] = { KEY_WOW64_64KEY, KEY_WOW64_32KEY };
		for ( unsigned int i = 0; i < sizeof( views ) / sizeof( views[0] ); ++i )
		{
			HKEY key = NULL;
			if ( RegOpenKeyExW( HKEY_CURRENT_USER, keyName, 0, KEY_QUERY_VALUE | views[i], &key ) != ERROR_SUCCESS )
				continue;

			wchar_t path[1024] = {};
			DWORD bytes = sizeof( path );
			DWORD type = 0;
			LONG status = RegQueryValueExW( key, L"Path", NULL, &type, reinterpret_cast<BYTE *>( path ), &bytes );
			RegCloseKey( key );
			if ( status != ERROR_SUCCESS || type != REG_SZ || bytes < sizeof( wchar_t ) ||
				 bytes > sizeof( path ) || bytes % sizeof( wchar_t ) != 0 )
				continue;
			path[bytes / sizeof( wchar_t ) - 1] = L'\0';

			const int length = lstrlenW( path );
			if ( length < 3 || !((path[1] == L':' && (path[2] == L'\\' || path[2] == L'/')) ||
				 (path[0] == L'\\' && path[1] == L'\\')) )
				continue;

			const wchar_t dllName[] = L"NPClient64.dll";
			const bool separator = path[length - 1] != L'\\' && path[length - 1] != L'/';
			if ( length + (separator ? 1 : 0) + sizeof( dllName ) / sizeof( wchar_t ) > sizeof( path ) / sizeof( wchar_t ) )
				continue;
			int offset = length;
			if ( separator )
				path[offset++] = L'\\';
			for ( unsigned int j = 0; j < sizeof( dllName ) / sizeof( wchar_t ); ++j )
				path[offset + j] = dllName[j];

			HMODULE module = LoadLibraryExW( path, NULL, LOAD_WITH_ALTERED_SEARCH_PATH );
			if ( module )
				return module;
		}
		return NULL;
	}

	template <typename T> bool TrackIRResolve( T &fn, const char *name )
	{
		fn = reinterpret_cast<T>( GetProcAddress( g_TrackIRProvider.module, name ) );
		return fn != NULL;
	}
}

NPRESULT __stdcall NPS_Shutdown( void )
{
	TrackIRProvider &p = g_TrackIRProvider;
	NPRESULT result = NP_OK;
	if ( p.transmitting )
		result = p.stopTransmission();
	if ( p.registered )
	{
		NPRESULT unregisterResult = p.unregisterWindow();
		if ( result == NP_OK )
			result = unregisterResult;
	}
	if ( p.module )
		FreeLibrary( p.module );
	ZeroMemory( &p, sizeof( p ) );
	return result;
}

NPRESULT __stdcall NPS_Init( HWND hWnd )
{
	if ( !hWnd )
		return NP_ERR_INVALID_ARG;

	NPS_Shutdown();
	TrackIRProvider &p = g_TrackIRProvider;
	p.module = LoadTrackIRProvider();
	if ( !p.module )
		return NP_ERR_DLL_NOT_FOUND;

	NPSignatureFn getSignature = NULL;
	if ( !TrackIRResolve( getSignature, "NP_GetSignature" ) ||
		 !TrackIRResolve( p.registerWindow, "NP_RegisterWindowHandle" ) ||
		 !TrackIRResolve( p.unregisterWindow, "NP_UnregisterWindowHandle" ) ||
		 !TrackIRResolve( p.queryVersion, "NP_QueryVersion" ) ||
		 !TrackIRResolve( p.requestData, "NP_RequestData" ) ||
		 !TrackIRResolve( p.registerProfile, "NP_RegisterProgramProfileID" ) ||
		 !TrackIRResolve( p.stopCursor, "NP_StopCursor" ) ||
		 !TrackIRResolve( p.startTransmission, "NP_StartDataTransmission" ) ||
		 !TrackIRResolve( p.stopTransmission, "NP_StopDataTransmission" ) ||
		 !TrackIRResolve( p.getData, "NP_GetData" ) )
	{
		NPS_Shutdown();
		return NP_ERR_DLL_NOT_FOUND;
	}

	// Expected SDK signatures verified against the local retail NPSClient object.
	const char dllSignature[] = "precise head tracking\n put your head into the game\n now go look around\n\n Copyright EyeControl Technologies";
	const char appSignature[] = "hardware camera\n software processing data\n track user movement\n\n Copyright EyeControl Technologies";
	TrackIRSignature signature = {};
	NPRESULT result = getSignature( &signature );
	if ( result != NP_OK || memcmp( signature.dll, dllSignature, sizeof( dllSignature ) ) ||
		 memcmp( signature.app, appSignature, sizeof( appSignature ) ) )
	{
		NPS_Shutdown();
		return result != NP_OK ? result : NP_ERR_DLL_NOT_FOUND;
	}

	unsigned short version = 0;
	result = p.registerWindow( hWnd );
	if ( result == NP_OK )
	{
		p.registered = true;
		result = p.queryVersion( &version );
	}
	if ( result == NP_OK )
		result = p.requestData( 0x77 );
	if ( result == NP_OK )
		result = p.registerProfile( 0x1E7E );
	if ( result == NP_OK )
		result = p.stopCursor();
	if ( result == NP_OK )
	{
		result = p.startTransmission();
		p.transmitting = ( result == NP_OK );
	}
	if ( result != NP_OK )
		NPS_Shutdown();
	return result;
}

NPRESULT __stdcall NPS_GetData( LPTRACKIRDATA pTID )
{
	if ( !pTID )
		return NP_ERR_INVALID_ARG;
	if ( !g_TrackIRProvider.transmitting )
		return NP_ERR_DEVICE_NOT_PRESENT;
	return g_TrackIRProvider.getData( pTID );
}
#endif // TERROR && _WIN64

#define TIR_MAX_VALUE   	    16383

QAngle	 g_angleCenter;

ConVar tir_maxyaw(   "tir_maxyaw",   "90", FCVAR_CHEAT, "TrackIR Max Yaw",   true, 0.0, true, 180.0); 
ConVar tir_maxpitch( "tir_maxpitch", "15", FCVAR_CHEAT, "TrackIR Max Pitch", true, 0.0, true, 180.0); 
ConVar tir_maxroll(  "tir_maxroll",  "90", FCVAR_CHEAT, "TrackIR Max Roll",  true, 0.0, true, 180.0); 
ConVar tir_maxx(     "tir_maxx",      "4", FCVAR_CHEAT, "TrackIR Max X",     true, 0.0, true, 50.0); 
ConVar tir_maxy(     "tir_maxy",      "6", FCVAR_CHEAT, "TrackIR Max Y",     true, 0.0, true, 50.0); 
ConVar tir_maxz(     "tir_maxz",      "1", FCVAR_CHEAT, "TrackIR Max Z",     true, 0.0, true, 50.0); 

ConVar tir_start( "tir_start", "0", 0, "TrackIR Start", true, 0.0, true, 1.0); 
ConVar tir_stop(  "tir_stop",  "0", 0, "TrackIR Stop",  true, 0.0, true, 1.0); 

LRESULT CALLBACK WndProc(HWND hWnd, UINT message, WPARAM wParam, LPARAM lParam)
{
	return DefWindowProc(hWnd, message, wParam, lParam);
}

HWND CreateHiddenWindow()
{
	HWND hWnd;
	HINSTANCE hInstance = GetModuleHandle(NULL);

	WNDCLASSEX wcex;

	wcex.cbSize = sizeof(WNDCLASSEX); 

	wcex.style			= 0;
	wcex.lpfnWndProc	= (WNDPROC)WndProc;
	wcex.cbClsExtra		= 0;
	wcex.cbWndExtra		= 0;
	wcex.hInstance		= hInstance;
	wcex.hIcon			= NULL;
	wcex.hCursor		= NULL;
	wcex.hbrBackground	= (HBRUSH)(COLOR_WINDOW+1);
	wcex.lpszMenuName	= NULL;
	wcex.lpszClassName	= TEXT("HL2-TrackIR");
	wcex.hIconSm		= NULL;

	RegisterClassEx(&wcex);

	hWnd = CreateWindow(TEXT("HL2-TrackIR"), NULL, WS_OVERLAPPEDWINDOW,
		CW_USEDEFAULT, 0, CW_USEDEFAULT, 0, NULL, NULL, hInstance, NULL);

	if (hWnd)
	{
		ShowWindow(hWnd, SW_HIDE);
		UpdateWindow(hWnd);
	}

	return hWnd;
}
#endif

//-----------------------------------------------------------------------------
// Purpose: Init_TrackIR
//-----------------------------------------------------------------------------
void CInput::Init_TrackIR( void ) 
{ 
#if defined(WIN32) && !defined( _X360 )
	if ( !IsHeadTrackingEnabled() )
		return;

	ZeroMemory(&g_angleCenter, sizeof(g_angleCenter));

	#if defined( TERROR ) && defined( _WIN64 )
	if ( g_hTrackIRWindow )
		Shutdown_TrackIR();
	g_hTrackIRWindow = CreateHiddenWindow();
	NPRESULT result = NPS_Init( g_hTrackIRWindow );
	m_fTrackIRAvailable = ( result == NP_OK );
	if ( !m_fTrackIRAvailable )
	{
		if ( g_hTrackIRWindow )
			DestroyWindow( g_hTrackIRWindow );
		g_hTrackIRWindow = NULL;
		Warning( "TrackIR: NPClient64 initialization failed [%d]\n", result );
	}
	else
		Msg( "TrackIR initialized [%d]\n", result );
	#else
	HWND hWnd = CreateHiddenWindow();
	NPRESULT  result = NPS_Init(hWnd);

	// Mark the TrackIR as available and advanced initialization not completed
	// this is needed as correctly set cvars are not available this early during initialization
	// FIXME:  Is this still the case?
	Msg( "TrackIR initialized [%d]\n", result ); 
	m_fTrackIRAvailable = true; 
	#endif // TERROR && _WIN64
#endif
}

//-----------------------------------------------------------------------------
// Purpose: Init_TrackIR
//-----------------------------------------------------------------------------
void CInput::Shutdown_TrackIR( void ) 
{
#if defined(WIN32) && !defined( _X360 )
	#if defined( TERROR ) && defined( _WIN64 )
	m_fTrackIRAvailable = false;
	NPS_Shutdown();
	if ( g_hTrackIRWindow )
		DestroyWindow( g_hTrackIRWindow );
	g_hTrackIRWindow = NULL;
	#else
	if ( !IsHeadTrackingEnabled() )
		return;

	NPS_Shutdown();
	#endif

	Msg( "TrackIR shut down\n" ); 
#endif
}

//-----------------------------------------------------------------------------
// Purpose: Apply TrackIR to CUserCmd creation
// Input  : frametime - 
//			*cmd - 
//-----------------------------------------------------------------------------
void CInput::TrackIRMove( float frametime, CUserCmd *cmd )
{
#if defined(WIN32) && !defined( _X360 )
	if ( !IsHeadTrackingEnabled() )
		return;

	// complete initialization if first time in ( needed as cvars are not available at initialization time )
	// verify TrackIR is available and that the user wants to use it
	#if !defined( TERROR ) || !defined( _WIN64 )
	if (!m_fTrackIRAvailable )
	{
		return; 
	}
	#endif

	if (tir_start.GetFloat() == 1.0)
	{
		Init_TrackIR();
		tir_start.SetValue(0);
	}

	if (tir_stop.GetFloat() == 1.0)
	{
		Shutdown_TrackIR();
		tir_stop.SetValue(0);
	}

	#if defined( TERROR ) && defined( _WIN64 )
	if ( !m_fTrackIRAvailable )
		return;
	#endif

	// grab the data from the TrackIR
	TRACKIRDATA tid;
	NPRESULT    result;

	// Go get the latest data
	result = NPS_GetData(&tid);
	if( NP_OK == result )
	{
		QAngle viewangles;
		QAngle engineview;

		// get the current player
		C_BasePlayer * pPlayer = C_BasePlayer::GetLocalPlayer();
		#if defined( TERROR ) && defined( _WIN64 )
		if ( !pPlayer )
			return;
		#endif

		// calculate the amount of rotation from TrackIR
		viewangles[YAW] = g_angleCenter[YAW] + (tid.fNPYaw / (float) TIR_MAX_VALUE) * tir_maxyaw.GetFloat();
		viewangles[PITCH] = g_angleCenter[PITCH] + (tid.fNPPitch / (float) TIR_MAX_VALUE) * tir_maxpitch.GetFloat();
		viewangles[ROLL] = g_angleCenter[ROLL] + (tid.fNPRoll / (float) TIR_MAX_VALUE) * tir_maxroll.GetFloat() * -1.0;

		// get the direction the player is facing
		QAngle eyeAngle;
		eyeAngle = pPlayer->EyeAngles();

		// add in the head rotation
		eyeAngle += viewangles;

		// get the rotation matrix for the head
		matrix3x4_t mat;
		AngleMatrix( pPlayer->EyeAngles(), mat );

		// create a normalized vector based on the TIR input
		Vector tirForward, tirEye;

		tirForward.x = (tid.fNPZ / (float) TIR_MAX_VALUE) * -1;
		tirForward.y = (tid.fNPX / (float) TIR_MAX_VALUE);
		tirForward.z = (tid.fNPY / (float) TIR_MAX_VALUE);

		// now rotate the vector based on the eye angle
		VectorRotate(tirForward, mat, tirEye);

		// scale the translation vector
		tirEye.x *= tir_maxz.GetFloat();
		tirEye.y *= tir_maxx.GetFloat();
		tirEye.z *= tir_maxy.GetFloat();

		// save the values for later
		pPlayer->SetEyeOffset(tirEye);
		pPlayer->SetEyeAngleOffset(viewangles);

		cmd->headangles = viewangles;
		cmd->headoffset = tirEye;
	}
#endif
}

