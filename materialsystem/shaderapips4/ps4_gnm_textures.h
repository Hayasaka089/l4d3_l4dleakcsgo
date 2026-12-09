#ifndef MATERIALSYSTEM_PS4_GNM_TEXTURES_H
#define MATERIALSYSTEM_PS4_GNM_TEXTURES_H

#include "bitmap/imageformat_declarations.h"
#include <stddef.h>
#include <stdint.h>

// Native PS4 GPU allocation and Source linear mip staging. Handles are scoped
// to this renderer, never pointers or desktop D3D texture identifiers.
namespace PS4GnmTextures
{
// Returns nonzero handle on success, zero otherwise. Errno/native error in out.
uint32_t Create(unsigned width, unsigned height, unsigned depth,
    ImageFormat format, unsigned mipCount, int *error);
int UploadMip(uint32_t handle, unsigned mip, const void *data, size_t bytes,
    ImageFormat sourceFormat);
int Delete(uint32_t handle);
bool Exists(uint32_t handle);
void ReleaseAll();
}

#endif
