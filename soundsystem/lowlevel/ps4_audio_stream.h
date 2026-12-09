//===========================================================================//
// Purpose: Streaming stereo 44.1 -> 48 kHz conversion with exact rational phase.
// Input is Source's signed-16 amplitude float; output is normalized float.
//===========================================================================//
#ifndef PS4_AUDIO_STREAM_H
#define PS4_AUDIO_STREAM_H
class CPS4AudioStream
{
 unsigned m_phase, m_count;
 float m_previous[2], m_block[512];
 bool m_seeded;
 static float Normalize( float sample )
 {
  if ( sample != sample ) return 0;
  sample /= 32768.0f;
  return sample < -1 ? -1 : sample > 1 ? 1 : sample;
 }
public:
 CPS4AudioStream() { Reset(); }
 void Reset() { m_phase = m_count = 0; m_seeded = false; m_previous[0] = m_previous[1] = 0; }
 template<class Sink> bool Push( float left, float right, Sink &sink )
 {
  float current[2] = { Normalize( left ), Normalize( right ) };
  if ( !m_seeded ) { m_previous[0] = current[0]; m_previous[1] = current[1]; m_seeded = true; }
  while ( m_phase < 160 )
  {
   float fraction = m_phase / 160.0f;
   for ( unsigned c = 0; c < 2; ++c ) m_block[2*m_count+c] = m_previous[c] + ( current[c] - m_previous[c] ) * fraction;
   ++m_count; m_phase += 147;
   if ( m_count == 256 )
   {
    m_count = 0;
    if ( !sink.Submit( m_block ) ) return false;
   }
  }
  m_phase -= 160;
  m_previous[0] = current[0]; m_previous[1] = current[1];
  return true;
 }
 template<class Sink> bool Flush( Sink &sink )
 {
  if ( !m_count ) return true;
  for ( unsigned i = 2*m_count; i < 512; ++i ) m_block[i] = 0;
  m_count = 0;
  return sink.Submit( m_block );
 }
};
#endif
