//===========================================================================//
// Purpose: Actual VideoOut open/query/close, without desktop-window substitutes.
//===========================================================================//
#ifdef _PS4
#include "ps4/ps4_display.h"
#include "ps4/ps4_gpu_memory.h"
#include <orbis/VideoOut.h>
#include <string.h>
#include <limits.h>
static int s_videoOut = -1;
static unsigned s_displayReferences = 0;

int PS4_AcquireDisplay()
{
 if ( s_displayReferences == UINT_MAX ) return (int)ORBIS_VIDEO_OUT_ERROR_INVALID_VALUE;
 if ( !s_displayReferences )
 {
  const int handle = sceVideoOutOpen( ORBIS_VIDEO_USER_MAIN, ORBIS_VIDEO_OUT_BUS_MAIN, 0, NULL );
  if ( handle < 0 ) return handle;
  s_videoOut = handle;
 }
 ++s_displayReferences;
 return 0;
}
int PS4_ReleaseDisplay()
{
 if ( !s_displayReferences ) return 0;
 if ( s_displayReferences > 1 ) { --s_displayReferences; return 0; }
 const int result = sceVideoOutClose( s_videoOut );
 // Retain ownership on failure so shutdown can retry, rather than leak silently.
 if ( result >= 0 ) { s_videoOut = -1; s_displayReferences = 0; }
 return result;
}
int PS4_GetDisplayInfo( PS4DisplayInfo_t *info )
{
 if ( !info ) return (int)ORBIS_VIDEO_OUT_ERROR_INVALID_ADDRESS;
 memset( info, 0, sizeof(*info) );
 if ( !s_displayReferences ) return (int)ORBIS_VIDEO_OUT_ERROR_INVALID_HANDLE;
 OrbisVideoOutResolutionStatus status = {};
 const int result = sceVideoOutGetResolutionStatus( s_videoOut, &status );
 if ( result < 0 ) return result;
 if ( !status.width || !status.height || status.width > INT_MAX || status.height > INT_MAX )
  return (int)ORBIS_VIDEO_OUT_ERROR_INVALID_RESOLUTION;
 info->width = status.width; info->height = status.height; info->refreshCode = status.refreshRate;
 // refreshRate is a native enumeration, not Hertz. Values are documented by
 // the shadPS4 v0.20.0 VideoOut interface used for this port's validation.
 switch ( status.refreshRate )
 {
  case 1: info->refreshHz = 24000.0 / 1001.0; break;
  case 2: info->refreshHz = 50.0; break;
  case 3: info->refreshHz = 60000.0 / 1001.0; break;
  case 13: info->refreshHz = 120000.0 / 1001.0; break;
  case 35: info->refreshHz = 90000.0 / 1001.0; break;
  default: info->refreshHz = 0; break;
 }
 return result;
}
int PS4_GetVideoOutHandle() { return s_displayReferences ? s_videoOut : -1; }
void *PS4_GetDisplayToken()
{
 return s_displayReferences ? reinterpret_cast<void *>( static_cast<uintp>( s_videoOut ) + 1 ) : NULL;
}
int PS4_RegisterLinearDisplayBuffers(const PS4GPUBuffer_t *const *buffers, unsigned count, unsigned width, unsigned height, unsigned pitch)
{
 const int handle = PS4_GetVideoOutHandle();
 if (handle < 0) return (int)ORBIS_VIDEO_OUT_ERROR_INVALID_HANDLE;
 if (!buffers || !count || count > 2 || !width || !height || pitch < width)
  return (int)ORBIS_VIDEO_OUT_ERROR_INVALID_VALUE;

 void *addresses[2] = {};
 for (unsigned i = 0; i < count; ++i)
 {
  const PS4GPUBuffer_t *buffer = buffers[i];
  if (!buffer || !buffer->address || buffer->requestedBytes / 4 / pitch < height ||
      (i && buffer->address == addresses[0]))
   return (int)ORBIS_VIDEO_OUT_ERROR_INVALID_VALUE;
  addresses[i] = buffer->address;
 }

 OrbisVideoOutBufferAttribute attribute = {};
 sceVideoOutSetBufferAttribute(&attribute, ORBIS_VIDEO_OUT_PIXEL_FORMAT_A8B8G8R8_SRGB,
  ORBIS_VIDEO_OUT_TILING_MODE_LINEAR, ORBIS_VIDEO_OUT_ASPECT_RATIO_16_9, width, height, pitch);
 return sceVideoOutRegisterBuffers(handle, 0, addresses, count, &attribute);
}

int PS4_SubmitDisplayFlip(int bufferIndex, int64 tag)
{
 const int handle = PS4_GetVideoOutHandle();
 if (handle < 0) return (int)ORBIS_VIDEO_OUT_ERROR_INVALID_HANDLE;
 if (bufferIndex < -1 || bufferIndex > 1) return (int)ORBIS_VIDEO_OUT_ERROR_INVALID_VALUE;
 return sceVideoOutSubmitFlip(handle, bufferIndex, ORBIS_VIDEO_OUT_FLIP_VSYNC, tag);
}

int PS4_QueryDisplayFlip(PS4FlipStatus_t *status)
{
 if (!status) return (int)ORBIS_VIDEO_OUT_ERROR_INVALID_ADDRESS;
 const int handle = PS4_GetVideoOutHandle();
 if (handle < 0) return (int)ORBIS_VIDEO_OUT_ERROR_INVALID_HANDLE;
 OrbisVideoOutFlipStatus native = {};
 static_assert(sizeof(native) == 64, "Unexpected VideoOut flip status ABI");
 static_assert(__builtin_offsetof(OrbisVideoOutFlipStatus, currentBuffer) == 56, "Unexpected buffer index offset");
 const int result = sceVideoOutGetFlipStatus(handle, &native);
 if (result < 0) return result;
 status->completedCount = native.num;
 status->flipTag = native.flipArg;
 status->pending = native.numFlipPending;
 status->currentBuffer = native.currentBuffer;
 return result;
}

int PS4_UnregisterDisplayBuffers(int registration)
{
 const int handle = PS4_GetVideoOutHandle();
 if (handle < 0) return (int)ORBIS_VIDEO_OUT_ERROR_INVALID_HANDLE;
 PS4FlipStatus_t status = {};
 const int result = PS4_QueryDisplayFlip(&status);
 if (result < 0) return result;
 if (status.pending || status.currentBuffer != -1)
  return (int)ORBIS_VIDEO_OUT_ERROR_INVALID_VALUE;
 return sceVideoOutUnregisterBuffers(handle, registration);
}
#endif


