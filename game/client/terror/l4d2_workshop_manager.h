#ifndef L4D2_WORKSHOP_MANAGER_H
#define L4D2_WORKSHOP_MANAGER_H
#ifdef _WIN32
#pragma once
#endif

#include "igamesystem.h"

class CL4D2WorkshopManager : public CAutoGameSystem
{
public:
	CL4D2WorkshopManager();
	void PostInit() OVERRIDE;
	bool RegisterAddonDirectory();
};

CL4D2WorkshopManager &L4D2WorkshopManager();

#endif
