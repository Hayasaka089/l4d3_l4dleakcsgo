 //========== Copyright (c) Valve Corporation, All rights reserved. ========
//
// Purpose:
//
//==========================================================================

//-------------------------------------
// Work around one of the headers below including crtdbg.h
#include "memdbgon.h"
#include "memdbgoff.h"
//-------------------------------------

#include <stdio.h>
#if defined( _PS3 ) || defined( POSIX )
#include <ctype.h>
#include <wctype.h>
#undef _STD_USING
#elif defined( _WIN32 )
#include <io.h>
#include <conio.h>
#include <direct.h>
#endif // _PS3

#ifdef _HAS_EXCEPTIONS
#undef _HAS_EXCEPTIONS
#endif

#define _HAS_EXCEPTIONS 0
#include <string>

#include "platform.h"

#include "tier1/utlmap.h"
#include "datamap.h"
#include "tier1/functors.h"
#include "tier1/utlvector.h"
#include "tier1/utlhash.h"
#include "tier1/utlbuffer.h"
#include "tier1/fmtstr.h"
#include "tier1/convar.h"
#include "mathlib/vector.h"
#ifdef TERROR
#include "mathlib/mathlib.h"
#endif
#include "vstdlib/random.h"

#pragma warning(push, 3)
#include "squirrel.h"
#include "sqstdaux.h"
#include "sqstdstring.h"
#include "sqstdmath.h"
#include "sqplus.h"
#include "sqrdbg.h"
#if defined( TERROR ) && defined( SQUIRREL_VERSION_NUMBER ) && SQUIRREL_VERSION_NUMBER >= 320
#define VSCRIPT_SQUIRREL32
#include "../../squirrel32/squirrel/sqpcheader.h"
#include "../../squirrel32/squirrel/sqvm.h"
#include "../../squirrel32/squirrel/sqstring.h"
#include "../../squirrel32/squirrel/sqarray.h"
#include "../../squirrel32/squirrel/sqtable.h"
#include "../../squirrel32/squirrel/squserdata.h"
#include "../../squirrel32/squirrel/sqfuncproto.h"
#include "../../squirrel32/squirrel/sqclass.h"
#include "../../squirrel32/squirrel/sqclosure.h"
static const SQObjectPtr _null_;
#define SQ_VALIDATE_REF_COUNT( object ) Assert( object )
#else
#include "../squirrel/sqstate.h"
#include "../squirrel/sqvm.h"
#include "../squirrel/sqobject.h"
#include "../squirrel/sqstring.h"
#include "../squirrel/sqarray.h"
#include "../squirrel/sqtable.h"
#include "../squirrel/squserdata.h"
#include "../squirrel/sqfuncproto.h"
#include "../squirrel/sqclass.h"
#include "../squirrel/sqclosure.h"
#endif
#include "sqdbgserver.h"
#pragma warning(pop)

#include "vscript/ivscript.h"
#include "tier0/vprof.h"

#include "init_nut.h"

#include "memdbgon.h"

#ifdef VSQUIRREL_DEBUG_SERIALIZATION
static SQObjectType lastType;
#endif

#if defined( _PS3 ) || defined( POSIX )
inline int64 max( int64 a, int64 b)
{
	return a > b ? a : b;
}

#endif
//-----------------------------------------------------------------------------
// Stub out unwanted features
//-----------------------------------------------------------------------------
extern "C" 
{

SQRESULT sqstd_register_iolib(HSQUIRRELVM)
{
	return SQ_OK;
}

SQRESULT sqstd_loadfile(HSQUIRRELVM,const SQChar *,SQBool)
{
	return SQ_ERROR;
}

}

//-------------------------------------------------------------------------
// Helpers
//-------------------------------------------------------------------------

const char *FieldTypeToString( int type )
{
	switch( type )
	{
		case FIELD_VOID:		return "void";
		case FIELD_FLOAT:		return "float";
		case FIELD_CSTRING:		return "string";
		case FIELD_VECTOR:		return "Vector";
#ifdef TERROR
		case FIELD_QANGLE: return "QAngle";
		case FIELD_QUATERNION: return "Quaternion";
#endif
		case FIELD_INTEGER:		return "int";
		case FIELD_BOOLEAN:		return "bool";
		case FIELD_CHARACTER:	return "char";
		case FIELD_HSCRIPT:		return "handle";
#ifdef TERROR
		case FIELD_VARIANT: return "variant";
		case FIELD_EHANDLE: return "ehandle";
		case FIELD_INTEGER64: return "int64";
		case FIELD_SHORT: return "short";
		case FIELD_UINT64: return "uint64";
		case FIELD_UINT: return "unsigned";
		case FIELD_FLOAT64: return "float64";
#endif
		default:				return "<unknown>";
	}
}

static const char *SQTypeToString( SQObjectType sqType )
{
	switch( sqType )
	{
		case OT_FLOAT:			return "FLOAT";
		case OT_INTEGER:		return "INTEGER";
		case OT_BOOL:			return "BOOL";
#ifdef TERROR
		case OT_EHANDLE: return "EHANDLE";
#endif
		case OT_STRING:			return "STRING";
		case OT_NULL:			return "NULL";
		case OT_TABLE:			return "TABLE";
		case OT_ARRAY:			return "ARRAY";
		case OT_CLOSURE:		return "CLOSURE";
		case OT_NATIVECLOSURE:	return "NATIVECLOSURE";
		case OT_USERDATA:		return "USERDATA";
		case OT_GENERATOR:		return "GENERATOR";
		case OT_THREAD:			return "THREAD";
		case OT_USERPOINTER:	return "USERPOINTER";
		case OT_CLASS:			return "CLASS";
		case OT_INSTANCE:		return "INSTANCE";
		case OT_WEAKREF:		return "WEAKREF";
	}
	return "<unknown>";
}


//-------------------------------------------------------------------------
// Vector
//-------------------------------------------------------------------------
#define TYPETAG_VECTOR ((SQUserPointer)1)
#ifdef TERROR
#define VECTOR_EXPECTED_TAG TYPETAG_VECTOR
#else
#define VECTOR_EXPECTED_TAG 0
#endif
SQInteger VectorRelease( SQUserPointer p, SQInteger size )
{
	delete (Vector *)p;
	return 0;
}

SQInteger VectorConstruct( HSQUIRRELVM hVM )
{
	StackHandler sa(hVM);
	Vector *pVector = new Vector;

	int i;
	for ( i = 0; i < 3 && i < sa.GetParamCount() - 1; i++ )
	{
		(*pVector)[i] = sa.GetFloat(i + 2);
	}

	for ( ; i < 3 ; i++ )
	{
		(*pVector)[i] = 0;
	}

	sq_setinstanceup(hVM, 1, pVector);
	sq_setreleasehook( hVM, 1, &VectorRelease );
	return 0;
}

SQInteger VectorGet( HSQUIRRELVM hVM )
{
	StackHandler sa(hVM);
	Vector *pVector = (Vector *)sa.GetInstanceUp(1,VECTOR_EXPECTED_TAG);
	if ( !pVector )
	{
		sq_throwerror( hVM, "null vector" );
		return SQ_ERROR;
	}

	const char *pszKey = sa.GetString( 2 );
	if ( pszKey && *pszKey && !*(pszKey + 1) )
	{
		int index = *pszKey - 'x';
		if ( index >=0 && index <= 2)
		{
			sq_pushfloat( hVM, (*pVector)[index] );
			return 1;
		}
	}
	return SQ_ERROR;
}

SQInteger VectorSet( HSQUIRRELVM hVM )
{
	StackHandler sa(hVM);
	Vector *pVector = (Vector *)sa.GetInstanceUp(1,VECTOR_EXPECTED_TAG);
	if ( !pVector )
	{
		sq_throwerror( hVM, "null vector" );
		return SQ_ERROR;
	}

	const char *pszKey = sa.GetString( 2 );
	if ( pszKey && *pszKey && !*(pszKey + 1) )
	{
		int index = *pszKey - 'x';
		if ( index >=0 && index <= 2)
		{
			(*pVector)[index] = sa.GetFloat(3);
			sq_pushfloat( hVM, (*pVector)[index] );
			return 0;
		}
	}
	return SQ_ERROR;
}

SQInteger VectorIterate( HSQUIRRELVM hVM )
{
	StackHandler sa(hVM);
	static const char *results[] =
	{
		"x", "y", "z"
	};
	const char *pszKey = (sa.GetType( 2 ) == OT_NULL ) ? "w" : sa.GetString( 2 );
	if ( pszKey && *pszKey && !*(pszKey + 1) )
	{
		int index = (*pszKey - 'x' ) + 1;
		if ( index >=0 && index <= 2)
		{
			sa.Return( results[index] );
			return 1;
		}
		sq_pushnull( hVM );
		return 1;
	}
	return SQ_ERROR;
}

SQInteger VectorToString( HSQUIRRELVM hVM )
{
	StackHandler sa(hVM);
	Vector *pVector = (Vector *)sa.GetInstanceUp(1,VECTOR_EXPECTED_TAG);
	if ( !pVector )
	{
		sq_throwerror( hVM, "null vector" );
		return SQ_ERROR;
	}

	sa.Return( (static_cast<const char *>(CFmtStr("(vector : (%f, %f, %f))", pVector->x, pVector->y, pVector->z))) );
	return 1;
}

SQInteger VectorTypeOf( HSQUIRRELVM hVM )
{
	StackHandler sa(hVM);
	sa.Return( "Vector" );
	return 1;
}

SQInteger VectorToKeyValueString( HSQUIRRELVM hVM )
{
	StackHandler sa(hVM);
	Vector *pVector = (Vector *)sa.GetInstanceUp(1,VECTOR_EXPECTED_TAG);
	if ( !pVector )
	{
		sq_throwerror( hVM, "null vector" );
		return SQ_ERROR;
	}

	sa.Return( (static_cast<const char *>(CFmtStr("%f %f %f))", pVector->x, pVector->y, pVector->z))) );
	return 1;
}

SQInteger VectorAdd( HSQUIRRELVM hVM )
{
	StackHandler sa(hVM);
	Vector *pVectorSrc = (Vector *)sa.GetInstanceUp(1,VECTOR_EXPECTED_TAG);
	Vector *pVectorAdd = (Vector *)sa.GetInstanceUp(2,VECTOR_EXPECTED_TAG);

	if ( !pVectorSrc || !pVectorAdd )
	{
		sq_throwerror( hVM, "null vector" );
		return SQ_ERROR;
	}

	Vector *pResult = new Vector;

	*pResult = *pVectorSrc + *pVectorAdd;

	sq_getclass( hVM, -1 );
	sq_createinstance( hVM, -1 );
	sq_setinstanceup( hVM, -1, (SQUserPointer)pResult );
	sq_setreleasehook( hVM, -1, &VectorRelease );
	sq_remove( hVM, -2 );

	return 1;
}

SQInteger VectorSubtract( HSQUIRRELVM hVM )
{
	StackHandler sa(hVM);
	Vector *pVectorSrc = (Vector *)sa.GetInstanceUp(1,VECTOR_EXPECTED_TAG);
	Vector *pVectorAdd = (Vector *)sa.GetInstanceUp(2,VECTOR_EXPECTED_TAG);

	if ( !pVectorSrc || !pVectorAdd )
	{
		sq_throwerror( hVM, "null vector" );
		return SQ_ERROR;
	}

	Vector *pResult = new Vector;

	*pResult = *pVectorSrc - *pVectorAdd;

	sq_getclass( hVM, -1 );
	sq_createinstance( hVM, -1 );
	sq_setinstanceup( hVM, -1, (SQUserPointer)pResult );
	sq_setreleasehook( hVM, -1, &VectorRelease );
	sq_remove( hVM, -2 );

	return 1;
}

SQInteger VectorScale( HSQUIRRELVM hVM )
{
	StackHandler sa(hVM);
	Vector *pVectorSrc = (Vector *)sa.GetInstanceUp(1,VECTOR_EXPECTED_TAG);

	if ( !pVectorSrc )
	{
		sq_throwerror( hVM, "null vector" );
		return SQ_ERROR;
	}

	float scale = sa.GetFloat( 2 );
	Vector *pResult = new Vector;

	*pResult = *pVectorSrc * scale;

	sq_getclass( hVM, -2 );
	sq_createinstance( hVM, -1 );
	sq_setinstanceup( hVM, -1, (SQUserPointer)pResult );
	sq_setreleasehook( hVM, -1, &VectorRelease );
	sq_remove( hVM, -2 );

	return 1;
}

SQInteger VectorLength( HSQUIRRELVM hVM )
{
	StackHandler sa(hVM);
	Vector *pVector = (Vector *)sa.GetInstanceUp(1,VECTOR_EXPECTED_TAG);
	
	if ( !pVector )
	{
		sq_throwerror( hVM, "null vector" );
		return SQ_ERROR;
	}

	float flLength = pVector->Length();
	sa.Return( flLength );
	
	return 1;
}

SQInteger VectorLengthSqr( HSQUIRRELVM hVM )
{
	StackHandler sa(hVM);
	Vector *pVector = (Vector *)sa.GetInstanceUp(1,VECTOR_EXPECTED_TAG);

	if ( !pVector )
	{
		sq_throwerror( hVM, "null vector" );
		return SQ_ERROR;
	}

	float flLength = pVector->LengthSqr();
	sa.Return( flLength );

	return 1;
}

SQInteger VectorLength2D( HSQUIRRELVM hVM )
{
	StackHandler sa(hVM);
	Vector *pVector = (Vector *)sa.GetInstanceUp(1,VECTOR_EXPECTED_TAG);

	if ( !pVector )
	{
		sq_throwerror( hVM, "null vector" );
		return SQ_ERROR;
	}

	float flLength = pVector->Length2D();
	sa.Return( flLength );

	return 1;
}

SQInteger VectorLength2DSqr( HSQUIRRELVM hVM )
{
	StackHandler sa(hVM);
	Vector *pVector = (Vector *)sa.GetInstanceUp(1,VECTOR_EXPECTED_TAG);

	if ( !pVector )
	{
		sq_throwerror( hVM, "null vector" );
		return SQ_ERROR;
	}

	float flLength = pVector->Length2DSqr();
	sa.Return( flLength );

	return 1;
}

SQInteger VectorCross( HSQUIRRELVM hVM )
{
	StackHandler sa(hVM);
	Vector *pVectorSrc = (Vector *)sa.GetInstanceUp(1,VECTOR_EXPECTED_TAG);
	Vector *pVectorAdd = (Vector *)sa.GetInstanceUp(2,VECTOR_EXPECTED_TAG);

	if ( !pVectorSrc || !pVectorAdd )
	{
		sq_throwerror( hVM, "null vector" );
		return SQ_ERROR;
	}

	Vector *pResult = new Vector;

	*pResult = (*pVectorSrc).Cross( *pVectorAdd );

	sq_getclass( hVM, -1 );
	sq_createinstance( hVM, -1 );
	sq_setinstanceup( hVM, -1, (SQUserPointer)pResult );
	sq_setreleasehook( hVM, -1, &VectorRelease );
	sq_remove( hVM, -2 );

	return 1;
}

SQInteger VectorDot( HSQUIRRELVM hVM )
{
	StackHandler sa(hVM);
	Vector *pVectorSrc = (Vector *)sa.GetInstanceUp(1,VECTOR_EXPECTED_TAG);
	Vector *pVectorAdd = (Vector *)sa.GetInstanceUp(2,VECTOR_EXPECTED_TAG);
	
	if ( !pVectorSrc || !pVectorAdd )
	{
		sq_throwerror( hVM, "null vector" );
		return SQ_ERROR;
	}

	float flResult = (*pVectorSrc).Dot( *pVectorAdd );
	sa.Return( flResult );

	return 1;
}

SQInteger VectorNorm( HSQUIRRELVM hVM )
{
	StackHandler sa(hVM);
	Vector *pVector = (Vector *)sa.GetInstanceUp(1,VECTOR_EXPECTED_TAG);

	if ( !pVector )
	{
		sq_throwerror( hVM, "null vector" );
		return SQ_ERROR;
	}

	float flLength = pVector->NormalizeInPlace();
	sa.Return( flLength );

	return 1;
}


SQRegFunction g_VectorFuncs[] =
{
	{ "constructor",	VectorConstruct,	0, NULL },
	{ "_get",			VectorGet,			2, ".." },
	{ "_set",			VectorSet,			3, "..n" },
	{ "_tostring",		VectorToString,		0, NULL },
	{ "_typeof",		VectorTypeOf,		0, NULL },
	{ "_nexti",			VectorIterate,		0, NULL },
	{ "_add",			VectorAdd,			2, NULL },
	{ "_sub",			VectorSubtract,		2, NULL },
	{ "_mul",			VectorScale,		2, NULL },
	{ "ToKVString",		VectorToKeyValueString, 0, NULL },
	{ "Length",			VectorLength,		0, NULL },
	{ "LengthSqr",		VectorLengthSqr,	0, NULL },
	{ "Length2D",		VectorLength2D,		0, NULL },
	{ "Length2DSqr",	VectorLength2DSqr,	0, NULL },
	{ "Length2DSqr",	VectorLength2DSqr,	0, NULL },
	{ "Dot",			VectorDot,			2, NULL },
	{ "Cross",			VectorCross,		2, NULL },
	{ "Norm",			VectorNorm,			0, NULL },
#ifdef TERROR
	// Retail registers Scale and _mul with the same native callback.
	{ "Scale", VectorScale, 2, NULL },
#endif
};


#ifdef TERROR
bool RegisterVector2D( HSQUIRRELVM hVM );
bool RegisterVector4D( HSQUIRRELVM hVM );
#endif

bool RegisterVector( HSQUIRRELVM hVM )
{
	int top = sq_gettop( hVM );

	sq_pushroottable(hVM);
	sq_pushstring(hVM,"Vector",-1);

	if (SQ_FAILED(sq_newclass(hVM,0))) 
	{
		sq_settop(hVM,top);
		return false;
	}
	HSQOBJECT hClass;
	sq_getstackobj(hVM,-1, &hClass);
	sq_settypetag(hVM,-1,TYPETAG_VECTOR);
	sq_createslot(hVM,-3);

	sq_pushobject( hVM, hClass );
	for ( int i = 0; i < ARRAYSIZE(g_VectorFuncs); i++ )
	{
		sq_pushstring(hVM,g_VectorFuncs[i].name,-1);
		sq_newclosure(hVM,g_VectorFuncs[i].f,0);
		if ( g_VectorFuncs[i].nparamscheck )
			sq_setparamscheck(hVM,g_VectorFuncs[i].nparamscheck,g_VectorFuncs[i].typemask);
		sq_setnativeclosurename(hVM,-1,g_VectorFuncs[i].name);
		sq_createslot(hVM,-3);
	}

	sq_pop(hVM,1);

	sq_settop( hVM, top );
	return true;
}

#ifdef TERROR
// QAngle is a separate native value type, not a Vector alias.
#define TYPETAG_QANGLE ((SQUserPointer)2)
#define TYPETAG_QUATERNION ((SQUserPointer)3)
static SQUserPointer GetTerrorMathTag( const SQClass *type )
{
	for ( ; type; type = type->_base )
		if ( type->_typetag == TYPETAG_VECTOR || type->_typetag == TYPETAG_QANGLE || type->_typetag == TYPETAG_QUATERNION )
			return type->_typetag;
	return NULL;
}
static SQInteger QAngleRelease( SQUserPointer value, SQInteger )
{
	delete static_cast<QAngle *>( value );
	return 0;
}
static QAngle *GetQAngle( HSQUIRRELVM vm, SQInteger index )
{
	SQUserPointer value = NULL;
	return SQ_SUCCEEDED( sq_getinstanceup( vm, index, &value, TYPETAG_QANGLE ) )
		? static_cast<QAngle *>( value ) : NULL;
}
static SQInteger PushTerrorMath( HSQUIRRELVM vm, const char *key, SQUserPointer value, SQRELEASEHOOK hook );
static SQInteger PushQAngle( HSQUIRRELVM vm, const QAngle &value )
{
	return PushTerrorMath( vm, "__TerrorQAngle", new QAngle( value ), &QAngleRelease );
}
// Retail math constructors/scaling convert nonnumeric arguments to zero.
static float TerrorMathNumber( HSQUIRRELVM vm, SQInteger index )
{
	const SQObjectType type = sq_gettype( vm, index );
	if ( type != OT_INTEGER && type != OT_FLOAT ) return 0.0f;
	SQFloat value = 0;
	sq_getfloat( vm, index, &value );
	return static_cast<float>( value );
}
static SQInteger QAngleConstruct( HSQUIRRELVM vm )
{
	const SQInteger count = sq_gettop( vm ) - 1;
	float xyz[3] = { 0, 0, 0 };
	for ( SQInteger i = 0; i < count && i < 3; ++i ) xyz[i] = TerrorMathNumber( vm, i + 2 );
	sq_setinstanceup( vm, 1, new QAngle( xyz[0], xyz[1], xyz[2] ) );
	sq_setreleasehook( vm, 1, &QAngleRelease );
	return 0;
}
static SQInteger QAngleCloned( HSQUIRRELVM vm )
{
	QAngle *original = GetQAngle( vm, 2 );
	if ( !original ) return sq_throwerror( vm, "QAngle expected" );
	sq_setinstanceup( vm, 1, new QAngle( *original ) );
	sq_setreleasehook( vm, 1, &QAngleRelease );
	return 0;
}
template <bool SET> static SQInteger QAngleComponent( HSQUIRRELVM vm )
{
	QAngle *value = GetQAngle( vm, 1 );
	const SQChar *key = NULL;
	if ( !value || SQ_FAILED( sq_getstring( vm, 2, &key ) ) ||
	     !key || !key[0] || key[1] || key[0] < 'x' || key[0] > 'z' )
		return sq_throwerror( vm, "Unknown QAngle component" );
	const int index = key[0] - 'x';
	if ( SET )
	{
		SQFloat component;
		if ( SQ_FAILED( sq_getfloat( vm, 3, &component ) ) )
			return sq_throwerror( vm, "QAngle component must be a number" );
		(*value)[index] = static_cast<float>( component );
		return 0;
	}
	sq_pushfloat( vm, (*value)[index] );
	return 1;
}
template <int OP> static SQInteger QAngleArithmetic( HSQUIRRELVM vm )
{
	QAngle *left = GetQAngle( vm, 1 );
	if ( !left ) return sq_throwerror( vm, "QAngle expected" );
	QAngle result( 0, 0, 0 );
	if ( OP == 2 )
	{
		const float scale = TerrorMathNumber( vm, 2 );
		for ( int i = 0; i < 3; ++i ) result[i] = (*left)[i] * scale;
	}
	else
	{
		QAngle *right = GetQAngle( vm, 2 );
		if ( !right ) return sq_throwerror( vm, "QAngle expected" );
		for ( int i = 0; i < 3; ++i )
			result[i] = OP == 0 ? (*left)[i] + (*right)[i] : (*left)[i] - (*right)[i];
	}
	return PushQAngle( vm, result );
}
template <int AXIS> static SQInteger QAngleAxis( HSQUIRRELVM vm )
{
	QAngle *value = GetQAngle( vm, 1 );
	if ( !value ) return sq_throwerror( vm, "QAngle expected" );
	sq_pushfloat( vm, (*value)[AXIS] );
	return 1;
}
template <int AXIS> static SQInteger QAngleDirection( HSQUIRRELVM vm )
{
	QAngle *value = GetQAngle( vm, 1 );
	if ( !value ) return sq_throwerror( vm, "QAngle expected" );
	Vector forward, right, up;
	AngleVectors( *value, &forward, &right, &up );
	// Original L4D2 Left() returns the right direction (documented compatibility quirk).
	return PushTerrorMath( vm, "__TerrorVector",
		new Vector( AXIS == 0 ? forward : AXIS == 1 ? right : up ), &VectorRelease );
}
static SQInteger QAngleKVString( HSQUIRRELVM vm )
{
	QAngle *value = GetQAngle( vm, 1 );
	if ( !value ) return sq_throwerror( vm, "QAngle expected" );
	sq_pushstring( vm, CFmtStr( "%f %f %f", value->x, value->y, value->z ), -1 );
	return 1;
}
static SQInteger QAngleTypeOf( HSQUIRRELVM vm )
{
	sq_pushstring( vm, "QAngle", -1 );
	return 1;
}
static SQInteger QAngleToString( HSQUIRRELVM vm )
{
	QAngle *value = GetQAngle( vm, 1 );
	if ( !value ) return sq_throwerror( vm, "QAngle expected" );
	sq_pushstring( vm, CFmtStr( "(qangle : (%f, %f, %f))", value->x, value->y, value->z ), -1 );
	return 1;
}
static SQInteger QuaternionRelease( SQUserPointer value, SQInteger )
{
	delete static_cast<Quaternion *>( value );
	return 0;
}
static Quaternion *GetQuaternion( HSQUIRRELVM vm, SQInteger index )
{
	SQUserPointer value = NULL;
	return SQ_SUCCEEDED( sq_getinstanceup( vm, index, &value, TYPETAG_QUATERNION ) )
		? static_cast<Quaternion *>( value ) : NULL;
}
static SQInteger PushQuaternion( HSQUIRRELVM vm, const Quaternion &value )
{
	return PushTerrorMath( vm, "__TerrorQuaternion", new Quaternion( value ), &QuaternionRelease );
}
static SQInteger QuaternionConstruct( HSQUIRRELVM vm )
{
	const SQInteger count = sq_gettop( vm ) - 1;
	Quaternion value( 0, 0, 0, count == 0 ? 1.0f : 0.0f );
	for ( SQInteger i = 0; i < count && i < 4; ++i ) value[i] = TerrorMathNumber( vm, i + 2 );
	sq_setinstanceup( vm, 1, new Quaternion( value ) );
	sq_setreleasehook( vm, 1, &QuaternionRelease );
	return 0;
}
static SQInteger QuaternionCloned( HSQUIRRELVM vm )
{
	Quaternion *original = GetQuaternion( vm, 2 );
	if ( !original ) return sq_throwerror( vm, "Quaternion expected" );
	sq_setinstanceup( vm, 1, new Quaternion( *original ) );
	sq_setreleasehook( vm, 1, &QuaternionRelease );
	return 0;
}
template <bool SET> static SQInteger QuaternionComponent( HSQUIRRELVM vm )
{
	Quaternion *value = GetQuaternion( vm, 1 );
	const SQChar *key = NULL;
	if ( !value || SQ_FAILED( sq_getstring( vm, 2, &key ) ) || !key || !key[0] || key[1] )
		return sq_throwerror( vm, "Unknown Quaternion component" );
	const char *component = strchr( "xyzw", key[0] );
	if ( !component ) return sq_throwerror( vm, "Unknown Quaternion component" );
	// Quaternion stores w after the three imaginary components.
	int index = key[0] == 'w' ? 3 : key[0] - 'x';
	if ( SET )
	{
		SQFloat number;
		if ( SQ_FAILED( sq_getfloat( vm, 3, &number ) ) )
			return sq_throwerror( vm, "Quaternion component must be a number" );
		(*value)[index] = static_cast<float>( number );
		return 0;
	}
	sq_pushfloat( vm, (*value)[index] );
	return 1;
}
static SQInteger QuaternionIterate( HSQUIRRELVM vm )
{
	static const char *keys[] = { "x", "y", "z", "w" };
	int index = 0;
	if ( sq_gettype( vm, 2 ) != OT_NULL )
	{
		const SQChar *key = NULL;
		if ( SQ_FAILED( sq_getstring( vm, 2, &key ) ) || !key || !key[0] || key[1] ||
		     !strchr( "xyzw", key[0] ) )
			return sq_throwerror( vm, "Unknown Quaternion component" );
		index = key[0] == 'w' ? 4 : key[0] - 'x' + 1;
	}
	if ( index < 4 ) sq_pushstring( vm, keys[index], -1 );
	else sq_pushnull( vm );
	return 1;
}
template <int OP> static SQInteger QuaternionArithmetic( HSQUIRRELVM vm )
{
	Quaternion *left = GetQuaternion( vm, 1 );
	if ( !left ) return sq_throwerror( vm, "Quaternion expected" );
	Quaternion result( 0, 0, 0, 0 );
	if ( OP == 2 )
	{
		const float scale = TerrorMathNumber( vm, 2 );
		for ( int i = 0; i < 4; ++i ) result[i] = (*left)[i] * scale;
	}
	else
	{
		Quaternion *right = GetQuaternion( vm, 2 );
		if ( !right ) return sq_throwerror( vm, "Quaternion expected" );
		for ( int i = 0; i < 4; ++i )
			result[i] = OP == 0 ? (*left)[i] + (*right)[i] : (*left)[i] - (*right)[i];
	}
	return PushQuaternion( vm, result );
}
static SQInteger QuaternionDot( HSQUIRRELVM vm )
{
	Quaternion *left = GetQuaternion( vm, 1 ), *right = GetQuaternion( vm, 2 );
	if ( !left || !right ) return sq_throwerror( vm, "Quaternion expected" );
	sq_pushfloat( vm, QuaternionDotProduct( *left, *right ) );
	return 1;
}
static SQInteger QuaternionNorm( HSQUIRRELVM vm )
{
	Quaternion *value = GetQuaternion( vm, 1 );
	if ( !value ) return sq_throwerror( vm, "Quaternion expected" );
	// Retail callback 0x10004310 normalizes in place and pushes the old length.
	sq_pushfloat( vm, QuaternionNormalize( *value ) );
	return 1;
}
static SQInteger QuaternionInverse( HSQUIRRELVM vm )
{
	Quaternion *value = GetQuaternion( vm, 1 );
	if ( !value ) return sq_throwerror( vm, "Quaternion expected" );
	Quaternion result( 0, 0, 0, 1 );
	// Retail math leaves the zero conjugate unchanged; avoid a Debug-only assertion.
	if ( QuaternionDotProduct( *value, *value ) == 0.0f ) QuaternionConjugate( *value, result );
	else QuaternionInvert( *value, result );
	return PushQuaternion( vm, result );
}
static SQInteger QAngleToQuaternion( HSQUIRRELVM vm )
{
	QAngle *value = GetQAngle( vm, 1 );
	if ( !value ) return sq_throwerror( vm, "QAngle expected" );
	Quaternion result( 0, 0, 0, 1 );
	AngleQuaternion( *value, result );
	return PushQuaternion( vm, result );
}
static SQInteger QuaternionToQAngle( HSQUIRRELVM vm )
{
	Quaternion *value = GetQuaternion( vm, 1 );
	if ( !value ) return sq_throwerror( vm, "Quaternion expected" );
	QAngle result( 0, 0, 0 );
	QuaternionAngles( *value, result );
	return PushQAngle( vm, result );
}
static SQInteger QuaternionSetAngles( HSQUIRRELVM vm )
{
	Quaternion *value = GetQuaternion( vm, 1 );
	if ( !value ) return sq_throwerror( vm, "Quaternion expected" );
	AngleQuaternion( QAngle( TerrorMathNumber( vm, 2 ), TerrorMathNumber( vm, 3 ),
		TerrorMathNumber( vm, 4 ) ), *value );
	return 0;
}
static SQInteger QuaternionKVString( HSQUIRRELVM vm )
{
	Quaternion *value = GetQuaternion( vm, 1 );
	if ( !value ) return sq_throwerror( vm, "Quaternion expected" );
	sq_pushstring( vm, CFmtStr( "%f %f %f %f", value->x, value->y, value->z, value->w ), -1 );
	return 1;
}
static SQInteger QuaternionTypeOf( HSQUIRRELVM vm )
{
	sq_pushstring( vm, "Quaternion", -1 );
	return 1;
}
static SQInteger QuaternionToString( HSQUIRRELVM vm )
{
	Quaternion *value = GetQuaternion( vm, 1 );
	if ( !value ) return sq_throwerror( vm, "Quaternion expected" );
	sq_pushstring( vm, CFmtStr( "(quaternion : (%f, %f, %f, %f))", value->x, value->y, value->z, value->w ), -1 );
	return 1;
}
static bool RegisterTerrorQuaternion( HSQUIRRELVM vm )
{
	static const SQRegFunction functions[] = {
		{ "constructor", QuaternionConstruct, 0, NULL },
		{ "_cloned", QuaternionCloned, 2, ".x" },
		{ "_get", QuaternionComponent<false>, 2, ".." },
		{ "_set", QuaternionComponent<true>, 3, "..n" },
		{ "_typeof", QuaternionTypeOf, 0, NULL },
		{ "_tostring", QuaternionToString, 0, NULL },
		{ "_nexti", QuaternionIterate, 0, NULL },
		{ "_add", QuaternionArithmetic<0>, 2, NULL },
		{ "_sub", QuaternionArithmetic<1>, 2, NULL },
		{ "_mul", QuaternionArithmetic<2>, 2, NULL },
		{ "Dot", QuaternionDot, 2, NULL },
		{ "Norm", QuaternionNorm, 0, NULL },
		{ "Invert", QuaternionInverse, 0, NULL },
		{ "ToQAngle", QuaternionToQAngle, 0, NULL },
		{ "ToKVString", QuaternionKVString, 0, NULL },
		{ "SetPitchYawRoll", QuaternionSetAngles, 4, ".nnn" },
	};
	const SQInteger top = sq_gettop( vm );
	sq_pushroottable( vm );
	sq_pushstring( vm, "Quaternion", -1 );
	if ( SQ_FAILED( sq_newclass( vm, SQFalse ) ) ) { sq_settop( vm, top ); return false; }
	sq_settypetag( vm, -1, TYPETAG_QUATERNION );
	for ( int i = 0; i < ARRAYSIZE( functions ); ++i )
	{
		sq_pushstring( vm, functions[i].name, -1 );
		sq_newclosure( vm, functions[i].f, 0 );
		if ( functions[i].nparamscheck )
			sq_setparamscheck( vm, functions[i].nparamscheck, functions[i].typemask );
		sq_setnativeclosurename( vm, -1, functions[i].name );
		sq_createslot( vm, -3 );
	}
	sq_createslot( vm, -3 );
	sq_settop( vm, top );
	return true;
}

static bool RegisterTerrorQAngle( HSQUIRRELVM vm )
{
	static const SQRegFunction functions[] = {
		{ "constructor", QAngleConstruct, 0, NULL },
		{ "_cloned", QAngleCloned, 2, ".x" },
		{ "_get", QAngleComponent<false>, 2, ".." },
		{ "_set", QAngleComponent<true>, 3, "..n" },
		{ "_typeof", QAngleTypeOf, 0, NULL },
		{ "_tostring", QAngleToString, 0, NULL },
		{ "_nexti", VectorIterate, 0, NULL },
		{ "_add", QAngleArithmetic<0>, 2, NULL },
		{ "_sub", QAngleArithmetic<1>, 2, NULL },
		{ "_mul", QAngleArithmetic<2>, 2, NULL },
		{ "Pitch", QAngleAxis<0>, 0, NULL },
		{ "Yaw", QAngleAxis<1>, 0, NULL },
		{ "Roll", QAngleAxis<2>, 0, NULL },
		{ "Forward", QAngleDirection<0>, 0, NULL },
		{ "Left", QAngleDirection<1>, 0, NULL },
		{ "Up", QAngleDirection<2>, 0, NULL },
		{ "ToKVString", QAngleKVString, 0, NULL },
		{ "ToQuat", QAngleToQuaternion, 0, NULL },
	};
	const SQInteger top = sq_gettop( vm );
	sq_pushroottable( vm );
	sq_pushstring( vm, "QAngle", -1 );
	if ( SQ_FAILED( sq_newclass( vm, SQFalse ) ) ) { sq_settop( vm, top ); return false; }
	sq_settypetag( vm, -1, TYPETAG_QANGLE );
	for ( int i = 0; i < ARRAYSIZE( functions ); ++i )
	{
		sq_pushstring( vm, functions[i].name, -1 );
		sq_newclosure( vm, functions[i].f, 0 );
		if ( functions[i].nparamscheck )
			sq_setparamscheck( vm, functions[i].nparamscheck, functions[i].typemask );
		sq_setnativeclosurename( vm, -1, functions[i].name );
		sq_createslot( vm, -3 );
	}
	sq_createslot( vm, -3 );
	sq_settop( vm, top );
	return true;
}
#endif

//-----------------------------------------------------------------------------
// Bridge code, some cribbed from SqPlus
//-----------------------------------------------------------------------------

const HSQOBJECT INVALID_HSQOBJECT = { (SQObjectType)-1, (SQTable *)-1 };

inline bool operator==( const HSQOBJECT &lhs, const HSQOBJECT &rhs ) { COMPILE_TIME_ASSERT( sizeof(lhs._unVal) == sizeof(lhs._unVal.pTable) ); return ( lhs._type == rhs._type && lhs._unVal.pTable == rhs._unVal.pTable ); }
inline bool operator!=( const HSQOBJECT &lhs, const HSQOBJECT &rhs ) { return !operator==( lhs, rhs ); }

class CSquirrelVM : public IScriptVM
{
public:
	CSquirrelVM( HSQUIRRELVM hVM = NULL )
	  :	m_hVM( hVM ), m_hDbg( NULL ), m_PtrMap( DefLessFunc(void *) ), m_iUniqueIdSerialNumber( 0 )
#ifndef VSQUIRREL_TEST
	    , developer( "developer" )
#else
	    , developer( "developer", "1" )
#endif
	{
		m_hOnCreateScopeFunc = _null_;
		m_hOnReleaseScopeFunc = _null_;
		m_hClassVector = _null_;
#ifdef TERROR
		m_hClassQAngle = _null_;
		m_hClassQuaternion = _null_;
#endif
		m_ErrorString = _null_;
	}

	//-------------------------------------------------------------
	//
	//-------------------------------------------------------------
	virtual bool Init()
	{
		m_hVM = sq_open(1024);

#ifdef VSCRIPT_SQUIRREL32
		sq_setsharedforeignptr( m_hVM, this );
		m_hVM->_sharedstate->_shouldinterrupt = &ScriptTimedOut;
#else
		m_hVM->_sharedstate->m_pOwnerData = this;
		m_hVM->SetQuerySuspendFn( &QueryContinue );
#endif
		// Need to make this conditional on convar or commandline [2/11/2008 tom]
		//m_hDbg = sq_rdbg_init( m_hVM, 1234, SQTrue);
		sq_setprintfunc(m_hVM, &PrintFunc);
		sq_pushroottable(m_hVM);
		sqstd_register_mathlib(m_hVM);
		sqstd_register_stringlib(m_hVM);
		sqstd_seterrorhandlers(m_hVM);
		sq_pop(m_hVM,1);
		if ( IsDebug() || developer.GetInt() > 0 )
		{
			sq_enabledebuginfo( m_hVM, SQTrue );
		}
		sq_pushroottable( m_hVM);

		sq_pushstring( m_hVM, "developer", -1 );
		sq_newclosure( m_hVM, &GetDeveloper, 0 );
		sq_setnativeclosurename(m_hVM, -1, "developer" );
		sq_createslot( m_hVM, -3 );

#ifdef VSCRIPT_SQUIRREL32
		sq_pushstring( m_hVM, "IsWeakref", -1 );
		sq_newclosure( m_hVM, &IsWeakref, 0 );
		sq_setparamscheck( m_hVM, 3, NULL );
		sq_setnativeclosurename( m_hVM, -1, "IsWeakref" );
		sq_createslot( m_hVM, -3 );
#endif

		sq_pushstring( m_hVM, "GetFunctionSignature", -1 );
		sq_newclosure( m_hVM, &GetFunctionSignature, 0 );
		sq_setnativeclosurename(m_hVM, -1, "GetFunctionSignature" );
		sq_createslot( m_hVM, -3 );

		sq_pushstring( m_hVM, "VSquirrel_SetDelegate", -1 );
		sq_newclosure( m_hVM, &SetScopeDelegate, 0 );
		sq_setparamscheck( m_hVM, 3, ".t." );
		sq_setnativeclosurename( m_hVM, -1, "VSquirrel_SetDelegate" );
		sq_createslot( m_hVM, -3 );

		sq_pushstring( m_hVM, "VSquirrel_GetDelegate", -1 );
		sq_newclosure( m_hVM, &GetScopeDelegate, 0 );
		sq_setparamscheck( m_hVM, 2, ".t" );
		sq_setnativeclosurename( m_hVM, -1, "VSquirrel_GetDelegate" );
		sq_createslot( m_hVM, -3 );

		sq_pop( m_hVM, 1 );

		m_TypeMap.Init( 256 );

		RegisterVector( m_hVM );
#ifdef TERROR
		RegisterVector2D( m_hVM );
		RegisterVector4D( m_hVM );
		MathLib_Init();
		if ( !RegisterTerrorQAngle( m_hVM ) || !RegisterTerrorQuaternion( m_hVM ) ) return false;
#endif

		sq_pushroottable(m_hVM );
		sq_pushstring( m_hVM, "Vector", -1 );
		sq_get(m_hVM,-2); //get the function from the root table
		sq_getstackobj(m_hVM,-1,&m_hClassVector);
		sq_addref(m_hVM,&m_hClassVector);
		sq_pop(m_hVM, 2);
#ifdef TERROR
		sq_pushroottable( m_hVM );
		sq_pushstring( m_hVM, "QAngle", -1 );
		sq_get( m_hVM, -2 );
		sq_getstackobj( m_hVM, -1, &m_hClassQAngle );
		sq_addref( m_hVM, &m_hClassQAngle );
		sq_pop( m_hVM, 2 );
		sq_pushroottable( m_hVM );
		sq_pushstring( m_hVM, "Quaternion", -1 );
		sq_get( m_hVM, -2 );
		sq_getstackobj( m_hVM, -1, &m_hClassQuaternion );
		sq_addref( m_hVM, &m_hClassQuaternion );
		sq_pop( m_hVM, 2 );
#endif

		// Initialization scripts & hookup
		Run( (const char *)g_Script_init, "init.nut" );

		m_hOnCreateScopeFunc = LookupObject( "VSquirrel_OnCreateScope" );
		m_hOnReleaseScopeFunc = LookupObject( "VSquirrel_OnReleaseScope" );

		return true;
	}

	//-------------------------------------------------------------
	//
	//-------------------------------------------------------------
	bool Frame( float simTime )
	{
		//
		// <sergiy> removed garbage collection that was called at least 2 times a frame (60 fps server tick / 30fps game = 2 calls a frame)
		//          and took 1 ms on PS3 PPU. It's not necessary because our scripts are supposed to never create circular references
		//          and everything else is handled with ref counting. For the case of bugs creating circular references, the plan is to add
		//          diagnostics that detects such loops and warns the developer.
		//
		if ( m_hDbg )
		{
			sq_rdbg_update( m_hDbg );
			if ( !m_hDbg->IsConnected() )
				DisconnectDebugger();
		}
		return false;
	}

	//-------------------------------------------------------------
	//
	//-------------------------------------------------------------
	virtual void Shutdown()
	{
		if ( m_hVM ) 
		{
			sq_collectgarbage( m_hVM );
			sq_pushnull(m_hVM);
			sq_setroottable(m_hVM);
			DisconnectDebugger();
			sq_close( m_hVM );
			m_hVM = NULL;
		}
		m_TypeMap.Purge();
	}

	//-------------------------------------------------------------
	//
	//-------------------------------------------------------------
	ScriptLanguage_t GetLanguage()
	{
		return SL_SQUIRREL;
	}

	//-------------------------------------------------------------
	//
	//-------------------------------------------------------------
	virtual const char *GetLanguageName()
	{
		return "Squirrel";
	}

	virtual void AddSearchPath( const char *pszSearchPath )
	{

	}

	//-------------------------------------------------------------
	//
	//-------------------------------------------------------------
	HSQUIRRELVM GetVM()
	{
		return m_hVM;
	}

	//-------------------------------------------------------------
	//
	//-------------------------------------------------------------
	bool ConnectDebugger()
	{
		if ( developer.GetInt() > 0 )
		{
			if ( !m_hDbg )
			{
				m_hDbg = sq_rdbg_init( m_hVM, 1234, SQTrue);
			}

			if ( !m_hDbg )
			{
				return false;
			}
			//!! SUSPENDS THE APP UNTIL THE DEBUGGER CLIENT CONNECTS
			return SQ_SUCCEEDED(sq_rdbg_waitforconnections(m_hDbg));
		}
		return false;
	}

	//-------------------------------------------------------------
	//
	//-------------------------------------------------------------
	void DisconnectDebugger()
	{
		if ( m_hDbg )
		{
			sq_rdbg_shutdown( m_hDbg );
			m_hDbg = NULL;
		}
	}

	//-------------------------------------------------------------
	//
	//-------------------------------------------------------------
	ScriptStatus_t Run( const char *pszScript, bool bWait = true )
	{
		Assert( bWait );
		if(SQ_SUCCEEDED(sq_compilebuffer(m_hVM,pszScript,(int)V_strlen(pszScript)*sizeof(SQChar),"unnamed",1))) 
		{
			HSQOBJECT hScript;
			sq_getstackobj(m_hVM,-1, &hScript);
			sq_addref(m_hVM, &hScript );
			sq_pop(m_hVM,1);

			ScriptStatus_t result = CSquirrelVM::ExecuteFunction( (HSCRIPT)(&hScript), NULL, 0, NULL, NULL, bWait );

			sq_release( m_hVM, &hScript );

			return result;
		}
		return SCRIPT_ERROR;

	}

	//-------------------------------------------------------------
	//
	//-------------------------------------------------------------
	HSCRIPT CompileScript( const char *pszScript, const char *pszId = NULL )
	{
		if ( !pszScript || !*pszScript )
		{
			return NULL;
		}

		if(SQ_SUCCEEDED(sq_compilebuffer(m_hVM,pszScript,(int)V_strlen(pszScript)*sizeof(SQChar),(pszId) ? pszId : "unnamed",1))) 
		{
			HSQOBJECT *pRet = new HSQOBJECT;
			sq_getstackobj(m_hVM,-1,pRet);
			sq_addref(m_hVM, pRet);
			sq_pop(m_hVM,1);
			return (HSCRIPT)pRet;
		}
		return NULL;
	}

	//-------------------------------------------------------------
	//
	//-------------------------------------------------------------
	void ReleaseScript( HSCRIPT hScript )
	{
		ReleaseScriptObject( hScript );
	}

	//-------------------------------------------------------------
	//
	//-------------------------------------------------------------
	ScriptStatus_t Run( HSCRIPT hScript, HSCRIPT hScope = NULL, bool bWait = true )
	{
		return CSquirrelVM::ExecuteFunction( hScript, NULL, 0, NULL, hScope, bWait );
	}

	//-------------------------------------------------------------
	//
	//-------------------------------------------------------------
	ScriptStatus_t Run( HSCRIPT hScript, bool bWait )
	{
		Assert( bWait );
		return CSquirrelVM::Run( hScript, (HSCRIPT)NULL, bWait );
	}

	//-------------------------------------------------------------
	//
	//-------------------------------------------------------------
	HSCRIPT CreateScope( const char *pszScope, HSCRIPT hParent = NULL )
	{
		if ( !hParent )
		{
			hParent = (HSCRIPT)&m_hVM->_roottable;
		}

		HSQOBJECT result;
		sq_pushobject( m_hVM, m_hOnCreateScopeFunc );
		sq_pushroottable( m_hVM );
		sq_pushstring( m_hVM, pszScope, -1 );
		sq_pushobject( m_hVM, *((HSQOBJECT *)hParent) );
		if ( sq_call( m_hVM, 3, true, SQ_CALL_RAISE_ERROR ) == SQ_OK )
		{
			sq_getstackobj(m_hVM,-1,&result);
			sq_pop(m_hVM,2);
		}
		else
		{
			result = _null_;
			sq_pop(m_hVM,1);
		}

		if ( sq_isnull( result ) )
		{
			return NULL;
		}

		sq_addref(m_hVM, &result);
		HSQOBJECT *pRet = new HSQOBJECT;
		*pRet = result;
		return (HSCRIPT)pRet;
	}

	//-------------------------------------------------------------
	//
	//-------------------------------------------------------------
	HSCRIPT ReferenceScope( HSCRIPT hScript )
	{
		if ( hScript == INVALID_HSCRIPT || hScript == NULL )
		{
			return NULL;
		}
		HSQOBJECT &o = *((HSQOBJECT *)hScript);
		sq_addref( m_hVM, &o );
		HSQOBJECT *pRet = new HSQOBJECT;
		*pRet = o;
		return (HSCRIPT)pRet;
	}

	void ReleaseScope( HSCRIPT hScript )
	{
#ifdef TERROR
		if ( !IsValid(hScript) ) return;
		if ( !IsTable(hScript) || sq_isnull( LookupObject( "__vrefs", hScript, false, true ) ) )
		{
			ReleaseScriptObject(hScript);
			return;
		}
#endif
		HSQOBJECT &o = *((HSQOBJECT *)hScript);
		sq_pushobject( m_hVM, m_hOnReleaseScopeFunc );
		sq_pushroottable( m_hVM );
		sq_pushobject(m_hVM, o );
		sq_call( m_hVM, 2, false, SQ_CALL_RAISE_ERROR );
		sq_pop(m_hVM,1);

		ReleaseScriptObject( hScript );
	}

	//-------------------------------------------------------------
	//
	//-------------------------------------------------------------
	HSQOBJECT LookupObject( const char *pszObject, HSCRIPT hScope = NULL, bool bAddRef = true, bool bNoDelegation = false )
	{
		HSQOBJECT result = { OT_NULL, NULL };
		if ( !hScope )
		{
			sq_pushroottable( m_hVM );
		}
		else
		{
			#ifdef TERROR
			if ( hScope == INVALID_HSCRIPT || *((HSQOBJECT *)hScope) == INVALID_HSQOBJECT || !(sq_istable(*((HSQOBJECT *)hScope)) || sq_isinstance(*((HSQOBJECT *)hScope))) )
#else
			if ( hScope == INVALID_HSCRIPT || *((HSQOBJECT *)hScope) == INVALID_HSQOBJECT || !sq_istable( *((HSQOBJECT *)hScope) ) )
#endif
			{
				return _null_;
			}
			sq_pushobject( m_hVM, *((HSQOBJECT *)hScope) );
		}
		sq_pushstring( m_hVM, pszObject, -1 );
		if ( ( bNoDelegation ? sq_rawget( m_hVM, -2 ) : sq_get( m_hVM, -2 ) ) == SQ_OK )
		{
			sq_getstackobj(m_hVM,-1,&result);
			if ( bAddRef )
				sq_addref(m_hVM, &result);
			sq_pop(m_hVM,1);
		}
		sq_pop(m_hVM,1);
		return result;
	}

	//-------------------------------------------------------------
	//
	//-------------------------------------------------------------
	#ifdef TERROR
	HSCRIPT LookupFunction( const char *pszFunction, HSCRIPT hScope = NULL, bool bNoDelegation = false )
#else
	HSCRIPT LookupFunction( const char *pszFunction, HSCRIPT hScope = NULL )
#endif
	{
#ifdef TERROR
		HSQOBJECT result = LookupObject( pszFunction, hScope, true, bNoDelegation );
#else
		HSQOBJECT result = LookupObject( pszFunction, hScope );
#endif
		if ( !sq_isnull( result ) )
		{
			if ( sq_isclosure(result) )
			{
				HSQOBJECT *pResult = new HSQOBJECT;
				*pResult = result;
				return (HSCRIPT)pResult;
			}
			sq_release( m_hVM, &result );
		}
		return NULL;
	}

	//-------------------------------------------------------------
	//
	//-------------------------------------------------------------
	void ReleaseFunction( HSCRIPT hScript )
	{
		ReleaseScriptObject( hScript );
	}

	//-------------------------------------------------------------
	//
	//-------------------------------------------------------------
	ScriptStatus_t ExecuteFunction( HSCRIPT hFunction, ScriptVariant_t *pArgs, int nArgs, ScriptVariant_t *pReturn, HSCRIPT hScope = NULL, bool bWait = true )
	{
		if ( hScope == INVALID_HSCRIPT )
		{
			DevWarning( "Invalid scope handed to script VM\n" );
			return SCRIPT_ERROR;
		}
		if ( m_hDbg )
		{
			extern bool g_bSqDbgTerminateScript;
			if ( g_bSqDbgTerminateScript )
			{
				DisconnectDebugger();
				g_bSqDbgTerminateScript = false;
			}
		}

		Assert( bWait );
		if ( hFunction )
		{
			SQInteger initialTop = m_hVM->_top;
			HSQOBJECT &o = *((HSQOBJECT *)hFunction);
			Assert( bWait );

			sq_pushobject( m_hVM, o);
			if ( hScope ) 
			{
				#ifdef TERROR
				if ( hScope == INVALID_HSCRIPT || *((HSQOBJECT *)hScope) == INVALID_HSQOBJECT || !(sq_istable(*((HSQOBJECT *)hScope)) || sq_isinstance(*((HSQOBJECT *)hScope))) )
#else
				if ( hScope == INVALID_HSCRIPT || *((HSQOBJECT *)hScope) == INVALID_HSQOBJECT || !sq_istable( *((HSQOBJECT *)hScope) ) )
#endif
				{
					sq_pop(m_hVM,1);
					return SCRIPT_ERROR;
				}
				sq_pushobject( m_hVM, *((HSQOBJECT *)hScope) );
			}
			else
			{
				sq_pushroottable( m_hVM );
			}

			for ( int i = 0; i < nArgs; i++ )
			{
				PushVariant( pArgs[i], true );
			}

			const float previousStart = m_TimeStartExecute;
			const double previousPrecacheTime = m_PrecacheTimeAtStart;
			m_TimeStartExecute = Plat_FloatTime();
			m_PrecacheTimeAtStart = m_TotalPrecacheTime;
			if (SQ_SUCCEEDED(sq_call(m_hVM,1+nArgs, ( pReturn != NULL ),SQ_CALL_RAISE_ERROR))) 
			{
				m_TimeStartExecute = previousStart;
				m_PrecacheTimeAtStart = previousPrecacheTime;
				if ( pReturn )
				{
					HSQOBJECT ret;
					sq_getstackobj(m_hVM,-1,&ret);
					if ( !ConvertToVariant( ret, pReturn ) )
					{
						DevMsg( "Script function returned unsupported type\n" );
					}

#ifdef TERROR
					// The stack owns the returned object until it is popped.
					// An opaque ScriptVariant handle needs its own VM reference.
					if ( pReturn->m_type == FIELD_HSCRIPT )
						sq_addref( m_hVM, &ret );
#endif
					sq_pop(m_hVM,2);
				}
				else
				{
					sq_pop(m_hVM,1);
				}
				if ( m_hVM->_top != initialTop )
				{
					Warning( "Callstack mismatch in VScript/Squirrel!\n" );
					Assert( m_hVM->_top == initialTop );
				}
				if ( !sq_isnull( m_ErrorString ) )
				{
					if ( sq_isstring( m_ErrorString ) )
					{
						sq_throwerror( m_hVM, m_ErrorString._unVal.pString->_val );
					}
					else
					{
						sq_throwerror( m_hVM, "Internal error" );
					}
					m_ErrorString = _null_;
					return SCRIPT_ERROR;
				}
				return SCRIPT_DONE;
			}
			m_TimeStartExecute = previousStart;
			m_PrecacheTimeAtStart = previousPrecacheTime;
			sq_pop(m_hVM,1);
		}

		if ( pReturn )
		{
			pReturn->m_type = FIELD_VOID;
		}
		return SCRIPT_ERROR;
	}

	//-------------------------------------------------------------
	//
	//-------------------------------------------------------------
	void RegisterFunction( ScriptFunctionBinding_t *pScriptFunction )
	{
		sq_pushroottable( m_hVM );
		RegisterFunctionGuts( pScriptFunction );
		sq_pop( m_hVM, 1 );
	}

	//-------------------------------------------------------------
	//
	//-------------------------------------------------------------
	virtual bool RegisterClass( ScriptClassDesc_t *pClassDesc )
	{
		COMPILE_TIME_ASSERT( sizeof(pClassDesc) == sizeof(intptr_t) );
		if ( m_TypeMap.Find( (intptr_t)pClassDesc ) != m_TypeMap.InvalidHandle() )
		{
			return true;
		}

		sq_pushroottable( m_hVM );
		sq_pushstring( m_hVM, pClassDesc->m_pszScriptName, -1 );
		if ( sq_get( m_hVM, -2 ) == SQ_OK )
		{
			sq_pop( m_hVM, 2 );
			return false;
		}
		sq_pop( m_hVM, 1 );

		if ( pClassDesc->m_pBaseDesc )
		{
			CSquirrelVM::RegisterClass( pClassDesc->m_pBaseDesc );
		}

		int top = sq_gettop(m_hVM);

		HSQOBJECT newClass;
		newClass = CreateClass( pClassDesc );
		if ( newClass != INVALID_HSQOBJECT )
		{
			sq_pushobject( m_hVM, newClass );
			if ( pClassDesc->m_pfnConstruct )
			{
				sq_pushstring( m_hVM, "constructor", -1 );
				void **pUserData = (void **)sq_newuserdata(m_hVM, sizeof(void *));
				*pUserData = pClassDesc;
				sq_newclosure( m_hVM, &CallConstructor, 1 );
				sq_createslot( m_hVM, -3 );
			}

 			sq_pushstring( m_hVM, "_tostring", -1 );
 			sq_newclosure( m_hVM, &InstanceToString, 0 );
 			sq_createslot( m_hVM, -3 );

			sq_pushstring( m_hVM, "IsValid", -1 );
			sq_newclosure( m_hVM, &InstanceIsValid, 0 );
			sq_createslot( m_hVM, -3 );

			for ( int i = 0; i < pClassDesc->m_FunctionBindings.Count(); i++ )
			{
				RegisterFunctionGuts( &pClassDesc->m_FunctionBindings[i], pClassDesc );
			}
			sq_pop( m_hVM, 1 );
			// more setup required for inheritance?
		}
		sq_settop(m_hVM, top);
		m_TypeMap.Insert( (intptr_t)pClassDesc, newClass._unVal.pClass );
		return true;
	}

	//-------------------------------------------------------------
	//
	//-------------------------------------------------------------
	bool CreateNativeInstance( ScriptClassDesc_t *pDesc, SQUserPointer ud,SQRELEASEHOOK hook )
	{
		sq_pushobject( m_hVM, SQObjectPtr(m_TypeMap[m_TypeMap.Find((intptr_t)pDesc)]) );
		if(SQ_FAILED(sq_createinstance(m_hVM,-1))) 
		{
			sq_pop( m_hVM, 1 );
			return false;
		}
		sq_remove(m_hVM,-2); //removes the class
		if(SQ_FAILED(sq_setinstanceup(m_hVM,-1,ud))) 
		{
			return false;
		}
		sq_setreleasehook(m_hVM,-1,hook);
		return TRUE;
	}

	//-------------------------------------------------------------
	//
	//-------------------------------------------------------------
	HSCRIPT RegisterInstance( ScriptClassDesc_t *pDesc, void *pInstance )
	{
		if ( !CSquirrelVM::RegisterClass( pDesc ) )
		{
			return NULL;
		}

		InstanceContext_t *pInstanceContext = new InstanceContext_t;
		pInstanceContext->pInstance = pInstance;
		pInstanceContext->pClassDesc = pDesc;
		pInstanceContext->name = _null_;

		if ( !CreateNativeInstance( pDesc, pInstanceContext, &ExternalInstanceReleaseHook ) )
		{
			delete pInstanceContext;
			return NULL;
		}

		HSQOBJECT hObject;
		sq_getstackobj(m_hVM,-1,&hObject);
		sq_addref( m_hVM, &hObject );
		sq_pop( m_hVM, 1 );

		HSQOBJECT *pResult = new HSQOBJECT;
		*pResult = hObject;
		return (HSCRIPT)pResult;
	}

	//-------------------------------------------------------------
	//
	//-------------------------------------------------------------
	void SetInstanceUniqeId( HSCRIPT hInstance, const char *pszId )
	{
		if ( !hInstance )
		{
			ExecuteOnce( DevMsg( "NULL instance passed to vscript!\n" ) );
			return;
		}
		HSQOBJECT *pInstance = (HSQOBJECT *)hInstance;
		Assert( pInstance->_type == OT_INSTANCE );
		if ( pInstance->_type == OT_INSTANCE
#ifdef TERROR
		     && !GetTerrorMathTag( pInstance->_unVal.pInstance->_class )
#endif
		   )
			((InstanceContext_t *)(pInstance->_unVal.pInstance->_userpointer))->name = SQString::Create( _ss(m_hVM), pszId );
	}

	//-------------------------------------------------------------
	//
	//-------------------------------------------------------------
	void RemoveInstance( HSCRIPT hInstance )
	{
		if ( !hInstance )
		{
			ExecuteOnce( DevMsg( "NULL instance passed to vscript!\n" ) );
			return;
		}
		HSQOBJECT *pInstance = (HSQOBJECT *)hInstance;
		Assert( pInstance->_type == OT_INSTANCE );
		if ( pInstance->_type == OT_INSTANCE
#ifdef TERROR
		     && !GetTerrorMathTag( pInstance->_unVal.pInstance->_class )
#endif
		   )
			((InstanceContext_t *)(pInstance->_unVal.pInstance->_userpointer))->pInstance = NULL;
		ReleaseScriptObject( hInstance );
	}

	//-------------------------------------------------------------
	//
	//-------------------------------------------------------------
	void *GetInstanceValue( HSCRIPT hInstance, ScriptClassDesc_t *pExpectedType )
	{
		if ( !hInstance )
		{
			ExecuteOnce( DevMsg( "NULL instance passed to vscript!\n" ) );
			return NULL;
		}
		HSQOBJECT *pInstance = (HSQOBJECT *)hInstance;
		if ( pInstance->_type == OT_INSTANCE && pInstance->_unVal.pInstance->_userpointer
#ifdef TERROR
		     && !GetTerrorMathTag( pInstance->_unVal.pInstance->_class )
#endif
		   )
		{
			InstanceContext_t *pContext = ((InstanceContext_t *)(pInstance->_unVal.pInstance->_userpointer));
			if ( !pExpectedType || pContext->pClassDesc == pExpectedType || IsClassDerivedFrom( pContext->pClassDesc, pExpectedType ) )
				return pContext->pInstance;
		}
		return NULL;
	}

	//-------------------------------------------------------------
	//
	//-------------------------------------------------------------
	bool IsClassDerivedFrom( const ScriptClassDesc_t *pDerivedClass, const ScriptClassDesc_t *pBaseClass )
	{
		const ScriptClassDesc_t* pType = pDerivedClass->m_pBaseDesc;
		while ( pType )
		{
			if ( pType == pBaseClass )
				return true;

			pType = pType->m_pBaseDesc;
		}
		
		return false;
	}

	//-------------------------------------------------------------
	//
	//-------------------------------------------------------------
	bool GenerateUniqueKey( const char *pszRoot, char *pBuf, int nBufSize )
	{
		Assert( V_strlen(pszRoot) + 40 + 1 <= nBufSize );
		if ( V_strlen(pszRoot) + 40 + 1 <= nBufSize )
		{
			Q_snprintf( pBuf, nBufSize, "%x%x%llx_%s", RandomInt(0, 0xfff), Plat_MSTime(), m_iUniqueIdSerialNumber++, pszRoot ); // random to limit key compare when serial number gets large
			return true;
		}
		Error( "GenerateUniqueKey: buffer too small" );
		if ( nBufSize )
		{
			*pBuf = 0;
		}
		return false;
	}

	//-------------------------------------------------------------
	//
	//-------------------------------------------------------------
	virtual bool ValueExists(  HSCRIPT hScope, const char *pszKey )
	{
		return !sq_isnull( LookupObject( pszKey, hScope, false ) );
	}


	bool SetValue( HSCRIPT hScope, const char *pszKey, const char *pszValue )
	{
		if ( !hScope )
		{
			sq_pushroottable( m_hVM );
		}
		else
		{
			if ( hScope == INVALID_HSCRIPT || *((HSQOBJECT *)hScope) == INVALID_HSQOBJECT || !sq_istable( *((HSQOBJECT *)hScope) ) )
			{
				return false;
			}
			sq_pushobject( m_hVM, *((HSQOBJECT *)hScope) );
		}

		sq_pushstring( m_hVM, pszKey, -1 );
		sq_pushstring( m_hVM, pszValue, -1 );

		sq_createslot( m_hVM, -3 );
		sq_pop( m_hVM, 1 );

		return true;
	}


	//-------------------------------------------------------------
	//
	//-------------------------------------------------------------
	bool SetValue( HSCRIPT hScope, const char *pszKey, const ScriptVariant_t &value )
	{
		if ( !hScope )
		{
			sq_pushroottable( m_hVM );
		}
		else
		{
			if ( hScope == INVALID_HSCRIPT || *((HSQOBJECT *)hScope) == INVALID_HSQOBJECT || !sq_istable( *((HSQOBJECT *)hScope) ) )
			{
				return false;
			}
			sq_pushobject( m_hVM, *((HSQOBJECT *)hScope) );
		}

		sq_pushstring( m_hVM, pszKey, -1 );
		if ( value.m_type == FIELD_HSCRIPT && value.m_hScript )
		{
			HSQOBJECT hObject = *((HSQOBJECT *)value.m_hScript);
			if ( sq_isinstance( hObject ) )
			{
				SQInstance *pInstance = hObject._unVal.pInstance;
				if ( pInstance->_class->_typetag &&
#ifdef TERROR
				     !GetTerrorMathTag( pInstance->_class )
#else
				     pInstance->_class->_typetag != TYPETAG_VECTOR
#endif
				 )
				{
					InstanceContext_t *pContext = (InstanceContext_t *)pInstance->_userpointer;
					if ( sq_isnull( pContext->name ) )
					{
						pContext->name = m_hVM->_stack[m_hVM->_top - 1];
					}
				}
			}
		}
		PushVariant( value, true );
		sq_createslot( m_hVM, -3 );
		sq_pop(m_hVM,1);

		return true;
	}


#ifdef TERROR
	bool IsTable( HSCRIPT h ) { return IsValid(h) && sq_istable( *((HSQOBJECT *)h) ); }
	bool IsArray( HSCRIPT h ) { return IsValid(h) && sq_isarray( *((HSQOBJECT *)h) ); }
	HSCRIPT GetRootTable()
	{
		HSQOBJECT *result = new HSQOBJECT;
		*result = m_hVM->_roottable;
		sq_addref( m_hVM, result );
		return (HSCRIPT)result;
	}
	HSCRIPT CopyHandle( HSCRIPT h ) { return ReferenceScope(h); }
	int GetIdentity( HSCRIPT h )
	{
		return IsValid(h) && !sq_isnull(*((HSQOBJECT *)h)) ? (int)((HSQOBJECT *)h)->_unVal.nInteger : 0;
	}
	void CollectGarbage( const char *pszResurrected = NULL, bool bWarnResurrected = false )
	{
		if ( !pszResurrected ) { sq_collectgarbage( m_hVM ); return; }
#ifdef VSCRIPT_SQUIRREL32
		const SQInteger top = sq_gettop( m_hVM );
		sq_pushroottable( m_hVM );
		sq_pushstring( m_hVM, pszResurrected, -1 );
		if ( SQ_SUCCEEDED( sq_resurrectunreachable( m_hVM ) ) && sq_gettop(m_hVM) == top + 3 && sq_gettype(m_hVM,-1) == OT_ARRAY )
		{
			sq_createslot( m_hVM, -3 );
			sq_settop( m_hVM, top );
			if ( bWarnResurrected )
			{
				HSCRIPT fn = LookupFunction( "FindCircularReferences" );
				if ( fn )
				{
					ScriptVariant_t value;
					if ( GetValue( NULL, pszResurrected, &value ) )
					{
						ExecuteFunction( fn, &value, 1, NULL, NULL, true );
						ReleaseValue( value );
					}
					ReleaseFunction( fn );
				}
				else
				{
					ScriptVariant_t value;
					if ( GetValue( NULL, pszResurrected, &value ) )
					{
						Warning( "Resurrected %d unreachable objects in %s\n", GetArrayCount(value.m_hScript), pszResurrected );
						ReleaseValue(value);
					}
				}
			}
		}
		sq_settop( m_hVM, top );
#else
		Warning( "Unreachable-object resurrection requires Squirrel 3\n" );
#endif
	}
	bool SetValue( HSCRIPT h, int key, const ScriptVariant_t &value )
	{
		if ( h && !IsTable(h) && !IsArray(h) && !(IsValid(h) && sq_isinstance(*((HSQOBJECT *)h))) ) return false;
		const SQInteger top = sq_gettop(m_hVM);
		if ( h ) sq_pushobject(m_hVM, *((HSQOBJECT *)h)); else sq_pushroottable(m_hVM);
		sq_pushinteger(m_hVM,key);
		PushVariant(value,true);
		const SQRESULT result = (IsArray(h) || (IsValid(h) && sq_isinstance(*((HSQOBJECT *)h)))) ? sq_set(m_hVM,-3) : sq_newslot(m_hVM,-3,SQFalse);
		sq_settop(m_hVM,top);
		return SQ_SUCCEEDED(result);
	}
	bool GetValue( HSCRIPT h, int key, ScriptVariant_t *value )
	{
		if ( h && !IsTable(h) && !IsArray(h) && !(IsValid(h) && sq_isinstance(*((HSQOBJECT *)h))) ) return false;
		const SQInteger top = sq_gettop(m_hVM);
		if ( h ) sq_pushobject(m_hVM, *((HSQOBJECT *)h)); else sq_pushroottable(m_hVM);
		sq_pushinteger(m_hVM,key);
		bool result = false;
		if ( SQ_SUCCEEDED(sq_get(m_hVM,-2)) )
		{
			HSQOBJECT object;
			sq_getstackobj(m_hVM,-1,&object);
			sq_addref(m_hVM,&object);
			result = ConvertToVariant(object,value) && !sq_isnull(object);
			if ( !result || value->m_type != FIELD_HSCRIPT ) sq_release(m_hVM,&object);
		}
		sq_settop(m_hVM,top);
		return result;
	}
	bool GetScalarValue( HSCRIPT h, ScriptVariant_t *value )
	{
		if ( !IsValid(h) ) { *value = ScriptVariant_t(); return false; }
		HSQOBJECT object = *((HSQOBJECT *)h);
		sq_addref(m_hVM,&object);
		const bool result = ConvertToVariant(object,value);
		if ( !result || value->m_type != FIELD_HSCRIPT ) sq_release(m_hVM,&object);
		return result;
	}
	void CreateArray( ScriptVariant_t &array )
	{
		HSQOBJECT object;
		sq_newarray(m_hVM,0);
		sq_getstackobj(m_hVM,-1,&object);
		sq_addref(m_hVM,&object);
		ConvertToVariant(object,&array);
		sq_pop(m_hVM,1);
	}
	int GetArrayCount( HSCRIPT h )
	{
		if ( !IsArray(h) ) return 0;
		sq_pushobject(m_hVM,*((HSQOBJECT *)h));
		int count = (int)sq_getsize(m_hVM,-1);
		sq_pop(m_hVM,1);
		return count;
	}
	int ArrayAddToTail( HSCRIPT h, const ScriptVariant_t &value )
	{
		if ( !IsArray(h) ) return -1;
		const SQInteger top = sq_gettop(m_hVM);
		sq_pushobject(m_hVM,*((HSQOBJECT *)h));
		PushVariant(value,true);
		const SQRESULT result = sq_arrayappend(m_hVM,-2);
		sq_settop(m_hVM,top);
		return SQ_SUCCEEDED(result) ? GetArrayCount(h) : -1;
	}
#endif

	void CreateTable( ScriptVariant_t &Table )
	{
		HSQOBJECT hObject;

		sq_newtable( m_hVM );
		sq_getstackobj(m_hVM, -1, &hObject );
		sq_addref( m_hVM, &hObject );

		ConvertToVariant( hObject, &Table );
		sq_pop( m_hVM, 1 ); 
	}


	//------------------------------------------------------------------------------
	// Purpose: returns the number of elements in the table
	// Input  : hScope - the table
	// Output : returns the number of elements in the table
	//------------------------------------------------------------------------------
	int	GetNumTableEntries( HSCRIPT hScope )
	{
		if ( !hScope )
		{
			sq_pushroottable( m_hVM );
		}
		else
		{
			if ( hScope == INVALID_HSCRIPT || *((HSQOBJECT *)hScope) == INVALID_HSQOBJECT || !sq_istable( *((HSQOBJECT *)hScope) ) )
			{
				return 0;
			}
			sq_pushobject( m_hVM, *((HSQOBJECT *)hScope) );
		}

		int nCount = sq_getsize( m_hVM, -1 );

		sq_pop( m_hVM , 1 );

		return nCount;
	}


	//------------------------------------------------------------------------------
	// Purpose: Gets a key / value pair from the table
	// Input  : hScope - the table
	//			nInterator - the current location inside of the table.  NOTE this is nota linear representation
	// Output : returns the next iterator spot, otherwise -1 if error or end of table
	//			pKey - the key entry
	//			pValue - the value entry
	//------------------------------------------------------------------------------
	virtual int GetKeyValue( HSCRIPT hScope, int nIterator, ScriptVariant_t *pKey, ScriptVariant_t *pValue )
	{
		HSQOBJECT KeyResult = { OT_NULL, NULL };
		HSQOBJECT ValueResult = { OT_NULL, NULL };

		if ( !hScope )
		{
			sq_pushroottable( m_hVM );
		}
		else
		{
			if ( hScope == INVALID_HSCRIPT || *((HSQOBJECT *)hScope) == INVALID_HSQOBJECT || !sq_istable( *((HSQOBJECT *)hScope) ) )
			{
				return -1;
			}
			sq_pushobject( m_hVM, *((HSQOBJECT *)hScope) );
		}

		intp nReturnValue;

		sq_pushinteger(m_hVM, nIterator);

		if ( SQ_SUCCEEDED(sq_next(m_hVM,-2) ) )
		{
			sq_getstackobj(m_hVM,-2, &KeyResult );
			sq_getstackobj(m_hVM,-1, &ValueResult );
			sq_addref( m_hVM,&KeyResult );
			sq_addref( m_hVM,&ValueResult );

			ConvertToVariant( KeyResult, pKey );
			ConvertToVariant( ValueResult, pValue );
#ifdef TERROR
			// Primitive and copied math/string variants do not retain SQ objects.
			if ( pKey->m_type != FIELD_HSCRIPT )
				sq_release( m_hVM, &KeyResult );
			if ( pValue->m_type != FIELD_HSCRIPT )
				sq_release( m_hVM, &ValueResult );
#endif

			sq_pop(m_hVM,2); //pops key and val before the nex iteration

			sq_getinteger(m_hVM, -1, &nReturnValue);
		}
		else
		{
			nReturnValue = -1;
		}
		sq_pop( m_hVM, 1 ); //pops the null iterator
		sq_pop( m_hVM, 1 );
			
		return nReturnValue;
	}


	//-------------------------------------------------------------
	//
	//-------------------------------------------------------------
	bool GetValue( HSCRIPT hScope, const char *pszKey, ScriptVariant_t *pValue )
	{
		HSQOBJECT result = LookupObject( pszKey, hScope );
		if ( ConvertToVariant( result, pValue ) && !sq_isnull( result ) )
		{
#ifdef TERROR
			// LookupObject acquired a VM reference; transfer it only to handles.
			if ( pValue->m_type != FIELD_HSCRIPT )
				sq_release( m_hVM, &result );
#endif
			return true;
		}
#ifdef TERROR
		sq_release( m_hVM, &result );
#else
		__Release( result._type, result._unVal );
#endif
		return false;
	}

	//-------------------------------------------------------------
	//
	//-------------------------------------------------------------
	bool ClearValue( HSCRIPT hScope, const char *pszKey )
	{
		if ( !hScope )
		{
			sq_pushroottable( m_hVM );
		}
		else
		{
			if ( hScope == INVALID_HSCRIPT || *((HSQOBJECT *)hScope) == INVALID_HSQOBJECT || !sq_istable( *((HSQOBJECT *)hScope) ) )
			{
				return false;
			}
			sq_pushobject( m_hVM, *((HSQOBJECT *)hScope) );
		}
		sq_pushstring( m_hVM, pszKey, -1 );
		sq_deleteslot( m_hVM, -2, false );
		sq_pop(m_hVM,1);
		return false;
	}

	//-------------------------------------------------------------
	//
	//-------------------------------------------------------------
	virtual void ReleaseValue( ScriptVariant_t &value )
	{
		if ( value.m_type == FIELD_HSCRIPT )
		{
			#ifdef TERROR
			if ( IsValid(value.m_hScript) ) ReleaseScriptObject(value.m_hScript);
#else
			sq_release( m_hVM, (HSQOBJECT *)value.m_hScript );
			delete ((HSQOBJECT *)value.m_hScript);
#endif
		}
		else
		{
			value.Free();
		}
		value.m_type = FIELD_VOID;
#ifdef TERROR
		value.m_flags = 0;
		value.m_hScript = NULL;
#endif
	}

	//-------------------------------------------------------------
	//
	//-------------------------------------------------------------
	virtual bool RaiseException( const char *pszExceptionText )
	{
		m_ErrorString = SQString::Create( m_hVM->_sharedstate, pszExceptionText );
		return true;
	}

	//-------------------------------------------------------------
	//
	//-------------------------------------------------------------
	virtual void DumpState()
	{
#ifdef VSCRIPT_SQUIRREL32
		SQObjectPtr index, key, value;
		SQTable *root = m_hVM->_roottable._unVal.pTable;
		SQInteger next;
		while ( ( next = root->Next( false, index, key, value ) ) != -1 )
		{
			index = next;
			if ( sq_isstring( key ) )
				Msg( "%s: %s\n", key._unVal.pString->_val, IdType2Name( value._type ) );
		}
#else
		struct CIterator : public CSQStateIterator
		{
			CIterator( HSQUIRRELVM hVM )
			{
				indent = 0;
				m_hVM = hVM;
				m_bKey = false;
			}

			void Indent()
			{
				for ( int i = 0; i < indent; i++)
				{
					Msg( "  " );
				}
			}

			virtual void PsuedoKey( const char *pszPsuedoKey )
			{
				Indent();
				Msg( "%s: ", pszPsuedoKey );
				m_bKey = true;
			}

			virtual void Key( SQObjectPtr &key )
			{
				Indent();
				SQObjectPtr res;
				m_hVM->ToString( key, res );
				Msg( "%s: ", res._unVal.pString->_val );
				m_bKey = true;
			}

			virtual void Value( SQObjectPtr &value )
			{
				if ( !m_bKey )
				{
					Indent();
				}
				m_bKey = false;
				SQObjectPtr res;
				m_hVM->ToString( value, res );
				if ( ISREFCOUNTED(value._type) )
					Msg( "%s [%d]\n", res._unVal.pString->_val, value._unVal.pRefCounted->_uiRef );
				else
					Msg( "%s\n", res._unVal.pString->_val );
			}

			virtual bool BeginContained()
			{
				if ( m_bKey )
				{
					Msg( "\n" );
				}
				m_bKey = false;
				Indent();
				Msg( "{\n" );
				indent++;
				return true;
			}

			virtual void EndContained()
			{
				indent--;
				Indent();
				Msg( "}\n" );
			}

			int indent;
			HSQUIRRELVM m_hVM;
			bool m_bKey;
		};

		CIterator iter( m_hVM );
		m_hVM->_sharedstate->Iterate( m_hVM, &iter );
#endif
	}

	//-------------------------------------------------------------
	//
	//-------------------------------------------------------------
	virtual void WriteState( CUtlBuffer *pBuffer)
	{
#ifdef VSQUIRREL_DEBUG_SERIALIZATION
		Msg( "BEGIN WRITE\n" );
#endif
		m_pBuffer = pBuffer;
		sq_collectgarbage( m_hVM );

		m_pBuffer->PutInt( SAVEVERSION );
		m_pBuffer->PutInt64( (int64)m_iUniqueIdSerialNumber );
		WriteVM( m_hVM );

		m_pBuffer = NULL;

		SQCollectable *t = m_hVM->_sharedstate->_gc_chain;
		while(t) 
		{
			t->UnMark();
			t = t->_next;
		}

		m_PtrMap.Purge();
	}

	//-------------------------------------------------------------
	//
	//-------------------------------------------------------------
	virtual void ReadState( CUtlBuffer *pBuffer )
	{
#ifdef VSQUIRREL_DEBUG_SERIALIZATION
#ifdef VSQUIRREL_DEBUG_SERIALIZATION_HEAPCHK
		g_pMemAlloc->CrtCheckMemory();
		int flags = g_pMemAlloc->CrtSetDbgFlag( _CRTDBG_REPORT_FLAG );
		g_pMemAlloc->CrtSetDbgFlag( flags | _CRTDBG_DELAY_FREE_MEM_DF | _CRTDBG_CHECK_ALWAYS_DF | _CRTDBG_CHECK_CRT_DF );
#endif
		Msg( "BEGIN READ\n" );
#endif

#ifdef TERROR
		const int saveVersion = pBuffer->GetInt();
#ifdef VSCRIPT_SQUIRREL32
		if ( saveVersion != SAVEVERSION && saveVersion != 3 && saveVersion != 4 )
#else
		if ( saveVersion != SAVEVERSION && saveVersion != 2 && saveVersion != 5 )
#endif
#else
		if ( pBuffer->GetInt() != SAVEVERSION )
#endif
		{
			DevMsg( "Incompatible script version\n" );
			return;
		}
		sq_collectgarbage( m_hVM );
		m_hVM->_sharedstate->_gc_disableDepth++;
		m_pBuffer = pBuffer;
		uint64 uniqueIdSerialNumber = (uint64)m_pBuffer->GetInt64();
		m_iUniqueIdSerialNumber = max( m_iUniqueIdSerialNumber, uniqueIdSerialNumber );
		Verify( pBuffer->GetInt() == OT_THREAD );
		m_PtrMap.Insert( pBuffer->GetPtr(), m_hVM );
		ReadVM( m_hVM );
#ifdef TERROR
		const char *names[] = { "QAngle", "Quaternion" };
		const HSQOBJECT classes[] = { m_hClassQAngle, m_hClassQuaternion };
		for ( int i = 0; i < ARRAYSIZE( names ); ++i )
		{
			sq_pushroottable( m_hVM );
			sq_pushstring( m_hVM, names[i], -1 );
			if ( SQ_SUCCEEDED( sq_get( m_hVM, -2 ) ) ) sq_pop( m_hVM, 1 );
			else
			{
				sq_pushstring( m_hVM, names[i], -1 );
				sq_pushobject( m_hVM, classes[i] );
				sq_createslot( m_hVM, -3 );
			}
			sq_pop( m_hVM, 1 );
		}
#endif
		m_pBuffer = NULL;
		m_PtrMap.Purge();
		m_hVM->_sharedstate->_gc_disableDepth--;
		sq_collectgarbage( m_hVM );

#ifdef VSQUIRREL_DEBUG_SERIALIZATION_HEAPCHK
		g_pMemAlloc->CrtSetDbgFlag( flags );
#endif
	}

	//-------------------------------------------------------------
	//
	//-------------------------------------------------------------
	virtual void RemoveOrphanInstances()
	{

	}

	//-------------------------------------------------------------
	//
	//-------------------------------------------------------------
	virtual void SetOutputCallback( ScriptOutputFunc_t pFunc )
	{

	}

	//-------------------------------------------------------------
	//
	//-------------------------------------------------------------
	virtual void SetErrorCallback( ScriptErrorFunc_t pFunc )
	{

	}

private:
	struct InstanceContext_t
	{
		void *pInstance;
		ScriptClassDesc_t *pClassDesc;
		SQObjectPtr name;
	};

	//---------------------------------------------------------
	// Callbacks
	//---------------------------------------------------------
	static void PrintFunc(HSQUIRRELVM m_hVM,const SQChar* s,...)
	{
		char string[2048];
		va_list		argptr;
		va_start (argptr,s);
		Q_vsnprintf (string,sizeof(string),s,argptr);
		va_end (argptr);
		
		Msg( "%s", string );
	}

	//-------------------------------------------------------------
	//
	//-------------------------------------------------------------
	static SQInteger ReleaseHook( SQUserPointer p, SQInteger size )
	{
		InstanceContext_t *pInstanceContext = (InstanceContext_t *)p;
		pInstanceContext->pClassDesc->m_pfnDestruct( pInstanceContext->pInstance );
		delete pInstanceContext;
		return 0;
	}

	//-------------------------------------------------------------
	//
	//-------------------------------------------------------------
	static SQInteger ExternalInstanceReleaseHook( SQUserPointer p, SQInteger size )
	{
		InstanceContext_t *pInstanceContext = (InstanceContext_t *)p;
#ifdef TERROR
		if (pInstanceContext->pInstance && pInstanceContext->pClassDesc && pInstanceContext->pClassDesc->m_pfnDestruct)
			pInstanceContext->pClassDesc->m_pfnDestruct(pInstanceContext->pInstance);
#endif
		delete pInstanceContext;
		return 0;
	}

	//-------------------------------------------------------------
	//
	//-------------------------------------------------------------
#ifdef VSCRIPT_SQUIRREL32
	static SQInteger IsWeakref( HSQUIRRELVM hVM )
	{
		HSQOBJECT container, key;
		if ( SQ_FAILED( sq_getstackobj( hVM, 2, &container ) ) ||
		     SQ_FAILED( sq_getstackobj( hVM, 3, &key ) ) )
			return 0;

		bool result = false;
		if ( sq_istable( container ) )
			result = _table(container)->IsWeakReference( key );
		else if ( sq_isarray( container ) && sq_isinteger( key ) )
			result = _array(container)->IsWeakReference( _integer(key) );

		sq_pushbool( hVM, result );
		return 1;
	}
#endif

	static SQInteger GetFunctionSignature( HSQUIRRELVM hVM )
	{
		StackHandler sa(hVM);
		if ( sa.GetParamCount() != 3 )
		{
			return 0;
		}

		HSQOBJECT hFunction = sa.GetObjectHandle( 2 );
		if ( !sq_isclosure( hFunction ) )
		{
			return 0;
		}

		char result[ 512 ] = {0};
		const char *pszName = sa.GetString( 3 );
		SQClosure *pClosure = hFunction._unVal.pClosure;
#ifdef VSCRIPT_SQUIRREL32
		SQFunctionProto *pProto = pClosure->_function;
#else
		SQFunctionProto *pProto = pClosure->_function._unVal.pFunctionProto;
#endif

		V_strcat_safe( result,
			"function " );
		if ( pszName && *pszName )
		{
			V_strcat_safe( result,
				pszName );
		}
		else if ( sq_isstring( pProto->_name ) )
		{
			V_strcat_safe( result,
				pProto->_name._unVal.pString->_val );
		}
		else
		{
			V_strcat_safe( result,
				"<unnamed>" );
		}
		V_strcat_safe( result,
			"(" );

		for ( int i = 1; i < pProto->_nparameters; i++ )
		{
			if ( i != 1 )
			{
				V_strcat_safe( result,
					", " );
			}
			if ( sq_isstring( pProto->_parameters[i] ) )
			{
				V_strcat_safe( result,
					pProto->_parameters[i]._unVal.pString->_val );
			}
			else
			{
				V_strcat_safe( result,
					"arg" );
			}
		}
		V_strcat_safe( result,
			")" );

		result[ sizeof( result ) - 1 ] = 0;
		sa.Return( result );

		return 1;
	}

	//-------------------------------------------------------------
	//
	//-------------------------------------------------------------
	static SQInteger GetDeveloper( HSQUIRRELVM hVM )
	{
		StackHandler sa(hVM);
		sa.Return( GetOwner( hVM )->developer.GetInt() );
		return 1;
	}

	static SQInteger SetScopeDelegate( HSQUIRRELVM hVM )
	{
		sq_push( hVM, 3 );
		return sq_setdelegate( hVM, 2 );
	}

	static SQInteger GetScopeDelegate( HSQUIRRELVM hVM )
	{
		return SQ_SUCCEEDED( sq_getdelegate( hVM, 2 ) ) ? 1 : SQ_ERROR;
	}

	//-------------------------------------------------------------
	//
	//-------------------------------------------------------------
	static SQInteger CallConstructor( HSQUIRRELVM hVM )
	{
		StackHandler sa(hVM);
		int nActualParams = sa.GetParamCount();
		ScriptClassDesc_t *pClassDesc = *((ScriptClassDesc_t **)sa.GetUserData( nActualParams ));
		InstanceContext_t *pInstanceContext = new InstanceContext_t;
		pInstanceContext->pInstance = pClassDesc->m_pfnConstruct();
		pInstanceContext->pClassDesc = pClassDesc;
		sq_setinstanceup(hVM, 1, pInstanceContext);
		sq_setreleasehook( hVM, 1, &ReleaseHook );
		return 0;
	}

	//-------------------------------------------------------------
	//
	//-------------------------------------------------------------
	static SQInteger TranslateCall( HSQUIRRELVM hVM )
	{
		StackHandler sa(hVM);
		int nActualParams = sa.GetParamCount();
		ScriptFunctionBinding_t *pVMScriptFunction = *((ScriptFunctionBinding_t **)sa.GetUserData( nActualParams ));
		int nFormalParams = pVMScriptFunction->m_desc.m_Parameters.Count();
		CUtlVectorFixed<ScriptVariant_t, 14> params;
		ScriptVariant_t returnValue;
		bool bCallFree = false;

		params.SetSize( nFormalParams );

		int i = 0;

		if ( nActualParams )
		{
			int iLimit = MIN( nActualParams, nFormalParams );
			ScriptDataType_t *pCurParamType = pVMScriptFunction->m_desc.m_Parameters.Base();
			for ( i = 0; i < iLimit; i++, pCurParamType++ )
			{
				switch ( *pCurParamType )
				{
				case FIELD_FLOAT:		params[i] = sa.GetFloat( i + 2 ); break;
				case FIELD_CSTRING:		params[i] = sa.GetString( i + 2 ); break;
				case FIELD_VECTOR:		
					{
						Vector *pVector = (Vector *)sa.GetInstanceUp( i + 2, TYPETAG_VECTOR );
						if ( pVector )
						{
							params[i] = pVector;
							break;
						}
						else
						{
							sq_throwerror( hVM, "Vector argument expected" );
							return SQ_ERROR;
						}
					}
#ifdef TERROR
				case FIELD_QANGLE:
					{
						QAngle *angle = GetQAngle( hVM, i + 2 );
						if ( !angle ) return sq_throwerror( hVM, "QAngle argument expected" );
						params[i] = angle;
						break;
					}
				case FIELD_QUATERNION:
					{
						Quaternion *value = GetQuaternion( hVM, i + 2 );
						if ( !value ) return sq_throwerror( hVM, "Quaternion argument expected" );
						params[i] = value;
						break;
					}
#endif
				case FIELD_INTEGER:		params[i] = sa.GetInt( i + 2 ); break;
				case FIELD_BOOLEAN:		params[i] = sa.GetBool( i + 2 ); break;
				case FIELD_CHARACTER:	params[i] = sa.GetString( i + 2 )[0]; break;
				#ifdef TERROR
				case FIELD_EHANDLE:
					{
						SQEHandle h = {-1};
						if (sq_gettype(hVM,i+2) != OT_NULL && SQ_FAILED(sq_getehandle(hVM,i+2,&h))) return sq_throwerror(hVM,"entity handle expected");
						params[i] = CBaseHandle::UnsafeFromIndex(h.handle);
						break;
					}
				case FIELD_INTEGER64: case FIELD_UINT64: case FIELD_UINT: case FIELD_SHORT:
					{
						SQInteger n=0; if(SQ_FAILED(sq_getinteger(hVM,i+2,&n))) return sq_throwerror(hVM,"integer expected");
						if(*pCurParamType==FIELD_INTEGER64) params[i]=(int64)n;
						else if(*pCurParamType==FIELD_UINT64) params[i]=(uint64)n;
						else if(*pCurParamType==FIELD_UINT) params[i]=(uint)n;
						else params[i]=(short)n;
						break;
					}
				case FIELD_FLOAT64: { SQFloat n=0; if(SQ_FAILED(sq_getfloat(hVM,i+2,&n))) return sq_throwerror(hVM,"number expected"); params[i]=(double)n; break; }
				case FIELD_VARIANT:
					{
						HSQOBJECT object = sa.GetObjectHandle(i+2);
						GetOwner(hVM)->ConvertToVariant(object,&params[i]);
						// The VM stack owns the source; free only the temporary wrapper/copy.
						if (params[i].m_type == FIELD_HSCRIPT) params[i].m_flags |= SV_FREE;
						bCallFree = true;
						break;
					}
#endif
				case FIELD_HSCRIPT:
					{
						HSQOBJECT object = sa.GetObjectHandle( i+2 );
						if ( object._type == OT_NULL)
						{
							params[i] = (HSCRIPT)NULL;
						}
						else
						{
							HSQOBJECT *pObject = new HSQOBJECT;
							*pObject = object;
							params[i] = (HSCRIPT)pObject;
							params[i].m_flags |= SV_FREE;
							bCallFree = true;
						}
						break;
					}
				default:				break;
				}
			}
		}

#ifdef _DEBUG
		for ( ; i < nFormalParams; i++ )
		{
			Assert( params[i].IsNull() );
		}
#endif

		InstanceContext_t *pContext;
		void *pObject;

		if ( pVMScriptFunction->m_flags & SF_MEMBER_FUNC )
		{
			pContext = (InstanceContext_t *)sa.GetInstanceUp(1,0);

			if ( !pContext )
			{
				sq_throwerror( hVM, "Accessed null instance" );
				return SQ_ERROR;
			}

			pObject = pContext->pInstance;

			if ( !pObject )
			{
				sq_throwerror( hVM, "Accessed null instance" );
				return SQ_ERROR;
			}

			if ( pContext->pClassDesc->pHelper )
			{
				pObject = pContext->pClassDesc->pHelper->GetProxied( pObject );
			}

			if ( !pObject )
			{
				sq_throwerror( hVM, "Accessed null instance" );
				return SQ_ERROR;
			}
		}
		else
		{
			pObject = NULL;
		}

		CSquirrelVM *owner = GetOwner( hVM );
		const char *scriptName = pVMScriptFunction->m_desc.m_pszScriptName;
		// Charge Squirrel for script execution, while the engine handles
		// synchronous asset loads behind these native precache bindings.
		const bool measurePrecache = owner->m_TimeStartExecute != 0.0f && scriptName &&
		    ( !V_strcmp( scriptName, "__SIWI_RegisterEntity" ) ||
		      !V_strcmp( scriptName, "PrecacheModel" ) ||
		      !V_strcmp( scriptName, "PrecacheScriptSound" ) ||
		      !V_strcmp( scriptName, "PrecacheParticleSystem" ) );
		const double precacheStart = measurePrecache ? Plat_FloatTime() : 0.0;
		const bool called = pVMScriptFunction->m_pfnBinding && pVMScriptFunction->m_pFunction &&
		    pVMScriptFunction->m_pfnBinding( pVMScriptFunction->m_pFunction, pObject, params.Base(),
		                                     params.Count(), pVMScriptFunction->m_desc.m_ReturnType != FIELD_VOID
		                                                         ? &returnValue : NULL );
		if ( measurePrecache )
			owner->m_TotalPrecacheTime += Plat_FloatTime() - precacheStart;

		if ( !called )
		{
			return sq_throwerror( hVM, CFmtStr( "Cannot call native VScript function %s",
			                                   pVMScriptFunction->m_desc.m_pszScriptName ) );
		}

		if ( pVMScriptFunction->m_desc.m_ReturnType != FIELD_VOID )
		{
			switch ( returnValue.m_type )
			{
			case FIELD_FLOAT:		sa.Return( (float)returnValue ); break;
			// Keep null distinct from an empty string (e.g. FileToString on a missing file).
			case FIELD_CSTRING:		sa.Return( returnValue.m_pszString ); break;
			case FIELD_VECTOR:		
				{
					sq_pushobject( hVM, GetOwner( hVM )->m_hClassVector );
					sq_createinstance( hVM, -1 );
					sq_setinstanceup( hVM, -1, (SQUserPointer)returnValue.m_pVector );
					sq_setreleasehook( hVM, -1, &VectorRelease );
					sq_remove( hVM, -2 );
					break;
				}
#ifdef TERROR
			case FIELD_EHANDLE: { SQEHandle h={returnValue.m_hEntity}; sq_pushehandle(hVM,h); break; }
			case FIELD_INTEGER64: sq_pushinteger(hVM,(SQInteger)returnValue.m_int64); break;
			case FIELD_UINT64: sq_pushinteger(hVM,(SQInteger)returnValue.m_uint64); break;
			case FIELD_UINT: sq_pushinteger(hVM,(SQInteger)returnValue.m_uint); break;
			case FIELD_SHORT: sq_pushinteger(hVM,(SQInteger)returnValue.m_int); break;
			case FIELD_FLOAT64: sq_pushfloat(hVM,(SQFloat)returnValue.m_float64); break;
			case FIELD_QANGLE:
				if ( !returnValue.m_pQAngle ) { sq_pushnull( hVM ); break; }
				if ( PushTerrorMath( hVM, "__TerrorQAngle",
					const_cast<QAngle *>( returnValue.m_pQAngle ), &QAngleRelease ) < 0 ) return SQ_ERROR;
				break;
			case FIELD_QUATERNION:
				if ( !returnValue.m_pQuaternion ) { sq_pushnull( hVM ); break; }
				if ( PushTerrorMath( hVM, "__TerrorQuaternion",
					const_cast<Quaternion *>( returnValue.m_pQuaternion ), &QuaternionRelease ) < 0 ) return SQ_ERROR;
				break;
#endif
			case FIELD_INTEGER:		sa.Return( (int)returnValue ); break;
			case FIELD_BOOLEAN:		sa.Return( (bool)returnValue ); break;
			case FIELD_CHARACTER:	Assert( 0 ); sq_pushnull( hVM ); break;
			case FIELD_HSCRIPT:
				{
					if ( returnValue.m_hScript )
					{
						sq_pushobject( hVM, *((HSQOBJECT *)returnValue.m_hScript) );
#ifdef TERROR
						if ( returnValue.m_flags & SV_RELEASE_HANDLE_ON_RETURN )
							GetOwner( hVM )->ReleaseValue( returnValue );
#endif
					}
					else
					{
						sq_pushnull( hVM );
					}
					break;
				}
			default:				sq_pushnull( hVM ); break;
			}
		}

		if ( bCallFree )
		{
			for ( i = 0; i < params.Count(); i++ )
			{
				params[i].Free();
			}
		}

		if ( !sq_isnull( GetOwner( hVM )->m_ErrorString ) )
		{
			if ( sq_isstring( GetOwner( hVM )->m_ErrorString ) )
			{
				sq_throwerror( hVM, GetOwner( hVM )->m_ErrorString._unVal.pString->_val );
			}
			else
			{
				sq_throwerror( hVM, "Internal error" );
			}
			GetOwner( hVM )->m_ErrorString = _null_;
			return SQ_ERROR;
		}

		return ( pVMScriptFunction->m_desc.m_ReturnType != FIELD_VOID );
	}

	//-------------------------------------------------------------

	static CSquirrelVM *GetOwner( HSQUIRRELVM hVM )
	{
#ifdef VSCRIPT_SQUIRREL32
		return static_cast<CSquirrelVM *>( sq_getsharedforeignptr( hVM ) );
#else
		return static_cast<CSquirrelVM *>( hVM->_sharedstate->m_pOwnerData );
#endif
	}

	static bool ScriptTimedOut( HSQUIRRELVM hVM )
	{
		const CSquirrelVM *vm = GetOwner( hVM );
		return vm && !vm->m_hDbg && vm->m_TimeStartExecute != 0.0f &&
		       Plat_FloatTime() - vm->m_TimeStartExecute -
		           ( vm->m_TotalPrecacheTime - vm->m_PrecacheTimeAtStart ) > 0.03;
	}

#ifndef VSCRIPT_SQUIRREL32
	static int QueryContinue( HSQUIRRELVM hVM )
	{
		return ScriptTimedOut( hVM ) ? SQ_QUERY_BREAK : SQ_QUERY_CONTINUE;
	}
#endif

	//-------------------------------------------------------------
	//
	//-------------------------------------------------------------
	static SQInteger InstanceToString( HSQUIRRELVM hVM )
	{
		StackHandler sa(hVM);
		InstanceContext_t *pContext = (InstanceContext_t *)sa.GetInstanceUp(1,0);
		char szBuf[64];

		if ( pContext && pContext->pInstance && pContext->pClassDesc->pHelper && pContext->pClassDesc->pHelper->ToString( pContext->pInstance, szBuf, ARRAYSIZE(szBuf) ) )
		{
			sa.Return( szBuf );
		}
		else
		{
			HSQOBJECT hInstance = sa.GetObjectHandle( 1 );
			sq_pushstring( hVM, CFmtStr( "(instance : 0x%p)", (void*)_rawval(hInstance) ), -1 );
		}
		return 1;
	}

	//-------------------------------------------------------------
	//
	//-------------------------------------------------------------
	static SQInteger InstanceIsValid( HSQUIRRELVM hVM )
	{
		StackHandler sa(hVM);
		InstanceContext_t *pContext = (InstanceContext_t *)sa.GetInstanceUp(1,0);
		sq_pushbool( hVM, ( pContext && pContext->pInstance ) );
		return 1;
	}



	//-------------------------------------------------------------
	//
	//-------------------------------------------------------------
	HSQOBJECT CreateClass( ScriptClassDesc_t *pDesc )
	{
		int oldtop = sq_gettop(m_hVM);
		sq_pushroottable(m_hVM);
		sq_pushstring(m_hVM,pDesc->m_pszScriptName,-1);
		if (pDesc->m_pBaseDesc)
		{
			sq_pushstring(m_hVM,pDesc->m_pBaseDesc->m_pszScriptName,-1);
			if (SQ_FAILED(sq_get(m_hVM,-3))) 
			{ // Make sure the base exists if specified by baseName.
				sq_settop(m_hVM,oldtop);
				return INVALID_HSQOBJECT;
			}
		}

		if (SQ_FAILED(sq_newclass(m_hVM,pDesc->m_pBaseDesc ? 1 : 0))) 
		{ // Will inherit from base class on stack from sq_get() above.
			sq_settop(m_hVM,oldtop);
			return INVALID_HSQOBJECT;
		}
		HSQOBJECT hObject;
		sq_getstackobj(m_hVM,-1, &hObject);
		sq_addref(m_hVM, &hObject);
		sq_settypetag(m_hVM,-1,pDesc);
		sq_createslot(m_hVM,-3);
		sq_pop(m_hVM,1);
		return hObject;
	}

	//-------------------------------------------------------------
	//
	//-------------------------------------------------------------
	void RegisterFunctionGuts( ScriptFunctionBinding_t *pScriptFunction, ScriptClassDesc_t *pClassDesc = NULL )
	{
		char szTypeMask[64];

		if ( pScriptFunction->m_desc.m_Parameters.Count() > ARRAYSIZE(szTypeMask) - 1 )
		{
			AssertMsg1( 0, "Too many agruments for script function %s\n", pScriptFunction->m_desc.m_pszFunction );
			return;
		}

		szTypeMask[0] = '.';
		char *pCurrent = &szTypeMask[1];
		for ( int i = 0; i < pScriptFunction->m_desc.m_Parameters.Count(); i++, pCurrent++ )
		{
			switch ( pScriptFunction->m_desc.m_Parameters[i] )
			{
			case FIELD_CSTRING:	
				*pCurrent = 's';
				break;
			case FIELD_FLOAT:
#ifdef TERROR
			case FIELD_FLOAT64: case FIELD_INTEGER64: case FIELD_UINT: case FIELD_UINT64: case FIELD_SHORT:
#endif
			case FIELD_INTEGER:
				*pCurrent = 'n';
				break;
			case FIELD_BOOLEAN:
				*pCurrent = 'b';
				break;

#ifdef TERROR
			case FIELD_QANGLE:
			case FIELD_QUATERNION:
#endif
			case FIELD_VECTOR:
				*pCurrent = 'x';
				break;

			#ifdef TERROR
			case FIELD_EHANDLE: *pCurrent = 'h'; break;
			case FIELD_VARIANT:
#endif
			case FIELD_HSCRIPT:
				*pCurrent = '.';
				break;

			case FIELD_CHARACTER:
			default:
				*pCurrent = FIELD_VOID;
				AssertMsg( 0 , "Not supported" );
				break;
			}
		}
		Assert( pCurrent - szTypeMask < ARRAYSIZE(szTypeMask) - 1 );
		*pCurrent = 0;
		sq_pushstring( m_hVM, pScriptFunction->m_desc.m_pszScriptName, -1 );
		ScriptFunctionBinding_t **pVMScriptFunction = (ScriptFunctionBinding_t **)sq_newuserdata(m_hVM, sizeof(ScriptFunctionBinding_t *));
		*pVMScriptFunction = pScriptFunction;
		sq_newclosure( m_hVM, &TranslateCall, 1 );
		HSQOBJECT hFunction;
		sq_getstackobj( m_hVM, -1, &hFunction );
		sq_setnativeclosurename(m_hVM, -1, pScriptFunction->m_desc.m_pszScriptName );
		sq_setparamscheck( m_hVM, pScriptFunction->m_desc.m_Parameters.Count() + 1, szTypeMask );
		sq_createslot( m_hVM, -3 );

		if ( developer.GetInt() )
		{
			const char *pszHide = SCRIPT_HIDE;
			if ( !pScriptFunction->m_desc.m_pszDescription || *pScriptFunction->m_desc.m_pszDescription != *pszHide )
			{
				char name[512] = {0};
				char signature[512] = {0};

				if ( pClassDesc )
				{
					V_strcat_safe( name,
						pClassDesc->m_pszScriptName );
					V_strcat_safe( name,
						"::" );
				}

				V_strcat_safe( name,
					pScriptFunction->m_desc.m_pszScriptName );

				V_strcat_safe( signature,
					FieldTypeToString( pScriptFunction->m_desc.m_ReturnType ) );
				V_strcat_safe( signature,
					" " );
				V_strcat_safe( signature,
					name );
				V_strcat_safe( signature,
					"(" );
				for ( int i = 0; i < pScriptFunction->m_desc.m_Parameters.Count(); i++ )
				{
					if ( i != 0 )
					{
						V_strcat_safe( signature,
							", " );
					}

					V_strcat_safe( signature,
						FieldTypeToString( pScriptFunction->m_desc.m_Parameters[i] ) );
				}
				V_strcat_safe( signature,
					")" );

				sq_pushobject( m_hVM, LookupObject( "RegisterFunctionDocumentation", NULL, false ) );
				sq_pushroottable( m_hVM );
				sq_pushobject( m_hVM, hFunction );
				sq_pushstring( m_hVM, name, -1 );
				sq_pushstring( m_hVM, signature, -1 );
				sq_pushstring( m_hVM, pScriptFunction->m_desc.m_pszDescription, -1 );
				sq_call( m_hVM, 5, false, /*false*/ true );
				sq_pop( m_hVM, 1 );
			}
		}
	}

	//-------------------------------------------------------------
	//
	//-------------------------------------------------------------
	void ReleaseScriptObject( HSCRIPT hScript )
	{
#ifdef TERROR
		if ( IsValid(hScript) )
#else
		if ( hScript )
#endif
		{
			HSQOBJECT *pScript = (HSQOBJECT *)hScript;
			sq_release( m_hVM, pScript );
			delete pScript;
		}
	}

	//-------------------------------------------------------------
	//
	//-------------------------------------------------------------
	void PushVariant( const ScriptVariant_t &value, bool bCopy = false )
	{
		switch ( value.m_type )
		{
		case FIELD_VOID:		sq_pushnull( m_hVM ); break;
		case FIELD_FLOAT:		sq_pushfloat( m_hVM, value ); break;
		case FIELD_CSTRING:		sq_pushstring( m_hVM, value, strlen( value.m_pszString ) ); break;
		case FIELD_VECTOR:
			{
				// @TODO: should make a pool of these and reuse [4/22/2008 tom]
				sq_pushobject( m_hVM, m_hClassVector );
				sq_createinstance( m_hVM, -1 );
				if ( !bCopy )
				{
					sq_setinstanceup( m_hVM, -1, (SQUserPointer)value.m_pVector );
				}
				else
				{
					sq_setinstanceup( m_hVM, -1, (SQUserPointer)new Vector( *value.m_pVector ) );
					sq_setreleasehook( m_hVM, -1, &VectorRelease );
				}
				sq_remove( m_hVM, -2 );
				break;
			}
#ifdef TERROR
		case FIELD_EHANDLE: { SQEHandle h={value.m_hEntity}; sq_pushehandle(m_hVM,h); break; }
		case FIELD_INTEGER64: sq_pushinteger(m_hVM,(SQInteger)value.m_int64); break;
		case FIELD_UINT64: sq_pushinteger(m_hVM,(SQInteger)value.m_uint64); break;
		case FIELD_UINT: sq_pushinteger(m_hVM,(SQInteger)value.m_uint); break;
		case FIELD_SHORT: sq_pushinteger(m_hVM,(SQInteger)value.m_int); break;
		case FIELD_FLOAT64: sq_pushfloat(m_hVM,(SQFloat)value.m_float64); break;
		case FIELD_QANGLE:
			if ( !value.m_pQAngle ) { sq_pushnull( m_hVM ); break; }
			PushTerrorMath( m_hVM, "__TerrorQAngle",
				bCopy ? new QAngle( *value.m_pQAngle ) : const_cast<QAngle *>( value.m_pQAngle ),
				bCopy ? &QAngleRelease : NULL );
			break;
		case FIELD_QUATERNION:
			if ( !value.m_pQuaternion ) { sq_pushnull( m_hVM ); break; }
			PushTerrorMath( m_hVM, "__TerrorQuaternion",
				bCopy ? new Quaternion( *value.m_pQuaternion ) : const_cast<Quaternion *>( value.m_pQuaternion ),
				bCopy ? &QuaternionRelease : NULL );
			break;
#endif
		case FIELD_INTEGER:		sq_pushinteger( m_hVM, value ); break;
		case FIELD_BOOLEAN:		sq_pushbool( m_hVM, value.m_bool ); break;
		case FIELD_CHARACTER:	{ char sz[2]; sz[0] = value.m_char; sz[1] = 0; sq_pushstring( m_hVM, sz, 1 ); break; }
		case FIELD_HSCRIPT:		if ( value.m_hScript ) sq_pushobject( m_hVM, *((HSQOBJECT *)value.m_hScript) ); else sq_pushnull( m_hVM ); break;
		}
	}

	//-------------------------------------------------------------
	//
	//-------------------------------------------------------------
	bool ConvertToVariant( HSQOBJECT object, ScriptVariant_t *pReturn )
	{
		switch ( object._type )
		{
		case OT_NULL:		pReturn->m_type = FIELD_VOID; break;
#ifdef TERROR
		case OT_EHANDLE: *pReturn=CBaseHandle::UnsafeFromIndex(object._unVal.hEHandle.handle); break;
		case OT_INTEGER: if(object._unVal.nInteger >= INT_MIN && object._unVal.nInteger <= INT_MAX) *pReturn=(int)object._unVal.nInteger; else *pReturn=(int64)object._unVal.nInteger; break;
		case OT_FLOAT: *pReturn=static_cast<double>(object._unVal.fFloat); break;
#else
		case OT_INTEGER:	*pReturn = object._unVal.nInteger; break;
		case OT_FLOAT:		*pReturn = object._unVal.fFloat; break;
#endif
		case OT_BOOL:		*pReturn = (object._unVal.nInteger != 0); break;
		case OT_STRING:		
			{ 
				int size = object._unVal.pString->_len + 1; 
				pReturn->m_type = FIELD_CSTRING;
				pReturn->m_pszString = new char[size]; 
				memcpy( (void *)pReturn->m_pszString, object._unVal.pString->_val, size ); 
				pReturn->m_flags |= SV_FREE;
			}
			break;
		case OT_INSTANCE:
			{
				SQUserPointer pVector;
#ifdef TERROR
				if ( GetTerrorMathTag( object._unVal.pInstance->_class ) == TYPETAG_QANGLE )
				{
					const QAngle *angle = static_cast<const QAngle *>( object._unVal.pInstance->_userpointer );
					if ( angle ) *pReturn = ScriptVariant_t( *angle, true );
					else pReturn->m_type = FIELD_VOID;
					break;
				}
				if ( GetTerrorMathTag( object._unVal.pInstance->_class ) == TYPETAG_QUATERNION )
				{
					const Quaternion *value = static_cast<const Quaternion *>( object._unVal.pInstance->_userpointer );
					if ( value ) *pReturn = ScriptVariant_t( *value, true );
					else pReturn->m_type = FIELD_VOID;
					break;
				}
#endif
				sq_pushobject( m_hVM, object );
				SQRESULT getResult = sq_getinstanceup( m_hVM, -1, &pVector, TYPETAG_VECTOR );
				sq_poptop( m_hVM );
				if ( getResult == SQ_OK )
				{
					pReturn->m_type = FIELD_VECTOR;
					pReturn->m_pVector = new Vector( *((Vector *)pVector) ); 
					pReturn->m_flags |= SV_FREE;
					break;
				}
			}
			// fall through
		default:
			{
				pReturn->m_type = FIELD_HSCRIPT;
				HSQOBJECT *pObject = new HSQOBJECT;
				*pObject = object;
				pReturn->m_hScript = (HSCRIPT)pObject;
			}
		}
		return true;
	}

	//-------------------------------------------------------------------------
	// Serialization
	//-------------------------------------------------------------------------
	enum
	{
#ifdef VSCRIPT_SQUIRREL32
		SAVEVERSION = 6
#elif defined(TERROR)
		SAVEVERSION = 7
#else
		SAVEVERSION = 2
#endif
	};

	void WriteObject( const SQObjectPtr &object )
	{
		switch ( object._type )
		{
			case OT_NULL:
				m_pBuffer->PutInt( OT_NULL ); 
				break;
			case OT_INTEGER:
				m_pBuffer->PutInt( OT_INTEGER ); 
#ifdef VSCRIPT_SQUIRREL32
				m_pBuffer->PutInt64( object._unVal.nInteger );
#else
				m_pBuffer->PutInt( object._unVal.nInteger );
#endif
				break;
			case OT_FLOAT:
				m_pBuffer->PutInt( OT_FLOAT ); 
#ifdef VSCRIPT_SQUIRREL32
				m_pBuffer->PutDouble( object._unVal.fFloat );
#else
				m_pBuffer->PutFloat( object._unVal.fFloat);
#endif
				break;
#ifdef TERROR
			case OT_EHANDLE: m_pBuffer->PutInt(OT_EHANDLE); m_pBuffer->PutInt(object._unVal.hEHandle.handle); break;
#endif
			case OT_BOOL:			
				m_pBuffer->PutInt( OT_BOOL ); 
				m_pBuffer->PutInt( object._unVal.nInteger );
				break;
			case OT_STRING:			
				m_pBuffer->PutInt( OT_STRING ); 
				m_pBuffer->PutInt( object._unVal.pString->_len );
				m_pBuffer->PutString( object._unVal.pString->_val );	
				break;
			case OT_TABLE:			WriteTable( object._unVal.pTable );					break;
			case OT_ARRAY:			WriteArray( object._unVal.pArray );					break;
			case OT_USERDATA:		WriteUserData( object._unVal.pUserData );			break;
			case OT_CLOSURE:		WriteClosure( object._unVal.pClosure );				break;
			case OT_NATIVECLOSURE:	WriteNativeClosure( object._unVal.pNativeClosure );	break;
			case OT_GENERATOR:		WriteGenerator( object._unVal.pGenerator );			break;
			case OT_USERPOINTER:	WriteUserPointer( object._unVal.pUserPointer );		break;
			case OT_THREAD:
#ifdef VSCRIPT_SQUIRREL32
				// An active coroutine holds instruction pointers into live VM frames.
				if ( object._unVal.pThread != m_hVM && object._unVal.pThread->_callsstacksize )
				{
					m_pBuffer->PutInt( OT_NULL );
					break;
				}
#endif
				WriteVM( object._unVal.pThread );
				break;
			case OT_FUNCPROTO:		WriteFuncProto( object._unVal.pFunctionProto );		break;
			case OT_CLASS:			WriteClass( object._unVal.pClass );					break;
			case OT_INSTANCE:		WriteInstance( object._unVal.pInstance );			break;
			case OT_WEAKREF:		WriteWeakRef( object._unVal.pWeakRef );				break;
#ifdef VSCRIPT_SQUIRREL32
			case OT_OUTER:			WriteOuter( object._unVal.pOuter );					break;
#endif
			default:				Assert( 0 ); break;
		}

#ifdef VSQUIRREL_DEBUG_SERIALIZATION
		SQObjectPtr res;
		m_hVM->ToString( object, res );
		Msg( "%d: %s\n", m_pBuffer->TellPut(),  res._unVal.pString->_val );
#endif
	}

	//-------------------------------------------------------------
	//
	//-------------------------------------------------------------
	void WriteVM( SQVM *pVM )
	{
		unsigned i;

		m_pBuffer->PutInt( OT_THREAD );
		m_pBuffer->PutPtr( pVM );

		if ( pVM->_uiRef & MARK_FLAG )
			return;
		pVM->_uiRef |= MARK_FLAG;

		WriteObject( pVM->_roottable );
		m_pBuffer->PutInt( pVM->_top );
		m_pBuffer->PutInt( pVM->_stackbase );
		m_pBuffer->PutUnsignedInt( pVM->_stack.size() );
		for( i = 0; i < pVM->_stack.size(); i++ ) 
		{
			WriteObject( pVM->_stack[i] );
		}
#ifndef VSCRIPT_SQUIRREL32
		m_pBuffer->PutUnsignedInt( pVM->_vargsstack.size() );
		for( i = 0; i < pVM->_vargsstack.size(); i++ ) 
		{
			WriteObject( pVM->_vargsstack[i] );
		}
#endif
	}

	//-------------------------------------------------------------
	//
	//-------------------------------------------------------------
	void WriteArray( SQArray *pArray )
	{
		m_pBuffer->PutInt( OT_ARRAY );
		m_pBuffer->PutPtr( pArray );

		if ( pArray->_uiRef & MARK_FLAG )
			return;
		pArray->_uiRef |= MARK_FLAG;

		int len = pArray->_values.size();
		m_pBuffer->PutInt( len );
		for ( int i = 0; i < len; i++ )
			WriteObject( pArray->_values[i] );
	}

	//-------------------------------------------------------------
	//
	//-------------------------------------------------------------
	void WriteTable( SQTable *pTable )
	{
		m_pBuffer->PutInt( OT_TABLE );
		m_pBuffer->PutPtr( pTable );

		if ( pTable->_uiRef & MARK_FLAG )
			return;
		pTable->_uiRef |= MARK_FLAG;

		m_pBuffer->PutInt( pTable->_delegate != NULL );
		if ( pTable->_delegate )
		{
			WriteObject( pTable->_delegate );
		}

		int len = pTable->_numofnodes;
		m_pBuffer->PutInt( len );
		for(int i = 0; i < len; i++)
		{
			WriteObject( pTable->_nodes[i].key );
			WriteObject( pTable->_nodes[i].val );
		}
	}

	//-------------------------------------------------------------
	//
	//-------------------------------------------------------------
	void WriteClass( SQClass *pClass )
	{
		m_pBuffer->PutInt( OT_CLASS );
		m_pBuffer->PutPtr( pClass );

		if ( !pClass || ( pClass->_uiRef & MARK_FLAG ) )
			return;
		pClass->_uiRef |= MARK_FLAG;

		bool bIsNative = ( pClass->_typetag != NULL );
		unsigned i;
		if ( !bIsNative )
		{
			for( i = 0; i < pClass->_methods.size(); i++) 
			{
				if ( sq_isnativeclosure( pClass->_methods[i].val ) )
				{
					bIsNative = true;
					break;
				}
			}
		}
		m_pBuffer->PutInt( bIsNative );
		if ( !bIsNative )
		{
			m_pBuffer->PutInt( pClass->_base != NULL );
			if ( pClass->_base )
			{
				WriteObject( pClass->_base );
			}

			WriteObject( pClass->_members );
			WriteObject( pClass->_attributes );
			m_pBuffer->PutInt( pClass->_defaultvalues.size() );
			for( i = 0; i< pClass->_defaultvalues.size(); i++) 
			{
				WriteObject(pClass->_defaultvalues[i].val);
				WriteObject(pClass->_defaultvalues[i].attrs);
			}
			m_pBuffer->PutInt( pClass->_methods.size() );
			for( i = 0; i < pClass->_methods.size(); i++) 
			{
				WriteObject(pClass->_methods[i].val);
				WriteObject(pClass->_methods[i].attrs);
			}
#ifdef VSCRIPT_SQUIRREL32
			m_pBuffer->PutInt( pClass->_constructoridx );
			for ( i = 0; i < MT_LAST; ++i )
#else
			m_pBuffer->PutInt( pClass->_metamethods.size() );
			for( i = 0; i < pClass->_metamethods.size(); i++ )
#endif
			{
				WriteObject(pClass->_metamethods[i]);
			}
		}
		else
		{
			if ( pClass->_typetag )
			{
#ifdef TERROR
				if ( pClass->_typetag == TYPETAG_QANGLE )
				{
					m_pBuffer->PutString( "QAngle" );
				}
				else if ( pClass->_typetag == TYPETAG_QUATERNION )
				{
					m_pBuffer->PutString( "Quaternion" );
				}
				else
#endif
				if ( pClass->_typetag == TYPETAG_VECTOR )
				{
					m_pBuffer->PutString( "Vector" );
				}
				else
				{
					ScriptClassDesc_t *pDesc = (ScriptClassDesc_t *)pClass->_typetag;
					m_pBuffer->PutString( pDesc->m_pszScriptName );
				}
			}
			else
			{
				// Have to grovel for the name
				SQObjectPtr key;
				if ( FindKeyForObject( m_hVM->_roottable, pClass, key ) )
				{
					m_pBuffer->PutString( key._unVal.pString->_val );
				}
				else
				{
					Assert( 0 );
					m_pBuffer->PutString( "" );
				}
			}
		}
	}

	//-------------------------------------------------------------
	//
	//-------------------------------------------------------------
	void WriteInstance( SQInstance *pInstance )
	{
		m_pBuffer->PutInt( OT_INSTANCE );
		m_pBuffer->PutPtr( pInstance );

		if ( pInstance->_uiRef & MARK_FLAG )
			return;
		pInstance->_uiRef |= MARK_FLAG;

		WriteObject( pInstance->_class );

		unsigned nvalues = pInstance->_class->_defaultvalues.size();
		m_pBuffer->PutInt( nvalues );
		for ( unsigned i =0; i< nvalues; i++ ) 
		{
			WriteObject( pInstance->_values[i] );
		}

#ifdef VSCRIPT_SQUIRREL32
		const void *tag = GetTerrorMathTag( pInstance->_class );
		if ( !tag ) tag = pInstance->_class->_typetag;
		const int kind = !tag || !pInstance->_userpointer ? 0 : tag == TYPETAG_VECTOR ? 1 : tag == TYPETAG_QANGLE ? 3 : tag == TYPETAG_QUATERNION ? 4 : 2;
		m_pBuffer->PutInt( kind );
		if ( kind == 1 )
		{
			const Vector *value = static_cast<const Vector *>( pInstance->_userpointer );
			m_pBuffer->PutFloat( value->x );
			m_pBuffer->PutFloat( value->y );
			m_pBuffer->PutFloat( value->z );
		}
		else if ( kind == 3 )
		{
			const QAngle *angle = static_cast<const QAngle *>( pInstance->_userpointer );
			m_pBuffer->PutFloat( angle->x );
			m_pBuffer->PutFloat( angle->y );
			m_pBuffer->PutFloat( angle->z );
		}
		else if ( kind == 4 )
		{
			const Quaternion *value = static_cast<const Quaternion *>( pInstance->_userpointer );
			m_pBuffer->PutFloat( value->x );
			m_pBuffer->PutFloat( value->y );
			m_pBuffer->PutFloat( value->z );
			m_pBuffer->PutFloat( value->w );
		}
		else if ( kind == 2 )
		{
			const InstanceContext_t *context = static_cast<const InstanceContext_t *>( pInstance->_userpointer );
			WriteObject( context->name );
			m_pBuffer->PutPtr( context->pInstance );
		}
#else
#ifdef TERROR
		m_pBuffer->PutPtr( GetTerrorMathTag( pInstance->_class ) ?
			GetTerrorMathTag( pInstance->_class ) : pInstance->_class->_typetag );
#else
		m_pBuffer->PutPtr( pInstance->_class->_typetag );
#endif

		if ( pInstance->_class->_typetag
#ifdef TERROR
			     || GetTerrorMathTag( pInstance->_class )
#endif
			   )
		{
#ifdef TERROR
			if ( GetTerrorMathTag( pInstance->_class ) == TYPETAG_QANGLE )
			{
				const QAngle *angle = static_cast<const QAngle *>( pInstance->_userpointer );
				m_pBuffer->PutFloat( angle->x );
				m_pBuffer->PutFloat( angle->y );
				m_pBuffer->PutFloat( angle->z );
			}
			else if ( GetTerrorMathTag( pInstance->_class ) == TYPETAG_QUATERNION )
			{
				const Quaternion *value = static_cast<const Quaternion *>( pInstance->_userpointer );
				m_pBuffer->PutFloat( value->x );
				m_pBuffer->PutFloat( value->y );
				m_pBuffer->PutFloat( value->z );
				m_pBuffer->PutFloat( value->w );
			}
			else
#endif
			if (
#ifdef TERROR
				GetTerrorMathTag( pInstance->_class ) == TYPETAG_VECTOR
#else
				pInstance->_class->_typetag == TYPETAG_VECTOR
#endif
			   )
			{
				Vector *pVector = (Vector *)pInstance->_userpointer;
				m_pBuffer->PutFloat( pVector->x );
				m_pBuffer->PutFloat( pVector->y );
				m_pBuffer->PutFloat( pVector->z );
			}
			else
			{
				InstanceContext_t *pContext = ((InstanceContext_t *)pInstance->_userpointer);
				WriteObject( pContext->name );
				m_pBuffer->PutPtr( pContext->pInstance );
			}
		}
		else
		{
			WriteUserPointer( NULL );
		}
#endif
	}

	//-------------------------------------------------------------
	//
	//-------------------------------------------------------------
	void WriteGenerator( SQGenerator *pGenerator )
	{
#ifndef VSCRIPT_SQUIRREL32
		ExecuteOnce( Msg( "Save load of generators not well tested. caveat emptor\n" ) );
		WriteObject(pGenerator->_closure);
#endif

		m_pBuffer->PutInt( OT_GENERATOR );
		m_pBuffer->PutPtr( pGenerator );

		if ( pGenerator->_uiRef & MARK_FLAG )
			return;
		pGenerator->_uiRef |= MARK_FLAG;

#ifdef VSCRIPT_SQUIRREL32
		const bool suspended = pGenerator->_state == SQGenerator::eSuspended;
		m_pBuffer->PutInt( suspended );
		if ( !suspended )
			return;

		WriteObject( pGenerator->_closure );
		const SQVM::CallInfo &frame = pGenerator->_ci;
		const SQInstruction *instructions = pGenerator->_closure._unVal.pClosure->_function->_instructions;
		m_pBuffer->PutInt( frame._ip - instructions );
		m_pBuffer->PutInt( frame._ncalls );
		m_pBuffer->PutInt( frame._root );
		m_pBuffer->PutInt( pGenerator->_etraps.size() );
		for ( SQUnsignedInteger i = 0; i < pGenerator->_etraps.size(); ++i )
		{
			const SQExceptionTrap &trap = pGenerator->_etraps[i];
			m_pBuffer->PutInt( trap._stacksize );
			m_pBuffer->PutInt( trap._stackbase );
			m_pBuffer->PutInt( trap._ip - instructions );
			m_pBuffer->PutInt( trap._extarget );
		}
		m_pBuffer->PutInt( pGenerator->_stack.size() );
		for ( SQUnsignedInteger i = 0; i < pGenerator->_stack.size(); ++i )
			WriteObject( pGenerator->_stack[i] );
#else
		
		WriteObject( pGenerator->_closure );
		m_pBuffer->PutInt( pGenerator->_stack.size() );
		for(SQUnsignedInteger i = 0; i < pGenerator->_stack.size(); i++) WriteObject(pGenerator->_stack[i]);
		m_pBuffer->PutInt( pGenerator->_vargsstack.size() );
		for(SQUnsignedInteger j = 0; j < pGenerator->_vargsstack.size(); j++) WriteObject(pGenerator->_vargsstack[j]);
#endif
	}

	//-------------------------------------------------------------
	//
	//-------------------------------------------------------------
	void WriteClosure( SQClosure *pClosure )
	{
		m_pBuffer->PutInt( OT_CLOSURE );
		m_pBuffer->PutPtr( pClosure );
		if ( pClosure->_uiRef & MARK_FLAG )
			return;
		pClosure->_uiRef |= MARK_FLAG;

		WriteObject( pClosure->_function );
#ifdef VSCRIPT_SQUIRREL32
		WriteObject( pClosure->_env ? SQObjectPtr( pClosure->_env ) : _null_ );
		WriteObject( pClosure->_root ? SQObjectPtr( pClosure->_root ) : _null_ );
		WriteObject( pClosure->_base ? SQObjectPtr( pClosure->_base ) : _null_ );
		for ( SQInteger i = 0; i < pClosure->_function->_noutervalues; ++i )
			WriteObject( pClosure->_outervalues[i] );
		for ( SQInteger i = 0; i < pClosure->_function->_ndefaultparams; ++i )
			WriteObject( pClosure->_defaultparams[i] );
#else
		WriteObject( pClosure->_env );

		m_pBuffer->PutInt( pClosure->_outervalues.size() );
		for(SQUnsignedInteger i = 0; i < pClosure->_outervalues.size(); i++) WriteObject(pClosure->_outervalues[i]);
		m_pBuffer->PutInt( pClosure->_defaultparams.size() );
		for(SQUnsignedInteger i = 0; i < pClosure->_defaultparams.size(); i++) WriteObject(pClosure->_defaultparams[i]);
#endif
	}

#ifdef VSCRIPT_SQUIRREL32
	void WriteOuter( SQOuter *outer )
	{
		m_pBuffer->PutInt( OT_OUTER );
		m_pBuffer->PutPtr( outer );
		if ( outer->_uiRef & MARK_FLAG )
			return;
		outer->_uiRef |= MARK_FLAG;
		WriteObject( *outer->_valptr );
	}
#endif

	//-------------------------------------------------------------
	//
	//-------------------------------------------------------------
	void WriteNativeClosure( SQNativeClosure *pNativeClosure )
	{
		m_pBuffer->PutInt( OT_NATIVECLOSURE );
		m_pBuffer->PutPtr( pNativeClosure );

		if ( pNativeClosure->_uiRef & MARK_FLAG )
			return;
		pNativeClosure->_uiRef |= MARK_FLAG;

		WriteObject( pNativeClosure->_name );
		return;
	}

	//-------------------------------------------------------------
	//
	//-------------------------------------------------------------
	void WriteUserData( SQUserData *pUserData )
	{
		m_pBuffer->PutInt( OT_USERDATA );
		m_pBuffer->PutPtr( pUserData );

		if ( pUserData->_uiRef & MARK_FLAG )
			return;
		pUserData->_uiRef |= MARK_FLAG;
		
		// Need to call back or something. Unsure, TBD. [4/3/2008 tom]
	}

	//-------------------------------------------------------------
	//
	//-------------------------------------------------------------
	void WriteUserPointer( SQUserPointer pUserPointer )
	{
		m_pBuffer->PutInt( OT_USERPOINTER );
		// Need to call back or something. Unsure, TBD. [4/3/2008 tom]
		m_pBuffer->PutPtr( pUserPointer );
	}

	//-------------------------------------------------------------
	//
	//-------------------------------------------------------------
	static SQInteger SqWriteFunc(SQUserPointer up,SQUserPointer data, SQInteger size)
	{
		CSquirrelVM *pThis = (CSquirrelVM *)up;
		pThis->m_pBuffer->Put( data, size );
		return size;
	}

	void WriteFuncProto( SQFunctionProto *pFuncProto )
	{
		m_pBuffer->PutInt( OT_FUNCPROTO );
		m_pBuffer->PutPtr( pFuncProto );

		// Using the map to track these as they're not collectables
		if ( m_PtrMap.Find( pFuncProto ) != m_PtrMap.InvalidIndex() )
		{
			return;
		}
		m_PtrMap.Insert( pFuncProto, pFuncProto );

		pFuncProto->Save( m_hVM, this, &SqWriteFunc );
	}

	//-------------------------------------------------------------
	//
	//-------------------------------------------------------------
	void WriteWeakRef( SQWeakRef *pWeakRef )
	{
		m_pBuffer->PutInt( OT_WEAKREF );
		WriteObject( pWeakRef->_obj );
	}

	//--------------------------------------------------------
	template <typename T>
	bool BeginRead( T **ppOld, T **ppNew )
	{
		*ppOld = (T *)m_pBuffer->GetPtr();
		if ( *ppOld )
		{
			int iNew = m_PtrMap.Find( *ppOld );
			if ( iNew != m_PtrMap.InvalidIndex() )
			{
				*ppNew = (T*)m_PtrMap[iNew];
				return false;
			}
		}
		*ppNew = NULL;
		return true;
	}

	//-------------------------------------------------------------
	//
	//-------------------------------------------------------------
	void MapPtr( void *pOld, void *pNew )
	{
		Assert( m_PtrMap.Find( pOld ) == m_PtrMap.InvalidIndex() );
		m_PtrMap.Insert( pOld, pNew );
	}

	//-------------------------------------------------------------
	//
	//-------------------------------------------------------------
	bool ReadObject( SQObjectPtr &objectOut, const char *pszName = NULL )
	{
		SQObject object;
		bool bResult = true;
		object._type = (SQObjectType)m_pBuffer->GetInt();
		#ifdef TERROR
		if (object._type == OT_EHANDLE) { SQEHandle h={m_pBuffer->GetInt()}; objectOut=h; return true; }
#endif
		if ( _RAW_TYPE(object._type) < _RT_TABLE )
		{
			switch ( object._type )
			{
			case OT_NULL:
				object._unVal.pUserPointer = 0;
				break;
			case OT_INTEGER:
#ifdef VSCRIPT_SQUIRREL32
				object._unVal.nInteger = m_pBuffer->GetInt64();
#else
				object._unVal.nInteger = m_pBuffer->GetInt();
#endif
				break;
			case OT_FLOAT:
#ifdef VSCRIPT_SQUIRREL32
				object._unVal.fFloat = m_pBuffer->GetDouble();
#else
				object._unVal.fFloat = m_pBuffer->GetFloat();
#endif
				break;
			case OT_BOOL:			
				object._unVal.nInteger = m_pBuffer->GetInt();
				break;
			case OT_STRING:
				{
					int len = m_pBuffer->GetInt();
					char *pString = (char *)stackalloc( len + 1 );
					m_pBuffer->GetString( pString, len + 1 );
					pString[len] = 0;
					object._unVal.pString = SQString::Create( m_hVM->_sharedstate, pString, len );
					break;
				}
			default:
				Assert( 0 );
				break;
			}
		}
		else
		{
			switch ( object._type )
			{
			case OT_TABLE:
				{
					object._unVal.pTable = ReadTable();
					break;
				}
			case OT_ARRAY:			
				{
					object._unVal.pArray = ReadArray();
					break;
				}
			case OT_USERDATA:
				{
					object._unVal.pUserData = ReadUserData();			
					break;
				}
			case OT_CLOSURE:
				{
					object._unVal.pClosure = ReadClosure();
					break;
				}
			case OT_NATIVECLOSURE:	
				{
					object._unVal.pNativeClosure = ReadNativeClosure();
					break;
				}
			case OT_GENERATOR:
				{
					object._unVal.pGenerator = ReadGenerator();
					break;
				}
			case OT_USERPOINTER:
				{
					object._unVal.pUserPointer = ReadUserPointer();
					break;
				}
			case OT_THREAD:			
				{
					object._unVal.pThread = ReadVM();
					break;
				}
			case OT_FUNCPROTO:
				{
					object._unVal.pFunctionProto = ReadFuncProto();
					break;
				}
			case OT_CLASS:			
				{
					object._unVal.pClass = ReadClass();			
					break;
				}
			case OT_INSTANCE:
				{
					object._unVal.pInstance = ReadInstance();
					if ( !object._unVal.pInstance )
					{
						// Look for a match in the current root table
						HSQOBJECT hExistingObject = LookupObject( pszName, NULL, false );
						if ( sq_isinstance( hExistingObject ) )
						{
							object._unVal.pInstance = hExistingObject._unVal.pInstance;	
						}
					}
					break;
				}
			case OT_WEAKREF:		
				{
					object._unVal.pWeakRef = ReadWeakRef();
					break;
#ifdef VSCRIPT_SQUIRREL32
				case OT_OUTER:
					object._unVal.pOuter = ReadOuter();
					break;
#endif
				}
			default:				
				{
					object._unVal.pUserPointer = NULL;
					Assert( 0 );
				}
			}
			if ( !object._unVal.pUserPointer )
			{
				DevMsg( "Failed to restore a Squirrel object of type %s\n", SQTypeToString( object._type ) );
				object._type = OT_NULL;
				bResult = false;
			}
		}

#ifdef VSQUIRREL_DEBUG_SERIALIZATION
		lastType = object._type;
		SQObjectPtr res;
		if ( ISREFCOUNTED(object._type) )
		{
			SQ_VALIDATE_REF_COUNT( object._unVal.pRefCounted );
			object._unVal.pRefCounted->_uiRef++;
		}
		m_hVM->ToString( object, res );
		if ( ISREFCOUNTED(object._type) )
		{
			object._unVal.pRefCounted->_uiRef--;
			SQ_VALIDATE_REF_COUNT( object._unVal.pRefCounted );
		}
		Msg( "%d: %s [%d]\n", m_pBuffer->TellGet(),  res._unVal.pString->_val, ( ISREFCOUNTED(object._type) ) ? object._unVal.pRefCounted->_uiRef : -1 );
#ifdef VSQUIRREL_DEBUG_SERIALIZATION_HEAPCHK
		_heapchk();
#endif
#endif
		objectOut = object;
		return bResult;
	}

	//-------------------------------------------------------------
	//
	//-------------------------------------------------------------
	SQVM *ReadVM()
	{
#ifdef VSCRIPT_SQUIRREL32
		SQVM *old;
		SQVM *vm;
		if ( !BeginRead( &old, &vm ) )
			return vm;
		vm = sq_newthread( m_hVM, MIN_STACK_OVERHEAD + 2 );
		++vm->_uiRef;
		m_hVM->Pop();
		MapPtr( old, vm );
		ReadVM( vm );
		--vm->_uiRef;
		return vm;
#else
		SQVM *pVM = sq_newthread( m_hVM, MIN_STACK_OVERHEAD + 2 );
		m_hVM->Pop();
		return pVM;
#endif
	}

	//-------------------------------------------------------------
	//
	//-------------------------------------------------------------
	void ReadVM( SQVM *pVM )
	{
		unsigned i;

		ReadObject( pVM->_roottable );
		pVM->_top = m_pBuffer->GetInt();
		pVM->_stackbase  =  m_pBuffer->GetInt();
		unsigned stackSize = m_pBuffer->GetUnsignedInt();
		pVM->_stack.resize( stackSize );
		for( i = 0; i < pVM->_stack.size(); i++ ) 
		{
			ReadObject( pVM->_stack[i] );
		}
#ifndef VSCRIPT_SQUIRREL32
		stackSize = m_pBuffer->GetUnsignedInt();
		for( i = 0; i < pVM->_vargsstack.size(); i++ )
		{
			ReadObject( pVM->_vargsstack[i] );
		}
#endif
	}

	//-------------------------------------------------------------
	//
	//-------------------------------------------------------------
	SQTable *ReadTable()
	{
		SQTable *pOld;
		SQTable *pTable;

		if ( !BeginRead( &pOld, &pTable ) )
		{
			return pTable;
		}

		pTable = SQTable::Create(_ss(m_hVM), 0);

		MapPtr( pOld, pTable );

		if ( m_pBuffer->GetInt() )
		{
			SQObjectPtr delegate;
			ReadObject( delegate );
			pTable->SetDelegate( delegate._unVal.pTable );
		}
		else
		{
			pTable->_delegate = NULL;
		}
		int n = m_pBuffer->GetInt();
		while ( n-- )
		{
			SQObjectPtr key, value;
			ReadObject( key );
			if ( !ReadObject( value, ( key._type == OT_STRING ) ? key._unVal.pString->_val : NULL ) )
			{
				DevMsg( "Failed to read Squirrel table entry %s\n", ( key._type == OT_STRING ) ? key._unVal.pString->_val : SQTypeToString( key._type ) );
			}
			if ( key._type != OT_NULL )
			{
				pTable->NewSlot( key, value );
			}
		}
		return pTable;
	}

	//-------------------------------------------------------------
	//
	//-------------------------------------------------------------
	SQArray *ReadArray()
	{
		SQArray *pOld;
		SQArray *pArray;
		if ( !BeginRead( &pOld, &pArray ) )
		{
			return pArray;
		}

		pArray = SQArray::Create(_ss(m_hVM), 0);

		MapPtr( pOld, pArray );

		int n = m_pBuffer->GetInt();
		pArray->Reserve( n );

		while ( n-- )
		{
			SQObjectPtr value;
			ReadObject( value );
			pArray->Append( value );
		}
		return pArray;
	}

	//-------------------------------------------------------------
	//
	//-------------------------------------------------------------
	SQClass *ReadClass()
	{
		SQClass *pOld;
		SQClass *pClass;
		if ( !BeginRead( &pOld, &pClass ) )
		{
			return pClass;
		}

		SQClass *pBase = NULL;
 		bool bIsNative = !!m_pBuffer->GetInt();
		// If it's not a C++ defined type...
		if ( !bIsNative )
		{
			if ( m_pBuffer->GetInt() )
			{
				SQObjectPtr base;
				ReadObject( base );
				pBase = base._unVal.pClass;
			}

			SQClass *pClass = SQClass::Create( _ss(m_hVM), pBase );
			MapPtr( pOld, pClass );

			SQObjectPtr members;
			ReadObject( members );
#ifdef VSCRIPT_SQUIRREL32
			__ObjRelease( pClass->_members );
#else
			pClass->_members->Release();
#endif
			pClass->_members = members._unVal.pTable;
			__ObjAddRef( members._unVal.pTable );

			ReadObject( pClass->_attributes );
			unsigned i, n;

			n = m_pBuffer->GetUnsignedInt();
			pClass->_defaultvalues.resize( n );
			for ( i = 0; i < n; i++ ) 
			{
				ReadObject(pClass->_defaultvalues[i].val);
				ReadObject(pClass->_defaultvalues[i].attrs);
			}

			n = m_pBuffer->GetUnsignedInt();
			pClass->_methods.resize( n );
			for ( i = 0; i < n; i++ ) 
			{
				ReadObject(pClass->_methods[i].val);
				ReadObject(pClass->_methods[i].attrs);
			}

#ifdef VSCRIPT_SQUIRREL32
			pClass->_constructoridx = m_pBuffer->GetInt();
			n = MT_LAST;
#else
			n = m_pBuffer->GetUnsignedInt();
			pClass->_metamethods.resize( n );
#endif
			for ( i = 0; i < n; i++ ) 
			{
				ReadObject(pClass->_metamethods[i]);
			}
			return pClass;
		}
		else
		{
			char *pszName = (char *)stackalloc( 1024 );
			m_pBuffer->GetString( pszName, 1024 );
			pszName[1023] = 0;

			SQObjectPtr value;
			if ( m_hVM->_roottable._unVal.pTable->Get( SQString::Create( _ss(m_hVM ), pszName ), value ) && sq_isclass( value ) )
			{
				MapPtr( pOld, value._unVal.pClass );
				return value._unVal.pClass;
			}
			MapPtr( pOld, NULL );
		}
		return NULL;
	}

	//-------------------------------------------------------------
	//
	//-------------------------------------------------------------
	SQInstance *ReadInstance()
	{
		SQInstance *pOld;
		SQInstance *pInstance;
		if ( !BeginRead( &pOld, &pInstance ) )
		{
			return pInstance;
		}

		SQObjectPtr pClass;
		ReadObject( pClass );

#ifdef VSCRIPT_SQUIRREL32
		pInstance = sq_isclass( pClass ) ? pClass._unVal.pClass->CreateInstance() : NULL;
		MapPtr( pOld, pInstance );
		const unsigned count = m_pBuffer->GetUnsignedInt();
		for ( unsigned i = 0; i < count; ++i )
		{
			SQObjectPtr value;
			ReadObject( value );
			if ( pInstance && i < pInstance->_class->_defaultvalues.size() )
				pInstance->_values[i] = value;
		}

		const int kind = m_pBuffer->GetInt();
		if ( kind == 1 )
		{
			const float x = m_pBuffer->GetFloat();
			const float y = m_pBuffer->GetFloat();
			const float z = m_pBuffer->GetFloat();
			if ( pInstance && GetTerrorMathTag( pInstance->_class ) == TYPETAG_VECTOR )
			{
				pInstance->_userpointer = new Vector( x, y, z );
				pInstance->_hook = &VectorRelease;
			}
		}
		else if ( kind == 3 )
		{
			const float pitch = m_pBuffer->GetFloat();
			const float yaw = m_pBuffer->GetFloat();
			const float roll = m_pBuffer->GetFloat();
			if ( pInstance && GetTerrorMathTag( pInstance->_class ) == TYPETAG_QANGLE )
			{
				pInstance->_userpointer = new QAngle( pitch, yaw, roll );
				pInstance->_hook = &QAngleRelease;
			}
		}
		else if ( kind == 4 )
		{
			const float x = m_pBuffer->GetFloat(), y = m_pBuffer->GetFloat();
			const float z = m_pBuffer->GetFloat(), w = m_pBuffer->GetFloat();
			if ( pInstance && GetTerrorMathTag( pInstance->_class ) == TYPETAG_QUATERNION )
			{
				pInstance->_userpointer = new Quaternion( x, y, z, w );
				pInstance->_hook = &QuaternionRelease;
			}
		}
		else if ( kind == 2 )
		{
			SQObjectPtr name;
			ReadObject( name );
			void *oldAddress = m_pBuffer->GetPtr();
			if ( pInstance && pInstance->_class->_typetag &&
#ifdef TERROR
				     !GetTerrorMathTag( pInstance->_class )
#else
				     pInstance->_class->_typetag != TYPETAG_VECTOR
#endif
				 )
			{
				auto *desc = static_cast<ScriptClassDesc_t *>( pInstance->_class->_typetag );
				auto *context = new InstanceContext_t;
				context->name = name;
				context->pClassDesc = desc;
				context->pInstance = NULL;
				pInstance->_userpointer = context;
				pInstance->_hook = &ExternalInstanceReleaseHook;
				if ( desc->pHelper && sq_isstring( name ) )
				{
					auto *handle = new HSQOBJECT;
					handle->_type = OT_INSTANCE;
					handle->_unVal.pInstance = pInstance;
					context->pInstance = desc->pHelper->BindOnRead( (HSCRIPT)handle, oldAddress, name._unVal.pString->_val );
					if ( context->pInstance )
						sq_addref( m_hVM, handle );
					else
						delete handle;
				}
				if ( !context->pInstance && sq_isstring( name ) )
				{
					const HSQOBJECT current = LookupObject( name._unVal.pString->_val, NULL, false );
					if ( sq_isinstance( current ) && current._unVal.pInstance->_class == pInstance->_class )
					{
						const auto *existing = static_cast<const InstanceContext_t *>( current._unVal.pInstance->_userpointer );
						if ( existing )
							context->pInstance = existing->pInstance;
					}
				}
			}
		}
#else
		unsigned i, n;
		if ( pClass._unVal.pClass )
		{
			pInstance = SQInstance::Create( _ss(m_hVM), pClass._unVal.pClass );

			n = m_pBuffer->GetUnsignedInt();
			for ( i = 0; i < n; i++ ) 
			{
				ReadObject(pInstance->_values[i]);
			}
			m_pBuffer->GetPtr(); // ignored in this path
			if ( pInstance->_class->_typetag
#ifdef TERROR
			     || GetTerrorMathTag( pInstance->_class )
#endif
			   )
			{
#ifdef TERROR
				if ( GetTerrorMathTag( pInstance->_class ) == TYPETAG_QANGLE )
				{
					const float pitch = m_pBuffer->GetFloat();
					const float yaw = m_pBuffer->GetFloat();
					const float roll = m_pBuffer->GetFloat();
					pInstance->_userpointer = new QAngle( pitch, yaw, roll );
					pInstance->_hook = &QAngleRelease;
				}
				else if ( GetTerrorMathTag( pInstance->_class ) == TYPETAG_QUATERNION )
				{
					const float x = m_pBuffer->GetFloat(), y = m_pBuffer->GetFloat();
					const float z = m_pBuffer->GetFloat(), w = m_pBuffer->GetFloat();
					pInstance->_userpointer = new Quaternion( x, y, z, w );
					pInstance->_hook = &QuaternionRelease;
				}
				else
#endif
				if (
#ifdef TERROR
				GetTerrorMathTag( pInstance->_class ) == TYPETAG_VECTOR
#else
				pInstance->_class->_typetag == TYPETAG_VECTOR
#endif
			   )
				{
					Vector *pValue = new Vector;
					pValue->x = m_pBuffer->GetFloat();
					pValue->y = m_pBuffer->GetFloat();
					pValue->z = m_pBuffer->GetFloat();
					pInstance->_userpointer = pValue;
				}
				else
				{
					InstanceContext_t *pContext = new InstanceContext_t;
					pContext->pInstance = NULL;
					ReadObject( pContext->name );
					pContext->pClassDesc = (ScriptClassDesc_t *)( pInstance->_class->_typetag );
					void *pOldInstance = m_pBuffer->GetPtr();
					if ( sq_isstring(pContext->name) )
					{
						char *pszName = pContext->name._unVal.pString->_val;
						if ( pContext->pClassDesc->pHelper )
						{
							HSQOBJECT *pInstanceHandle = new HSQOBJECT;
							pInstanceHandle->_type = OT_INSTANCE;
							pInstanceHandle->_unVal.pInstance = pInstance;
							pContext->pInstance = pContext->pClassDesc->pHelper->BindOnRead( (HSCRIPT)pInstanceHandle, pOldInstance, pszName );
							if ( pContext->pInstance )
							{
								SQ_VALIDATE_REF_COUNT( pInstance );
								pInstance->_uiRef++;
								sq_addref( m_hVM, pInstanceHandle );
								pInstance->_uiRef--;
								SQ_VALIDATE_REF_COUNT( pInstance );
							}
							else
							{
								delete pInstanceHandle;
							}
						}

						if ( !pContext->pInstance )
						{
							// Look for a match in the current root table
							HSQOBJECT hExistingObject = LookupObject( pszName, NULL, false );
							if ( sq_isinstance(hExistingObject) && hExistingObject._unVal.pInstance->_class == pInstance->_class )
							{
								delete pInstance;
								return hExistingObject._unVal.pInstance;	
							}

							pContext->pInstance = NULL;
						}
					}
					pInstance->_userpointer = pContext;
				}
			}
			else 
			{
				Verify( m_pBuffer->GetInt() == OT_USERPOINTER );
				pInstance->_userpointer = ReadUserPointer();
				Assert( pInstance->_userpointer == NULL );
			}

			MapPtr( pOld, pInstance );
		}
		else
		{
			MapPtr( pOld, NULL );
			n = m_pBuffer->GetUnsignedInt();
			for ( i = 0; i < n; i++ ) 
			{
				SQObjectPtr ignored;
				ReadObject(ignored);
			}
			void *pOldTypeTag = m_pBuffer->GetPtr(); // ignored in this path

			if ( pOldTypeTag )
			{
				if ( pOldTypeTag == TYPETAG_VECTOR
#ifdef TERROR
				     || pOldTypeTag == TYPETAG_QANGLE
#endif
				   )
				{
					m_pBuffer->GetFloat();
					m_pBuffer->GetFloat();
					m_pBuffer->GetFloat();
				}
#ifdef TERROR
				else if ( pOldTypeTag == TYPETAG_QUATERNION )
				{
					for ( int component = 0; component < 4; ++component ) m_pBuffer->GetFloat();
				}
#endif
				else
				{
					SQObjectPtr ignored;
					ReadObject( ignored );
					m_pBuffer->GetPtr();
				}
			}
			else 
			{
				Verify( m_pBuffer->GetInt() == OT_USERPOINTER );
				ReadUserPointer();
			}
			pInstance = NULL;
		}
#endif
		return pInstance;
	}

	//-------------------------------------------------------------
	//
	//-------------------------------------------------------------
	SQGenerator *ReadGenerator()
	{
		SQGenerator *pOld;
		SQGenerator *pGenerator;
		if ( !BeginRead( &pOld, &pGenerator ) )
		{
			return pGenerator;
		}

#ifdef VSCRIPT_SQUIRREL32
		// Map the placeholder before reading the closure, which can reference this generator.
		pGenerator = SQGenerator::Create( _ss( m_hVM ), NULL );
		MapPtr( pOld, pGenerator );
		if ( !m_pBuffer->GetInt() )
		{
			pGenerator->Kill();
			return pGenerator;
		}
		ReadObject( pGenerator->_closure );
		SQFunctionProto *function = pGenerator->_closure._unVal.pClosure->_function;
		SQVM::CallInfo &frame = pGenerator->_ci;
		frame._closure = pGenerator->_closure;
		frame._literals = function->_literals;
		frame._ip = function->_instructions + m_pBuffer->GetInt();
		frame._ncalls = m_pBuffer->GetInt();
		frame._root = m_pBuffer->GetInt();
		frame._etraps = m_pBuffer->GetInt();
		for ( SQInteger i = 0; i < frame._etraps; ++i )
		{
			const SQInteger size = m_pBuffer->GetInt();
			const SQInteger base = m_pBuffer->GetInt();
			SQInstruction *ip = function->_instructions + m_pBuffer->GetInt();
			const SQInteger target = m_pBuffer->GetInt();
			pGenerator->_etraps.push_back( SQExceptionTrap( size, base, ip, target ) );
		}
		pGenerator->_stack.resize( m_pBuffer->GetUnsignedInt() );
		for ( SQUnsignedInteger i = 0; i < pGenerator->_stack.size(); ++i )
			ReadObject( pGenerator->_stack[i] );
		pGenerator->_state = SQGenerator::eSuspended;
#else
		SQObjectPtr closure;
		ReadObject( closure );

		pGenerator = SQGenerator::Create( _ss(m_hVM), closure._unVal.pClosure );
		MapPtr( pOld, pGenerator );

		unsigned i, n;
		n = m_pBuffer->GetUnsignedInt();
		pGenerator->_stack.resize( n );
		for ( i = 0; i < n; i++ ) 
		{
			ReadObject(pGenerator->_stack[i]);
		}
		n = m_pBuffer->GetUnsignedInt();
		pGenerator->_vargsstack.resize( n );
		for ( i = 0; i < n; i++ ) 
		{
			ReadObject(pGenerator->_vargsstack[i]);
		}
#endif
		return pGenerator;
	}

	//-------------------------------------------------------------
	//
	//-------------------------------------------------------------
	SQClosure *ReadClosure()
	{
		SQClosure *pOld;
		SQClosure *pClosure;
		if ( !BeginRead( &pOld, &pClosure ) )
		{
			return pClosure;
		}

		SQObjectPtr proto;
		ReadObject( proto );
#ifdef VSCRIPT_SQUIRREL32
		if ( proto._type != OT_FUNCPROTO )
			return NULL;
		SQWeakRef *currentRoot = m_hVM->_roottable._unVal.pTable->GetWeakRef( OT_TABLE );
		pClosure = SQClosure::Create( _ss(m_hVM), proto._unVal.pFunctionProto, currentRoot );
		MapPtr( pOld, pClosure );
		SQObjectPtr env, root, base;
		ReadObject( env );
		ReadObject( root );
		ReadObject( base );
		if ( sq_isweakref( env ) )
		{
			pClosure->_env = env._unVal.pWeakRef;
			__ObjAddRef( pClosure->_env );
		}
		if ( sq_isweakref( root ) )
			pClosure->SetRoot( root._unVal.pWeakRef );
		if ( sq_isclass( base ) )
		{
			pClosure->_base = base._unVal.pClass;
			__ObjAddRef( pClosure->_base );
		}
		for ( SQInteger i = 0; i < pClosure->_function->_noutervalues; ++i )
			ReadObject( pClosure->_outervalues[i] );
		for ( SQInteger i = 0; i < pClosure->_function->_ndefaultparams; ++i )
			ReadObject( pClosure->_defaultparams[i] );
#else
		pClosure = SQClosure::Create( _ss(m_hVM), proto._unVal.pFunctionProto );
		MapPtr( pOld, pClosure );

		ReadObject( pClosure->_env );

		unsigned i, n;
		n = m_pBuffer->GetUnsignedInt();
		pClosure->_outervalues.resize( n );
		for ( i = 0; i < n; i++ ) 
		{
			ReadObject(pClosure->_outervalues[i]);
		}

		n = m_pBuffer->GetUnsignedInt();
		pClosure->_defaultparams.resize( n );
		for ( i = 0; i < n; i++ ) 
		{
			ReadObject(pClosure->_defaultparams[i]);
		}
#endif

		return pClosure;
	}

#ifdef VSCRIPT_SQUIRREL32
	SQOuter *ReadOuter()
	{
		SQOuter *old;
		SQOuter *outer;
		if ( !BeginRead( &old, &outer ) )
			return outer;
		outer = SQOuter::Create( _ss( m_hVM ), NULL );
		outer->_valptr = &outer->_value;
		MapPtr( old, outer );
		ReadObject( outer->_value );
		return outer;
	}
#endif

	//-------------------------------------------------------------
	//
	//-------------------------------------------------------------
	SQNativeClosure *ReadNativeClosure()
	{
		SQNativeClosure *pOld;
		SQNativeClosure *pClosure;
		if ( !BeginRead( &pOld, &pClosure ) )
		{
			return pClosure;
		}

		SQObjectPtr name;
		ReadObject( name );
		SQObjectPtr value;
		if ( m_hVM->_roottable._unVal.pTable->Get( name, value ) && sq_isnativeclosure(value) )
		{
			MapPtr( pOld, value._unVal.pNativeClosure );
			return value._unVal.pNativeClosure;
		}
		MapPtr( pOld, NULL );
		return NULL; // @TBD [4/15/2008 tom]
	}

	//-------------------------------------------------------------
	//
	//-------------------------------------------------------------
	SQUserData *ReadUserData()
	{
		m_pBuffer->GetPtr();
		return NULL; // @TBD [4/15/2008 tom]
	}

	//-------------------------------------------------------------
	//
	//-------------------------------------------------------------
	SQUserPointer *ReadUserPointer()
	{
		m_pBuffer->GetPtr();
		return NULL; // @TBD [4/15/2008 tom]
	}

	//-------------------------------------------------------------
	//
	//-------------------------------------------------------------
	static SQInteger SqReadFunc(SQUserPointer up,SQUserPointer data, SQInteger size)
 	{
 		CSquirrelVM *pThis = (CSquirrelVM *)up;
 		pThis->m_pBuffer->Get( data, size );
 		return size;
 	}
 
	//-------------------------------------------------------------
	//
	//-------------------------------------------------------------
	SQFunctionProto *ReadFuncProto()
	{
		SQFunctionProto *pOld;
		SQFunctionProto *pResult;
		if ( !BeginRead( &pOld, &pResult ) )
		{
			return pResult;
		}

		SQObjectPtr result;
		if ( !SQFunctionProto::Load( m_hVM, this, &SqReadFunc, result ) )
		{
			MapPtr( pOld, NULL );
			return NULL;
		}
		pResult = result._unVal.pFunctionProto;
		SQ_VALIDATE_REF_COUNT( pResult );
		pResult->_uiRef++;
		result.Null();
		pResult->_uiRef--;
		SQ_VALIDATE_REF_COUNT( pResult );
		MapPtr( pOld, pResult );
		return pResult;
	}

	//-------------------------------------------------------------
	//
	//-------------------------------------------------------------
	SQWeakRef *ReadWeakRef( )
	{
		SQObjectPtr obj;
		ReadObject( obj );
		if ( !ISREFCOUNTED( obj._type ) || !obj._unVal.pRefCounted )
		{
			return NULL;
		}

		// Need to up ref count if read order has weak ref loading first
		Assert( ISREFCOUNTED(obj._type) );
		SQRefCounted *pRefCounted = obj._unVal.pRefCounted;
		SQ_VALIDATE_REF_COUNT( pRefCounted );
		pRefCounted->_uiRef++;

		SQWeakRef *pResult = obj._unVal.pRefCounted->GetWeakRef( obj._type );

		obj.Null();
		pRefCounted->_uiRef--;
		SQ_VALIDATE_REF_COUNT( pRefCounted );

		return pResult;
	}

	//-------------------------------------------------------------
	//
	//-------------------------------------------------------------
	bool FindKeyForObject( const SQObjectPtr &table, void *p, SQObjectPtr &key )
	{
		SQTable *pTable = table._unVal.pTable;
		int len = pTable->_numofnodes;
		for(int i = 0; i < len; i++)
		{
			if ( pTable->_nodes[i].val._unVal.pUserPointer == p )
			{
				key = pTable->_nodes[i].key;
				return true;
			}
#ifndef VSCRIPT_SQUIRREL32
			if ( sq_istable( pTable->_nodes[i].val ) )
			{
				if ( FindKeyForObject( pTable->_nodes[i].val, p, key ) )
				{
					return true;
				}
			}
#endif
		}
		return false;
	}

	//-------------------------------------------------------------------------
	// 
	//-------------------------------------------------------------------------

	HSQUIRRELVM		m_hVM;
	HSQREMOTEDBG	m_hDbg;
	HSQOBJECT		m_hOnCreateScopeFunc;
	HSQOBJECT		m_hOnReleaseScopeFunc;
	HSQOBJECT		m_hClassVector;
#ifdef TERROR
	HSQOBJECT m_hClassQAngle;
	HSQOBJECT m_hClassQuaternion;
	friend SQInteger PushTerrorMath( HSQUIRRELVM, const char *, SQUserPointer, SQRELEASEHOOK );
#endif
	SQObjectPtr		m_ErrorString;
	uint64			m_iUniqueIdSerialNumber;
	float			m_TimeStartExecute = 0.0f;
	double			m_TotalPrecacheTime = 0.0;
	double			m_PrecacheTimeAtStart = 0.0;
#ifdef VSQUIRREL_TEST
	ConVar			developer;
#else
	ConVarRef		developer;
#endif

	CUtlHashFast<SQClass *, CUtlHashFastGenericHash> m_TypeMap;
	friend class CVSquirrelSerializer;

	// Serialization support
	CUtlBuffer *m_pBuffer;
	CUtlMap<void *, void *> m_PtrMap;
};

//-----------------------------------------------------------------------------
// 
//-----------------------------------------------------------------------------

#ifdef TERROR
static SQInteger PushTerrorMath( HSQUIRRELVM vm, const char *key, SQUserPointer value, SQRELEASEHOOK hook )
{
	const SQInteger top = sq_gettop( vm );
	CSquirrelVM *owner = CSquirrelVM::GetOwner( vm );
	sq_pushobject( vm, !strcmp( key, "__TerrorQAngle" ) ? owner->m_hClassQAngle :
		!strcmp( key, "__TerrorQuaternion" ) ? owner->m_hClassQuaternion : owner->m_hClassVector );
	if ( SQ_FAILED( sq_createinstance( vm, -1 ) ) )
	{
		if ( hook ) hook( value, 0 );
		sq_settop( vm, top );
		return sq_throwerror( vm, "Native math class is unavailable" );
	}
	sq_setinstanceup( vm, -1, value );
	if ( hook ) sq_setreleasehook( vm, -1, hook );
	sq_remove( vm, -2 );
	return 1;
}
#endif

IScriptVM *ScriptCreateSquirrelVM()
{
	return new CSquirrelVM;
}

void ScriptDestroySquirrelVM( IScriptVM *pVM )
{
	CSquirrelVM *pSquirrelVM = assert_cast<CSquirrelVM *>( pVM );
	delete pSquirrelVM;
}

//-----------------------------------------------------------------------------
//-----------------------------------------------------------------------------
// 
//-----------------------------------------------------------------------------
//-----------------------------------------------------------------------------

#ifdef VSQUIRREL_TEST

#include "fasttimer.h"

CSquirrelVM g_SquirrelVM;
IScriptVM *g_pScriptVM = &g_SquirrelVM;


//-----------------------------------------------------------------------------
// 
//-----------------------------------------------------------------------------

//-----------------------------------------------------------------------------
// 
//-----------------------------------------------------------------------------

#include <time.h>
#include "fasttimer.h"

static void FromScript_AddBehavior( const char *pBehaviorName, HSCRIPT hTable )
{
	ScriptVariant_t		KeyVariant, ValueVariant;

	Msg( "Behavior: %s\n", pBehaviorName );

	int nInterator = 0;
	int index =	g_pScriptVM->GetNumTableEntries( hTable );
	for( int i = 0; i < index; i++ )
	{
		nInterator = g_pScriptVM->GetKeyValue( hTable, nInterator, &KeyVariant, &ValueVariant );

		Msg( "   %d: %s / %s\n", i, KeyVariant.m_pszString, ValueVariant.m_pszString );

		g_pScriptVM->ReleaseValue( KeyVariant );
		g_pScriptVM->ReleaseValue( ValueVariant );
	}
}

static ScriptVariant_t TestReturn( )
{
	return ScriptVariant_t("test");
}

static Vector MyVectorAdd( Vector A, Vector B )
{
	return A + B;
}

void TestOutput( const char *pszText )
{
	Msg( "%s\n", pszText );
}

bool TestError( const char *pszText )
{
	Msg( "%s\n", pszText );

	return true;
}


class CMyClass
{
public:
	bool Foo( int );
	void Bar( HSCRIPT TableA, HSCRIPT TableB );
	float FooBar( int, const char * );
	float OverlyTechnicalName( bool );
};

bool CMyClass::Foo( int test  )
{
	return true;
}

void CMyClass::Bar( HSCRIPT TableA, HSCRIPT TableB )
{
	ScriptVariant_t MyValue;

	//	g_pScriptVM->CreateTable( MyTable );

	MyValue = 10;
	g_pScriptVM->SetValue( TableA, "1", MyValue );
	MyValue = 20;
	g_pScriptVM->SetValue( TableA, "2", MyValue );
	MyValue = 30;
	g_pScriptVM->SetValue( TableA, "3", MyValue );

	MyValue = 100;
	g_pScriptVM->SetValue( TableB, "1", MyValue );
	MyValue = 200;
	g_pScriptVM->SetValue( TableB, "2", MyValue );
	MyValue = 300;
	g_pScriptVM->SetValue( TableB, "3", MyValue );

	//	return MyTable;
}

float CMyClass::FooBar( int test1, const char *test2 )
{
	return 2.34f;
}

float CMyClass::OverlyTechnicalName( bool test )
{
	return 4.56f;
}

BEGIN_SCRIPTDESC_ROOT_NAMED( CMyClass , "CMyClass", SCRIPT_SINGLETON "" )
DEFINE_SCRIPTFUNC( Foo, "" )
DEFINE_SCRIPTFUNC( Bar, "" )
DEFINE_SCRIPTFUNC( FooBar, "" )
DEFINE_SCRIPTFUNC_NAMED( OverlyTechnicalName, "SimpleMemberName", "" )
END_SCRIPTDESC();

class CMyDerivedClass : public CMyClass
{
public:
	float DerivedFunc() const;
};

BEGIN_SCRIPTDESC( CMyDerivedClass, CMyClass, SCRIPT_SINGLETON "" )
DEFINE_SCRIPTFUNC( DerivedFunc, "" )
END_SCRIPTDESC();

float CMyDerivedClass::DerivedFunc() const
{
	return 8.91f;
}

CMyDerivedClass derivedInstance;

void AnotherFunction()
{
	// Manual class exposure
	g_pScriptVM->RegisterClass( GetScriptDescForClass( CMyClass ) );

	// Auto registration by instance
	g_pScriptVM->RegisterInstance( &derivedInstance, "theInstance" );
}

int main( int argc, const char **argv)
{
	if ( argc < 2 )
	{
		printf( "No script specified" );
		return 1;
	}
	g_pScriptVM->Init();

	g_pScriptVM->SetOutputCallback( TestOutput );

	AnotherFunction();

	CCycleCount count;
	count.Sample();
	RandomSeed( time( NULL ) ^ count.GetMicroseconds() );
	ScriptRegisterFunction( g_pScriptVM, RandomFloat, "" );
	ScriptRegisterFunction( g_pScriptVM, RandomInt, "" );

	ScriptRegisterFunction( g_pScriptVM, FromScript_AddBehavior, "" );
	ScriptRegisterFunction( g_pScriptVM, MyVectorAdd, "" );
	ScriptRegisterFunction( g_pScriptVM, TestReturn, "" );

	if ( argc == 3 && *argv[2] == 'd' )
	{
		g_pScriptVM->ConnectDebugger();
	}

	int key;
	CScriptScope scope;
	scope.Init( "TestScope" );
	do 
	{
		const char *pszScript = argv[1];
		FILE *hFile = fopen( pszScript, "rb" );
		if ( !hFile )
		{
			printf( "\"%s\" not found.\n", pszScript );
			return 1;
		}

		int nFileLen = _filelength( _fileno( hFile ) );
		char *pBuf = new char[nFileLen + 1];
		fread( pBuf, 1, nFileLen, hFile );
		pBuf[nFileLen] = 0;
		fclose( hFile );

		if (1)
		{
			printf( "Executing script \"%s\"\n----------------------------------------\n", pszScript );
			HSCRIPT hScript = g_pScriptVM->CompileScript( pBuf, ( strrchr( pszScript, '\\' ) ? strrchr( pszScript, '\\' ) + 1 : pszScript ) );
			if ( hScript )
			{
				ScriptVariant_t	Table;

				if ( scope.Run( hScript ) != SCRIPT_ERROR )
				{
					printf( "----------------------------------------\n" );
					printf("Script complete.  Press q to exit, r to reset the scope, m to dump memory usage, enter to run again.\n");
				}
				else
				{
					printf( "----------------------------------------\n" );
					printf("Script execution error.  Press q to exit, r to reset the scope, m to dump memory usage, enter to run again.\n");
				}
				g_pScriptVM->ReleaseScript( hScript );
			}
			else
			{
				printf( "----------------------------------------\n" );
				printf("Script failed to compile.  Press q to exit, r to reset the scope, m to dump memory usage, enter to run again.\n");
			}
		}
		key = _getch(); // Keypress before exit
		if ( key == 'm' )
		{
			Msg( "%d\n", g_pMemAlloc->GetSize( NULL ) );
		}
		if ( key == 'r' )
		{
			scope.Term();
			scope.Init( "TestScope" );
		}
		delete pBuf;
	} while ( key != 'q' );

	scope.Term();
	g_pScriptVM->DisconnectDebugger();

	g_pScriptVM->Shutdown();
	return 0;
}

#endif
