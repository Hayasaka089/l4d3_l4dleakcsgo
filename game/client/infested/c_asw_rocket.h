#ifndef _INCLUDED_C_ASW_ROCKET_H
#define _INCLUDED_C_ASW_ROCKET_H

#include "c_basecombatcharacter.h"

class C_ASW_Emitter;
class Beam_t;

class C_ASW_Rocket : public C_BaseCombatCharacter
{
	DECLARE_CLASS( C_ASW_Rocket, C_BaseCombatCharacter );
	DECLARE_CLIENTCLASS();
public:

	C_ASW_Rocket();
	virtual ~C_ASW_Rocket();
	virtual void OnDataChanged(DataUpdateType_t updateType);
	virtual void ClientThink();
	virtual void UpdateOnRemove();
	void CreateEmitter();
	void CreateBeamTrail();
	void ReleaseBeamTrail();

	CHandle<C_ASW_Emitter> m_hEmitter;
	Beam_t* m_pTrail;
};

#endif // _INCLUDED_C_ASW_ROCKET_H