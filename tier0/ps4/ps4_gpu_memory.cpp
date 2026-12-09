// GPU memory ownership over actual PS4 direct-memory allocation and mapping.
#ifdef _PS4
#include "ps4/ps4_gpu_memory.h"
#include <orbis/GnmDriver.h>
#include <orbis/libkernel.h>
#include <errno.h>
#include <stdint.h>
#include <string.h>
int PS4_ReleaseGPUBuffer(PS4GPUBuffer_t *buffer)
{
 if(!buffer) return -EINVAL;
 if(!buffer->allocatedBytes) return 0;
 if(buffer->address)
 {
  const int result=sceKernelMunmap(buffer->address,buffer->allocatedBytes);
  if(result<0) return result;
  buffer->address=NULL;
 }
 const int result=sceKernelReleaseDirectMemory(buffer->directOffset,buffer->allocatedBytes);
 if(result<0) return result;
 buffer->directOffset=0; buffer->allocatedBytes=0; buffer->requestedBytes=0;
 return 0;
}
int PS4_AllocateGPUBuffer(PS4GPUBuffer_t *buffer, size_t bytes, size_t alignment, bool cpuCached)
{
 if(!buffer || !bytes || alignment<16384 || (alignment&(alignment-1))) return -EINVAL;
 if(buffer->allocatedBytes || buffer->address) return -EBUSY;
 if(bytes>SIZE_MAX-(alignment-1)) return -EOVERFLOW;
 const size_t rounded=(bytes+alignment-1)&~(alignment-1);
 const size_t available=sceKernelGetDirectMemorySize();
 if(!available || rounded>available || alignment>available) return -ENOMEM;
 int64_t offset=0;
 int result=sceKernelAllocateDirectMemory(0,available,rounded,alignment,
  cpuCached?ORBIS_KERNEL_WB_ONION:ORBIS_KERNEL_WC_GARLIC,&offset);
 if(result<0) return result;
 buffer->directOffset=offset; buffer->allocatedBytes=rounded; buffer->requestedBytes=bytes;
 void *address=NULL;
 result=sceKernelMapDirectMemory(&address,rounded,
  ORBIS_KERNEL_PROT_CPU_RW|ORBIS_KERNEL_PROT_GPU_RW,0,offset,alignment);
 if(result<0)
 {
  // Keep failed-release state observable and retryable instead of leaking it.
  PS4_ReleaseGPUBuffer(buffer);
  return result;
 }
 buffer->address=address;
 return 0;
}
int PS4_CopyLinearGPUTexture(const PS4GPUBuffer_t *buffer, size_t offset,
    size_t destinationPitch, const void *source, size_t sourceBytes,
    size_t rowBytes, size_t rowCount, size_t sliceCount)
{
 if (!buffer || !buffer->address || !source || !rowBytes || !rowCount ||
     !sliceCount || destinationPitch < rowBytes || offset > buffer->requestedBytes)
  return -EINVAL;
 if (sliceCount > SIZE_MAX / rowCount)
  return -EOVERFLOW;
 const size_t rows = rowCount * sliceCount;
 if (rows > sourceBytes / rowBytes ||
     rows > (buffer->requestedBytes - offset) / destinationPitch)
  return -EINVAL;

 // The staging loop zeroes the padding after each row. Aliasing input with
 // GPU-visible output can erase later source rows before they are copied.
 // Check the entire source and destination spans before writing anything.
 const uintptr_t srcAddress = reinterpret_cast<uintptr_t>(source);
 const uintptr_t dstBase = reinterpret_cast<uintptr_t>(buffer->address);
 const size_t srcSpan = rows * rowBytes;
 const size_t dstSpan = rows * destinationPitch;
 if (offset > UINTPTR_MAX - dstBase ||
     srcSpan > UINTPTR_MAX - srcAddress)
  return -EOVERFLOW;
 const uintptr_t dstAddress = dstBase + offset;
 if (dstSpan > UINTPTR_MAX - dstAddress)
  return -EOVERFLOW;
 if (srcAddress < dstAddress + dstSpan && dstAddress < srcAddress + srcSpan)
  return -EINVAL;

 auto destination = static_cast<unsigned char *>(buffer->address) + offset;
 auto input = static_cast<const unsigned char *>(source);
 for (size_t row = 0; row < rows; ++row)
 {
  memcpy(destination, input, rowBytes);
  memset(destination + rowBytes, 0, destinationPitch - rowBytes);
  destination += destinationPitch;
  input += rowBytes;
 }
 return 0;
}
static int GetLinearMipRows(ImageFormat format, size_t width, size_t height,
    size_t &rowBytes, size_t &rows)
{
 size_t blockExtent = 1;
 size_t bytesPerBlock;
 switch (format)
 {
 case IMAGE_FORMAT_RGBA8888:
 case IMAGE_FORMAT_BGRA8888:
  bytesPerBlock = 4;
  break;
 case IMAGE_FORMAT_DXT1:
 case IMAGE_FORMAT_DXT1_ONEBITALPHA:
 case IMAGE_FORMAT_ATI1N:
  blockExtent = 4;
  bytesPerBlock = 8;
  break;
 case IMAGE_FORMAT_DXT3:
 case IMAGE_FORMAT_DXT5:
 case IMAGE_FORMAT_ATI2N:
  blockExtent = 4;
  bytesPerBlock = 16;
  break;
 default:
  return -ENOTSUP;
 }
 const size_t blocksAcross = 1 + (width - 1) / blockExtent;
 if (blocksAcross > SIZE_MAX / bytesPerBlock)
  return -EOVERFLOW;
 rowBytes = blocksAcross * bytesPerBlock;
 rows = 1 + (height - 1) / blockExtent;
 return 0;
}

static bool AlignLinearMipValue(size_t value, size_t alignment, size_t &result)
{
 const size_t mask = alignment - 1;
 if (value > SIZE_MAX - mask)
  return false;
 result = (value + mask) & ~mask;
 return true;
}

int PS4_ComputeLinearMipLayout(ImageFormat format, size_t width, size_t height,
    size_t depth, unsigned mip, size_t pitchAlignment, size_t mipAlignment,
    PS4LinearMipLayout_t *layout)
{
 if (!layout || !width || !height || !depth ||
     !pitchAlignment || (pitchAlignment & (pitchAlignment - 1)) ||
     !mipAlignment || (mipAlignment & (mipAlignment - 1)))
  return -EINVAL;

 size_t end = 0;
 for (unsigned level = 0; ; ++level)
 {
  PS4LinearMipLayout_t current = {};
  const int status = GetLinearMipRows(format, width, height, current.rowBytes, current.rows);
  if (status < 0)
   return status;
  if (!AlignLinearMipValue(end, mipAlignment, current.offset) ||
      !AlignLinearMipValue(current.rowBytes, pitchAlignment, current.pitch) ||
      current.rows > SIZE_MAX / current.pitch ||
      depth > SIZE_MAX / (current.rows * current.pitch))
   return -EOVERFLOW;
  current.depth = depth;
  current.bytes = current.rows * current.pitch * depth;
  if (current.offset > SIZE_MAX - current.bytes)
   return -EOVERFLOW;
  if (level == mip)
  {
   *layout = current;
   return 0;
  }
  if (width == 1 && height == 1 && depth == 1)
   return -EINVAL;
  end = current.offset + current.bytes;
  width = width > 1 ? width / 2 : 1;
  height = height > 1 ? height / 2 : 1;
  depth = depth > 1 ? depth / 2 : 1;
 }
}

int PS4_StageTextureMip(const PS4GPUBuffer_t *buffer, size_t offset,
    size_t destinationPitch, const void *source, size_t sourceBytes,
    ImageFormat format, size_t width, size_t height, size_t depth)
{
 PS4LinearMipLayout_t layout = {};
 const int status = PS4_ComputeLinearMipLayout(format, width, height, depth, 0, 1, 1, &layout);
 if (status < 0)
  return status;
 return PS4_CopyLinearGPUTexture(buffer, offset, destinationPitch, source, sourceBytes,
    layout.rowBytes, layout.rows, layout.depth);
}
static const uint32_t *GetGraphicsWordAddress(const PS4GPUBuffer_t *signal, size_t offset)
{
 if (!signal || !signal->address || offset > signal->requestedBytes ||
     sizeof(uint32_t) > signal->requestedBytes - offset)
  return nullptr;

 const uintptr_t base = reinterpret_cast<uintptr_t>(signal->address);
 if (offset > UINTPTR_MAX - base)
  return nullptr;
 const uintptr_t address = base + offset;
 if ((address & 3) || (address >> 48))
  return nullptr;
 return reinterpret_cast<const uint32_t *>(address);
}

int PS4_PollGraphicsFence(const PS4GPUBuffer_t *signal, size_t signalOffset, uint32_t token)
{
 const uint32_t *address = GetGraphicsWordAddress(signal, signalOffset);
 if (!address)
  return -EINVAL;
 return __atomic_load_n(address, __ATOMIC_ACQUIRE) == token ? 1 : 0;
}

int PS4_EncodeGraphicsWrite(uint32_t *packet, size_t capacityDwords,
    const PS4GPUBuffer_t *destination, size_t destinationOffset, uint32_t value)
{
 const auto target = GetGraphicsWordAddress(destination, destinationOffset);
 if (!packet || capacityDwords < 5 || !target)
  return -EINVAL;

 const uintptr_t address = reinterpret_cast<uintptr_t>(target);
 constexpr uint32_t writeData = 0x37;
 constexpr uint32_t memoryDestination = 5u << 8;
 constexpr uint32_t waitForConfirmation = 1u << 20;
 packet[0] = (3u << 30) | (3u << 16) | (writeData << 8);
 packet[1] = memoryDestination | waitForConfirmation;
 packet[2] = static_cast<uint32_t>(address);
 packet[3] = static_cast<uint32_t>(address >> 32);
 packet[4] = value;
 return 0;
}

int PS4_EncodeGraphicsFence(uint32_t *packet, size_t capacityDwords,
    const PS4GPUBuffer_t *signal, size_t signalOffset, uint32_t token)
{
 const auto signalAddress = GetGraphicsWordAddress(signal, signalOffset);
 if (!packet || capacityDwords < 6 || !signalAddress)
  return -EINVAL;

 const uintptr_t address = reinterpret_cast<uintptr_t>(signalAddress);
 constexpr uint32_t eventWriteEop = 0x47;
 constexpr uint32_t cacheFlushAndInvalidateTimestamp = 0x14;
 constexpr uint32_t endOfPipeEventIndex = 5;
 constexpr uint32_t writeLowDword = 1u << 29;
 packet[0] = (3u << 30) | (4u << 16) | (eventWriteEop << 8);
 packet[1] = cacheFlushAndInvalidateTimestamp | (endOfPipeEventIndex << 8);
 packet[2] = static_cast<uint32_t>(address);
 packet[3] = static_cast<uint32_t>(address >> 32) | writeLowDword;
 packet[4] = token;
 packet[5] = 0;
 return 0;
}
int PS4_EncodeDefaultGraphicsState(uint32_t *packet, size_t capacityDwords)
{
 constexpr uint32_t stateDwords = 256;
 if (!packet || capacityDwords < stateDwords ||
     (reinterpret_cast<uintptr_t>(packet) & 3))
  return -EINVAL;

 return sceGnmDrawInitDefaultHardwareState350(packet, stateDwords);
}

int PS4_StageGraphicsProgram(const PS4GPUBuffer_t *buffer, size_t offset,
    const void *program, size_t programBytes, uint32_t (&addressWords)[2])
{
 if (!buffer || !buffer->address || !program || !programBytes ||
     (programBytes & 3) || offset > buffer->requestedBytes ||
     programBytes > buffer->requestedBytes - offset)
  return -EINVAL;

 const uintptr_t base = reinterpret_cast<uintptr_t>(buffer->address);
 if (offset > UINTPTR_MAX - base)
  return -EINVAL;
 const uintptr_t address = base + offset;
 constexpr uint64_t addressLimit = 1ull << 40;
 if (address < 256 || (address & 255) || address >= addressLimit ||
     programBytes > addressLimit - address)
  return -EINVAL;

 memmove(reinterpret_cast<void *>(address), program, programBytes);
 addressWords[0] = static_cast<uint32_t>(address >> 8);
 addressWords[1] = 0;
 return 0;
}
int PS4_EncodeGraphicsShaders(uint32_t *packet, size_t capacityDwords,
    const PS4GraphicsShaderRegisters_t &registers)
{
 constexpr uint32_t vertexDwords = 29;
 constexpr uint32_t pixelDwords = 40;
 if (!packet || capacityDwords < vertexDwords + pixelDwords ||
     (reinterpret_cast<uintptr_t>(packet) & 3) ||
     !registers.vertex[0] || registers.vertex[1] ||
     !registers.pixel[0] || registers.pixel[1])
  return -EINVAL;

 const int status = sceGnmSetVsShader(packet, vertexDwords, registers.vertex, 0);
 if (status < 0)
  return status;
 return sceGnmSetPsShader350(packet + vertexDwords, pixelDwords, registers.pixel);
}
int PS4_EncodeEmbeddedGraphicsShaders(uint32_t *packet, size_t capacityDwords)
{
 constexpr uint32_t vertexDwords = 29;
 constexpr uint32_t pixelDwords = 40;
 if (!packet || capacityDwords < vertexDwords + pixelDwords ||
     (reinterpret_cast<uintptr_t>(packet) & 3))
  return -EINVAL;

 // Use the driver's fullscreen vertex shader and R/G pixel export.
 const int status = sceGnmSetEmbeddedVsShader(packet, vertexDwords, 0, 0);
 if (status < 0)
  return status;
 return sceGnmSetEmbeddedPsShader(packet + vertexDwords, pixelDwords, 1);
}
int PS4_EncodeLinearRG32FColorTarget(uint32_t *packet, size_t capacityDwords,
    const PS4GPUBuffer_t *buffer, uint32_t pitch, uint32_t height)
{
 if (!packet || capacityDwords < 8 || (reinterpret_cast<uintptr_t>(packet) & 3) ||
     !buffer || !buffer->address || !pitch || !height || (pitch & 7) || pitch > 16384)
  return -EINVAL;

 const uintptr_t address = reinterpret_cast<uintptr_t>(buffer->address);
 const uint64_t pixels = static_cast<uint64_t>(pitch) * height;
 if ((address & 255) || (address >> 40) || (pixels & 63) ||
     pixels / 64 > (1u << 22) || pixels > buffer->requestedBytes / 8)
  return -EINVAL;

 constexpr uint32_t setContextReg = 0x69;
 constexpr uint32_t color0BaseOffset = 0xa318 - 0xa000;
 constexpr uint32_t format32_32 = 11u << 2;
 constexpr uint32_t linearGeneral = 1u << 7;
 constexpr uint32_t numberFloat = 7u << 8;
 packet[0] = (3u << 30) | (6u << 16) | (setContextReg << 8);
 packet[1] = color0BaseOffset;
 packet[2] = static_cast<uint32_t>(address >> 8);
 packet[3] = pitch / 8 - 1;
 packet[4] = static_cast<uint32_t>(pixels / 64 - 1);
 packet[5] = 0; // First slice, single layer.
 packet[6] = format32_32 | linearGeneral | numberFloat;
 packet[7] = 0; // One sample and fragment.
 return 0;
}
int PS4_EncodeRGColorViewport(uint32_t *packet, size_t capacityDwords,
    uint32_t width, uint32_t height)
{
 if (!packet || capacityDwords < 22 || (reinterpret_cast<uintptr_t>(packet) & 3) ||
     !width || !height || width > 16383 || height > 16383)
  return -EINVAL;

 // SET_CONTEXT_REG headers encode the number of register values.
 constexpr uint32_t setContext = (3u << 30) | (0x69u << 8);
 packet[0] = setContext | (4u << 16);
 packet[1] = 0x08e; // CB_TARGET_MASK through PA_SC_GENERIC_SCISSOR_BR.
 packet[2] = 3; // Red and green channels on color target zero.
 packet[3] = 3; // Red and green shader exports.
 packet[4] = 1u << 31; // Disable window offset for this scissor.
 packet[5] = width | (height << 16);

 const float viewport[] = {width * 0.5f, width * 0.5f,
     height * -0.5f, height * 0.5f, 1.0f, 0.0f};
 packet[6] = setContext | (6u << 16);
 packet[7] = 0x10f; // PA_CL_VPORT_XSCALE through PA_CL_VPORT_ZOFFSET.
 memcpy(packet + 8, viewport, sizeof(viewport));

 packet[14] = setContext | (1u << 16);
 packet[15] = 0x206; // PA_CL_VTE_CNTL.
 packet[16] = 0x3f; // Enable viewport scale and offset on X, Y and Z.
 packet[17] = setContext | (3u << 16);
 packet[18] = 0x202; // CB_COLOR_CONTROL through PA_CL_CLIP_CNTL.
 packet[19] = (0xccu << 16) | (1u << 4); // Copy raster operation, normal color mode.
 packet[20] = 0;
 packet[21] = 0;
 return 0;
}
int PS4_EncodeTriangleList(uint32_t *packet, size_t capacityDwords)
{
 if (!packet || capacityDwords < 3 || (reinterpret_cast<uintptr_t>(packet) & 3))
  return -EINVAL;

 constexpr uint32_t setUconfigReg = 0x79;
 constexpr uint32_t primitiveTypeOffset = 0xc242 - 0xc000; // VGT_PRIMITIVE_TYPE
 constexpr uint32_t triangleList = 4;
 packet[0] = (3u << 30) | (1u << 16) | (setUconfigReg << 8);
 packet[1] = primitiveTypeOffset;
 packet[2] = triangleList;
 return 0;
}
int PS4_EncodeDrawAuto(uint32_t *packet, size_t capacityDwords, uint32_t vertexCount)
{
 constexpr uint32_t drawDwords = 7;
 if (!packet || capacityDwords < drawDwords ||
     (reinterpret_cast<uintptr_t>(packet) & 3) || !vertexCount)
  return -EINVAL;

 const OrbisGnmDrawFlags flags = {};
 return sceGnmDrawIndexAuto(packet, drawDwords, vertexCount, flags);
}

int PS4_EncodeDrawIndexed16(uint32_t *packet, size_t capacityDwords,
    const PS4GPUBuffer_t *indices, size_t offset, uint32_t indexCount)
{
 constexpr uint32_t drawDwords = 10;
 if (!packet || capacityDwords < 2 + drawDwords ||
     (reinterpret_cast<uintptr_t>(packet) & 3) || !indices || !indices->address ||
     !indexCount || offset > indices->requestedBytes ||
     indexCount > (indices->requestedBytes - offset) / sizeof(uint16_t))
  return -EINVAL;

 const uintptr_t base = reinterpret_cast<uintptr_t>(indices->address);
 if (offset > UINTPTR_MAX - base)
  return -EINVAL;
 const uintptr_t address = base + offset;
 constexpr uint64_t addressLimit = 1ull << 40;
 if ((address & 1) || address >= addressLimit ||
     static_cast<uint64_t>(indexCount) * sizeof(uint16_t) > addressLimit - address)
  return -EINVAL;

 const OrbisGnmDrawFlags flags = {};
 const int status = sceGnmDrawIndex(packet + 2, drawDwords, indexCount,
     reinterpret_cast<const void *>(address), flags);
 if (status < 0)
  return status;
 constexpr uint32_t indexTypeOpcode = 0x2a;
 packet[0] = (3u << 30) | (indexTypeOpcode << 8);
 packet[1] = 0; // Native 16-bit indices, no endian swap.
 return 0;
}

int PS4_SubmitDrawCommands(const PS4GPUBuffer_t *buffer, size_t offset, size_t commandBytes)
{
 if (!buffer || !buffer->address || !commandBytes || (commandBytes & 3) ||
     commandBytes > UINT32_MAX || offset > buffer->requestedBytes ||
     commandBytes > buffer->requestedBytes - offset)
  return -EINVAL;

 void *commands = static_cast<unsigned char *>(buffer->address) + offset;
 if (reinterpret_cast<uintptr_t>(commands) & 3)
  return -EINVAL;

 uint32_t bytes = static_cast<uint32_t>(commandBytes);
 __atomic_thread_fence(__ATOMIC_SEQ_CST);
 return sceGnmSubmitCommandBuffers(1, &commands, &bytes, nullptr, nullptr);
}

int PS4_FinishDrawSubmission()
{
 return sceGnmSubmitDone();
}
#endif






