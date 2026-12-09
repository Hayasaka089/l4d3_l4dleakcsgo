//===========================================================================//
// Purpose: PS4 native display ownership shared by the game window and renderer.
// Serialize acquire/release on the engine's display lifecycle thread.
//===========================================================================//
#ifndef PS4_DISPLAY_H
#define PS4_DISPLAY_H
#include "tier0/platform.h"
#ifdef _PS4
struct PS4DisplayInfo_t
{
 unsigned width, height;
 uint64 refreshCode;
 double refreshHz; // Zero means the native enum is unknown, not an assumed60Hz.
};
PLATFORM_INTERFACE int PS4_AcquireDisplay();
PLATFORM_INTERFACE int PS4_ReleaseDisplay();
PLATFORM_INTERFACE int PS4_GetDisplayInfo( PS4DisplayInfo_t *info );
PLATFORM_INTERFACE int PS4_GetVideoOutHandle(); // Borrowed; requires an acquired display.
PLATFORM_INTERFACE void *PS4_GetDisplayToken(); // Opaque engine token; never a desktop window.
struct PS4GPUBuffer_t;
struct PS4FlipStatus_t
{
 uint64 completedCount;
 int64 flipTag;
 int pending;
 int currentBuffer;
};
// Use on the display lifecycle thread. Retain the display reference and the
// memory until a blank flip has completed and the registration is removed.
PLATFORM_INTERFACE int PS4_RegisterLinearDisplayBuffers(const PS4GPUBuffer_t *const *buffers, unsigned count, unsigned width, unsigned height, unsigned pitch);
PLATFORM_INTERFACE int PS4_SubmitDisplayFlip(int bufferIndex, int64 tag);
PLATFORM_INTERFACE int PS4_QueryDisplayFlip(PS4FlipStatus_t *status);
PLATFORM_INTERFACE int PS4_UnregisterDisplayBuffers(int registration);
#endif
#endif


