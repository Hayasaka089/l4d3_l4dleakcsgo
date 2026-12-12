#ifndef TERROR_DESTRUCTION_MATERIALS_H
#define TERROR_DESTRUCTION_MATERIALS_H
#include <algorithm>
namespace DestructionMaterials
{
enum Kind { CONCRETE, BRICK, WOOD, METAL, GLASS, PLASTER, COUNT };
struct Profile
{
	const char *name, *surface;
	float resistance, density, fragmentVolume, fragmentLength;
	float blast, bullet, melee, impact, fire;
};
inline const Profile &Get( int kind )
{
	static const Profile profiles[COUNT] = {
		{ "concrete", "concrete", 110,2400,16384,96, 1,.2f,.7f,1,0 },
		{ "brick", "brick", 70,1800,8192,64, 1.15f,.35f,.9f,1.2f,0 },
		{ "wood", "wood", 35,650,12288,160, 1.3f,.65f,1.2f,1,1 },
		{ "metal", "metal", 250,7800,65536,144, .45f,.05f,.25f,.5f,0 },
		{ "glass", "glass", 12,2500,2048,32, 2,1,1.5f,1.5f,0 },
		{ "plaster", "plaster", 30,850,4096,48, 1.5f,.7f,1.2f,1.25f,0 }
	};
	return profiles[( std::max )( 0, ( std::min )( COUNT - 1, kind ) )];
}
inline float Resistance( int material, float hardness, float explicitDamage )
{
	float value = explicitDamage > 0 ? explicitDamage : Get( material ).resistance *
	    ( std::max )( 0.0f, ( std::min )( 1000.0f, hardness ) ) / 100;
	return ( std::max )( 1.0f, ( std::min )( 10000.0f, value ) );
}
}
#endif
