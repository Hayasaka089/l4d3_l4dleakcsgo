// Steam Audio 4.8 adapter for the engine's existing binaural mixer.
#pragma once

#include <windows.h>
#include <stddef.h>
#include <wchar.h>

namespace SteamAudio
{
#pragma push_macro("IPLAPI")
#undef IPLAPI
#include "steamaudio/phonon.h"
#pragma pop_macro("IPLAPI")

class Runtime
{
public:
	enum { HRTFRate = 44100, FrameSize = 1024 };
	Runtime() : m_module( NULL ), m_context( NULL ) {}

	bool Initialize()
	{
		HMODULE engine;
		if ( !GetModuleHandleExW( GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS |
		                         GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
		                         reinterpret_cast<LPCWSTR>( this ), &engine ) )
			return false;

		wchar_t path[MAX_PATH];
		const DWORD length = GetModuleFileNameW( engine, path, ARRAYSIZE( path ) );
		if ( !length || length >= ARRAYSIZE( path ) )
			return false;
		wchar_t *filename = wcsrchr( path, L'\\' );
		const wchar_t name[] = L"phonon.dll";
		if ( !filename || filename + 1 - path + ARRAYSIZE( name ) > ARRAYSIZE( path ) )
			return false;
		wmemcpy( filename + 1, name, ARRAYSIZE( name ) );
		m_module = LoadLibraryExW( path, NULL, LOAD_WITH_ALTERED_SEARCH_PATH );
		if ( !m_module )
			return false;

#ifdef _WIN64
#define STEAM_AUDIO_EXPORT( symbol, bytes ) #symbol
#else
#define STEAM_AUDIO_EXPORT( symbol, bytes ) "_" #symbol "@" #bytes
#endif
		if ( !Load( m_createContext, STEAM_AUDIO_EXPORT( iplContextCreate, 8 ) ) ||
		     !Load( m_releaseContext, STEAM_AUDIO_EXPORT( iplContextRelease, 4 ) ) ||
		     !Load( m_createHRTF, STEAM_AUDIO_EXPORT( iplHRTFCreate, 16 ) ) ||
		     !Load( m_releaseHRTF, STEAM_AUDIO_EXPORT( iplHRTFRelease, 4 ) ) ||
		     !Load( m_createEffect, STEAM_AUDIO_EXPORT( iplBinauralEffectCreate, 16 ) ) ||
		     !Load( m_releaseEffect, STEAM_AUDIO_EXPORT( iplBinauralEffectRelease, 4 ) ) ||
		     !Load( m_applyEffect, STEAM_AUDIO_EXPORT( iplBinauralEffectApply, 16 ) ) )
			return false;
#undef STEAM_AUDIO_EXPORT

		IPLContextSettings context = {};
		context.version = STEAMAUDIO_VERSION;
		if ( m_createContext( &context, &m_context ) != IPL_STATUS_SUCCESS )
			return false;
		IPLAudioSettings audio = { HRTFRate, FrameSize };
		IPLHRTFSettings hrtf = {};
		hrtf.type = IPL_HRTFTYPE_DEFAULT;
		hrtf.volume = 1.0f;
		return m_createHRTF( m_context, &audio, &hrtf, &m_hrtf ) == IPL_STATUS_SUCCESS;
	}

	void Shutdown()
	{
		if ( m_hrtf )
			m_releaseHRTF( &m_hrtf );
		if ( m_context )
			m_releaseContext( &m_context );
		if ( m_module )
			FreeLibrary( m_module );
		m_module = NULL;
	}

	bool SupportsRate( int sampleRate ) const
	{
		return m_hrtf && ( sampleRate == 11025 || sampleRate == 22050 || sampleRate == HRTFRate );
	}

	void CreateEffect( IPLBinauralEffect &effect )
	{
		IPLBinauralEffectSettings settings = { m_hrtf };
		if ( m_hrtf )
		{
			IPLAudioSettings audio = { HRTFRate, FrameSize };
			m_createEffect( m_context, &audio, &settings, &effect );
		}
	}

	void ReleaseEffect( IPLBinauralEffect &effect ) { m_releaseEffect( &effect ); }

	void Apply( IPLBinauralEffect effect, int sampleRate, const Vector &direction,
	            bool bilinear, float blend, float *mono, float *left, float *right )
	{
		float *inputs[] = { mono };
		float *outputs[] = { left, right };
		IPLAudioBuffer input = { 1, FrameSize, inputs };
		IPLAudioBuffer output = { 2, FrameSize, outputs };
		IPLBinauralEffectParams params = {};
		params.direction.x = direction.x;
		params.direction.y = direction.y;
		params.direction.z = direction.IsZero() ? -1.0f : direction.z;
		params.interpolation = bilinear ? IPL_HRTFINTERPOLATION_BILINEAR : IPL_HRTFINTERPOLATION_NEAREST;
		params.spatialBlend = clamp( blend, 0.0f, 1.0f );
		params.hrtf = m_hrtf;
		if ( sampleRate == HRTFRate )
		{
			m_applyEffect( effect, &params, &input, &output );
			return;
		}

		// Legacy WAVs remain at their original rate in the Source mixer.
		// Resample only the signal entering and leaving the HRTF.
		const int factor = HRTFRate / sampleRate;
		const int sourceFrames = FrameSize / factor;
		float resampled[FrameSize], leftFull[FrameSize], rightFull[FrameSize];
		inputs[0] = resampled;
		outputs[0] = leftFull;
		outputs[1] = rightFull;
		for ( int offset = 0; offset < FrameSize; offset += sourceFrames )
		{
			for ( int i = 0; i < FrameSize; ++i )
			{
				const int index = offset + i / factor;
				const int next = index + 1 < FrameSize ? index + 1 : index;
				resampled[i] = mono[index] + ( mono[next] - mono[index] ) * ( ( i % factor ) / float( factor ) );
			}
			m_applyEffect( effect, &params, &input, &output );
			for ( int i = 0; i < sourceFrames; ++i )
			{
				float sumLeft = 0.0f, sumRight = 0.0f;
				for ( int sample = 0; sample < factor; ++sample )
				{
					sumLeft += leftFull[i * factor + sample];
					sumRight += rightFull[i * factor + sample];
				}
				left[offset + i] = sumLeft / factor;
				right[offset + i] = sumRight / factor;
			}
		}
	}

private:
	template <typename T> bool Load( T &function, const char *name )
	{
		function = reinterpret_cast<T>( GetProcAddress( m_module, name ) );
		return function != NULL;
	}

	IPLHRTF m_hrtf = NULL;
	HMODULE m_module;
	IPLContext m_context;
	decltype( &iplContextCreate ) m_createContext;
	decltype( &iplContextRelease ) m_releaseContext;
	decltype( &iplHRTFCreate ) m_createHRTF;
	decltype( &iplHRTFRelease ) m_releaseHRTF;
	decltype( &iplBinauralEffectCreate ) m_createEffect;
	decltype( &iplBinauralEffectRelease ) m_releaseEffect;
	decltype( &iplBinauralEffectApply ) m_applyEffect;
};

}
