#ifndef _INCLUDE_ASW_FX_SHARED_H
#define _INCLUDE_ASW_FX_SHARED_H
#ifdef _WIN32
#pragma once
#endif

void UTIL_ASW_BloodImpact( const Vector &pos, const Vector &dir, int color, int amount );
void UTIL_ASW_BloodDrips( const Vector &origin, const Vector &direction, int color, int amount );
void UTIL_ASW_DroneBleed( const Vector &pos, const Vector &dir, int amount );
void UTIL_ASW_EggGibs( const Vector &pos, const Vector &dir, int amount );

#endif // _INCLUDE_ASW_FX_SHARED_H