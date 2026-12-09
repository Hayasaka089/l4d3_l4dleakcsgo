#ifndef INFECTED_BULLET_WOUND_SHADER_CONTRACT_H
#define INFECTED_BULLET_WOUND_SHADER_CONTRACT_H

// Shader material contract: the infected shader exposes 32 pose-space wound
// slots. Keep this engine-facing definition independent of game/shared.
#define TERROR_MAX_BULLET_WOUNDS 32
#define TERROR_FOR_EACH_BULLET_WOUND( M ) \
	M( 0 ) M( 1 ) M( 2 ) M( 3 ) M( 4 ) M( 5 ) M( 6 ) M( 7 ) \
	M( 8 ) M( 9 ) M( 10 ) M( 11 ) M( 12 ) M( 13 ) M( 14 ) M( 15 ) \
	M( 16 ) M( 17 ) M( 18 ) M( 19 ) M( 20 ) M( 21 ) M( 22 ) M( 23 ) \
	M( 24 ) M( 25 ) M( 26 ) M( 27 ) M( 28 ) M( 29 ) M( 30 ) M( 31 )

#endif // INFECTED_BULLET_WOUND_SHADER_CONTRACT_H
