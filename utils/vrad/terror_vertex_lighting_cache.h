#ifndef TERROR_VERTEX_LIGHTING_CACHE_H
#define TERROR_VERTEX_LIGHTING_CACHE_H

#include <cstdint>
#include <cstring>
#include <vector>

// Exact model position/normal/tangent keys, including basis flags. No
// quantization: UV seams may share irradiance; different bases never alias.
struct TerrorVertexLightingKey
{
	std::uint32_t words[15];
};

class TerrorVertexLightingCache
{
public:
	explicit TerrorVertexLightingCache( int expectedVertices )
	{
		unsigned count = 1;
		while ( count < 1024 && count < static_cast<unsigned>( expectedVertices ) )
			count <<= 1;
		m_Slots.resize( count );
		for ( unsigned i = 0; i < count; ++i ) m_Slots[i].vertex = -1;
	}

	int Find( const TerrorVertexLightingKey &key ) const
	{
		const Entry &entry = m_Slots[Slot( key )];
		return entry.vertex >= 0 && !std::memcmp( &entry.key, &key, sizeof( key ) ) ? entry.vertex : -1;
	}

	void Insert( const TerrorVertexLightingKey &key, int vertex )
	{
		Entry &entry = m_Slots[Slot( key )];
		entry.key = key;
		entry.vertex = vertex;
	}

	unsigned Capacity() const { return static_cast<unsigned>( m_Slots.size() ); }

private:
	struct Entry { TerrorVertexLightingKey key; int vertex; };
	std::vector<Entry> m_Slots;

	unsigned Slot( const TerrorVertexLightingKey &key ) const
	{
		std::uint32_t hash = 2166136261u;
		for ( unsigned i = 0; i < 15; ++i ) hash = ( hash ^ key.words[i] ) * 16777619u;
		// Float positions often have zero low mantissa bits; fold their high bits
		// before indexing so axis-aligned vertices do not all share a slot.
		hash ^= hash >> 16;
		hash *= 0x85ebca6bu;
		hash ^= hash >> 13;
		return hash & ( static_cast<unsigned>( m_Slots.size() ) - 1 );
	}
};

#endif
