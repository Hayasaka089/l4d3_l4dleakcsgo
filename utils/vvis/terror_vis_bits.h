#ifndef TERROR_VIS_BITS_H
#define TERROR_VIS_BITS_H
#include <stdint.h>
#include <string.h>
// Exact portable population count. No POPCNT CPU requirement or unaligned reads.
inline unsigned TerrorPopcount64( uint64_t value )
{
 value -= (value >> 1) & UINT64_C(0x5555555555555555);
 value = (value & UINT64_C(0x3333333333333333)) + ((value >> 2) & UINT64_C(0x3333333333333333));
 value = (value + (value >> 4)) & UINT64_C(0x0f0f0f0f0f0f0f0f);
 return (unsigned)((value * UINT64_C(0x0101010101010101)) >> 56);
}
inline int TerrorCountVisBits( const unsigned char *bits, int numbits )
{
 if ( numbits <= 0 ) return 0;
 int bytes = numbits / 8, i = 0, count = 0;
 for ( ; i + 8 <= bytes; i += 8 )
 {
  uint64_t value;
  memcpy( &value, bits + i, sizeof(value) );
  count += TerrorPopcount64( value );
 }
 for ( ; i < bytes; ++i ) count += TerrorPopcount64( bits[i] );
 if ( numbits & 7 ) count += TerrorPopcount64( bits[bytes] & ((1u << (numbits & 7)) - 1u) );
 return count;
}
#endif
