#ifdef _PS4
#include "ps4_gnm_renderer.h"
#include "ps4_gnm_textures.h"
#include "ps4/ps4_display.h"
#include "ps4/ps4_gpu_memory.h"
#include "ps4/ps4_system.h"
#include <errno.h>
#include <limits.h>
#include <stdint.h>
#include <string.h>

namespace PS4GnmRenderer
{
namespace
{
PS4GPUBuffer_t s_buffers[2];
PS4GPUBuffer_t s_commands;
PS4GPUBuffer_t s_fence;
PS4GPUBuffer_t s_previewTarget;
unsigned s_width = 0, s_height = 0;
int s_registration = -1;
int s_nextBuffer = 0;
int s_frameBuffer = -1;
bool s_acquired = false;
bool s_ready = false;
bool s_inFrame = false;
bool s_gpuInFlight = false;
bool s_indexedDiagnostic = false;
uint64_t s_tag = 0x5053340000000000ull;
uint32_t s_fenceToken = 1;
unsigned s_presentedFrames = 0;

int WaitFlip(int buffer, int64 tag)
{
 PS4FlipStatus_t initial = {};
 int result = PS4_QueryDisplayFlip(&initial);
 if (result < 0) return result;
 result = PS4_SubmitDisplayFlip(buffer, tag);
 if (result < 0) return result;
 for (unsigned i = 0; i < 250; ++i)
 {
  PS4FlipStatus_t status = {};
  result = PS4_QueryDisplayFlip(&status);
  if (result < 0) return result;
  if (status.completedCount != initial.completedCount &&
      status.flipTag == tag && status.currentBuffer == buffer && !status.pending)
   return 0;
  PS4_SleepMilliseconds(1);
 }
 return -ETIMEDOUT;
}

int ReleaseUnregisteredBuffers()
{
 int failed = 0;
 const int commandResult = PS4_ReleaseGPUBuffer(&s_commands);
 if (commandResult < 0) failed = commandResult;
 const int fenceResult = PS4_ReleaseGPUBuffer(&s_fence);
 if (fenceResult < 0 && !failed) failed = fenceResult;
 for (unsigned i = 0; i < 2; ++i)
 {
  const int result = PS4_ReleaseGPUBuffer(&s_buffers[i]);
  if (result < 0 && !failed) failed = result;
 }
 return failed;
}
}

bool IsReady() { return s_ready; }
unsigned PresentedFrames() { return s_presentedFrames; }
void EnableIndexedDiagnostic(bool enable) { s_indexedDiagnostic = enable; }
bool IndexedDiagnosticEnabled() { return s_indexedDiagnostic; }

bool Dimensions(int &width, int &height)
{
 if (!s_ready) { width = height = 0; return false; }
 width = static_cast<int>(s_width);
 height = static_cast<int>(s_height);
 return true;
}

int Initialize()
{
 if (s_ready) return 0;
 // A previously registered but unretired buffer must not be freed or reused.
 if (s_registration >= 0 || s_gpuInFlight || s_commands.allocatedBytes ||
     s_fence.allocatedBytes || s_buffers[0].allocatedBytes ||
     s_buffers[1].allocatedBytes) return -EBUSY;
 int result = PS4_AcquireDisplay();
 if (result < 0) return result;
 s_acquired = true;
 PS4DisplayInfo_t display = {};
 result = PS4_GetDisplayInfo(&display);
 if (result < 0) goto failure;
 if (!display.width || !display.height || display.width > 4096 ||
     display.height > 2160 || (display.width & 63) ||
     static_cast<uint64_t>(display.width) * display.height > SIZE_MAX / 4)
 { result = -EINVAL; goto failure; }
 s_width = display.width;
 s_height = display.height;
 for (unsigned i = 0; i < 2; ++i)
 {
  result = PS4_AllocateGPUBuffer(&s_buffers[i],
      static_cast<size_t>(s_width) * s_height * 4, 16384, false);
  if (result < 0) goto failure;
  memset(s_buffers[i].address, 0, s_buffers[i].requestedBytes);
 }
 result = PS4_AllocateGPUBuffer(&s_commands, 16384, 16384, false);
 if (result < 0) goto failure;
 result = PS4_AllocateGPUBuffer(&s_fence, 16384, 16384, false);
 if (result < 0) goto failure;
 {
  const PS4GPUBuffer_t *frames[] = {&s_buffers[0], &s_buffers[1]};
  s_registration = PS4_RegisterLinearDisplayBuffers(frames, 2,
      s_width, s_height, s_width);
 }
 if (s_registration < 0) { result = s_registration; goto failure; }
 s_ready = true;
 s_presentedFrames = 0;
 s_nextBuffer = 0;
 s_frameBuffer = -1;
 s_inFrame = false;
 return 0;

failure:
 // Release errors leave ownership visible: Initialize cannot call alloc again
 // until they have been handled by a controlled shutdown.
 const int cleanupError = ReleaseUnregisteredBuffers();
 if (cleanupError < 0) return cleanupError;
 if (s_acquired) { PS4_ReleaseDisplay(); s_acquired = false; }
 s_width = s_height = 0;
 return result;
}

int Shutdown()
{
 if (s_gpuInFlight) return -EBUSY;
 if (s_registration >= 0)
 {
  const int result = WaitFlip(-1, static_cast<int64>(++s_tag));
  if (result < 0) return result;
  const int unregistered = PS4_UnregisterDisplayBuffers(s_registration);
  if (unregistered < 0) return unregistered;
  s_registration = -1;
 }
 s_ready = false;
 s_inFrame = false;
 s_frameBuffer = -1;
 s_indexedDiagnostic = false;
 PS4GnmTextures::ReleaseAll();
 const int previewReleased = PS4_ReleaseGPUBuffer(&s_previewTarget);
 if (previewReleased < 0) return previewReleased;
 const int released = ReleaseUnregisteredBuffers();
 if (released < 0) return released;
 if (s_acquired)
 {
  const int result = PS4_ReleaseDisplay();
  if (result < 0) return result;
  s_acquired = false;
 }
 s_width = s_height = 0;
 return 0;
}

int BeginFrame()
{
 if (!s_ready) return -ENODEV;
 if (s_inFrame) return -EBUSY;
 s_frameBuffer = s_nextBuffer;
 s_nextBuffer ^= 1;
 s_inFrame = true;
 return 0;
}

int ClearColor(uint32_t abgr)
{
 if (!s_inFrame || s_frameBuffer < 0) return -EINVAL;
 const size_t count = static_cast<size_t>(s_width) * s_height;
 uint32_t *pixels = static_cast<uint32_t *>(s_buffers[s_frameBuffer].address);
 for (size_t i = 0; i < count; ++i) pixels[i] = abgr;
 return 0;
}

int DrawIndexedDiagnostic(const PS4GPUBuffer_t *indices, size_t indexOffset,
    uint32_t indexCount, unsigned *pixelsRasterized)
{
 if (pixelsRasterized) *pixelsRasterized = 0;
 if (!s_ready || !s_inFrame || s_gpuInFlight || !s_indexedDiagnostic ||
     !indices || !indices->address || !indexCount || indexCount % 3)
  return -EINVAL;
 constexpr unsigned side = 32;
 constexpr size_t pixels = side * side;
 if (!s_previewTarget.address)
 {
  const int allocated = PS4_AllocateGPUBuffer(&s_previewTarget, pixels * 8, 16384, false);
  if (allocated < 0) return allocated;
 }
 uint32_t *out = static_cast<uint32_t *>(s_previewTarget.address);
 for (size_t j=0; j<pixels*2; ++j) out[j] = 0xdeadbeef;

 uint32_t *commands = static_cast<uint32_t *>(s_commands.address);
 if (!commands) return -ENODEV;
 size_t n = 0;
 int status = PS4_EncodeDefaultGraphicsState(commands+n, 256);
 if (status < 0) return status;
 n += 256;
 status = PS4_EncodeEmbeddedGraphicsShaders(commands+n, 69);
 if (status < 0) return status;
 n += 69;
 status = PS4_EncodeTriangleList(commands+n, 3);
 if (status < 0) return status;
 n += 3;
 status = PS4_EncodeLinearRG32FColorTarget(commands+n, 8, &s_previewTarget, side, side);
 if (status < 0) return status;
 n += 8;
 status = PS4_EncodeRGColorViewport(commands+n, 22, side, side);
 if (status < 0) return status;
 n += 22;
 status = PS4_EncodeDrawIndexed16(commands+n, 12, indices, indexOffset, indexCount);
 if (status < 0) return status;
 n += 12;
 const uint32_t token = ++s_fenceToken;
 __atomic_store_n(static_cast<uint32_t *>(s_fence.address), 0u, __ATOMIC_RELEASE);
 status = PS4_EncodeGraphicsFence(commands+n, 6, &s_fence, 0, token);
 if (status < 0) return status;
 n += 6;
 status = PS4_SubmitDrawCommands(&s_commands, 0, n * sizeof(uint32_t));
 if (status < 0) return status;
 s_gpuInFlight = true;
 status = PS4_FinishDrawSubmission();
 if (status < 0) return status;
 bool complete = false;
 for (unsigned i=0; i<500; ++i)
 {
  status = PS4_PollGraphicsFence(&s_fence, 0, token);
  if (status < 0) return status;
  if (status == 1) { complete = true; break; }
  PS4_SleepMilliseconds(1);
 }
 if (!complete) { s_ready = false; return -ETIMEDOUT; }
 s_gpuInFlight = false;
 unsigned changed = 0;
 uint32_t *frame = static_cast<uint32_t *>(s_buffers[s_frameBuffer].address);
 for (unsigned y=0; y<side; ++y)
  for (unsigned x=0; x<side; ++x)
  {
   const size_t j = (static_cast<size_t>(y)*side+x)*2;
   if (out[j] == 0x3f000000u && out[j+1] == 0x3f800000u)
   {
    ++changed;
    // This is GPU-generated RG32F content copied to the CPU-linear
    // VideoOut RGBA8 surface. Native color format + shader path follows.
    frame[(y+8)*s_width+(x+8)] = 0xff00ff80u;
   }
  }
 if (pixelsRasterized) *pixelsRasterized = changed;
 return changed ? 0 : -EIO;
}

int GPUWriteMarker(uint32_t abgr)
{
 if (!s_inFrame || s_frameBuffer < 0) return -EINVAL;
 const uint32_t token = ++s_fenceToken;
 uint32_t *commands = static_cast<uint32_t *>(s_commands.address);
 if (!commands || !s_fence.address) return -ENODEV;
 __atomic_store_n(static_cast<uint32_t *>(s_fence.address), 0u, __ATOMIC_RELEASE);
 // Place the ordered GPU write in a separate scratch word, not in the
 // user's color buffer. The clear color must not be overwritten at Present.
 int result = PS4_EncodeGraphicsWrite(commands, 5, &s_fence, sizeof(uint32_t), abgr);
 if (result < 0) return result;
 result = PS4_EncodeGraphicsFence(commands + 5, 6, &s_fence, 0, token);
 if (result < 0) return result;
 result = PS4_SubmitDrawCommands(&s_commands, 0, 11 * sizeof(uint32_t));
 if (result < 0) return result;
 s_gpuInFlight = true;
 result = PS4_FinishDrawSubmission();
 if (result < 0) return result;
 for (unsigned i = 0; i < 250; ++i)
 {
  result = PS4_PollGraphicsFence(&s_fence, 0, token);
  if (result < 0) return result;
  if (result == 1) { s_gpuInFlight = false; return 0; }
  PS4_SleepMilliseconds(1);
 }
 // GPU owns the target/command memory until the fence completes: never
 // present or release these buffers after a timeout.
 s_ready = false;
 return -ETIMEDOUT;
}

int Present()
{
 if (!s_ready || !s_inFrame || s_frameBuffer < 0) return -EINVAL;
 // The Source clear path is CPU-authored. The GNM marker is a genuine ordered
 // GPU write, with EOP completion before the native flip consumes the buffer.
 const int wrote = GPUWriteMarker(0xff000000u);
 if (wrote < 0) return wrote;
 __atomic_thread_fence(__ATOMIC_SEQ_CST);
 const int result = WaitFlip(s_frameBuffer, static_cast<int64>(++s_tag));
 if (result < 0) return result;
 s_inFrame = false;
 s_frameBuffer = -1;
 ++s_presentedFrames;
 return 0;
}
}

// An actual diagnostic calls the same production frame path Source uses.
// Return native errors, and don't report success from a mere interface lookup.
extern "C" int PS4_ShaderAPIPS4_FrameProbe()
{
 int status = PS4GnmRenderer::Initialize();
 if (status < 0) return status;
 for (unsigned frame = 0; frame < 2; ++frame)
 {
  status = PS4GnmRenderer::BeginFrame();
  if (status < 0) return status;
  status = PS4GnmRenderer::ClearColor(frame ? 0xffff4000u : 0xff0040ffu);
  if (status < 0) return status;
  status = PS4GnmRenderer::Present();
  if (status < 0) return status;
 }
 return PS4GnmRenderer::Shutdown();
}
#endif
