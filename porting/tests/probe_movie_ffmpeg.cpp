// Native decoder smoke test: BIK video/audio, RGBA conversion, stereo PCM and seek.
#include <cstdio>
extern "C" {
#include <libavformat/avformat.h>
#include <libavcodec/avcodec.h>
#include <libswscale/swscale.h>
#include <libswresample/swresample.h>
#include <libavutil/imgutils.h>
}
static bool Probe(const char *path)
{
	AVFormatContext *format = NULL;
	if(avformat_open_input(&format,path,NULL,NULL)<0 || avformat_find_stream_info(format,NULL)<0) return false;
	bool good = true;
	for(int type=0;type<2;++type)
	{
		int stream=av_find_best_stream(format,type==0?AVMEDIA_TYPE_VIDEO:AVMEDIA_TYPE_AUDIO,-1,-1,NULL,0);
		if(stream<0) {good=false;break;}
		const AVCodec *codec=avcodec_find_decoder(format->streams[stream]->codecpar->codec_id);
		AVCodecContext *context=avcodec_alloc_context3(codec);
		if(!context || avcodec_parameters_to_context(context,format->streams[stream]->codecpar)<0 || avcodec_open2(context,codec,NULL)<0) {good=false; avcodec_free_context(&context);break;}
		AVFrame *frame=av_frame_alloc(); AVPacket *packet=av_packet_alloc();
		int decoded=0;
		av_seek_frame(format,stream,0,AVSEEK_FLAG_BACKWARD);
		while(decoded<3 && av_read_frame(format,packet)>=0)
		{
			if(packet->stream_index==stream && avcodec_send_packet(context,packet)>=0)
				while(avcodec_receive_frame(context,frame)>=0)
				{
					if(type==0)
					{
						SwsContext *scale=sws_getContext(context->width,context->height,context->pix_fmt,context->width,context->height,AV_PIX_FMT_RGBA,SWS_BILINEAR,NULL,NULL,NULL);
						uint8_t *data[4]={};int stride[4]={};
						int allocated=av_image_alloc(data,stride,context->width,context->height,AV_PIX_FMT_RGBA,1);
						if(!scale || allocated<0 || sws_scale(scale,frame->data,frame->linesize,0,context->height,data,stride)!=context->height) good=false;
						sws_freeContext(scale);av_freep(&data[0]);
					}
					else
					{
						SwrContext *resample=NULL;AVChannelLayout stereo=AV_CHANNEL_LAYOUT_STEREO;
						if(swr_alloc_set_opts2(&resample,&stereo,AV_SAMPLE_FMT_S16,48000,&context->ch_layout,context->sample_fmt,context->sample_rate,0,NULL)<0 || swr_init(resample)<0) good=false;
						else {
							int capacity=swr_get_out_samples(resample,frame->nb_samples);
							uint8_t *pcm=(uint8_t *)av_malloc(capacity*4);
							if(!pcm || swr_convert(resample,&pcm,capacity,(const uint8_t **)frame->extended_data,frame->nb_samples)<=0)good=false;
							av_free(pcm);
						}
						swr_free(&resample);
					}
					++decoded;av_frame_unref(frame);
				}
			av_packet_unref(packet);
		}
		good = good && decoded>=3 && av_seek_frame(format,stream,0,AVSEEK_FLAG_BACKWARD)>=0;
		std::printf("%s: %s %s frames=%d\n",path,type==0?"RGBA":"stereo PCM",avcodec_get_name(context->codec_id),decoded);
		av_packet_free(&packet);av_frame_free(&frame);avcodec_free_context(&context);
	}
	avformat_close_input(&format);return good;
}
int main(int argc,char **argv)
{
	if(argc<2)return 2;
	bool good=true;for(int i=1;i<argc;++i)good=Probe(argv[i]) && good;
	return good?0:1;
}
