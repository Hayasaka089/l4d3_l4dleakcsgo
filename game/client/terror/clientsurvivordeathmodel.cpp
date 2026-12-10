//========= Copyright © 1996-2009, Valve Corporation, All rights reserved. ============//
//=====================================================================================//

#include "cbase.h"
#include "clientsurvivordeathmodel.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

//--------------------------------------------------------------------------------------------------------
IMPLEMENT_CLIENTCLASS_DT(C_SurvivorDeathModel, DT_SurvivorDeathModel, CSurvivorDeathModel)
	RecvPropInt( RECVINFO(m_nCharacterType)),
	RecvPropEHandle( RECVINFO( m_hCorpseRagdoll ) ),
END_RECV_TABLE()

CUtlVector< C_SurvivorDeathModel * > g_DeadSurvivors;

//--------------------------------------------------------------------------------------------------------
C_SurvivorDeathModel::C_SurvivorDeathModel()
{
	g_DeadSurvivors.AddToTail( this );
}

//--------------------------------------------------------------------------------------------------------
C_SurvivorDeathModel::~C_SurvivorDeathModel()
{
	g_DeadSurvivors.FindAndRemove( this );
}

//--------------------------------------------------------------------------------------------------------
C_TerrorPlayer *C_SurvivorDeathModel::GetPlayer( void )
{
	C_TerrorPlayer *owner = ToTerrorPlayer( GetOwnerEntity() );
	return owner && owner->IsOnASurvivorTeam() && owner->GetCharacter() == m_nCharacterType ? owner : NULL;
}

int C_SurvivorDeathModel::DrawModel( int flags, const RenderableInstance_t &instance )
{
	// Both native glow passes explicitly draw the death-model proxy.
	// Delegate those draws to the actual corpse without rendering a duplicate.
	C_BaseEntity *body = m_hCorpseRagdoll.Get();
	if ( body )
		return body->IsDormant() ? 0 : body->DrawModel( flags, instance );
	if ( IsEffectActive( EF_NODRAW ) )
		return 0;
	return BaseClass::DrawModel( flags, instance );
}

//------------------------------------------------------------------------------
// old school
//------------------------------------------------------------------------------
void C_SurvivorDeathModel::ReceiveMessage( int classID, bf_read &msg )
{
	if ( classID != GetClientClass()->m_ClassID )
	{
		// message is for subclass
		BaseClass::ReceiveMessage( classID, msg );
		return;
	}

	// do shock animation
	int sequence = SelectWeightedSequence( ACT_TERROR_DEFIBRILLATOR_SHOCK );
	ResetSequence( sequence );
	SetCycle( 0.0f );
}