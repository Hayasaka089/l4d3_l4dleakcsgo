// Client-side chicken. The server owns movement and activity selection;
// C_NextBotCombatCharacter supplies interpolation, animation and shadow LOD.
#include "cbase.h"
#include "c_chicken.h"
#include "c_baseplayer.h"
#include "tier0/memdbgon.h"

IMPLEMENT_CLIENTCLASS_DT( C_CChicken, DT_CChicken, CChicken )
RecvPropBool( RECVINFO( m_jumpedThisFrame ) ), RecvPropEHandle( RECVINFO( m_leader ) ),
RecvPropFloat( RECVINFO( m_interpolationInterval ) ),
RecvPropFloat( RECVINFO( m_headYaw ) ), RecvPropFloat( RECVINFO( m_headPitch ) ),
    END_RECV_TABLE()

        C_CChicken::C_CChicken()
{
	m_headYaw = m_headPitch = m_renderHeadYaw = m_renderHeadPitch = 0.0f;
	m_interpolationInterval = 0.0f;
	m_appliedInterpolationInterval = -1.0f;
	m_jumpedThisFrame = false;
	m_lastJumpState = false;
	m_lastActivity = ACT_INVALID;
	m_leader = NULL;
}

void C_CChicken::Spawn()
{
	BaseClass::Spawn();
	SetNextClientThink( CLIENT_THINK_ALWAYS );
}

void C_CChicken::OnDataChanged( DataUpdateType_t type )
{
	BaseClass::OnDataChanged( type );
	if ( m_appliedInterpolationInterval != m_interpolationInterval )
	{
		m_appliedInterpolationInterval = m_interpolationInterval;
		Interp_UpdateInterpolationAmounts( GetVarMapping() );
	}
	if ( type == DATA_UPDATE_CREATED )
	{
		m_lastJumpState = m_jumpedThisFrame;
		SetNextClientThink( CLIENT_THINK_ALWAYS );
	}

	else if ( m_lastJumpState != m_jumpedThisFrame )
	{
		// The CS receive proxy was empty. Restart the jump animation when
		// the server toggles the bit, without changing its chosen sequence.
		m_lastJumpState = m_jumpedThisFrame;
		SetCycle( 0.0f );
	}
}

float C_CChicken::GetInterpolationAmount( int flags )
{
	const float amount = BaseClass::GetInterpolationAmount( flags );
	return IsClientCreated() ? amount : MAX( amount, m_interpolationInterval );
}

void C_CChicken::ClientThink()
{
	BaseClass::ClientThink();
	float oldYaw = m_renderHeadYaw, oldPitch = m_renderHeadPitch;
	m_renderHeadYaw = Approach( m_headYaw, m_renderHeadYaw, 150.0f * gpGlobals->frametime );
	m_renderHeadPitch = Approach( m_headPitch, m_renderHeadPitch, 120.0f * gpGlobals->frametime );
	if ( fabsf( oldYaw - m_renderHeadYaw ) + fabsf( oldPitch - m_renderHeadPitch ) > 0.001f ) InvalidateBoneCache();
	Activity activity = (Activity)GetSequenceActivity( GetSequence() );
	if ( m_lastActivity != activity )
	{
		// Preserve the original spawn-activity cycle reset for custom models.
		if ( activity == ACT_CLIMB_UP )
			SetCycle( 0.0f );
		m_lastActivity = activity;
	}
	// CS birthday hats and freeze-camera antlers were disabled in the source
	// and depend on CS-only holiday assets. Normal chickens need no addon.
}

void C_CChicken::BuildTransformations( CStudioHdr *hdr, BoneVector *pos, BoneQuaternion q[],
                                      const matrix3x4_t &cameraTransform, int boneMask, CBoneBitList &boneComputed )
{
	// The supplied sirgibs chicken has a head bone but no look pose parameters.
	// Apply only the missing controllers, before building descendant transforms.
	if ( hdr && IsAlive() )
	{
		int head = LookupBone( "head" );
		if ( head >= 0 && head < hdr->numbones() && ( hdr->boneFlags( head ) & boneMask ) )
		{
			float yaw = LookupPoseParameter( "head_yaw" ) < 0 ? m_renderHeadYaw : 0.0f;
			float pitch = LookupPoseParameter( "head_pitch" ) < 0 ? m_renderHeadPitch : 0.0f;
			Quaternion rotation;
			AngleQuaternion( QAngle( pitch, yaw, 0 ), rotation );
			// Convert model-space yaw/pitch to the imported skeleton's parent axes.
			int ancestors[MAXSTUDIOBONES], count = 0;
			for ( int bone = hdr->pBone( head )->parent; bone >= 0 && bone < hdr->numbones() && count < MAXSTUDIOBONES; bone = hdr->pBone( bone )->parent )
				ancestors[count++] = bone;
			Quaternion parent( 0, 0, 0, 1 );
			for ( int i = count - 1; i >= 0; --i ) QuaternionMult( parent, q[ancestors[i]], parent );
			Quaternion inverseParent, localRotation, temp;
			QuaternionInvert( parent, inverseParent );
			QuaternionMult( inverseParent, rotation, temp );
			QuaternionMult( temp, parent, localRotation );
			QuaternionMult( localRotation, q[head], q[head] );
		}
	}
	BaseClass::BuildTransformations( hdr, pos, q, cameraTransform, boneMask, boneComputed );
}
