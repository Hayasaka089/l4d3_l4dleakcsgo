#ifndef C_ASW_CLIENTRAGDOLL_H
#define C_ASW_CLIENTRAGDOLL_H
#ifdef _WIN32
#pragma once
#endif

class C_ASW_ClientRagdoll : public C_ClientRagdoll
{

public:
	C_ASW_ClientRagdoll( bool bRestoring = true );
	DECLARE_CLASS( C_ASW_ClientRagdoll, C_ClientRagdoll );
	DECLARE_DATADESC();

	virtual void ClientThink( void );
	
	float m_fASWGibTime;
	int m_iSourceEntityIndex;
};


#endif // C_ASW_CLIENTRAGDOLL_H