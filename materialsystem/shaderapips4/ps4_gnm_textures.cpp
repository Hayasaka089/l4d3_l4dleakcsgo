#ifdef _PS4
#include "ps4_gnm_textures.h"
#include "ps4/ps4_gpu_memory.h"
#include <errno.h>
#include <limits.h>
#include <stdint.h>

namespace PS4GnmTextures
{
namespace
{
enum { kTextureSlots = 64, kMaxMipLevels = 16 };
const size_t kMaximumTextureBytes = 128u * 1024u * 1024u;
struct Record
{
 PS4GPUBuffer_t gpu;
 PS4LinearMipLayout_t mips[kMaxMipLevels];
 unsigned width, height, depth, count;
 ImageFormat format;
 uint32_t generation;
 bool active;
 Record() : width(0), height(0), depth(0), count(0),
     format(IMAGE_FORMAT_UNKNOWN), generation(0), active(false) {}
};
Record s_records[kTextureSlots];

Record *Lookup(uint32_t handle)
{
 const unsigned encoded = handle & 0xffu;
 if (!encoded || encoded > kTextureSlots || !(handle >> 8)) return NULL;
 Record &record = s_records[encoded - 1];
 return record.active && record.generation == (handle >> 8) ? &record : NULL;
}
}

uint32_t Create(unsigned width, unsigned height, unsigned depth,
    ImageFormat format, unsigned mipCount, int *error)
{
 if (error) *error = -EINVAL;
 if (!width || !height || !depth || width > 8192 || height > 8192 ||
     depth > 256 || !mipCount || mipCount > kMaxMipLevels) return 0;
 unsigned slot = 0;
 for (; slot < kTextureSlots && s_records[slot].active; ++slot) {}
 if (slot == kTextureSlots) { if (error) *error = -ENOSPC; return 0; }

 Record &record = s_records[slot];
 size_t allocation = 0;
 for (unsigned mip = 0; mip < mipCount; ++mip)
 {
  const int status = PS4_ComputeLinearMipLayout(format, width, height, depth,
      mip, 256, 256, &record.mips[mip]);
  if (status < 0) { if (error) *error = status; return 0; }
  const PS4LinearMipLayout_t &layout = record.mips[mip];
  if (layout.offset > kMaximumTextureBytes ||
      layout.bytes > kMaximumTextureBytes - layout.offset)
  { if (error) *error = -ENOMEM; return 0; }
  allocation = layout.offset + layout.bytes;
 }
 const int status = PS4_AllocateGPUBuffer(&record.gpu, allocation, 16384, false);
 if (status < 0) { if (error) *error = status; return 0; }
 record.width = width; record.height = height; record.depth = depth;
 record.count = mipCount; record.format = format;
 if (!++record.generation || record.generation > 0x7fffffu) record.generation = 1;
 record.active = true;
 if (error) *error = 0;
 return (record.generation << 8) | (slot + 1);
}

int UploadMip(uint32_t handle, unsigned mip, const void *data, size_t bytes,
    ImageFormat sourceFormat)
{
 Record *record = Lookup(handle);
 if (!record || mip >= record->count || !data || sourceFormat != record->format)
  return -EINVAL;
 const PS4LinearMipLayout_t &layout = record->mips[mip];
 if (layout.rowBytes > SIZE_MAX / layout.rows ||
     layout.rowBytes * layout.rows > SIZE_MAX / layout.depth ||
     bytes != layout.rowBytes * layout.rows * layout.depth)
  return -EINVAL;
 unsigned width = record->width, height = record->height, depth = record->depth;
 for (unsigned i = 0; i < mip; ++i)
 {
  if (width > 1) width /= 2;
  if (height > 1) height /= 2;
  if (depth > 1) depth /= 2;
 }
 return PS4_StageTextureMip(&record->gpu, layout.offset, layout.pitch,
     data, bytes, sourceFormat, width, height, depth);
}

bool Exists(uint32_t handle) { return Lookup(handle) != NULL; }

int Delete(uint32_t handle)
{
 Record *record = Lookup(handle);
 if (!record) return -EINVAL;
 const int status = PS4_ReleaseGPUBuffer(&record->gpu);
 if (status < 0) return status;
 record->active = false;
 return 0;
}

void ReleaseAll()
{
 for (unsigned i = 0; i < kTextureSlots; ++i)
  if (s_records[i].active)
   Delete((s_records[i].generation << 8) | (i + 1));
}
}
#endif
