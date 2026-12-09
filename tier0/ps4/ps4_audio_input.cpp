#ifdef _PS4
#include "ps4/ps4_audio_input.h"
#include <stdint.h>
// OpenOrbis 0.5.4 AudioIn.h has untyped placeholders. These C ABI declarations
// match shadPS4 v0.20.0 audioin.h; do not include the incompatible placeholders.
extern "C" {
int sceAudioInInit();
int sceAudioInOpen( int32_t user, uint32_t type, uint32_t index,
 uint32_t length, uint32_t frequency, uint32_t format );
int sceAudioInInput( int32_t handle, void *destination );
int sceAudioInClose( int32_t handle );
}
int PS4_OpenVoiceInput( int userID )
{
 // Serialized by the owning capture thread. A failed init must remain retryable.
 static bool initialized = false;
 if ( !initialized )
 {
  const int result = sceAudioInInit();
  if ( result < 0 ) return result;
  initialized = true;
 }
 // VoiceChat=0; S16Mono=0. Keep native open failures visible to the caller.
 return sceAudioInOpen( userID, 0, 0, 512, 16000, 0 );
}
int PS4_ReadVoiceInput( int handle, short *samples, unsigned capacity )
{
 // Reject invalid buffers before entering a native call that writes 512 samples.
 if ( handle < 0 || !samples || capacity < 512 ) return -1;
 return sceAudioInInput( handle, samples );
}
int PS4_CloseVoiceInput( int handle )
{
 if ( handle < 0 ) return -1;
 return sceAudioInClose( handle );
}
#endif
