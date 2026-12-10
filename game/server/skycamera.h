//========= Copyright © 1996-2005, Valve Corporation, All rights reserved. ============//
//
// Purpose: Resource collection entity
//
// $NoKeywords: $
//=============================================================================//

#ifndef SKYCAMERA_H
#define SKYCAMERA_H

#ifdef _WIN32
#pragma once
#endif

class CSkyCamera;

//=============================================================================
//
// Sky Camera Class
//
class CSkyCamera : public CLogicalEntity
{
	DECLARE_CLASS( CSkyCamera, CLogicalEntity );

public:

	DECLARE_DATADESC();
	CSkyCamera();
	~CSkyCamera();
	virtual void Spawn( void );
	virtual void Activate();

	void InputActivateSkybox( inputdata_t &inputdata );

public:
	sky3dparams_t	m_skyboxData;
	bool			m_bUseAngles;
#ifdef TERROR
	bool m_bEnvironmentOnly;
	bool m_bClipNearSpecified;
	bool KeyValue( const char *key, const char *value ) override;
#endif
	CSkyCamera		*m_pNext;
};


//-----------------------------------------------------------------------------
// Retrives the current skycamera
//-----------------------------------------------------------------------------
CSkyCamera*		GetCurrentSkyCamera();
CSkyCamera*		GetSkyCameraList();
#ifdef TERROR
CSkyCamera *GetMapSkyCamera();
CSkyCamera *GetEnvironmentSkyCamera();
void SetEnvironmentSkyCamera( CSkyCamera *camera );
#endif


#endif // SKYCAMERA_H
