// PS4 bridge between the engine's Phonon ABI and the native Steam Audio CPU core.
// Keep legacy declarations so the other platform backends retain their own ABI.
#if defined(_PS4)
#include <cstddef>
#include <memory>
#include <cmath>
#include <cstdio>
#include "phonon/phonon_3d.h"
#include "context.h"
#include "binaural_effect.h"
namespace
{
struct PS4SpatialContext
{
 ipl::Context core;
 ipl::AudioSettings audio;
 ipl::HRTFDatabase hrtf;
 PS4SpatialContext(IPLDspParams params)
  : core(nullptr, nullptr, nullptr, ipl::SIMDLevel::SSE2, 0x040801),
    audio(params.samplingRate, params.frameSize),
    hrtf(ipl::HRTFSettings(), params.samplingRate, params.frameSize) {}
};
typedef std::shared_ptr<PS4SpatialContext> SpatialContextRef;
struct PS4BinauralEffect
{
 SpatialContextRef context;
 ipl::BinauralEffect effect;
 ipl::AudioBuffer input, output;
 static ipl::BinauralEffectSettings Settings(const SpatialContextRef& ref)
 { ipl::BinauralEffectSettings settings; settings.hrtf = &ref->hrtf; return settings; }
 explicit PS4BinauralEffect(const SpatialContextRef& ref)
  : context(ref), effect(ref->audio, Settings(ref)),
    input(1, ref->audio.frameSize), output(2, ref->audio.frameSize) {}
};
bool IsFormat(IPLAudioFormat format, IPLChannelLayout layout, int channels)
{
 return format.channelLayoutType == IPL_CHANNELLAYOUTTYPE_SPEAKERS &&
  format.channelLayout == layout && format.numSpeakers == channels &&
  format.channelOrder == IPL_CHANNELORDER_INTERLEAVED;
}
}
extern "C" IPLerror iplCreate3DContext(IPLGlobalContext global, IPLDspParams params,
 IPLbyte* customHrtf, IPLhandle* handle)
{
 if(!handle) return IPL_STATUS_FAILURE;
 *handle = nullptr;
 // This bridge supports the exact default-HRTF path used by SetupPhononContext.
 // Legacy opaque custom data and callback ABI require a separate migration.
 if(customHrtf || global.logCallback || global.allocateCallback || global.freeCallback ||
    params.samplingRate < 8000 || params.samplingRate > 192000 ||
    params.frameSize < 32 || params.frameSize > 8192 || (params.frameSize & (params.frameSize-1)))
  return IPL_STATUS_INITIALIZATION;
 try { *handle = new SpatialContextRef(std::make_shared<PS4SpatialContext>(params)); }
 catch(const std::bad_alloc&) { return IPL_STATUS_OUTOFMEMORY; }
 catch(...) { return IPL_STATUS_INITIALIZATION; }
 return IPL_STATUS_SUCCESS;
}
extern "C" IPLvoid iplDestroy3DContext(IPLhandle* handle)
{
 if(handle) { delete static_cast<SpatialContextRef*>(*handle); *handle = nullptr; }
}
extern "C" IPLerror iplCreateBinauralEffect(IPLhandle context, IPLAudioFormat input,
 IPLAudioFormat output, IPLhandle* handle)
{
 if(!handle) return IPL_STATUS_FAILURE;
 *handle = nullptr;
 if(!context || !IsFormat(input, IPL_CHANNELLAYOUT_MONO, 1) ||
    !IsFormat(output, IPL_CHANNELLAYOUT_STEREO, 2)) return IPL_STATUS_INITIALIZATION;
 try { *handle = new PS4BinauralEffect(*static_cast<SpatialContextRef*>(context)); }
 catch(const std::bad_alloc&) { return IPL_STATUS_OUTOFMEMORY; }
 catch(...) { return IPL_STATUS_INITIALIZATION; }
 return IPL_STATUS_SUCCESS;
}
extern "C" IPLvoid iplDestroyBinauralEffect(IPLhandle* handle)
{
 if(handle) { delete static_cast<PS4BinauralEffect*>(*handle); *handle = nullptr; }
}
extern "C" IPLvoid iplApplyBinauralEffect(IPLhandle handle, IPLAudioBuffer input,
 IPLVector3 direction, IPLHrtfInterpolation interpolation, IPLAudioBuffer output)
{
 PS4BinauralEffect* bridge = static_cast<PS4BinauralEffect*>(handle);
 if(!bridge || !input.interleavedBuffer || !output.interleavedBuffer ||
    input.numSamples != bridge->context->audio.frameSize || output.numSamples != input.numSamples ||
    !IsFormat(input.format, IPL_CHANNELLAYOUT_MONO, 1) || !IsFormat(output.format, IPL_CHANNELLAYOUT_STEREO, 2) ||
    !std::isfinite(direction.x) || !std::isfinite(direction.y) || !std::isfinite(direction.z) ||
    (interpolation != IPL_HRTFINTERPOLATION_NEAREST && interpolation != IPL_HRTFINTERPOLATION_BILINEAR))
 { fprintf(stderr, "PS4 Phonon: rejected invalid binaural frame\n"); return; }
 const float length = std::sqrt(direction.x*direction.x + direction.y*direction.y + direction.z*direction.z);
 if(!std::isfinite(length) || length <= 0) { fprintf(stderr, "PS4 Phonon: invalid direction\n"); return; }
 const ipl::Vector3f normalized(direction.x/length, direction.y/length, direction.z/length);
 ipl::BinauralEffectParams params;
 params.direction = &normalized;
 params.hrtf = &bridge->context->hrtf;
 params.interpolation = interpolation == IPL_HRTFINTERPOLATION_BILINEAR ?
  ipl::HRTFInterpolation::Bilinear : ipl::HRTFInterpolation::NearestNeighbor;
 try
 {
  for(int i = 0; i < input.numSamples; ++i) bridge->input[0][i] = input.interleavedBuffer[i];
  bridge->effect.apply(params, bridge->input, bridge->output);
  for(int i = 0; i < output.numSamples; ++i)
   for(int ear = 0; ear < 2; ++ear) output.interleavedBuffer[i*2+ear] = bridge->output[ear][i];
 }
 catch(...) { fprintf(stderr, "PS4 Phonon: binaural processing failed\n"); }
}
#endif
