#pragma once
#include "cdll_int.h"
namespace LocalSplitScreen
{
enum { MAX_LOCAL_PLAYERS = MAX_SPLITSCREEN_CLIENTS, INVALID_SLOT = -1 };
inline bool IsValidSlot(int slot) { return slot >= 0 && slot < MAX_LOCAL_PLAYERS; }
inline bool IsHudPlayerView(int player, int engineViewEntity, bool localSplit, int activePlayer)
{
    return player > 0 && player == (localSplit ? activePlayer : engineViewEntity);
}
}
abstract_class ITerrorLocalPlayerContext
{
public:
	virtual int GetActiveSlot() const = 0;
	virtual bool SetActiveSlot( int nSlot ) = 0;
	virtual int GetPlayerEntityIndex( int nSlot ) const = 0;
	virtual bool IsSlotConnected( int nSlot ) const = 0;
	virtual int GetConnectedCount() const = 0;
};

class CTerrorActiveLocalPlayerGuard
{
public:
	CTerrorActiveLocalPlayerGuard( ITerrorLocalPlayerContext *pContext, int nSlot ) :
		m_pContext( pContext ), m_nPrevious( pContext ? pContext->GetActiveSlot() : 0 ),
		m_bSelected( pContext ? pContext->SetActiveSlot( nSlot ) : nSlot == 0 ) {}
	~CTerrorActiveLocalPlayerGuard()
	{
		if ( m_pContext && m_bSelected && !m_pContext->SetActiveSlot( m_nPrevious ) )
			m_pContext->SetActiveSlot( 0 );
	}
	bool IsValid() const { return m_bSelected; }
private:
	CTerrorActiveLocalPlayerGuard( const CTerrorActiveLocalPlayerGuard & );
	CTerrorActiveLocalPlayerGuard &operator=( const CTerrorActiveLocalPlayerGuard & );
	ITerrorLocalPlayerContext *m_pContext;
	int m_nPrevious;
	bool m_bSelected;
};

extern ITerrorLocalPlayerContext *g_pTerrorLocalPlayerContext;
