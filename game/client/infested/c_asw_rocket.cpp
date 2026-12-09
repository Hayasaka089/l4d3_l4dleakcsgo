#include "cbase.h"
#include "c_asw_rocket.h"
#include "c_asw_generic_emitter_entity.h"
#include "iviewrender_beams.h"
#include "beamdraw.h"
#include "engine/ivmodelinfo.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

IMPLEMENT_CLIENTCLASS_DT(C_ASW_Rocket, DT_ASW_Rocket, CASW_Rocket)
	
END_RECV_TABLE()

C_ASW_Rocket::C_ASW_Rocket()
{
	m_pTrail = NULL;
}

C_ASW_Rocket::~C_ASW_Rocket()
{
}

void C_ASW_Rocket::ClientThink()
{
	

	SetNextClientThink(CLIENT_THINK_ALWAYS);
}

void C_ASW_Rocket::OnDataChanged(DataUpdateType_t updateType)
{
	if ( updateType == DATA_UPDATE_CREATED )
	{
		CreateEmitter();
		CreateBeamTrail();
		SetNextClientThink(CLIENT_THINK_ALWAYS);
	}
	BaseClass::OnDataChanged(updateType);
}

void C_ASW_Rocket::CreateEmitter()
{
	C_ASW_Emitter *pEmitter = new C_ASW_Emitter;
	if (pEmitter)
	{
		if (pEmitter->InitializeAsClientEntity( NULL, RENDER_GROUP_TRANSLUCENT_ENTITY ))
		{
			Q_snprintf(pEmitter->m_szTemplateName, sizeof(pEmitter->m_szTemplateName), "flechettetrail");
			pEmitter->m_fScale = 1.0f;
			pEmitter->m_bEmit = true;
			pEmitter->SetAbsOrigin(GetAbsOrigin());
			pEmitter->CreateEmitter();
			pEmitter->SetAbsOrigin(GetAbsOrigin());
			pEmitter->SetAbsAngles(GetAbsAngles());
			pEmitter->SetParent(this);
			m_hEmitter = pEmitter;
		}
		else
		{
			pEmitter->Release();
		}
	}
}

void C_ASW_Rocket::UpdateOnRemove()
{
	BaseClass::UpdateOnRemove();
	if (m_hEmitter.Get())
	{
		m_hEmitter->m_bEmit = false;
		m_hEmitter->SetDieTime(gpGlobals->curtime + 0.3f);
	}
	ReleaseBeamTrail();
}

ConVar asw_rocket_trail_width("asw_rocket_trail_width", "1.5f", FCVAR_CHEAT);
ConVar asw_rocket_trail_fade("asw_rocket_trail_fade", "0.0f", FCVAR_CHEAT);
ConVar asw_rocket_trail_life("asw_rocket_trail_life", "0.5f", FCVAR_CHEAT);
ConVar asw_rocket_trail_r("asw_rocket_trail_r", "255", FCVAR_CHEAT);
ConVar asw_rocket_trail_g("asw_rocket_trail_g", "255", FCVAR_CHEAT);
ConVar asw_rocket_trail_b("asw_rocket_trail_b", "128", FCVAR_CHEAT);
ConVar asw_rocket_trail_a("asw_rocket_trail_a", "40", FCVAR_CHEAT);
ConVar asw_rocket_trail_material("asw_rocket_trail_material", "sprites/laserbeam.vmt", FCVAR_CHEAT);

void C_ASW_Rocket::CreateBeamTrail()
{
	BeamInfo_t beamInfo;
	beamInfo.m_pStartEnt = this;
    beamInfo.m_nStartAttachment = 0;
    beamInfo.m_nModelIndex = modelinfo->GetModelIndex( asw_rocket_trail_material.GetString() );
    beamInfo.m_nHaloIndex = 0;
    beamInfo.m_flHaloScale = 0;
    beamInfo.m_flLife = asw_rocket_trail_life.GetFloat();
    beamInfo.m_flWidth = asw_rocket_trail_width.GetFloat();
    beamInfo.m_flEndWidth = asw_rocket_trail_width.GetFloat();
    beamInfo.m_flFadeLength = asw_rocket_trail_fade.GetFloat();
    beamInfo.m_flBrightness = asw_rocket_trail_a.GetFloat();
    beamInfo.m_flRed = asw_rocket_trail_r.GetFloat();
    beamInfo.m_flGreen = asw_rocket_trail_g.GetFloat();
    beamInfo.m_flBlue = asw_rocket_trail_b.GetFloat();
    beamInfo.m_flAmplitude = asw_rocket_trail_life.GetFloat();
	//beamInfo.m_nSegments = 100;

	m_pTrail = beams->CreateBeamFollow( beamInfo );
}

void C_ASW_Rocket::ReleaseBeamTrail()
{
	if (m_pTrail)
	{
		m_pTrail->flags = 0;
		m_pTrail->die = gpGlobals->curtime - 1;
		m_pTrail = NULL;
	}
}