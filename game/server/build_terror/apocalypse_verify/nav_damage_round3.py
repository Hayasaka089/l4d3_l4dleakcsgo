from pathlib import Path
D={}
def get(p):
 if p not in D:
  r=Path(p).read_bytes(); D[p]=[r,r.decode('latin1').replace('\r\n','\n')]
 return D[p][1]
def put(p,s): D[p][1]=s
def sub(p,a,b,n=1):
 s=get(p); assert s.count(a)==n,(p,a,s.count(a)); put(p,s.replace(a,b))
b='game/server/'
p=b+'terror/terrorplayer.cpp'; t=b+'terror/terrorplayerthinks.cpp'; d=b+'terror/director.cpp'; sh='game/shared/terror/terrorshared.cpp'; g=b+'nav_generate.cpp'; v=b+'terror/terrornav.cpp'
# Apply Apocalypse balancing through existing profile; never disable the requested Tank one-hit kill.
for key,old,new in [('z_pounce_damage_delay','0.45','0.8'),('z_pounce_damage_interval','0.35','0.45'),('z_jockey_ride_damage_interval','0.65','0.85'),('tongue_choke_damage_interval','0.65','0.85'),('z_charger_pound_dmg','45','20'),('z_special_damage_scale','1.25','1'),('spit_damage_scale','1.75','1.2'),('spit_incap_damage_scale','0.5','-1'),('spit_bot_damage_scale','0.75','0.6'),('spit_scaling_min_scale','0.75','0.45')]:
 sub(sh,'{ "'+key+'", "'+old+'" }','{ "'+key+'", "'+new+'" }')
# Keep Expert's per-tick damage for pins; Apocalypse increases tick frequency instead of stacking factors.
sub(t,'case DIFFICULTY_APOCALYPSE:\n\t\tdamage *= 4.0f;','case DIFFICULTY_APOCALYPSE:\n\t\tdamage *= 3.0f;')
sub(t,'case DIFFICULTY_APOCALYPSE:\t\tdamage *= 4.0f;','case DIFFICULTY_APOCALYPSE:\t\tdamage *= 3.0f;')
sub(t,'// Faster ticks are already configured by the difficulty profile.\n\t\t\t\tdamage *= 2.0f;','// Faster ticks are already configured by the difficulty profile.\n\t\t\t\tdamage *= 3.0f;')
sub(t,'m_pounceDamageTimer.Start( ZombiePounceDamageInterval.GetFloat() );','m_pounceDamageTimer.Start( MAX( 0.05f, ZombiePounceDamageInterval.GetFloat() ) );')
sub(t,'m_rideDamageTimer.Start( ZombieJockeyRideDamageInterval.GetFloat() );','m_rideDamageTimer.Start( MAX( 0.05f, ZombieJockeyRideDamageInterval.GetFloat() ) );')
sub(d,'case DIFFICULTY_APOCALYPSE:\n\t\tdamage *= 80;','case DIFFICULTY_APOCALYPSE:\n\t\tdamage *= 45;')
# Preserve incap damage semantics for the shared claw calculation.
sub(d,'\tif ( target && target->IsOnASurvivorTeam() && z_common_attack_damage_override.GetFloat() > 0.0f )\n\t\treturn z_common_attack_damage_override.GetFloat();\n\n','')
sub(d,'\tfloat damage = GetBaseCommonAttackDamage();','\tif ( target && target->IsOnASurvivorTeam() && z_common_attack_damage_override.GetFloat() > 0.0f )\n\t\treturn z_common_attack_damage_override.GetFloat();\n\n\tfloat damage = GetBaseCommonAttackDamage();')
sub(p,'case DIFFICULTY_APOCALYPSE:\n\t\tflDamage *= 2.5f;','case DIFFICULTY_APOCALYPSE:\n\t\tflDamage *= 2.2f;')
# Important: CCSPlayer::AllowDamage checks lethal damage before OnTakeDamage_Alive.
# Move special and acid adjustments to the pre-base path, so the same damage
# reaches AllowDamage and the actual health subtraction. Preserve all original factors.
src=get(p); a=src.index('\tconst CTerrorPlayer *specialAttacker = ToTerrorPlayer( attacker );',src.index('int CTerrorPlayer::OnTakeDamage_Alive')); e=src.index('\n\tbool bZombieAttacker',a); special=src[a:e]; src=src[:a]+src[e:]
a=src.index('\tif( info.GetDamageType() & DMG_SPITTER_ACID )',src.index('int CTerrorPlayer::OnTakeDamage_Alive')); e=src.index('\n\t// set damage type sustained',a); acid=src[a:e]; src=src[:a]+src[e:]
# only apply pre-scale after all rejection gates; retain the original acid victim behavior
special=special.replace('ToTerrorPlayer( attacker )','ToTerrorPlayer( info.GetAttacker() )').replace('attackerTeamNumber == TEAM_ZOMBIE','specialAttacker->GetTeamNumber() == TEAM_ZOMBIE')
a=src.index('\treturn BaseClass::OnTakeDamage( info );\n}',src.index('int CTerrorPlayer::OnTakeDamage( const CTakeDamageInfo &inputInfo )'))
src=src[:a]+'''	// Resolve special/acid damage BEFORE CCSPlayer::AllowDamage checks incapacitation.
	// Applying this afterwards could kill a survivor even though the original hit was
	// judged nonlethal. Do not run the multipliers again in OnTakeDamage_Alive.
'''+special+'\n'+acid+'\n'+src[a:]
put(p,src)
# Tank one-hit still requires actual Tank attacker, not a generic DMG_CLUB.
sub(p,'if ( IsOnASurvivorTeam() && tank_punch_instant_kill.GetBool() &&\n\t\t     ( info.GetDamageType() & DMG_CLUB )','if ( IsOnASurvivorTeam() && tank_punch_instant_kill.GetBool() &&\n\t\t     ToTerrorPlayer( info.GetAttacker() ) && ToTerrorPlayer( info.GetAttacker() )->IsA( ZOMBIE_TANK ) &&\n\t\t     ( info.GetDamageType() & DMG_CLUB )')
# NAV: visibility deltas were two nested linear scans per neighbour.
# Build indices of visible area ID and (ID, visibility type), preserve source ordering
# and exact original delta semantics (including nulls and differing visibility types).
src=get(v); a=src.index('\t// add any visible areas in my list',src.index('TerrorNavArea::ComputeVisibilityDelta')); e=src.index('\n\treturn delta;',a)
put(v,src[:a]+'''	// The original implementation searched both lists for every entry (O(A*B)).
	// Index exact visibility pairs and membership independently; keep the original
	// delta order, including explicit NOT_VISIBLE overrides.
	static CUtlHashtable<uint64> otherVisibility;
	static CUtlHashtable<uint32> ownAreas;
	otherVisibility.RemoveAll();
	ownAreas.RemoveAll();

	FOR_EACH_VEC( other->m_potentiallyVisibleAreas, j )
	{
		const AreaBindInfo &entry = other->m_potentiallyVisibleAreas[j];
		if ( entry.GetArea() )
			otherVisibility.Insert( ( static_cast<uint64>(entry.GetArea()->GetID()) << 32 ) | static_cast<uint32>(entry.GetVisibilityType()) );
	}

	FOR_EACH_VEC( m_potentiallyVisibleAreas, i )
	{
		const AreaBindInfo &entry = m_potentiallyVisibleAreas[i];
		if ( !entry.GetArea() )
			continue;
		const uint32 id = entry.GetArea()->GetID();
		ownAreas.Insert( id );
		if ( !otherVisibility.HasElement( ( static_cast<uint64>(id) << 32 ) | static_cast<uint32>(entry.GetVisibilityType()) ) )
			delta.AddToTail( entry );
	}

	FOR_EACH_VEC( other->m_potentiallyVisibleAreas, j )
	{
		const AreaBindInfo &entry = other->m_potentiallyVisibleAreas[j];
		if ( entry.GetArea() && !ownAreas.HasElement( entry.GetArea()->GetID() ) )
			delta.AddToTail( AreaBindInfo( entry.GetArea(), NOT_VISIBLE ) );
	}
'''+src[e:])
# NAV: use clamped grid range; equivalent iteration order and inclusion, no out-of-bounds looping.
h=b+'nav_mesh.h'; src=get(h); a=src.index('\t\tfor( int x = originX - shiftLimit;',src.index('bool ForAllAreasInRadius')); e=src.index('\n\t\t\t\tNavAreaVector *areaVector',a)
put(h,src[:a]+'''		const int minX = MAX( 0, originX - shiftLimit );
		const int maxX = MIN( m_gridSizeX - 1, originX + shiftLimit );
		const int minY = MAX( 0, originY - shiftLimit );
		const int maxY = MIN( m_gridSizeY - 1, originY + shiftLimit );
		for ( int x = minX; x <= maxX; ++x )
		{
			for ( int y = minY; y <= maxY; ++y )
			{'''+src[e:])
# Merge scan: maintain original N/S/W/E tests and ordering. After a merge, restart
# from the earliest area that could have changed, not always index zero.
# A deletion swaps the final vector item into its index, so that index is also dirty.
src=get(g); a=src.index('void CNavMesh::MergeGeneratedAreas( void )'); e=src.index('\n}\n',a)+2; block=src[a:e]
block=block.replace('\tbool merged;','\tbool merged;\n\tint resumeIndex = 0;\n\tint mergeCount = 0;\n\tconst double mergeStart = Plat_FloatTime();\n\tconst float maxSize = GenerationStepSize * MAX( 1, nav_area_max_size.GetInt() );')
block=block.replace('FOR_EACH_VEC( TheNavAreas, it )','for ( int it = resumeIndex; it < TheNavAreas.Count(); ++it )',1)
block=block.replace('GenerationStepSize * nav_area_max_size.GetInt()','maxSize')
# Determine affected areas via both reciprocal and one-way edges. Old loaded
# areas may have incomplete inverse links, so retain original restart in incremental mode.
needle='\t\t\t\t\tarea->FinishMerge( adjArea );'
assert block.count(needle)==4
block=block.replace(needle,'''					resumeIndex = 0;
					if ( m_generationMode == GENERATE_FULL )
					{
						resumeIndex = MIN( it, adjArea->GetIndex() );
						// Incoming and outgoing neighbours can gain new connections.
						CNavArea *changed[2] = { area, adjArea };
						for ( int c = 0; c < 2; ++c )
						{
							for ( int dir = 0; dir < NUM_DIRECTIONS; ++dir )
							{
								const NavConnectVector *outgoing = changed[c]->GetAdjacentAreas( (NavDirType)dir );
								const NavConnectVector *incoming = changed[c]->GetIncomingConnections( (NavDirType)dir );
								FOR_EACH_VEC( *outgoing, n )
									resumeIndex = MIN( resumeIndex, (*outgoing)[n].area->GetIndex() );
								FOR_EACH_VEC( *incoming, n )
									resumeIndex = MIN( resumeIndex, (*incoming)[n].area->GetIndex() );
							}
						}
					}
					area->FinishMerge( adjArea );
					++mergeCount;''')
# no need for restarting earlier than resume if no further merge
block=block.replace('\twhile( merged );','\twhile( merged );\n\tMsg( "[NAV] Merged %d areas in %.3f s\\n", mergeCount, Plat_FloatTime() - mergeStart );')
put(g,src[:a]+block+src[e:])
# write only after all assertions
for f,(raw,s) in D.items():
 if s!=raw.decode('latin1').replace('\r\n','\n'):
  Path(f).write_bytes((s.replace('\n','\r\n') if b'\r\n' in raw else s).encode('latin1')); print('updated',f)

