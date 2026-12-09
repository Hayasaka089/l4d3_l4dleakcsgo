//========= Copyright © 1996-2005, Valve Corporation, All rights reserved. ============//
//
// Purpose: 
//
//=============================================================================//

#ifndef USERMESSAGES_H
#define USERMESSAGES_H
#ifdef _WIN32
#pragma once
#endif

#include <utldict.h>
#include <utlvector.h>
#include <bitbuf.h>
#ifdef CLIENT_DLL
#include "tier1/utlmap.h"
#include "tier1/utldelegate.h"
#include "networksystem/inetworksystem.h"
#ifdef TYPE_BOOL
#undef TYPE_BOOL
#endif
#include <google/protobuf/message.h>
class IUserMessageBinder;
#endif


// Client dispatch function for usermessages
typedef void (*pfnUserMsgHook)(bf_read &msg);

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
class CUserMessage
{
	public:
		// byte size of message, or -1 for variable sized
		int				size;	
		const char		*name;
		// Client only dispatch function for message
		CUtlVector<pfnUserMsgHook>	clienthooks[ MAX_SPLITSCREEN_PLAYERS ];
};

//-----------------------------------------------------------------------------
// Purpose: Interface for registering and dispatching usermessages
// Shred code creates same ordered list on client/server
//-----------------------------------------------------------------------------
class CUserMessages
{
public:
	
	CUserMessages();
	~CUserMessages();
	
	// Returns -1 if not found, otherwise, returns appropriate index
	int		LookupUserMessage( const char *name );
	int		GetUserMessageSize( int index );
	const char *GetUserMessageName( int index );
	bool	IsValidIndex( int index );

	// Server only
	void	Register( const char *name, int size );

	// Client only
	void	HookMessage( const char *name, pfnUserMsgHook hook );
	bool	DispatchUserMessage( int msg_type, bf_read &msg_data );
#ifdef CLIENT_DLL
	// Native protobuf dispatch, separate ID space from registered legacy names.
	bool	DispatchUserMessage( int msg_type, int32 nPassthroughFlags, int size, const void *msg );
	void	BindMessage( IUserMessageBinder *pMessageBinder );
	bool	UnbindMessage( IUserMessageBinder *pMessageBinder );
#endif

private:

	CUtlDict< CUserMessage*, int >	m_UserMessages;
#ifdef CLIENT_DLL
	typedef CCopyableUtlVector< IUserMessageBinder * > UserMessageBinderVec_t;
	typedef CUtlMap< int, CCopyableUtlVectorFixed< UserMessageBinderVec_t, MAX_SPLITSCREEN_PLAYERS > > UserMessageHandlerMap_t;
	UserMessageHandlerMap_t m_UserMessageBinderMap;
#endif
};

extern CUserMessages *usermessages;

#ifdef CLIENT_DLL
extern CUserMessages *UserMessages();

// Native protobuf binding contract recovered from old-parent. Existing bf_read
// registration remains independent.
class IUserMessageBinder
{
public:
	virtual ~IUserMessageBinder() = 0;
	virtual int GetType() const = 0;
	virtual ::google::protobuf::Message *Parse( int32 nPassthroughFlags, const void *msg, int size, bool &bSilentIgnore ) = 0;
	virtual bool Invoke( ::google::protobuf::Message const *msg ) = 0;
	virtual const CUtlAbstractDelegate &GetAbstractDelegate() = 0;
};

class CUserMessageBinder
{
public:
	CUserMessageBinder() : m_pBind( NULL ) {}
	~CUserMessageBinder() { delete m_pBind; }

	template< int msgType, typename PB_OBJECT_TYPE >
	void Bind( CUtlDelegate< bool ( const PB_OBJECT_TYPE & obj ) > handler )
	{
		delete m_pBind;
		m_pBind = new BindParams< msgType, PB_OBJECT_TYPE, 0 >( handler );
	}

	template< int msgType, typename PB_OBJECT_TYPE >
	void BindRealtimePassthrough( CUtlDelegate< bool ( const PB_OBJECT_TYPE & obj ) > handler )
	{
		delete m_pBind;
		m_pBind = new BindParams< msgType, PB_OBJECT_TYPE, 1 >( handler );
	}

	void Unbind()
	{
		delete m_pBind;
		m_pBind = NULL;
	}
	bool IsBound() const { return m_pBind != NULL; }

private:
	template< int msgType, typename PB_OBJECT_TYPE, int32 nExpectedPassthroughInReplay >
	struct BindParams : public IUserMessageBinder
	{
		explicit BindParams( CUtlDelegate< bool ( PB_OBJECT_TYPE const &msg ) > handler )
			: m_handler( handler )
		{
			UserMessages()->BindMessage( this );
		}
		virtual ~BindParams() { UserMessages()->UnbindMessage( this ); }
		virtual int GetType() const { return msgType; }

		virtual ::google::protobuf::Message *Parse( int32 nPassthroughFlags, const void *msg, int size, bool &bSilentIgnore )
		{
			if ( size < 0 || size > NET_MAX_PAYLOAD || ( size && !msg ) )
				return NULL;

			// Engine marks real-time passthrough explicitly. The imported client
			// does not yet contain the old-parent HLTV replay state provider.
			if ( nPassthroughFlags != 0 && nPassthroughFlags != nExpectedPassthroughInReplay )
			{
				bSilentIgnore = true;
				return NULL;
			}

			::google::protobuf::Message *pMsg = new PB_OBJECT_TYPE();
			if ( !pMsg->ParseFromArray( msg, size ) )
			{
				delete pMsg;
				return NULL;
			}
			return pMsg;
		}

		virtual bool Invoke( ::google::protobuf::Message const *msg )
		{
			return msg && m_handler( static_cast< PB_OBJECT_TYPE const & >( *msg ) );
		}
		virtual const CUtlAbstractDelegate &GetAbstractDelegate()
		{
			return m_handler.GetAbstractDelegate();
		}

		CUtlDelegate< bool ( PB_OBJECT_TYPE const &obj ) > m_handler;
	};
	CUserMessageBinder( const CUserMessageBinder & );
	CUserMessageBinder &operator=( const CUserMessageBinder & );
	IUserMessageBinder *m_pBind;
};
#endif

#endif // USERMESSAGES_H
