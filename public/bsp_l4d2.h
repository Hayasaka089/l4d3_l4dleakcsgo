// Native PC BSP header decoding. Original files are never rewritten.
#ifndef BSP_L4D2_H
#define BSP_L4D2_H
#include "bspfile.h"

// BSPVERSION remains the compiler output version (20).
#define L4D2_BSPVERSION 21

inline bool DecodeSupportedBSPHeader( dheader_t &header, unsigned int fileSize )
{
	if ( fileSize < sizeof(dheader_t) || header.ident != IDBSPHEADER )
		return false;
	if ( header.version < MINBSPVERSION || header.version > L4D2_BSPVERSION )
		return false;

	dheader_t decoded = header;
	if ( header.version == L4D2_BSPVERSION )
	{
		// L4D2 stores each lump as version, offset, length, uncompressedSize.
		// Do not accept unrelated version-21 branches with a different layout.
		if ( header.lumps[LUMP_ENTITIES].fileofs != 0 )
			return false;
		for ( int i = 0; i < HEADER_LUMPS; ++i )
		{
			decoded.lumps[i].version = header.lumps[i].fileofs;
			decoded.lumps[i].fileofs = header.lumps[i].filelen;
			decoded.lumps[i].filelen = header.lumps[i].version;
		}
	}
	for ( int i = 0; i < HEADER_LUMPS; ++i )
	{
		const lump_t &lump = decoded.lumps[i];
		if ( lump.fileofs < 0 || lump.filelen < 0 || lump.version < 0 ||
			(unsigned int)lump.fileofs > fileSize ||
			(unsigned int)lump.filelen > fileSize - (unsigned int)lump.fileofs ||
			(lump.filelen && lump.fileofs < (int)sizeof(dheader_t)) )
			return false;
	}
	header = decoded;
	return true;
}
#endif
