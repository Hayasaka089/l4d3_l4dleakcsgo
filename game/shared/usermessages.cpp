//========= Copyright © 1996-2005, Valve Corporation, All rights reserved. ============//
//
// Purpose: 
//
//=============================================================================//

#include "cbase.h"
#include "usermessages.h"
#include <bitbuf.h>

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

void RegisterUserMessages( void );

//-----------------------------------------------------------------------------
// Purpose: Force registration on .dll load
// FIXME:  Should this be a client/server system?
//-----------------------------------------------------------------------------
CUserMessages::CUserMessages()
{
#ifdef CLIENT_DLL
	SetDefLessFunc( m_UserMessageBinderMap );
#endif
	// Game specific registration function;
	RegisterUserMessages();
}

CUserMessages::~CUserMessages()
{
	int c = m_UserMessages.Count();
	for ( int i = 0; i < c; ++i )
	{
		delete m_UserMessages[ i ];
	}
	m_UserMessages.RemoveAll();
#ifdef CLIENT_DLL
	m_UserMessageBinderMap.Purge();
#endif
}

//-----------------------------------------------------------------------------
// Purpose: 
// Input  : *name - 
// Output : int
//-----------------------------------------------------------------------------
int CUserMessages::LookupUserMessage( const char *name )
{
	int idx = m_UserMessages.Find( name );
	if ( idx == m_UserMessages.InvalidIndex() )
	{
		return -1;
	}

	return idx;
}

//-----------------------------------------------------------------------------
// Purpose: 
// Input  : index - 
// Output : int
//-----------------------------------------------------------------------------
int CUserMessages::GetUserMessageSize( int index )
{
	if ( index < 0 || index >= (int)m_UserMessages.Count() )
	{
		Error( "CUserMessages::GetUserMessageSize( %i ) out of range!!!\n", index );
	}

	CUserMessage *e = m_UserMessages[ index ];
	return e->size;
}

//-----------------------------------------------------------------------------
// Purpose: 
// Input  : index - 
// Output : char const
//-----------------------------------------------------------------------------
const char *CUserMessages::GetUserMessageName( int index )
{
	if ( index < 0 || index >= (int)m_UserMessages.Count() )
	{
		Error( "CUserMessages::GetUserMessageSize( %i ) out of range!!!\n", index );
	}

	return m_UserMessages.GetElementName( index );
}

//-----------------------------------------------------------------------------
// Purpose: 
// Input  : index - 
// Output : Returns true on success, false on failure.
//-----------------------------------------------------------------------------
bool CUserMessages::IsValidIndex( int index )
{
	return m_UserMessages.IsValidIndex( index );
}

//-----------------------------------------------------------------------------
// Purpose: 
// Input  : *name - 
//			size - -1 for variable size
//-----------------------------------------------------------------------------
void CUserMessages::Register( const char *name, int size )
{
	Assert( name );
	int idx = m_UserMessages.Find( name );
	if ( idx != m_UserMessages.InvalidIndex() )
	{
		Error( "CUserMessages::Register '%s' already registered\n", name );
	}

	CUserMessage * entry = new CUserMessage;
	entry->size = size;
	entry->name = name;

	m_UserMessages.Insert( name, entry );
}

//-----------------------------------------------------------------------------
// Purpose: 
// Input  : *name - 
//			hook - 
//-----------------------------------------------------------------------------
void CUserMessages::HookMessage( const char *name, pfnUserMsgHook hook )
{
#if defined( CLIENT_DLL )
	Assert( name );
	Assert( hook );

	int idx = m_UserMessages.Find( name );
	if ( idx == m_UserMessages.InvalidIndex() )
	{
		DevMsg( "CUserMessages::HookMessage:  no such message %s\n", name );
		Assert( 0 );
		return;
	}

	ASSERT_LOCAL_PLAYER_RESOLVABLE();

	int i = m_UserMessages[ idx ]->clienthooks[ GET_ACTIVE_SPLITSCREEN_SLOT() ].AddToTail();
	m_UserMessages[ idx ]->clienthooks[GET_ACTIVE_SPLITSCREEN_SLOT()][i] = hook;

#else
	Error( "CUserMessages::HookMessage called from server code!!!\n" );
#endif
}

// TERROR: debugging
#if defined( CLIENT_DLL )
ConVar net_showusermessages( "net_showusermessages", "0", FCVAR_CHEAT );
#endif

//-----------------------------------------------------------------------------
// Purpose: 
// Input  : *pszName - 
//			iSize - 
//			*pbuf - 
// Output : Returns true on success, false on failure.
//-----------------------------------------------------------------------------
bool CUserMessages::DispatchUserMessage( int msg_type, bf_read &msg_data )
{
#if defined( CLIENT_DLL )
	if ( msg_type < 0 || msg_type >= (int)m_UserMessages.Count() )
	{
		DevMsg( "CUserMessages::DispatchUserMessage:  Bogus msg type %i (max == %i)\n", msg_type, m_UserMessages.Count() );
		Assert( 0 );
		return false;
	}

	CUserMessage *entry = m_UserMessages[ msg_type ];

	if ( !entry )
	{
		DevMsg( "CUserMessages::DispatchUserMessage:  Missing client entry for msg type %i\n", msg_type );
		Assert( 0 );
		return false;
	}

	int nSlot = GET_ACTIVE_SPLITSCREEN_SLOT();

	if ( entry->clienthooks[nSlot].Count() == 0 )
	{
		// not hooking a usermessage is acceptable, pretend we parsed it
		return true;
	}

	// TERROR: debugging
	if ( net_showusermessages.GetBool() )
	{
		Msg( "msg %s (up to %d bytes, %d bits)\n", entry->name, msg_data.GetNumBytesLeft(), msg_data.GetNumBitsLeft() );
	}

	for (int i = 0; i < entry->clienthooks[nSlot].Count(); i++  )
	{
		bf_read msg_copy = msg_data;

		pfnUserMsgHook hook = entry->clienthooks[nSlot][i];
		(*hook)( msg_copy );
#ifdef TERROR
		if ( msg_copy.IsOverflowed() )
			Warning( "Terror user message %s read past its payload\n", entry->name );
#endif
	}
	return true;
#else
	Error( "CUserMessages::DispatchUserMessage called from server code!!!\n" );
	return false;
#endif
}

#ifdef CLIENT_DLL
// Native protobuf user-message registry (old-parent dispatch contract).
static ConVar cl_show_usermessage( "cl_show_usermessage", "0", 0,
	"Show incoming native user messages (2 also dumps contents)." );

IUserMessageBinder::~IUserMessageBinder() {}

bool CUserMessages::DispatchUserMessage( int msg_type, int32 nPassthroughFlags, int size, const void *msg )
{
	UserMessageHandlerMap_t::IndexType_t index = m_UserMessageBinderMap.Find( msg_type );
	if ( index == UserMessageHandlerMap_t::InvalidIndex() )
	{
		DevMsg( "CUserMessages::DispatchUserMessage: Unknown native msg type %i\n", msg_type );
		return true;
	}
	const int nSlot = GET_ACTIVE_SPLITSCREEN_SLOT();
	if ( nSlot < 0 || nSlot >= MAX_SPLITSCREEN_PLAYERS )
		return false;

	UserMessageBinderVec_t &handlers = m_UserMessageBinderMap.Element( index )[nSlot];
	if ( !handlers.Count() || !handlers[0] )
		return true;

	bool bSilentIgnore = false;
	::google::protobuf::Message *pMsg = handlers[0]->Parse( nPassthroughFlags, msg, size, bSilentIgnore );
	if ( bSilentIgnore )
	{
		delete pMsg;
		return true;
	}
	if ( !pMsg )
	{
		DevMsg( "CUserMessages::DispatchUserMessage: Parse error msg type=%i\n", msg_type );
		return false;
	}
	if ( cl_show_usermessage.GetBool() )
	{
		Msg( "DispatchUserMessage - %s(%d) bytes: %d\n", pMsg->GetTypeName().c_str(), msg_type, pMsg->ByteSize() );
		if ( cl_show_usermessage.GetInt() > 1 )
			Msg( "%s", pMsg->DebugString().c_str() );
	}

	bool result = true;
	FOR_EACH_VEC( handlers, i )
	{
		IUserMessageBinder *h = handlers[i];
		if ( h )
			result = h->Invoke( pMsg );
		if ( !result )
			break;
	}
	delete pMsg;
	return result;
}

void CUserMessages::BindMessage( IUserMessageBinder *pMessageBinder )
{
	if ( !pMessageBinder )
		return;

	ASSERT_LOCAL_PLAYER_RESOLVABLE();
	const int slot = GET_ACTIVE_SPLITSCREEN_SLOT();
	if ( slot < 0 || slot >= MAX_SPLITSCREEN_PLAYERS )
		return;

	const int message = pMessageBinder->GetType();
	UserMessageHandlerMap_t::IndexType_t index = m_UserMessageBinderMap.Find( message );
	if ( index == UserMessageHandlerMap_t::InvalidIndex() )
	{
		index = m_UserMessageBinderMap.Insert( message );
		m_UserMessageBinderMap.Element( index ).SetCount( MAX_SPLITSCREEN_PLAYERS );
	}
	m_UserMessageBinderMap.Element( index )[slot].AddToTail( pMessageBinder );
}

bool CUserMessages::UnbindMessage( IUserMessageBinder *pMessageBinder )
{
	if ( !pMessageBinder )
		return true;

	UserMessageHandlerMap_t::IndexType_t index = m_UserMessageBinderMap.Find( pMessageBinder->GetType() );
	if ( index == UserMessageHandlerMap_t::InvalidIndex() )
		return false;

	for ( int split = 0; split < MAX_SPLITSCREEN_PLAYERS; ++split )
	{
		UserMessageBinderVec_t &handlers = m_UserMessageBinderMap.Element( index )[split];
		FOR_EACH_VEC( handlers, i )
		{
			if ( handlers[i] == pMessageBinder )
			{
				handlers.Remove( i );
				return true;
			}
		}
	}
	return false;
}

CUserMessages *UserMessages()
{
	return usermessages;
}
#endif

// Singleton
static CUserMessages g_UserMessages;
// Expose to rest of .dll
CUserMessages *usermessages = &g_UserMessages;
