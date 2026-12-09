#ifndef TERROR_INDIRECT_SAMPLES_H
#define TERROR_INDIRECT_SAMPLES_H

#include "mathlib/halton.h"
#include <vector>

// Every indirect-lighting vertex starts the same deterministic Halton sphere
// sequence. Reuse those exact directions instead of repeating acos/sin/cos for
// every ray at every vertex. Copies returned to callers may be normalized there.
// Thread-local storage avoids locks and shared mutation during lighting work.
inline const std::vector<Vector> &TerrorIndirectSamples( int count )
{
	static thread_local std::vector<Vector> samples;
	if ( (int)samples.size() < count )
	{
		samples.resize( count );
		DirectionalSampler_t sampler;
		for ( int i = 0; i < count; ++i )
			samples[i] = sampler.NextValue();
	}
	return samples;
}

#endif
