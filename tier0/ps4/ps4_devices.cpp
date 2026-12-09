//===========================================================================//
// Purpose: PS4 native device lifetime. Preserve signed SDK errors for callers.
//===========================================================================//
#ifdef _PS4
#include "ps4/ps4_devices.h"
#include <orbis/UserService.h>
#include <orbis/Pad.h>
#include <orbis/AudioOut.h>
#include <string.h>

static int s_users[4] = { -1, -1, -1, -1 };
static int s_pads[4] = { -1, -1, -1, -1 };
static int s_audio = -1;
static bool s_ready = false;
static bool IsLoggedIn( int user, const OrbisUserServiceLoginUserIdList &list )
{
 if ( user < 0 ) return false;
 for ( unsigned i = 0; i < 4; ++i ) if ( list.userId[i] == user ) return true;
 return false;
}
static void ReleaseSlot( unsigned slot )
{
 if ( s_pads[slot] >= 0 )
 {
  OrbisPadVibeParam stop = {};
  scePadSetVibration( s_pads[slot], &stop );
  scePadClose( s_pads[slot] );
 }
 s_pads[slot] = -1;
 s_users[slot] = -1;
}
int PS4_SelectLocalUser( unsigned slot, int user )
{
 if ( slot >= 4 || !s_ready ) return -1;
 if ( user == -1 ) { ReleaseSlot( slot ); return 0; }
 OrbisUserServiceLoginUserIdList list;
 int result = sceUserServiceGetLoginUserIdList( &list );
 if ( result < 0 ) return result;
 if ( !IsLoggedIn( user, list ) ) return -1;
 for ( unsigned i = 0; i < 4; ++i )
  if ( i != slot && s_users[i] == user ) return -1;
 if ( s_users[slot] == user && s_pads[slot] >= 0 ) return 0;
 // Acquire first so a failed reassignment preserves the previous owner.
 int handle = scePadOpen( user, ORBIS_PAD_PORT_TYPE_STANDARD, 0, NULL );
 if ( handle < 0 ) return handle;
 ReleaseSlot( slot );
 s_users[slot] = user;
 s_pads[slot] = handle;
 return 0;
}
int PS4_InitializeLocalUsers()
{
 if ( s_ready ) return 0;
 OrbisUserServiceInitializeParams params = { ORBIS_KERNEL_PRIO_FIFO_NORMAL };
 int result = sceUserServiceInitialize( &params );
 if ( result < 0 && (unsigned)result != ORBIS_USER_SERVICE_ERROR_ALREADY_INITIALIZED ) return result;
 result = scePadInit();
 if ( result < 0 ) return result;
 int user = -1;
 result = sceUserServiceGetInitialUser( &user );
 if ( result < 0 ) return result;
 s_ready = true;
 result = PS4_SelectLocalUser( 0, user );
 if ( result < 0 ) s_ready = false;
 return result;
}
int PS4_GetLoggedInProfiles( PS4LocalProfile_t *profiles, unsigned capacity )
{
 if ( !s_ready || !profiles || capacity > 4 ) return -1;
 OrbisUserServiceLoginUserIdList list;
 int result = sceUserServiceGetLoginUserIdList( &list );
 if ( result < 0 ) return result;
 unsigned count = 0;
 for ( unsigned i = 0; i < 4 && count < capacity; ++i )
 {
  if ( list.userId[i] < 0 ) continue;
  PS4LocalProfile_t profile = {};
  profile.userID = list.userId[i];
  result = sceUserServiceGetUserName( profile.userID, profile.name, sizeof( profile.name ) );
  if ( result < 0 ) return result;
  profile.name[16] = 0;
  profiles[count++] = profile;
 }
 return (int)count;
}
int PS4_GetLocalProfile( unsigned slot, PS4LocalProfile_t *profile )
{
 if ( !profile ) return -1;
 memset( profile, 0, sizeof( *profile ) ); profile->userID = -1;
 if ( slot >= 4 || s_users[slot] < 0 ) return -1;
 OrbisUserServiceLoginUserIdList list;
 int result = sceUserServiceGetLoginUserIdList( &list );
 if ( result < 0 ) return result;
 if ( !IsLoggedIn( s_users[slot], list ) ) { ReleaseSlot( slot ); return -1; }
 result = sceUserServiceGetUserName( s_users[slot], profile->name, sizeof( profile->name ) );
 profile->name[16] = 0;
 if ( result < 0 ) return result;
 profile->userID = s_users[slot];
 return 0;
}
static float StickAxis( unsigned char value )
{
 // Neutral is exactly 128. Keep both endpoints in [-1,1].
 int delta = (int)value - 128;
 return delta < 0 ? delta / 128.0f : delta / 127.0f;
}
int PS4_ReadLocalPad( unsigned slot, PS4PadState_t *state )
{
 if ( !state ) return -1;
 memset( state, 0, sizeof( *state ) );
 PS4LocalProfile_t profile;
 int result = PS4_GetLocalProfile( slot, &profile );
 if ( result < 0 ) return result;
 OrbisPadData data = {};
 result = scePadReadState( s_pads[slot], &data );
 if ( result < 0 || !data.connected ) return result;
 state->connected = true;
 state->buttons = data.buttons;
 state->leftX = StickAxis( data.leftStick.x ); state->leftY = -StickAxis( data.leftStick.y );
 state->rightX = StickAxis( data.rightStick.x ); state->rightY = -StickAxis( data.rightStick.y );
 state->leftTrigger = data.analogButtons.l2 / 255.0f;
 state->rightTrigger = data.analogButtons.r2 / 255.0f;
 return 0;
}
static unsigned char Motor( float value )
{
 // NaN and negative amplitudes stop the motor.
 if ( !(value > 0) ) return 0;
 return value >= 1 ? 255 : (unsigned char)( value * 255.0f );
}
int PS4_SetLocalRumble( unsigned slot, float large, float small )
{
 if ( slot >= 4 || s_pads[slot] < 0 ) return -1;
 OrbisPadVibeParam vibration = { Motor( large ), Motor( small ) };
 return scePadSetVibration( s_pads[slot], &vibration );
}
void PS4_ShutdownLocalUsers()
{
 for ( unsigned i = 0; i < 4; ++i ) ReleaseSlot( i );
 s_ready = false;
}
int PS4_OpenAudioOutput()
{
 if ( s_audio >= 0 ) return 0;
 int result = sceAudioOutInit();
 if ( result < 0 && (unsigned)result != ORBIS_AUDIO_OUT_ERROR_ALREADY_INIT ) return result;
 int handle = sceAudioOutOpen( ORBIS_USER_SERVICE_USER_ID_SYSTEM,
  ORBIS_AUDIO_OUT_PORT_TYPE_MAIN, 0, 256, 48000, ORBIS_AUDIO_OUT_PARAM_FORMAT_FLOAT_STEREO );
 if ( handle < 0 ) return handle;
 s_audio = handle;
 return 0;
}
int PS4_SubmitAudioOutput( const float *samples )
{
 if ( s_audio < 0 || !samples ) return -1;
 return sceAudioOutOutput( s_audio, samples );
}
int PS4_CloseAudioOutput()
{
 if ( s_audio < 0 ) return 0;
 int result = sceAudioOutClose( s_audio );
 if ( result >= 0 ) s_audio = -1;
 return result;
}
#endif
