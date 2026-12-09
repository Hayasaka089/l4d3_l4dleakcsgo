//========= Copyright © 1996-2005, Valve Corporation, All rights reserved. ============//
//
// Purpose: 
//
// $NoKeywords: $
//
//=============================================================================//

// This module implements the voice record and compression functions 

#include "audio_pch.h"
#if !defined( _X360 )
#include "dsound.h"
#endif
#include <assert.h>
#include "voice.h"
#include "ivoicerecord.h"
#if defined( TERROR ) && defined( _WIN32 ) && !defined( _X360 )
#include <audioclient.h>
#include <endpointvolume.h>
#include <mmdeviceapi.h>
#include <wrl/client.h>
#include "tier1/utlvector.h"
#endif

#if defined( _X360 )
#include "xbox/xbox_win32stubs.h"
#endif

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"


// ------------------------------------------------------------------------------
// Globals.
// ------------------------------------------------------------------------------

typedef HRESULT (WINAPI *DirectSoundCaptureCreateFn)(const GUID FAR *lpGUID, LPDIRECTSOUNDCAPTURE *pCapture, LPUNKNOWN pUnkOuter);



// ------------------------------------------------------------------------------
// Static helpers
// ------------------------------------------------------------------------------



// ------------------------------------------------------------------------------
// VoiceRecord_DSound
// ------------------------------------------------------------------------------

class VoiceRecord_DSound : public IVoiceRecord
{
protected:

	virtual				~VoiceRecord_DSound();


// IVoiceRecord.
public:

						VoiceRecord_DSound();
	virtual void		Release();

	virtual bool		RecordStart();
	virtual void		RecordStop();
	
	// Initialize. The format of the data we expect from the provider is
	// 8-bit signed mono at the specified sample rate.
	virtual bool		Init(int sampleRate);

	virtual void		Idle();

	// Get the most recent N samples.
	virtual int			GetRecordedData(short *pOut, int nSamplesWanted);

private:
	void				Term();				// Delete members.
	void				Clear();			// Clear members.
	void				UpdateWrapping();

	inline DWORD		NumCaptureBufferBytes()	{return m_nCaptureBufferBytes;}


private:
	HINSTANCE					m_hInstDS;

	LPDIRECTSOUNDCAPTURE		m_pCapture;
	LPDIRECTSOUNDCAPTUREBUFFER	m_pCaptureBuffer;

	// How many bytes our capture buffer has.
	DWORD						m_nCaptureBufferBytes;
	
	// We need to know when the capture buffer loops, so we install an event and 
	// update this in the event.
	DWORD						m_WrapOffset;
	HANDLE						m_hWrapEvent;

	// This is our (unwrapped) position that tells how much data we've given to the app.
	DWORD						m_LastReadPos;
};



VoiceRecord_DSound::VoiceRecord_DSound()
{
	Clear();
}


VoiceRecord_DSound::~VoiceRecord_DSound()
{
	Term();
}


void VoiceRecord_DSound::Release()
{
	delete this;
}


bool VoiceRecord_DSound::RecordStart()
{
	//When we start recording we want to make sure we don't provide any audio
	//that occurred before now. So set m_LastReadPos to the current
	//read position of the audio device
	if (m_pCaptureBuffer == NULL)
	{
		return false;
	}

	Idle();

	DWORD dwStatus;
	HRESULT hr = m_pCaptureBuffer->GetStatus(&dwStatus);
	if (FAILED(hr) || !(dwStatus & DSCBSTATUS_CAPTURING))
		return false;

	DWORD dwReadPos;
	hr = m_pCaptureBuffer->GetCurrentPosition(NULL, &dwReadPos);
	if (!FAILED(hr))
	{
		m_LastReadPos = dwReadPos + m_WrapOffset;
	}

	return true;
}


void VoiceRecord_DSound::RecordStop()
{
}

static bool IsRunningWindows7()
{
	if ( IsPC() )
	{
		OSVERSIONINFOEX osvi;
		ZeroMemory(&osvi, sizeof(OSVERSIONINFOEX));
		osvi.dwOSVersionInfoSize = sizeof(OSVERSIONINFOEX);

		if ( GetVersionEx ((OSVERSIONINFO *)&osvi) )
		{
			if ( osvi.dwMajorVersion > 6 || (osvi.dwMajorVersion == 6 && osvi.dwMinorVersion >= 1) )
				return true;
		}
	}
	return false;
}

bool VoiceRecord_DSound::Init(int sampleRate)
{
	HRESULT hr;
	DSCBUFFERDESC dscDesc;
	DirectSoundCaptureCreateFn createFn;
#ifdef TERROR
    GUID selectedDevice;
    bool explicitDevice = false;
    unsigned int guidParts[11] = {};
#endif

	
	Term();


	WAVEFORMATEX recordFormat =
	{
		WAVE_FORMAT_PCM,		// wFormatTag
		1,						// nChannels
		sampleRate,				// nSamplesPerSec
		sampleRate*2,			// nAvgBytesPerSec
		2,						// nBlockAlign
		16,						// wBitsPerSample
		sizeof(WAVEFORMATEX)	// cbSize
	};


	
	// Load the DSound DLL.
	m_hInstDS = LoadLibrary("dsound.dll");
	if(!m_hInstDS)
		goto HandleError;

	createFn = (DirectSoundCaptureCreateFn)GetProcAddress(m_hInstDS, "DirectSoundCaptureCreate");
	if(!createFn)
		goto HandleError;

	const GUID FAR *pGuid = &DSDEVID_DefaultVoiceCapture;
	if ( IsRunningWindows7() )
	{
		pGuid = NULL;
	}
#ifdef TERROR
    {
    ConVarRef device("voice_input_device");
    if (device.IsValid() && Q_stricmp(device.GetString(), "default") &&
        sscanf(device.GetString(), "%8x-%4x-%4x-%2x%2x-%2x%2x%2x%2x%2x%2x",
            &guidParts[0], &guidParts[1], &guidParts[2], &guidParts[3], &guidParts[4],
            &guidParts[5], &guidParts[6], &guidParts[7], &guidParts[8], &guidParts[9], &guidParts[10]) == 11)
    {
        selectedDevice.Data1 = guidParts[0]; selectedDevice.Data2 = (WORD)guidParts[1]; selectedDevice.Data3 = (WORD)guidParts[2];
        for (int i = 0; i < 8; ++i) selectedDevice.Data4[i] = (BYTE)guidParts[i+3];
        pGuid = &selectedDevice; explicitDevice = true;
    }
    }
#endif
	hr = createFn(pGuid, &m_pCapture, NULL);
#ifdef TERROR
    if (FAILED(hr) && explicitDevice) hr = createFn(NULL, &m_pCapture, NULL);
#endif
	if(FAILED(hr))
		goto HandleError;

	// Create the capture buffer.
	memset(&dscDesc, 0, sizeof(dscDesc));
	dscDesc.dwSize = sizeof(dscDesc);
	dscDesc.dwFlags = 0;
	dscDesc.dwBufferBytes = recordFormat.nAvgBytesPerSec;
	dscDesc.lpwfxFormat = &recordFormat;

	hr = m_pCapture->CreateCaptureBuffer(&dscDesc, &m_pCaptureBuffer, NULL);
	if(FAILED(hr))
		goto HandleError;


	// Figure out how many bytes we got in our capture buffer.
	DSCBCAPS caps;
	memset(&caps, 0, sizeof(caps));
	caps.dwSize = sizeof(caps);

	hr = m_pCaptureBuffer->GetCaps(&caps);
	if(FAILED(hr))
		goto HandleError;

	m_nCaptureBufferBytes = caps.dwBufferBytes;


	// Set it up so we get notification when the buffer wraps.
	m_hWrapEvent = CreateEvent(NULL, FALSE, FALSE, NULL);
	if(!m_hWrapEvent)
		goto HandleError;

	DSBPOSITIONNOTIFY dsbNotify;
	dsbNotify.dwOffset = dscDesc.dwBufferBytes - 1;
	dsbNotify.hEventNotify = m_hWrapEvent;
	
	// Get the IDirectSoundNotify interface.
	LPDIRECTSOUNDNOTIFY pNotify;
	hr = m_pCaptureBuffer->QueryInterface(IID_IDirectSoundNotify, (void**)&pNotify);
	if(FAILED(hr))
		goto HandleError;
	
	hr = pNotify->SetNotificationPositions(1, &dsbNotify);
	pNotify->Release();
	if(FAILED(hr))
		goto HandleError;

	// Start capturing.
	hr = m_pCaptureBuffer->Start(DSCBSTART_LOOPING);
	if(FAILED(hr))
		return false;

	return true;


HandleError:;
	Term();
	return false;
}


void VoiceRecord_DSound::Term()
{
	if(m_pCaptureBuffer)
		m_pCaptureBuffer->Release();

	if(m_pCapture)
		m_pCapture->Release();

	if(m_hWrapEvent)
		DeleteObject(m_hWrapEvent);

	if(m_hInstDS)
	{
		FreeLibrary(m_hInstDS);
		m_hInstDS = NULL;
	}

	Clear();
}


void VoiceRecord_DSound::Clear()
{
	m_pCapture = NULL;
	m_pCaptureBuffer = NULL;
	m_WrapOffset = 0;
	m_LastReadPos = 0;
	m_hWrapEvent = NULL;
	m_hInstDS = NULL;
}


void VoiceRecord_DSound::Idle()
{
	UpdateWrapping();
}

int VoiceRecord_DSound::GetRecordedData( short *pOut, int nSamples )
{
	if(!m_pCaptureBuffer)
	{
		assert(false);
		return 0;
	}

	DWORD dwStatus;
	HRESULT hr = m_pCaptureBuffer->GetStatus(&dwStatus);
	if(FAILED(hr) || !(dwStatus & DSCBSTATUS_CAPTURING))
		return 0;

	Idle();	// Update wrapping..

	DWORD nBytesWanted = (DWORD)( nSamples << 1 );

	DWORD dwReadPos;
	hr = m_pCaptureBuffer->GetCurrentPosition( NULL, &dwReadPos);
	if(FAILED(hr))
		return 0;

	dwReadPos += m_WrapOffset;

	// Read the range (dwReadPos-nSamplesWanted, dwReadPos), but don't re-read data we've already read.
	DWORD readStart = MAX( dwReadPos - nBytesWanted, 0 );
	if ( readStart < m_LastReadPos )
	{
		readStart = m_LastReadPos;
	}

	// Lock the buffer.
	LPVOID pData[2];
	DWORD dataLen[2];

	hr = m_pCaptureBuffer->Lock(
		readStart % NumCaptureBufferBytes(),	// Offset.
		dwReadPos - readStart,					// Number of bytes to lock.
		&pData[0],								// Buffer 1.
		&dataLen[0],							// Buffer 1 length.
		&pData[1],								// Buffer 2.
		&dataLen[1],							// Buffer 2 length.
		0										// Flags.
		);

	if(FAILED(hr))
		return 0;

	// Hopefully we didn't get too much data back!
	if((dataLen[0]+dataLen[1]) > nBytesWanted )
	{
		assert(false);
		m_pCaptureBuffer->Unlock(pData[0], dataLen[0], pData[1], dataLen[1]);
		return 0;
	}

	// Copy the data to the output.
	memcpy(pOut, pData[0], dataLen[0]);
	memcpy(&pOut[dataLen[0]/2], pData[1], dataLen[1]);

	m_pCaptureBuffer->Unlock(pData[0], dataLen[0], pData[1], dataLen[1]);

	// Last Read Position
	m_LastReadPos = dwReadPos;
	// Return sample count (not bytes)
	return (dataLen[0] + dataLen[1]) >> 1;
}


void VoiceRecord_DSound::UpdateWrapping()
{
	if(!m_pCaptureBuffer)
		return;

	// Has the buffer wrapped?
	if ( WaitForSingleObject(m_hWrapEvent, 0) == WAIT_OBJECT_0 )
	{
		m_WrapOffset += m_nCaptureBufferBytes;
	}
}



IVoiceRecord* CreateVoiceRecord_DSound(int sampleRate)
{
	VoiceRecord_DSound *pRecord = new VoiceRecord_DSound;
	if(pRecord && pRecord->Init(sampleRate))
	{
		return pRecord;
	}
	else
	{
		if(pRecord)
			pRecord->Release();

		return NULL;
	}
}

#if defined( TERROR ) && defined( _WIN32 ) && !defined( _X360 )

using Microsoft::WRL::ComPtr;

static HRESULT GetDefaultVoiceCaptureEndpoint( IMMDeviceEnumerator *enumerator, IMMDevice **endpoint )
{
	HRESULT result = enumerator->GetDefaultAudioEndpoint( eCapture, eConsole, endpoint );
	if ( result == HRESULT_FROM_WIN32( ERROR_NOT_FOUND ) )
		result = enumerator->GetDefaultAudioEndpoint( eCapture, eCommunications, endpoint );
	return result;
}

static HRESULT FindVoiceCaptureEndpoint( IMMDevice **endpoint )
{
	ComPtr<IMMDeviceEnumerator> enumerator;
	HRESULT result = CoCreateInstance( __uuidof( MMDeviceEnumerator ), NULL, CLSCTX_INPROC_SERVER,
	    IID_PPV_ARGS( enumerator.GetAddressOf() ) );
	if ( FAILED( result ) )
		return result;

	ConVarRef selected( "voice_input_device", true );
	const char *device = selected.IsValid() ? selected.GetString() : "default";
	if ( !device[0] || !Q_stricmp( device, "default" ) )
		return GetDefaultVoiceCaptureEndpoint( enumerator.Get(), endpoint );

	// PKEY_AudioEndpoint_GUID is the DirectSound GUID saved by the input picker.
	const PROPERTYKEY endpointGuid = {
		{ 0x1da5d803, 0xd492, 0x4edd, { 0x8c, 0x23, 0xe0, 0xc0, 0xff, 0xee, 0x7f, 0x0e } }, 4
	};
	char guidText[40];
	wchar_t guidWide[40];
	Q_snprintf( guidText, sizeof( guidText ), "{%s}", device );
	if ( !MultiByteToWideChar( CP_UTF8, MB_ERR_INVALID_CHARS, guidText, -1, guidWide, ARRAYSIZE( guidWide ) ) )
		return E_INVALIDARG;
	GUID selectedGuid;
	if ( FAILED( CLSIDFromString( guidWide, &selectedGuid ) ) )
		return E_INVALIDARG;

	ComPtr<IMMDeviceCollection> devices;
	result = enumerator->EnumAudioEndpoints( eCapture, DEVICE_STATE_ACTIVE, devices.GetAddressOf() );
	if ( FAILED( result ) )
		return result;
	UINT count = 0;
	result = devices->GetCount( &count );
	if ( FAILED( result ) )
		return result;
	for ( UINT i = 0; i < count; ++i )
	{
		ComPtr<IMMDevice> candidate;
		ComPtr<IPropertyStore> properties;
		if ( FAILED( devices->Item( i, candidate.GetAddressOf() ) ) ||
		     FAILED( candidate->OpenPropertyStore( STGM_READ, properties.GetAddressOf() ) ) )
			continue;

		PROPVARIANT value = {};
		GUID guid;
		const bool matches = SUCCEEDED( properties->GetValue( endpointGuid, &value ) ) &&
		    value.vt == VT_LPWSTR && value.pwszVal && SUCCEEDED( CLSIDFromString( value.pwszVal, &guid ) ) &&
		    IsEqualGUID( guid, selectedGuid );
		PropVariantClear( &value );
		if ( matches )
		{
			*endpoint = candidate.Detach();
			return S_OK;
		}
	}
	// The menu advertises the Windows default if the saved device is unplugged.
	return GetDefaultVoiceCaptureEndpoint( enumerator.Get(), endpoint );
}

bool Voice_WasapiCaptureVolume( float &level, bool write )
{
	const HRESULT com = CoInitializeEx( NULL, COINIT_APARTMENTTHREADED );
	if ( FAILED( com ) && com != RPC_E_CHANGED_MODE )
		return false;
	HRESULT result;
	{
		ComPtr<IMMDevice> endpoint;
		ComPtr<IAudioEndpointVolume> volume;
		result = FindVoiceCaptureEndpoint( endpoint.GetAddressOf() );
		if ( SUCCEEDED( result ) )
			result = endpoint->Activate( __uuidof( IAudioEndpointVolume ), CLSCTX_INPROC_SERVER, NULL,
			    reinterpret_cast<void **>( volume.GetAddressOf() ) );
		if ( SUCCEEDED( result ) )
			result = write ? volume->SetMasterVolumeLevelScalar( clamp( level, 0.0f, 1.0f ), NULL )
			               : volume->GetMasterVolumeLevelScalar( &level );
	}
	if ( SUCCEEDED( com ) )
		CoUninitialize();
	return SUCCEEDED( result );
}

class VoiceRecord_Wasapi : public IVoiceRecord
{
public:
	explicit VoiceRecord_Wasapi( int sampleRate ) : m_sampleRate( sampleRate ) {}
	~VoiceRecord_Wasapi() { RecordStop(); }
	void Release() OVERRIDE { delete this; }

	bool RecordStart() OVERRIDE
	{
		RecordStop();
		HRESULT result = CoInitializeEx( NULL, COINIT_APARTMENTTHREADED );
		m_uninitialize = SUCCEEDED( result );
		if ( m_uninitialize || result == RPC_E_CHANGED_MODE )
			result = OpenCapture();
		if ( FAILED( result ) )
		{
			Warning( "Voice: could not open the selected Windows microphone (0x%08lx).\n",
			         static_cast<unsigned long>( result ) );
			RecordStop();
			return false;
		}
		return true;
	}

	void RecordStop() OVERRIDE
	{
		if ( m_audio )
			m_audio->Stop();
		m_capture.Reset();
		m_audio.Reset();
		m_pending.RemoveAll();
		m_pendingOffset = 0;
		if ( m_uninitialize )
		{
			CoUninitialize();
			m_uninitialize = false;
		}
	}

	void Idle() OVERRIDE {}

	int GetRecordedData( short *out, int sampleCount ) OVERRIDE
	{
		if ( !m_capture || sampleCount <= 0 )
			return 0;

		UINT32 queued = 0;
		if ( FAILED( m_audio->GetCurrentPadding( &queued ) ) )
		{
			RecordStop();
			return 0;
		}
		// Keep the newest samples when a slow frame leaves more than the codec can take.
		const int pending = m_pending.Count() - m_pendingOffset;
		int skip = MAX( 0, pending + static_cast<int>( queued ) - sampleCount );
		const int skipPending = MIN( pending, skip );
		m_pendingOffset += skipPending;
		skip -= skipPending;
		int copied = MIN( sampleCount, m_pending.Count() - m_pendingOffset );
		if ( copied )
		{
			Q_memcpy( out, m_pending.Base() + m_pendingOffset, copied * sizeof( *out ) );
			m_pendingOffset += copied;
		}
		if ( m_pendingOffset == m_pending.Count() )
		{
			m_pending.RemoveAll();
			m_pendingOffset = 0;
		}

		while ( copied < sampleCount )
		{
			BYTE *data = NULL;
			UINT32 frames = 0;
			DWORD flags = 0;
			const HRESULT result = m_capture->GetBuffer( &data, &frames, &flags, NULL, NULL );
			if ( result == AUDCLNT_S_BUFFER_EMPTY )
				break;
			if ( FAILED( result ) )
			{
				Warning( "Voice: microphone capture stopped (0x%08lx).\n",
				         static_cast<unsigned long>( result ) );
				RecordStop();
				break;
			}

			const int skipFrames = MIN( skip, static_cast<int>( frames ) );
			skip -= skipFrames;
			const int available = static_cast<int>( frames ) - skipFrames;
			const int take = MIN( sampleCount - copied, available );
			const bool silent = ( flags & AUDCLNT_BUFFERFLAGS_SILENT ) != 0 || !data;
			const short *packet = silent ? NULL : reinterpret_cast<const short *>( data ) + skipFrames;
			if ( silent )
				Q_memset( out + copied, 0, take * sizeof( *out ) );
			else
				Q_memcpy( out + copied, packet, take * sizeof( *out ) );

			// WASAPI requires releasing the whole packet, even if the codec asked for less.
			const int remaining = available - take;
			if ( remaining )
			{
				m_pending.SetCount( remaining );
				if ( silent )
					Q_memset( m_pending.Base(), 0, remaining * sizeof( *out ) );
				else
					Q_memcpy( m_pending.Base(), packet + take, remaining * sizeof( *out ) );
			}
			copied += take;
			if ( FAILED( m_capture->ReleaseBuffer( frames ) ) )
			{
				RecordStop();
				break;
			}
			if ( !frames )
				break;
		}
		return copied;
	}

private:
	HRESULT OpenCapture()
	{
		ComPtr<IMMDevice> endpoint;
		HRESULT result = FindVoiceCaptureEndpoint( endpoint.GetAddressOf() );
		if ( FAILED( result ) )
			return result;
		result = endpoint->Activate( __uuidof( IAudioClient ), CLSCTX_INPROC_SERVER, NULL,
		    reinterpret_cast<void **>( m_audio.GetAddressOf() ) );
		if ( FAILED( result ) )
			return result;

		WAVEFORMATEX format = {};
		format.wFormatTag = WAVE_FORMAT_PCM;
		format.nChannels = 1;
		format.nSamplesPerSec = m_sampleRate;
		format.wBitsPerSample = 16;
		format.nBlockAlign = sizeof( short );
		format.nAvgBytesPerSec = format.nSamplesPerSec * format.nBlockAlign;
		// Shared capture lets Windows convert the endpoint's native mix format to
		// the mono PCM rate expected by the existing Source voice codec.
		result = m_audio->Initialize( AUDCLNT_SHAREMODE_SHARED,
		    AUDCLNT_STREAMFLAGS_AUTOCONVERTPCM | AUDCLNT_STREAMFLAGS_SRC_DEFAULT_QUALITY,
		    2000000, 0, &format, NULL );
		if ( FAILED( result ) )
			return result;
		result = m_audio->GetService( IID_PPV_ARGS( m_capture.GetAddressOf() ) );
		return SUCCEEDED( result ) ? m_audio->Start() : result;
	}

	ComPtr<IAudioClient> m_audio;
	ComPtr<IAudioCaptureClient> m_capture;
	CUtlVector<short> m_pending;
	const int m_sampleRate;
	int m_pendingOffset = 0;
	bool m_uninitialize = false;
};

IVoiceRecord *CreateVoiceRecord_Wasapi( int sampleRate )
{
	return sampleRate > 0 ? new VoiceRecord_Wasapi( sampleRate ) : NULL;
}

#endif // TERROR Windows desktop capture
