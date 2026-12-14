#pragma once

class Vector;
#ifdef CLIENT_DLL
class C_BaseEntity;
#else
class CBaseEntity;
#endif

//-----------------------------------------------------------------------------
// Active water volumes
//-----------------------------------------------------------------------------
int DynamicWaterCount();
bool DynamicWaterBounds( int index, Vector &mins, Vector &maxs );

//-----------------------------------------------------------------------------
// Shared deterministic surface and immersion queries
//-----------------------------------------------------------------------------
bool DynamicWaterSample( const Vector &pos, float time, float &height, Vector &velocity, Vector &normal );
bool DynamicWaterSampleBody( int index, const Vector &pos, float time, float &height, Vector &velocity, Vector &normal );
bool DynamicWaterContents( const Vector &pos, float time, Vector *velocity = nullptr );
bool DynamicWaterBodyContents( int index, const Vector &pos, float time );
bool DynamicWaterTraceSurface( const Vector &start, const Vector &end, Vector &hit, Vector &normal );
float DynamicWaterPlayerSinkSpeed( const Vector &pos );
// Negative means ordinary ground or no floating support. Otherwise the
// fraction of normal wading resistance, based on actual depth above the deck.
#ifdef CLIENT_DLL
float DynamicWaterSupportWadeFraction( C_BaseEntity *ground, const Vector &feet, float time );
#else
float DynamicWaterSupportWadeFraction( CBaseEntity *ground, const Vector &feet, float time );
#endif

// Local disturbance intensity, including distance and decay over time.
float DynamicWaterDisturbance( const Vector &pos, float time );

#ifdef CLIENT_DLL
// Render-only cache; collision and movement always use the exact shared queries.
void DynamicWaterPrepareRenderSurface( int index, int expectedVertices );
bool DynamicWaterSampleRenderSurface( int index, const Vector &pos, float time,
    float &height, Vector &velocity, Vector &normal );
bool DynamicWaterRenderBounds( int index, Vector &mins, Vector &maxs );
// Hammer-authored surface texture projection.
void DynamicWaterTextureUV( int index, const Vector &pos, float &u, float &v );
#else
// Server-authoritative interactions from movement, projectiles and physics.
void DynamicWaterImpulse( const Vector &pos, float strength );
void DynamicWaterEnvironmentImpact( const Vector &pos, float strength, float reach, bool splash = false );
#endif
