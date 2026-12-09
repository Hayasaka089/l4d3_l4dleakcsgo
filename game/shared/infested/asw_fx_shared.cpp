#include "cbase.h"
#include "mathlib/mathlib.h"
#include "util_shared.h"
//#include "model_types.h"
#include "convar.h"
#include "ieffects.h"
//#include "vphysics/object_hash.h"
//#include "icekey.h"
//#include "checksum_crc.h"
#include "asw_fx_shared.h"
#include "particle_parse.h"

#ifdef CLIENT_DLL
	#include "c_te_effect_dispatch.h"
#else
	#include "te_effect_dispatch.h"
	#include "sprite.h"
#endif


// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

#ifdef GAME_DLL
// link clientside sprite to CSprite - can remove this if we fixup all the maps to not have _clientside ones (do when we're sure we don't need clientside sprites)
LINK_ENTITY_TO_CLASS( env_sprite_clientside, CSprite );
#endif

void UTIL_ASW_EggGibs( const Vector &pos, const Vector &dir, int amount )
{
	CEffectData	data;

	data.m_vOrigin = pos;
	data.m_vNormal = dir;
	data.m_flScale = (float)amount;

	CPASFilter filter( data.m_vOrigin );
	filter.SetIgnorePredictionCull(true);
	DispatchEffect( filter, 0.0, "EggGibs", data );
}

void UTIL_ASW_DroneBleed( const Vector &pos, const Vector &dir, int amount )
{
	CEffectData	data;

	data.m_vOrigin = pos;
	data.m_vNormal = dir;
	data.m_flScale = (float)amount;

	CPASFilter filter( data.m_vOrigin );
	filter.SetIgnorePredictionCull(true);
	//DispatchEffect( filter, 0.0, "DroneBleed", data );

	// todo: use filter?
	QAngle	vecAngles;
	VectorAngles( -data.m_vNormal, vecAngles );
	DispatchParticleEffect( "drone_shot", data.m_vOrigin, vecAngles );

	//DispatchEffect( "DroneBleed", data );
}

void UTIL_ASW_BloodImpact( const Vector &pos, const Vector &dir, int color, int amount )
{
	CEffectData	data;

	data.m_vOrigin = pos;
	data.m_vNormal = dir;
	data.m_flScale = (float)amount;
	data.m_nColor = (unsigned char)color;

	DispatchEffect( "ASWBloodImpact", data );
}

void UTIL_ASW_BloodDrips( const Vector &origin, const Vector &direction, int color, int amount )
{
	if ( !UTIL_ShouldShowBlood( color ) )
		return;

	if ( color == DONT_BLEED || amount == 0 )
		return;

	if ( g_Language.GetInt() == LANGUAGE_GERMAN && color == BLOOD_COLOR_RED )
		color = 0;

	//if ( g_pGameRules->IsMultiplayer() )
	//{
		// scale up blood effect in multiplayer for better visibility
		//amount *= 5;
	//}

	if ( amount > 255 )
		amount = 255;

	if (color == BLOOD_COLOR_MECH)
	{
		g_pEffects->Sparks(origin);
		if (random->RandomFloat(0, 2) >= 1)
		{
			UTIL_Smoke(origin, random->RandomInt(10, 15), 10);
		}
	}
	else
	{
		// Normal blood impact
		//UTIL_ASW_BloodImpact( origin, direction, color, amount );
		QAngle	vecAngles;
		VectorAngles( -direction, vecAngles );
		DispatchParticleEffect( "smallsplat", origin, vecAngles );
	}
}