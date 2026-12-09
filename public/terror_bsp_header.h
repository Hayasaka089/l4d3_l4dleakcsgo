#pragma once
#include "bspfile.h"
// L4D2 PC v21 stores each lump as version,offset,length,fourCC.
// Decode in memory only. Native CS:GO lump tables keep their original layout.
inline bool TerrorDecodeBSPHeader(BSPHeader_t &header, unsigned int bytes)
{
 if (bytes < sizeof(header) || header.ident != IDBSPHEADER || header.m_nVersion < MINBSPVERSION || header.m_nVersion > BSPVERSION) return false;
 BSPHeader_t decoded=header;
 if (header.m_nVersion==21 && header.lumps[LUMP_ENTITIES].fileofs==0 && header.lumps[LUMP_ENTITIES].filelen >= (int)sizeof(header))
  for(int i=0;i<HEADER_LUMPS;++i){decoded.lumps[i].version=header.lumps[i].fileofs;decoded.lumps[i].fileofs=header.lumps[i].filelen;decoded.lumps[i].filelen=header.lumps[i].version;}
 for(int i=0;i<HEADER_LUMPS;++i){const lump_t &l=decoded.lumps[i];if(l.fileofs<0 || l.filelen<0 || l.version<0 || (unsigned)l.fileofs>bytes || (unsigned)l.filelen>bytes-(unsigned)l.fileofs || (l.filelen && l.fileofs<(int)sizeof(header)))return false;}
 header=decoded;return true;
}
