#pragma once
#include "bspfile.h"
#include <string.h>

#ifdef TERROR
// Field-wise conversion avoids layout aliasing and keeps legacy padding out of
// the new records. Bounds are widened (or checked before narrowing on write).
template <class D, class S> static void ConvertNode( D &dst, const S &src )
{
	memset( &dst, 0, sizeof(dst) );
	dst.planenum = src.planenum;
	dst.children[0] = src.children[0];
	dst.children[1] = src.children[1];
	for ( int axis = 0; axis < 3; ++axis )
	{
		dst.mins[axis] = src.mins[axis];
		dst.maxs[axis] = src.maxs[axis];
	}
	dst.firstface = src.firstface;
	dst.numfaces = src.numfaces;
	dst.area = src.area;
}

template <class D, class S> static void ConvertLeaf( D &dst, const S &src )
{
	memset( &dst, 0, sizeof(dst) );
	dst.contents = src.contents;
	dst.cluster = src.cluster;
	dst.area = src.area;
	dst.flags = src.flags;
	for ( int axis = 0; axis < 3; ++axis )
	{
		dst.mins[axis] = src.mins[axis];
		dst.maxs[axis] = src.maxs[axis];
	}
	dst.firstleafface = src.firstleafface;
	dst.numleaffaces = src.numleaffaces;
	dst.firstleafbrush = src.firstleafbrush;
	dst.numleafbrushes = src.numleafbrushes;
	dst.leafWaterDataID = src.leafWaterDataID;
}

template <class T> static bool FitsLegacyBounds( const T &record )
{
	for ( int axis = 0; axis < 3; ++axis )
	{
		if ( record.mins[axis] < -32768 || record.mins[axis] > 32767 ||
			 record.maxs[axis] < -32768 || record.maxs[axis] > 32767 )
			return false;
	}
	return true;
}

template <class T> static bool FitsLegacyNodeRefs( const T &record )
{
	return record.firstface <= 65535u && record.numfaces <= 65535u;
}

template <class T> static bool FitsLegacyLeafRefs( const T &record )
{
	return record.firstleafface <= 65535u && record.numleaffaces <= 65535u &&
		record.firstleafbrush <= 65535u && record.numleafbrushes <= 65535u;
}

#endif
