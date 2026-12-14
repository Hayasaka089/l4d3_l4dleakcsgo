//========= Copyright © 1996-2005, Valve Corporation, All rights reserved. ============//
//
// Purpose: 
//
// $Workfile:     $
// $Date:         $
// $NoKeywords: $
//=============================================================================//
#include "cbase.h"
#include "c_basetempentity.h"
#include "iefx.h"
#include "fx.h"
#include "tier0/vprof.h"
#ifdef TERROR
#include "terror/terrorshared.h"
#include "materialsystem/imaterialsystem.h"
#include "materialsystem/imesh.h"
#include "igamesystem.h"
#include "materialsystem/MaterialSystemUtil.h"
#include "materialsystem/itexture.h"
#include "materialsystem/imaterialvar.h"
#include "materialsystem/imaterialsystemhardwareconfig.h"
#include "vtf/vtf.h"
#include "renderparm.h"
#include "texture_group_names.h"
#include "cdll_client_int.h"
#include "c_impact_effects.h"
#include "c_te_effect_dispatch.h"
#include "filesystem.h"
#include "tier1/KeyValues.h"
#endif


// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

//-----------------------------------------------------------------------------
// Purpose: Footprint Decal TE
//-----------------------------------------------------------------------------

#ifdef TERROR
static ConVar r_dynamic_surface_footprints( "r_dynamic_surface_footprints", "1", FCVAR_ARCHIVE,
	"Draw fading boot prints on map-authored dynamic ground." );


static ConVar r_dynamic_terrain_relief( "r_dynamic_terrain_relief", "1", FCVAR_ARCHIVE, "Enable dynamic terrain heightfield rendering." );
static ConVar r_dynamic_terrain_contacts( "r_dynamic_terrain_contacts", "1", FCVAR_ARCHIVE, "Render force-driven terrain contacts." );
static ConVar r_dynamic_terrain_span( "r_dynamic_terrain_span", "1024", FCVAR_ARCHIVE, "World units covered by the local heightfield.", true, 256, true, 2048 );
static ConVar r_dynamic_terrain_update_rate( "r_dynamic_terrain_update_rate", "8", FCVAR_ARCHIVE, "Maximum heightfield updates per second.", true, 2, true, 30 );
static ConVar r_dynamic_terrain_depth_scale( "r_dynamic_terrain_depth_scale", "1", FCVAR_ARCHIVE, "Multiply terrain depression depth.", true, 0, true, 3 );
static ConVar r_dynamic_terrain_recovery_scale( "r_dynamic_terrain_recovery_scale", "1", FCVAR_ARCHIVE, "Multiply terrain recovery time.", true, 0.1f, true, 10 );
static ConVar r_dynamic_terrain_max_marks( "r_dynamic_terrain_max_marks", "4096", FCVAR_ARCHIVE, "Maximum persistent terrain contacts.", true, 64, true, 8192 );

static ConVar r_dynamic_terrain_mark_overlay( "r_dynamic_terrain_mark_overlay", "0", FCVAR_ARCHIVE, "Retain visible material markings alongside terrain relief (debug)." );
static int s_nTerrainReceived, s_nTerrainRejected, s_nTerrainTexels;
static ConVar r_dynamic_terrain_resolution( "r_dynamic_terrain_resolution", "1024", FCVAR_ARCHIVE, "512 for older GPUs, 1024 for detailed prints (next map)." );
static int TERRAIN_ATLAS_SIZE = 1024;
static ConVar r_dynamic_terrain_sink( "r_dynamic_terrain_sink", "1", FCVAR_ARCHIVE, "Visual sinking on soft ground." );
static const float TERRAIN_HEIGHT_RANGE = 16.0f;

class CTerrainHeightRegenerator : public ITextureRegenerator
{
public:
	CUtlVector<unsigned char> pixels;
	void RegenerateTextureBits( ITexture *, IVTFTexture *vtf, Rect_t * ) override
	{
		if ( vtf->Width() != TERRAIN_ATLAS_SIZE || vtf->Height() != TERRAIN_ATLAS_SIZE ||
		     ( vtf->Format() != IMAGE_FORMAT_RGBA8888 && vtf->Format() != IMAGE_FORMAT_BGRA8888 ) )
			return;
		unsigned char *dst = vtf->ImageData( 0, 0, 0 );
		const int bytes = TERRAIN_ATLAS_SIZE * TERRAIN_ATLAS_SIZE * 4;
		if ( pixels.Count() != bytes )
			V_memset( dst, 0, bytes );
		else if ( vtf->Format() == IMAGE_FORMAT_RGBA8888 )
			V_memcpy( dst, pixels.Base(), bytes );
		else
		{
			// DX9 selects BGRA8888 for 8-bit alpha procedural textures.
			const unsigned char *src = pixels.Base();
			for ( int i = 0; i < bytes; i += 4 )
			{
				dst[i] = src[i+2];
				dst[i+1] = src[i+1];
				dst[i+2] = src[i];
				dst[i+3] = src[i+3];
			}
		}
	}
	void Release() override {} // Owned by the terrain game system.
};

static float TerrainSmooth( float a, float b, float x )
{
	const float t = clamp( ( x - a ) / ( b - a ), 0.0f, 1.0f );
	return t * t * ( 3.0f - 2.0f * t );
}


// Deterministic low-frequency breakup in fixed world coordinates.
static float TerrainGrain( float x, float y )
{
	return sinf( x * .81f + y * .47f ) * sinf( y * .69f - x * .33f ) * .55f
		+ sinf( x * 1.77f - y * 1.21f ) * .25f;
}
static float TerrainSoftMin( float a, float b, float k )
{
	const float h = MAX( k - fabsf( a-b ), 0.0f ) / k;
	return MIN( a,b ) - h*h*k*.25f;
}

struct TerrainFootprint_t
{
	Vector center;
	Vector forward;
	Vector side;
	float expires;
	float created;
	Vector normal;
	float depth, rim, compaction;
	float gait;
	int style;
	Color color;
	bool mirrored;
	bool useRelief;
	int impactKind; // -1 for a boot print
};

class CTerrainFootprints : public CAutoGameSystem
{
public:
	CTerrainFootprints() : CAutoGameSystem( "TerrainFootprints" ), span( 0 ), nextUpdate( 0 ), ready( false ), fixedAtlas( false ), configRead( false ), authoredSpan( 0 ), dirty( true ), nextRecovery( 0 ) { origin.Init(); authoredOrigin.Init(); }
	void LevelShutdownPreEntity() override { Reset(); }
	void Shutdown() override { Reset(); }
	void Reset()
	{
		prints.Purge();
		s_nTerrainReceived = s_nTerrainRejected = s_nTerrainTexels = 0;
		if ( texture.IsValid() )
		{
			texture->SetTextureRegenerator( NULL );
			texture.Shutdown( true );
		}
		regen.pixels.Purge();
		ready = false;
		fixedAtlas = configRead = false;
		authoredSpan = span = 0;
		nextUpdate = 0;
		dirty = true; nextRecovery = 0;
	}
	void Prune()
	{
		// Stable compaction preserves chronological order for prediction and merging.
		int live = 0;
		for ( int i = 0; i < prints.Count(); ++i )
		{
			if ( prints[i].expires <= gpGlobals->curtime ) continue;
			if ( i != live ) prints[live] = prints[i];
			++live;
		}
		if ( live < prints.Count() )
		{
			prints.RemoveMultipleFromTail( prints.Count() - live );
			dirty = true;
		}
	}
	void ReadMapAtlas()
	{
		if ( configRead || !engine->IsInGame() ) return;
		configRead = true;
		char map[128], path[256];
		Q_FileBase( engine->GetLevelName(), map, sizeof(map) );
		Q_snprintf( path, sizeof(path), "scripts/dynamic_surfaces/%s.txt", map );
		KeyValues *kv = new KeyValues( "DynamicSurfaceMap" );
		if ( kv->LoadFromFile( filesystem, path, "GAME" ) )
		{
			KeyValues *atlas = kv->FindKey( "atlas" );
			if ( atlas )
			{
				float x=0,y=0,z=0;
				const float size = atlas->GetFloat( "span", 0 );
				if ( size >= 256 && size <= 4096 &&
				     sscanf( atlas->GetString( "origin", "" ), "%f %f %f", &x,&y,&z ) == 3 &&
				     IsFinite(x) && IsFinite(y) && IsFinite(z) )
				{
					authoredOrigin.Init(x,y,z); authoredSpan=size; fixedAtlas=true;
				}
			}
		}
		kv->deleteThis();
	}
	bool Covers( const Vector &p ) const
	{
		return ready && p.x >= origin.x+2 && p.y >= origin.y+2 &&
			p.x <= origin.x+span-2 && p.y <= origin.y+span-2 && fabsf(p.z-origin.z)<250;
	}
	void Rebuild( const Vector &eye, float newSpan )
	{
		span = newSpan;
		const float cell = span / TERRAIN_ATLAS_SIZE;
		const float snap = cell * 32;
		if ( fixedAtlas ) origin = authoredOrigin;
		else origin.Init( floorf( ( eye.x - span * .5f ) / snap ) * snap,
		             floorf( ( eye.y - span * .5f ) / snap ) * snap,
		             floorf( eye.z / 64.0f ) * 64.0f );
		const int bytes = TERRAIN_ATLAS_SIZE * TERRAIN_ATLAS_SIZE * 4;
		regen.pixels.SetCount( bytes );
		V_memset( regen.pixels.Base(), 0, bytes );
		s_nTerrainTexels = 0;
		nextRecovery = gpGlobals->curtime + 3600.0f;
		// R is signed depression/rim, G elevation, B compaction, A coverage.
		// All channels are premultiplied by A for safe bilinear filtering.
		// Reconstruct from persistent world-space contacts, so camera scrolling never
		// erases trails. Overlapping contacts compact the same cell rather than stack quads.
		for ( int i = 0; i < prints.Count(); ++i )
		{
			const TerrainFootprint_t &p = prints[i];
			if ( fabsf( p.center.z - origin.z ) >= 256.0f || p.depth <= 0 || !p.useRelief ||
			     ( p.impactKind < 0 ? !r_dynamic_surface_footprints.GetBool() : !r_dynamic_terrain_contacts.GetBool() ) )
				continue;
			const float recovery = clamp( ( p.expires - gpGlobals->curtime ) / MAX( p.expires - p.created, 0.01f ), 0.0f, 1.0f );
			const float strength = TerrainSmooth( 0, 0.35f, recovery );
			nextRecovery=MIN(nextRecovery,recovery<.35f ? gpGlobals->curtime+1.0f : p.expires-(p.expires-p.created)*.35f);
			const float len = MAX( p.forward.Length2D(), .25f );
			const float width = MAX( p.side.Length2D(), .25f );
			const float radiusX = ( fabsf(p.forward.x) + fabsf(p.side.x) ) * 1.5f + 1;
			const float radiusY = ( fabsf(p.forward.y) + fabsf(p.side.y) ) * 1.5f + 1;
			const int x0 = MAX( 0, (int)floorf( ( p.center.x - radiusX - origin.x ) / cell ) );
			const int y0 = MAX( 0, (int)floorf( ( p.center.y - radiusY - origin.y ) / cell ) );
			const int x1 = MIN( TERRAIN_ATLAS_SIZE - 1, (int)ceilf( ( p.center.x + radiusX - origin.x ) / cell ) );
			const int y1 = MIN( TERRAIN_ATLAS_SIZE - 1, (int)ceilf( ( p.center.y + radiusY - origin.y ) / cell ) );
			for ( int y = y0; y <= y1; ++y )
			for ( int x = x0; x <= x1; ++x )
			{
				const Vector offset( origin.x + ( x + .5f ) * cell - p.center.x,
				                     origin.y + ( y + .5f ) * cell - p.center.y, 0 );
				const float u = DotProduct( offset, p.forward ) / ( len * len );
				const float v = DotProduct( offset, p.side ) / ( width * width );
				float r, core=.25f, edge=1.0f, rimWeight=1.0f;
				if ( p.impactKind < 0 )
				{
					const float sideShift = p.mirrored ? -.10f : .10f;
					const float toe = sqrtf( Square((u-.34f)/.68f) + Square((v-sideShift)/.86f) );
					const float heel = sqrtf( Square((u+.57f)/.43f) + Square((v+sideShift*.3f)/.67f) );
					const float arch = sqrtf( Square((u+.06f)/.60f) + Square((v-sideShift)/.51f) );
					r = TerrainSoftMin( TerrainSoftMin(toe,heel,.25f),arch,.25f );
					core=.35f; edge=1.0f; rimWeight=.45f;
						if (p.gait > .1f) { const float trail = sqrtf(Square((u+.70f)/.55f)+Square(v/.55f)); r=TerrainSoftMin(r,trail+(1.0f-p.gait)*.55f,.20f); }
				}
				else if ( p.impactKind == DYNAMIC_TERRAIN_BULLET )
				{
					r=sqrtf(u*u+v*v); core=0; rimWeight=0;
				}
				else if ( p.impactKind == DYNAMIC_TERRAIN_SCRAPE || p.impactKind == DYNAMIC_TERRAIN_MOVEMENT )
				{
					const float end = MAX( fabsf(u)-.57f,0.0f )/.43f;
					r=sqrtf(end*end+v*v); core=.20f; rimWeight=.15f;
				}
				else if ( p.impactKind == DYNAMIC_TERRAIN_PRESSURE || p.impactKind == DYNAMIC_TERRAIN_COLLISION )
				{
					// Broad soft contact, not a series of sharp ring-shaped holes.
					r=.65f*sqrtf(u*u+v*v)+.35f*MAX(fabsf(u),fabsf(v));
					core=.05f; edge=1.10f; rimWeight=.08f;
				}
				else
				{
					r=sqrtf(u*u+v*v); core=.07f; edge=1.05f; rimWeight=.35f;
				}
				// Grain magnitude is bounded by .8, so even the strongest inward warp cannot reach these pixels.
				if ( r * .887f >= edge + .28f ) continue;
				const float grain = TerrainGrain( p.center.x+offset.x, p.center.y+offset.y );
				r *= 1.0f + grain * (p.impactKind == DYNAMIC_TERRAIN_BULLET ? .06f : .14f);
				if ( r >= edge+.28f ) continue;
				const float inside = 1.0f - TerrainSmooth( core,edge,r );
				const float lip = TerrainSmooth( edge-.14f,edge+.04f,r ) * (1.0f-TerrainSmooth(edge+.04f,edge+.28f,r));
				const float h = ( -inside*p.depth*(.80f+.20f*p.compaction)*(1.0f+grain*.12f) +
					lip*p.depth*MIN(p.rim,.18f)*rimWeight*(.65f+grain*.4f) ) * strength;
				const float coverage = 1.0f - TerrainSmooth( edge+.10f,edge+.28f,r );
				const float surfaceZ = p.center.z - .35f * p.normal.z - ( p.normal.x * offset.x + p.normal.y * offset.y ) / MAX( p.normal.z, .7f );
				const float elevation = clamp( ( surfaceZ - origin.z + 256.0f ) / 512.0f, 0.0f, 1.0f );
				unsigned char *pixel = regen.pixels.Base() + ( y * TERRAIN_ATLAS_SIZE + x ) * 4;
				// Keep distinct height layers from collapsing into a single XY depression.
				if ( pixel[3] )
				{
					const float oldZ = origin.z - 256.0f + ( (float)pixel[1] / pixel[3] ) * 512.0f;
					if ( fabsf( oldZ - surfaceZ ) > 5.0f && fabsf( oldZ - origin.z ) < fabsf( surfaceZ - origin.z ) )
						continue;
					if ( fabsf( oldZ - surfaceZ ) <= 5.0f )
					{
						const float oldH = ( (float)pixel[0] / pixel[3] * 2.0f - 1.0f ) * TERRAIN_HEIGHT_RANGE;
						// A depression always wins against a neighboring raised rim.
						if ( (oldH < 0 && oldH <= h) || (oldH >= 0 && h >= 0 && oldH >= h) )
							continue;
					}
				}
				const int alpha = clamp( (int)( coverage * 255.0f + .5f ), 0, 255 );
				if ( alpha < 4 )
					continue;
				if ( !pixel[3] ) ++s_nTerrainTexels;
				pixel[0] = (unsigned char)( clamp( h / TERRAIN_HEIGHT_RANGE * .5f + .5f, 0.0f, 1.0f ) * alpha + .5f );
				pixel[1] = (unsigned char)( elevation * alpha + .5f );
				pixel[2] = (unsigned char)( inside * p.compaction * strength * alpha + .5f );
				pixel[3] = (unsigned char)alpha;
			}
		}
		if ( !texture.IsValid() )
		{
			texture.InitProceduralTexture( "_terror_dynamic_terrain_height", TEXTURE_GROUP_OTHER,
				TERRAIN_ATLAS_SIZE, TERRAIN_ATLAS_SIZE, IMAGE_FORMAT_BGRA8888,
				TEXTUREFLAGS_CLAMPS | TEXTUREFLAGS_CLAMPT | TEXTUREFLAGS_NOMIP | TEXTUREFLAGS_NOLOD |
				TEXTUREFLAGS_EIGHTBITALPHA | TEXTUREFLAGS_NODEBUGOVERRIDE | TEXTUREFLAGS_SINGLECOPY | TEXTUREFLAGS_SKIP_INITIAL_DOWNLOAD );
			if ( !texture.IsValid() || texture->IsError() )
				return;
			texture->SetTextureRegenerator( &regen );
		}
		if ( !texture.IsValid() || texture->IsError() )
		{
			ready = false;
			return;
		}
		if ( s_nTerrainTexels > 0 ) texture->Download();
		dirty=false;
		ready = s_nTerrainTexels > 0;
		nextUpdate = gpGlobals->curtime + 1.0f / r_dynamic_terrain_update_rate.GetFloat();
	}
	CUtlVector<TerrainFootprint_t> prints;
	CTerrainHeightRegenerator regen;
	CTextureReference texture;
	Vector origin;
	float span, nextUpdate;
	bool ready, fixedAtlas, configRead;
	Vector authoredOrigin;
	float authoredSpan;
	bool dirty;
	float nextRecovery;
};

static CTerrainFootprints s_TerrainFootprints;

// Render-only soft-ground offset. Sample on the main drawing path, never in
// threaded SetupBones or physics callbacks. Cache by entity handle and time.
float DynamicSurface_RenderSink(C_BaseAnimating *ent, bool ragdoll)
{
	if (!ent || !r_dynamic_terrain_sink.GetBool() || !r_dynamic_terrain_relief.GetBool() || !engine->IsInGame()) return 0;
	if (!ragdoll && (!ent->IsPlayer() || !ent->IsAlive() || !(ent->GetFlags()&FL_ONGROUND) || ent->GetMoveType()!=MOVETYPE_WALK)) return 0;
	struct SinkState { const C_BaseAnimating *owner; unsigned int handle; float value,target,next,last; };
	static SinkState cache[512];
	const unsigned int handle=ent->GetRefEHandle().ToInt();
	SinkState &s=cache[((size_t)ent>>4)&511];
	const float now=gpGlobals->curtime;
	if (s.owner!=ent || s.handle!=handle || now<s.last || now-s.last>1.0f) { s.owner=ent; s.handle=handle; s.value=s.target=0; s.next=now; s.last=now; }
	if (now>=s.next)
	{
		s.next=now+.12f;
		Vector pos=ent->GetAbsOrigin();
		if(ragdoll) { Vector mins,maxs; ent->GetRenderBoundsWorldspace(mins,maxs); pos=(mins+maxs)*.5f; pos.z=mins.z+5.0f; }
		trace_t tr;
		UTIL_TraceLine(pos+Vector(0,0,10),pos-Vector(0,0,8),MASK_SOLID_BRUSHONLY,ent,COLLISION_GROUP_NONE,&tr);
		s.target=0;
		DynamicSurfaceSample_t profile;
		if(tr.DidHitWorld()&&!tr.startsolid&&tr.plane.normal.z>=.7f&&fabsf(pos.z-tr.endpos.z)<=8&&DynamicSurface_GetSample(tr.surface.surfaceProps,tr.endpos,profile))
		{
			extern float DynamicSurface_GetVisualSink(const DynamicSurfaceSample_t &,bool);
			s.target=DynamicSurface_GetVisualSink(profile,ragdoll);
		}
	}
	const float dt=clamp(now-s.last,0.0f,.1f); s.last=now;
	s.value=Approach(s.target,s.value,(s.target>s.value?8.0f:14.0f)*dt);
	return s.value;
}

void PrepareDynamicTerrainForView( const Vector &viewOrigin )
{
	CTerrainFootprints &terrain = s_TerrainFootprints;
	terrain.Prune();
	terrain.ReadMapAtlas();
	if (terrain.prints.Count()==0) { terrain.ready=false; terrain.dirty=true; }
	if (!terrain.texture.IsValid()) TERRAIN_ATLAS_SIZE=r_dynamic_terrain_resolution.GetInt()<=512 ? 512 : 1024;
	const bool enabled = ( r_dynamic_surface_footprints.GetBool() || r_dynamic_terrain_contacts.GetBool() ) && r_dynamic_terrain_relief.GetBool() &&
		( g_pMaterialSystemHardwareConfig->GetDXSupportLevel() >= 95 ) && terrain.prints.Count() > 0;
	if ( enabled )
	{
		const float span = terrain.fixedAtlas ? terrain.authoredSpan : r_dynamic_terrain_span.GetFloat();
		const Vector center = terrain.origin + Vector( terrain.span * .5f, terrain.span * .5f, 0 );
		if ( terrain.span != span || (gpGlobals->curtime >= terrain.nextUpdate && (terrain.dirty || gpGlobals->curtime >= terrain.nextRecovery)) ||
		     (!terrain.fixedAtlas && (fabsf( viewOrigin.x - center.x ) > span * .25f || fabsf( viewOrigin.y - center.y ) > span * .25f ||
		     fabsf( viewOrigin.z - terrain.origin.z ) > 96)) )
			terrain.Rebuild( viewOrigin, span );
	}
	CMatRenderContextPtr context( materials );
	context->SetVectorRenderingParameter( VECTOR_RENDERPARM_TERROR_TERRAIN_ORIGIN, terrain.origin );
	context->SetFloatRenderingParameter( FLOAT_RENDERPARM_TERROR_TERRAIN_INVSPAN, enabled && terrain.ready ? 1.0f / terrain.span : 0.0f );
}

CON_COMMAND( r_dynamic_terrain_clear, "Clear dynamic terrain depressions." )
{
	s_TerrainFootprints.prints.RemoveAll();
	s_TerrainFootprints.nextUpdate = 0;
	s_TerrainFootprints.dirty=true;
}


void AddDynamicTerrainFootprint( const Vector &origin, Vector forward, int style, int recovery )
{
	if ( !r_dynamic_surface_footprints.GetBool() || style < 0 || style >= DYNAMIC_SURFACE_FOOTPRINT_COUNT )
		return;

	trace_t trace;
	UTIL_TraceLine( origin + Vector( 0, 0, 3 ), origin - Vector( 0, 0, 5 ),
		MASK_SOLID_BRUSHONLY, NULL, COLLISION_GROUP_NONE, &trace );
	if ( !trace.DidHitWorld() || trace.startsolid || trace.plane.normal.z < 0.7f )
		return;

	const float gait=TerrainSmooth(110.0f,300.0f,clamp((forward.Length()-1.0f)*128.0f,0.0f,450.0f));
	forward -= trace.plane.normal * DotProduct( forward, trace.plane.normal );
	if ( VectorNormalize( forward ) < 0.01f )
		return;

	const Color colors[] = { Color( 61, 88, 120, 210 ), Color( 57, 39, 23, 205 ),
		Color( 34, 22, 15, 235 ), Color( 50, 45, 39, 140 ) };
	const float scales[] = { 1.00f, 0.95f, 1.10f, 0.87f };
	const int surface = style / 2;
	TerrainFootprint_t print;
	print.center = trace.endpos + trace.plane.normal * 0.35f;
	print.forward = forward * ( 7.0f * scales[surface] );
	CrossProduct( trace.plane.normal, forward, print.side );
	print.side *= 3.3f * scales[surface];
	DynamicSurfaceSample_t profile;
	const bool configured = DynamicSurface_GetSample( trace.surface.surfaceProps, trace.endpos, profile );
	print.normal = trace.plane.normal;
	print.depth = clamp( ( configured ? profile.m_flFootprintDepth : 2.0f ) * r_dynamic_terrain_depth_scale.GetFloat(), 0.0f, 12.0f );
	print.gait=gait;
	print.depth *= .72f+.28f*gait;
	print.rim = configured ? MIN(profile.m_flFootprintRim,.10f) : .08f;
	print.compaction = configured ? profile.m_flFootprintCompaction : .7f;
	print.useRelief = false;
	// The impact material, rather than the surfaceprop name, owns shader opt-in.
	Vector lighting, baseColor;
	IMaterial *groundMaterial = engine->TraceLineMaterialAndLighting( trace.endpos + Vector( 0, 0, 4 ), trace.endpos - Vector( 0, 0, 8 ), lighting, baseColor );
	if ( groundMaterial && !groundMaterial->IsErrorMaterial() )
	{
		bool found = false;
		IMaterialVar *relief = groundMaterial->FindVar( "$dynamicterrain", &found, false );
		if ( found && relief && relief->GetFloatValue() > 0 && print.depth > 0 ) print.useRelief = true;
	}
	if ( configured )
	{
		print.forward = forward * ( profile.m_flFootprintLength * .5f );
		CrossProduct( trace.plane.normal, forward, print.side );
		print.side *= profile.m_flFootprintWidth * .5f;
		print.forward *= 1.0f+.24f*gait;
		print.depth=MIN(print.depth,profile.m_flSurfaceDepth);
	}
	const float life = configured && profile.m_flRecoveryTime > 0 ? profile.m_flRecoveryTime : (float)MAX( 2, recovery );
	print.expires = gpGlobals->curtime + MAX( 0.2f, life * r_dynamic_terrain_recovery_scale.GetFloat() );
	print.created = gpGlobals->curtime;
	print.style = style;
	print.impactKind = -1;
	print.color = colors[surface];
	if (surface == 0) print.color = Color(125,139,151,105);
	print.mirrored = ( style & 1 ) != 0;
	// Coalesce the predicted local mark and authoritative network echo.
	for ( int i = s_TerrainFootprints.prints.Count() - 1; i >= 0; --i )
	{
		const TerrainFootprint_t &other = s_TerrainFootprints.prints[i];
		if ( gpGlobals->curtime - other.created > 0.5f )
			break;
		if ( other.impactKind < 0 && other.style == style && ( other.center - print.center ).LengthSqr() < 36.0f )
			return;
	}

	// A second independent step packs the previous track, bounded by material depth.
	if ( configured && print.useRelief )
	{
		float packed = 0;
		for ( int j = s_TerrainFootprints.prints.Count()-1, checkedCount=0; j>=0 && checkedCount<128; --j, ++checkedCount )
		{
			const TerrainFootprint_t &prev = s_TerrainFootprints.prints[j];
			if ( prev.impactKind >= 0 || prev.style/2 != surface || prev.expires <= print.created || print.created-prev.created < .5f ) continue;
			const float overlap = 1.0f - TerrainSmooth( 0, MAX( 1.0f, profile.m_flFootprintWidth ), (prev.center-print.center).Length() );
			const float remaining = TerrainSmooth( 0, .35f, (prev.expires-print.created)/MAX(.01f,prev.expires-prev.created) );
			packed = MAX( packed, overlap * remaining * prev.compaction );
		}
		print.compaction += (1.0f-print.compaction)*packed*.6f;
		print.depth = MIN( profile.m_flSurfaceDepth, print.depth*(1.0f+.45f*packed) );
	}

	while ( s_TerrainFootprints.prints.Count() >= r_dynamic_terrain_max_marks.GetInt() )
		s_TerrainFootprints.prints.Remove( 0 );
	s_TerrainFootprints.prints.AddToTail( print );
	s_TerrainFootprints.dirty=true;
}



static ConVar r_dynamic_terrain_contact_particles( "r_dynamic_terrain_contact_particles", "1", FCVAR_ARCHIVE, "Enable material-colored impact dust." );

void DynamicSurface_AddResolvedContact( const Vector &pos, const Vector &direction, float depth,
	float length, float width, DynamicTerrainImpact_t kind )
{
	if ( !r_dynamic_terrain_contacts.GetBool() ||
	     kind < 0 || kind >= DYNAMIC_TERRAIN_IMPACT_COUNT || !IsFinite( depth ) || depth <= 0 ) return;
	trace_t tr;
	UTIL_TraceLine( pos + Vector(0,0,4), pos - Vector(0,0,8), MASK_SOLID_BRUSHONLY, NULL, COLLISION_GROUP_NONE, &tr );
	if ( !tr.DidHitWorld() || tr.startsolid || tr.plane.normal.z < .7f ) { ++s_nTerrainRejected; return; }
	DynamicSurfaceSample_t p;
	if ( !DynamicSurface_GetSample( tr.surface.surfaceProps, tr.endpos, p ) || p.m_nType == DYNAMIC_SURFACE_NORMAL ||
	     p.m_flImpactScale[kind] <= 0 ) { ++s_nTerrainRejected; return; }
	// A resolved deformable profile is authoritative. Material lookup can fail
	// on cubemap patches or unlit faces; do not discard the physical contact.
	TerrainFootprint_t mark;
	mark.center = tr.endpos + tr.plane.normal * .35f;
	mark.normal = tr.plane.normal;
	Vector forward = direction - mark.normal * DotProduct( direction, mark.normal );
	if ( VectorNormalize( forward ) < .01f ) { forward.Init(1,0,0); forward -= mark.normal * DotProduct(forward,mark.normal); VectorNormalize(forward); }
	if ( !IsFinite(length) || !IsFinite(width) ) return;
	mark.forward = forward * ( clamp(length,.5f,96.0f)*.5f );
	CrossProduct( mark.normal, forward, mark.side );
	mark.side *= clamp(width,.5f,64.0f)*.5f;
	mark.depth = clamp( depth * r_dynamic_terrain_depth_scale.GetFloat(), 0.0f, 12.0f );
	mark.gait=0;
	mark.rim = MIN(p.m_flFootprintRim,.08f);
	mark.depth=MIN(mark.depth,MIN(p.m_flSurfaceDepth,p.m_flFootprintDepth*(kind==DYNAMIC_TERRAIN_DAMAGE?1.4f:1.0f)));
	if (kind == DYNAMIC_TERRAIN_BULLET) { mark.depth=MIN(mark.depth,.45f); mark.rim=0; mark.forward*=MIN(1.0f,1.1f/MAX(mark.forward.Length(),.01f)); mark.side*=MIN(1.0f,.8f/MAX(mark.side.Length(),.01f)); }
	if (kind == DYNAMIC_TERRAIN_PRESSURE) { mark.depth=MIN(mark.depth,1.2f); mark.rim=0; }
	mark.compaction = clamp( p.m_flFootprintCompaction + .15f, 0.0f, 1.0f );
	mark.created = gpGlobals->curtime;
	mark.expires = mark.created + MAX( 2.0f, p.m_flRecoveryTime ) * p.m_flImpactRecovery * r_dynamic_terrain_recovery_scale.GetFloat();
	mark.style = -1; mark.impactKind = kind; mark.mirrored = false; mark.useRelief = true;
	const Color impactColors[] = { Color( 128,142,155,65 ), Color( 94,68,43,170 ), Color( 62,45,34,190 ), Color( 75,68,59,130 ) };
	mark.color = impactColors[clamp( (int)p.m_nType - (int)DYNAMIC_SURFACE_SNOW, 0, 3 )];
	// Merge only close, aligned recent friction contacts, never footfalls.
	if (kind==DYNAMIC_TERRAIN_SCRAPE || kind==DYNAMIC_TERRAIN_MOVEMENT)
	{
		for (int i=s_TerrainFootprints.prints.Count()-1, tested=0; i>=0 && tested<48; --i,++tested)
		{
			TerrainFootprint_t &old=s_TerrainFootprints.prints[i];
			if(old.impactKind!=kind || mark.created-old.created>.18f || DotProduct(old.normal,mark.normal)<.95f) continue;
			Vector axis=old.forward; const float half=VectorNormalize(axis);
			Vector delta=mark.center-old.center; const float along=DotProduct(delta,axis);
			if(DotProduct(axis,forward)<.8f || fabsf(delta.z)>2 || fabsf(along)>half+mark.forward.Length()+2 || (delta-axis*along).LengthSqr()>Square(MAX(1.0f,old.side.Length()*.6f))) continue;
			const float lo=MIN(-half,along-mark.forward.Length()), hi=MAX(half,along+mark.forward.Length());
			if(hi-lo>80.0f) continue;
			old.center+=axis*((hi+lo)*.5f); old.forward=axis*((hi-lo)*.5f);
			old.depth=MAX(old.depth,mark.depth); old.expires=MAX(old.expires,mark.expires); old.created=mark.created;
			s_TerrainFootprints.dirty=true; return;
		}
	}
	// Refresh a stationary load, but don't allocate a new mark each physics frame.
	for ( int i = s_TerrainFootprints.prints.Count()-1; i >= 0; --i )
	{
		TerrainFootprint_t &old = s_TerrainFootprints.prints[i];
		if ( old.impactKind != kind || old.center.DistToSqr(mark.center) > Square(kind == DYNAMIC_TERRAIN_BULLET ? 1.0f : 4.0f) ) continue;
		if ( kind == DYNAMIC_TERRAIN_PRESSURE || kind == DYNAMIC_TERRAIN_SCRAPE ||
		     mark.created - old.created < .25f )
		{
			if(mark.depth>old.depth+.03f || old.expires-gpGlobals->curtime<(old.expires-old.created)*.35f) s_TerrainFootprints.dirty=true;
			old.depth = MAX( old.depth, mark.depth );
			old.expires = MAX( old.expires, mark.expires );
			old.created = mark.created;
			return;
		}
	}
	while ( s_TerrainFootprints.prints.Count() >= r_dynamic_terrain_max_marks.GetInt() )
		s_TerrainFootprints.prints.Remove(0);
	s_TerrainFootprints.prints.AddToTail(mark);
	s_TerrainFootprints.dirty=true;
	static float nextPowder=0;
	if(gpGlobals->curtime<nextPowder-1.0f) nextPowder=0;
	if ( r_dynamic_terrain_contact_particles.GetBool() && gpGlobals->curtime>=nextPowder && p.m_flImpactParticles > 0 && kind != DYNAMIC_TERRAIN_PRESSURE && kind != DYNAMIC_TERRAIN_SCRAPE && depth >= .7f )
	{
		nextPowder=gpGlobals->curtime+.075f;
		extern void FX_TerrainPowder( const Vector &, const Vector &, const Vector &, float );
		const Vector colors[] = { Vector(.88f,.91f,.94f), Vector(.66f,.52f,.36f), Vector(.34f,.26f,.20f), Vector(.52f,.49f,.44f) };
		FX_TerrainPowder(tr.endpos,tr.plane.normal,colors[clamp((int)p.m_nType-(int)DYNAMIC_SURFACE_SNOW,0,3)],clamp(sqrtf(depth)*.25f*p.m_flImpactParticles,.15f,1.0f));
	}
}

static void DynamicTerrainContactCallback( const CEffectData &data )
{
	++s_nTerrainReceived;
	DynamicSurface_AddResolvedContact( data.m_vOrigin, data.m_vNormal, data.m_flScale,
		data.m_flMagnitude, data.m_flRadius, (DynamicTerrainImpact_t)data.m_fFlags );
}
DECLARE_CLIENT_EFFECT( DynamicTerrainContact, DynamicTerrainContactCallback );

void DrawTerrainFootprints()
{
	CUtlVector<TerrainFootprint_t> &prints = s_TerrainFootprints.prints;
	for ( int i = prints.Count() - 1; i >= 0; --i )
	{
		if ( prints[i].expires <= gpGlobals->curtime )
			{ prints.Remove( i ); s_TerrainFootprints.dirty=true; }
	}
	if ( prints.Count() == 0 || ( !r_dynamic_surface_footprints.GetBool() && !r_dynamic_terrain_contacts.GetBool() ) )
		return;

	const bool reliefActive = r_dynamic_terrain_relief.GetBool() && s_TerrainFootprints.ready && ( g_pMaterialSystemHardwareConfig->GetDXSupportLevel() >= 95 );
	for ( int pass = 0; pass < 2; ++pass )
	{
	if ( pass == 0 ? !r_dynamic_surface_footprints.GetBool() : !r_dynamic_terrain_contacts.GetBool() ) continue;
	int fallbackCount = 0;
	FOR_EACH_VEC( prints, i )
		if ( (prints[i].impactKind >= 0) == (pass == 1) && (r_dynamic_terrain_mark_overlay.GetBool() || !reliefActive || !prints[i].useRelief || !s_TerrainFootprints.Covers(prints[i].center)) ) ++fallbackCount;
	if ( !fallbackCount ) continue;
	IMaterial *material = materials->FindMaterial( pass == 0 ? "decals/terrain/bootprint" : "decals/terrain/contact", TEXTURE_GROUP_DECAL, false );
	if ( !material || material->IsErrorMaterial() )
	{
		static bool warned = false;
		if ( !warned )
		{
			Warning( "Dynamic surfaces: missing terrain mark material (pass %d).\n", pass );
			warned = true;
		}
		return;
	}
	CMatRenderContextPtr context( materials );
	context->Bind( material );
	IMesh *mesh = context->GetDynamicMesh();
	if ( !mesh )
		return;

	CMeshBuilder builder;
	builder.Begin( mesh, MATERIAL_QUADS, fallbackCount );
	FOR_EACH_VEC( prints, i )
	{
		const TerrainFootprint_t &print = prints[i];
		if ( (print.impactKind >= 0) != (pass == 1) || (!r_dynamic_terrain_mark_overlay.GetBool() && reliefActive && print.useRelief && s_TerrainFootprints.Covers(print.center)) ) continue;
		const Vector corners[] = { print.center - print.forward - print.side, print.center + print.forward - print.side,
			print.center + print.forward + print.side, print.center - print.forward + print.side };
		const float nearU = print.mirrored ? 1.0f : 0.0f;
		const float opacity = clamp( ( print.expires - gpGlobals->curtime ) / 4.0f, 0.0f, 1.0f ) * (print.impactKind >= 0 ? .35f : .8f);
		for ( int vertex = 0; vertex < 4; ++vertex )
		{
			builder.Position3fv( corners[vertex].Base() );
			builder.Color4ub( print.color.r(), print.color.g(), print.color.b(), static_cast<unsigned char>( print.color.a() * opacity ) );
			builder.TexCoord2f( 0, vertex < 2 ? nearU : 1.0f - nearU, ( vertex == 1 || vertex == 2 ) ? 0.0f : 1.0f );
			builder.AdvanceVertex();
		}
	}
	builder.End();
	mesh->Draw();
	}
}

CON_COMMAND( r_dynamic_surface_footprint_status, "Print active dynamic terrain footprints." )
{
	IMaterial *material = materials->FindMaterial( "decals/terrain/bootprint", TEXTURE_GROUP_DECAL, false );
	Msg( "Dynamic surface footprints: enabled=%d active=%d material=%s\n", r_dynamic_surface_footprints.GetBool(),
		s_TerrainFootprints.prints.Count(), material && !material->IsErrorMaterial() ? "OK" : "MISSING" );
	int counts[DYNAMIC_TERRAIN_IMPACT_COUNT] = {};
	FOR_EACH_VEC( s_TerrainFootprints.prints, i )
	{
		const int kind = s_TerrainFootprints.prints[i].impactKind;
		if ( kind >= 0 && kind < DYNAMIC_TERRAIN_IMPACT_COUNT ) ++counts[kind];
	}
	Msg( "Terrain contacts: bullet=%d collision=%d scrape=%d pressure=%d damage=%d landing=%d movement=%d\n", counts[0],counts[1],counts[2],counts[3],counts[4],counts[5],counts[6] );
	Msg( "Terrain delivery: received=%d rejected=%d populated_texels=%d dxlevel=%d\n", s_nTerrainReceived, s_nTerrainRejected, s_nTerrainTexels, g_pMaterialSystemHardwareConfig->GetDXSupportLevel() );
	Msg( "Terrain heightfield: fixed=%d origin=(%.1f %.1f %.1f)\n", s_TerrainFootprints.fixedAtlas, s_TerrainFootprints.origin.x, s_TerrainFootprints.origin.y, s_TerrainFootprints.origin.z );
	Msg( "Terrain heightfield: enabled=%d ready=%d span=%.0f atlas=%dx%d\n", r_dynamic_terrain_relief.GetBool(),
		s_TerrainFootprints.ready, s_TerrainFootprints.span, TERRAIN_ATLAS_SIZE, TERRAIN_ATLAS_SIZE );
}
#endif

class C_TEFootprintDecal : public C_BaseTempEntity
{
public:
	DECLARE_CLASS( C_TEFootprintDecal, C_BaseTempEntity );
	DECLARE_CLIENTCLASS();

					C_TEFootprintDecal( void );
	virtual			~C_TEFootprintDecal( void );

	virtual void	PostDataUpdate( DataUpdateType_t updateType );

	virtual void	Precache( void );

public:
	Vector			m_vecOrigin;
	Vector			m_vecDirection;
	Vector			m_vecStart;
	int				m_nEntity;
	int				m_nIndex;
	char			m_chMaterialType;
};

IMPLEMENT_CLIENTCLASS_EVENT_DT(C_TEFootprintDecal, DT_TEFootprintDecal, CTEFootprintDecal)
	RecvPropVector( RECVINFO(m_vecOrigin)),
	RecvPropVector( RECVINFO(m_vecDirection)),
	RecvPropInt( RECVINFO(m_nEntity)),
	RecvPropInt( RECVINFO(m_nIndex)),
	RecvPropInt( RECVINFO(m_chMaterialType)),
END_RECV_TABLE()


//-----------------------------------------------------------------------------
// Constructor, destructor
//-----------------------------------------------------------------------------

C_TEFootprintDecal::C_TEFootprintDecal( void )
{
	m_vecOrigin.Init();
	m_vecStart.Init();
	m_nEntity = 0;
	m_nIndex = 0;
	m_chMaterialType = 'C';
}

C_TEFootprintDecal::~C_TEFootprintDecal( void )
{
}

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------

void C_TEFootprintDecal::Precache( void )
{
}

//-----------------------------------------------------------------------------
// Do stuff when data changes
//-----------------------------------------------------------------------------

void C_TEFootprintDecal::PostDataUpdate( DataUpdateType_t updateType )
{
	VPROF( "C_TEFootprintDecal::PostDataUpdate" );
#ifdef TERROR
	const int style = static_cast<unsigned char>( m_chMaterialType ) - DYNAMIC_SURFACE_FOOTPRINT_BASE;
	if ( style >= 0 && style < DYNAMIC_SURFACE_FOOTPRINT_COUNT )
	{
		AddDynamicTerrainFootprint( m_vecOrigin, m_vecDirection, style, m_nIndex );
		return;
	}
#endif

	// FIXME: Make this choose the decal based on material type
	if ( r_decals.GetInt() )
	{
		C_BaseEntity *ent = cl_entitylist->GetEnt( m_nEntity );
		if ( ent )
		{
			effects->DecalShoot( m_nIndex, 
				m_nEntity, ent->GetModel(), ent->GetAbsOrigin(), ent->GetAbsAngles(), m_vecOrigin, &m_vecDirection, 0 );
		}
	}
}

void TE_FootprintDecal( IRecipientFilter& filter, float delay, const Vector *origin, const Vector* right, 
	int entity, int index, unsigned char materialType )
{
	if ( r_decals.GetInt() )
	{
		C_BaseEntity *ent = cl_entitylist->GetEnt( entity );
		if ( ent )
		{
			effects->DecalShoot( index, entity, ent->GetModel(), ent->GetAbsOrigin(), ent->GetAbsAngles(), *origin, right, 0 );
		}
	}
}