#ifndef _INLCUDE_C_ASW_SHIELDBUG_H
#define _INLCUDE_C_ASW_SHIELDBUG_H

#include "c_asw_alien.h"

class C_ASW_Shieldbug : public C_ASW_Alien
{
public:
	DECLARE_CLASS( C_ASW_Shieldbug, C_ASW_Alien );
	DECLARE_CLIENTCLASS();
	DECLARE_PREDICTABLE();

					C_ASW_Shieldbug();
	virtual			~C_ASW_Shieldbug();

	virtual void DoAlienFootstep( Vector &vecOrigin, float fvol );
	
private:
	C_ASW_Shieldbug( const C_ASW_Shieldbug & ); // not defined, not accessible	
};

#endif /* _INLCUDE_C_ASW_SHIELDBUG_H */