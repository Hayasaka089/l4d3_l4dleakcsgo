//===========================================================================//
// Purpose: Pure PS4 pad mapping shared by the engine poller and regression tests.
//===========================================================================//
#ifndef PS4_INPUT_MAPPING_H
#define PS4_INPUT_MAPPING_H
#include "ps4/ps4_devices.h"
#include "inputsystem/ButtonCode.h"
#include <orbis/_types/pad.h>
struct PS4MappedInput_t
{
 enum { BUTTON_COUNT = 24 };
 ButtonCode_t codes[BUTTON_COUNT];
 bool down[BUTTON_COUNT];
 int axes[MAX_JOYSTICK_AXES];
};
inline void PS4_MapInput( const PS4PadState_t &pad, bool enabled, PS4MappedInput_t &out )
{
 const bool active = enabled && pad.connected;
 struct ButtonMap { unsigned mask; ButtonCode_t code; };
 static const ButtonMap buttons[] = {
  { ORBIS_PAD_BUTTON_CROSS, KEY_XBUTTON_A }, { ORBIS_PAD_BUTTON_CIRCLE, KEY_XBUTTON_B },
  { ORBIS_PAD_BUTTON_SQUARE, KEY_XBUTTON_X }, { ORBIS_PAD_BUTTON_TRIANGLE, KEY_XBUTTON_Y },
  { ORBIS_PAD_BUTTON_L1, KEY_XBUTTON_LEFT_SHOULDER }, { ORBIS_PAD_BUTTON_R1, KEY_XBUTTON_RIGHT_SHOULDER },
  { ORBIS_PAD_BUTTON_OPTIONS, KEY_XBUTTON_START }, { ORBIS_PAD_BUTTON_TOUCH_PAD, KEY_XBUTTON_BACK },
  { ORBIS_PAD_BUTTON_L3, KEY_XBUTTON_STICK1 }, { ORBIS_PAD_BUTTON_R3, KEY_XBUTTON_STICK2 },
  { ORBIS_PAD_BUTTON_UP, KEY_XBUTTON_UP }, { ORBIS_PAD_BUTTON_RIGHT, KEY_XBUTTON_RIGHT },
  { ORBIS_PAD_BUTTON_DOWN, KEY_XBUTTON_DOWN }, { ORBIS_PAD_BUTTON_LEFT, KEY_XBUTTON_LEFT }
 };
 for ( unsigned i = 0; i < 14; ++i ) { out.codes[i] = buttons[i].code; out.down[i] = active && (pad.buttons & buttons[i].mask); }
 // Source right-stick pitch is R, matching xcontroller and SDL backends.
 const float axes[] = { pad.leftX, -pad.leftY, pad.leftTrigger - pad.rightTrigger, -pad.rightY, pad.rightX, 0.0f };
 for ( unsigned i = 0; i < MAX_JOYSTICK_AXES; ++i ) out.axes[i] = active ? (int)( axes[i] * 32767.0f ) : 0;
 static const ButtonCode_t digital[] = { KEY_XSTICK1_RIGHT, KEY_XSTICK1_LEFT, KEY_XSTICK1_DOWN, KEY_XSTICK1_UP,
  KEY_XBUTTON_LTRIGGER, KEY_XBUTTON_RTRIGGER, KEY_XSTICK2_RIGHT, KEY_XSTICK2_LEFT, KEY_XSTICK2_DOWN, KEY_XSTICK2_UP };
 const bool down[] = { axes[0] > .3f, axes[0] < -.3f, axes[1] > .3f, axes[1] < -.3f,
  pad.leftTrigger > .3f, pad.rightTrigger > .3f, axes[4] > .3f, axes[4] < -.3f, axes[3] > .3f, axes[3] < -.3f };
 for ( unsigned i = 0; i < 10; ++i ) { out.codes[14+i] = digital[i]; out.down[14+i] = active && down[i]; }
}
#endif
