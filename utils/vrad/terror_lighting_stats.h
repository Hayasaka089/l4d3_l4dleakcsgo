#ifndef TERROR_LIGHTING_STATS_H
#define TERROR_LIGHTING_STATS_H
#include <cstdint>

struct TerrorLightingStats
{
	std::uint64_t ambientRays = 0;
	std::uint64_t ambientPackets = 0;
	std::uint64_t alphaFallbackRays = 0;
	std::uint64_t skyWindingHits = 0;
	std::uint64_t skyWindingBuilds = 0;
	std::uint64_t leafFaceSkips = 0;
};

// Owned by each worker; shared by the inline accessor across translation units.
// Reset only at a prop boundary, with no atomics in the ray hot path.
inline TerrorLightingStats &TerrorWorkerLightingStats()
{
	static thread_local TerrorLightingStats stats;
	return stats;
}
#endif
