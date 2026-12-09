#ifndef FFMPEG_VIDEO_SERVICES_H
#define FFMPEG_VIDEO_SERVICES_H

#include "video/ivideoservices.h"
#include "materialsystem/imaterialsystem.h"
#include "tier1/utlstring.h"
#include "tier0/threadtools.h"

extern "C"
{
#include <libavformat/avformat.h>
#include <libavcodec/avcodec.h>
#include <libswscale/swscale.h>
#include <libavutil/imgutils.h>
#include <libavutil/opt.h>
#include <libavutil/time.h>
#include <libavutil/channel_layout.h>
}

extern IVideoServices *g_pVideo;
class CFFmpegVideoMaterial;
class CFFmpegVideoAudio;

class CFFmpegVideoServices : public IVideoServices
{
  public:
	CFFmpegVideoServices();
	virtual ~CFFmpegVideoServices();

	virtual bool Connect( CreateInterfaceFn factory );
	virtual void Disconnect();
	virtual InitReturnVal_t Init();
	virtual void Shutdown();
	virtual void *QueryInterface( const char *pInterfaceName );

	virtual int GetAvailableVideoSystemCount()
	{
		return 1;
	}

	virtual VideoSystem_t GetAvailableVideoSystem( int n )
	{
		return ( n == 0 ) ? VideoSystem::BINK : VideoSystem::NONE;
	}

	virtual bool IsVideoSystemAvailable( VideoSystem_t videoSystem )
	{
		return videoSystem == VideoSystem::BINK;
	}

	virtual VideoSystemStatus_t GetVideoSystemStatus( VideoSystem_t videoSystem )
	{
		return videoSystem == VideoSystem::BINK ? VideoSystemStatus::OK : VideoSystemStatus::NOT_INSTALLED;
	}

	virtual VideoSystemFeature_t GetVideoSystemFeatures( VideoSystem_t videoSystem )
	{
		return videoSystem == VideoSystem::BINK ? VideoSystemFeature::PLAY_VIDEO_FILE_IN_MATERIAL
		                                        : VideoSystemFeature::NO_FEATURES;
	}

	virtual const char *GetVideoSystemName( VideoSystem_t videoSystem )
	{
		return videoSystem == VideoSystem::BINK ? "FFmpeg Video Decoder" : "";
	}

	virtual VideoSystem_t FindNextSystemWithFeature( VideoSystemFeature_t features,
	                                                 VideoSystem_t startAfter );
	virtual VideoResult_t GetLastResult()
	{
		return VideoResult::SUCCESS;
	}

	virtual int GetSupportedFileExtensionCount( VideoSystem_t videoSystem )
	{
		return videoSystem == VideoSystem::BINK ? m_FileExtensions.Count() : 0;
	}

	virtual const char *GetSupportedFileExtension( VideoSystem_t videoSystem, int extNum )
	{
		return videoSystem == VideoSystem::BINK && m_FileExtensions.IsValidIndex(extNum)
			? m_FileExtensions[extNum].String() : "";
	}

	virtual VideoSystemFeature_t GetSupportedFileExtensionFeatures( VideoSystem_t videoSystem, int extNum )
	{
		return videoSystem == VideoSystem::BINK && m_FileExtensions.IsValidIndex(extNum)
			? VideoSystemFeature::PLAY_VIDEO_FILE_IN_MATERIAL : VideoSystemFeature::NO_FEATURES;
	}

	virtual VideoSystem_t LocateVideoSystemForPlayingFile( const char *pFileName,
	                                                       VideoSystemFeature_t playMode );
	virtual VideoResult_t LocatePlayableVideoFile( const char *pSearchFileName, const char *pPathID,
	                                               VideoSystem_t *pPlaybackSystem, char *pPlaybackFileName,
	                                               int fileNameMaxLen, VideoSystemFeature_t playMode );
	virtual IVideoMaterial *CreateVideoMaterial( const char *pMaterialName, const char *pVideoFileName,
	                                             const char *pPathID, VideoPlaybackFlags_t playbackFlags,
	                                             VideoSystem_t videoSystem,
	                                             bool PlayAlternateIfNotAvailable );
	virtual VideoResult_t DestroyVideoMaterial( IVideoMaterial *pVideoMaterial );
	virtual int GetUniqueMaterialID()
	{
		return s_nNextMaterialID++;
	}

	virtual VideoResult_t IsRecordCodecAvailable( VideoSystem_t videoSystem, VideoEncodeCodec_t codec )
	{
		return VideoResult::FEATURE_NOT_AVAILABLE;
	}

	virtual IVideoRecorder *CreateVideoRecorder( VideoSystem_t videoSystem )
	{
		return NULL;
	}

	virtual VideoResult_t DestroyVideoRecorder( IVideoRecorder *pVideoRecorder )
	{
		return VideoResult::FEATURE_NOT_AVAILABLE;
	}

	virtual VideoResult_t PlayVideoFileFullScreen( const char *pFileName, const char *pPathID,
	                                               void *mainWindow, int windowWidth, int windowHeight,
	                                               int desktopWidth, int desktopHeight, bool windowed,
	                                               float forcedMinTime, VideoPlaybackFlags_t playbackFlags,
	                                               VideoSystem_t videoSystem,
	                                               bool PlayAlternateIfNotAvailable )
	{
		return VideoResult::FEATURE_NOT_AVAILABLE;
	}

	virtual VideoResult_t SoundDeviceCommand( VideoSoundDeviceOperation_t operation, void *pDevice,
	                                          void *pData, VideoSystem_t videoSystem )
	{
		return VideoResult::SUCCESS;
	}

	virtual const wchar_t *GetCodecName( VideoEncodeCodec_t nCodec )
	{
		return L"None";
	}

  private:
	static int s_nNextMaterialID;
	CUtlVector<CFFmpegVideoMaterial *> m_Materials;
	CUtlVector<CUtlString> m_FileExtensions;
};

class CFFmpegVideoMaterial : public IVideoMaterial
{
  public:
	CFFmpegVideoMaterial( const char *pMaterialName, const char *pVideoFileName, const char *pPathID,
	                      VideoPlaybackFlags_t flags = VideoPlaybackFlags::NO_AUDIO );
	virtual ~CFFmpegVideoMaterial();

	bool IsValid() const
	{
		return m_bInitialized;
	}

	// IVideoMaterial
	virtual const char *GetVideoFileName()
	{
		return m_szVideoFileName;
	}

	virtual VideoResult_t GetLastResult()
	{
		AUTO_LOCK( m_DecodeMutex );
		return m_LastResult;
	}

	virtual VideoFrameRate_t &GetVideoFrameRate()
	{
		return m_FrameRate;
	}

	virtual bool HasAudio();

	virtual bool SetVolume( float fVolume );

	virtual float GetVolume()
	{
		return m_flVolume;
	}

	virtual void SetMuted( bool bMuteState );
	virtual bool IsMuted()
	{
		return m_bMuted;
	}

	virtual VideoResult_t SoundDeviceCommand( VideoSoundDeviceOperation_t operation, void *pDevice,
	                                          void *pData )
	{
		return VideoResult::SUCCESS;
	}

	virtual bool IsVideoReadyToPlay()
	{
		return m_bInitialized;
	}

	virtual bool IsVideoPlaying()
	{
		return m_bPlaying;
	}

	virtual bool IsNewFrameReady()
	{
		AUTO_LOCK( m_DecodeMutex );
		return m_bNewFrameReady;
	}

	virtual bool IsFinishedPlaying()
	{
		AUTO_LOCK( m_DecodeMutex );
		return m_bFinished;
	}

	virtual bool StartVideo();
	virtual bool StopVideo();
	virtual void SetLooping( bool bLoopVideo )
	{
		AUTO_LOCK( m_DecodeMutex );
		m_bLooping = bLoopVideo;
	}

	virtual bool IsLooping()
	{
		AUTO_LOCK( m_DecodeMutex );
		return m_bLooping;
	}

	virtual void SetPaused( bool bPauseState );

	virtual bool IsPaused()
	{
		return m_bPaused;
	}

	virtual float GetVideoDuration()
	{
		return m_flDuration;
	}

	virtual int GetFrameCount()
	{
		return m_nFrameCount;
	}

	virtual bool SetFrame( int FrameNum );
	virtual int GetCurrentFrame()
	{
		AUTO_LOCK( m_DecodeMutex );
		return m_nCurrentFrame;
	}

	virtual bool SetTime( float flTime );
	virtual float GetCurrentVideoTime();
	virtual bool Update();
	virtual IMaterial *GetMaterial()
	{
		return NULL;
	}

	virtual void GetVideoTexCoordRange( float *pMaxU, float *pMaxV );
	virtual void GetVideoImageSize( int *pWidth, int *pHeight )
	{
		*pWidth = m_nFrameWidth;
		*pHeight = m_nFrameHeight;
	}

	int GetVGuiTextureID()
	{
		return m_nVGuiTextureID;
	}

	uint8_t *GetRGBBuffer()
	{
		AUTO_LOCK( m_DecodeMutex );
		return m_pRGBBuffer;
	}

	int GetWidth()
	{
		return m_nFrameWidth;
	}

	int GetHeight()
	{
		return m_nFrameHeight;
	}

	void ClearNewFrameFlag()
	{
		AUTO_LOCK( m_DecodeMutex );
		m_bNewFrameReady = false;
	}

  private:
	bool OpenVideo( const char *pFileName, const char *pPathID );
	void CloseVideo();
	bool DecodeNextFrame();
	bool ConvertCurrentFrame( uint8_t *pRGBBuffer );
	bool StartDecodeThread();
	void StopDecodeThread();
	static uintp DecodeThreadProc( void *pParam );
	CFFmpegVideoAudio *m_pAudio;
	VideoPlaybackFlags_t m_playbackFlags;
	float m_flVolume;
	bool m_bMuted;

	VideoResult_t m_LastResult;
	VideoFrameRate_t m_FrameRate;

	AVFormatContext *m_pFormatContext;
	AVCodecContext *m_pCodecContext;
	struct SwsContext *m_pSwsContext;
	AVFrame *m_pFrame;
	AVFrame *m_pFrameRGB;
	AVPacket *m_pPacket;
	int m_nVideoStreamIndex;

	int m_nVGuiTextureID;

	char m_szVideoFileName[MAX_PATH];
	char m_szMaterialName[MAX_PATH];

	int m_nFrameWidth;
	int m_nFrameHeight;
	int m_nFrameCount;
	int m_nCurrentFrame;
	float m_flDuration;
	float m_flFrameRate;
	float m_flCurrentTime;
	double m_flLastDecodeTime;
	double m_flPlaybackTime;

	bool m_bInitialized;
	bool m_bPlaying;
	bool m_bPaused;
	bool m_bLooping;
	bool m_bNewFrameReady;
	bool m_bDraining;
	bool m_bFinished;
	bool m_bAsyncDecode;
	bool m_bDecodeThreadExit;
	bool m_bDecodePending;
	bool m_bFramePendingUpload;

	uint8_t *m_pRGBBuffer;
	uint8_t *m_pRGBBufferBack;
	int m_nRGBBufferSize;

	CThreadMutex m_DecodeMutex;
	CThreadEvent m_DecodeEvent;
	ThreadHandle_t m_hDecodeThread;
};

void FFmpegVideoServices_Init();
void FFmpegVideoServices_Shutdown();

#endif // FFMPEG_VIDEO_SERVICES_H
