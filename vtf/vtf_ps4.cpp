// PS4 consumes linear, little-endian VTF assets. GPU layout conversion belongs
// to texture upload, not the PS3/X360 packed-file readers.
#ifdef _PS4
#include "cvtf.h"
#include "tier1/utlbuffer.h"
#include "tier1/utlvector.h"
#include "tier2/fileutils.h"
#include "tier0/memdbgon.h"

int CVTFTexture::UpdateOrCreate( const char *, const char *, bool )
{
 // As with the original runtime policy, asset creation is an offline tool task.
 // This status explicitly says no converted file was generated.
 return UOC_NOT_CREATED;
}

bool CVTFTexture::UnserializeFromBuffer( CUtlBuffer &buf, bool, bool headerOnly,
 bool preloadOnly, int mipSkip )
{
 const int start = buf.TellGet();
 VTFFileHeader_t header;
 if ( !ReadHeader( buf, header ) ) return false;
 buf.SeekGet( CUtlBuffer::SEEK_HEAD, start );
 if ( mipSkip < 0 || !header.numMipLevels || mipSkip >= header.numMipLevels ) return false;
 ReleaseImageMemory();
 ReleaseResources();
 // The shared reader copies into owned storage, so volatile input is safe.
 // Linear files have no special console preload blob: a preload requests the
 // full required CPU image. FileSize(preloadOnly) reports the same full size.
 if ( !Unserialize( buf, headerOnly, mipSkip ) ) return false;
 m_PS4MappingWidth = header.width; m_PS4MappingHeight = header.height;
 m_PS4MappingDepth = header.depth; m_PS4MipSkip = headerOnly ? 0 : mipSkip;
 memset( m_PS4LowResSample, 0, sizeof(m_PS4LowResSample) );
 if ( !headerOnly && m_pLowResImageData && m_nLowResImageWidth > 0 && m_nLowResImageHeight > 0 )
 {
  const int pixels = m_nLowResImageWidth * m_nLowResImageHeight;
  CUtlVector<unsigned char> rgba;
  rgba.SetCount( pixels * 4 );
  if ( !ImageLoader::ConvertImageFormat( m_pLowResImageData, m_LowResImageFormat,
   rgba.Base(), IMAGE_FORMAT_RGBA8888, m_nLowResImageWidth, m_nLowResImageHeight ) ) return false;
  unsigned sums[3] = {};
  for ( int i = 0; i < pixels; ++i )
   for ( int channel = 0; channel < 3; ++channel ) sums[channel] += rgba[i*4+channel];
  for ( int channel = 0; channel < 3; ++channel ) m_PS4LowResSample[channel] = (unsigned char)(sums[channel] / pixels);
  m_PS4LowResSample[3] = 255;
 }
 (void)preloadOnly;
 return true;
}

int CVTFTexture::FileSize( bool, int mipSkip ) const
{
 if ( mipSkip < 0 || mipSkip >= m_nMipCount ) return 0;
 // Conservative full CPU residency, including data needed by the shared reader.
 return FileSize( mipSkip );
}
int CVTFTexture::MappingWidth() const { return m_PS4MappingWidth ? m_PS4MappingWidth : m_nWidth; }
int CVTFTexture::MappingHeight() const { return m_PS4MappingHeight ? m_PS4MappingHeight : m_nHeight; }
int CVTFTexture::MappingDepth() const { return m_PS4MappingDepth ? m_PS4MappingDepth : m_nDepth; }
int CVTFTexture::MipSkipCount() const { return m_PS4MipSkip; }
unsigned char *CVTFTexture::LowResImageSample() { return m_PS4LowResSample; }
void CVTFTexture::ReleaseImageMemory()
{
 if ( m_nImageAllocSize ) delete[] m_pImageData;
 m_pImageData = NULL; m_nImageAllocSize = 0;
}
#endif

