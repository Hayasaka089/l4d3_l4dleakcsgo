// Native GPU-visible allocations. Callers must finish GPU/display use before release.
#ifndef PS4_GPU_MEMORY_H
#define PS4_GPU_MEMORY_H
#include "ps4/ps4_platform.h"
#include <stddef.h>
#include <stdint.h>
#ifdef _PS4
#include "bitmap/imageformat_declarations.h"
struct PS4GPUBuffer_t
{
 void *address;
 int64_t directOffset;
 size_t allocatedBytes;
 size_t requestedBytes;
 PS4GPUBuffer_t() : address(NULL), directOffset(0), allocatedBytes(0), requestedBytes(0) {}
private:
 PS4GPUBuffer_t(const PS4GPUBuffer_t &);
 PS4GPUBuffer_t &operator=(const PS4GPUBuffer_t &);
};
// Negative native/errno result on failure. A failed rollback retains ownership
// in buffer; call Release again when allocatedBytes is nonzero.
PLATFORM_INTERFACE int PS4_AllocateGPUBuffer(PS4GPUBuffer_t *buffer, size_t bytes, size_t alignment=16384, bool cpuCached=false);
PLATFORM_INTERFACE int PS4_ReleaseGPUBuffer(PS4GPUBuffer_t *buffer);
// Copy tightly packed rows of texels or compressed blocks into linear memory.
// rowBytes and rowCount describe a single slice. The source must not alias
// the destination. GPU completion and cache synchronization belong to the caller.
PLATFORM_INTERFACE int PS4_CopyLinearGPUTexture(const PS4GPUBuffer_t *buffer, size_t offset,
    size_t destinationPitch, const void *source, size_t sourceBytes,
    size_t rowBytes, size_t rowCount, size_t sliceCount);
struct PS4LinearMipLayout_t
{
 size_t offset;
 size_t rowBytes;
 size_t pitch;
 size_t rows;
 size_t depth;
 size_t bytes;
};
// Compute linear mip placement using the caller's backend alignment rules.
PLATFORM_INTERFACE int PS4_ComputeLinearMipLayout(ImageFormat format, size_t width,
    size_t height, size_t depth, unsigned mip, size_t pitchAlignment,
    size_t mipAlignment, PS4LinearMipLayout_t *layout);
// Stage one tightly packed Source mip. destinationPitch is measured in bytes,
// including for BC formats. No swizzle or color-space conversion is performed.
PLATFORM_INTERFACE int PS4_StageTextureMip(const PS4GPUBuffer_t *buffer, size_t offset,
    size_t destinationPitch, const void *source, size_t sourceBytes,
    ImageFormat format, size_t width, size_t height, size_t depth);
// Encode a five-dword graphics queue write to an aligned GPU buffer word.
PLATFORM_INTERFACE int PS4_EncodeGraphicsWrite(uint32_t *packet, size_t capacityDwords,
    const PS4GPUBuffer_t *destination, size_t destinationOffset, uint32_t value);
// Encode a six-dword graphics end-of-pipe signal. Append after graphics
// commands. Use a distinct token per in-flight submission and keep the
// command and signal allocations alive until the token is observed.
PLATFORM_INTERFACE int PS4_EncodeGraphicsFence(uint32_t *packet, size_t capacityDwords,
    const PS4GPUBuffer_t *signal, size_t signalOffset, uint32_t token);
// Return 1 when the expected fence token is visible, 0 while pending, or a
// negative error for an invalid signal range. Use CPU-readable GPU memory.
PLATFORM_INTERFACE int PS4_PollGraphicsFence(const PS4GPUBuffer_t *signal,
    size_t signalOffset, uint32_t token);
// Encode 256 dwords of default GNM graphics state at the start of a stream.
PLATFORM_INTERFACE int PS4_EncodeDefaultGraphicsState(uint32_t *packet, size_t capacityDwords);
// Upload native shader code to a CPU-writable GPU allocation. The destination
// must be 256-byte aligned. Returns the first two GNM program register words.
PLATFORM_INTERFACE int PS4_StageGraphicsProgram(const PS4GPUBuffer_t *buffer, size_t offset,
    const void *program, size_t programBytes, uint32_t (&addressWords)[2]);
// GNM register records for compiled Liverpool vertex and pixel programs.
// The shader program addresses are encoded in 256-byte units in words 0/1.
struct PS4GraphicsShaderRegisters_t
{
 uint32_t vertex[7];
 uint32_t pixel[12];
};
// Encode the vertex and pixel program bindings. Keep program memory mapped
// until the draw completion fence retires.
PLATFORM_INTERFACE int PS4_EncodeGraphicsShaders(uint32_t *packet, size_t capacityDwords,
    const PS4GraphicsShaderRegisters_t &registers);
// Encode 69 dwords for the native fullscreen VS and R/G-export PS.
// The caller supplies the compatible render target and remaining state.
PLATFORM_INTERFACE int PS4_EncodeEmbeddedGraphicsShaders(uint32_t *packet, size_t capacityDwords);
// Encode the eight-dword binding for a linear, single-sample RG32F target.
// Pitch and height are measured in pixels. Caller configures masks and viewport.
PLATFORM_INTERFACE int PS4_EncodeLinearRG32FColorTarget(uint32_t *packet, size_t capacityDwords,
    const PS4GPUBuffer_t *buffer, uint32_t pitch, uint32_t height);
// Encode 22 dwords of viewport and R/G color output state.
PLATFORM_INTERFACE int PS4_EncodeRGColorViewport(uint32_t *packet, size_t capacityDwords,
    uint32_t width, uint32_t height);
// Encode a three-dword triangle-list topology packet.
PLATFORM_INTERFACE int PS4_EncodeTriangleList(uint32_t *packet, size_t capacityDwords);
// Encode a seven-dword draw using generated indices. The caller must bind
// the shader, primitive topology, and render state before this packet.
PLATFORM_INTERFACE int PS4_EncodeDrawAuto(uint32_t *packet, size_t capacityDwords,
    uint32_t vertexCount);
// Encode a 12-dword draw using a mapped 16-bit index stream.
PLATFORM_INTERFACE int PS4_EncodeDrawIndexed16(uint32_t *packet, size_t capacityDwords,
    const PS4GPUBuffer_t *indices, size_t offset, uint32_t indexCount);
// Submit an existing draw command buffer to GNM. A successful return means
// accepted for execution. Keep referenced memory alive until GPU completion.
PLATFORM_INTERFACE int PS4_SubmitDrawCommands(const PS4GPUBuffer_t *buffer,
    size_t offset, size_t commandBytes);
// End this frame's GNM submissions. Observe a fence separately before reuse.
PLATFORM_INTERFACE int PS4_FinishDrawSubmission();
#endif
#endif






