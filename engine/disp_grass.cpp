#include "render_pch.h"

#if defined( TERROR ) && !defined( DEDICATED )

#include "disp.h"
#include "interfaces/interfaces.h"
#include "texture_group_names.h"
#include "tier0/vprof.h"
#include "tier0/memdbgon.h"

namespace
{
	const int GRASS_CACHE_SIZE = 96;
	const int GRASS_FAR_CACHE_SIZE = 192;
	const int GRASS_TILE_SIZE = 256;
	const int GRASS_TILE_CELLS = 4096;
	const int GRASS_FAR_TILE_CELLS = 144; // At most 12 distant cells along an edge at maximum density.
	const int GRASS_DRAW_LIMIT = 16000;
	const int GRASS_FAR_DRAW_LIMIT = 2200;
	const int GRASS_DRAW_BATCH = 384;
	const float GRASS_FAR_CELL_SCALE = 6.0f;
	const float GRASS_FAR_WIDTH_SCALE = 4.0f;

	ConVar r_grass( "r_grass", "1", FCVAR_ARCHIVE, "Draw grass on displacement materials that define $grassmaterial." );
	ConVar r_grass_far( "r_grass_far", "1", FCVAR_ARCHIVE, "Draw the sparse grass beyond the foreground distance." );

	struct GrassBlade_t
	{
		Vector m_Root;
		Vector2D m_Lightmap;
		Vector2D m_Side;
		float m_Alpha;
		float m_Variation;
		float m_LodRank;
		float m_flSideSlope;
	};

	struct GrassCache_t
	{
		CDispInfo *m_pDisp;
		int m_nTileX;
		int m_nTileY;
		float m_flDensity;
		float m_flSlope;
		unsigned int m_nLastDraw;
		CUtlVector<GrassBlade_t> m_Blades;
	};

	struct GrassSettings_t
	{
		float m_flDensity;
		float m_flSlope;
		Vector2D m_Height;
		Vector2D m_Width;
		Vector2D m_Alpha;
		float m_flNearRadius;
		float m_flFarRadius;
		float m_flNearStartSqr;
		float m_flNearEndSqr;
		float m_flFarStartSqr;
		float m_flFarFadeSqr;
		float m_flFarEndSqr;
	};

	struct GrassTile_t
	{
		CDispInfo *m_pDisp;
		IMaterial *m_pMaterial;
		int m_nSettingsIndex;
		int m_nTileX;
		int m_nTileY;
		float m_flDistanceSqr;
		bool m_bDrawFar;
	};

	struct GrassDrawBlade_t
	{
		GrassBlade_t m_Blade;
		float m_flHeight;
		float m_flWidth;
		int m_nSegments;
	};

	GrassCache_t s_GrassCaches[GRASS_CACHE_SIZE];
	GrassCache_t s_FarGrassCaches[GRASS_FAR_CACHE_SIZE];
	unsigned int s_nGrassDraw;

	unsigned int HashGrassCell( unsigned int x )
	{
		x ^= x >> 16;
		x *= 0x7feb352dU;
		x ^= x >> 15;
		x *= 0x846ca68bU;
		return x ^ ( x >> 16 );
	}

	float GrassRandom( unsigned int seed )
	{
		return float( HashGrassCell( seed ) >> 8 ) * ( 1.0f / 16777216.0f );
	}

	Vector2D ReadGrassRange( IMaterialVar *pVar, float flMin, float flMax )
	{
		float range[2];
		pVar->GetVecValue( range, 2 );
		return Vector2D( clamp( MIN( range[0], range[1] ), flMin, flMax ),
			clamp( MAX( range[0], range[1] ), flMin, flMax ) );
	}

	void ReadGrassSettings( IMaterial *pMaterial, GrassSettings_t &settings )
	{
		static unsigned int densityToken, slopeToken, heightToken, widthToken, distanceToken, alphaToken;
		settings.m_flDensity = clamp( pMaterial->FindVarFast( "$grassdensity", &densityToken )->GetFloatValue(), 0.0f, 256.0f );
		settings.m_flSlope = clamp( pMaterial->FindVarFast( "$grassslope", &slopeToken )->GetFloatValue(), 0.10f, 1.0f );
		settings.m_Height = ReadGrassRange( pMaterial->FindVarFast( "$grassheight", &heightToken ), 0.5f, 64.0f );
		settings.m_Width = ReadGrassRange( pMaterial->FindVarFast( "$grasswidth", &widthToken ), 0.1f, 12.0f );
		const Vector2D distance = ReadGrassRange( pMaterial->FindVarFast( "$grassdistance", &distanceToken ), 32.0f, 2000.0f );
		settings.m_Alpha = ReadGrassRange( pMaterial->FindVarFast( "$grassblend", &alphaToken ), 0.0f, 1.0f );
		const float nearEnd = distance.y;
		const float nearStart = MIN( distance.x, nearEnd * 0.85f );
		settings.m_flNearRadius = nearEnd;
		settings.m_flNearStartSqr = Square( nearStart );
		settings.m_flNearEndSqr = Square( nearEnd );
		settings.m_flFarRadius = MIN( nearEnd * 2.5f, 3500.0f );
		settings.m_flFarStartSqr = Square( MAX( nearStart, nearEnd * 0.58f ) );
		settings.m_flFarFadeSqr = Square( settings.m_flFarRadius * 0.72f );
		settings.m_flFarEndSqr = Square( settings.m_flFarRadius );
	}

	void BuildGrassTile( GrassCache_t &cache, const CDispInfo &disp, const GrassSettings_t &settings, bool bFar )
	{
		VPROF( "BuildGrassTile" );
		// Each lattice is shared by neighboring tiles and displacement faces.
		// The distant lattice samples one cell per 36 foreground cells.
		const float spacing = 64.0f / sqrtf( settings.m_flDensity ) * ( bFar ? GRASS_FAR_CELL_SCALE : 1.0f );
		const int maxBlades = bFar ? GRASS_FAR_TILE_CELLS : GRASS_TILE_CELLS;
		const float invSpacing = 1.0f / spacing;
		const float x0 = float( cache.m_nTileX * GRASS_TILE_SIZE );
		const float y0 = float( cache.m_nTileY * GRASS_TILE_SIZE );
		const float x1 = x0 + GRASS_TILE_SIZE;
		const float y1 = y0 + GRASS_TILE_SIZE;
		for ( int i = 0; i < disp.m_nIndices; i += 3 )
		{
			const CDispRenderVert &a = disp.m_Verts[disp.m_Indices[i] - disp.m_iVertOffset];
			const CDispRenderVert &b = disp.m_Verts[disp.m_Indices[i + 1] - disp.m_iVertOffset];
			const CDispRenderVert &c = disp.m_Verts[disp.m_Indices[i + 2] - disp.m_iVertOffset];
			const float minX = MAX( x0, MIN( a.m_vPos.x, MIN( b.m_vPos.x, c.m_vPos.x ) ) );
			const float minY = MAX( y0, MIN( a.m_vPos.y, MIN( b.m_vPos.y, c.m_vPos.y ) ) );
			const float maxX = MIN( x1, MAX( a.m_vPos.x, MAX( b.m_vPos.x, c.m_vPos.x ) ) );
			const float maxY = MIN( y1, MAX( a.m_vPos.y, MAX( b.m_vPos.y, c.m_vPos.y ) ) );
			if ( minX >= maxX || minY >= maxY )
				continue;

			const Vector ab = b.m_vPos - a.m_vPos;
			const Vector ac = c.m_vPos - a.m_vPos;
			const Vector normal = CrossProduct( ab, ac );
			const float areaXY = normal.z;
			if ( fabsf( areaXY ) < 0.0001f )
				continue;
			const float slope = fabsf( areaXY ) / normal.Length();
			if ( slope < settings.m_flSlope || a.m_vNormal.z + b.m_vNormal.z + c.m_vNormal.z <= 0.0f )
				continue;

			const int cellMinX = Floor2Int( minX * invSpacing );
			const int cellMinY = Floor2Int( minY * invSpacing );
			const int cellMaxX = Floor2Int( maxX * invSpacing );
			const int cellMaxY = Floor2Int( maxY * invSpacing );
			const float invArea = 1.0f / areaXY;
			for ( int y = cellMinY; y <= cellMaxY; ++y )
			{
				for ( int x = cellMinX; x <= cellMaxX; ++x )
				{
					const unsigned int seed = unsigned( x ) * 0x9e3779b1U ^ unsigned( y ) * 0x85ebca77U;
					const float worldX = ( x + 0.10f + 0.80f * GrassRandom( seed + 1 ) ) * spacing;
					const float worldY = ( y + 0.10f + 0.80f * GrassRandom( seed + 2 ) ) * spacing;
					if ( worldX < x0 || worldX >= x1 || worldY < y0 || worldY >= y1 )
						continue;
					const float px = worldX - a.m_vPos.x;
					const float py = worldY - a.m_vPos.y;
					const float u = ( px * ac.y - py * ac.x ) * invArea;
					const float v = ( py * ab.x - px * ab.y ) * invArea;
					const float w = 1.0f - u - v;
					if ( u <= 0.0f || v <= 0.0f || w <= 0.0f )
						continue;

					if ( cache.m_Blades.Count() == maxBlades )
						return;
					GrassBlade_t &blade = cache.m_Blades[cache.m_Blades.AddToTail()];
					blade.m_Root.Init( worldX, worldY, a.m_vPos.z + ab.z * u + ac.z * v - 0.18f );
					blade.m_Lightmap.x = a.m_LMCoords.x * w + b.m_LMCoords.x * u + c.m_LMCoords.x * v;
					blade.m_Lightmap.y = a.m_LMCoords.y * w + b.m_LMCoords.y * u + c.m_LMCoords.y * v;
					blade.m_Alpha = clamp( ( a.m_nDispAlpha * w + b.m_nDispAlpha * u + c.m_nDispAlpha * v ) / 255.0f, 0.0f, 1.0f );
					blade.m_Variation = GrassRandom( seed + 3 );
					blade.m_LodRank = GrassRandom( seed + 4 );
					SinCos( 2.0f * M_PI_F * GrassRandom( seed + 5 ), &blade.m_Side.y, &blade.m_Side.x );
					blade.m_flSideSlope = -( normal.x * blade.m_Side.x + normal.y * blade.m_Side.y ) * invArea;
				}
			}
		}
	}

	const CUtlVector<GrassBlade_t> &GetGrassTile( const GrassTile_t &tile, const GrassSettings_t &settings, bool bFar )
	{
		GrassCache_t *pCaches = bFar ? s_FarGrassCaches : s_GrassCaches;
		const int cacheSize = bFar ? GRASS_FAR_CACHE_SIZE : GRASS_CACHE_SIZE;
		int replace = 0;
		for ( int i = 0; i < cacheSize; ++i )
		{
			GrassCache_t &entry = pCaches[i];
			if ( entry.m_pDisp == tile.m_pDisp && entry.m_nTileX == tile.m_nTileX && entry.m_nTileY == tile.m_nTileY )
			{
				if ( entry.m_flDensity == settings.m_flDensity && entry.m_flSlope == settings.m_flSlope )
				{
					entry.m_nLastDraw = ++s_nGrassDraw;
					return entry.m_Blades;
				}
				replace = i;
				break;
			}
			const GrassCache_t &oldest = pCaches[replace];
			if ( !entry.m_pDisp || ( oldest.m_pDisp &&
				s_nGrassDraw - entry.m_nLastDraw > s_nGrassDraw - oldest.m_nLastDraw ) )
				replace = i;
		}

		GrassCache_t &cache = pCaches[replace];
		cache.m_pDisp = tile.m_pDisp;
		cache.m_nTileX = tile.m_nTileX;
		cache.m_nTileY = tile.m_nTileY;
		cache.m_flDensity = settings.m_flDensity;
		cache.m_flSlope = settings.m_flSlope;
		cache.m_nLastDraw = ++s_nGrassDraw;
		cache.m_Blades.RemoveAll();
		BuildGrassTile( cache, *tile.m_pDisp, settings, bFar );
		return cache.m_Blades;
	}

	void DrawGrassBatch( IMesh *pMesh, const GrassDrawBlade_t *pBlades, int count, int vertices, int indices )
	{
		CMeshBuilder builder;
		builder.Begin( pMesh, MATERIAL_TRIANGLES, vertices, indices );
		int baseVertex = 0;
		for ( int i = 0; i < count; ++i )
		{
			const GrassDrawBlade_t &draw = pBlades[i];
			const GrassBlade_t &blade = draw.m_Blade;
			for ( int row = 0; row <= draw.m_nSegments; ++row )
			{
				const bool tip = row == draw.m_nSegments;
				const float t = float( row ) / draw.m_nSegments;
				for ( int edge = 0; edge < ( tip ? 1 : 2 ); ++edge )
				{
					builder.Position3fv( blade.m_Root.Base() );
					builder.TexCoord4f( 0, tip ? 0.5f : float( edge ), t, draw.m_flHeight, blade.m_Variation );
					builder.TexCoord4f( 1, blade.m_Side.x, blade.m_Side.y, draw.m_flWidth, blade.m_flSideSlope );
					builder.TexCoord2f( 2, blade.m_Lightmap.x, blade.m_Lightmap.y );
					builder.AdvanceVertex();
				}
			}

			const int bladeIndices[] = { 0, 1, 2, 2, 1, 3, 2, 3, 4, 4, 3, 5, 4, 5, 6 };
			for ( int j = 0; j < draw.m_nSegments * 6 - 3; ++j )
			{
				builder.Index( static_cast<unsigned short>( baseVertex + bladeIndices[j] ) );
				builder.AdvanceIndex();
			}
			baseVertex += draw.m_nSegments * 2 + 1;
		}
		builder.End();
		pMesh->Draw();
	}

	// Adjacent tiles can share a material and lightmap page. Copy the selected
	// blades so the batch stays valid when a tile cache entry is reused.
	class GrassDrawBatch
	{
	public:
		explicit GrassDrawBatch( IMatRenderContext *pContext )
			: m_pContext( pContext ), m_pMaterial( NULL ), m_nLightmapPage( 0 ), m_pMesh( NULL ),
			  m_nCount( 0 ), m_nVertices( 0 ), m_nIndices( 0 ), m_nMaxVertices( 0 ), m_nMaxIndices( 0 )
		{
		}

		bool Add( const GrassTile_t &tile, int lightmapPage, const GrassBlade_t &blade,
			float height, float width, int segments )
		{
			const int vertices = segments * 2 + 1;
			const int indices = segments * 6 - 3;
			if ( m_pMaterial != tile.m_pMaterial || m_nLightmapPage != lightmapPage )
			{
				Flush();
				m_pMaterial = tile.m_pMaterial;
				m_nLightmapPage = lightmapPage;
				m_pContext->Bind( m_pMaterial );
				m_pContext->BindLightmapPage( lightmapPage );
				m_pMesh = m_pContext->GetDynamicMesh( true );
				m_pContext->GetMaxToRender( m_pMesh, false, &m_nMaxVertices, &m_nMaxIndices );
			}
			if ( vertices > m_nMaxVertices || indices > m_nMaxIndices )
				return false;
			if ( m_nCount == GRASS_DRAW_BATCH || m_nVertices + vertices > m_nMaxVertices ||
				m_nIndices + indices > m_nMaxIndices )
				Flush();
			if ( !m_pMesh )
				m_pMesh = m_pContext->GetDynamicMesh( true );
			GrassDrawBlade_t &draw = m_Blades[m_nCount++];
			draw.m_Blade = blade;
			draw.m_flHeight = height;
			draw.m_flWidth = width;
			draw.m_nSegments = segments;
			m_nVertices += vertices;
			m_nIndices += indices;
			return true;
		}

		void Flush()
		{
			if ( m_nCount )
				DrawGrassBatch( m_pMesh, m_Blades, m_nCount, m_nVertices, m_nIndices );
			m_pMesh = NULL;
			m_nCount = m_nVertices = m_nIndices = 0;
		}

	private:
		GrassDrawBlade_t m_Blades[GRASS_DRAW_BATCH];
		IMatRenderContext *m_pContext;
		IMaterial *m_pMaterial;
		int m_nLightmapPage;
		IMesh *m_pMesh;
		int m_nCount, m_nVertices, m_nIndices;
		int m_nMaxVertices, m_nMaxIndices;
	};

	int DrawGrassTile( GrassDrawBatch &batch, const GrassTile_t &tile, const GrassSettings_t &settings,
		const Vector &eye, int budget, bool bFar )
	{
		const CUtlVector<GrassBlade_t> &blades = GetGrassTile( tile, settings, bFar );
		const float endSqr = bFar ? settings.m_flFarEndSqr : settings.m_flNearEndSqr;
		const float startSqr = bFar ? settings.m_flFarFadeSqr : settings.m_flNearStartSqr;
		const float invFade = 1.0f / ( endSqr - startSqr );
		const float invFarFadeIn = 1.0f / ( settings.m_flNearEndSqr - settings.m_flFarStartSqr );
		const int lightmapPage = g_pMaterialSystemConfig->nFullbright == 1 ?
			MATERIAL_SYSTEM_LIGHTMAP_PAGE_WHITE : tile.m_pDisp->m_idLMPage;
		int total = 0;
		FOR_EACH_VEC( blades, i )
		{
			const GrassBlade_t &blade = blades[i];
			const float distanceSqr = eye.DistToSqr( blade.m_Root );
			if ( distanceSqr >= endSqr || blade.m_Alpha < settings.m_Alpha.x || blade.m_Alpha > settings.m_Alpha.y )
				continue;

			const float density = clamp( ( endSqr - distanceSqr ) * invFade, 0.0f, 1.0f );
			// The distant field grows into view as the original blades thin out.
			const float fade = bFar ? SimpleSpline( MIN( density,
				clamp( ( distanceSqr - settings.m_flFarStartSqr ) * invFarFadeIn, 0.0f, 1.0f ) ) ) :
				clamp( ( density * 1.12f - blade.m_LodRank ) / 0.12f, 0.0f, 1.0f );
			if ( fade <= 0.0f )
				continue;

			const float height = Lerp( blade.m_Variation, settings.m_Height.x, settings.m_Height.y );
			float width = Lerp( blade.m_LodRank, settings.m_Width.x, settings.m_Width.y );
			if ( bFar )
				width = clamp( height * 0.65f, width, width * GRASS_FAR_WIDTH_SCALE );
			const int segments = bFar ? 1 : ( distanceSqr < startSqr ? 3 : 2 );
			if ( !batch.Add( tile, lightmapPage, blade, height * fade, width * fade, segments ) || ++total == budget )
				break;
		}
		return total;
	}

	int CompareGrassTiles( const GrassTile_t *left, const GrassTile_t *right )
	{
		return ( left->m_flDistanceSqr > right->m_flDistanceSqr ) - ( left->m_flDistanceSqr < right->m_flDistanceSqr );
	}

	template <int N>
	void InvalidateGrassTiles( GrassCache_t ( &caches )[N], const CDispInfo &disp )
	{
		for ( int i = 0; i < N; ++i )
		{
			GrassCache_t &cache = caches[i];
			if ( cache.m_pDisp == &disp )
			{
				cache.m_pDisp = NULL;
				cache.m_Blades.Purge();
			}
		}
	}
}

void DispInfo_InvalidateGrass( CDispInfo &disp )
{
	InvalidateGrassTiles( s_GrassCaches, disp );
	InvalidateGrassTiles( s_FarGrassCaches, disp );
}

void DispInfo_DrawGrass( IMatRenderContext *pContext, CDispInfo **ppDisps, int count )
{
	if ( !r_grass.GetBool() || !g_pMaterialSystemHardwareConfig || g_pMaterialSystemHardwareConfig->GetDXSupportLevel() < 95 )
	{
		return;
	}

	VPROF( "DispInfo_DrawGrass" );
	const bool bDrawFar = r_grass_far.GetBool();
	Vector eye;
	pContext->GetWorldSpaceCameraPosition( &eye );
	CUtlVector<GrassTile_t> tiles;
	// Material state is shared by every displacement referencing the same
	// terrain material. Read it once per contiguous group.
	IMaterial *pPreviousGround = NULL;
	IMaterial *pGrass = NULL;
	GrassSettings_t settings;
	CUtlVector<GrassSettings_t> patchSettings;
	for ( int i = 0; i < count; ++i )
	{
		CDispInfo *pDisp = ppDisps[i];
		IMaterial *pGround = MSurf_TexInfo( pDisp->GetParent() )->material;
		if ( !pGround )
			continue;
		if ( pGround != pPreviousGround )
		{
			pPreviousGround = pGround;
			pGrass = NULL;
			static unsigned int grassToken;
			IMaterialVar *pVar = pGround->FindVarFast( "$grassmaterial", &grassToken );
			if ( pVar && pVar->IsDefined() && pVar->GetStringValue()[0] )
			{
				IMaterial *pCandidate = materials->FindMaterial( pVar->GetStringValue(), TEXTURE_GROUP_WORLD, false );
				if ( !IsErrorMaterial( pCandidate ) && !V_stricmp( pCandidate->GetShaderName(), "GrassBlades" ) )
				{
					ReadGrassSettings( pCandidate, settings );
					if ( settings.m_flDensity > 0.0f )
					{
						pGrass = pCandidate;
						patchSettings.AddToTail( settings );
					}
				}
			}
		}
		if ( !pGrass )
			continue;

		const Vector &mins = pDisp->m_BBoxMin;
		const Vector &maxs = pDisp->m_BBoxMax;
		const float radius = bDrawFar ? settings.m_flFarRadius : settings.m_flNearRadius;
		const float radiusSqr = bDrawFar ? settings.m_flFarEndSqr : settings.m_flNearEndSqr;
		if ( CalcSqrDistanceToAABB( mins, maxs, eye ) >= radiusSqr )
			continue;

		const int minX = Floor2Int( MAX( mins.x, eye.x - radius ) / GRASS_TILE_SIZE );
		const int minY = Floor2Int( MAX( mins.y, eye.y - radius ) / GRASS_TILE_SIZE );
		const int maxX = Ceil2Int( MIN( maxs.x, eye.x + radius ) / GRASS_TILE_SIZE ) - 1;
		const int maxY = Ceil2Int( MIN( maxs.y, eye.y + radius ) / GRASS_TILE_SIZE ) - 1;
		const float nearSway = settings.m_Height.y * 1.7f + settings.m_Width.y;
		for ( int y = minY; y <= maxY; ++y )
		{
			for ( int x = minX; x <= maxX; ++x )
			{
				const Vector tileMin( MAX( mins.x, float( x * GRASS_TILE_SIZE ) ),
					MAX( mins.y, float( y * GRASS_TILE_SIZE ) ), mins.z );
				const Vector tileMax( MIN( maxs.x, float( ( x + 1 ) * GRASS_TILE_SIZE ) ),
					MIN( maxs.y, float( ( y + 1 ) * GRASS_TILE_SIZE ) ), maxs.z );
				const float distanceSqr = CalcSqrDistanceToAABB( tileMin, tileMax, eye );
				if ( distanceSqr >= radiusSqr )
					continue;
				const Vector farthest( MAX( fabsf( tileMin.x - eye.x ), fabsf( tileMax.x - eye.x ) ),
					MAX( fabsf( tileMin.y - eye.y ), fabsf( tileMax.y - eye.y ) ),
					MAX( fabsf( tileMin.z - eye.z ), fabsf( tileMax.z - eye.z ) ) + 0.18f );
				const bool bTileDrawFar = bDrawFar && farthest.LengthSqr() > settings.m_flFarStartSqr;
				const float sway = nearSway + ( bTileDrawFar ? ( GRASS_FAR_WIDTH_SCALE - 1.0f ) * settings.m_Width.y : 0.0f );
				if ( g_Frustum.CullBox( tileMin - Vector( sway, sway, 1.0f ), tileMax + Vector( sway, sway, settings.m_Height.y ) ) )
					continue;
				const GrassTile_t tile = { pDisp, pGrass, patchSettings.Count() - 1, x, y, distanceSqr, bTileDrawFar };
				tiles.AddToTail( tile );
			}
		}
	}

	tiles.Sort( CompareGrassTiles );
	GrassDrawBatch batch( pContext );
	int budget = GRASS_DRAW_LIMIT;
	FOR_EACH_VEC( tiles, i )
	{
		const GrassTile_t &tile = tiles[i];
		const GrassSettings_t &tileSettings = patchSettings[tile.m_nSettingsIndex];
		if ( tile.m_flDistanceSqr >= tileSettings.m_flNearEndSqr )
			continue;
		budget -= DrawGrassTile( batch, tile, tileSettings, eye, budget, false );
		if ( !budget )
			break;
	}
	if ( bDrawFar )
	{
		budget = GRASS_FAR_DRAW_LIMIT;
		int tileBudget = GRASS_FAR_CACHE_SIZE;
		FOR_EACH_VEC( tiles, i )
		{
			const GrassTile_t &tile = tiles[i];
			if ( !tile.m_bDrawFar )
				continue;
			budget -= DrawGrassTile( batch, tile, patchSettings[tile.m_nSettingsIndex], eye, budget, true );
			if ( !budget || !--tileBudget )
				break;
		}
	}
	batch.Flush();
}

#endif
