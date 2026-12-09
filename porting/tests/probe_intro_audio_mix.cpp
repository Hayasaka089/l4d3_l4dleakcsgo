#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <vector>
#include <algorithm>
extern "C" {
#include <libavformat/avformat.h>
#include <libavcodec/avcodec.h>
#include <libswresample/swresample.h>
}
#define MIN(a,b) ((a)<(b)?(a):(b))
#define MAX(a,b) ((a)>(b)?(a):(b))
#define Q_stricmp _stricmp
template<class T> T clamp(T v,T lo,T hi) {return std::min(hi,std::max(lo,v));}
template<class T> struct CUtlVector {
 std::vector<T> data;
 int Count() const {return int(data.size());}
 T *Base() {return data.data();}
 T &operator[](int i) {return data[i];}
 void SetCount(int count) {data.resize(count);}
 void AddToTail(T value) {data.push_back(value);}
 void AddMultipleToTail(int count,const T *values) {data.insert(data.end(),values,values+count);}
 void RemoveMultiple(int first,int count) {data.erase(data.begin()+first,data.begin()+first+count);}
 void PurgeAndDeleteElements() {for(T value:data)delete value;data.clear();}
};
#include "../build_validation/intro_audio_production.inc"
int main(int argc,char **argv) {
 if(argc!=4)return 2;
 TerrorMovieSkipState skip;
 if(!skip.Update(false,true,false,0))return 3; // A fresh X skips even without a prompt.
 skip.Update(false,false,false,0);
 if(skip.Update(true,false,false,1) || !skip.Visible(1))return 4;
 if(skip.Update(true,false,false,1.1))return 5; // Holding space cannot skip.
 if(!skip.Update(false,true,false,1.2))return 6;
 skip.Reset(true,true,false);
 if(skip.Update(true,true,false,1))return 7; // Held keys don't skip next movie.
 skip.Update(false,false,false,1);
 skip.Update(true,false,false,2);
 if(!skip.Update(false,true,false,6))return 8; // Expired prompt cannot disable skipping.
 skip.Reset(false,false,false);skip.Update(true,false,false,0);
 if(skip.Alpha(2.9)!=255 || skip.Alpha(3.4)<=0 || skip.Alpha(3.4)>=255 || skip.Alpha(4)!=0)return 13;
 // Valve -> L4D2: held skip is ignored, release/repress skips the new movie.
 skip.Reset(false,true,false);
 if(skip.Update(false,true,false,10))return 14;
 if(skip.Update(false,false,false,10.1))return 15;
 if(!skip.Update(false,true,false,10.2))return 16;
 skip.Reset(false,false,false);
 if(skip.Update(true,false,false,20))return 17;
 skip.Update(false,false,false,20.1);
 if(!skip.Update(true,false,false,20.2))return 18;
 AVFormatContext *format=NULL;
 if(avformat_open_input(&format,argv[1],NULL,NULL)<0 || avformat_find_stream_info(format,NULL)<0)return 9;
 CTerrorMovieAudioMix mix;
 if(!mix.Open(format) || mix.TrackCount()!=atoi(argv[3]))return 10;
 FILE *file=NULL;fopen_s(&file,argv[2],"wb");if(!file)return 11;
 AVPacket *packet=av_packet_alloc();CUtlVector<uint8_t> pcm;long long bytes=0;
 while(av_read_frame(format,packet)>=0) {
  mix.Submit(packet);
  if(mix.TakeMixed(pcm)){fwrite(pcm.Base(),1,pcm.Count(),file);bytes+=pcm.Count();}
  av_packet_unref(packet);
 }
 mix.Submit(NULL);
 if(mix.TakeMixed(pcm)){fwrite(pcm.Base(),1,pcm.Count(),file);bytes+=pcm.Count();}
 fclose(file);av_packet_free(&packet);avformat_close_input(&format);
 printf("PASS skip edges/expiry; %d audio tracks, %lld stereo PCM frames\n",mix.TrackCount(),bytes/4);
 return bytes>0?0:12;
}
