from pathlib import Path
import re
D={}
def get(p):
 if p not in D:
  r=Path(p).read_bytes(); D[p]=[r,r.decode('latin1').replace('\r\n','\n')]
 return D[p][1]
def put(p,s): D[p][1]=s
def sub(p,a,b,count=None):
 s=get(p); n=s.count(a); assert n and (count is None or n==count),(p,a,n); put(p,s.replace(a,b))
base='game/server/'
p=base+'terror/terrorplayerthinks.cpp'; q=base+'terror/terrorplayer.cpp'; shared='game/shared/terror/terrorshared.cpp'
# 20 damage / .65s = 30.77 DPS, just above Expert's 30, with more time between lethal hits.
sub(p,'case DIFFICULTY_APOCALYPSE:\n\t\t\t\tdamage *= 4.0f;','case DIFFICULTY_APOCALYPSE:\n\t\t\t\t// Faster ticks are already configured by the difficulty profile.\n\t\t\t\tdamage *= 2.0f;',1)
sub(q,'excluding Tank, Witch and acid','excluding Tank, Witch, acid and tongue choke',1)
sub(q,'!( info.GetDamageType() & DMG_SPITTER_ACID ) )\n\t\tinfo.ScaleDamage( z_special_damage_scale.GetFloat() );','!( info.GetDamageType() & ( DMG_SPITTER_ACID | DMG_CHOKE ) ) )\n\t\tinfo.ScaleDamage( z_special_damage_scale.GetFloat() );',1)
# Guard choke tick against invalid ownership and ensure the timer cannot tick every frame with zero interval.
sub(p,'if ( IsHangingFromTongue() )\t// hanging from a ledge, or at the smoker','CTerrorPlayer *owner = GetTongueOwner();\n\tif ( !owner || !IsTongueVictim() || owner->GetTongueVictim() != this )\n\t\treturn;\n\n\tif ( IsHangingFromTongue() )\t// hanging from a ledge, or at the smoker',1)
sub(p,'m_chokeTimer.Start( TongueChokeDamageInterval.GetFloat() );','m_chokeTimer.Start( MAX( 0.05f, TongueChokeDamageInterval.GetFloat() ) );',1)
sub(p,'m_tongueDragDamageTimer.Start( TongueChokeDamageInterval.GetFloat() );','m_tongueDragDamageTimer.Start( MAX( 0.05f, TongueChokeDamageInterval.GetFloat() ) );',1)
# NAV generation time budget, independent from ordinary gameplay.
m=base+'nav_mesh.cpp'; g=base+'nav_generate.cpp'; h=base+'nav_mesh.h'; n=base+'nav_node.cpp'; nh=base+'nav_node.h'; terr=base+'terror/terrornav.cpp'
sub(m,'int g_DebugPathfindCounter = 0;','static ConVar nav_generate_time_budget_ms( "nav_generate_time_budget_ms", "120", FCVAR_CHEAT, "CPU time budget per frame during NAV generation, in milliseconds", true, 5.0f, true, 500.0f );\n\nint g_DebugPathfindCounter = 0;',1)
sub(m,'UpdateGeneration( 0.03 );','UpdateGeneration( nav_generate_time_budget_ms.GetFloat() * 0.001f );',1)
# Node geometry: the upward center hull is invariant for all four corners.
sub(nh,'void CheckCrouch( void );','void CheckCrouch( void );\n\tbool m_generationGeometryChecked;\n\tunsigned char m_crouchCellValidity; // 0 unknown, 1 valid, 2 blocked',1)
sub(nh,'float *groundHeightAboveNode );','float *groundHeightAboveNode, float maxHeight );',1)
sub(n,'m_groundHeightAboveNode[ i ]', 'm_groundHeightAboveNode[ i ]') if False else None
sub(n,'m_isBlocked[ i ] = false;','m_isBlocked[ i ] = false;\n\t\tm_groundHeightAboveNode[ i ] = 0.0f;',1)
sub(n,'m_isOnDisplacement = isOnDisplacement;','m_isOnDisplacement = isOnDisplacement;\n\tm_generationGeometryChecked = false;\n\tm_crouchCellValidity = 0;',1)
sub(n,'float *groundHeightAboveNode )\n{','float *groundHeightAboveNode, float maxHeight )\n{',1)
sub(n,'Vector start( m_pos );\n\tVector end( start );\n\tend.z += JumpCrouchHeight;\n\tUTIL_TraceHull( start, end, NavTraceMins, NavTraceMaxs, MASK_ZOMBIESOLID_BRUSHONLY, &filter, &tr );\n\n\tfloat maxHeight = tr.endpos.z - start.z;','Vector start( m_pos );',1)
sub(n,'void CNavNode::CheckCrouch( void )\n{','''void CNavNode::CheckCrouch( void )
{
	// All four corner tests used the same upward sweep.
	CTraceFilterWalkableEntities filter( NULL, COLLISION_GROUP_PLAYER_MOVEMENT, WALK_THRU_EVERYTHING );
	trace_t tr;
	Vector end( m_pos );
	end.z += JumpCrouchHeight;
	UTIL_TraceHull( m_pos, end, NavTraceMins, NavTraceMaxs, MASK_ZOMBIESOLID_BRUSHONLY, &filter, &tr );
	const float maxHeight = tr.endpos.z - m_pos.z;''',1)
sub(n,'&m_groundHeightAboveNode[i] )','&m_groundHeightAboveNode[i], maxHeight )',1)
sub(n,'SetAttributes( NAV_MESH_CROUCH );','SetAttributes( GetAttributes() | NAV_MESH_CROUCH );',1)
# Replace fixed bucket node lookup with growable Valve hashtable keyed by exact float XY bits.
sub(n,'#include "tier1/utlhash.h"','#include "tier1/utlhashtable.h"',1)
src=get(n); a=src.index('class CNodeHashFuncs'); b=src.index('//--------------------------------------------------------------------------------------------------------------',a)
put(n,src[:a]+'''static uint64 NavNodeXYKey( const Vector &pos )
{
	// Preserve exact float equality, including +0/-0, without aliasing.
	uint32 x = 0, y = 0;
	if ( pos.x != 0.0f ) memcpy( &x, &pos.x, sizeof(x) );
	if ( pos.y != 0.0f ) memcpy( &y, &pos.y, sizeof(y) );
	return ( static_cast<uint64>(x) << 32 ) | y;
}

static CUtlHashtable<uint64, CNavNode *> *g_pNavNodeHash;


'''+src[b:])
sub(n,'new CUtlHash<CNavNode *, CNodeHashFuncs, CNodeHashFuncs>( 16*1024 )','new CUtlHashtable<uint64, CNavNode *>( 16*1024 )',1)
sub(n,'UtlHashHandle_t hHash = g_pNavNodeHash->Insert( this, &bDidInsert );','UtlHashHandle_t hHash = g_pNavNodeHash->Insert( NavNodeXYKey( m_pos ), this, &bDidInsert );',1)
sub(n,'static CNavNode lookup;\n\t\tlookup.m_pos = pos;\n\t\tUtlHashHandle_t hNode = g_pNavNodeHash->Find( &lookup );','UtlHashHandle_t hNode = g_pNavNodeHash->Find( NavNodeXYKey( pos ) );',1)
# One geometry check per sampled node, including standalone seeds.
sub(h,'CNavNode *AddNode( const Vector &destPos','void AnalyzeSampleNode( CNavNode *node );\n\tCNavNode *AddNode( const Vector &destPos',1)
sub(g,'\tnode->CheckCrouch();\n\n\t// determine if there\'s a cliff nearby','\tAnalyzeSampleNode( node );\n\treturn node;\n}\n\nvoid CNavMesh::AnalyzeSampleNode( CNavNode *node )\n{\n\tif ( node->m_generationGeometryChecked )\n\t\treturn;\n\tnode->m_generationGeometryChecked = true;\n\tnode->CheckCrouch();\n\n\t// determine if there\'s a cliff nearby',1)
sub(g,'\n\treturn node;\n}\n\n//--------------------------------------------------------------------------------------------------------------\ninline CNavNode *LadderEndSearch','\n}\n\n//--------------------------------------------------------------------------------------------------------------\ninline CNavNode *LadderEndSearch',1)
sub(g,'\n\t\t}\n\n\t\t//\n\t\t// Take a step from this node','\n\t\t\tOnNodeAdded( m_currentNode );\n\t\t\tAnalyzeSampleNode( m_currentNode );\n\t\t}\n\n\t\t//\n\t\t// Take a step from this node',1)
# Preserve all walkable seeds, even if an earlier one was already sampled.
sub(g,'''	if ( m_seedIdx >= m_walkableSeeds.Count() )
		return NULL;

	WalkableSeedSpot spot = m_walkableSeeds[ m_seedIdx ];
	++m_seedIdx;

	// check if a node exists at this location
	CNavNode *node = CNavNode::GetNode( spot.pos );
	if ( node )
		return NULL;

	return new CNavNode( spot.pos, spot.normal, NULL, false );''','''	while ( m_seedIdx < m_walkableSeeds.Count() )
	{
		const WalkableSeedSpot &spot = m_walkableSeeds[ m_seedIdx++ ];
		if ( !CNavNode::GetNode( spot.pos ) )
			return new CNavNode( spot.pos, spot.normal, NULL, false );
	}
	return NULL;''',1)
# Cache invariant cell hull tests across area-size passes, only during generation.
sub(g,'if ( nodeCrouch && !TestForValidCrouchArea( horizNode ) )\n\t\t\t{\n\t\t\t\treturn false;\n\t\t\t}','''if ( nodeCrouch )
			{
				if ( !IsGenerating() || horizNode->m_crouchCellValidity == 0 )
					horizNode->m_crouchCellValidity = TestForValidCrouchArea( horizNode ) ? 1 : 2;
				if ( horizNode->m_crouchCellValidity == 2 )
					return false;
			}''',1)
# Maintain original scan order but stop revisiting already covered nodes on every size pass.
sub(g,'int uncoveredNodes = CNavNode::GetListLength();\n\n\twhile( uncoveredNodes > 0 )','''int uncoveredNodes = CNavNode::GetListLength();
	CUtlVector<CNavNode *> candidates;
	candidates.EnsureCapacity( uncoveredNodes );
	for ( CNavNode *node = CNavNode::GetFirst(); node; node = node->GetNext() )
	{
		if ( !node->IsCovered() )
			candidates.AddToTail( node );
	}

	while( uncoveredNodes > 0 && candidates.Count() > 0 )''',1)
sub(g,'for( CNavNode *node = CNavNode::GetFirst(); node; node = node->GetNext() )\n\t\t{\n\t\t\tif (node->IsCovered())','FOR_EACH_VEC( candidates, it )\n\t\t{\n\t\t\tCNavNode *node = candidates[it];\n\t\t\tif (node->IsCovered())',1)
sub(g,'\n\t\tif (tryWidth >= tryHeight)\n','\n\t\tint remaining = 0;\n\t\tFOR_EACH_VEC( candidates, it )\n\t\t{\n\t\t\tif ( !candidates[it]->IsCovered() )\n\t\t\t\tcandidates[remaining++] = candidates[it];\n\t\t}\n\t\tcandidates.SetCountNonDestructively( remaining );\n\n\t\tif (tryWidth >= tryHeight)\n',1)
# Throttle progress UI and report phase wall time without dropping analysis.
sub(g,'static float lastMsgTime = 0.0f;','static float lastMsgTime = 0.0f;\nstatic double s_lastNavProgressTime = -1.0;\nstatic const char *s_lastNavProgressMessage = NULL;\nstatic double s_navPhaseStartTime = 0.0;',1)
sub(g,'lastMsgTime = 0.0f;\n\n\t// clear any previous mesh','lastMsgTime = 0.0f;\n\ts_lastNavProgressTime = -1.0;\n\ts_lastNavProgressMessage = NULL;\n\n\t// clear any previous mesh',1)
sub(g,'m_generationStartTime = Plat_FloatTime();','m_generationStartTime = Plat_FloatTime();\n\ts_navPhaseStartTime = Plat_FloatTime();')
sub(g,'lastMsgTime = 0.0f;\n\tm_generationStartTime','lastMsgTime = 0.0f;\n\ts_lastNavProgressTime = -1.0;\n\ts_lastNavProgressMessage = NULL;\n\tm_generationStartTime',1)
sub(g,'\n\tKeyValues *data = new KeyValues("data");\n\tdata->SetString( "msg",\tmsg );','\n\t// Do not allocate and send a reliable progress message on every generation frame.\n\tif ( s_lastNavProgressMessage == msg && now - s_lastNavProgressTime < 0.25 )\n\t\treturn;\n\ts_lastNavProgressTime = now;\n\ts_lastNavProgressMessage = msg;\n\n\tKeyValues *data = new KeyValues("data");\n\tdata->SetString( "msg",\tmsg );',1)
# stage timings at existing phase boundaries
for old,new in [('m_generationState = CREATE_AREAS_FROM_SAMPLES;','Sampling'),('m_generationState = FIND_HIDING_SPOTS;','Area construction'),('m_generationState = FIND_ENCOUNTER_SPOTS;','Hiding spots'),('m_generationState = FIND_SNIPER_SPOTS;','Encounter spots'),('m_generationState = FIND_EARLIEST_OCCUPY_TIMES;','Sniper spots'),('m_generationState = SAVE_NAV_MESH;','Game-specific analysis')]:
 # FIND_HIDING_SPOTS appears also in BeginAnalysis; only in UpdateGeneration
 src=get(g); start=src.index('bool CNavMesh::UpdateGeneration('); idx=src.index(old,start); indent=src[src.rfind('\n',0,idx)+1:idx]; put(g,src[:idx]+'Msg( "[NAV] '+new+': %.3f s\\n", Plat_FloatTime() - s_navPhaseStartTime );\n'+indent+'s_navPhaseStartTime = Plat_FloatTime();\n'+indent+src[idx:])
# Fix stale seed array and linear vector erase in light phase while retaining original light work.
sub(g,'s_unlitAreas.RemoveAll();\n\t\t\t\tFOR_EACH_VEC','s_unlitAreas.RemoveAll();\n\t\t\t\ts_unlitSeedAreas.RemoveAll();\n\t\t\t\tFOR_EACH_VEC',1)
sub(g,'static CUtlVector<CNavArea *> s_unlitSeedAreas;','static CUtlVector<CNavArea *> s_unlitSeedAreas;\n\tstatic CUtlVector<unsigned char> s_litArea; ',1)
sub(g,'s_unlitSeedAreas.RemoveAll();\n\t\t\t\tFOR_EACH_VEC','s_unlitSeedAreas.RemoveAll();\n\t\t\t\ts_litArea.SetCount( TheNavAreas.Count() );\n\t\t\t\tif ( s_litArea.Count() )\n\t\t\t\t\tmemset( s_litArea.Base(), 0, s_litArea.Count() );\n\t\t\t\tFOR_EACH_VEC',1)
src=get(g); a=src.index('\t\t\tint sit = 0;\n\t\t\twhile( sit < s_unlitAreas.Count() )'); b=src.index('\n\t\t\tif ( s_unlitAreas.Count() )',a)
put(g,src[:a]+'''			int unlitCount = 0;
			FOR_EACH_VEC( s_unlitAreas, sit )
			{
				CNavArea *area = s_unlitAreas[sit];
				if ( area->ComputeLighting() )
					s_litArea[area->GetIndex()] = 1;
				else
					s_unlitAreas[unlitCount++] = area;
			}
			s_unlitAreas.SetCountNonDestructively( unlitCount );
			int seedCount = 0;
			FOR_EACH_VEC( s_unlitSeedAreas, sit )
			{
				CNavArea *area = s_unlitSeedAreas[sit];
				if ( !s_litArea[area->GetIndex()] )
					s_unlitSeedAreas[seedCount++] = area;
			}
			s_unlitSeedAreas.SetCountNonDestructively( seedCount );
'''+src[b:])
sub(g,'\t\t\t\tMsg( "Post custom...\\n " );','\t\t\t\tMsg( "Post custom...\\n " );') if False else None
sub(g,'static CUtlVector<unsigned char> s_litArea; ','static CUtlVector<unsigned char> s_litArea;',1)
# Visibility cache: canonical ID pair, dynamic open-addressing, only one lookup/insert per pair.
sub(terr,'#include "tier1/utlhash.h"','#include "tier1/utlhash.h"\n#include "tier1/utlhashtable.h"',1)
src=get(terr); a=src.index('struct TerrorNavVisPair_t'); b=src.index('//--------------------------------------------------------------------------------------------------------',a)
put(terr,src[:a]+'''static uint64 TerrorNavVisPairKey( const TerrorNavArea *a, const TerrorNavArea *b )
{
	const uint32 first = MIN( a->GetID(), b->GetID() );
	const uint32 second = MAX( a->GetID(), b->GetID() );
	return ( static_cast<uint64>(first) << 32 ) | second;
}

static CUtlHashtable<uint64> *g_pTerrorNavVisPairHash;


'''+src[b:])
src=get(terr); a=src.index('\tTerrorNavVisPair_t visPair;'); b=src.index('\n\tSetupPVS();',a)
put(terr,src[:a]+'''	// Claim each unordered pair once before the workers run. Both directions
	// are still evaluated by ComputeVisToArea using the original PVS/LOS tests.
	for ( int i = collector.m_area.Count() - 1; i >= 0; --i )
	{
		bool inserted = false;
		g_pTerrorNavVisPairHash->InsertIfNotFound( TerrorNavVisPairKey( this, static_cast<TerrorNavArea *>( collector.m_area[i] ) ), &inserted );
		if ( !inserted )
			collector.m_area.FastRemove( i );
	}
'''+src[b:])
sub(terr,'m_potentiallyVisibleAreas.EnsureCapacity( g_ComputedVis.Count() );','m_potentiallyVisibleAreas.EnsureCapacity( m_potentiallyVisibleAreas.Count() + g_ComputedVis.Count() );',1)
src=get(terr); a=src.index('\n\tFOR_EACH_VEC( collector.m_area, it )',src.index('void TerrorNavArea::CustomAnalysis')); b=src.index('\n}',a); put(terr,src[:a]+src[b:])
sub(terr,'new CUtlHash<TerrorNavVisPair_t, CVisPairHashFuncs, CVisPairHashFuncs>( 16*1024 )','new CUtlHashtable<uint64>( 16*1024 )',1)
sub(terr,'void TerrorNavMesh::EndCustomAnalysis()\n{\n\tg_pTerrorNavVisPairHash->RemoveAll();\n}','void TerrorNavMesh::EndCustomAnalysis()\n{\n\tdelete g_pTerrorNavVisPairHash;\n\tg_pTerrorNavVisPairHash = NULL;\n}',1)
# Snapshot only special breakables once per server frame; original AABB test and flag semantics.
sub(terr,'''	// TODO - speed up finding breakables -- this does a brute force search through entity list for each node.  Cache the small # of breakables and
	//		search that list instead.
	FindBreakables( extent, &bTankWall, &bMobWall );''','''	// Generation runs on the server thread. Cache only qualifying breakable
	// bounds for this frame, so movers and deletions refresh on the next frame.
	struct NavGenerationWall { Vector mins, maxs; int flags; };
	static CUtlVector<NavGenerationWall> walls;
	static int cachedFrame = -1;
	if ( cachedFrame != gpGlobals->framecount || node->GetID() == 1 )
	{
		cachedFrame = gpGlobals->framecount;
		walls.RemoveAll();
		const char *classes[] = { "prop_physics", "func_breakable" };
		for ( int i = 0; i < ARRAYSIZE( classes ); ++i )
		{
			CBaseEntity *entity = NULL;
			while ( ( entity = gEntList.FindEntityByClassname( entity, classes[i] ) ) != NULL )
			{
				if ( !entity->edict() && !entity->IsEFlagSet( EFL_SERVER_ONLY ) )
					continue;
				const int flags = entity->GetSpawnFlags() & ( SF_BREAK_MOB_ONLY | SF_BREAK_HULK_ONLY );
				if ( !flags || entity->GetHealth() == 0 )
					continue;
				if ( i == 0 ? !dynamic_cast<CPhysicsProp *>( entity ) : !dynamic_cast<CBreakable *>( entity ) )
					continue;
				NavGenerationWall &wall = walls[walls.AddToTail()];
				entity->CollisionProp()->WorldSpaceAABB( &wall.mins, &wall.maxs );
				wall.flags = flags;
			}
		}
	}
	FOR_EACH_VEC( walls, it )
	{
		const NavGenerationWall &wall = walls[it];
		if ( IsBoxIntersectingBox( extent.lo, extent.hi, wall.mins, wall.maxs ) )
		{
			bMobWall |= ( wall.flags & SF_BREAK_MOB_ONLY ) != 0;
			bTankWall |= ( wall.flags & SF_BREAK_HULK_ONLY ) != 0;
			if ( bMobWall && bTankWall )
				break;
		}
	}''',1)
# free all staged data only after anchors passed
for f,(raw,s) in D.items():
 if s!=raw.decode('latin1').replace('\r\n','\n'):
  Path(f).write_bytes((s.replace('\n','\r\n') if b'\r\n' in raw else s).encode('latin1')); print('updated',f)

