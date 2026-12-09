#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <mmdeviceapi.h>
#include <audioclient.h>
#include <mmreg.h>
#include <ks.h>
#include <ksmedia.h>
#include <wrl/client.h>
#include <cstdio>
#include <cstdlib>
#include <cstdint>
#include <cmath>
#include <algorithm>
#include <vector>
#include <stdexcept>
using Microsoft::WRL::ComPtr;

static void Check(HRESULT hr, const char* operation)
{
    if (FAILED(hr)) {
        fprintf(stderr, "%s: HRESULT 0x%08lx\n", operation, (unsigned long)hr);
        throw std::runtime_error(operation);
    }
}
static void Put32(FILE* f, uint32_t n) { fwrite(&n, 4, 1, f); }
static void Put16(FILE* f, uint16_t n) { fwrite(&n, 2, 1, f); }
static void Header(FILE* f, unsigned rate, unsigned channels, uint32_t bytes)
{
    rewind(f);
    fwrite("RIFF",1,4,f); Put32(f,36+bytes); fwrite("WAVEfmt ",1,8,f);
    Put32(f,16); Put16(f,1); Put16(f,(uint16_t)channels);
    Put32(f,rate); Put32(f,rate*channels*2); Put16(f,(uint16_t)(channels*2));
    Put16(f,16); fwrite("data",1,4,f); Put32(f,bytes);
}
int wmain(int argc, wchar_t** argv)
{
    if(argc != 3) { fwprintf(stderr,L"Usage: capture.exe output.wav seconds\n"); return 2; }
    const double seconds = wcstod(argv[2], nullptr);
    if(!std::isfinite(seconds) || seconds <= 0 || seconds > 600) return 2;
    HRESULT init = CoInitializeEx(nullptr, COINIT_MULTITHREADED);
    if(FAILED(init)) return 1;
    int status = 1;
    WAVEFORMATEX* fmt = nullptr;
    FILE* file = nullptr;
    try {
        ComPtr<IMMDeviceEnumerator> enumerator;
        ComPtr<IMMDevice> device;
        ComPtr<IAudioClient> client;
        ComPtr<IAudioCaptureClient> capture;
        Check(CoCreateInstance(__uuidof(MMDeviceEnumerator),nullptr,CLSCTX_ALL,IID_PPV_ARGS(&enumerator)), "enumerator");
        Check(enumerator->GetDefaultAudioEndpoint(eRender,eConsole,&device),"default render");
        Check(device->Activate(__uuidof(IAudioClient),CLSCTX_ALL,nullptr,(void**)client.GetAddressOf()),"activate");
        Check(client->GetMixFormat(&fmt),"mix format");
        bool floating=fmt->wFormatTag==WAVE_FORMAT_IEEE_FLOAT;
        bool pcm=fmt->wFormatTag==WAVE_FORMAT_PCM;
        if(fmt->wFormatTag==WAVE_FORMAT_EXTENSIBLE && fmt->cbSize>=22) {
            const auto* ext=reinterpret_cast<WAVEFORMATEXTENSIBLE*>(fmt);
            floating=IsEqualGUID(ext->SubFormat,KSDATAFORMAT_SUBTYPE_IEEE_FLOAT);
            pcm=IsEqualGUID(ext->SubFormat,KSDATAFORMAT_SUBTYPE_PCM);
        }
        const unsigned bits=fmt->wBitsPerSample, channels=fmt->nChannels, rate=fmt->nSamplesPerSec;
        if(!channels || !rate || fmt->nBlockAlign != channels*(bits/8) ||
           !((floating && bits==32) || (pcm && (bits==16 || bits==24 || bits==32))))
            throw std::runtime_error("Unsupported endpoint mix format");
        const uint64_t limit=(uint64_t)std::llround(seconds*rate);
        if(limit*channels*2 > UINT32_MAX-36) throw std::runtime_error("WAV too large");
        Check(client->Initialize(AUDCLNT_SHAREMODE_SHARED,AUDCLNT_STREAMFLAGS_LOOPBACK,10000000,0,fmt,nullptr),"initialize loopback");
        Check(client->GetService(IID_PPV_ARGS(&capture)),"capture service");
        if(_wfopen_s(&file,argv[1],L"wb") || !file) throw std::runtime_error("open WAV");
        Header(file,rate,channels,0);
        Check(client->Start(),"start");
        printf("READY rate=%u channels=%u bits=%u\n",rate,channels,bits); fflush(stdout);
        const ULONGLONG start=GetTickCount64();
        uint64_t written=0, packets=0, discontinuities=0;
        std::vector<int16_t> samples;
        auto append=[&](uint64_t frames, const BYTE* data, bool silent) {
            frames=std::min(frames,limit-written);
            samples.assign((size_t)frames*channels,0);
            if(!silent) for(size_t i=0;i<samples.size();++i) {
                const BYTE* p=data+i*(bits/8);
                if(floating) {
                    float v; memcpy(&v,p,4);
                    if(!std::isfinite(v)) v=0;
                    samples[i]=(int16_t)std::lround(std::clamp(v,-1.0f,1.0f)*32767);
                } else if(bits==16) memcpy(&samples[i],p,2);
                else if(bits==24) samples[i]=(int16_t)((unsigned)p[1] | ((unsigned)p[2]<<8));
                else { int32_t v; memcpy(&v,p,4); samples[i]=(int16_t)(v>>16); }
            }
            if(fwrite(samples.data(),2,samples.size(),file)!=samples.size()) throw std::runtime_error("write WAV");
            written+=frames;
        };
        uint64_t lastPosition=0;
        bool havePosition=false;
        while(written<limit && GetTickCount64()-start < (ULONGLONG)(seconds*1000)+100) {
            UINT32 pending=0;
            Check(capture->GetNextPacketSize(&pending),"packet size");
            while(pending && written<limit) {
                BYTE* data=nullptr; UINT32 frames=0; DWORD flags=0; UINT64 position=0;
                Check(capture->GetBuffer(&data,&frames,&flags,&position,nullptr),"get buffer");
                if(flags&AUDCLNT_BUFFERFLAGS_DATA_DISCONTINUITY) ++discontinuities;
                if(havePosition && position>lastPosition) append(position-lastPosition,nullptr,true);
                append(frames,data,(flags&AUDCLNT_BUFFERFLAGS_SILENT)!=0);
                lastPosition=position+frames; havePosition=true; ++packets;
                Check(capture->ReleaseBuffer(frames),"release buffer");
                Check(capture->GetNextPacketSize(&pending),"packet size");
            }
            Sleep(5);
        }
        Check(client->Stop(),"stop");
        const uint64_t padded=limit-written;
        append(padded,nullptr,true);
        Header(file,rate,channels,(uint32_t)(written*channels*2));
        if(ferror(file)) throw std::runtime_error("finalize WAV");
        printf("DONE frames=%llu packets=%llu discontinuities=%llu tail_padding=%llu\n",
            (unsigned long long)written,(unsigned long long)packets,(unsigned long long)discontinuities,(unsigned long long)padded);
        status=0;
    } catch(const std::exception& e) { fprintf(stderr,"%s\n",e.what()); }
    if(file) fclose(file);
    if(fmt) CoTaskMemFree(fmt);
    CoUninitialize();
    return status;
}
