#include "../../game/shared/precipitation_shared.h"
static_assert(PRECIPITATION_TYPE_RAIN == 0, "rain map value");
static_assert(PRECIPITATION_TYPE_PARTICLEASH == 5, "ash map value");
#ifdef TERROR
static_assert(PRECIPITATION_TYPE_PARTICLEBUGS == 7, "L4D2 bugs map value");
static_assert(PRECIPITATION_TYPE_PARTICLESMOKE == 8, "c1m1_hotel smoke map value");
static_assert(NUM_PRECIPITATION_TYPES == 9, "smoke must not be the invalid count sentinel");
#else
static_assert(PRECIPITATION_TYPE_PARTICLESNOW == 7, "native CSGO snow unchanged");
static_assert(NUM_PRECIPITATION_TYPES == 8, "native CSGO values unchanged");
#endif
