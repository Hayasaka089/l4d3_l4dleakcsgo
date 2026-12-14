//========== Copyright © 2008, Valve Corporation, All rights reserved. ========
/*! \file
	\brief Contain some implementation of vector2Ds as Squirrel objects.
 */
//=============================================================================

#include "platform.h"
#include "mathlib/vector2d.h"
#include "tier1/fmtstr.h"
#include "squirrel.h"
#include "sqplus.h"
#include "memdbgon.h"

#define TYPETAG_VECTOR2D ((SQUserPointer)4)

static SQInteger Vector2DRelease( SQUserPointer p, SQInteger size )
{
	delete (Vector2D *)p;
	return 0;
}

static SQInteger Vector2DConstruct( HSQUIRRELVM hVM )
{
	StackHandler sa(hVM);
	Vector2D *pVector2D = new Vector2D;

	int i;
	for ( i = 0; i < 2 && i < sa.GetParamCount() - 1; i++ )
	{
		(*pVector2D)[i] = sa.GetFloat(i + 2);
	}

	for ( ; i < 2 ; i++ )
	{
		(*pVector2D)[i] = 0;
	}

	sq_setinstanceup(hVM, 1, pVector2D);
	sq_setreleasehook( hVM, 1, &Vector2DRelease );
	return 0;
}

static SQInteger Vector2DGet( HSQUIRRELVM hVM )
{
	StackHandler sa(hVM);
	Vector2D *pVector2D = (Vector2D *)sa.GetInstanceUp(1,TYPETAG_VECTOR2D);
	if ( !pVector2D )
	{
		sq_throwerror( hVM, "null vector2D" );
		return SQ_ERROR;
	}

	const char *pszKey = sa.GetString( 2 );
	if ( pszKey && *pszKey && !*(pszKey + 1) )
	{
		int index = *pszKey - 'x';
		if ( index >=0 && index <= 1 )
		{
			sq_pushfloat( hVM, (*pVector2D)[index] );
			return 1;
		}
	}
	return SQ_ERROR;
}

static SQInteger Vector2DSet( HSQUIRRELVM hVM )
{
	StackHandler sa(hVM);
	Vector2D *pVector2D = (Vector2D *)sa.GetInstanceUp(1,TYPETAG_VECTOR2D);
	if ( !pVector2D )
	{
		sq_throwerror( hVM, "null vector2D" );
		return SQ_ERROR;
	}

	const char *pszKey = sa.GetString( 2 );
	if ( pszKey && *pszKey && !*(pszKey + 1) )
	{
		int index = *pszKey - 'x';
		if ( index >=0 && index <= 1 )
		{
			(*pVector2D)[index] = sa.GetFloat(3);
			sq_pushfloat( hVM, (*pVector2D)[index] );
			return 0;
		}
	}
	return SQ_ERROR;
}

static SQInteger Vector2DIterate( HSQUIRRELVM hVM )
{
	StackHandler sa(hVM);
	static const char *results[] =
	{
		"x", "y"
	};
	const char *pszKey = (sa.GetType( 2 ) == OT_NULL ) ? "w" : sa.GetString( 2 );
	if ( pszKey && *pszKey && !*(pszKey + 1) )
	{
		int index = ( *pszKey - 'x' ) + 1;
		if ( index >=0 && index <= 1 )
		{
			sa.Return( results[index] );
			return 1;
		}
		sq_pushnull( hVM );
		return 1;
	}
	return SQ_ERROR;
}

static SQInteger Vector2DToString( HSQUIRRELVM hVM )
{
	StackHandler sa(hVM);
	Vector2D *pVector2D = (Vector2D *)sa.GetInstanceUp(1,TYPETAG_VECTOR2D);
	if ( !pVector2D )
	{
		sq_throwerror( hVM, "null vector2D" );
		return SQ_ERROR;
	}

	sa.Return( (static_cast<const char *>(CFmtStr("(vector2D : (%f, %f))", pVector2D->x, pVector2D->y))) );
	return 1;
}

static SQInteger Vector2DTypeOf( HSQUIRRELVM hVM )
{
	StackHandler sa(hVM);
	sa.Return( "Vector2D" );
	return 1;
}

static SQInteger Vector2DToKeyValueString( HSQUIRRELVM hVM )
{
	StackHandler sa(hVM);
	Vector2D *pVector2D = (Vector2D *)sa.GetInstanceUp(1,TYPETAG_VECTOR2D);
	if ( !pVector2D )
	{
		sq_throwerror( hVM, "null vector2D" );
		return SQ_ERROR;
	}

	sa.Return( (static_cast<const char *>(CFmtStr("%f %f", pVector2D->x, pVector2D->y))) );
	return 1;
}

static SQInteger Vector2DAdd( HSQUIRRELVM hVM )
{
	StackHandler sa(hVM);
	Vector2D *pVector2DSrc = (Vector2D *)sa.GetInstanceUp(1,TYPETAG_VECTOR2D);
	Vector2D *pVector2DAdd = (Vector2D *)sa.GetInstanceUp(2,TYPETAG_VECTOR2D);

	if ( !pVector2DSrc || !pVector2DAdd )
	{
		sq_throwerror( hVM, "null vector2D" );
		return SQ_ERROR;
	}

	Vector2D *pResult = new Vector2D;

	*pResult = *pVector2DSrc + *pVector2DAdd;

	sq_getclass( hVM, 1 );
	sq_createinstance( hVM, -1 );
	sq_setinstanceup( hVM, -1, (SQUserPointer)pResult );
	sq_setreleasehook( hVM, -1, &Vector2DRelease );
	sq_remove( hVM, -2 );

	return 1;
}

static SQInteger Vector2DSubtract( HSQUIRRELVM hVM )
{
	StackHandler sa(hVM);
	Vector2D *pVector2DSrc = (Vector2D *)sa.GetInstanceUp(1,TYPETAG_VECTOR2D);
	Vector2D *pVector2DAdd = (Vector2D *)sa.GetInstanceUp(2,TYPETAG_VECTOR2D);

	if ( !pVector2DSrc || !pVector2DAdd )
	{
		sq_throwerror( hVM, "null vector2D" );
		return SQ_ERROR;
	}

	Vector2D *pResult = new Vector2D;

	*pResult = *pVector2DSrc - *pVector2DAdd;

	sq_getclass( hVM, 1 );
	sq_createinstance( hVM, -1 );
	sq_setinstanceup( hVM, -1, (SQUserPointer)pResult );
	sq_setreleasehook( hVM, -1, &Vector2DRelease );
	sq_remove( hVM, -2 );

	return 1;
}

static SQInteger Vector2DScale( HSQUIRRELVM hVM )
{
	StackHandler sa(hVM);
	Vector2D *pVector2DSrc = (Vector2D *)sa.GetInstanceUp(1,TYPETAG_VECTOR2D);

	if ( !pVector2DSrc )
	{
		sq_throwerror( hVM, "null vector2D" );
		return SQ_ERROR;
	}

	float scale = sa.GetFloat( 2 );
	Vector2D *pResult = new Vector2D;

	*pResult = *pVector2DSrc * scale;

	sq_getclass( hVM, 1 );
	sq_createinstance( hVM, -1 );
	sq_setinstanceup( hVM, -1, (SQUserPointer)pResult );
	sq_setreleasehook( hVM, -1, &Vector2DRelease );
	sq_remove( hVM, -2 );

	return 1;
}

static SQInteger Vector2DLength( HSQUIRRELVM hVM )
{
	StackHandler sa(hVM);
	Vector2D *pVector2D = (Vector2D *)sa.GetInstanceUp(1,TYPETAG_VECTOR2D);

	if ( !pVector2D )
	{
		sq_throwerror( hVM, "null vector2D" );
		return SQ_ERROR;
	}

	float flLength = pVector2D->Length();
	sa.Return( flLength );

	return 1;
}

static SQInteger Vector2DLengthSqr( HSQUIRRELVM hVM )
{
	StackHandler sa(hVM);
	Vector2D *pVector2D = (Vector2D *)sa.GetInstanceUp(1,TYPETAG_VECTOR2D);

	if ( !pVector2D )
	{
		sq_throwerror( hVM, "null vector2D" );
		return SQ_ERROR;
	}

	float flLength = pVector2D->LengthSqr();
	sa.Return( flLength );

	return 1;
}

static SQInteger Vector2DDot( HSQUIRRELVM hVM )
{
	StackHandler sa(hVM);
	Vector2D *pVector2DSrc = (Vector2D *)sa.GetInstanceUp(1,TYPETAG_VECTOR2D);
	Vector2D *pVector2DAdd = (Vector2D *)sa.GetInstanceUp(2,TYPETAG_VECTOR2D);

	if ( !pVector2DSrc || !pVector2DAdd )
	{
		sq_throwerror( hVM, "null vector2D" );
		return SQ_ERROR;
	}

	float flResult = (*pVector2DSrc).Dot( *pVector2DAdd );
	sa.Return( flResult );

	return 1;
}

static SQInteger Vector2DNorm( HSQUIRRELVM hVM )
{
	StackHandler sa(hVM);
	Vector2D *pVector2D = (Vector2D *)sa.GetInstanceUp(1,TYPETAG_VECTOR2D);

	if ( !pVector2D )
	{
		sq_throwerror( hVM, "null vector2D" );
		return SQ_ERROR;
	}

	float flLength = pVector2D->NormalizeInPlace();
	sa.Return( flLength );

	return 1;
}


static const SQRegFunction g_Vector2DFuncs[] =
{
	{ "constructor",	Vector2DConstruct,	0, NULL },
	{ "_get",			Vector2DGet,		2, ".." },
	{ "_set",			Vector2DSet,		3, "..n" },
	{ "_tostring",		Vector2DToString,	0, NULL },
	{ "_typeof",		Vector2DTypeOf,		0, NULL },
	{ "_nexti",			Vector2DIterate,	0, NULL },
	{ "_add",			Vector2DAdd,		2, NULL },
	{ "_sub",			Vector2DSubtract,	2, NULL },
	{ "_mul",			Vector2DScale,		2, NULL },
	{ "ToKVString",		Vector2DToKeyValueString, 0, NULL },
	{ "Length",			Vector2DLength,		0, NULL },
	{ "LengthSqr",		Vector2DLengthSqr,	0, NULL },
	{ "Dot",			Vector2DDot,		2, NULL },
	{ "Norm",			Vector2DNorm,		0, NULL },
};


bool RegisterVector2D( HSQUIRRELVM hVM )
{
	int top = sq_gettop( hVM );

	sq_pushroottable(hVM);
	sq_pushstring(hVM,"Vector2D",-1);

	if (SQ_FAILED(sq_newclass(hVM,0))) 
	{
		sq_settop(hVM,top);
		return false;
	}
	HSQOBJECT hClass;
	sq_getstackobj(hVM,-1, &hClass);
	sq_settypetag(hVM,-1,TYPETAG_VECTOR2D);
	sq_newslot(hVM,-3,SQFalse);

	sq_pushobject( hVM, hClass );
	for ( int i = 0; i < ARRAYSIZE(g_Vector2DFuncs); i++ )
	{
		sq_pushstring(hVM,g_Vector2DFuncs[i].name,-1);
		sq_newclosure(hVM,g_Vector2DFuncs[i].f,0);
		if ( g_Vector2DFuncs[i].nparamscheck )
			sq_setparamscheck(hVM,g_Vector2DFuncs[i].nparamscheck,g_Vector2DFuncs[i].typemask);
		sq_setnativeclosurename(hVM,-1,g_Vector2DFuncs[i].name);
		sq_newslot(hVM,-3,SQFalse);
	}

	sq_pop(hVM,1);

	sq_settop( hVM, top );
	return true;
}