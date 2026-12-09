#if defined( TERROR_FFMPEG_GAMEUI )
#include "tier0/dbg.h"
#include "tier1/strtools.h"
#else
#include "cbase.h"
#endif
#ifndef NO_STEAM
#include "steam/steam_api.h"
extern CSteamAPIContext *steamapicontext;
#endif
#include "VGuiMatSurface/IMatSystemSurface.h"
#include "materialsystem/imaterial.h"
#include "materialsystem/imaterialvar.h"
#include "materialsystem/itexture.h"
#include "ffmpeg_video_services.h"
#include "materialsystem/imaterialsystem.h"
#include "filesystem.h"
#include "utllinkedlist.h"
#include "tier0/vprof.h"
#include "vgui_controls/Controls.h"
#include <vgui/ISurface.h>
#include "VGUIMatSurface/IMatSystemSurface.h"
#ifdef PLATFORM_WINDOWS
#include "winlite.h"
#include <mmsystem.h>
#include <ks.h>
#include <ksmedia.h>
extern "C" {
#include <libswresample/swresample.h>
}
#pragma comment(lib, "winmm.lib")
#endif

IVideoServices *g_pVideo = NULL;
extern IMaterialSystem *g_pMaterialSystem;
extern IFileSystem *g_pFullFileSystem;
extern IMatSystemSurface *g_pMatSystemSurface;

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

// A private audio cursor keeps video demux/reordering independent of PCM buffering.
class CFFmpegVideoAudio
{
public:
#ifdef PLATFORM_WINDOWS
	CFFmpegVideoAudio() : demux(NULL), decoder(NULL), resampler(NULL), frame(NULL), packet(NULL), device(NULL),
			stream(-1), channels(2), nextTime(0), lastTime(0), paused(true), eof(false), draining(false), packetPending(false) {}
	~CFFmpegVideoAudio() { Close(); }
	bool Open(const char *path)
	{
		if (avformat_open_input(&demux, path, NULL, NULL) < 0 || avformat_find_stream_info(demux, NULL) < 0) return false;
		const AVCodec *codec = NULL;
		stream = av_find_best_stream(demux, AVMEDIA_TYPE_AUDIO, -1, -1, &codec, 0);
		if (stream < 0 || !codec || !(decoder = avcodec_alloc_context3(codec)) ||
			avcodec_parameters_to_context(decoder, demux->streams[stream]->codecpar) < 0 || avcodec_open2(decoder, codec, NULL) < 0) return false;
		ConVarRef speakers( "snd_surround_speakers", true );
		const int speakerMode = speakers.IsValid() ? speakers.GetInt() : 2;
		// Source uses 0 for headphones, 2 for stereo, 4 for quad and 5 for
		// 5.1. The last value represents six actual output channels.
		channels = speakerMode == 1 ? 1 : speakerMode == 4 ? 4 : speakerMode == 5 ? 6 : 2;
		for ( ;; )
		{
			WAVEFORMATEXTENSIBLE format = {};
			format.Format.wFormatTag = channels > 2 ? WAVE_FORMAT_EXTENSIBLE : WAVE_FORMAT_PCM;
			format.Format.nChannels = channels;
			format.Format.nSamplesPerSec = 48000;
			format.Format.wBitsPerSample = 16;
			format.Format.nBlockAlign = channels * sizeof( short );
			format.Format.nAvgBytesPerSec = format.Format.nSamplesPerSec * format.Format.nBlockAlign;
			format.Format.cbSize = channels > 2 ? sizeof( format ) - sizeof( WAVEFORMATEX ) : 0;
			format.Samples.wValidBitsPerSample = 16;
			format.dwChannelMask = channels == 6 ? KSAUDIO_SPEAKER_5POINT1 :
				channels == 4 ? KSAUDIO_SPEAKER_QUAD : 0;
			format.SubFormat = KSDATAFORMAT_SUBTYPE_PCM;
			const MMRESULT result = waveOutOpen( &device, WAVE_MAPPER, &format.Format, 0, 0, CALLBACK_NULL );
			if ( result == MMSYSERR_NOERROR )
				break;
			device = NULL;
			if ( channels <= 2 )
			{
				Warning( "[FFVideo] waveOutOpen failed for %d channels (error %u)\n", channels, result );
				return false;
			}
			// Not every Windows audio endpoint accepts multichannel waveOut.
			// Keep movie audio audible via a real stereo downmix.
			DevMsg( "[FFVideo] waveOut rejected %d channels (error %u), using stereo\n", channels, result );
			channels = 2;
		}
		AVChannelLayout layout = {};
		const uint64_t mask = channels == 6 ? AV_CH_LAYOUT_5POINT1_BACK :
			channels == 4 ? AV_CH_LAYOUT_QUAD :
			channels == 1 ? AV_CH_LAYOUT_MONO : AV_CH_LAYOUT_STEREO;
		int ret = av_channel_layout_from_mask( &layout, mask );
		if ( ret >= 0 )
			ret = swr_alloc_set_opts2( &resampler, &layout, AV_SAMPLE_FMT_S16, 48000,
				&decoder->ch_layout, decoder->sample_fmt, decoder->sample_rate, 0, NULL );
		av_channel_layout_uninit( &layout );
		if ( ret < 0 || !resampler || swr_init( resampler ) < 0 )
			return false;
		frame = av_frame_alloc();
		packet = av_packet_alloc();
		if ( !frame || !packet )
			return false;
		waveOutPause(device);
			DevMsg( "[FFVideo] PCM output opened: %d channels, 48000 Hz, 16-bit\n", channels );
		return true;
	}
	void Close()
	{
		if (device) { waveOutReset(device); Reap(true); waveOutClose(device); device = NULL; }
		av_packet_free(&packet); av_frame_free(&frame); swr_free(&resampler);
		avcodec_free_context(&decoder); avformat_close_input(&demux);
	}
	void Pause(bool value)
	{
		if (!device || paused == value) return;
		if (value) waveOutPause(device); else waveOutRestart(device);
		paused = value;
	}
	void Seek(double time)
	{
		if (!device) return;
		waveOutReset(device); Reap(true);
		AVStream *s = demux->streams[stream];
		int64_t base = s->start_time == AV_NOPTS_VALUE ? 0 : s->start_time;
		int64_t ts = base + int64_t(time / av_q2d(s->time_base));
		eof = av_seek_frame(demux, stream, ts, AVSEEK_FLAG_BACKWARD) < 0;
		avcodec_flush_buffers(decoder); swr_close(resampler);
		if (swr_init(resampler) < 0) eof = true;
			av_packet_unref(packet); av_frame_unref(frame);
			draining = false; packetPending = false; nextTime = lastTime = time;
		if (paused) waveOutPause(device);
	}
	void Update(double time, float gain)
	{
		if (!device) return;
		Reap(false);
		if (time + 0.05 < lastTime || time > lastTime + 0.5) Seek(time);
		lastTime = time;
		// Apply gain to this movie's PCM only. WaveOut device volume can be
		// shared with other sounds, so never change the system's output gain.
		for (int work = 0; work < 256 && !eof && nextTime < time + 0.25 && blocks.Count() < 64; ++work)
		{
			int ret = avcodec_receive_frame(decoder, frame);
			if (ret == AVERROR(EAGAIN))
			{
				if (draining) { eof = true; break; }
					if (!packetPending)
					{
						ret = av_read_frame(demux, packet);
						if (ret == AVERROR(EAGAIN))
							continue;
						if (ret < 0)
						{
							draining = true;
							ret = avcodec_send_packet(decoder, NULL);
							if (ret < 0 && ret != AVERROR_EOF) eof = true;
							continue;
						}
						if (packet->stream_index != stream)
						{
							av_packet_unref(packet);
							continue;
						}
						packetPending = true;
					}
					ret = avcodec_send_packet(decoder, packet);
					if (ret != AVERROR(EAGAIN))
					{
						// EAGAIN means the decoder has not consumed this packet yet.
						// Preserve it until the next receive/send exchange.
						av_packet_unref(packet);
						packetPending = false;
						if (ret < 0) eof = true;
					}
				continue;
			}
			if (ret < 0) { eof = true; break; }
			int capacity = swr_get_out_samples(resampler, frame->nb_samples);
			if (capacity <= 0 || capacity > 480000) { av_frame_unref(frame); continue; }
			Block *block = new Block;
			V_memset(&block->header, 0, sizeof(WAVEHDR));
			block->pcm.SetCount(capacity * channels * 2);
			uint8_t *out[] = {block->pcm.Base()};
			int count = swr_convert(resampler, out, capacity, (const uint8_t **)frame->extended_data, frame->nb_samples);
			AVStream *s = demux->streams[stream];
			int64_t base = s->start_time == AV_NOPTS_VALUE ? 0 : s->start_time;
			double start = frame->best_effort_timestamp == AV_NOPTS_VALUE ? nextTime : (frame->best_effort_timestamp - base) * av_q2d(s->time_base);
			av_frame_unref(frame);
			if (count > 0)
			{
				nextTime = MAX(nextTime, start + double(count) / 48000);
				int skip = MIN(count, MAX(0, int((time - start) * 48000)));
				count -= skip;
				if (skip && count) V_memmove(block->pcm.Base(), block->pcm.Base()+skip*channels*2, count*channels*2);
					short *samples = (short *)block->pcm.Base();
					for (int i=0; i<count*channels; ++i) samples[i] = short(samples[i] * clamp(gain, 0.0f, 1.0f));
				block->header.lpData = (LPSTR)block->pcm.Base(); block->header.dwBufferLength = count*channels*2;
				if (count && waveOutPrepareHeader(device, &block->header, sizeof(WAVEHDR)) == MMSYSERR_NOERROR)
				{
					if (waveOutWrite(device, &block->header, sizeof(WAVEHDR)) == MMSYSERR_NOERROR) { blocks.AddToTail(block); block = NULL; }
					else waveOutUnprepareHeader(device, &block->header, sizeof(WAVEHDR));
				}
			}
			delete block;
		}
	}
private:
	struct Block { WAVEHDR header; CUtlVector<uint8_t> pcm; };
	void Reap(bool all)
	{
		for (int i=blocks.Count()-1; i>=0; --i)
			if (all || (blocks[i]->header.dwFlags & WHDR_DONE))
			{
				if (waveOutUnprepareHeader(device, &blocks[i]->header, sizeof(WAVEHDR)) != MMSYSERR_NOERROR) continue;
				delete blocks[i]; blocks.Remove(i);
			}
	}
	AVFormatContext *demux; AVCodecContext *decoder; SwrContext *resampler;
	AVFrame *frame; AVPacket *packet; HWAVEOUT device;
		int stream, channels; double nextTime, lastTime; bool paused, eof, draining, packetPending;
	CUtlVector<Block *> blocks;
#else
	bool Open(const char *) { return false; }
	void Pause(bool) {}
	void Seek(double) {}
	void Update(double, float) {}
#endif
};

// ============================================================================
// CFFmpegVideoServices
// ============================================================================

int CFFmpegVideoServices::s_nNextMaterialID = 1000;

CFFmpegVideoServices::CFFmpegVideoServices()
{
	avformat_network_init();
	// Report the formats in the loaded FFmpeg build instead of a BIK whitelist.
	void *iterator = NULL;
	const AVInputFormat *format;
	while ( (format = av_demuxer_iterate(&iterator)) != NULL )
	{
		const char *extensions = format->extensions;
		// Bink is probe-only in FFmpeg and publishes no suffix list.
		if (!extensions && !Q_stricmp(format->name, "bink")) extensions = "bik";
		while ( extensions && *extensions )
		{
			const char *comma = Q_strstr(extensions, ",");
			int length = comma ? int(comma - extensions) : Q_strlen(extensions);
			char extension[64];
			if ( length > 0 && length < sizeof(extension)-1 )
			{
				extension[0] = '.';
				Q_memcpy(extension+1, extensions, length); extension[length+1] = 0;
				bool duplicate = false;
				for (int i=0; i<m_FileExtensions.Count(); ++i)
					if (!Q_stricmp(extension, m_FileExtensions[i].String())) { duplicate = true; break; }
				if (!duplicate) m_FileExtensions.AddToTail(CUtlString(extension));
			}
			extensions = comma ? comma+1 : NULL;
		}
	}
}

CFFmpegVideoServices::~CFFmpegVideoServices()
{
	for ( int i = 0; i < m_Materials.Count(); i++ )
	{
		delete m_Materials[i];
	}
	m_Materials.RemoveAll();
	avformat_network_deinit();
}

bool CFFmpegVideoServices::Connect( CreateInterfaceFn factory )
{
	return true;
}

void CFFmpegVideoServices::Disconnect() {}

InitReturnVal_t CFFmpegVideoServices::Init()
{
	return INIT_OK;
}

void CFFmpegVideoServices::Shutdown() {}

void *CFFmpegVideoServices::QueryInterface( const char *pInterfaceName )
{
	if ( Q_strcmp( pInterfaceName, VIDEO_SERVICES_INTERFACE_VERSION ) == 0 )
		return static_cast<IVideoServices *>( this );
	return NULL;
}

VideoSystem_t CFFmpegVideoServices::FindNextSystemWithFeature( VideoSystemFeature_t features,
                                                               VideoSystem_t startAfter )
{
	if ( startAfter < VideoSystem::BINK && ( features & VideoSystemFeature::PLAY_VIDEO_FILE_IN_MATERIAL ) )
		return VideoSystem::BINK;
	return VideoSystem::NONE;
}

VideoSystem_t CFFmpegVideoServices::LocateVideoSystemForPlayingFile( const char *pFileName,
                                                                     VideoSystemFeature_t playMode )
{
	if ( !pFileName || !pFileName[0] ||
		(playMode & ~VideoSystemFeature::PLAY_VIDEO_FILE_IN_MATERIAL) )
		return VideoSystem::NONE;

	// Probe contents, not the suffix: MP4/MKV/WebM/AVI and extensionless files
	// all work when this FFmpeg build has a suitable video decoder.
	char localPath[MAX_PATH];
	const char *path = pFileName;
	if (g_pFullFileSystem && g_pFullFileSystem->RelativePathToFullPath(
		pFileName, "GAME", localPath, sizeof(localPath), FILTER_CULLPACK)) path = localPath;
	AVFormatContext *format = NULL;
	const AVCodec *decoder = NULL;
	bool supported = avformat_open_input(&format, path, NULL, NULL) >= 0 &&
		avformat_find_stream_info(format, NULL) >= 0 &&
		av_find_best_stream(format, AVMEDIA_TYPE_VIDEO, -1, -1, &decoder, 0) >= 0;
	avformat_close_input(&format);
	// BINK is the existing interface slot, retained for ABI compatibility.
	return supported ? VideoSystem::BINK : VideoSystem::NONE;
}

VideoResult_t CFFmpegVideoServices::LocatePlayableVideoFile( const char *pSearchFileName, const char *pPathID,
                                                             VideoSystem_t *pPlaybackSystem,
                                                             char *pPlaybackFileName, int fileNameMaxLen,
                                                             VideoSystemFeature_t playMode )
{
	if (pPlaybackSystem) *pPlaybackSystem = VideoSystem::NONE;
	if (pPlaybackFileName && fileNameMaxLen > 0) pPlaybackFileName[0] = 0;
	if ( !pSearchFileName || !pSearchFileName[0] || (pPlaybackFileName && fileNameMaxLen <= 0) )
		return VideoResult::BAD_INPUT_PARAMETERS;

	char szResolvedPath[MAX_PATH];
	const char *pSearchPath = pSearchFileName;

	if ( pPathID && g_pFullFileSystem )
	{
		if (!g_pFullFileSystem->RelativePathToFullPath(pSearchFileName, pPathID,
			szResolvedPath, sizeof(szResolvedPath), FILTER_CULLPACK)) return VideoResult::VIDEO_FILE_NOT_FOUND;
		pSearchPath = szResolvedPath;
	}

	VideoSystem_t system = LocateVideoSystemForPlayingFile( pSearchPath, playMode );
	if ( system == VideoSystem::NONE )
		return VideoResult::VIDEO_FILE_NOT_FOUND;

	if ( pPlaybackSystem )
		*pPlaybackSystem = system;
	if ( pPlaybackFileName )
		Q_strncpy( pPlaybackFileName, pSearchPath, fileNameMaxLen );

	return VideoResult::SUCCESS;
}

IVideoMaterial *CFFmpegVideoServices::CreateVideoMaterial( const char *pMaterialName,
                                                           const char *pVideoFileName, const char *pPathID,
                                                           VideoPlaybackFlags_t playbackFlags,
                                                           VideoSystem_t videoSystem,
                                                           bool PlayAlternateIfNotAvailable )
{
	CFFmpegVideoMaterial *pMaterial = new CFFmpegVideoMaterial( pMaterialName, pVideoFileName, pPathID, playbackFlags );

	if ( !pMaterial->IsValid() )
	{
		delete pMaterial;
		return NULL;
	}

	m_Materials.AddToTail( pMaterial );
	return pMaterial;
}

VideoResult_t CFFmpegVideoServices::DestroyVideoMaterial( IVideoMaterial *pVideoMaterial )
{
	if ( !pVideoMaterial )
		return VideoResult::BAD_INPUT_PARAMETERS;

	CFFmpegVideoMaterial *pFFMat = static_cast<CFFmpegVideoMaterial *>( pVideoMaterial );
	m_Materials.FindAndRemove( pFFMat );
	delete pFFMat;
	return VideoResult::SUCCESS;
}

// ============================================================================
// CFFmpegVideoMaterial
// ============================================================================

CFFmpegVideoMaterial::CFFmpegVideoMaterial( const char *pMaterialName, const char *pVideoFileName,
                                            const char *pPathID, VideoPlaybackFlags_t flags )
{
	m_pAudio = NULL;
	m_playbackFlags = flags;
	m_flVolume = 1.0f;
	m_bMuted = false;
	m_LastResult = VideoResult::SUCCESS;
	m_FrameRate.SetFPS( 30.0f );

	m_pFormatContext = NULL;
	m_pCodecContext = NULL;
	m_pSwsContext = NULL;
	m_pFrame = NULL;
	m_pFrameRGB = NULL;
	m_pPacket = NULL;
	m_nVideoStreamIndex = -1;

	m_nVGuiTextureID = -1;

	Q_strncpy( m_szVideoFileName, pVideoFileName, sizeof( m_szVideoFileName ) );
	Q_strncpy( m_szMaterialName, pMaterialName, sizeof( m_szMaterialName ) );

	m_nFrameWidth = 0;
	m_nFrameHeight = 0;
	m_nFrameCount = 0;
	m_nCurrentFrame = 0;
	m_flDuration = 0.0f;
	m_flFrameRate = 30.0f;
	m_flCurrentTime = 0.0f;
	m_flLastDecodeTime = 0.0f;
	m_flPlaybackTime = 0.0;

	m_bInitialized = false;
	m_bPlaying = false;
	m_bPaused = false;
	m_bLooping = true;
	m_bNewFrameReady = false;
	m_bDraining = false;
	m_bFinished = false;
	m_bAsyncDecode = ( flags & VideoPlaybackFlags::NO_AUDIO ) != 0;
	m_bDecodeThreadExit = false;
	m_bDecodePending = false;
	m_bFramePendingUpload = false;

	m_pRGBBuffer = NULL;
	m_pRGBBufferBack = NULL;
	m_nRGBBufferSize = 0;
	m_hDecodeThread = NULL;

	m_bInitialized = OpenVideo( pVideoFileName, pPathID );
	if ( !m_bInitialized )
	{
		m_LastResult = VideoResult::VIDEO_ERROR_OCCURED;
	}
}

bool CFFmpegVideoMaterial::HasAudio() { return m_pAudio != NULL; }
bool CFFmpegVideoMaterial::SetVolume(float volume) { m_flVolume = clamp(volume, 0.0f, 1.0f); return true; }
void CFFmpegVideoMaterial::SetMuted(bool muted) { m_bMuted = muted; }

CFFmpegVideoMaterial::~CFFmpegVideoMaterial()
{
	CloseVideo();
}

bool CFFmpegVideoMaterial::OpenVideo( const char *pFileName, const char *pPathID )
{
	char szResolvedPath[MAX_PATH];
	szResolvedPath[0] = 0;

	if ( g_pFullFileSystem )
	{
		g_pFullFileSystem->RelativePathToFullPath( pFileName, pPathID ? pPathID : "GAME", szResolvedPath,
		                                           sizeof( szResolvedPath ), FILTER_CULLPACK );
	}

	if ( !szResolvedPath[0] && g_pFullFileSystem )
	{
		g_pFullFileSystem->RelativePathToFullPath( pFileName, NULL, szResolvedPath, sizeof( szResolvedPath ),
		                                           FILTER_CULLPACK );
	}

#ifndef NO_STEAM
	// Movies are loose files in L4D2; app-id search paths may not be mounted.
	if ( !szResolvedPath[0] && steamapicontext && steamapicontext->SteamApps() )
	{
		char installPath[MAX_PATH];
		if ( steamapicontext->SteamApps()->GetAppInstallDir( 550, installPath, sizeof( installPath ) ) )
			Q_snprintf( szResolvedPath, sizeof( szResolvedPath ), "%s/left4dead2/%s", installPath,
			            pFileName );
	}
#endif
	if ( !szResolvedPath[0] )
	{
		Q_strncpy( szResolvedPath, pFileName, sizeof( szResolvedPath ) );
	}

	//	Msg("[FFVideo] Opening video: '%s'\n", szResolvedPath);

	int ret = avformat_open_input( &m_pFormatContext, szResolvedPath, NULL, NULL );
	if ( ret < 0 )
	{
		char errbuf[128];
		av_strerror( ret, errbuf, sizeof( errbuf ) );
		Warning( "[FFVideo] Failed to open '%s': %s\n", szResolvedPath, errbuf );
		return false;
	}

	ret = avformat_find_stream_info( m_pFormatContext, NULL );
	if ( ret < 0 )
	{
		//	//Warning("[FFVideo] Failed to find stream info for '%s'\n", szResolvedPath);
		avformat_close_input( &m_pFormatContext );
		m_pFormatContext = NULL;
		return false;
	}

	const AVCodec *bestDecoder = NULL;
	m_nVideoStreamIndex = av_find_best_stream(m_pFormatContext, AVMEDIA_TYPE_VIDEO, -1, -1, &bestDecoder, 0);

	if ( m_nVideoStreamIndex < 0 )
	{
		//Warning("[FFVideo] No video stream found in '%s'\n", szResolvedPath);
		avformat_close_input( &m_pFormatContext );
		m_pFormatContext = NULL;
		return false;
	}

	AVStream *pStream = m_pFormatContext->streams[m_nVideoStreamIndex];
	AVCodecParameters *pCodecPar = pStream->codecpar;

	const AVCodec *pCodec = avcodec_find_decoder( pCodecPar->codec_id );
	if ( !pCodec )
	{
		//Warning("[FFVideo] No decoder found for codec id %d in '%s'\n", pCodecPar->codec_id, szResolvedPath);
		avformat_close_input( &m_pFormatContext );
		m_pFormatContext = NULL;
		return false;
	}

	m_pCodecContext = avcodec_alloc_context3( pCodec );
	if ( !m_pCodecContext )
	{
		//Warning("[FFVideo] Failed to allocate codec context\n");
		avformat_close_input( &m_pFormatContext );
		m_pFormatContext = NULL;
		return false;
	}

	ret = avcodec_parameters_to_context( m_pCodecContext, pCodecPar );
	if ( ret < 0 )
	{
		//Warning("[FFVideo] Failed to copy codec params\n");
		avcodec_free_context( &m_pCodecContext );
		avformat_close_input( &m_pFormatContext );
		m_pCodecContext = NULL;
		m_pFormatContext = NULL;
		return false;
	}

	ret = avcodec_open2( m_pCodecContext, pCodec, NULL );
	if ( ret < 0 )
	{
		char errbuf[128];
		av_strerror( ret, errbuf, sizeof( errbuf ) );
		//Warning("[FFVideo] Failed to open codec: %s\n", errbuf);
		avcodec_free_context( &m_pCodecContext );
		avformat_close_input( &m_pFormatContext );
		m_pCodecContext = NULL;
		m_pFormatContext = NULL;
		return false;
	}

	m_nFrameWidth = m_pCodecContext->width;
	m_nFrameHeight = m_pCodecContext->height;

	if ( pStream->avg_frame_rate.den > 0 )
	{
		m_flFrameRate = av_q2d( pStream->avg_frame_rate );
	}

	else if ( pStream->r_frame_rate.den > 0 )
	{
		m_flFrameRate = av_q2d( pStream->r_frame_rate );
	}
	else
	{
		m_flFrameRate = 30.0f;
	}

	if ( m_flFrameRate < 1.0f )
		m_flFrameRate = 30.0f;

	m_FrameRate.SetFPS( m_flFrameRate );

	if ( m_pFormatContext->duration > 0 )
	{
		m_flDuration = (float)m_pFormatContext->duration / (float)AV_TIME_BASE;
	}

	else if ( pStream->duration > 0 )
	{
		m_flDuration = (float)pStream->duration * av_q2d( pStream->time_base );
	}
	else
	{
		m_flDuration = 0.0f;
	}

	m_nFrameCount = (int)( m_flDuration * m_flFrameRate );
	if ( m_nFrameCount < 1 )
		m_nFrameCount = 1;

	m_pFrame = av_frame_alloc();
	m_pFrameRGB = av_frame_alloc();

	if ( !m_pFrame || !m_pFrameRGB )
	{
		//Warning("[FFVideo] Failed to allocate frames\n");
		CloseVideo();
		return false;
	}

	// Use RGBA for VGUI surface compatibility
	// The menu video is converted at its native resolution. Fast bilinear avoids
	// paying for a scaling filter when only the pixel format changes.
	m_pSwsContext = sws_getContext( m_nFrameWidth, m_nFrameHeight, m_pCodecContext->pix_fmt, m_nFrameWidth,
	                                m_nFrameHeight, AV_PIX_FMT_RGBA, SWS_FAST_BILINEAR, NULL, NULL, NULL );

	if ( !m_pSwsContext )
	{
		//Warning("[FFVideo] Failed to create sws context\n");
		CloseVideo();
		return false;
	}

	m_nRGBBufferSize = av_image_get_buffer_size( AV_PIX_FMT_RGBA, m_nFrameWidth, m_nFrameHeight, 1 );
	m_pRGBBuffer = (uint8_t *)av_malloc( m_nRGBBufferSize );

	if ( !m_pRGBBuffer )
	{
		//Warning("[FFVideo] Failed to allocate RGB buffer\n");
		CloseVideo();
		return false;
	}

	// Silent menu movies can decode away from the GameUI thread. Keep a second
	// frame buffer so the worker never writes into the texture currently being
	// uploaded by the main thread. If allocation fails, retain the safe sync path.
	if ( m_bAsyncDecode )
	{
		m_pRGBBufferBack = (uint8_t *)av_malloc( m_nRGBBufferSize );
		if ( !m_pRGBBufferBack )
		{
			Warning( "[FFVideo] Could not allocate async frame buffer; using synchronous decode\n" );
			m_bAsyncDecode = false;
		}
	}

	av_image_fill_arrays( m_pFrameRGB->data, m_pFrameRGB->linesize, m_pRGBBuffer, AV_PIX_FMT_RGBA,
	                      m_nFrameWidth, m_nFrameHeight, 1 );

	m_pPacket = av_packet_alloc();
	if ( !m_pPacket )
	{
		//Warning("[FFVideo] Failed to allocate packet\n");
		CloseVideo();
		return false;
	}

	// Create a VGUI procedural texture ID for raw RGBA uploads.
	if ( vgui::surface() )
	{
		m_nVGuiTextureID = vgui::surface()->CreateNewTextureID( true );
	}

	if ( !DecodeNextFrame() || !ConvertCurrentFrame( m_pRGBBuffer ) )
	{
		CloseVideo();
		return false;
	}
	{
		AUTO_LOCK( m_DecodeMutex );
		m_bNewFrameReady = true;
		m_bFramePendingUpload = true;
	}

	// Upload first frame immediately
	if ( m_nVGuiTextureID >= 0 && vgui::surface() )
	{
		vgui::surface()->DrawSetTextureRGBA( m_nVGuiTextureID, m_pRGBBuffer, m_nFrameWidth, m_nFrameHeight );
		AUTO_LOCK( m_DecodeMutex );
		m_bFramePendingUpload = false;
	}

	if (!(m_playbackFlags & VideoPlaybackFlags::NO_AUDIO))
	{
		m_pAudio = new CFFmpegVideoAudio;
		if (!m_pAudio->Open(szResolvedPath)) { delete m_pAudio; m_pAudio = NULL; }
	}
	m_bPlaying = !(m_playbackFlags & VideoPlaybackFlags::DONT_AUTO_START_VIDEO);
	{
		AUTO_LOCK( m_DecodeMutex );
		m_flLastDecodeTime = Plat_FloatTime();
	}

	return true;
}

void CFFmpegVideoMaterial::CloseVideo()
{
	StopDecodeThread();
	delete m_pAudio; m_pAudio = NULL;
	if ( m_pRGBBuffer )
	{
		av_free( m_pRGBBuffer );
		m_pRGBBuffer = NULL;
	}
	if ( m_pRGBBufferBack )
	{
		av_free( m_pRGBBufferBack );
		m_pRGBBufferBack = NULL;
	}

	if ( m_pPacket )
	{
		av_packet_free( &m_pPacket );
	}

	if ( m_pFrameRGB )
	{
		av_frame_free( &m_pFrameRGB );
	}

	if ( m_pFrame )
	{
		av_frame_free( &m_pFrame );
	}

	if ( m_pSwsContext )
	{
		sws_freeContext( m_pSwsContext );
		m_pSwsContext = NULL;
	}

	if ( m_pCodecContext )
	{
		avcodec_free_context( &m_pCodecContext );
	}

	if ( m_pFormatContext )
	{
		avformat_close_input( &m_pFormatContext );
	}

	if ( m_nVGuiTextureID >= 0 && vgui::surface() )
		vgui::surface()->DestroyTextureID( m_nVGuiTextureID );
	m_nVGuiTextureID = -1;
}

bool CFFmpegVideoMaterial::DecodeNextFrame()
{
	VPROF_BUDGET( "FFmpegVideoMaterial::DecodeNextFrame", VPROF_BUDGETGROUP_OTHER_VGUI );
	if ( !m_pFormatContext || !m_pCodecContext )
		return false;

	bool rewound = false;
	while ( true )
	{
        // Drain every output frame before sending another packet. H.264/HEVC
        // can buffer/reorder frames and need a NULL packet at end of input.
        int ret = avcodec_receive_frame(m_pCodecContext, m_pFrame);
        if (ret == AVERROR_EOF)
        {
			bool bLooping;
			{
				AUTO_LOCK( m_DecodeMutex );
				bLooping = m_bLooping;
			}
			if (!bLooping || rewound)
			{
				AUTO_LOCK( m_DecodeMutex );
				m_bFinished = true;
				return false;
			}
            AVStream *stream = m_pFormatContext->streams[m_nVideoStreamIndex];
            int64_t beginning = stream->start_time == AV_NOPTS_VALUE ? 0 : stream->start_time;
            if (av_seek_frame(m_pFormatContext, m_nVideoStreamIndex, beginning, AVSEEK_FLAG_BACKWARD) < 0)
			{
				AUTO_LOCK( m_DecodeMutex );
				m_bFinished = true;
				return false;
			}
            avcodec_flush_buffers(m_pCodecContext);
            m_bDraining = false;
            // The decoder has entered a new loop. Discard the previous loop's
            // clock so Update does not try to catch up to its end again.
			{
				AUTO_LOCK( m_DecodeMutex );
				m_nCurrentFrame = 0;
				m_flCurrentTime = 0.0f;
				m_flPlaybackTime = 0.0;
				m_flLastDecodeTime = Plat_FloatTime();
			}
            if (m_pAudio) m_pAudio->Seek(0.0);
            rewound = true;
            continue;
        }
        if (ret == AVERROR(EAGAIN))
        {
			if (m_bDraining)
			{
				AUTO_LOCK( m_DecodeMutex );
				m_bFinished = true;
				return false;
			}
            do
            {
                ret = av_read_frame(m_pFormatContext, m_pPacket);
                if (ret < 0) break;
                if (m_pPacket->stream_index == m_nVideoStreamIndex) break;
                av_packet_unref(m_pPacket);
            } while (true);
            if (ret < 0)
            {
                ret = avcodec_send_packet(m_pCodecContext, NULL);
                m_bDraining = true;
            }
            else
            {
                ret = avcodec_send_packet(m_pCodecContext, m_pPacket);
                av_packet_unref(m_pPacket);
            }
            if (ret < 0 && ret != AVERROR_EOF)
			{
				AUTO_LOCK( m_DecodeMutex );
				m_LastResult = VideoResult::VIDEO_ERROR_OCCURED;
				m_bFinished = true;
				return false;
			}
            continue;
        }
        if (ret < 0)
		{
			AUTO_LOCK( m_DecodeMutex );
			m_LastResult = VideoResult::VIDEO_ERROR_OCCURED;
			m_bFinished = true;
			return false;
		}
		{
				int nCurrentFrame;
				{
					AUTO_LOCK( m_DecodeMutex );
					nCurrentFrame = ++m_nCurrentFrame;
				}
            AVStream *stream = m_pFormatContext->streams[m_nVideoStreamIndex];
            int64_t beginning = stream->start_time == AV_NOPTS_VALUE ? 0 : stream->start_time;
				const float flCurrentTime = m_pFrame->best_effort_timestamp == AV_NOPTS_VALUE
					? (float)nCurrentFrame / m_flFrameRate
					: float((m_pFrame->best_effort_timestamp - beginning) * av_q2d(stream->time_base));
				{
					AUTO_LOCK( m_DecodeMutex );
					m_flCurrentTime = flCurrentTime;
				}
			return true;
		}
	}

	return false;
}

bool CFFmpegVideoMaterial::ConvertCurrentFrame( uint8_t *pRGBBuffer )
{
	VPROF_BUDGET( "CFFmpegVideoMaterial::ConvertCurrentFrame", VPROF_BUDGETGROUP_OTHER_VGUI );
	if ( !m_pFrame || !m_pFrameRGB || !m_pSwsContext || !pRGBBuffer )
		return false;

	av_image_fill_arrays( m_pFrameRGB->data, m_pFrameRGB->linesize, pRGBBuffer, AV_PIX_FMT_RGBA,
	                      m_nFrameWidth, m_nFrameHeight, 1 );

	// Catch-up can decode several frames in one Update(). Convert only the
	// newest frame; converting every intermediate frame needlessly walks the
	// full image and fills its alpha channel multiple times.
	int nConvertedRows;
	{
		VPROF_BUDGET( "FFmpegVideoMaterial::sws_scale", VPROF_BUDGETGROUP_OTHER_VGUI );
		nConvertedRows = sws_scale( m_pSwsContext, m_pFrame->data, m_pFrame->linesize, 0, m_nFrameHeight,
		                           m_pFrameRGB->data, m_pFrameRGB->linesize );
	}
	if ( nConvertedRows <= 0 )
	{
		AUTO_LOCK( m_DecodeMutex );
		m_LastResult = VideoResult::VIDEO_ERROR_OCCURED;
		return false;
	}

	// Bink files decoded through FFmpeg can leave alpha undefined/zero.
	// VGUI respects alpha in DrawSetTextureRGBA, so force an opaque frame.
	{
		VPROF_BUDGET( "FFmpegVideoMaterial::AlphaFill", VPROF_BUDGETGROUP_OTHER_VGUI );
		for ( int y = 0; y < m_nFrameHeight; ++y )
		{
			uint8_t *pRow = m_pFrameRGB->data[0] + y * m_pFrameRGB->linesize[0];
			for ( int x = 0; x < m_nFrameWidth; ++x )
			{
				pRow[x * 4 + 3] = 255;
			}
		}
	}

	return true;
}

bool CFFmpegVideoMaterial::StartDecodeThread()
{
	if ( !m_bAsyncDecode || !m_pRGBBufferBack || m_hDecodeThread )
		return m_hDecodeThread != NULL;

	{
		AUTO_LOCK( m_DecodeMutex );
		m_bDecodeThreadExit = false;
		m_bDecodePending = false;
	}

	m_hDecodeThread = CreateSimpleThread( DecodeThreadProc, this );
	if ( !m_hDecodeThread )
	{
		Warning( "[FFVideo] Could not create decode worker; using synchronous decode\n" );
		m_bAsyncDecode = false;
		return false;
	}

	ThreadSetDebugName( m_hDecodeThread, "FFmpegVideoDecode" );
	return true;
}

void CFFmpegVideoMaterial::StopDecodeThread()
{
	ThreadHandle_t hThread = m_hDecodeThread;
	if ( !hThread )
		return;

	{
		AUTO_LOCK( m_DecodeMutex );
		m_bDecodeThreadExit = true;
	}
	m_DecodeEvent.Set();
	ThreadJoin( hThread );
	ReleaseThreadHandle( hThread );
	m_hDecodeThread = NULL;

	{
		AUTO_LOCK( m_DecodeMutex );
		m_bDecodeThreadExit = false;
		m_bDecodePending = false;
	}
}

uintp CFFmpegVideoMaterial::DecodeThreadProc( void *pParam )
{
	CFFmpegVideoMaterial *pMaterial = static_cast<CFFmpegVideoMaterial *>( pParam );
	ThreadSetDebugName( "FFmpegVideoDecode" );

	for ( ;; )
	{
		pMaterial->m_DecodeEvent.Wait();
		{
			AUTO_LOCK( pMaterial->m_DecodeMutex );
			if ( pMaterial->m_bDecodeThreadExit )
				break;
		}

		bool bDecodedFrame = false;
		for ( int i = 0; i < 3; ++i )
		{
			bool bShouldDecode;
			{
				AUTO_LOCK( pMaterial->m_DecodeMutex );
				bShouldDecode = !pMaterial->m_bDecodeThreadExit && !pMaterial->m_bFinished &&
				                pMaterial->m_flCurrentTime < pMaterial->m_flPlaybackTime;
			}
			if ( !bShouldDecode || !pMaterial->DecodeNextFrame() )
				break;
			bDecodedFrame = true;
		}

		if ( bDecodedFrame )
		{
			uint8_t *pBackBuffer = NULL;
			{
				AUTO_LOCK( pMaterial->m_DecodeMutex );
				if ( pMaterial->m_bDecodeThreadExit )
				{
					pMaterial->m_bDecodePending = false;
					break;
				}
				pBackBuffer = pMaterial->m_pRGBBufferBack;
			}

			if ( pBackBuffer && pMaterial->ConvertCurrentFrame( pBackBuffer ) )
			{
				AUTO_LOCK( pMaterial->m_DecodeMutex );
				if ( !pMaterial->m_bDecodeThreadExit )
				{
					uint8_t *pOldFrontBuffer = pMaterial->m_pRGBBuffer;
					pMaterial->m_pRGBBuffer = pMaterial->m_pRGBBufferBack;
					pMaterial->m_pRGBBufferBack = pOldFrontBuffer;
					pMaterial->m_bFramePendingUpload = true;
					pMaterial->m_bNewFrameReady = true;
				}
				pMaterial->m_bDecodePending = false;
			}
			else
			{
				AUTO_LOCK( pMaterial->m_DecodeMutex );
				if ( !pMaterial->m_bFinished )
				{
					pMaterial->m_LastResult = VideoResult::VIDEO_ERROR_OCCURED;
					pMaterial->m_bFinished = true;
				}
				pMaterial->m_bDecodePending = false;
			}
		}
		else
		{
			AUTO_LOCK( pMaterial->m_DecodeMutex );
			pMaterial->m_bDecodePending = false;
		}
	}

	return 0;
}

bool CFFmpegVideoMaterial::StartVideo()
{
	m_bPlaying = true;
	m_bPaused = false;
	if (m_pAudio) m_pAudio->Pause(false);
	{
		AUTO_LOCK( m_DecodeMutex );
		m_flLastDecodeTime = Plat_FloatTime();
	}
	if ( m_bAsyncDecode )
		StartDecodeThread();
	return true;
}

void CFFmpegVideoMaterial::SetPaused( bool pause )
{
	if ( pause != m_bPaused )
	{
		// Do not count time spent paused, or turn a pause into a catch-up burst.
		{
			AUTO_LOCK( m_DecodeMutex );
			m_flLastDecodeTime = Plat_FloatTime();
		}
		m_bPaused = pause;
		if (m_pAudio) m_pAudio->Pause(pause || !m_bPlaying);
	}
}

bool CFFmpegVideoMaterial::StopVideo()
{
	m_bPlaying = false;
	if (m_pAudio)
	{
		double flPlaybackTime;
		{
			AUTO_LOCK( m_DecodeMutex );
			flPlaybackTime = m_flPlaybackTime;
		}
		m_pAudio->Pause(true);
		m_pAudio->Seek(flPlaybackTime);
	}
	return true;
}

bool CFFmpegVideoMaterial::SetFrame( int FrameNum )
{
	if ( !m_pFormatContext || !m_pCodecContext )
		return false;

	const bool bRestartDecodeThread = m_hDecodeThread != NULL;
	if ( bRestartDecodeThread )
		StopDecodeThread();

	if ( FrameNum < 0 )
		FrameNum = 0;

	float flTargetTime = (float)FrameNum / m_flFrameRate;
	int64_t ts = ( int64_t )( flTargetTime * AV_TIME_BASE );
	if (av_seek_frame( m_pFormatContext, -1, ts, AVSEEK_FLAG_BACKWARD ) < 0)
	{
		if ( bRestartDecodeThread ) StartDecodeThread();
		return false;
	}
	m_bDraining = false;
	avcodec_flush_buffers( m_pCodecContext );

	{
		AUTO_LOCK( m_DecodeMutex );
		m_bFinished = false;
		m_nCurrentFrame = FrameNum;
		m_flCurrentTime = flTargetTime;
		m_flPlaybackTime = flTargetTime;
		m_flLastDecodeTime = Plat_FloatTime();
	}
	if (m_pAudio) m_pAudio->Seek(flTargetTime);
	const bool bSuccess = DecodeNextFrame() && ConvertCurrentFrame( m_pRGBBuffer );
	if ( bSuccess )
	{
		AUTO_LOCK( m_DecodeMutex );
		m_bNewFrameReady = true;
		m_bFramePendingUpload = true;
	}
	if ( bRestartDecodeThread ) StartDecodeThread();
	return bSuccess;
}

bool CFFmpegVideoMaterial::SetTime( float flTime )
{
	if ( !m_pFormatContext || !m_pCodecContext )
		return false;

	int nTargetFrame = (int)( flTime * m_flFrameRate );
	return SetFrame( nTargetFrame );
}

float CFFmpegVideoMaterial::GetCurrentVideoTime()
{
	AUTO_LOCK( m_DecodeMutex );
	return float( m_flPlaybackTime );
}

void CFFmpegVideoMaterial::GetVideoTexCoordRange( float *pMaxU, float *pMaxV )
{
	*pMaxU = *pMaxV = 1.0f;
	if ( m_nVGuiTextureID < 0 || !g_pMatSystemSurface )
		return;
	IMaterial *pMaterial = g_pMatSystemSurface->DrawGetTextureMaterial( m_nVGuiTextureID );
	if ( !pMaterial || pMaterial->IsErrorMaterial() )
		return;
	bool found = false;
	IMaterialVar *pBaseTexture = pMaterial->FindVar( "$basetexture", &found, false );
	ITexture *pTexture = found && pBaseTexture ? pBaseTexture->GetTextureValue() : NULL;
	if ( pTexture && pTexture->GetActualWidth() > 0 && pTexture->GetActualHeight() > 0 )
	{
		*pMaxU = MIN( 1.0f, (float)m_nFrameWidth / pTexture->GetActualWidth() );
		*pMaxV = MIN( 1.0f, (float)m_nFrameHeight / pTexture->GetActualHeight() );
	}
}

bool CFFmpegVideoMaterial::Update()
{
	VPROF_BUDGET( "CFFmpegVideoMaterial::Update", VPROF_BUDGETGROUP_OTHER_VGUI );
	if ( !m_bPlaying || m_bPaused || !m_bInitialized )
		return false;

	if ( m_bAsyncDecode && !m_hDecodeThread )
		StartDecodeThread();

	const double flNow = Plat_FloatTime();
	double flLastDecodeTime;
	{
		AUTO_LOCK( m_DecodeMutex );
		flLastDecodeTime = m_flLastDecodeTime;
	}
	const double flElapsed = MAX( 0.0, flNow - flLastDecodeTime );

	if ( m_bAsyncDecode && m_hDecodeThread )
	{
		bool bSignalDecode = false;
		bool bFinished = false;
		{
			AUTO_LOCK( m_DecodeMutex );
			// Keep the playback clock on the GameUI thread. The worker only reads
			// this target and publishes decoded frames through the back buffer.
			if ( flElapsed > 0.25 )
				m_flPlaybackTime = m_flCurrentTime;
			else
				m_flPlaybackTime += flElapsed;
			m_flLastDecodeTime = flNow;

			// Texture/material-system calls stay on the GameUI thread. Hold the
			// mutex only while consuming the front buffer so the worker cannot swap
			// it out from under the upload.
			if ( m_bFramePendingUpload && m_nVGuiTextureID >= 0 && m_pRGBBuffer && vgui::surface() )
			{
				VPROF_BUDGET( "FFmpegVideoMaterial::TextureUpload", VPROF_BUDGETGROUP_OTHER_VGUI );
				vgui::surface()->DrawUpdateRegionTextureRGBA( m_nVGuiTextureID, 0, 0, m_pRGBBuffer, m_nFrameWidth,
				                                              m_nFrameHeight, IMAGE_FORMAT_RGBA8888 );
				m_bFramePendingUpload = false;
			}

			if ( !m_bFinished && !m_bDecodePending && m_flCurrentTime < m_flPlaybackTime )
			{
				m_bDecodePending = true;
				bSignalDecode = true;
			}
			bFinished = m_bFinished;
		}

		if ( bSignalDecode )
		m_DecodeEvent.Set();

		return !bFinished;
	}

	// Discard time spent on a loading screen or during a long rendering stall.
	{
		AUTO_LOCK( m_DecodeMutex );
		if ( flElapsed > 0.25 )
			m_flPlaybackTime = m_flCurrentTime;
		else
			m_flPlaybackTime += flElapsed;
		m_flLastDecodeTime = flNow;
	}
	bool bNewFrame = false;
	// Catch up without tying movie speed to host FPS. Keep the decode burst
	// bounded and convert only the newest frame to RGBA before uploading it.
	for ( int i = 0; i < 3; ++i )
	{
		bool bNeedDecode;
		{
			AUTO_LOCK( m_DecodeMutex );
			bNeedDecode = !m_bFinished && m_flCurrentTime < m_flPlaybackTime;
		}
		if ( !bNeedDecode )
			break;
		if ( !DecodeNextFrame() ) break;
		bNewFrame = true;
	}
	if ( bNewFrame && ConvertCurrentFrame( m_pRGBBuffer ) )
	{
		{
			AUTO_LOCK( m_DecodeMutex );
			m_bNewFrameReady = true;
		}
		if ( m_nVGuiTextureID >= 0 && m_pRGBBuffer && vgui::surface() )
		{
				VPROF_BUDGET( "FFmpegVideoMaterial::TextureUpload", VPROF_BUDGETGROUP_OTHER_VGUI );
			vgui::surface()->DrawUpdateRegionTextureRGBA( m_nVGuiTextureID, 0, 0, m_pRGBBuffer, m_nFrameWidth,
			                                              m_nFrameHeight, IMAGE_FORMAT_RGBA8888 );
		}
	}
	if (m_pAudio)
	{
		bool bFinished;
		double flPlaybackTime;
		{
			AUTO_LOCK( m_DecodeMutex );
			bFinished = m_bFinished;
			flPlaybackTime = m_flPlaybackTime;
		}
		if (bFinished) m_pAudio->Pause(true);
		else { m_pAudio->Update(flPlaybackTime, m_bMuted ? 0.0f : m_flVolume); m_pAudio->Pause(false); }
	}
	return !IsFinishedPlaying();
}

// ============================================================================
// Global init/shutdown
// ============================================================================

static CFFmpegVideoServices *g_pFFmpegVideoServices = NULL;

void FFmpegVideoServices_Init()
{
	if ( g_pFFmpegVideoServices )
		return;

	g_pFFmpegVideoServices = new CFFmpegVideoServices();
	g_pFFmpegVideoServices->Init();

	g_pVideo = g_pFFmpegVideoServices;

	Msg( "[FFVideo] FFmpeg video services initialized (g_pVideo = %p)\n", g_pVideo );
}

void FFmpegVideoServices_Shutdown()
{
	if ( g_pFFmpegVideoServices )
	{
		g_pVideo = NULL;
		g_pFFmpegVideoServices->Shutdown();
		delete g_pFFmpegVideoServices;
		g_pFFmpegVideoServices = NULL;
	}
}
