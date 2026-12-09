//===========================================================================//
// Purpose: Native PS4 local profiles, controller ownership and audio transport.
// Calls are serialized by the owning input/audio thread; no SDK types escape.
//===========================================================================//
#ifndef PS4_DEVICES_H
#define PS4_DEVICES_H
#include "tier0/platform.h"
#ifdef _PS4
struct PS4LocalProfile_t { int userID; char name[17]; };
struct PS4PadState_t
{
 unsigned buttons;
 float leftX, leftY, rightX, rightY, leftTrigger, rightTrigger;
 bool connected;
};
PLATFORM_INTERFACE int PS4_InitializeLocalUsers();
PLATFORM_INTERFACE int PS4_GetLoggedInProfiles( PS4LocalProfile_t *profiles, unsigned capacity );
PLATFORM_INTERFACE int PS4_GetLocalProfile( unsigned slot, PS4LocalProfile_t *profile );
PLATFORM_INTERFACE int PS4_SelectLocalUser( unsigned slot, int userID );
PLATFORM_INTERFACE int PS4_ReadLocalPad( unsigned slot, PS4PadState_t *state );
PLATFORM_INTERFACE int PS4_SetLocalRumble( unsigned slot, float large, float small );
PLATFORM_INTERFACE void PS4_ShutdownLocalUsers();
// Transport accepts exactly 256 interleaved stereo frames at native 48 kHz.
// Mixer conversion/queuing belongs to the soundsystem device, not tier0.
PLATFORM_INTERFACE int PS4_OpenAudioOutput();
PLATFORM_INTERFACE int PS4_SubmitAudioOutput( const float *stereo256 );
PLATFORM_INTERFACE int PS4_CloseAudioOutput();
#endif
#endif
