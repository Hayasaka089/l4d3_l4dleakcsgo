"""Regressions for the staged destruction render and collision paths."""
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
header = (ROOT/'game/client/terror/Destructible.h').read_text()
client = (ROOT/'game/client/terror/Destructible.cpp').read_text()
view = (ROOT/'game/client/viewrender.cpp').read_text()
server = (ROOT/'game/server/terror/Destructible.cpp').read_text()

override = header.split('GetClientModelRenderable() OVERRIDE',1)[1].split('\n\t}',1)[0]
assert 'UsesFractureMesh() || m_crackStage > 0 ? NULL : BaseClass::GetClientModelRenderable()' in override
assert 'm_cutCount > 0 || m_fragmentParent.IsValid() || m_charAmount > 0' in header
fast = view.split('static void DrawOpaqueRenderables_DrawBrushModels(',1)[1].split(
    'static void DrawOpaqueRenderables_DrawStaticProps(',1)[0]
assert 'if ( !pModelRenderable )' in fast
assert 'pBrushEntities[nRemainingBrushes++] = itEntity;' in fast
assert 'DrawOpaqueRenderable( pEntity->m_pRenderable' in fast
assert 'GetRenderBounds( Vector &mins, Vector &maxs )' in client
assert 'mins = m_geometryMins; maxs = m_geometryMaxs;' in client
assert 'exterior = modelMaterials[0]' not in client
assert 'textureVecsTexelsPerWorldUnits' in client
assert 'CollectSurfacePatches( authored, face, patches )' in client
assert 'coreTexture' not in client
assert 'base->GetTextureValue()->GetName()' in client
assert 'STUDIO_SHADOWDEPTHTEXTURE' in client and 's_surfaceCache.ForDepth( ambientDepth )' in client
assert 'EnsureGeometry( true )' in client
collision = client.split('bool C_Destructible::TestCollision(', 1)[1].split('void C_Destructible::DrawCracks(', 1)[0]
assert 'if ( ThreadInMainThread() )\n\t\tEnsureGeometry( true );' in collision
assert 'AUTO_LOCK( m_collisionMutex );' in collision
assert '!m_collision || m_cachedVersion != m_version' in collision
assert 'CreateStaticMesh(' not in client and 'DestroyStaticMesh(' not in client
assert 'GetDynamicMeshEx( format, true, NULL, NULL, material )' in client
assert 'material->GetVertexFormat() & ~VERTEX_FORMAT_COMPRESSED' in client
assert 'GetMaxVerticesToRender( material )' in client and 'GetMaxIndicesToRender()' in client
assert 'if ( capacity < 3 ) continue;' in client
assert 'builder.Begin( mesh, MATERIAL_TRIANGLES, vertices / 3 )' in client
assert 'SetNumBoneWeights( 0 )' in client and 'SetNumBoneWeights( previousBones )' in client
signature = server.split('uint64 signature =',1)[1].split('cachedSignature = signature;',1)[0]
assert 'if ( !cells[i]->Attached() )' in signature
assert 'DestructionGeometry::SolveSupport' in server
assert 'SetCollisionGroup( COLLISION_GROUP_DEBRIS )' not in server
assert 'SetCollisionGroup( COLLISION_GROUP_NONE )' in server
impact = server.split('void CDestructible::VPhysicsCollision(', 1)[1].split('void CDestructible::InputEnable(', 1)[0]
assert 'other->IsPlayer() && body && incoming.z < -30.0f' in impact
assert 'PhysCallbackSetVelocity( body, side *' in impact
rebuild = server.split('bool CDestructible::RebuildRuntime()', 1)[1].split('int CDestructible::UpdateTransmitState()', 1)[0]
assert rebuild.index('if ( !DestructionCollision::OverlapsPlayerHull(') < rebuild.index('physenv->CreatePolyObject(')
shadow = (ROOT/'game/shared/baseplayer_shared.cpp').read_text(encoding='latin1').split(
    'void CBasePlayer::VPhysicsShadowUpdate(', 1)[1].split('// assume vphysics', 1)[0]
assert 'if ( touchingRubble && !touchingOtherMover && !IsRideablePhysics( pPhysGround ) )' in shadow
assert shadow.index('if ( !trace.startsolid && !trace.allsolid )') < shadow.index('pPhysics->SetPosition(')
assert 'size_t triangle[3] = { 0, j + 1, j };' in client
renderbox = (ROOT/'tier2/renderutils.cpp').read_text().split('void RenderBoxInternal(',1)[1].split('void RenderBox(',1)[0]
assert renderbox.index('p[i2].Base()') < renderbox.index('p[i1].Base()')
assert 'm_renderVersion != m_version' in client
assert 'm_renderBatches.swap( replacement )' in client
assert 'return 0; // A stale surface' in client
assert 'm_fragmentParent->RemovedGeometry( m_fragmentCut, debris )' in client
assert 'if ( !work.ready )' in server and 'work.nextJ++' in server
assert 'destruction_graph_ms.GetFloat()' in server and 'SetStructureBusy( group, true )' in server
assert 'Attached() && !StructureBusy( m_group )' in server
assert 'destruction_breach_interval' in server and 'nextBreach[slot]' in server
breach = server.split('CON_COMMAND_F( destruction_breach,',1)[1].split('CON_COMMAND_F(',1)[0]
assert 'cell->Attached()' in breach and 'cell->LocalizedDamage(' in breach
assert 'DestructionImpulse(' not in breach
assert 'MASK_SHOT, &filter, &hit' in breach
assert 'static_cast<CDestructible *>( entity )->IsRubble()' in server
assert breach.index('targets[slot] = cell;') > breach.index('if ( !cell->Attached()')
assert 'preserveSection' in server and '!preserveSection && !m_fragmentParent.Get()' in server
assert 'm_state = 2;' in server
fragment_service = server.split('void CDestructible::ServiceFragments()',1)[1].split('bool CDestructible::RebuildRuntime()',1)[0]
assert fragment_service.index('gpGlobals->curtime >= m_fragmentDeadline') < fragment_service.index('CreateEntityByName(')
assert 'DestructionCollision::HasDebrisSupport( body )' in server
assert 'SampleBakedLight( *patch.surface, vertex.position )' in client
assert 'params->SetFloat( "$hdrcolorscale", float( gain ) );' in client
assert 's_surfaceCache.ForFracture( batch.material, lightGain )' in client
assert 'if ( baked ) light += vertex.bakedLight;' in client
shader = (ROOT/'materialsystem/stdshaders/vertexlit_and_unlit_generic_vs20.fxc').read_text()
assert 'o.color.rgb = GammaToLinear( v.vColor.rgb );' in shader
assert all(f'LinearToGamma( light.{channel} )' in client for channel in 'xyz')
draw = client.split('int C_Destructible::DrawModel(', 1)[1]
intact_draw = draw.split('if ( !UsesFractureMesh() )', 1)[1].split('return drawn;', 1)[0]
assert intact_draw.index('BaseClass::DrawModel(') < intact_draw.index('DrawCracks( flags )')
crack = server.split('void CDestructible::UpdateCrack()', 1)[1].split('void CDestructible::Service()', 1)[0]
assert 'if ( damage < threshold ) return;' in crack
assert 'ClipRayToEntity(' in crack
assert all(call not in crack for call in ('EnableMotion(', 'RebuildRuntime(', 'ServiceFragments('))
service = server.split('void CDestructible::Service()', 1)[1].split('void CDestructible::', 1)[0]
assert service.index('UpdateCrack();') < service.index('m_damage >= m_resistance &&') < service.index('m_crackStage = 0;')
assert 'const float pressure = damage / MAX( m_resistance, 1.0f );' in server
assert 'FClassnameIs( info.GetInflictor(), "weapon_tank_claw" )' in server
assert 'speed < m_impactMinSpeed' in server
ragdoll = (ROOT/'game/server/physics_prop_ragdoll.cpp').read_text(encoding='latin1')
landing = ragdoll.split('void CSurvivorFallBody::VPhysicsCollision(', 1)[1].split('void CSurvivorFallBody::SweepFloor(', 1)[0]
sweep = ragdoll.split('void CSurvivorFallBody::SweepFloor(', 1)[1].split('bool CSurvivorFallBody::SampleSupportingContacts(', 1)[0]
assert 'event->preVelocity[index] - event->preVelocity[!index]' in landing
assert 'QueuePhysicsImpact( this, GetOwnerEntity(), contact, relativeVelocity, closingSpeed, m_bodyMass )' in landing
assert 'QueuePhysicsImpact( this, GetOwnerEntity(), contact, velocity, closingSpeed, m_bodyMass )' in sweep
assert 'm_bodyMass += piece->GetMass()' in ragdoll
assert 'IsSurvivorFallRagdoll( striker )' in impact
queued_impact = impact.split('void CDestructible::QueuePhysicsImpact(', 1)[1]
assert 'gpGlobals->curtime - m_lastCollision < m_impactCooldown' in queued_impact
assert 's_collisionRetirement.QueueImpact( this, info, radius )' in queued_impact
assert 'RebuildRuntime(' not in queued_impact
assert 'info.GetDamage() > impact.info.GetDamage()' in server
post_physics = server.split('void FrameUpdatePostEntityThink() OVERRIDE', 1)[1].split('void LevelShutdownPostEntity()', 1)[0]
assert 'impacts.Swap( pendingImpacts )' in post_physics
assert post_physics.index('ApplyPhysicsImpact( impact.info, impact.radius )') < post_physics.index('brush->Service()')
assert 'm_runtimeRadius * 1.8f' in service
surface_material = client.split('IMaterial *ForFracture(', 1)[1].split('template<class T>', 1)[0]
assert 'FindProceduralMaterial(' in surface_material and 'material->GetNumPasses()' in surface_material
assert 'if ( vertex.interior )' in client and 'light *= cutLightLimit / brightest' in client
assert 'm_waterExtinguishes && ( UTIL_PointContents( ignition, MASK_WATER )' in server
burn = server.split('void CDestructible::ServiceBurn()',1)[1].split('void CDestructible::InputExtinguish',1)[0]
assert 'QueueDetach(' not in burn and 'UTIL_Remove(' not in burn
assert '( contact - ignition ).LengthSqr() > Square( radius + 4 )' in burn
assert 'nearestNeighbor->ExposeToFire( this, contact )' in burn
assert 'now - m_heatSince >= .65f' in server
assert 'GetDestructionRainExposure( ignition + air * 4' in burn
assert 'm_rainWetness >= .35f' in burn
effects = (ROOT/'game/server/effects.cpp').read_text(encoding='latin1')
rain = effects.split('float GetDestructionRainExposure(', 1)[1].split('#endif', 1)[0]
assert 'PRECIPITATION_TYPE_PARTICLERAINSTORM' in rain and 'GetRenderAlpha()' in rain
assert 'func_precipitation_blocker' in rain and 'roof.startsolid' in rain and 'SURF_SKY' in rain
print('PASS: landing contacts, deferred fracture, crack overlays, material setup, lighting, and bounded debris rendering')
