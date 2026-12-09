//===========================================================================//
// Purpose: Translate native PS4 pad state into the existing engine input codes.
//===========================================================================//
#ifdef _PS4
#include "inputsystem.h"
#include "ps4/ps4_devices.h"
#include "ps4_input_mapping.h"
#include "tier1/convar.h"
#ifdef TERROR
#include "tier1/fmtstr.h"
#endif
extern ConVar joy_xcontroller_found;
#include "tier0/memdbgon.h"

CON_COMMAND( ps4_users, "List signed-in PS4 users and selected local slots." )
{
 PS4LocalProfile_t profiles[4];
 int count = PS4_GetLoggedInProfiles( profiles, 4 );
 if ( count < 0 ) { Warning( "PS4 user query failed: %x\n", count ); return; }
 for ( int i = 0; i < count; ++i ) Msg( "PS4 user %d: %s\n", profiles[i].userID, profiles[i].name );
 for ( unsigned slot = 0; slot < 4; ++slot )
  if ( PS4_GetLocalProfile( slot, &profiles[0] ) == 0 ) Msg( "Local slot %u: %d (%s)\n", slot, profiles[0].userID, profiles[0].name );
}

CON_COMMAND( ps4_select_user, "Select a signed-in PS4 user: ps4_select_user <slot 0..3> <user ID; -1 removes>." )
{
 if ( args.ArgC() != 3 ) { Warning( "Usage: ps4_select_user <slot 0..3> <user ID>\n" ); return; }
 char *endSlot = NULL, *endUser = NULL;
 long slot = strtol( args[1], &endSlot, 10 ), user = strtol( args[2], &endUser, 10 );
 if ( !args[1][0] || !args[2][0] || *endSlot || *endUser || slot < 0 || slot > 3 || user < -1 || user > INT32_MAX )
 { Warning( "Invalid PS4 slot or user ID.\n" ); return; }
 int result = PS4_SelectLocalUser( (unsigned)slot, (int)user );
 if ( result < 0 ) Warning( "PS4 user selection failed: %x\n", result );
}

void CInputSystem::PollPS4Devices( bool bEnabled )
{
 int connected = 0;
 for ( unsigned slot = 0; slot < MAX_JOYSTICKS && slot < 4; ++slot )
 {
  PS4PadState_t pad = {};
  unsigned physicalSlot = slot;
#ifdef TERROR
  ConVarRef partyCount("terror_local_player_count", true);
  const int players = partyCount.IsValid() ? partyCount.GetInt() : 0;
  if (players > 0)
  {
   ConVarRef mapping(CFmtStr("terror_local_controller%u", slot), true);
   const int mapped = mapping.IsValid() ? mapping.GetInt() : -1;
   physicalSlot = slot < (unsigned)players && mapped >= 0 && mapped < 4 ? (unsigned)mapped : 4;
  }
#endif
  // A native read failure must release the slot's previous button/axis
  // state even when the driver partially filled its output buffer.
  if (physicalSlot < 4 && PS4_ReadLocalPad( physicalSlot, &pad ) < 0)
   pad = PS4PadState_t();
  if ( pad.connected ) ++connected;
  PS4MappedInput_t mapped;
  PS4_MapInput( pad, bEnabled, mapped );
  // Neutral mapped state releases held controls on disable, logout and unplug.
  for ( unsigned i = 0; i < PS4MappedInput_t::BUTTON_COUNT; ++i )
  {
   ButtonCode_t code = ButtonCodeToJoystickButtonCode( mapped.codes[i], slot );
   if ( mapped.down[i] ) PostButtonPressedEvent( IE_ButtonPressed, m_nLastSampleTick, code, code );
   else PostButtonReleasedEvent( IE_ButtonReleased, m_nLastSampleTick, code, code );
  }
  InputState_t &state = m_InputState[ m_bIsPolling ];
  for ( unsigned axis = 0; axis < MAX_JOYSTICK_AXES; ++axis )
  {
   AnalogCode_t code = JOYSTICK_AXIS( slot, axis );
   int value = mapped.axes[axis];
   state.m_pAnalogDelta[code] = value - state.m_pAnalogValue[code];
   state.m_pAnalogValue[code] = value;
   if ( state.m_pAnalogDelta[code] ) PostEvent( IE_AnalogValueChanged, m_nLastSampleTick, code, value, state.m_pAnalogDelta[code] );
  }
 }
 m_nJoystickCount = connected;
 m_currentlyConnectedInputDevices = connected ? INPUT_DEVICE_GAMEPAD : INPUT_DEVICE_NONE;
 m_currentInputDevice = connected ? INPUT_DEVICE_GAMEPAD : INPUT_DEVICE_NONE;
 joy_xcontroller_found.SetValue( connected > 0 );
}
// Steam Controller support is not advertised on PS4.
bool CInputSystem::IsSteamControllerActive() const { return false; }
void CInputSystem::SetSteamControllerMode( const char *, const void * ) { }
#endif
