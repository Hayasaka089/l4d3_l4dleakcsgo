//===========================================================================//
// Purpose: PS4 IAudioDevice2 backend. Source mixes at 44.1 kHz; AudioOut runs
// stereo 48 kHz on its own thread. The bounded queue owns every submitted block.
//===========================================================================//
#ifdef _PS4
#include "basetypes.h"
#include "commonmacros.h"
#include "soundsystem/lowlevel.h"
#include "ps4/ps4_devices.h"
#include "ps4_audio_stream.h"
#include <pthread.h>
#include <string.h>
#include "tier0/memdbgon.h"
extern CInterlockedInt g_nDetectedAudioError;

class CAudioPS4 : public IAudioDevice2
{
 enum { CAPACITY = 16 };
 pthread_mutex_t m_lock;
 pthread_cond_t m_changed;
 pthread_t m_thread;
 bool m_running, m_started, m_failed, m_busy, m_focus, m_background;
 unsigned m_read, m_write, m_count;
 float m_queue[CAPACITY][512];
 CPS4AudioStream m_stream;
 static void *ThreadEntry( void *context ) { ((CAudioPS4*)context)->Run(); return NULL; }
 void Run()
 {
  for ( ;; )
  {
   float block[512] = {};
   pthread_mutex_lock( &m_lock );
   if ( !m_running ) { pthread_mutex_unlock( &m_lock ); break; }
   bool queued = m_count != 0;
   if ( queued ) { memcpy( block, m_queue[m_read], sizeof( block ) ); m_read = (m_read+1)%CAPACITY; --m_count; }
   if ( !m_focus && !m_background ) memset( block, 0, sizeof( block ) );
   m_busy = queued;
   pthread_cond_broadcast( &m_changed );
   pthread_mutex_unlock( &m_lock );
   // Native output paces this thread, including silence during starvation.
   int result = PS4_SubmitAudioOutput( block );
   pthread_mutex_lock( &m_lock );
   m_busy = false;
   if ( result < 0 ) { m_failed = true; m_running = false; m_count = 0; g_nDetectedAudioError = 1; }
   pthread_cond_broadcast( &m_changed );
   pthread_mutex_unlock( &m_lock );
  }
 }
public:
 CAudioPS4() : m_running(false), m_started(false), m_failed(false), m_busy(false), m_focus(true), m_background(true), m_read(0), m_write(0), m_count(0)
 {
  pthread_mutex_init( &m_lock, NULL ); pthread_cond_init( &m_changed, NULL );
  m_pName = "PS4 AudioOut"; m_nChannels = 2; m_nSampleBits = 32;
  m_nSampleRate = (int)MIX_DEFAULT_SAMPLING_RATE; m_bIsActive = false;
  m_bIsHeadphone = m_bSupportsBufferStarvationDetection = m_bIsCaptureDevice = false;
 }
 ~CAudioPS4() { Shutdown(); pthread_cond_destroy( &m_changed ); pthread_mutex_destroy( &m_lock ); }
 bool Init( const audio_device_init_params_t &params )
 {
  if ( PS4_OpenAudioOutput() < 0 ) return false;
  m_background = params.m_bPlayEvenWhenNotInFocus; m_running = true;
  if ( pthread_create( &m_thread, NULL, ThreadEntry, this ) != 0 ) { m_running = false; PS4_CloseAudioOutput(); return false; }
  m_started = m_bIsActive = true; return true;
 }
 bool Submit( const float *block )
 {
  pthread_mutex_lock( &m_lock );
  while ( m_count == CAPACITY && m_running ) pthread_cond_wait( &m_changed, &m_lock );
  if ( !m_running ) { pthread_mutex_unlock( &m_lock ); return false; }
  memcpy( m_queue[m_write], block, sizeof( m_queue[0] ) );
  m_write = (m_write+1)%CAPACITY; ++m_count;
  pthread_mutex_unlock( &m_lock ); return true;
 }
 void OutputBuffer( int channels, CAudioMixBuffer *buffer )
 {
  if ( !buffer || channels != 2 || !m_started ) return;
  for ( int i = 0; i < MIX_BUFFER_SIZE; ++i )
   if ( !m_stream.Push( buffer[0].m_flData[i], buffer[1].m_flData[i], *this ) ) break;
 }
 void Shutdown()
 {
  if ( !m_started ) return;
  pthread_mutex_lock( &m_lock ); m_running = false; pthread_cond_broadcast( &m_changed ); pthread_mutex_unlock( &m_lock );
  pthread_join( m_thread, NULL ); PS4_CloseAudioOutput();
  m_started = m_bIsActive = false; m_stream.Reset();
 }
 int QueuedBufferCount()
 {
  pthread_mutex_lock( &m_lock ); unsigned n = m_count + (m_busy ? 1 : 0); pthread_mutex_unlock( &m_lock );
  // Report queue depth in Source's 512-frame/44.1kHz mix buffers.
  return (int)((n * 256 * 147 + 160 * MIX_BUFFER_SIZE - 1) / (160 * MIX_BUFFER_SIZE));
 }
 int EmptyBufferCount()
 {
  pthread_mutex_lock( &m_lock ); unsigned n = m_running ? CAPACITY - m_count : 0; pthread_mutex_unlock( &m_lock );
  // Reserve a block for the resampler's partial output.
  return n > 1 ? (int)(((n-1) * 256 * 147) / (160 * MIX_BUFFER_SIZE)) : 0;
 }
 void CancelOutput()
 {
  pthread_mutex_lock( &m_lock ); m_read = m_write = m_count = 0; pthread_cond_broadcast( &m_changed ); pthread_mutex_unlock( &m_lock );
  m_stream.Reset();
 }
 void WaitForComplete()
 {
  m_stream.Flush( *this );
  pthread_mutex_lock( &m_lock );
  while ( m_running && (m_count || m_busy) ) pthread_cond_wait( &m_changed, &m_lock );
  pthread_mutex_unlock( &m_lock );
 }
 void ClearBuffer() { CancelOutput(); }
 void UpdateFocus( bool focus ) { pthread_mutex_lock( &m_lock ); m_focus = focus; pthread_mutex_unlock( &m_lock ); }
 bool SetShouldPlayWhenNotInFocus( bool play ) { pthread_mutex_lock( &m_lock ); m_background = play; pthread_mutex_unlock( &m_lock ); return true; }
 const wchar_t *GetDeviceID() const { return L"PS4DefaultDevice"; }
 void OutputDebugInfo() const { Msg( "PS4: Source stereo 44100 Hz -> AudioOut float stereo 48000 Hz\n" ); }
};

int Audio_EnumeratePS4Devices( audio_device_description_t *list, int count )
{
 if ( list && count > 0 )
 {
  audio_device_description_t &desc = list[0];
  V_memset( &desc, 0, sizeof( desc ) );
  V_memcpy( desc.m_deviceName, L"PS4DefaultDevice", sizeof( L"PS4DefaultDevice" ) );
  V_strcpy_safe( desc.m_friendlyName, "PS4 System Audio" );
  desc.m_nSubsystemId = AUDIO_SUBSYSTEM_PS4; desc.m_nChannelCount = 2;
  desc.m_bIsAvailable = desc.m_bIsDefault = true;
 }
 return 1;
}
IAudioDevice2 *Audio_CreatePS4Device( const audio_device_init_params_t &params )
{
 CAudioPS4 *device = new CAudioPS4;
 if ( device->Init( params ) ) return device;
 delete device; return NULL;
}
#endif
