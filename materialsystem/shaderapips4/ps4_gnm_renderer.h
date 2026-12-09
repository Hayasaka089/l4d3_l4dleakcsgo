#ifndef MATERIALSYSTEM_PS4_GNM_RENDERER_H
#define MATERIALSYSTEM_PS4_GNM_RENDERER_H

#include <stdint.h>
#include <stddef.h>
struct PS4GPUBuffer_t;

// PS4-owned display frame resource lifecycle. No desktop window, PS3 RSX, or
// emulated Steam surface is involved. All calls must occur on one render thread.
namespace PS4GnmRenderer
{
// Actual VideoOut buffers in native GPU direct memory. Initialization is
// retryable after an allocation failure. A failed GPU retirement prevents
// buffer release to avoid use-after-free by the display controller.
int Initialize();
int Shutdown();
bool IsReady();
bool Dimensions(int &width, int &height);
unsigned PresentedFrames();

// Opt-in integration diagnostic. The GNM driver's built-in vertex program
// ignores Source vertex attributes: the indexed draw tests the native
// rasterizer and readback, NOT Source material shader compatibility.
void EnableIndexedDiagnostic(bool enable);
bool IndexedDiagnosticEnabled();
int DrawIndexedDiagnostic(const PS4GPUBuffer_t *indices, size_t indexOffset,
    uint32_t indexCount, unsigned *pixelsRasterized);

// The initial Source clear/present route. Geometry, shader sampling and
// depth/stencil state require additional GNM implementations.
int BeginFrame();
int ClearColor(uint32_t abgr);
int Present();

// The GNM command submission path is executed against the same mapped frame
// storage. A fence must retire before VideoOut can consume GPU-written pixels.
int GPUWriteMarker(uint32_t abgr);
}

#endif
