#ifndef _INCLUDED_ASW_HUDELEMENT_H
#define _INCLUDED_ASW_HUDELEMENT_H
#ifdef _WIN32
#pragma once
#endif

#include "hudelement.h"

class CASW_HudElement : public CHudElement
{
public:
//	DECLARE_CLASS_SIMPLE( CASW_HudElement, CHudElement );

	CASW_HudElement( const char *pElementName );

	// Return true if this hud element should be visible in the current hud state
	virtual bool				ShouldDraw( void );
};

#endif //_INCLUDED_ASW_HUDELEMENT_H