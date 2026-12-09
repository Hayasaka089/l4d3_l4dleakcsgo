#ifndef PS4_AUDIO_INPUT_H
#define PS4_AUDIO_INPUT_H
#include "tier0/platform.h"
#ifdef _PS4
// Owning capture thread only. Native S16 mono, 512 samples at 16 kHz per read.
PLATFORM_INTERFACE int PS4_OpenVoiceInput( int userID );
PLATFORM_INTERFACE int PS4_ReadVoiceInput( int handle, short *samples, unsigned capacity );
PLATFORM_INTERFACE int PS4_CloseVoiceInput( int handle );
#endif
#endif
