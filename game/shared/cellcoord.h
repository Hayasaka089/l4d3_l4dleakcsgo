//========= Copyright © 1996-2009, Valve Corporation, All rights reserved. ============//
//
// Purpose: Utility functions for cell coordinate calculations
// to reduce bandwidth usage
//
// $NoKeywords: $
//=============================================================================//

#ifndef CELLCOORD_H
#define CELLCOORD_H
#ifdef _WIN32
#pragma once
#endif

#include "worldsize.h"

// Given a world coord, return the cell it should be in
inline int CellFromCoord( int cellwidth, float f )
{
#if TERROR_WORLD_COORD_BITS > 14
	// Floor before adding the large world bias, preserving cell selection near zero.
	// Cell widths are powers of two and divide MAX_COORD_INTEGER exactly.
	const int cells = COORD_EXTENT / cellwidth;
	if ( !(f >= MIN_COORD_FLOAT) ) return 0;
	if ( f >= MAX_COORD_FLOAT ) return cells - 1;
	return int( floor( double(f) / cellwidth ) ) + MAX_COORD_INTEGER / cellwidth;
#else
	// We handle each side of zero difference to reduce precision errors
	if ( f < 0.0f )
	{
		return Float2Int( f + MAX_COORD_INTEGER ) / cellwidth;
	}
	else
	{
		return Float2Int(f) / cellwidth + ( MAX_COORD_INTEGER / cellwidth );
	}
#endif
}

// Given a cell and a world coord, return the offset into the cell
// cell should have been returned from CellFromCoord with the same f, we don't
// recompute here
inline float CellInCoord( int cellwidth, int cell, float f )
{
#if TERROR_WORLD_COORD_BITS > 14
	// Keep the relative calculation in double, and never encode cellwidth itself:
	// the cell codec only has enough integer bits for [0, cellwidth).
	const float offset = float( double(f) - double(cell * cellwidth - MAX_COORD_INTEGER) );
	if ( offset >= float(cellwidth) ) return nextafterf( float(cellwidth), 0.0f );
	return MAX( 0.0f, offset );
#else
	float r;

	int c = abs( cell * cellwidth - MAX_COORD_INTEGER ) ;

	if ( f < 0.0f )
	{
		r = c + f;
	}
	else
	{
		r = f - c;
	}

	// Pecision errors can futz the edges
	return clamp( r, 0.0f, (float)cellwidth );
#endif
}

// Given a cell and an offset in that cell, reconstructor the world coord
inline float CoordFromCell( int cellwidth, int cell, float f )
{
	int cellPos = ( cell * cellwidth );

	float r = ( cellPos - MAX_COORD_INTEGER ) + f;
	return r;
}

#endif //CELLCOORDCONVERTER_H

