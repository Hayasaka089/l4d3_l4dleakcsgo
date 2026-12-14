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
#ifdef TERROR
 const int nodeVersion = decoded.lumps[LUMP_NODES].version;
 const int leafVersion = decoded.lumps[LUMP_LEAFS].version;
 const bool extendedNodes = nodeVersion == LUMP_NODES_BOUNDS32_VERSION;
 const bool extendedLeafs = leafVersion == LUMP_LEAFS_BOUNDS32_VERSION;
 const bool nodeRefs = nodeVersion == LUMP_NODES_REFS32_VERSION;
 const bool leafRefs = leafVersion == LUMP_LEAFS_REFS32_VERSION;
 if (nodeVersion != 0 && !extendedNodes && !nodeRefs) return false;
 if (leafVersion != 0 && leafVersion != 1 && !extendedLeafs && !leafRefs) return false;
 const bool extendedEdges = decoded.lumps[LUMP_EDGES].version == LUMP_EDGES_VERTEX32_VERSION;
 if (decoded.lumps[LUMP_EDGES].version != 0 && !extendedEdges) return false;
 const bool plane32 = decoded.lumps[LUMP_FACES].version == LUMP_FACES_PLANE32_VERSION ||
  decoded.lumps[LUMP_FACES_HDR].version == LUMP_FACES_PLANE32_VERSION ||
  decoded.lumps[LUMP_ORIGINALFACES].version == LUMP_FACES_PLANE32_VERSION ||
  decoded.lumps[LUMP_BRUSHSIDES].version == LUMP_BRUSHSIDES_PLANE32_VERSION;
 if (decoded.lumps[LUMP_FACES].version > LUMP_FACES_PLANE32_VERSION ||
  decoded.lumps[LUMP_FACES_HDR].version > LUMP_FACES_PLANE32_VERSION ||
  decoded.lumps[LUMP_ORIGINALFACES].version > LUMP_FACES_PLANE32_VERSION ||
  decoded.lumps[LUMP_BRUSHSIDES].version > LUMP_BRUSHSIDES_PLANE32_VERSION) return false;
 const int normalVersion = decoded.lumps[LUMP_VERTNORMALINDICES].version;
 if (normalVersion != 0 && normalVersion != LUMP_VERTNORMALINDICES_NORMAL32_VERSION) return false;
 const bool normal32 = normalVersion == LUMP_VERTNORMALINDICES_NORMAL32_VERSION;
 const int primVersion = decoded.lumps[LUMP_PRIMITIVES].version;
 if (primVersion != 0 && primVersion != LUMP_PRIMITIVES_OFFSET32_VERSION) return false;
 const bool primitive32 = primVersion == LUMP_PRIMITIVES_OFFSET32_VERSION;
 const int leafBrushVersion = decoded.lumps[LUMP_LEAFBRUSHES].version;
 const int faceBrushVersion = decoded.lumps[LUMP_FACEBRUSHES].version;
 const int faceBrushListVersion = decoded.lumps[LUMP_FACEBRUSHLIST].version;
 if (leafBrushVersion != 0 && leafBrushVersion != LUMP_LEAFBRUSHES_BRUSH32_VERSION) return false;
 if (faceBrushVersion != 0 && faceBrushVersion != LUMP_FACEBRUSHES_BRUSH32_VERSION) return false;
 if (faceBrushListVersion != 0 && faceBrushListVersion != LUMP_FACEBRUSHLIST_REFS32_VERSION) return false;
 const bool brush32 = leafBrushVersion || faceBrushVersion || faceBrushListVersion;
 const int ambientLdrVersion = decoded.lumps[LUMP_LEAF_AMBIENT_INDEX].version;
 const int ambientHdrVersion = decoded.lumps[LUMP_LEAF_AMBIENT_INDEX_HDR].version;
 if (ambientLdrVersion != 0 && ambientLdrVersion != LUMP_LEAF_AMBIENT_INDEX_REFS32_VERSION) return false;
 if (ambientHdrVersion != 0 && ambientHdrVersion != LUMP_LEAF_AMBIENT_INDEX_REFS32_VERSION) return false;
 const bool ambient32 = ambientLdrVersion || ambientHdrVersion;
 const int faceVersion = decoded.lumps[LUMP_LEAFFACES].version;
 if (faceVersion != 0 && faceVersion != LUMP_LEAFFACES_FACE32_VERSION) return false;
 const int dispVersion = decoded.lumps[LUMP_DISPINFO].version;
 if (dispVersion != 0 && dispVersion != LUMP_DISPINFO_FACE32_VERSION) return false;
 const int required = dispVersion ? BSPVERSION_DISPFACE32 : faceVersion ? BSPVERSION_FACE32 : ambient32 ? BSPVERSION_AMBIENT32 : brush32 ? BSPVERSION_BRUSH32 : primitive32 ? BSPVERSION_PRIMITIVE32 : normal32 ? BSPVERSION_NORMAL32 : plane32 ? BSPVERSION_PLANE32 : nodeRefs || leafRefs ? BSPVERSION_REFS32 : extendedEdges ? BSPVERSION_VERTEX32 :
  extendedNodes || extendedLeafs ? BSPVERSION_BOUNDS32 : BSPVERSION_LEGACY;
 if (required == BSPVERSION_LEGACY ? decoded.m_nVersion > required : decoded.m_nVersion != required) return false;
#endif
 header=decoded;return true;
}
