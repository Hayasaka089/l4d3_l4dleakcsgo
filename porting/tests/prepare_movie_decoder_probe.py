"""Build a standalone harness around the production FFmpeg receive/drain loop.

Run generated probe as: probe.exe 24 clip.mp4 clip.webm clip.mkv clip.dat
Each clip must contain exactly the specified number of frames. Requires the
same FFmpeg headers/import libraries and DLLs as the game, plus a C++ compiler.
"""
from pathlib import Path

root = Path(__file__).resolve().parents[2]
source = (root / 'game/client/terror/gameui/video_services/ffmpeg_video_services.cpp').read_text()

def method(signature):
    start = source.index(signature)
    brace = source.index('{', start)
    depth = 1
    end = brace + 1
    while depth:
        depth += (source[end] == '{') - (source[end] == '}')
        end += 1
    return source[start:end]

decode = method('bool CFFmpegVideoMaterial::DecodeNextFrame()')
locate = method('VideoSystem_t CFFmpegVideoServices::LocateVideoSystemForPlayingFile(')
constructor = method('CFFmpegVideoServices::CFFmpegVideoServices()')
out = root / 'porting/build_validation/movie_decoder_probe.cpp'
out.write_text(r'''
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <cassert>
#include <string>
#include <vector>
#undef assert
#define assert(test) do { if (!(test)) { fprintf(stderr,"FAILED: %s at line %d\n",#test,__LINE__); exit(1); } } while (0)
extern "C" {
#include <libavformat/avformat.h>
#include <libavcodec/avcodec.h>
#include <libswscale/swscale.h>
#include <libavutil/imgutils.h>
}
#define MAX_PATH 260
#define FILTER_CULLPACK 0
typedef int VideoSystem_t;
typedef int VideoSystemFeature_t;
namespace VideoSystem { enum { NONE, BINK }; }
namespace VideoSystemFeature { enum { PLAY_VIDEO_FILE_IN_MATERIAL = 1 }; }
namespace VideoResult { enum { VIDEO_ERROR_OCCURED = 1 }; }
struct FileSystemStub {
 const char *RelativePathToFullPath(const char *,const char *,char *,int,int) { return NULL; }
};
static FileSystemStub *g_pFullFileSystem = NULL;
static const char *Q_strstr(const char *a,const char *b) { return strstr(a,b); }
static int Q_strlen(const char *text) { return int(strlen(text)); }
#define Q_memcpy memcpy
#define Q_stricmp _stricmp
struct CUtlString {
 std::string text;
 CUtlString(const char *value) : text(value) {}
 const char *String() const { return text.c_str(); }
};
struct ExtensionList {
 std::vector<CUtlString> values;
 int Count() const { return int(values.size()); }
 void AddToTail(const CUtlString &value) { values.push_back(value); }
 const CUtlString &operator[](int i) const { return values[i]; }
};
struct CFFmpegVideoServices {
 CFFmpegVideoServices();
 ExtensionList m_FileExtensions;
 VideoSystem_t LocateVideoSystemForPlayingFile(const char *,VideoSystemFeature_t);
};
struct CFFmpegVideoMaterial {
 AVFormatContext *m_pFormatContext = NULL;
 AVCodecContext *m_pCodecContext = NULL;
 AVFrame *m_pFrame = av_frame_alloc(), *m_pFrameRGB = av_frame_alloc();
 AVPacket *m_pPacket = av_packet_alloc();
 SwsContext *m_pSwsContext = NULL;
 int m_nVideoStreamIndex = -1, m_nFrameHeight = 0, m_nFrameWidth = 0;
 int m_nCurrentFrame = 0, m_LastResult = 0;
 float m_flCurrentTime = 0, m_flFrameRate = 24;
 bool m_bLooping = false, m_bDraining = false, m_bFinished = false, m_bNewFrameReady = false;
 bool DecodeNextFrame();
 bool Open(const char *path) {
  if(avformat_open_input(&m_pFormatContext,path,NULL,NULL)<0 || avformat_find_stream_info(m_pFormatContext,NULL)<0) return false;
  m_nVideoStreamIndex=av_find_best_stream(m_pFormatContext,AVMEDIA_TYPE_VIDEO,-1,-1,NULL,0);
  if(m_nVideoStreamIndex<0)return false;
  AVCodecParameters *params=m_pFormatContext->streams[m_nVideoStreamIndex]->codecpar;
  const AVCodec *codec=avcodec_find_decoder(params->codec_id);
  m_pCodecContext=avcodec_alloc_context3(codec);
  if(!codec || !m_pCodecContext || avcodec_parameters_to_context(m_pCodecContext,params)<0 || avcodec_open2(m_pCodecContext,codec,NULL)<0)return false;
  m_nFrameWidth=m_pCodecContext->width;m_nFrameHeight=m_pCodecContext->height;
  m_pSwsContext=sws_getContext(m_nFrameWidth,m_nFrameHeight,m_pCodecContext->pix_fmt,m_nFrameWidth,m_nFrameHeight,AV_PIX_FMT_RGBA,SWS_BILINEAR,NULL,NULL,NULL);
  return m_pSwsContext && av_image_alloc(m_pFrameRGB->data,m_pFrameRGB->linesize,m_nFrameWidth,m_nFrameHeight,AV_PIX_FMT_RGBA,1)>0;
 }
 ~CFFmpegVideoMaterial() {
  av_freep(&m_pFrameRGB->data[0]);av_frame_free(&m_pFrameRGB);av_frame_free(&m_pFrame);
  av_packet_free(&m_pPacket);sws_freeContext(m_pSwsContext);
  avcodec_free_context(&m_pCodecContext);avformat_close_input(&m_pFormatContext);
 }
};
''' + constructor + '\n' + locate + '\n' + decode + r'''
int main(int argc,char **argv) {
 if(argc<3)return 2;
 int expected=atoi(argv[1]); CFFmpegVideoServices services;
 const char *extensions[]={".bik",".mp4",".mkv",".webm",".avi"};
 for(const char *extension:extensions) {
  bool found=false;
  for(int i=0;i<services.m_FileExtensions.Count();++i)
   if(!Q_stricmp(extension,services.m_FileExtensions[i].String()))found=true;
  if(!found) fprintf(stderr,"Missing advertised extension: %s\n",extension);
  assert(found);
 }
 printf("PASS live FFmpeg extension enumeration: %d suffixes\n",services.m_FileExtensions.Count());
 assert(services.LocateVideoSystemForPlayingFile("missing-video.invalid",1)==VideoSystem::NONE);
 for(int i=2;i<argc;++i) {
  if(!strcmp(argv[i],"--reject")) {
   assert(++i<argc);assert(services.LocateVideoSystemForPlayingFile(argv[i],1)==VideoSystem::NONE);
   printf("PASS rejected non-video: %s\n",argv[i]);continue;
  }
  assert(services.LocateVideoSystemForPlayingFile(argv[i],1)==VideoSystem::BINK);
  assert(services.LocateVideoSystemForPlayingFile(argv[i],2)==VideoSystem::NONE);
  CFFmpegVideoMaterial video;assert(video.Open(argv[i]));
  int count=0;float previous=-1;
  while(video.DecodeNextFrame()) {
   assert(video.m_flCurrentTime>=previous);previous=video.m_flCurrentTime;
   assert(++count<=expected);
  }
  assert(count==expected && video.m_bFinished && !video.m_LastResult);
  video.m_bLooping=true;
  // Reopen the drained codec by seeking; then exercise two full automatic loops.
  AVStream *stream=video.m_pFormatContext->streams[video.m_nVideoStreamIndex];
  assert(av_seek_frame(video.m_pFormatContext,video.m_nVideoStreamIndex,stream->start_time==AV_NOPTS_VALUE?0:stream->start_time,AVSEEK_FLAG_BACKWARD)>=0);
  avcodec_flush_buffers(video.m_pCodecContext);video.m_bDraining=false;video.m_bFinished=false;
  for(int frame=0;frame<expected*2+1;++frame) assert(video.DecodeNextFrame());
  printf("PASS %s: %d frames incl. delayed output, PTS, EOF, 2 loops\n",argv[i],count);
 }
 return 0;
}
''')
print(out)

# Keep the intro audio/skip probe tied to the consolidated production source.
startup = (root / 'engine/sys_mainwind.cpp').read_text(encoding='utf-8')
helpers = []
for signature in ('struct TerrorMovieSkipState', 'class CTerrorMovieAudioMix'):
    start = startup.index(signature)
    brace = startup.index('{', start)
    depth, end = 1, brace + 1
    while depth:
        depth += (startup[end] == '{') - (startup[end] == '}')
        end += 1
    helpers.append(startup[start:end + 1])
(root / 'porting/build_validation/intro_audio_production.inc').write_text('\n'.join(helpers))
