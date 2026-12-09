// Native mono capture for the engine voice codec; no DirectSound/Steam capture.
#ifdef _PS4
#include "tier0/platform.h"
#include "tier0/dbg.h"
#include "soundsystem/ivoicerecord.h"
#include "ps4/ps4_audio_input.h"
#include "ps4/ps4_devices.h"
#include <pthread.h>
#include <stdint.h>
extern short PS4_ApplyVoiceCaptureControls( short sample );

class CVoiceRecordPS4 : public IVoiceRecord
{
 enum { CAPACITY = 32768 };
 pthread_mutex_t m_lock;
 pthread_t m_thread;
 int m_handle, m_rate, m_error;
 bool m_started, m_stop, m_lockReady;
 unsigned m_begin, m_count;
 short m_samples[CAPACITY];

 void Push( short value )
 {
  // The consumer requests the latest samples; overrun discards oldest audio.
  if ( m_count == CAPACITY ) { m_begin = (m_begin + 1) % CAPACITY; --m_count; }
  m_samples[(m_begin + m_count) % CAPACITY] = value;
  ++m_count;
 }
 static void *Entry( void *context ) { ((CVoiceRecordPS4 *)context)->Capture(); return NULL; }
 void Capture()
 {
  short block[512], previous = 0;
  bool havePrevious = false;
  uint64_t inputIndex = 0, nextOutput = 0;
  for ( ;; )
  {
   pthread_mutex_lock( &m_lock );
   const bool stop = m_stop;
   pthread_mutex_unlock( &m_lock );
   if ( stop ) break;
   const int result = PS4_ReadVoiceInput( m_handle, block, 512 );
   pthread_mutex_lock( &m_lock );
   if ( result < 0 ) { m_error = result; pthread_mutex_unlock( &m_lock ); break; }
   if ( m_stop ) { pthread_mutex_unlock( &m_lock ); break; }
   // AudioIn fills the fixed configured block. Rational timestamps retain phase
   // across blocks, converting 16kHz to the codec's actual requested sample rate.
   for ( unsigned i = 0; i < 512; ++i )
   {
    const short current = PS4_ApplyVoiceCaptureControls( block[i] );
    if ( !havePrevious )
    {
     previous = current; havePrevious = true;
     Push( current ); nextOutput = 16000; continue;
    }
    ++inputIndex;
    const uint64_t end = inputIndex * (unsigned)m_rate;
    const uint64_t start = end - (unsigned)m_rate;
    while ( nextOutput <= end )
    {
     const int64_t delta = (int)current - (int)previous;
     const int value = previous + (int)(delta * (int64_t)(nextOutput - start) / m_rate);
     Push( (short)value );
     nextOutput += 16000;
    }
    previous = current;
   }
   pthread_mutex_unlock( &m_lock );
  }
 }
public:
 explicit CVoiceRecordPS4( int rate ) : m_handle(-1), m_rate(rate), m_error(0),
  m_started(false), m_stop(false), m_lockReady(false), m_begin(0), m_count(0)
 { m_lockReady = pthread_mutex_init( &m_lock, NULL ) == 0; }
 ~CVoiceRecordPS4() { RecordStop(); if ( m_lockReady ) pthread_mutex_destroy( &m_lock ); }
 bool IsValid() const { return m_lockReady; }
 void Release() { delete this; }
 bool RecordStart()
 {
  if ( !m_lockReady ) return false;
  RecordStop();
  if ( m_handle >= 0 ) return false; // Failed close still owns the native port.
  PS4LocalProfile_t profile;
  if ( PS4_GetLocalProfile( 0, &profile ) < 0 ) return false;
  m_handle = PS4_OpenVoiceInput( profile.userID );
  if ( m_handle < 0 ) { Warning("PS4 microphone open failed: 0x%x\n", m_handle); return false; }
  m_stop = false; m_error = 0; m_begin = m_count = 0;
  const int result = pthread_create( &m_thread, NULL, Entry, this );
  if ( result )
  {
   if ( PS4_CloseVoiceInput( m_handle ) >= 0 ) m_handle = -1;
   Warning("PS4 microphone thread failed: %d\n", result); return false;
  }
  m_started = true;
  return true;
 }
 void RecordStop()
 {
  if ( !m_lockReady ) return;
  pthread_mutex_lock( &m_lock ); m_stop = true; pthread_mutex_unlock( &m_lock );
  if ( m_started ) { pthread_join( m_thread, NULL ); m_started = false; }
  if ( m_handle >= 0 )
  {
   const int result = PS4_CloseVoiceInput( m_handle );
   if ( result >= 0 ) m_handle = -1;
   else Warning("PS4 microphone close failed: 0x%x\n", result);
  }
  pthread_mutex_lock( &m_lock ); m_begin = m_count = 0; pthread_mutex_unlock( &m_lock );
 }
 void Idle()
 {
  if ( !m_lockReady ) return;
  pthread_mutex_lock( &m_lock ); const int error = m_error; m_error = 0; pthread_mutex_unlock( &m_lock );
  if ( error ) Warning("PS4 microphone read failed: 0x%x\n", error);
 }
 int GetRecordedData( short *out, int wanted )
 {
  if ( !m_lockReady || !out || wanted <= 0 ) return 0;
  pthread_mutex_lock( &m_lock );
  const unsigned count = (unsigned)wanted < m_count ? (unsigned)wanted : m_count;
  const unsigned begin = (m_begin + m_count - count) % CAPACITY;
  for ( unsigned i = 0; i < count; ++i ) out[i] = m_samples[(begin + i) % CAPACITY];
  m_begin = m_count = 0;
  pthread_mutex_unlock( &m_lock );
  return (int)count;
 }
};

IVoiceRecord *CreateVoiceRecord_PS4( int rate )
{
 if ( rate < 8000 || rate > 48000 ) return NULL;
 CVoiceRecordPS4 *record = new CVoiceRecordPS4( rate );
 if ( !record->IsValid() ) { delete record; return NULL; }
 return record;
}
#endif
